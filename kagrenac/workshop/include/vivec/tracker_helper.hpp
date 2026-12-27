/**
 * @file kagrenac/workshop/include/vivec/tracker_helper.hpp
 * @brief Shared helpers for Vivec progress and task trackers.
 */

// vivec/commands/tracker_helper.hpp (new file)
#pragma once

#include "vivec/trackers.hpp"
#include "utils.hpp"

namespace vivec {

class TrackerHelper {
public:
    static TrackerHelper& get() {
        static TrackerHelper instance;
        return instance;
    }
    
    // Get or create tracker only if tracking is enabled
    std::shared_ptr<PluginProgressTracker> get_plugin_tracker(const std::string& plugin_name) {
        if (!should_track()) return nullptr;
        
        auto& mgr = TrackerManager::get();
        auto tracker = mgr.get_plugin_tracker(plugin_name);
        if (!tracker) {
            tracker = mgr.create_plugin_tracker(plugin_name);
        }
        return tracker;
    }
    
    std::shared_ptr<ESMDataTracker> get_esm_tracker(const std::string& plugin_name) {
        if (!should_track()) return nullptr;
        
        auto& mgr = TrackerManager::get();
        auto tracker = mgr.get_esm_tracker(plugin_name);
        if (!tracker) {
            tracker = mgr.create_esm_tracker(plugin_name);
        }
        return tracker;
    }
    
    std::shared_ptr<BSATracker> get_bsa_tracker(const std::string& bsa_name, const std::string& plugin_name) {
        if (!should_track()) return nullptr;
        
        auto& mgr = TrackerManager::get();
        auto tracker = mgr.get_bsa_tracker(bsa_name);
        if (!tracker) {
            tracker = mgr.create_bsa_tracker(bsa_name, plugin_name);
        }
        return tracker;
    }
    
    // Save all trackers if tracking is enabled
    void save_all(const std::string& plugin_name) {
        if (!should_track()) return;
        
        auto& settings = get_settings();
        settings.load();
        
        std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
        std::string plugin_filename = plugin_name;
        if (plugin_filename.find(".esm") == std::string::npos &&
            plugin_filename.find(".esp") == std::string::npos) {
            plugin_filename += ".esm";
        }
        
        fs::path tracking_dir = fs::path(get_plugin_tracking_dir(game_id, plugin_filename));
        TrackerManager::get().save_all(tracking_dir.string());
    }
    
    // Update manifest if enabled
    void update_manifest(const std::string& plugin_name, const ExportManifest& manifest) {
        if (!should_manifest()) return;
        
        auto& settings = get_settings();
        settings.load();
        
        std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
        std::string plugin_filename = plugin_name;
        if (plugin_filename.find(".esm") == std::string::npos &&
            plugin_filename.find(".esp") == std::string::npos) {
            plugin_filename += ".esm";
        }
        
        manifest.save(fs::path(get_plugin_root(game_id, plugin_filename)));
    }
};

} // namespace vivec