#include "godowind/runtime_cache.hpp"

#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/world_serializer.hpp>

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <utility>

namespace fs = std::filesystem;

namespace godowind {
namespace {

std::string to_std(const godot::String& value) {
    const godot::CharString utf8 = value.utf8();
    return std::string(utf8.get_data(), utf8.length());
}

godot::String to_godot(const std::string& value) {
    return godot::String::utf8(value.c_str());
}

std::string lower(std::string value) {
    for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

std::string filename(const godot::String& path) {
    return to_std(path.get_file());
}

} // namespace

bool load_baked_world_cache(const std::string& game_id,
                            const godot::PackedStringArray& selected_plugins,
                            BakedWorldCache& result) {
    if (game_id != "tes3") return false;

    struct Candidate {
        godot::String resource_path;
        fs::path native_path;
        bool packaged = false;
    };
    std::vector<Candidate> candidates;
    const godot::String project_root = "res://data_files/" + to_godot(game_id);
    godot::Ref<godot::DirAccess> project_dir = godot::DirAccess::open(project_root);
    if (project_dir.is_valid()) {
        for (const godot::String& name : project_dir->get_files()) {
            if (name.get_extension().to_lower() == "km")
                candidates.push_back({project_root.path_join(name), {}, true});
        }
    }

    const fs::path runtime_root = fs::path(to_std(godot::OS::get_singleton()->get_user_data_dir()))
        / "data_files" / game_id;
    std::error_code ec;
    if (fs::is_directory(runtime_root, ec)) {
        for (fs::directory_iterator it(runtime_root, fs::directory_options::skip_permission_denied, ec), end;
             it != end && !ec; it.increment(ec)) {
            if (it->is_regular_file(ec) && lower(it->path().extension().string()) == ".km")
                candidates.push_back({{}, it->path(), false});
        }
    }

    const auto candidate_name = [](const Candidate& candidate) {
        return candidate.packaged ? filename(candidate.resource_path) : candidate.native_path.filename().string();
    };
    std::stable_sort(candidates.begin(), candidates.end(), [&](const Candidate& a, const Candidate& b) {
        const bool a_master = lower(candidate_name(a)) == "kagrenac.km";
        const bool b_master = lower(candidate_name(b)) == "kagrenac.km";
        if (a_master != b_master) return a_master;
        return candidate_name(a) < candidate_name(b);
    });

    for (const Candidate& candidate : candidates) {
        fs::path cache_path = candidate.native_path;
        std::vector<std::string> manifest_plugins;
        if (candidate.packaged) {
            godot::Ref<godot::FileAccess> file = godot::FileAccess::open(
                candidate.resource_path, godot::FileAccess::ModeFlags::READ);
            if (!file.is_valid()) continue;
            const godot::PackedByteArray bytes = file->get_buffer(file->get_length());
            cache_path = runtime_root / ".cache" / candidate_name(candidate);
            ec.clear();
            fs::create_directories(cache_path.parent_path(), ec);
            if (ec) continue;
            std::ofstream staged(cache_path, std::ios::binary | std::ios::trunc);
            if (!staged) continue;
            staged.write(reinterpret_cast<const char*>(bytes.ptr()), static_cast<std::streamsize>(bytes.size()));
            if (!staged) continue;

            godot::String order_path = candidate.resource_path;
            order_path += godot::String(".loadorder");
            godot::Ref<godot::FileAccess> order_file = godot::FileAccess::open(
                order_path, godot::FileAccess::ModeFlags::READ);
            if (order_file.is_valid()) {
                for (const godot::String& line : order_file->get_as_text().split(godot::String("\n"))) {
                    const std::string name = to_std(line.strip_edges());
                    if (!name.empty()) manifest_plugins.push_back(name);
                }
            }
        } else {
            std::ifstream order_file(cache_path.string() + ".loadorder");
            std::string name;
            while (std::getline(order_file, name))
                if (!name.empty()) manifest_plugins.push_back(name);
        }

        keening::tes3::WorldData world;
        keening::tes3::WorldSerializer serializer;
        if (!serializer.deserialize_binary(cache_path.string(), world)) continue;
        if (manifest_plugins.empty()) {
            for (int i = 0; i < selected_plugins.size(); ++i)
                manifest_plugins.push_back(to_std(selected_plugins[i]));
        }
        result.world = std::move(world);
        result.plugin_load_order = std::move(manifest_plugins);
        return true;
    }
    return false;
}

godot::String save_baked_world_cache(const keening::tes3::WorldData& world,
                                     const std::vector<std::string>& plugin_load_order,
                                     const std::string& game_id,
                                     const godot::String& output_path,
                                     std::string& error) {
    error.clear();
    fs::path output;
    const bool use_runtime_path = output_path.is_empty();
    if (use_runtime_path) {
        output = fs::path(to_std(godot::OS::get_singleton()->get_user_data_dir()))
            / "data_files" / game_id / "Kagrenac.km";
    } else {
        output = fs::path(to_std(output_path));
        if (!output.is_absolute()) {
            error = "Explicit Keening cache output must be an absolute file path.";
            return {};
        }
    }
    std::error_code ec;
    if (fs::is_directory(output, ec)) output = output.parent_path() / "Kagrenac-LoadOrder.km";
    fs::create_directories(output.parent_path(), ec);
    if (ec) {
        error = "Could not create Keening cache directory: " + output.parent_path().string() + ": " + ec.message();
        return {};
    }

    keening::tes3::WorldSerializer serializer;
    if (!serializer.serialize_binary(world, output.string())) {
        error = "Keening could not serialize the loaded load order to " + output.string();
        return {};
    }
    std::ofstream manifest(output.string() + ".loadorder", std::ios::trunc);
    if (!manifest) {
        error = "Could not write the merged load-order manifest beside the .km file.";
        return {};
    }
    for (const auto& name : plugin_load_order) manifest << name << '\n';
    if (use_runtime_path) {
        godot::String runtime_path("user://data_files/");
        runtime_path += to_godot(game_id);
        runtime_path += "/";
        runtime_path += to_godot(output.filename().string());
        return runtime_path;
    }
    return to_godot(output.string());
}

} // namespace godowind
