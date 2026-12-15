/**
 * @file keening/src/core/tes4_form_id_resolver.cpp
 * @brief TES4 load-order FormID resolution.
 */
#include "keening/core/tes4_form_id_resolver.hpp"

#include <algorithm>
#include <cctype>

namespace keening {

std::string Tes4FormIdResolver::normalize_name(const std::string& plugin_name) {
    const size_t separator = plugin_name.find_last_of("/\\");
    std::string result = plugin_name.substr(separator == std::string::npos ? 0 : separator + 1);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    const size_t extension = result.find_last_of('.');
    if (extension != std::string::npos) {
        const std::string suffix = result.substr(extension);
        if (suffix == ".esm" || suffix == ".esp" || suffix == ".esl")
            result.resize(extension);
    }
    return result;
}

bool Tes4FormIdResolver::add_plugin(const std::string& plugin_name,
                                    const std::vector<std::string>& masters,
                                    std::string& error) {
    const std::string normalized = normalize_name(plugin_name);
    if (normalized.empty()) {
        error = "TES4 load order plugin name is empty";
        return false;
    }
    if (m_plugins.size() >= 255) {
        error = "TES4 load order exceeds the 255 full-plugin FormID slots";
        return false;
    }
    if (m_indices_by_name.contains(normalized)) {
        error = "duplicate TES4 load order plugin: " + plugin_name;
        return false;
    }
    if (masters.size() > 254) {
        error = "TES4 plugin has too many masters for its local FormID slot table: " + plugin_name;
        return false;
    }

    Plugin plugin;
    plugin.name = plugin_name;
    plugin.normalized_name = normalized;
    plugin.master_indices.reserve(masters.size());
    std::unordered_map<std::string, bool> seen_masters;
    for (const auto& master_name : masters) {
        const std::string normalized_master = normalize_name(master_name);
        if (normalized_master.empty()) {
            error = "TES4 plugin has an empty MAST name: " + plugin_name;
            return false;
        }
        if (normalized_master == normalized || seen_masters.contains(normalized_master)) {
            error = "TES4 plugin has a self or duplicate MAST entry: " + master_name;
            return false;
        }
        const auto master = m_indices_by_name.find(normalized_master);
        if (master == m_indices_by_name.end()) {
            error = "TES4 master must be loaded before " + plugin_name + ": " + master_name;
            return false;
        }
        seen_masters.emplace(normalized_master, true);
        plugin.master_indices.push_back(master->second);
    }

    const size_t index = m_plugins.size();
    m_indices_by_name.emplace(normalized, index);
    m_plugin_names.push_back(plugin_name);
    m_plugins.push_back(std::move(plugin));
    error.clear();
    return true;
}

bool Tes4FormIdResolver::add_plugin(const ESMReader& reader, std::string& error) {
    if (!reader.is_loaded() || reader.format() != EsmFormat::TES4) {
        error = "TES4 FormID resolver requires a loaded TES4-family plugin";
        return false;
    }
    std::vector<std::string> masters;
    masters.reserve(reader.get_hedr().masters.size());
    for (const auto& master : reader.get_hedr().masters) masters.push_back(master.name);
    return add_plugin(reader.get_plugin_name(), masters, error);
}

std::optional<ResolvedTes4FormID> Tes4FormIdResolver::resolve(
    std::size_t source_plugin_index, FormID raw_form_id) const {
    if (source_plugin_index >= m_plugins.size() || raw_form_id == 0) return std::nullopt;
    const Plugin& source = m_plugins[source_plugin_index];
    const uint8_t local_plugin_slot = static_cast<uint8_t>(raw_form_id >> 24);
    size_t target_plugin_index = 0;
    bool is_source = false;
    if (local_plugin_slot < source.master_indices.size()) {
        target_plugin_index = source.master_indices[local_plugin_slot];
    } else if (local_plugin_slot == source.master_indices.size()) {
        target_plugin_index = source_plugin_index;
        is_source = true;
    } else {
        return std::nullopt;
    }

    const uint32_t object_id = raw_form_id & 0x00FFFFFFu;
    const auto load_index = static_cast<uint8_t>(target_plugin_index);
    return ResolvedTes4FormID{
        m_plugins[target_plugin_index].name,
        object_id,
        load_index,
        (static_cast<FormID>(load_index) << 24) | object_id,
        is_source};
}

std::optional<FormID> Tes4FormIdResolver::encode_for_plugin(
    std::size_t source_plugin_index, const std::string& target_plugin_name,
    uint32_t object_id) const {
    if (source_plugin_index >= m_plugins.size() || object_id > 0x00FFFFFFu) return std::nullopt;
    const Plugin& source = m_plugins[source_plugin_index];
    const std::string target_name = normalize_name(target_plugin_name);
    const auto target = m_indices_by_name.find(target_name);
    if (target == m_indices_by_name.end()) return std::nullopt;

    size_t local_slot = source.master_indices.size();
    if (target->second != source_plugin_index) {
        const auto slot = std::find(source.master_indices.begin(), source.master_indices.end(), target->second);
        if (slot == source.master_indices.end()) return std::nullopt;
        local_slot = static_cast<size_t>(std::distance(source.master_indices.begin(), slot));
    }
    if (local_slot > 254) return std::nullopt;
    return (static_cast<FormID>(local_slot) << 24) | object_id;
}

std::optional<std::size_t> Tes4FormIdResolver::load_order_index(
    const std::string& plugin_name) const {
    const auto it = m_indices_by_name.find(normalize_name(plugin_name));
    if (it == m_indices_by_name.end()) return std::nullopt;
    return it->second;
}

} // namespace keening
