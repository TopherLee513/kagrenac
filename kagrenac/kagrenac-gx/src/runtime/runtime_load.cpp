#include "godowind/runtime.hpp"
#include "godowind/runtime_cache.hpp"

#include <keening/core/esm_reader.hpp>
#include <keening/tes3/record_parser.hpp>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <exception>
#include <filesystem>
#include <unordered_map>
#include <utility>

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace fs = std::filesystem;

namespace godowind {
namespace {

void bind_tes3_land_textures(keening::tes3::WorldData& world,
                             size_t first_land, size_t first_ltex) {
    constexpr uint16_t missing = UINT16_MAX;
    std::unordered_map<int, uint16_t> slots;
    for (size_t i = first_ltex; i < world.ltex.size() && i + 1 < missing; ++i) {
        if (world.ltex[i].index >= 0)
            slots[world.ltex[i].index] = static_cast<uint16_t>(i + 1);
    }
    for (size_t i = first_land; i < world.lands.size(); ++i) {
        for (auto& texture : world.lands[i].texture_indices) {
            if (texture == 0) continue;
            const auto slot = slots.find(texture - 1);
            texture = slot == slots.end() ? missing : slot->second;
        }
    }
}

} // namespace

bool GodowindRuntime::start_load_game_async(const godot::PackedStringArray& selected_plugins) {
    if (m_game_id != "tes3") {
        m_last_error = "Asynchronous full-world loading is currently available for TES3 only.";
        return false;
    }
    if (m_world_load_running.load()) {
        m_last_error = "A TES3 world load is already running.";
        return false;
    }
    if (m_world_load_thread.joinable()) m_world_load_thread.join();
    {
        const std::lock_guard<std::mutex> lock(m_world_load_mutex);
        m_world_load_result.reset();
        m_world_load_item.clear();
    }
    m_world_load_current.store(0);
    m_world_load_total.store(0);
    m_last_error.clear();
    m_world_loaded = false;
    finish_cell_asset_prefetch();

    m_bsas.clear();
    m_bsa_path.clear();
    m_land_texture_cache.clear();
    m_item_icon_cache.clear();
    m_nif_mesh_cache.clear();
    m_sound_stream_cache.clear();
    m_footstep_sound_cursor = 0;
    m_prefetched_asset_bytes.clear();
    m_world = keening::tes3::WorldData{};
    m_tes4_world = keening::tes4::WorldData{};
    m_loaded_tes4_reference_cells.clear();
    m_model_index = {};
    m_tes3_item_catalog = {};
    m_tes3_player_inventory = {};
    m_tes3_equipped_items.clear();
    m_tes3_container_inventories.clear();
    m_tes3_container_organic.clear();
    m_tes3_removed_world_items.clear();

    BakedWorldCache baked_cache;
    if (load_baked_world_cache(m_game_id, selected_plugins, baked_cache)) {
        auto result = std::make_unique<TES3LoadResult>();
        result->world = std::move(baked_cache.world);
        result->plugin_load_order = std::move(baked_cache.plugin_load_order);
        result->loaded_plugins = 1;
        result->from_baked_cache = true;
        {
            const std::lock_guard<std::mutex> lock(m_world_load_mutex);
            m_world_load_result = std::move(result);
            m_world_load_item = "Kagrenac world cache";
        }
        m_world_load_current.store(1);
        m_world_load_total.store(1);
        return true;
    }

    if (!prepare_load_order(selected_plugins)) return false;
    const std::string data_files = m_data_files;
    const std::vector<std::string> order = m_plugin_load_order;
    m_world_load_total.store(static_cast<int>(order.size()));
    try {
        m_world_load_running.store(true);
        m_world_load_thread = std::thread([this, data_files, order]() {
        auto result = std::make_unique<TES3LoadResult>();
        result->plugin_load_order = order;
        try {
            keening::tes3::RecordParser parser;
            for (size_t index = 0; index < order.size(); ++index) {
                const std::string& name = order[index];
                {
                    const std::lock_guard<std::mutex> lock(m_world_load_mutex);
                    m_world_load_item = name;
                }
                const fs::path path = fs::path(data_files) / name;
                keening::ESMReader reader;
                if (!reader.load(path.string())) {
                    result->error = "Failed to load plugin " + name + ": " + reader.last_error();
                    break;
                }
                const size_t first_land = result->world.lands.size();
                const size_t first_ltex = result->world.ltex.size();
                if (!parser.parse_layer(reader, result->world, false)) {
                    result->error = "Failed to interpret TES3 records in " + name;
                    break;
                }
                bind_tes3_land_textures(result->world, first_land, first_ltex);
                result->plugin_path = path.string();
                ++result->loaded_plugins;
                m_world_load_current.store(static_cast<int>(index + 1));
            }
            if (result->error.empty() && result->loaded_plugins > 0) {
                {
                    const std::lock_guard<std::mutex> lock(m_world_load_mutex);
                    m_world_load_item = "Building final TES3 indexes";
                }
                keening::tes3::RecordParser::build_indexes(result->world);
                result->indexes_ready = true;
            }
        } catch (const std::exception& error) {
            result->error = std::string("TES3 worker failed: ") + error.what();
        } catch (...) {
            result->error = "Unknown failure while loading TES3 plugins.";
        }
        {
            const std::lock_guard<std::mutex> lock(m_world_load_mutex);
            m_world_load_result = std::move(result);
        }
        m_world_load_running.store(false);
        });
    } catch (const std::exception& error) {
        m_world_load_running.store(false);
        m_last_error = std::string("Could not start TES3 plugin worker: ") + error.what();
        return false;
    }
    return true;
}

bool GodowindRuntime::is_load_game_async_running() const {
    return m_world_load_running.load();
}

godot::Dictionary GodowindRuntime::get_load_game_async_status() const {
    godot::Dictionary status;
    status["running"] = m_world_load_running.load();
    status["current"] = m_world_load_current.load();
    status["total"] = m_world_load_total.load();
    status["phase"] = "Reading TES3 plugins";
    {
        const std::lock_guard<std::mutex> lock(m_world_load_mutex);
        status["item"] = godot::String::utf8(m_world_load_item.c_str());
        if (m_world_load_result && !m_world_load_result->error.empty())
            status["error"] = godot::String::utf8(m_world_load_result->error.c_str());
    }
    return status;
}

bool GodowindRuntime::finish_load_game_async() {
    if (m_world_load_running.load()) {
        m_last_error = "TES3 plugin loading is still running.";
        return false;
    }
    if (m_world_load_thread.joinable()) m_world_load_thread.join();
    std::unique_ptr<TES3LoadResult> result;
    {
        const std::lock_guard<std::mutex> lock(m_world_load_mutex);
        result = std::move(m_world_load_result);
    }
    if (!result) {
        m_last_error = "No asynchronous TES3 load result is available.";
        return false;
    }
    if (!result->error.empty()) {
        m_last_error = result->error;
        return false;
    }
    if (result->loaded_plugins <= 0) {
        m_last_error = "No TES3 plugins were loaded.";
        return false;
    }

    m_world = std::move(result->world);
    m_plugin_load_order = std::move(result->plugin_load_order);
    m_plugin_path = std::move(result->plugin_path);
    const auto finish_start = std::chrono::steady_clock::now();
    if (result->from_baked_cache) {
        const auto baked_order = m_plugin_load_order;
        godot::PackedStringArray archive_plugins;
        for (const auto& name : baked_order)
            archive_plugins.push_back(godot::String::utf8(name.c_str()));
        if (!archive_plugins.is_empty() && prepare_load_order(archive_plugins)) {
            mount_all_bsas();
        } else {
            m_plugin_load_order = baked_order;
        }
    } else {
        mount_all_bsas();
    }
    if (m_debug_mode) {
        const auto elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - finish_start).count();
        godot::UtilityFunctions::print("GodowindRuntime: TES3 archive mount seconds=", elapsed);
    }
    auto phase_start = std::chrono::steady_clock::now();
    if (!result->indexes_ready)
        keening::tes3::RecordParser::build_indexes(m_world);
    if (m_debug_mode) {
        const auto elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - phase_start).count();
        godot::UtilityFunctions::print("GodowindRuntime: TES3 final index seconds=", elapsed);
    }
    phase_start = std::chrono::steady_clock::now();
    m_model_index.rebuild(m_world);
    if (m_debug_mode) {
        const auto elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - phase_start).count();
        godot::UtilityFunctions::print("GodowindRuntime: Wraithguard model index seconds=", elapsed);
    }
    phase_start = std::chrono::steady_clock::now();
    m_tes3_item_catalog.rebuild(m_world);
    if (m_debug_mode) {
        const auto elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - phase_start).count();
        godot::UtilityFunctions::print("GodowindRuntime: Wraithguard item catalog seconds=", elapsed);
    }
    phase_start = std::chrono::steady_clock::now();
    m_tes3_dialogue_catalog.rebuild(m_world);
    if (m_debug_mode) {
        const auto elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - phase_start).count();
        godot::UtilityFunctions::print("GodowindRuntime: Wraithguard dialogue catalog seconds=", elapsed);
    }
    if (m_bsas.empty()) mount_all_bsas();
    m_world_loaded = true;
    m_last_error.clear();
    godot::UtilityFunctions::print("GodowindRuntime: async load order loaded plugins=",
        result->loaded_plugins, " cells=", static_cast<int64_t>(m_world.cells.size()),
        " statics=", static_cast<int64_t>(m_world.statics.size()),
        " bsas=", static_cast<int64_t>(m_bsas.size()));
    return true;
}

bool GodowindRuntime::start_load_game_for_cell_async(
        const godot::PackedStringArray& selected_plugins, const godot::String& cell_editor_id) {
    if (m_game_id != "tes4" && m_game_id != "fo3" && m_game_id != "fnv") {
        m_last_error = "Asynchronous starting-cell loading requires tes4, fo3, or fnv game id.";
        return false;
    }
    if (m_tes4_cell_load_running.load()) {
        m_last_error = "A TES4-family starting-cell load is already running.";
        return false;
    }
    if (m_tes4_cell_load_thread.joinable()) m_tes4_cell_load_thread.join();
    if (!prepare_load_order(selected_plugins)) return false;

    finish_cell_asset_prefetch();
    m_last_error.clear();
    m_world_loaded = false;
    m_bsas.clear();
    m_bsa_path.clear();
    m_land_texture_cache.clear();
    m_item_icon_cache.clear();
    m_nif_mesh_cache.clear();
    m_sound_stream_cache.clear();
    m_footstep_sound_cursor = 0;
    m_prefetched_asset_bytes.clear();
    m_tes4_world = keening::tes4::WorldData{};
    m_loaded_tes4_reference_cells.clear();
    m_model_index = {};

    {
        const std::lock_guard<std::mutex> lock(m_tes4_cell_load_mutex);
        m_tes4_cell_load_result.reset();
        m_tes4_cell_load_item = "Preparing selected plugins";
    }
    m_tes4_cell_load_current.store(0);
    m_tes4_cell_load_total.store(static_cast<int>(m_plugin_load_order.size()));
    const std::string cell_id = cell_editor_id.utf8().get_data();
    try {
        m_tes4_cell_load_running.store(true);
        m_tes4_cell_load_thread = std::thread([this, cell_id]() {
            auto result = std::make_unique<TES4CellLoadResult>();
            try {
                result->success = load_tes4_plugins_prepared(
                    cell_id, result->error, result->semantic_ok, result->loaded_plugins);
            } catch (const std::exception& error) {
                result->error = std::string("TES4-family worker failed: ") + error.what();
            } catch (...) {
                result->error = "Unknown failure while loading TES4-family plugins.";
            }
            {
                const std::lock_guard<std::mutex> lock(m_tes4_cell_load_mutex);
                m_tes4_cell_load_result = std::move(result);
            }
            m_tes4_cell_load_running.store(false);
        });
    } catch (const std::exception& error) {
        m_tes4_cell_load_running.store(false);
        m_last_error = std::string("Could not start TES4-family plugin worker: ") + error.what();
        return false;
    }
    return true;
}

bool GodowindRuntime::is_load_game_for_cell_async_running() const {
    return m_tes4_cell_load_running.load();
}

godot::Dictionary GodowindRuntime::get_load_game_for_cell_async_status() const {
    godot::Dictionary status;
    status["running"] = m_tes4_cell_load_running.load();
    status["current"] = m_tes4_cell_load_current.load();
    status["total"] = m_tes4_cell_load_total.load();
    status["phase"] = "Reading starting-cell plugins";
    {
        const std::lock_guard<std::mutex> lock(m_tes4_cell_load_mutex);
        status["item"] = godot::String::utf8(m_tes4_cell_load_item.c_str());
        if (m_tes4_cell_load_result && !m_tes4_cell_load_result->error.empty())
            status["error"] = godot::String::utf8(m_tes4_cell_load_result->error.c_str());
    }
    return status;
}

bool GodowindRuntime::finish_load_game_for_cell_async() {
    if (m_tes4_cell_load_running.load()) {
        m_last_error = "TES4-family starting-cell loading is still running.";
        return false;
    }
    if (m_tes4_cell_load_thread.joinable()) m_tes4_cell_load_thread.join();
    std::unique_ptr<TES4CellLoadResult> result;
    {
        const std::lock_guard<std::mutex> lock(m_tes4_cell_load_mutex);
        result = std::move(m_tes4_cell_load_result);
    }
    if (!result) {
        m_last_error = "No asynchronous TES4-family load result is available.";
        return false;
    }
    if (!result->success) {
        m_world_loaded = false;
        m_last_error = result->error.empty()
            ? "The TES4-family starting-cell load failed." : result->error;
        return false;
    }

    m_world_loaded = true;
    m_last_error.clear();
    if (!result->semantic_ok)
        godot::UtilityFunctions::push_warning("Godowind: some non-startup TES4-family records had unsupported or malformed semantic fields; parsed cells remain available for test loading.");
    godot::UtilityFunctions::print("GodowindRuntime: loaded TES4-family plugins=", result->loaded_plugins,
        " cells=", static_cast<int64_t>(m_tes4_world.cells.size()),
        " statics=", static_cast<int64_t>(m_tes4_world.statics.size() + m_tes4_world.movable_statics.size()),
        " doors=", static_cast<int64_t>(m_tes4_world.doors.size()),
        " archives=", static_cast<int64_t>(m_bsas.size()));
    return true;
}

} // namespace godowind
