/**
 * @file keening/include/keening/tes4/records.hpp
 * @brief records.
 */

// keening/include/keening/tes4/records.hpp
#pragma once

/**
 * Typed TES4-family record definitions. Only the explicitly documented and
 * tested subrecords in each type are decoded; raw records remain available in
 * ESMReader for fields that do not yet have semantic coverage.
 */

#include "keening/tes4/types.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace keening::tes4 {

// ─── FORWARD DECLARATIONS ──────────────────────────────────────────────────

struct WorldData;

// ─── BASE TYPES ─────────────────────────────────────────────────────────────

// FormID is now just a typedef from types.hpp - no struct definition needed

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Vector2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Quaternion {
    float w = 1.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Color3 {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
};

struct Color4 {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

using WeatherRgba = std::array<uint8_t, 4>;

struct WeatherSound {
    FormID sound_id = 0;
    uint32_t type = 0; // 0 default, 1 precipitation, 2 wind, 3 thunder
};

struct WeatherRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::array<FormID, 6> image_space_modifiers{}; // FNV adds high noon and midnight
    std::array<std::string, 4> cloud_textures;
    std::array<uint8_t, 4> cloud_layer_speeds{}; // schema speed = byte / 2550.0
    std::array<std::array<WeatherRgba, 4>, 4> cloud_layer_colors{};
    std::array<std::array<WeatherRgba, 6>, 10> time_of_day_colors{};
    uint8_t time_of_day_count = 4; // TES4/FO3 use 4; FNV WTHR NAM0 uses 6
    std::array<float, 6> fog{}; // day near/far, night near/far, day/night power
    std::vector<uint8_t> unused_data;
    uint8_t wind_speed = 0;
    uint8_t lower_cloud_speed = 0;
    uint8_t upper_cloud_speed = 0;
    uint8_t transition_delta = 0;
    uint8_t sun_glare = 0;
    uint8_t sun_damage = 0;
    uint8_t precipitation_fade_in = 0;
    uint8_t precipitation_fade_out = 0;
    uint8_t lightning_fade_in = 0;
    uint8_t lightning_fade_out = 0;
    uint8_t lightning_frequency = 0;
    uint8_t classification = 0;
    std::array<uint8_t, 3> lightning_color{};
    std::vector<WeatherSound> sounds;
};

struct ClimateRecord {
    struct WeatherChance {
        FormID weather_id = 0;
        int32_t chance = 0;
        FormID global_id = 0;
    };
    FormID form_id = 0;
    std::string editor_id;
    std::vector<WeatherChance> weather;
    std::string sun_texture;
    std::string sun_glare_texture;
    std::array<uint8_t, 6> timing{}; // sunrise begin/end, sunset begin/end, volatility, moon phase length
};

struct WaterRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    std::string noise_map;
    uint8_t opacity = 0;
    uint8_t flags = 0;
    std::string material_id;
    FormID sound_id = 0;
    FormID actor_effect_id = 0;
    uint16_t damage = 0;
    std::array<uint8_t, 16> unknown_visual_prefix{};
    std::array<float, 3> primary_properties{}; // sun power, reflection, Fresnel
    std::array<uint8_t, 4> unused_before_fog{};
    std::array<float, 2> above_water_fog_distances{};
    std::array<WeatherRgba, 3> colors{}; // shallow, deep, reflection
    std::array<uint8_t, 4> unused_after_colors{};
    std::array<float, 4> rain_simulator{};
    std::array<float, 5> displacement_simulator{};
    float rain_starting_size = 0.0f;
    float noise_scale = 0.0f;
    std::array<float, 3> noise_wind_directions{};
    std::array<float, 3> noise_wind_speeds{};
    std::array<float, 2> normal_depth_falloff{};
    float above_water_fog_amount = 0.0f;
    float normal_uv_scale = 0.0f;
    std::array<float, 3> underwater_fog{}; // amount, near distance, far distance
    std::array<float, 5> surface_properties{}; // distortion, shininess, HDR, light radius, brightness
    std::array<float, 3> noise_layer_uv_scales{};
    std::array<float, 3> noise_layer_amplitudes{};
    std::vector<uint8_t> raw_visual_data;
    std::array<FormID, 3> related_water_ids{}; // day, night, underwater
};

// ─── CELL REFERENCE ─────────────────────────────────────────────────────────

struct CellReference {
    std::string object_id;
    Vector3 position;
    Vector3 rotation;
    float scale = 1.0f;
    bool has_scale = false;
    std::vector<uint8_t> raw_data;
    FormID ref_form_id = 0;
    FormID base_form_id = 0;
    uint32_t record_flags = 0;           // Main record flags (persistent/disabled/etc.)
    FormID owner_id = 0;                 // XOWN
    int32_t owner_rank = 0;              // XRNK
    uint8_t lock_level = 0;              // XLOC
    FormID lock_key_id = 0;              // XLOC
    uint8_t lock_flags = 0;              // XLOC
    FormID enable_parent_id = 0;         // XESP
    uint8_t enable_parent_flags = 0;     // XESP
    int32_t count = 1;                   // XCNT
    FormID linked_reference_id = 0;      // XLKR
    FormID target_id = 0;                // XTRG
    FormID emittance_id = 0;             // XEMI
    FormID destination_reference_id = 0; // XTEL - destination door REFR FormID
    Vector3 destination_position;        // XTEL - destination position
    Vector3 destination_rotation;        // XTEL - destination rotation
    bool has_destination = false;        // valid XTEL destination tuple
};

// ─── WORLD BUILDING ─────────────────────────────────────────────────────────

struct WorldspaceRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;            // FULL
    Vector3 world_offset;                // WRLD - world offset
    uint32_t flags = 0;                  // WRLD - flags
    std::string parent_worldspace;       // PWRD - parent worldspace
    Vector3 parent_offset;               // PWRD - offset
    FormID parent_worldspace_id = 0;     // WNAM
    uint16_t parent_flags = 0;           // PNAM
    FormID encounter_zone_id = 0;        // XEZN (FO3/FNV)
    FormID climate_id = 0;               // CNAM
    FormID water_type_id = 0;            // NAM2
    FormID lod_water_type_id = 0;        // NAM3 (FO3/FNV)
    float lod_water_height = 0.0f;       // NAM4 (FO3/FNV)
    float default_land_height = 0.0f;    // DNAM (FO3/FNV)
    float default_water_height = 0.0f;   // DNAM (FO3/FNV)
    std::string map_icon_path;           // ICON
    std::string small_icon_path;         // MICO (FO3/FNV)
    uint32_t music_type = 0;             // SNAM enum (TES4)
    FormID music_type_id = 0;            // ZNAM (FO3/FNV)
    FormID image_space_id = 0;           // INAM (FO3/FNV)
    std::string water_noise_texture;     // XNAM (FO3/FNV)
    std::string canopy_shadow_path;      // NNAM (FO3/FNV)
    float min_object_x = 0.0f;           // NAM0
    float min_object_y = 0.0f;
    float max_object_x = 0.0f;           // NAM9
    float max_object_y = 0.0f;
    int32_t usable_map_size_x = 0;       // MNAM
    int32_t usable_map_size_y = 0;
    int16_t northwest_cell_x = 0;
    int16_t northwest_cell_y = 0;
    int16_t southeast_cell_x = 0;
    int16_t southeast_cell_y = 0;
    float map_scale = 0.0f;              // ONAM (FO3/FNV)
    float map_offset_x = 0.0f;
    float map_offset_y = 0.0f;
    std::vector<uint8_t> offset_data;    // OFST (TES4 / FO3/FNV)
    std::vector<FormID> cell_ids;        // CHIL - child cells
    std::vector<FormID> landscape_ids;   // LAND - landscape records
    std::vector<FormID> object_ids;      // REFR - object references
    bool is_dlc = false;
    bool is_oblivion = false;
    bool is_shivering_isles = false;
};

struct CellRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;            // FULL
    uint32_t flags = 0;                  // CELL - flags
    bool is_interior = true;
    bool has_water = false;
    bool is_public = false;
    bool force_hide_land = false;        // DATA bit 0x08 (Oblivion interior flag)
    bool no_lod_water = false;           // DATA bit 0x08 (FO3/FNV)
    int32_t grid_x = 0;                  // XCLC - exterior grid
    int32_t grid_y = 0;
    FormID land_id = 0;                  // LAND child record
    uint32_t force_hide_land_flags = 0;  // XCLC third uint32 (FO3/FNV)
    FormID worldspace_id = 0;            // WRLD - parent worldspace
    FormID region_id = 0;                // RGNN - region
    std::vector<FormID> region_ids;      // XCLR - region list
    float water_height = 0.0f;           // XCLW - water height
    FormID water_type_id = 0;            // XCWT - water type
    std::string water_noise_texture;     // XNAM
    FormID image_space_id = 0;           // XCIM
    FormID encounter_zone_id = 0;        // XEZN
    FormID climate_id = 0;               // XCCM
    FormID acoustic_space_id = 0;        // XCAS
    FormID music_type_id = 0;            // XCMO
    FormID owner_id = 0;                 // XOWN
    int32_t owner_rank = 0;              // XRNK
    uint32_t ambient_color = 0x404040;   // XCLL - ambient color
    uint32_t sunlight_color = 0xFFFFFF;  // XCLL - sunlight color
    uint32_t fog_color = 0x808080;       // XCLL - fog color
    float fog_near = 0.0f;               // XCLL - fog near distance
    float fog_far = 0.0f;                // XCLL - fog far distance
    int32_t directional_rotation_xy = 0; // XCLL - directional light rotation
    int32_t directional_rotation_z = 0;
    float directional_fade = 1.0f;
    float fog_clip_distance = 0.0f;
    float fog_power = 1.0f;              // FO3/FNV XCLL extension
    std::vector<CellReference> references; // REFR - object references
    std::vector<FormID> creature_ids;    // ACHR - actor references
    std::vector<FormID> pathgrid_ids;    // PGRD - pathgrid references
    std::vector<FormID> dialogue_ids;    // DIAL - dialogue references
    float water_flow_x = 0.0f;          // XWFL - water flow
    float water_flow_y = 0.0f;
    float water_flow_scale = 0.0f;
};

struct LandRecord {
    FormID form_id = 0;                  // FormID
    FormID cell_id = 0;                  // owning CELL child group
    FormID worldspace_id = 0;            // owning WRLD group
    int32_t grid_x = 0;                  // inherited from owning exterior CELL
    int32_t grid_y = 0;
    uint32_t flags = 0;                 // DATA - flags
    float height_offset = 0.0f;         // VHGT - height offset
    std::vector<float> heightmap;       // VHGT - 33x33 height samples
    std::vector<uint8_t> normals;       // VNML - 33x33 normals
    std::vector<FormID> textures;       // VTEX - LTEX FormID lookup table
    std::vector<uint8_t> colors;        // VCLR - vertex colors
    struct Layer {
        FormID texture_id = 0;          // BTXT/ATXT - LTEX
        uint8_t quadrant = 0;           // 0=BL, 1=BR, 2=TL, 3=TR
        int16_t layer = 0;
        bool alpha = false;
        struct AlphaVertex { uint16_t position = 0; float opacity = 0.0f; };
        std::vector<AlphaVertex> alpha_vertices; // VTXT
    };
    std::vector<int8_t> height_gradients; // VHGT signed row gradients
    std::vector<Layer> layers;           // BTXT / ATXT + VTXT groups
    bool has_heights = false;
    bool has_normals = false;
    bool has_textures = false;
    bool has_colors = false;
    bool has_layers = false;
    
    std::string grid_key() const {
        return std::to_string(grid_x) + "_" + std::to_string(grid_y);
    }

    std::string world_grid_key() const {
        return std::to_string(worldspace_id) + ":" + grid_key();
    }
};

struct TextureSetRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;            // FULL
    std::vector<std::string> texture_paths; // TXST - texture paths
    uint32_t flags = 0;                 // DATA - flags
    uint32_t has_textures = 0;          // DATA - texture count
};

struct RegionRecord {
    struct Area {
        uint32_t edge_falloff = 0;
        std::vector<Vector2> points;
    };
    struct ObjectPlacement {
        FormID object_id = 0;
        uint16_t parent_index = 0;
        float density = 0.0f;
        uint8_t clustering = 0;
        uint8_t min_slope = 0;
        uint8_t max_slope = 0;
        uint8_t flags = 0;
        uint16_t radius_with_respect_to_parent = 0;
        uint16_t radius = 0;
        std::array<uint8_t, 4> unknown{};
        float max_height = 0.0f;
        float sink = 0.0f;
        float sink_variance = 0.0f;
        float size_variance = 0.0f;
        std::array<uint16_t, 3> angle_variance{};
        std::array<uint8_t, 6> trailing_unknown{};
    };
    struct Sound {
        FormID sound_id = 0;
        uint32_t flags = 0;
        uint32_t chance = 0;
    };
    struct WeatherChance {
        FormID weather_id = 0;
        uint32_t chance = 0;
        FormID global_id = 0;
    };
    struct DataEntry {
        uint32_t type = 0;
        uint8_t flags = 0;
        std::vector<ObjectPlacement> objects;
        std::vector<FormID> grasses;
        std::vector<Sound> sounds;
        std::vector<WeatherChance> weathers;
        std::string map_name;
        uint32_t music_type = 0;
        FormID music_id = 0;
    };
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;            // FULL
    std::string icon_path;
    std::string small_icon_path;
    FormID worldspace_id = 0;
    std::array<uint8_t, 4> map_color{};
    std::vector<Area> areas;
    std::vector<DataEntry> data_entries;
    std::vector<FormID> weather_list;   // WTHR - weather IDs
    float temperature = 0.0f;           // RCLI - climate
    float humidity = 0.0f;
    float cloudiness = 0.0f;
    float wind_speed = 0.0f;
    float wind_direction = 0.0f;
    std::string map_name;               // MAPN - map name
    std::vector<std::string> sounds;    // SNDD - region sounds
    std::vector<FormID> grass_list;     // GRAS - grass types
    std::vector<FormID> tree_list;      // TREE - tree types
};

struct GrassRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string model_path;
    uint8_t density = 0;
    uint8_t min_slope = 0;
    uint8_t max_slope = 0;
    uint16_t units_from_water = 0;
    uint32_t units_from_water_type = 0;
    float position_range = 0.0f;
    float height_range = 0.0f;
    float color_range = 0.0f;
    float wave_period = 0.0f;
    uint8_t flags = 0;
};

struct TreeRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string model_path;
    std::string icon_path;
    std::string small_icon_path;
    std::vector<uint32_t> speedtree_seeds;
    std::array<float, 5> leaf_properties{}; // curvature, min/max angle, branch/leaf dimming
    int32_t shadow_radius = 0;
    std::array<float, 2> motion_properties{}; // rock and rustle speed
    std::array<float, 2> billboard_dimensions{}; // width and height
};

struct PathgridRecord {
    FormID form_id = 0;                  // FormID
    FormID cell_id = 0;                   // Containing CELL group
    uint16_t declared_point_count = 0;  // DATA
    struct PathPoint {
        Vector3 position;               // PGRP
        uint8_t connection_count = 0;
        std::array<uint8_t, 3> unused{};
        std::vector<int16_t> connections; // PGRR, grouped by source point
    };
    struct InterCellConnection {
        uint16_t point = 0;
        std::array<uint8_t, 2> unused{};
        Vector3 position;
    };
    std::vector<PathPoint> points;
    std::vector<InterCellConnection> inter_cell_connections; // PGRI
    std::vector<uint8_t> unknown_autogenerated_data; // PGAG
    std::vector<uint8_t> unknown_reference_mappings; // PGRL
    std::vector<uint8_t> unclaimed_connection_data; // PGRR bytes not claimed by PGRP counts
};

// Fallout 3/FNV navigation mesh record. Keep the record's packed triangle,
// door, and external-link fields available without imposing runtime meaning.
struct NavmeshRecord {
    FormID form_id = 0;
    std::string editor_id;
    FormID cell_id = 0;
    uint32_t declared_vertex_count = 0;
    uint32_t declared_triangle_count = 0;
    uint32_t declared_external_connection_count = 0;
    uint32_t declared_cover_count = 0;
    uint32_t declared_door_count = 0;
    struct Triangle {
        std::array<int16_t, 3> vertices{};
        std::array<int16_t, 3> edge_neighbors{};
        uint32_t flags = 0;
    };
    struct Door {
        FormID reference_id = 0;
        uint16_t data = 0;
        std::array<uint8_t, 2> unused{};
    };
    struct ExternalConnection {
        std::array<uint8_t, 4> unknown{};
        FormID navmesh_id = 0;
        uint16_t triangle = 0;
    };
    std::vector<Vector3> vertices;
    std::vector<Triangle> triangles;
    std::vector<int16_t> cover_data;
    std::vector<Door> doors;
    std::vector<ExternalConnection> external_connections;
    std::vector<uint8_t> unknown_grid_data;
};

struct IdleAnimationRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    FormID parent_idle_id = 0;
    FormID previous_sibling_idle_id = 0;
    uint8_t animation_group = 0;
    uint8_t looping_min = 0;
    uint8_t looping_max = 0;
    int16_t replay_delay = 0;
    uint8_t flags = 0;
    std::vector<std::vector<uint8_t>> conditions; // CTDA, preserved raw.
    std::map<std::string, std::vector<uint8_t>> model_metadata; // MODB/MODT/MODS/MODD.
};

struct NoteRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    ModelPath model_path;
    std::string icon_path;
    std::string small_icon_path;
    uint8_t note_type = 0;
    std::vector<FormID> quest_ids;
    std::string texture_path;
    std::vector<uint8_t> text_or_topic_data; // TNAM is a cstring or FormID.
    FormID sound_or_npc_id = 0;
    FormID pickup_sound_id = 0;
    FormID drop_sound_id = 0;
};

struct TerminalMenuItem {
    std::string text;
    std::string result_text;
    uint8_t flags = 0;
    FormID display_note_id = 0;
    FormID submenu_id = 0;
    std::vector<std::vector<uint8_t>> conditions; // CTDA, preserved raw.
    std::vector<std::pair<std::string, std::vector<uint8_t>>> script_subrecords;
};

struct TerminalRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    std::string description;
    ModelPath model_path;
    FormID script_id = 0;
    FormID looping_sound_id = 0;
    FormID password_note_id = 0;
    uint8_t hacking_difficulty = 0;
    uint8_t flags = 0;
    uint8_t server_type = 0;
    std::vector<TerminalMenuItem> menu_items;
    std::vector<std::vector<uint8_t>> unassociated_conditions;
    std::map<std::string, std::vector<uint8_t>> model_metadata;
};

struct IdleMarkerRecord {
    FormID form_id = 0;
    std::string editor_id;
    uint8_t flags = 0;
    uint8_t declared_animation_count = 0;
    float idle_timer_setting = 0.0f;
    std::vector<FormID> animation_ids;
    std::vector<uint8_t> object_bounds_data;
    std::vector<uint8_t> animation_count_data;
    std::vector<std::vector<uint8_t>> raw_animation_blocks;
};

struct ActorValueInfoRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    std::string description;
    std::string icon_path;
    std::string small_icon_path;
    std::string short_name;
};

struct VoiceTypeRecord {
    FormID form_id = 0;
    std::string editor_id;
    uint8_t flags = 0;
};

struct AnimatedObjectRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    FormID idle_animation_id = 0;
    std::map<std::string, std::vector<uint8_t>> model_metadata;
};

// ─── OBJECTS ────────────────────────────────────────────────────────────────

struct StaticRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    uint32_t flags = 0;                 // DATA - flags
    float mass = 0.0f;                  // DATA - mass
    float health = 0.0f;               // DATA - health
};

struct StaticCollectionPlacement {
    Vector3 position;
    Vector3 rotation;
    float scale = 1.0f;
};

struct StaticCollectionPart {
    FormID static_id = 0;
    std::vector<StaticCollectionPlacement> placements;
};

struct StaticCollectionRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    std::array<int16_t, 6> bounds{};
    std::vector<StaticCollectionPart> parts;
    std::vector<SubRecord> model_subrecords;
    std::vector<SubRecord> extension_subrecords;
};

/** Fallout-family movable static mesh, with opaque extension payloads retained. */
struct MovableStaticRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    std::string display_name;
    std::array<int16_t, 6> bounds{};     // OBND - min/max XYZ
    uint8_t data = 0;                   // DATA - reserved/unknown byte
    FormID sound_id = 0;                // SNAM - sound
    std::vector<SubRecord> model_subrecords;
    std::vector<SubRecord> extension_subrecords; // destruction and unknown fields
};

struct FormListRecord {
    FormID form_id = 0;
    std::string editor_id;
    // LNAM entries are ordered; zero-valued entries are retained because list
    // position can be meaningful to consumers.
    std::vector<FormID> entries;
};

struct KeyItemRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    std::string model_path;
    std::string icon_path;
    std::string small_icon_path;
    FormID script_id = 0;
    FormID pickup_sound_id = 0;
    FormID drop_sound_id = 0;
    int32_t value = 0;
    float weight = 0.0f;
    std::array<int16_t, 6> bounds{};
    std::vector<SubRecord> model_subrecords;
    std::vector<SubRecord> extension_subrecords;
};

struct FurnitureRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    std::string display_name;
    FormID script_id = 0;
    std::vector<uint8_t> marker_flags;
};

struct ContainerRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    FormID script_id = 0;               // SCRI - attached script
    uint32_t flags = 0;                 // DATA - container flags
    float weight = 0.0f;               // DATA - weight
    uint32_t capacity = 0;              // DATA - capacity
    std::vector<std::pair<FormID, int32_t>> items; // CNTO - items
};

struct DoorRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    FormID script_id = 0;               // SCRI - attached script
    uint32_t flags = 0;                 // DATA - door flags
    float open_delay = 0.0f;            // DATA - open delay
    FormID destination_cell = 0;        // DODT - destination cell
    Vector3 destination_position;       // DODT - destination position
    FormID lock_id = 0;                 // LKID - lock ID
    int32_t lock_level = 0;             // LKDT - lock level
    FormID key_id = 0;                  // KNAM - key required
    FormID trap_id = 0;                 // TNAM - trap spell
};

struct ActivatorRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    uint32_t flags = 0;                 // DATA - flags
    FormID script_id = 0;               // SCRI - attached script
    FormID sound_id = 0;                // SNAM - sound
};

struct LightRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    FormID script_id = 0;               // SCRI - attached script
    uint32_t flags = 0;                 // DATA - flags
    float radius = 0.0f;               // DATA - light radius
    Color3 color;                       // DATA - light color
    float time = 0.0f;                 // DATA - time
    float weight = 0.0f;               // DATA - weight
    float value = 0.0f;                // DATA - value
    uint32_t light_type = 0;            // DATA - light type
};

// ─── ITEMS ──────────────────────────────────────────────────────────────────

struct WeaponRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    float weight = 0.0f;               // DATA - weight
    float value = 0.0f;                // DATA - value
    uint32_t health = 0;               // DATA - health
    float speed = 0.0f;                // Oblivion DATA - speed
    float reach = 0.0f;                // Oblivion / FO3-FNV DNAM - reach
    uint16_t enchantment = 0;          // DATA - enchantment points
    uint16_t min_damage = 0;           // DATA - min damage
    uint16_t max_damage = 0;           // DATA - max damage
    uint32_t flags = 0;                // Oblivion DATA flags / FO3-FNV DNAM flags 1
    uint32_t weapon_type = 0;          // Oblivion DATA type
    float stagger = 0.0f;              // DATA - stagger
    float critical_multiplier = 0.0f;  // DATA - critical multiplier
    FormID enchantment_id = 0;          // ENAM - enchantment
    FormID script_id = 0;               // SCRI - attached script
    FormID critical_effect = 0;         // CRDT - critical effect
    std::vector<FormID> attack_effects; // ATTK - attack effects
    int32_t base_damage = 0;            // FO3/FNV DATA
    uint8_t clip_size = 0;              // FO3/FNV DATA
    uint32_t animation_type = 0;        // FO3/FNV DNAM
    float animation_multiplier = 0.0f;  // FO3/FNV DNAM
    uint8_t grip_animation = 0;         // FO3/FNV DNAM
    uint8_t ammo_use = 0;               // FO3/FNV DNAM
    uint8_t reload_animation = 0;       // FO3/FNV DNAM
    float minimum_spread = 0.0f;        // FO3/FNV DNAM
    float spread = 0.0f;                // FO3/FNV DNAM
    float sight_fov = 0.0f;             // FO3/FNV DNAM
    FormID projectile_id = 0;           // FO3/FNV DNAM
    uint8_t base_vats_hit_chance = 0;   // FO3/FNV DNAM
    uint8_t attack_animation = 0;       // FO3/FNV DNAM
    uint8_t projectile_count = 0;       // FO3/FNV DNAM
    uint8_t embedded_weapon_actor_value = 0; // FO3/FNV DNAM
    float minimum_range = 0.0f;         // FO3/FNV DNAM
    float maximum_range = 0.0f;         // FO3/FNV DNAM
    uint32_t on_hit = 0;                // FO3/FNV DNAM
    uint32_t flags2 = 0;                // FO3/FNV DNAM
    float fire_rate = 0.0f;             // FO3/FNV DNAM
    float reload_time = 0.0f;           // FO3/FNV DNAM
    int32_t weapon_skill = 0;           // FO3/FNV DNAM
    int32_t critical_damage = 0;        // FO3/FNV CRDT
    uint8_t critical_flags = 0;         // FO3/FNV CRDT
    FormID ammo_id = 0;                 // NAM0
    FormID repair_list_id = 0;          // REPL
    int32_t equipment_type = 0;         // ETYP
    FormID biped_model_list_id = 0;     // BIPL
    FormID pickup_sound_id = 0;         // YNAM
    FormID drop_sound_id = 0;           // ZNAM
    FormID scope_effect_id = 0;         // EFSD
    FormID impact_dataset_id = 0;       // INAM
    FormID first_person_model_id = 0;   // WNAM
    FormID shoot_sound_3d_id = 0;       // SNAM
    FormID shoot_sound_2d_id = 0;       // XNAM
    FormID looping_shoot_sound_id = 0;  // NAM7
    FormID no_ammo_sound_id = 0;        // TNAM
    FormID block_sound_id = 0;          // NAM6
    FormID idle_sound_id = 0;           // UNAM
    FormID equip_sound_id = 0;          // NAM9
    FormID unequip_sound_id = 0;        // NAM8
    std::vector<FormID> weapon_mod_ids; // FNV WMI1
};

struct ArmorRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    float weight = 0.0f;               // DATA - weight
    float value = 0.0f;                // DATA - value
    uint32_t health = 0;               // DATA - health
    uint16_t armor_strength = 0;       // Oblivion DATA strength
    float armor_rating = 0.0f;         // FO3/FNV DNAM armor rating
    float damage_threshold = 0.0f;     // FO3/FNV DNAM damage threshold
    uint32_t biped_flags = 0;          // BMDT biped slot mask
    uint8_t general_flags = 0;         // BMDT general flags
    uint16_t armor_flags = 0;          // FO3/FNV DNAM flags
    uint16_t enchantment = 0;          // DATA - enchantment points
    uint16_t flags = 0;                // DATA - flags
    uint8_t body_part = 0;             // DATA - body part
    uint8_t armor_type = 0;            // DATA - armor type
    float durability = 0.0f;           // DATA - durability
    FormID enchantment_id = 0;          // ENAM - enchantment
    FormID script_id = 0;               // SCRI - attached script
    FormID repair_list_id = 0;          // REPL
    FormID biped_model_list_id = 0;     // BIPL
    FormID pickup_sound_id = 0;         // YNAM
    FormID drop_sound_id = 0;           // ZNAM
    int32_t equipment_type = 0;         // ETYP
    ModelPath male_world_model_path;    // MOD2
    ModelPath female_model_path;       // MOD3
    ModelPath female_world_model_path; // MOD4
    TexturePath female_icon_path;      // ICO2
    TexturePath message_icon_path;     // MICO
    TexturePath female_message_icon_path; // MIC2
};

/** Fallout 3/FNV race- and slot-specific body model assignment. */
struct ArmorAddonRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    uint32_t biped_flags = 0;             // BMDT
    uint8_t general_flags = 0;            // BMDT
    ModelPath male_biped_model_path;       // MODL
    ModelPath male_world_model_path;       // MOD2
    ModelPath female_biped_model_path;    // MOD3
    ModelPath female_world_model_path;    // MOD4
    TexturePath male_icon_path;            // ICON
    TexturePath male_message_icon_path;   // MICO
    TexturePath female_icon_path;         // ICO2
    TexturePath female_message_icon_path; // MIC2
    int32_t equipment_type = 0;            // ETYP
    std::vector<uint8_t> data;             // DATA layout is not fully described
    float armor_rating = 0.0f;             // DNAM AR (stored as hundredths)
    uint16_t flags = 0;                    // DNAM flags
    std::vector<uint8_t> extended_dnam;    // Unknown trailing DNAM bytes
};

/** Fallout 3/FNV head/eye appearance definition. */
struct EyesRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    TexturePath texture_path;              // ICON
    uint8_t flags = 0;                     // DATA
};

/** FO3/FNV head-part mesh and composition record. */
struct HeadPartRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    ModelPath model_path;
    uint8_t flags = 0;
    std::vector<FormID> extra_parts;
    std::map<std::string, std::vector<uint8_t>> model_metadata; // MODB/MODT/MODS/MODD.
};

/** Fallout 3/FNV hair model and availability flags. */
struct HairRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    ModelPath model_path;                  // MODL
    TexturePath texture_path;              // ICON
    uint8_t flags = 0;                     // DATA
};

struct ClothingRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    float weight = 0.0f;               // DATA - weight
    float value = 0.0f;                // DATA - value
    uint16_t enchantment = 0;          // DATA - enchantment points
    uint16_t flags = 0;                // DATA - flags
    uint8_t body_part = 0;             // DATA - body part
    uint8_t clothing_type = 0;         // DATA - clothing type
    uint32_t biped_flags = 0;          // BMDT biped slot mask
    uint16_t enchantment_charge = 0;    // ANAM
    FormID enchantment_id = 0;          // ENAM - enchantment
    FormID script_id = 0;               // SCRI - attached script
    ModelPath male_world_model_path;    // MOD2
    ModelPath female_model_path;       // MOD3
    ModelPath female_world_model_path; // MOD4
    TexturePath female_icon_path;      // ICO2
};

struct BookRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    float weight = 0.0f;               // DATA - weight
    int32_t value = 0;                 // DATA - value
    uint8_t flags = 0;                 // DATA - flags
    int32_t skill_id = -1;             // DATA - skill; signed -1 means no skill
    uint16_t enchantment_charge = 0;    // ANAM (Oblivion)
    std::string text;                   // DESC - book text
    FormID enchantment_id = 0;          // ENAM - enchantment
    FormID script_id = 0;               // SCRI - attached script
    TexturePath small_icon_path;       // MICO
    FormID pickup_sound_id = 0;         // YNAM
    FormID drop_sound_id = 0;           // ZNAM
};

struct AlchemyEffectRecord {
    FormID effect_id = 0;                 // EFID - magic effect FormID
    std::vector<uint8_t> data;            // EFIT - game-specific encoded effect fields
    std::vector<std::vector<uint8_t>> conditions; // CTDA - effect conditions
};

struct AlchemyRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    TexturePath small_icon_path;        // MICO
    float weight = 0.0f;                // DATA - weight
    int32_t value = 0;                  // ENIT - value
    uint8_t flags = 0;                  // ENIT - flags
    FormID withdrawal_effect_id = 0;    // ENIT - FO3/FNV addiction effect
    float addiction_chance = 0.0f;      // ENIT - FO3/FNV addiction chance
    FormID consume_sound_id = 0;        // ENIT - FO3/FNV consume sound
    uint32_t equipment_type = 0;        // ETYP - FO3/FNV equipment type
    FormID pickup_sound_id = 0;         // YNAM
    FormID drop_sound_id = 0;           // ZNAM
    std::vector<AlchemyEffectRecord> effects; // paired EFID/EFIT fields
    FormID script_id = 0;               // SCRI - attached script
};

struct IngredientRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    float weight = 0.0f;                // DATA - weight
    int32_t value = 0;                  // ENIT - value
    uint8_t flags = 0;                  // ENIT - flags
    std::vector<uint8_t> extended_enit_data; // uninterpreted game-specific ENIT tail
    FormID pickup_sound_id = 0;         // YNAM
    FormID drop_sound_id = 0;           // ZNAM
    std::vector<AlchemyEffectRecord> effects; // paired EFID/EFIT fields
    FormID script_id = 0;               // SCRI - attached script
};

struct MiscRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    ModelPath model_path;               // MODL
    std::string display_name;           // FULL
    TexturePath icon_path;              // ICON
    float weight = 0.0f;               // DATA - weight
    float value = 0.0f;                // DATA - value
    uint32_t flags = 0;                // DATA - flags
    FormID script_id = 0;               // SCRI - attached script
};

struct AmmunitionRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    std::string short_name;
    ModelPath model_path;
    TexturePath icon_path;
    TexturePath small_icon_path;
    float speed = 0.0f;                  // DATA
    uint8_t flags = 0;                   // DATA
    int32_t value = 0;                   // DATA
    uint8_t clip_rounds = 0;             // DATA
    FormID pickup_sound_id = 0;          // YNAM
    FormID drop_sound_id = 0;            // ZNAM
    FormID script_id = 0;                // SCRI (FNV)
    FormID ammo_effect_id = 0;           // RCIL (FNV)
    uint32_t projectiles_per_shot = 0;   // DAT2 (FNV)
    FormID projectile_id = 0;            // DAT2 (FNV)
    float weight = 0.0f;                 // DAT2 (FNV)
    FormID consumed_ammo_id = 0;         // DAT2 (FNV)
    float consumed_percentage = 0.0f;    // DAT2 (FNV)
};

/** One entry in a TES4-family leveled list. */
struct LeveledListEntry {
    int16_t level = 0;
    FormID form_id = 0;
    int16_t count = 1;                  // Oblivion's legacy 8-byte LVLO omits count.
};

/** Leveled creature, item, NPC, or spell list (LVLC/LVLI/LVLN/LVSP). */
struct LeveledListRecord {
    enum class Kind { Creature, Item, Npc, Spell };
    FormID form_id = 0;
    std::string record_type;
    std::string editor_id;
    Kind kind = Kind::Item;
    uint8_t chance_none = 0;
    uint8_t flags = 0;
    FormID chance_global_id = 0;
    FormID script_id = 0;               // Oblivion LVLC.
    FormID template_id = 0;             // Oblivion LVLC / FO3 LVLN.
    std::vector<LeveledListEntry> entries;
};

// ─── CHARACTERS ─────────────────────────────────────────────────────────────

struct Attributes {
    int32_t level = 1;
    int32_t health = 100;
    int32_t magicka = 100;
    int32_t fatigue = 100;
    int32_t strength = 50;
    int32_t intelligence = 50;
    int32_t willpower = 50;
    int32_t agility = 50;
    int32_t speed = 50;
    int32_t endurance = 50;
    int32_t personality = 50;
    int32_t luck = 50;
    int32_t reputation = 0;
    int32_t disposition = 0;
    int32_t gold = 0;
};

struct AIPackage {
    enum Type { 
        Wander, Follow, Escort, Travel, Activate, 
        Fight, Flee, Patrol, Stay, Door, Alert,
        Guard, Sleep, Idle
    };
    Type type = Wander;
    float distance = 0.0f;
    float duration = 0.0f;
    Vector3 target_position;
    FormID target_id = 0;
    uint32_t flags = 0;
    float chance = 100.0f;
    uint32_t schedule = 0;
};

/** Top-level PACK record (AI package definition). */
struct PackageRecord {
    FormID form_id = 0;
    std::string editor_id;              // EDID
    uint32_t flags = 0;                 // PKDT flags
    int32_t type = 0;                   // PKDT type (0=Find … 11=Cast magic, etc.)
    // PLDT – location
    int32_t location_type = 0;
    FormID location_id = 0;
    int32_t location_radius = 0;
    // PSDT – schedule
    int8_t schedule_month = -1;
    int8_t schedule_day = -1;
    int8_t schedule_date = 0;
    int8_t schedule_time = 0;
    int32_t schedule_duration = 0;
    // PTDT – target
    int32_t target_type = 0;
    FormID target_id = 0;
    int32_t target_count = 0;
    std::vector<std::string> conditions; // CTDA (opaque for now)
};

struct NPCFactionMembership {
    FormID faction_id = 0;
    int8_t rank = -1;
};

struct CreatureSoundEntry {
    FormID sound_id = 0;                 // CSDI - sound record
    uint8_t chance = 0;                  // CSDC - selection chance
};

struct CreatureSoundGroup {
    uint32_t type = 0;                   // CSDT - event type
    std::vector<CreatureSoundEntry> sounds;
};

/** A named or unnamed FO3/FNV actor body-part hit region. */
struct BodyPartDefinition {
    std::string name;                    // BPTN; absent for unnamed FNV parts.
    std::string node_name;               // BPNN.
    std::string vats_target;             // BPNT.
    std::string ik_start_node;           // BPNI.
    float damage_multiplier = 0.0f;       // BPND.
    uint8_t flags = 0;
    uint8_t part_type = 0;
    uint8_t health_percent = 0;
    int8_t actor_value = 0;
    uint8_t to_hit_chance = 0;
    uint8_t explosion_chance = 0;
    uint16_t explosion_debris_count = 0;
    FormID explosion_debris_id = 0;
    FormID explosion_id = 0;
    float tracking_max_angle = 0.0f;
    float explosion_debris_scale = 0.0f;
    int32_t sever_debris_count = 0;
    FormID sever_debris_id = 0;
    FormID sever_explosion_id = 0;
    float sever_debris_scale = 0.0f;
    Vector3 gore_translation;
    Vector3 gore_rotation;
    FormID sever_impact_dataset_id = 0;
    FormID explosion_impact_dataset_id = 0;
    uint8_t sever_decal_count = 0;
    uint8_t explosion_decal_count = 0;
    std::array<uint8_t, 2> unused{};
    float limb_replacement_scale = 0.0f;
    std::string limb_replacement_model;   // NAM1.
    std::string gore_target_bone;         // NAM4.
    std::vector<uint8_t> texture_file_hashes; // NAM5, opaque per xEdit.
    std::vector<uint8_t> bpn_data_raw;    // BPND retained for format-specific consumers.
    std::vector<uint8_t> extended_data;   // BPND trailing bytes, if present.
};

/** FO3/FNV body-part damage and limb replacement definition. */
struct BodyPartDataRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    FormID ragdoll_id = 0;                // RAGA.
    std::vector<BodyPartDefinition> parts;
    std::map<std::string, std::vector<uint8_t>> model_metadata; // MODB/MODT/MODS/MODD.
};

/** Fallout impact-definition table indexed by physical material. */
struct ImpactDatasetRecord {
    FormID form_id = 0;
    std::string editor_id;
    std::array<FormID, 12> impacts{};    // DATA: material ordered IPCT FormIDs.
    std::vector<uint8_t> raw_data;       // Short or extended DATA payload.
};

/** Fallout impact decal, texture, and sound definition. */
struct ImpactRecord {
    FormID form_id = 0;
    std::string editor_id;
    ModelPath model_path;
    std::map<std::string, std::vector<uint8_t>> model_metadata; // MODB/MODT/MODS/MODD.
    float effect_duration = 0.0f;
    uint32_t effect_orientation = 0;
    float angle_threshold = 0.0f;
    float placement_radius = 0.0f;
    uint32_t sound_level = 0;
    uint32_t flags = 0;
    std::vector<uint8_t> raw_data;
    bool has_decal_data = false;
    float decal_min_width = 0.0f;
    float decal_max_width = 0.0f;
    float decal_min_height = 0.0f;
    float decal_max_height = 0.0f;
    float decal_depth = 0.0f;
    float decal_shininess = 0.0f;
    float decal_parallax_scale = 0.0f;
    uint8_t decal_parallax_passes = 0;
    uint8_t decal_flags = 0;
    std::array<uint8_t, 2> decal_unused{};
    uint32_t decal_color = 0;
    FormID texture_set_id = 0;            // DNAM.
    FormID sound_id = 0;                  // SNAM.
    FormID secondary_sound_id = 0;        // NAM1.
    std::vector<uint8_t> decal_data_raw;
};

struct NPCRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    FormID script_id = 0;               // SCRI - attached script
    ModelPath model_path;               // MODL
    Attributes attributes;              // NPC_ - attributes
    std::array<int32_t, 27> skills = {}; // TES4 DATA's 21 skills; FO3/FNV DNAM's 14 values.
    std::array<int32_t, 14> skill_offsets = {}; // FO3/FNV DNAM offsets.
    std::array<int32_t, 7> special_attributes = {}; // FO3/FNV DATA: S, P, E, C, I, A, L.
    uint32_t configuration_flags = 0;  // ACBS flags, game-specific meanings.
    int16_t level_value = 0;           // ACBS level/offset; interpretation depends on flags.
    uint16_t minimum_level = 0;        // ACBS calc min.
    uint16_t maximum_level = 0;        // ACBS calc max.
    uint16_t speed_multiplier = 0;     // FO3/FNV ACBS.
    float karma = 0.0f;                // FO3/FNV ACBS.
    int16_t disposition_base = 0;     // FO3/FNV ACBS.
    uint16_t template_flags = 0;       // FO3/FNV ACBS.
    float height = 1.0f;               // FO3/FNV NAM6.
    float weight = 0.0f;               // FO3/FNV NAM7.
    float hair_length = 0.0f;          // TES4 LNAM.
    uint32_t hair_color = 0;           // TES4/FO3 HCLR.
    uint32_t ai_flags = 0;             // AIDT - AI flags
    uint32_t ai_services = 0;          // AIDT - AI services
    uint8_t ai_hello = 0;              // AIDT - AI hello
    uint8_t ai_aggression = 0;
    uint8_t ai_confidence = 0;
    uint8_t ai_energy = 0;
    uint8_t ai_responsibility = 0;
    uint8_t ai_mood = 0;               // FO3/FNV.
    int8_t ai_teaches = -1;
    uint8_t ai_max_training_level = 0;
    int8_t ai_assistance = 0;          // FO3/FNV.
    uint8_t ai_aggro_radius_behavior = 0; // FO3/FNV.
    int32_t ai_aggro_radius = 0;       // FO3/FNV.
    std::vector<AIPackage> ai_packages; // AI_* subrecords
    std::vector<FormID> package_ids;   // PKID.
    FormID death_item = 0;              // INAM - death leveled item.
    FormID parent = 0;                  // Legacy compatibility field; NPC_ has no TES4 parent field.
    FormID template_id = 0;             // FO3/FNV TPLT.
    FormID combat_style = 0;            // ZNAM - combat style.
    std::vector<std::pair<FormID, int32_t>> inventory; // CNTO - inventory
    std::vector<FormID> spells;         // SPEL - spells
    FormID class_id = 0;                // CLAS - class
    FormID race_id = 0;                 // RACE - race
    FormID faction_id = 0;              // First SNAM faction, retained for single-faction callers.
    int32_t faction_rank = -1;          // First SNAM rank, retained for single-faction callers.
    std::vector<NPCFactionMembership> factions; // SNAM - repeated faction memberships.
    std::vector<FormID> head_parts;     // FO3/FNV PNAM.
    FormID hair_id = 0;                 // HNAM.
    std::vector<FormID> eye_ids;        // ENAM.
    FormID voice_type_id = 0;           // FO3/FNV VTCK.
    FormID head_texture = 0;            // First PNAM head part, retained for compatibility.
    FormID hair_texture = 0;            // First HNAM hair, retained for compatibility.
    FormID eye_texture = 0;             // First ENAM eye, retained for compatibility.
    std::string voice_type;             // VTCK - voice type
};

struct CreatureRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    FormID script_id = 0;               // SCRI - attached script
    ModelPath model_path;               // MODL
    Attributes attributes;              // CREA - attributes
    uint32_t creature_flags = 0;        // DATA - creature flags
    uint32_t sound_flags = 0;           // DATA - sound flags
    uint32_t soul = 0;                 // SOUL - soul value
    uint32_t blood_type = 0;           // BLDT - blood type
    float scale = 1.0f;               // XSCL - scale
    bool has_scale = false;
    float combat_reach = 0.0f;         // NPDT - reach
    float combat_angle = 0.0f;         // NPDT - angle
    std::vector<FormID> spells;         // SPEL - spells
    std::vector<FormID> inventory;      // CNTO - inventory
    uint32_t damage_multiplier = 0;    // DATA - damage multiplier
    uint32_t armor_value = 0;          // DATA - armor rating
    uint32_t configuration_flags = 0;  // ACBS (TES4-family)
    int16_t level_value = 0;           // ACBS
    uint16_t minimum_level = 0;        // ACBS
    uint16_t maximum_level = 0;        // ACBS
    uint16_t speed_multiplier = 0;     // ACBS
    float karma = 0.0f;                // ACBS
    int16_t disposition_base = 0;      // ACBS
    uint16_t template_flags = 0;       // ACBS
    uint8_t creature_type = 0;         // FO3/FNV DATA
    uint8_t combat_skill = 0;          // FO3/FNV DATA
    uint8_t magic_skill = 0;           // FO3/FNV DATA
    uint8_t stealth_skill = 0;         // FO3/FNV DATA
    int16_t base_damage = 0;           // FO3/FNV DATA
    std::array<uint8_t, 7> special_attributes{}; // FO3/FNV DATA
    FormID unarmed_attack_effect_id = 0; // EITM
    uint16_t unarmed_attack_animation = 0; // EAMT
    FormID death_item_id = 0;          // INAM
    FormID voice_type_id = 0;          // VTCK
    FormID template_id = 0;            // TPLT
    FormID combat_style_id = 0;        // ZNAM
    FormID body_part_data_id = 0;      // PNAM
    uint8_t attack_reach = 0;          // RNAM
    float turning_speed = 0.0f;        // TNAM
    float base_scale = 0.0f;           // BNAM
    float foot_weight = 0.0f;          // WNAM
    uint32_t impact_material = 0;      // NAM4
    uint32_t sound_level = 0;          // NAM5
    FormID inherits_sounds_from = 0;   // CSCR
    FormID impact_dataset_id = 0;      // CNAM
    FormID melee_weapon_list_id = 0;   // LNAM
    std::vector<NPCFactionMembership> factions; // SNAM
    std::vector<std::pair<FormID, int32_t>> inventory_items; // CNTO
    std::vector<CreatureSoundGroup> sound_groups; // CSDT/CSDI/CSDC
};

struct ClassRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    std::string description;            // DESC
    struct AttributeWeights {
        int32_t strength = 1;
        int32_t intelligence = 1;
        int32_t willpower = 1;
        int32_t agility = 1;
        int32_t speed = 1;
        int32_t endurance = 1;
        int32_t personality = 1;
        int32_t luck = 1;
    };
    AttributeWeights primary_attributes; // CLAS - primary attributes
    AttributeWeights secondary_attributes;
    uint32_t skill_count = 0;
    std::vector<uint32_t> major_skills;  // CLAS - major skills
    std::vector<uint32_t> minor_skills;  // CLAS - minor skills
    std::vector<uint32_t> misc_skills;   // CLAS - misc skills
    uint32_t flags = 0;                 // CLAS - class flags
    uint32_t specialization = 0;        // CLAS - specialization
    uint32_t playable = 0;              // CLAS - playable
};

struct RaceRecord {
    struct ModelPart {
        uint32_t index = 0;
        ModelPath model_path;
        TexturePath icon_path;
        TexturePath message_icon_path;
        std::map<std::string, std::vector<uint8_t>> model_metadata;
    };

    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    std::string description;            // DESC
    struct AttributeBonuses {
        int32_t strength = 0;
        int32_t intelligence = 0;
        int32_t willpower = 0;
        int32_t agility = 0;
        int32_t speed = 0;
        int32_t endurance = 0;
        int32_t personality = 0;
        int32_t luck = 0;
    };
    AttributeBonuses attribute_bonuses; // RACE - attribute bonuses
    std::map<uint32_t, int32_t> skill_bonuses; // RACE - skill bonuses
    std::string male_body;              // BNAM - male body
    std::string female_body;            // BNAM - female body
    std::string male_hair;              // MNAM - male hair
    std::string female_hair;            // FNAM - female hair
    std::vector<FormID> powers;         // SPEL - racial powers
    std::vector<FormID> abilities;      // SPEL - racial abilities
    // FO3/FNV RACE body/head model collections grouped by sex.
    std::vector<ModelPart> male_head_parts;
    std::vector<ModelPart> female_head_parts;
    std::vector<ModelPart> male_body_parts;
    std::vector<ModelPart> female_body_parts;
    std::vector<FormID> hair_ids;
    std::vector<FormID> eye_ids;
    FormID male_default_hair_id = 0;
    FormID female_default_hair_id = 0;
    uint8_t male_hair_color = 0;
    uint8_t female_hair_color = 0;
    FormID male_voice_id = 0;
    FormID female_voice_id = 0;
    float male_height = 1.0f;
    float female_height = 1.0f;
    float male_weight = 0.0f;
    float female_weight = 0.0f;
    uint32_t race_flags = 0;
    std::vector<uint8_t> raw_data;
};

struct FactionRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    std::vector<std::string> ranks;     // RNAM - rank names
    int32_t flags = 0;                 // DATA - faction flags
    int32_t hidden = 0;                // DATA - hidden flag
    std::map<FormID, int32_t> relations; // RELA - faction relations
};

struct BirthsignRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    std::string description;            // DESC
    int32_t flags = 0;                 // DATA - flags
    std::vector<FormID> powers;         // SPEL - birthsign powers
    std::vector<FormID> abilities;      // SPEL - abilities
    TexturePath texture;                // TNAM - texture
};

// ─── GAME SYSTEMS ──────────────────────────────────────────────────────────

struct GMSTRecord {
    std::string editor_id;               // EDID
    enum Type { String, Integer, Float } type = String;
    std::string string_value;           // STRV
    int32_t int_value = 0;             // INTV
    float float_value = 0.0f;          // FLTV
};

struct GlobalRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    float value = 0.0f;               // DATA - global value
    uint8_t type = 'f';                // Type: 'f', 'l', 's'
};

struct SkillRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string description;            // DESC
    int32_t index = 0;                 // DATA - skill index
    int32_t specialization = 0;        // DATA - specialization
    int32_t attribute = 0;             // DATA - governing attribute
    float progress = 0.0f;             // DATA - progress value
};

struct MagicEffectRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    std::string description;            // DESC
    int32_t index = 0;                 // DATA - effect index
    int32_t flags = 0;                 // DATA - effect flags
    int32_t school = 0;                // DATA - magic school
    int32_t base_cost = 0;             // DATA - base cost
    int32_t associated_attribute = 0;   // DATA - associated attribute
    int32_t associated_skill = 0;      // DATA - associated skill
    float resistance = 0.0f;           // DATA - resistance
    float duration = 0.0f;             // DATA - duration
    float magnitude = 0.0f;            // DATA - magnitude
    float area = 0.0f;                // DATA - area
};

struct SpellEffect {
    FormID effect_id = 0;              // EFID - magic effect record
    std::vector<uint8_t> data;         // EFIT - game-specific effect fields
    std::vector<std::vector<uint8_t>> conditions; // CTDA - effect conditions
};

struct SpellRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    uint32_t type = 0;                 // SPIT - spell type
    uint32_t cost = 0;                 // SPIT - cost (unused by FO3/FNV)
    uint8_t flags = 0;                 // SPIT - flags
    std::vector<SpellEffect> effects;  // paired EFID/EFIT fields
    FormID script_id = 0;               // SCRI - attached script
    uint32_t level = 0;                // SPIT - level (unused by FO3/FNV)
};

struct EnchantmentRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    std::vector<SpellEffect> effects;  // paired EFID/EFIT fields
    uint32_t type = 0;                 // ENIT - enchantment type
    uint32_t charge = 0;               // ENIT - charge amount
    uint32_t cost = 0;                 // ENIT - enchantment cost
    uint8_t flags = 0;                 // ENIT - flags
};

// ─── DIALOGUE ──────────────────────────────────────────────────────────────

struct DialogueRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    int32_t type = 0;                  // DATA - dialogue type
    uint8_t flags = 0;                   // DATA - Fallout topic flags
    float priority = 0.0f;               // PNAM - Fallout topic priority
    std::vector<FormID> info_ids;       // INFO - info record IDs
    std::string display_name;           // FULL
};

struct DialogueInfoRecord {
    FormID form_id = 0;                  // FormID
    FormID quest_id = 0;                 // QSTI - owning quest
    FormID topic_id = 0;                 // TPIC - owning topic
    FormID previous_info = 0;           // PNAM - previous info
    FormID next_info = 0;               // NNAM - next info
    std::string result_script;          // SCPT - result script
    FormID cell = 0;                    // CNAM - cell
    FormID faction = 0;                 // FNAM - faction
    FormID actor = 0;                   // ANAM - actor
    FormID topic = 0;                   // TNAM - topic
    FormID sound = 0;                   // SNAM - sound
    std::string response_text;          // TRDT - response text
    std::string previous_text;          // PNAM - previous text
    uint8_t type = 0;                    // DATA - dialogue type
    uint8_t next_speaker = 0;             // DATA - Oblivion next speaker
    uint16_t flags = 0;                   // DATA - response flags (FO3/FNV 16-bit)
    std::vector<std::string> conditions; // CTDA - quest conditions
};

struct QuestLogEntry {
    uint8_t flags = 0;                  // QSDT - complete/fail flags
    std::string text;                   // CNAM - journal text
};

struct QuestStage {
    int16_t index = 0;                  // INDX - stage index
    std::vector<QuestLogEntry> entries; // QSDT/CNAM log entry collections
};

struct QuestObjective {
    int32_t index = 0;                  // QOBJ - objective index
    std::string description;            // NNAM - objective label
    std::vector<FormID> targets;         // QSTA - target references
};

struct QuestRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    FormID script_id = 0;                // SCRI - quest script
    TexturePath icon_path;               // ICON
    int32_t flags = 0;                 // DATA - quest flags
    int32_t priority = 0;              // DATA - priority
    float quest_delay = 0.0f;            // FO3/FNV DATA - delay
    std::vector<QuestStage> stages;      // INDX stages and journal log entries
    std::string quest_text;             // QSTN - quest text
    std::vector<QuestObjective> objectives;
    std::vector<SubRecord> source_subrecords; // Preserve unknown QUST fields for downstream resolvers.
};

// ─── SCRIPTING ─────────────────────────────────────────────────────────────

struct ScriptRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    uint32_t script_flags = 0;         // legacy compatibility field; TES4 SCHR has no flags
    uint32_t script_type = 0;          // SCHR - type
    uint32_t compiled_size = 0;        // SCHR - compiled bytecode size
    uint32_t num_variables = 0;        // DATA - variable count
    uint32_t num_refs = 0;             // DATA - reference count
    std::vector<uint8_t> header_data;  // SCHR - preserved raw header
    std::vector<uint8_t> bytecode;     // SCDA - compiled bytecode
    std::string source_code;           // SCTX - source code
    std::vector<std::string> variables; // SCVR - local variable names
    std::vector<std::vector<uint8_t>> variable_data; // SLSD - local variable metadata
    std::vector<FormID> references;     // SCRO - referenced FormIDs
    std::vector<SubRecord> source_subrecords; // Preserve unmodeled SCPT fields and ordering.
};

// ─── AUDIO ─────────────────────────────────────────────────────────────────

struct SoundRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    std::string display_name;           // FULL
    SoundPath sound_path;               // DATA - sound file path
    uint32_t flags = 0;                // DATA - sound flags
    uint32_t max_distance = 0;         // DATA - max distance
    uint32_t min_distance = 0;         // DATA - min distance
    float volume = 1.0f;               // DATA - volume
    uint32_t sound_type = 0;           // DATA - sound type
};

struct SoundGeneratorRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    uint32_t type = 0;                 // DATA - generator type
    uint32_t flags = 0;                // DATA - flags
    FormID sound_id = 0;                // SNAM - sound ID
    FormID creature_id = 0;             // CNAM - creature ID
    float volume = 1.0f;               // DATA - volume
};

// ─── TERRAIN ────────────────────────────────────────────────────────────────

struct LtexRecord {
    FormID form_id = 0;                  // FormID
    std::string editor_id;               // EDID
    TexturePath texture_path;           // ICON - direct Oblivion path; FO3 uses this for editor icon
    FormID texture_set_id = 0;           // TNAM - TES4-family TXST reference (Fallout)
    uint32_t flags = 0;                // DATA - flags
    uint32_t has_texture = 0;
};

struct LtexAtlasEntry {
    FormID ltex_id = 0;                 // LTEX record ID
    TexturePath texture_path;           // Path to texture file
    int32_t index = -1;                // Texture index in atlas
    int32_t atlas_x = 0;               // Position in atlas
    int32_t atlas_y = 0;
    int32_t atlas_width = 0;
    int32_t atlas_height = 0;
};

struct LtexAtlas {
    std::string name;
    int32_t width = 0;
    int32_t height = 0;
    std::vector<LtexAtlasEntry> entries;
    std::string output_path;
};

// ─── WORLD DATA ────────────────────────────────────────────────────────────

struct WorldData {
    // World Building
    std::vector<WorldspaceRecord> worldspaces;
    std::vector<CellRecord> cells;
    std::vector<LandRecord> lands;
    std::vector<TextureSetRecord> texture_sets;
    std::vector<RegionRecord> regions;
    std::vector<GrassRecord> grasses;
    std::vector<TreeRecord> trees;
    std::vector<WeatherRecord> weathers;
    std::vector<ClimateRecord> climates;
    std::vector<WaterRecord> waters;
    std::vector<PathgridRecord> pathgrids;
    std::vector<NavmeshRecord> navmeshes;
    std::vector<IdleAnimationRecord> idle_animations;
    std::vector<NoteRecord> notes;
    std::vector<TerminalRecord> terminals;
    std::vector<IdleMarkerRecord> idle_markers;
    std::vector<ActorValueInfoRecord> actor_value_info;
    std::vector<VoiceTypeRecord> voice_types;
    std::vector<AnimatedObjectRecord> animated_objects;
    std::vector<LtexRecord> ltex;
    
    // Objects
    std::vector<StaticRecord> statics;
    std::vector<StaticCollectionRecord> static_collections;
    std::vector<MovableStaticRecord> movable_statics;
    std::vector<FurnitureRecord> furniture;
    std::vector<ContainerRecord> containers;
    std::vector<DoorRecord> doors;
    std::vector<ActivatorRecord> activators;
    std::vector<LightRecord> lights;
    
    // Items
    std::vector<WeaponRecord> weapons;
    std::vector<AmmunitionRecord> ammunition;
    std::vector<ArmorRecord> armors;
    std::vector<ArmorAddonRecord> armor_addons;
    std::vector<EyesRecord> eyes;
    std::vector<HeadPartRecord> head_parts;
    std::vector<HairRecord> hairs;
    std::vector<ClothingRecord> clothings;
    std::vector<BookRecord> books;
    std::vector<AlchemyRecord> alchemies;
    std::vector<IngredientRecord> ingredients;
    std::vector<MiscRecord> misc_items;
    std::vector<LeveledListRecord> leveled_lists;
    std::vector<FormListRecord> form_lists;
    std::vector<KeyItemRecord> key_items;
    
    // Characters
    std::vector<NPCRecord> npcs;
    std::vector<CreatureRecord> creatures;
    std::vector<BodyPartDataRecord> body_part_data;
    std::vector<ImpactDatasetRecord> impact_datasets;
    std::vector<ImpactRecord> impacts;
    std::vector<ClassRecord> classes;
    std::vector<RaceRecord> races;
    std::vector<FactionRecord> factions;
    std::vector<BirthsignRecord> birthsigns;
    
    // Game Systems
    std::vector<GMSTRecord> gmst;
    std::vector<GlobalRecord> globals;
    std::vector<SkillRecord> skills;
    std::vector<MagicEffectRecord> magic_effects;
    std::vector<SpellRecord> spells;
    std::vector<EnchantmentRecord> enchantments;
    
    // Dialogue
    std::vector<DialogueRecord> dialogues;
    std::vector<DialogueInfoRecord> dialogue_infos;
    std::vector<QuestRecord> quests;
    
    // Scripting
    std::vector<ScriptRecord> scripts;

    // AI packages
    std::vector<PackageRecord> packages;
    
    // Audio
    std::vector<SoundRecord> sounds;
    std::vector<SoundGeneratorRecord> sound_generators;
    
    // Lookup maps
    std::map<FormID, WorldspaceRecord*> worldspaces_by_id;
    std::map<FormID, WeatherRecord*> weathers_by_id;
    std::map<FormID, ClimateRecord*> climates_by_id;
    std::map<FormID, WaterRecord*> waters_by_id;
    std::map<FormID, GrassRecord*> grasses_by_id;
    std::map<FormID, TreeRecord*> trees_by_id;
    std::map<FormID, CellRecord*> cells_by_id;
    std::map<std::string, CellRecord*> cells_by_editor_id;
    std::map<FormID, FormID> reference_parent_by_id; // REFR FormID -> containing CELL FormID
    std::map<std::string, LandRecord*> lands_by_grid;
    std::map<std::string, LandRecord*> lands_by_world_grid;
    std::map<FormID, LandRecord*> lands_by_id;
    std::map<FormID, LandRecord*> lands_by_cell_id;
    std::map<FormID, StaticRecord*> statics_by_id;
    std::map<FormID, StaticCollectionRecord*> static_collections_by_id;
    std::map<FormID, MovableStaticRecord*> movable_statics_by_id;
    std::map<FormID, FurnitureRecord*> furniture_by_id;
    std::map<FormID, NPCRecord*> npcs_by_id;
    std::map<FormID, RaceRecord*> races_by_id;
    std::map<FormID, WeaponRecord*> weapons_by_id;
    std::map<FormID, AmmunitionRecord*> ammunition_by_id;
    std::map<FormID, ArmorRecord*> armors_by_id;
    std::map<FormID, ArmorAddonRecord*> armor_addons_by_id;
    std::map<FormID, EyesRecord*> eyes_by_id;
    std::map<FormID, HeadPartRecord*> head_parts_by_id;
    std::map<FormID, HairRecord*> hairs_by_id;
    std::map<FormID, CreatureRecord*> creatures_by_id;
    std::map<FormID, BodyPartDataRecord*> body_part_data_by_id;
    std::map<FormID, ImpactDatasetRecord*> impact_datasets_by_id;
    std::map<FormID, ImpactRecord*> impacts_by_id;
    std::map<FormID, ContainerRecord*> containers_by_id;
    std::map<FormID, DoorRecord*> doors_by_id;
    std::map<FormID, ScriptRecord*> scripts_by_id;
    std::map<FormID, PackageRecord*> packages_by_id;
    std::map<FormID, LeveledListRecord*> leveled_lists_by_id;
    std::map<FormID, FormListRecord*> form_lists_by_id;
    std::map<FormID, KeyItemRecord*> key_items_by_id;
    
    // Coverage / counts
    size_t total_records = 0;
    size_t total_objects = 0;
    size_t total_items = 0;
    size_t total_characters = 0;
    // Record types seen in the source plugin that do not yet have a semantic
    // handler. Raw ESMReader records remain available to callers, so these
    // counters make TES4 coverage measurable without discarding data.
    std::map<std::string, size_t> unhandled_type_counts;
    
    // Game version info
    uint32_t version = 0;
    std::string author;
    std::string description;
    std::vector<std::string> masters;
};

} // namespace keening::tes4
