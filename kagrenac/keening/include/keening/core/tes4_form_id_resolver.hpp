/**
 * @file keening/include/keening/core/tes4_form_id_resolver.hpp
 * @brief Resolves plugin-local TES4 FormID master slots against load order.
 */
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/core/types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace keening {

struct ResolvedTes4FormID {
    std::string plugin_name;
    uint32_t object_id = 0;
    uint8_t load_order_index = 0;
    FormID load_order_form_id = 0;
    bool belongs_to_source_plugin = false;
};

/**
 * Resolves the high-byte master slot in TES4-family FormIDs (Oblivion/FO3/FNV).
 * Add plugins in load order. Each plugin's local slots are its MAST list, then
 * the plugin itself. Raw FormIDs are never rewritten by this helper.
 */
class Tes4FormIdResolver {
public:
    /** Add a plugin whose masters must already appear earlier in the load order. */
    bool add_plugin(const std::string& plugin_name,
                    const std::vector<std::string>& masters,
                    std::string& error);
    bool add_plugin(const ESMReader& reader, std::string& error);

    /** Resolve a FormID exactly as stored in the source plugin. Zero is null. */
    std::optional<ResolvedTes4FormID> resolve(std::size_t source_plugin_index,
                                               FormID raw_form_id) const;

    /** Encode a target reference using the source plugin's local MAST slot. */
    std::optional<FormID> encode_for_plugin(std::size_t source_plugin_index,
                                            const std::string& target_plugin_name,
                                            uint32_t object_id) const;

    std::optional<std::size_t> load_order_index(const std::string& plugin_name) const;
    std::size_t size() const noexcept { return m_plugins.size(); }
    const std::vector<std::string>& plugin_names() const noexcept { return m_plugin_names; }

private:
    struct Plugin {
        std::string name;
        std::string normalized_name;
        std::vector<std::size_t> master_indices;
    };

    static std::string normalize_name(const std::string& plugin_name);
    std::vector<Plugin> m_plugins;
    std::vector<std::string> m_plugin_names;
    std::unordered_map<std::string, std::size_t> m_indices_by_name;
};

} // namespace keening
