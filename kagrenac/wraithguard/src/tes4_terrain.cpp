#include <wraithguard/core/tes4_terrain.hpp>

#include <algorithm>
#include <cmath>
#include <map>

namespace wraithguard::tes4 {

TerrainQuadrantBlend resolve_land_quadrant_blend(
    const keening::tes4::LandRecord& land, uint8_t quadrant) {
    TerrainQuadrantBlend result;
    if (quadrant > 3) {
        ++result.invalid_vertex_indices;
        return result;
    }

    constexpr int grid_side = 33;
    constexpr int quadrant_span = 16;
    const int quadrant_x = static_cast<int>(quadrant % 2) * quadrant_span;
    const int quadrant_y = quadrant < 2 ? quadrant_span : 0;

    const keening::tes4::LandRecord::Layer* base = nullptr;
    std::vector<const keening::tes4::LandRecord::Layer*> overlays;
    for (const auto& layer : land.layers) {
        if (layer.quadrant != quadrant || layer.texture_id == 0) continue;
        if (!layer.alpha) {
            if (!base || layer.layer < base->layer) base = &layer;
        } else {
            overlays.push_back(&layer);
        }
    }
    std::stable_sort(overlays.begin(), overlays.end(), [](const auto* left, const auto* right) {
        return left->layer < right->layer;
    });
    const auto fallback_texture = base ? base->texture_id
        : land.textures.empty() ? keening::tes4::FormID{0} : land.textures.front();
    std::vector<keening::tes4::FormID> texture_order;
    if (fallback_texture != 0) texture_order.push_back(fallback_texture);
    for (const auto* overlay : overlays) {
        if (std::find(texture_order.begin(), texture_order.end(), overlay->texture_id) ==
            texture_order.end())
            texture_order.push_back(overlay->texture_id);
    }
    if (texture_order.size() > land_max_vertex_layers)
        texture_order.resize(land_max_vertex_layers);
    std::vector<std::map<uint16_t, float>> opacity_by_position;
    opacity_by_position.reserve(overlays.size());
    for (const auto* overlay : overlays) {
        auto& opacity = opacity_by_position.emplace_back();
        for (const auto& alpha : overlay->alpha_vertices) {
            if (alpha.position >= grid_side * grid_side || !std::isfinite(alpha.opacity)) {
                ++result.invalid_vertex_indices;
                continue;
            }
            opacity[alpha.position] = std::clamp(alpha.opacity, 0.0f, 1.0f);
        }
    }

    for (int local_y = 0; local_y <= quadrant_span; ++local_y) {
        for (int local_x = 0; local_x <= quadrant_span; ++local_x) {
            const auto local_index = static_cast<std::size_t>(local_y * 17 + local_x);
            const uint16_t grid_position = static_cast<uint16_t>(
                (quadrant_y + local_y) * grid_side + quadrant_x + local_x);
            std::map<keening::tes4::FormID, float> weights;
            if (fallback_texture != 0) weights[fallback_texture] = 1.0f;

            for (std::size_t overlay_index = 0; overlay_index < overlays.size(); ++overlay_index) {
                const auto& opacity_map = opacity_by_position[overlay_index];
                const auto opacity_it = opacity_map.find(grid_position);
                if (opacity_it == opacity_map.end() || opacity_it->second <= 0.0f) continue;
                const float opacity = opacity_it->second;
                const auto* overlay = overlays[overlay_index];
                for (auto& [texture_id, weight] : weights) {
                    (void)texture_id;
                    weight *= 1.0f - opacity;
                }
                weights[overlay->texture_id] += opacity;
            }

            std::array<float, land_max_vertex_layers> stable_weights{};
            float total = 0.0f;
            for (std::size_t slot = 0; slot < texture_order.size(); ++slot) {
                const auto weight = weights.find(texture_order[slot]);
                if (weight != weights.end() && weight->second > 0.00001f) {
                    stable_weights[slot] = weight->second;
                    total += weight->second;
                }
            }
            for (const auto& [texture_id, weight] : weights) {
                if (weight <= 0.00001f) continue;
                if (std::find(texture_order.begin(), texture_order.end(), texture_id) ==
                    texture_order.end())
                    ++result.truncated_vertex_layers;
            }
            if (total > 0.00001f) {
                for (std::size_t slot = 0; slot < texture_order.size(); ++slot) {
                    result.vertices[local_index].layers[slot] = {
                        texture_order[slot], stable_weights[slot] / total};
                }
            }
        }
    }
    return result;
}

TerrainMesh build_land_mesh(const keening::tes4::LandRecord& land) {
    TerrainMesh result;
    if (!land.has_heights) return result;
    if (land.heightmap.size() != land_grid_vertex_count) {
        result.status = TerrainMeshStatus::InvalidHeightCount;
        return result;
    }
    if (!std::all_of(land.heightmap.begin(), land.heightmap.end(),
                     [](float height) { return std::isfinite(height); })) {
        result.status = TerrainMeshStatus::NonFiniteHeight;
        return result;
    }

    result.vertices.reserve(land.heightmap.size());
    const float origin_x = static_cast<float>(land.grid_x) * land_cell_size;
    const float origin_y = static_cast<float>(land.grid_y) * land_cell_size;
    for (std::size_t row = 0; row < land_grid_vertex_side; ++row) {
        for (std::size_t column = 0; column < land_grid_vertex_side; ++column) {
            const auto height_index = row * land_grid_vertex_side + column;
            result.vertices.push_back({
                origin_x + static_cast<float>(column) * land_vertex_spacing,
                origin_y + static_cast<float>(row) * land_vertex_spacing,
                land.heightmap[height_index]
            });
        }
    }

    constexpr std::size_t quads_per_side = land_grid_vertex_side - 1;
    result.triangle_indices.reserve(quads_per_side * quads_per_side * 6);
    for (std::size_t row = 0; row < quads_per_side; ++row) {
        for (std::size_t column = 0; column < quads_per_side; ++column) {
            const auto a = static_cast<uint32_t>(row * land_grid_vertex_side + column);
            const auto b = a + 1;
            const auto c = a + static_cast<uint32_t>(land_grid_vertex_side);
            const auto d = c + 1;
            result.triangle_indices.insert(result.triangle_indices.end(), {a, b, c, b, d, c});
        }
    }
    result.status = TerrainMeshStatus::Ready;
    return result;
}

CellTerrain resolve_cell_terrain(const keening::tes4::WorldData& world,
                                 const keening::tes4::CellRecord& cell) {
    CellTerrain result;
    result.cell_id = cell.form_id;
    result.worldspace_id = cell.worldspace_id;
    result.grid_x = cell.grid_x;
    result.grid_y = cell.grid_y;

    const keening::tes4::LandRecord* land = nullptr;
    if (cell.land_id != 0) {
        const auto found = world.lands_by_id.find(cell.land_id);
        if (found != world.lands_by_id.end()) land = found->second;
    }
    if (!land) {
        const auto by_cell = world.lands_by_cell_id.find(cell.form_id);
        if (by_cell != world.lands_by_cell_id.end()) land = by_cell->second;
    }
    if (!land) {
        result.diagnostics.push_back(cell.land_id != 0
            ? "CELL LAND FormID is unresolved"
            : "CELL has no resolved LAND record");
        return result;
    }

    result.land_id = land->form_id;
    if (land->cell_id != 0 && land->cell_id != cell.form_id)
        result.diagnostics.push_back("LAND owning CELL does not match requested CELL");
    if (land->worldspace_id != 0 && cell.worldspace_id != 0 &&
        land->worldspace_id != cell.worldspace_id)
        result.diagnostics.push_back("LAND worldspace does not match requested CELL");
    result.mesh = build_land_mesh(*land);
    if (result.mesh.status != TerrainMeshStatus::Ready)
        result.diagnostics.push_back("LAND geometry is unavailable or invalid");
    for (uint8_t quadrant = 0; quadrant < result.quadrant_blends.size(); ++quadrant)
        result.quadrant_blends[quadrant] = resolve_land_quadrant_blend(*land, quadrant);

    std::map<keening::tes4::FormID, bool> used_texture_ids;
    for (const auto& quadrant : result.quadrant_blends) {
        for (const auto& vertex : quadrant.vertices) {
            for (const auto& layer : vertex.layers) {
                if (layer.texture_id != 0 && layer.weight > 0.0f)
                    used_texture_ids.try_emplace(layer.texture_id, true);
            }
        }
    }
    for (const auto& [texture_id, unused] : used_texture_ids) {
        (void)unused;
        const auto ltex = std::find_if(world.ltex.begin(), world.ltex.end(),
            [texture_id](const auto& candidate) { return candidate.form_id == texture_id; });
        if (ltex == world.ltex.end()) {
            result.diagnostics.push_back("LAND texture FormID " + std::to_string(texture_id) +
                                         " has no LTEX record");
            continue;
        }
        TerrainTextureBinding binding;
        binding.form_id = texture_id;
        binding.editor_id = ltex->editor_id;
        if (ltex->texture_set_id != 0) {
            const auto texture_set = std::find_if(world.texture_sets.begin(), world.texture_sets.end(),
                [&](const auto& candidate) { return candidate.form_id == ltex->texture_set_id; });
            if (texture_set != world.texture_sets.end())
                binding.texture_paths = texture_set->texture_paths;
        }
        if (binding.texture_paths.empty() && !ltex->texture_path.empty())
            binding.texture_paths.push_back(ltex->texture_path);
        if (binding.texture_paths.empty())
            result.diagnostics.push_back("LTEX FormID " + std::to_string(texture_id) +
                                         " has no resolved texture paths");
        result.terrain_textures.emplace(texture_id, std::move(binding));
    }
    return result;
}

} // namespace wraithguard::tes4
