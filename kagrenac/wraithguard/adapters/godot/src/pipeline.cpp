#include <wraithguard/core/model_assets.hpp>
/**
 * @file wraithguard/src/pipeline.cpp
 * @brief pipeline.
 */

// wraithguard/src/pipeline.cpp
#include "wraithguard/pipeline.hpp"
#include "wraithguard/resource_writer.hpp"
#include "wraithguard/scene_builder.hpp"
#include "wraithguard/export_layout.hpp"

#include <keening/game_reader.hpp>
#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/world_serializer.hpp>
#include <keening/plugin_binary.hpp>
#include <keening/plugin.hpp>
#include <keening/esm_reader.hpp>

#include <sunder/bsa_reader.hpp>
#include <sunder/asset_resolver.hpp>
#include <sunder/gltf_exporter.hpp>
#include <sunder/nif_converter.hpp>
#include <sunder/kf_converter.hpp>
#include <sunder/image_converter.hpp>
#include <sunder/bik_converter.hpp>
#include <wraithguard/world_scale.hpp>

#include <filesystem>
#include <iostream>
#include <algorithm>
#include <functional>
#include <set>
#include <cctype>
#include <map>
#include <fstream>
#include <unordered_set>
#include <cstdlib>
#include <iterator>

namespace fs = std::filesystem;

namespace wraithguard {

struct Pipeline::Impl {
    ConversionContext ctx;
    ConversionReport report;
    std::string error;
    keening::PluginDocument plugin;
    keening::tes3::WorldData world_data;
    bool world_data_loaded = false;
    sunder::BSAInfo bsa_info;
    bool bsa_info_loaded = false;
    std::vector<sunder::BSAInfo> bsa_archives;
    sunder::AssetResolver asset_resolver;
    bool asset_resolver_loaded = false;
    std::set<std::string> referenced_models;

    static std::string lower_copy(std::string value) {
        for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return value;
    }

    static std::string normalize_asset_path(std::string value) {
        value = wraithguard::normalize_asset_path(value);
        if (value.rfind("textures/", 0) == 0) value.erase(0, 9);
        return value;
    }

    void progress(float p, const std::string& stage) {
        ctx.report(p, stage);
    }

    bool clean_generated_output() {
        // Build modes own only the generated Kagrenac subtree. Never delete the
        // user's Data Files directory; it is an input, not an output.
        const fs::path root = ExportLayout::game_root(ctx);
        std::error_code ec;
        const std::vector<fs::path> generated = {
            root / ctx.identity.game_id,
            root / "scenes",
            root / "scripts",
            root / "addons" / "godowind",
            root / "project.godot"
        };
        for (const auto& path : generated) {
            fs::remove_all(path, ec);
            if (ec) { error = "Cannot clean generated output " + path.string() + ": " + ec.message(); return false; }
        }
        return true;
    }

    static std::string normalize_model_path(std::string value) {
        value = wraithguard::normalize_asset_path(value);
        if (value.rfind("meshes/", 0) == 0) value.erase(0, 7);
        return value;
    }

    void collect_referenced_models(const std::vector<std::string>& load_order) {
        referenced_models.clear();
        for (const auto& entry : load_order) {
            fs::path path = fs::path(ctx.data_files_root) / fs::path(entry).filename();
            keening::PluginDocument doc;
            if (!doc.load(path.string())) continue;
            for (const auto& record : doc.records()) {
                const auto* modl = record.find("MODL");
                if (!modl) continue;
                const std::string model = normalize_model_path(modl->as_string());
                if (!model.empty() && (model.ends_with(".nif") || model.ends_with(".kf")))
                    referenced_models.insert(model);
            }
        }
        for (const auto& record : plugin.records()) {
            const auto* modl = record.find("MODL");
            if (!modl) continue;
            const std::string model = normalize_model_path(modl->as_string());
            if (!model.empty() && (model.ends_with(".nif") || model.ends_with(".kf")))
                referenced_models.insert(model);
        }
    }

    bool parse_plugin() {
        progress(0.0f, "Parsing plugins...");

        // Prefer explicit multi-plugin load order (GOTY). Fall back to resolving
        // the primary plugin path against Data Files when load order is empty.
        std::error_code ec;
        if (!ctx.identity.plugin_path.empty()) {
            fs::path plugin_path(ctx.identity.plugin_path);
            if (!fs::is_regular_file(plugin_path, ec) && !ctx.data_files_root.empty()) {
                const fs::path candidate = fs::path(ctx.data_files_root) / plugin_path.filename();
                if (fs::is_regular_file(candidate, ec))
                    plugin_path = candidate;
            }
            if (fs::is_regular_file(plugin_path, ec)) {
                ctx.identity.plugin_path = plugin_path.string();
                ctx.identity.plugin_name = plugin_path.filename().string();
            }
        }

        // Resolve load order: context.plugin_load_order (GOTY / full install) or
        // primary plugin + masters (single-plugin / --plugin-only).
        std::vector<std::string> load_order;
        auto lower = [](std::string s) {
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        };
        if (!ctx.plugin_load_order.empty()) {
            for (const auto& entry : ctx.plugin_load_order) {
                fs::path p(entry);
                std::error_code ec;
                if (!p.is_absolute() || !fs::is_regular_file(p, ec))
                    p = fs::path(ctx.data_files_root) / fs::path(entry).filename();
                if (fs::is_regular_file(p, ec))
                    load_order.push_back(p.filename().string());
            }
        }
        if (load_order.empty()) {
            std::set<std::string> visited;
            std::function<void(const fs::path&)> append_chain = [&](const fs::path& path) {
                const std::string filename = path.filename().string();
                if (!visited.insert(lower(filename)).second) return;
                keening::PluginDocument dep;
                if (!dep.load(path.string())) {
                    report.warnings.push_back("Cannot read plugin " + filename + ": " + dep.error());
                    return;
                }
                for (const auto& master : dep.header().masters) {
                    fs::path master_path = fs::path(ctx.data_files_root) / fs::path(master.name).filename();
                    std::error_code ec;
                    if (fs::is_regular_file(master_path, ec)) append_chain(master_path);
                }
                load_order.push_back(filename);
            };
            if (!ctx.identity.plugin_path.empty())
                append_chain(fs::path(ctx.identity.plugin_path));
        }
        if (load_order.empty()) {
            error = "No plugins to parse (empty load order)";
            return false;
        }

        // Primary plugin document stays the last (or only) entry for .km layout.
        const fs::path primary_path = fs::path(ctx.data_files_root) / load_order.back();
        const fs::path primary_use = fs::is_regular_file(primary_path) ? primary_path
            : fs::path(ctx.identity.plugin_path);
        if (!plugin.load(primary_use.string())) {
            error = "Failed to load primary plugin: " + plugin.error();
            return false;
        }
        ctx.identity.plugin_path = primary_use.string();
        ctx.identity.plugin_name = primary_use.filename().string();

        // Layer every plugin in order into one WorldData (Morrowind → Tribunal → Bloodmoon).
        world_data = keening::tes3::WorldData{};
        size_t total_records = 0;
        size_t plugins_ok = 0;
        if (true) { // TES3 multi-plugin layering path
            keening::tes3::RecordParser parser;
            for (const auto& name : load_order) {
                fs::path path = fs::path(ctx.data_files_root) / name;
                std::error_code ec;
                if (!fs::is_regular_file(path, ec)) {
                    report.warnings.push_back("Missing plugin in load order: " + name);
                    continue;
                }
                keening::ESMReader reader;
                if (!reader.load(path.string())) {
                    error = "Failed to load plugin " + name + ": " + reader.last_error();
                    return false;
                }
                // First plugin seeds; subsequent layers overlay (same as runtime load_game).
                if (plugins_ok == 0) {
                    if (!parser.parse_all(reader, world_data)) {
                        error = "Failed to parse plugin into WorldData: " + name;
                        return false;
                    }
                } else {
                    if (!parser.parse_layer(reader, world_data)) {
                        error = "Failed to layer plugin into WorldData: " + name;
                        return false;
                    }
                }
                total_records += reader.get_records().size();
                ++plugins_ok;
                progress(static_cast<float>(plugins_ok) / static_cast<float>(load_order.size()),
                         "Parsed " + name);
            }
            if (plugins_ok == 0) {
                error = "No plugins could be parsed";
                return false;
            }
            if (!asset_resolver.build(ctx.data_files_root, load_order)) {
                error = "Failed to build asset resolver: " + asset_resolver.error();
                return false;
            }
            asset_resolver_loaded = true;
            for (const auto& warning : asset_resolver.archive_errors())
                report.warnings.push_back(warning);
            collect_referenced_models(load_order);
            bsa_archives = asset_resolver.archives();
            bsa_info_loaded = false;
        }
        world_data_loaded = true;
        report.records_written = total_records ? total_records : plugin.record_count();
        report.plugins_parsed = plugins_ok;
        progress(1.0f, "Parse complete (" + std::to_string(plugins_ok) + " plugins)");
        return true;
    }

    bool write_json() {
        progress(0.0f, "Writing partitioned plugin JSON...");
        const fs::path dir = fs::path(ExportLayout::json_dir(ctx));
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) { error = "Cannot create JSON directory: " + ec.message(); return false; }
        std::map<std::string, std::vector<const keening::ESMRecord*>> by_type;
        for (const auto& r : plugin.records()) by_type[r.type].push_back(&r);
        for (const auto& [type, records] : by_type) {
            std::ofstream f(dir / (type + ".json"));
            if (!f) { error = "Cannot write JSON partition for " + type; return false; }
            f << "{\n  \"format\": \"kagrenac.plugin-records.v1\",\n"
              << "  \"record_type\": \"" << type << "\",\n"
              << "  \"count\": " << records.size() << ",\n  \"records\": [\n";
            for (size_t i = 0; i < records.size(); ++i) {
                const auto* name = records[i]->find("NAME");
                std::string id = name ? name->as_string() : std::string{};
                for (char& c : id) if (c == '\\' || c == '"') c = '_';
                f << "    {\"id\":\"" << id << "\"}" << (i + 1 < records.size() ? "," : "") << "\n";
            }
            f << "  ]\n}\n";
        }
        std::ofstream manifest(dir / "manifest.json");
        if (!manifest) { error = "Cannot write JSON manifest"; return false; }
        manifest << "{\n  \"format\": \"kagrenac.plugin-json.v1\",\n  \"plugin\": \""
                 << ctx.identity.plugin_name << "\",\n  \"partitions\": [";
        bool first=true; for (const auto& [type, records] : by_type) { if(!first) manifest << ","; first=false; manifest << "\n    {\"type\":\"" << type << "\",\"count\":" << records.size() << ",\"file\":\"" << type << ".json\"}"; }
        manifest << "\n  ]\n}\n";
        progress(1.0f, "Partitioned JSON complete");
        return static_cast<bool>(manifest);
    }

    bool open_bsa() {
        if (bsa_info_loaded) return true;
        if (asset_resolver_loaded) {
            std::string wanted = ctx.bsa_path.empty()
                ? fs::path(ctx.identity.plugin_name).replace_extension(".bsa").filename().string()
                : fs::path(ctx.bsa_path).filename().string();
            auto it = std::find_if(asset_resolver.archives().begin(), asset_resolver.archives().end(),
                [&](const auto& info) { return fs::path(info.path).filename() == wanted; });
            if (it != asset_resolver.archives().end()) {
                bsa_info = *it;
                bsa_info_loaded = true;
                return true;
            }
            // A plugin is allowed to have no private BSA; its referenced assets
            // may live entirely in a declared master archive. Prefer the newest
            // matching dependency archive instead of falling back to an
            // arbitrary BSA.
            for (auto archive_it = asset_resolver.archives().rbegin();
                 archive_it != asset_resolver.archives().rend(); ++archive_it) {
                const std::string name = fs::path(archive_it->path).filename().string();
                const auto stem = fs::path(name).stem().string();
                if (std::any_of(plugin.header().masters.begin(), plugin.header().masters.end(),
                    [&](const auto& master) { return fs::path(master.name).stem() == stem; })) {
                    bsa_info = *archive_it;
                    bsa_info_loaded = true;
                    return true;
                }
            }
        }
        fs::path root(ctx.data_files_root);
        std::vector<fs::path> candidates;
        if (!ctx.bsa_path.empty()) candidates.emplace_back(ctx.bsa_path);
        if (!ctx.identity.plugin_name.empty())
            candidates.emplace_back(root / (fs::path(ctx.identity.plugin_name).stem().string() + ".bsa"));
        for (const auto& p : candidates) {
            std::error_code ec;
            if (!fs::is_regular_file(p, ec)) continue;
            auto info = sunder::BSAScanner::scan(p.string());
            if (info.type != sunder::BSAType::Unknown && info.error.empty() && !info.files.empty()) {
                bsa_info = std::move(info);
                bsa_info_loaded = true;
                return true;
            }
        }
        error = "No readable BSA for plugin: " + ctx.identity.plugin_name;
        return false;
    }

    bool copy_source_archives() {
        if (!asset_resolver_loaded || asset_resolver.archives().empty()) return true;
        const fs::path archive_output = fs::path(ExportLayout::data_files_root(ctx)) / "archives";
        std::error_code ec;
        fs::create_directories(archive_output, ec);
        if (ec) {
            error = "Cannot create original BSA output directory: " + ec.message();
            return false;
        }
        for (const auto& archive : asset_resolver.archives()) {
            const fs::path source(archive.path);
            const fs::path destination = archive_output / source.filename();
            if (fs::equivalent(source, destination, ec)) {
                ec.clear();
                continue;
            }
            ec.clear();
            if (fs::exists(destination, ec)) continue;
            ec.clear();
            fs::copy_file(source, destination, fs::copy_options::none, ec);
            if (ec) {
                error = "Cannot copy original BSA " + source.filename().string() + ": " + ec.message();
                return false;
            }
        }
        return true;
    }

    bool convert_textures() {
        if (ctx.filter.skip_textures || !asset_resolver_loaded) return true;
        progress(0.0f, "Converting referenced textures...");
        sunder::ImageConverter converter;
        size_t done = 0, failed = 0;
        std::set<std::string> referenced_textures;

        // Discover textures only from NIFs selected by MODL records. Never scan
        // every texture in every BSA merely because it exists.
        for (const auto& model : referenced_models) {
            if (!model.ends_with(".nif")) continue;
            std::vector<uint8_t> bytes;
            if (!asset_resolver.read("meshes/" + model, bytes)) continue;
            sunder::NIFConverter nif;
            sunder::NIFInfo info;
            if (!nif.parse(bytes, info)) continue;
            for (const auto& kv : info.texture_lookup) {
                const std::string rel = normalize_asset_path(kv.second.empty() ? kv.first : kv.second);
                if (!rel.empty()) referenced_textures.insert(rel);
            }
        }

        for (const auto& rel : referenced_textures) {
            std::vector<uint8_t> bytes;
            sunder::AssetSource source;
            if (!asset_resolver.read("textures/" + rel, bytes, &source)) {
                ++report.missing_assets;
                continue;
            }
            fs::path root_out = source.kind == sunder::AssetSource::Kind::Loose
                ? fs::path(ExportLayout::data_files_root(ctx)) / "textures"
                : fs::path(ExportLayout::data_files_root(ctx)) / source.archive / "textures";
            fs::path out = root_out / rel;
            out.replace_extension(".png");
            fs::create_directories(out.parent_path());
            if (fs::exists(out)) continue;
            if (converter.convert_to_png(bytes, out.string())) ++done;
            else ++failed;
        }
        // Inventory icons and book art are UI assets, not world textures. They
        // are intentionally converted as their own categories because Godot's
        // runtime needs them for menus/inventory/books. Unlike world textures,
        // this is a category-scoped conversion, not a BSA-wide mesh/texture scan.
        for (const char* category : {"icons", "bookart"}) {
            for (const auto& archive : asset_resolver.archives()) {
                for (const auto& entry : archive.files) {
                    std::string n = entry.name; std::replace(n.begin(), n.end(), '\\', '/');
                    std::string low = lower_copy(n);
                    const std::string prefix = std::string(category) + "/";
                    if (low.rfind(prefix, 0) != 0) continue;
                    const std::string ext = fs::path(n).extension().string();
                    const std::string e = lower_copy(ext);
                    if (!(e == ".dds" || e == ".tga" || e == ".png" || e == ".bmp" || e == ".jpg" || e == ".jpeg")) continue;
                    auto bytes = sunder::BSAScanner::extract(archive, entry.name);
                    if (bytes.empty()) continue;
                    fs::path out = fs::path(ExportLayout::data_files_root(ctx)) / fs::path(archive.path).filename() / category / fs::path(n.substr(prefix.size()));
                    out.replace_extension(".png");
                    fs::create_directories(out.parent_path());
                    if (!fs::exists(out) && converter.convert_to_png(bytes, out.string())) ++done;
                }
            }
            const fs::path loose = fs::path(ctx.data_files_root) / category;
            std::error_code image_ec;
            if (fs::is_directory(loose, image_ec)) {
                for (fs::recursive_directory_iterator it(loose, image_ec), end; it != end && !image_ec; it.increment(image_ec)) {
                    if (!it->is_regular_file(image_ec)) continue;
                    const std::string e = lower_copy(it->path().extension().string());
                    if (!(e == ".dds" || e == ".tga" || e == ".png" || e == ".bmp" || e == ".jpg" || e == ".jpeg")) continue;
                    auto rel = fs::relative(it->path(), loose, image_ec);
                    if (image_ec) continue;
                    std::ifstream in(it->path(), std::ios::binary);
                    if (!in) continue;
                    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
                    fs::path out = fs::path(ExportLayout::data_files_root(ctx)) / category / rel;
                    out.replace_extension(".png");
                    fs::create_directories(out.parent_path());
                    if (!fs::exists(out) && converter.convert_to_png(bytes, out.string())) ++done;
                }
            }
        }

        report.textures_converted += done;
        if (failed && !ctx.filter.continue_on_error) {
            error = "Texture conversion failures: " + std::to_string(failed);
            return false;
        }
        progress(1.0f, "Textures complete (" + std::to_string(done) + " referenced)");
        return true;
    }

    bool convert_nif() {
        if (ctx.filter.skip_nif || !asset_resolver_loaded) return true;
        progress(0.0f, "Converting referenced meshes...");
        size_t done = 0, failed = 0;

        for (const auto& model : referenced_models) {
            if (!model.ends_with(".nif")) continue;
            std::vector<uint8_t> bytes;
            sunder::AssetSource source;
            if (!asset_resolver.read("meshes/" + model, bytes, &source)) {
                ++report.missing_assets;
                ++failed;
                continue;
            }
            sunder::NIFConverter converter;
            sunder::NIFInfo info;
            if (!converter.parse(bytes, info)) {
                ++failed;
                report.failed_files.push_back(model);
                continue;
            }
            std::map<std::string, std::string> manifest;
            for (const auto& kv : info.texture_lookup) {
                const std::string rel = normalize_asset_path(kv.second.empty() ? kv.first : kv.second);
                if (rel.empty()) continue;
                sunder::AssetSource texture_source;
                std::vector<uint8_t> texture_bytes;
                if (!asset_resolver.read("textures/" + rel, texture_bytes, &texture_source)) {
                    ++report.missing_assets;
                    continue;
                }
                fs::path root_out = texture_source.kind == sunder::AssetSource::Kind::Loose
                    ? fs::path(ExportLayout::data_files_root(ctx)) / "textures"
                    : fs::path(ExportLayout::data_files_root(ctx)) / texture_source.archive / "textures";
                fs::path target = root_out / rel;
                target.replace_extension(".png");
                if (!fs::exists(target)) {
                    sunder::ImageConverter image_converter;
                    fs::create_directories(target.parent_path());
                    if (!image_converter.convert_to_png(texture_bytes, target.string())) {
                        ++report.missing_assets;
                        continue;
                    }
                }
                std::error_code rec;
                const std::string uri = fs::relative(target, fs::path(ExportLayout::game_root(ctx)), rec).generic_string();
                if (!rec) {
                    manifest[kv.first] = "res://" + uri;
                    if (!kv.second.empty()) manifest[kv.second] = "res://" + uri;
                }
            }
            converter.set_texture_manifest(manifest);

            fs::path root_out = source.kind == sunder::AssetSource::Kind::Loose
                ? fs::path(ExportLayout::data_files_root(ctx)) / "meshes"
                : fs::path(ExportLayout::data_files_root(ctx)) / source.archive / "meshes";
            fs::path out = root_out / model;
            out.replace_extension(".gltf");
            fs::create_directories(out.parent_path());
            sunder::NIFConversionOptions conversion_options;
            conversion_options.unit_scale = wraithguard::tes3_to_godot;
            if (converter.to_gltf(info, out.string(), nullptr, conversion_options)) ++done;
            else { ++failed; report.failed_files.push_back(model); }
        }
        report.meshes_converted += done;
        if (failed && !ctx.filter.continue_on_error) {
            error = "Mesh conversion failures: " + std::to_string(failed);
            return false;
        }
        progress(1.0f, "Meshes complete (" + std::to_string(done) + " referenced)");
        return true;
    }

    bool convert_kf() {
        if (ctx.filter.skip_nif || !asset_resolver_loaded) return true;
        progress(0.0f, "Converting referenced animations...");
        size_t done = 0, failed = 0;
        for (const auto& model : referenced_models) {
            if (!model.ends_with(".kf")) continue;
            std::vector<uint8_t> bytes;
            sunder::AssetSource source;
            if (!asset_resolver.read("meshes/" + model, bytes, &source)) {
                ++report.missing_assets;
                ++failed;
                report.failed_files.push_back(model);
                continue;
            }
            sunder::KFConverter converter;
            sunder::KFInfo animation;
            if (!converter.parse(bytes, animation)) {
                ++failed;
                report.failed_files.push_back(model + ": " + converter.last_error());
                continue;
            }
            fs::path root_out = source.kind == sunder::AssetSource::Kind::Loose
                ? fs::path(ExportLayout::data_files_root(ctx)) / "meshes"
                : fs::path(ExportLayout::data_files_root(ctx)) / source.archive / "meshes";
            fs::path output = root_out / model;
            output.replace_extension(".anim.gltf");
            fs::create_directories(output.parent_path());
            if (converter.to_gltf(animation, output.string())) ++done;
            else {
                ++failed;
                report.failed_files.push_back(model + ": " + converter.last_error());
            }
        }
        report.animations_converted += done;
        if (failed && !ctx.filter.continue_on_error) {
            error = "Animation conversion failures: " + std::to_string(failed);
            return false;
        }
        progress(1.0f, "Animations complete (" + std::to_string(done) + " referenced)");
        return true;
    }

    bool convert_audio() {
        if (ctx.filter.skip_sounds) return true;
        progress(0.0f, "Copying audio...");
        size_t copied = 0;
        const auto copy_file = [&](const fs::path& src, const fs::path& dst) {
            std::error_code ec;
            fs::create_directories(dst.parent_path(), ec);
            if (ec) return false;
            return fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec) && !ec;
        };
        std::error_code ec;
        for (const char* folder : {"Music", "Sound"}) {
            fs::path root = fs::path(ctx.data_files_root) / folder;
            if (!fs::is_directory(root, ec)) continue;
            for (fs::recursive_directory_iterator it(root, ec), end; it != end && !ec; it.increment(ec)) {
                if (!it->is_regular_file(ec)) continue;
                fs::path rel = fs::relative(it->path(), root, ec); if (ec) continue;
                const std::string bucket = std::string(folder) == "Music" ? "music" : "sound";
                if (copy_file(it->path(), fs::path(ExportLayout::data_files_root(ctx)) / bucket / rel)) ++copied;
            }
        }
        // BSA audio remains archive-scoped and is copied in-memory to avoid a
        // raw extraction pass.
        if (asset_resolver_loaded) {
            for (const auto& archive : asset_resolver.archives()) {
                for (const auto& entry : archive.files) {
                    std::string n = entry.name; std::replace(n.begin(), n.end(), '\\', '/');
                    std::string low=n; for(char& c:low)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    const bool sound = low.rfind("sound/",0)==0 || low.rfind("music/",0)==0;
                    if (!sound) continue;
                    auto bytes=sunder::BSAScanner::extract(archive,entry.name); if(bytes.empty()) continue;
                    const std::string bucket = low.rfind("music/",0)==0 ? "music" : "sound";
                    const std::string prefix = bucket + "/";
                    fs::path out=fs::path(ExportLayout::data_files_root(ctx))/fs::path(archive.path).filename()/prefix/fs::path(n.substr(prefix.size()));
                    fs::create_directories(out.parent_path()); std::ofstream f(out,std::ios::binary); if(f){f.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())); if(f)++copied;}
                }
            }
        }
        report.audio_copied += copied;
        progress(1.0f, "Audio complete");
        return true;
    }

    bool convert_video() {
        progress(0.0f, "Converting UI media...");
        // Splash is a loose UI asset category and intentionally belongs in a
        // baked Godot project. It is never touched by streamed mode because
        // this stage is not part of the streamed stage graph.
        {
            const fs::path splash = fs::path(ctx.data_files_root) / "Splash";
            std::error_code splash_ec;
            if (fs::is_directory(splash, splash_ec)) {
                sunder::ImageConverter image_converter;
                for (fs::recursive_directory_iterator it(splash, splash_ec), end; it != end && !splash_ec; it.increment(splash_ec)) {
                    if (!it->is_regular_file(splash_ec)) continue;
                    const std::string ext = lower_copy(it->path().extension().string());
                    if (!(ext == ".dds" || ext == ".tga" || ext == ".png" || ext == ".bmp" || ext == ".jpg" || ext == ".jpeg")) continue;
                    std::ifstream in(it->path(), std::ios::binary);
                    if (!in) continue;
                    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
                    auto rel = fs::relative(it->path(), splash, splash_ec);
                    if (splash_ec) continue;
                    fs::path out = fs::path(ExportLayout::splash_dir(ctx)) / rel;
                    out.replace_extension(".png");
                    fs::create_directories(out.parent_path());
                    if (!fs::exists(out)) image_converter.convert_to_png(bytes, out.string());
                }
            }
        }
        if (ctx.filter.skip_videos || !asset_resolver_loaded) {
            progress(1.0f, "UI media complete");
            return true;
        }
        const auto& archives = asset_resolver.archives();
        const bool has_video = std::any_of(archives.begin(), archives.end(), [](const auto& archive) {
            return std::any_of(archive.files.begin(), archive.files.end(), [](const auto& entry) {
                const std::string name = lower_copy(entry.name);
                return name.ends_with(".bik") || name.ends_with(".bk2");
            });
        });
        if (!has_video) {
            progress(1.0f, "UI media complete");
            return true;
        }
        sunder::BikConverter converter;
        if (!converter.is_available()) { error = "Video conversion requires FFmpeg"; return false; }
        size_t done = 0;
        for (const auto& archive : archives) {
            for (const auto& e : archive.files) {
                std::string n=e.name; std::replace(n.begin(),n.end(),'\\','/');
                std::string low=n; for(char& c:low)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!(low.ends_with(".bik") || low.ends_with(".bk2"))) continue;
                auto bytes=sunder::BSAScanner::extract(archive,e.name); if(bytes.empty()) continue;
                fs::path out=fs::path(ExportLayout::data_files_root(ctx))/fs::path(archive.path).filename()/fs::path(n);
                out.replace_extension(".ogv"); fs::create_directories(out.parent_path());
                fs::path tmp=fs::temp_directory_path()/("kagrenac_"+std::to_string(bytes.size())+".bik");
                { std::ofstream tf(tmp,std::ios::binary); if(!tf) continue; tf.write((const char*)bytes.data(),bytes.size()); }
                if(converter.convert_to_ogv(tmp.string(),out.string())) ++done;
                std::error_code ec; fs::remove(tmp,ec);
            }
        }
        report.videos_converted += done;
        progress(1.0f, "UI media complete");
        return true;
    }

    bool convert_terrain() {
    progress(0.0f, "Converting terrain...");
    
    if (world_data.lands.empty()) {
        progress(1.0f, "No terrain data");
        return true;
    }
    
    // Use GLTFExporter from Sunder
    sunder::tes3::GLTFExportOptions options;
    options.use_world_space = true;
    options.include_normals = true;
    options.include_uvs = true;
    // Match horizontal terrain dimensions and Godowind's live terrain scale.
    options.unit_scale = wraithguard::tes3_to_godot;
    options.embed_buffers = true;
    
    sunder::tes3::GLTFExporter exporter;
    std::vector<sunder::tes3::LandTile> lands;
    lands.reserve(world_data.lands.size());
    
    for (const auto& src : world_data.lands) {
        sunder::tes3::LandTile dst;
        dst.grid_x = src.grid_x;
        dst.grid_y = src.grid_y;
        dst.flags = src.flags;
        dst.height_offset = src.height_offset;
        dst.heights = src.heights;
        dst.normals = src.normals;
        
        // Handle colors with proper type conversion
        if (!src.colors.empty()) {
            dst.colors.clear();
            dst.colors.reserve(src.colors.size());
            for (const auto& c : src.colors) {
                dst.colors.push_back(static_cast<uint32_t>(c));
            }
            dst.has_colors = src.has_colors;
        }
        
        // Handle texture_indices with proper type conversion
        if (!src.texture_indices.empty()) {
            dst.texture_indices.clear();
            dst.texture_indices.reserve(src.texture_indices.size());
            for (const auto& idx : src.texture_indices) {
                dst.texture_indices.push_back(static_cast<uint16_t>(idx));
            }
            dst.has_textures = src.has_textures;
        }
        
        // Handle world_map with proper type conversion (int8_t -> uint8_t)
        if (!src.world_map.empty()) {
            dst.world_map.clear();
            dst.world_map.reserve(src.world_map.size());
            for (const auto& val : src.world_map) {
                dst.world_map.push_back(static_cast<uint8_t>(val));
            }
            dst.has_world_map = src.has_world_map;
        }
        
        // Copy remaining fields
        dst.has_heights = src.has_heights;
        dst.has_normals = src.has_normals;
        dst.heightmap = src.heightmap;
        
        lands.push_back(std::move(dst));
    }
    
    // Export individual land tiles
    std::string terrain_dir = ExportLayout::terrain_land_dir(ctx);
    if (!exporter.export_lands(lands, terrain_dir, options)) {
        error = "Failed to export terrain tiles";
        return false;
    }
    
    progress(1.0f, "Terrain complete");
    return true;
}

    bool write_tres() {
        progress(0.0f, "Writing Godot resources...");
        ResourceWriter writer(ctx);
        if (!writer.write_plugin_header(plugin.reader())) {
            error = writer.error();
            return false;
        }
        // The .km/.kp file is the canonical lossless plugin payload. Godot
        // resources are indexes/projections and must never become the source of truth.
        {
            keening::PluginBinarySerializer serializer;
            const std::string ext = fs::path(ctx.identity.plugin_name).extension().string();
            const std::string binary_ext = (lower_copy(ext) == ".esp") ? ".kp" : ".km";
            const fs::path out = fs::path(ExportLayout::plugin_root(ctx)) /
                                 (fs::path(ctx.identity.plugin_name).stem().string() + binary_ext);
            if (!serializer.write_plugin(ctx.identity.plugin_path, out.string())) {
                error = "Failed to write canonical plugin binary: " + out.string();
                return false;
            }
        }
        if (!writer.write_world_data(world_data)) {
            error = writer.error();
            return false;
        }
        // Keep resource generation deterministic and partitioned by record type.
        std::set<std::string> types;
        for (const auto& record : plugin.records()) types.insert(record.type);
        for (const auto& type : types) {
            const auto records = plugin.records_of_type(type);
            if (records.empty()) continue;
            // The canonical .km/.kp file already contains the exact record
            // bytes. The Godot resource is only a compact typed index; never
            // duplicate every record into a second file tree.
            if (!writer.write_record_list(type, records)) {
                error = writer.error();
                return false;
            }
        }
        progress(1.0f, "Godot resources complete");
        return true;
    }

    bool deploy_godowind_extension(const fs::path& addons) {
        const fs::path bin = addons / "bin";
        std::error_code ec;
        fs::create_directories(bin, ec);
        if (ec) { error = "Cannot create Godowind extension directory: " + ec.message(); return false; }

        fs::path addon_source;
#ifdef KAGRENAC_GODOWIND_ADDON_SOURCE
        addon_source = fs::path(KAGRENAC_GODOWIND_ADDON_SOURCE);
#endif
        fs::path addon_staged;
#ifdef KAGRENAC_GODOWIND_ADDON_STAGED
        addon_staged = fs::path(KAGRENAC_GODOWIND_ADDON_STAGED);
#endif

        const fs::path descriptor = addon_staged / "godowind.gdextension";
        fs::copy_file(descriptor, addons / "godowind.gdextension",
                      fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "Cannot install configured Godowind descriptor: " + ec.message();
            return false;
        }

        if (!addon_source.empty() && fs::is_directory(addon_source)) {
            std::error_code walk_ec;
            for (auto it = fs::recursive_directory_iterator(addon_source, walk_ec);
                 it != fs::recursive_directory_iterator(); it.increment(walk_ec)) {
                if (walk_ec || !it->is_regular_file(walk_ec)) continue;
                const fs::path rel = fs::relative(it->path(), addon_source, walk_ec);
                if (walk_ec) continue;
                const std::string generic = rel.generic_string();
                if (generic.size() >= 3 && generic.ends_with(".in")) continue;
                if (generic.rfind("bin/", 0) == 0) continue;
                const fs::path dest = addons / rel;
                fs::create_directories(dest.parent_path(), ec);
                fs::copy_file(it->path(), dest, fs::copy_options::overwrite_existing, ec);
                if (ec) {
                    error = "Cannot install Godowind addon file " + generic + ": " + ec.message();
                    return false;
                }
                ec.clear();
            }
        }

        // Collect candidate paths for the built Godowind shared library.
        // Vivec is expected to install this into the Godot project; we search
        // compile-time path, env, next to the running binary, and common build dirs.
        std::vector<fs::path> candidates;
        auto add_cand = [&](fs::path p) {
            if (p.empty()) return;
            candidates.push_back(std::move(p));
        };
        if (const char* env = std::getenv("KAGRENAC_GODOWIND_LIBRARY")) {
            if (*env) add_cand(env);
        }
#ifdef KAGRENAC_GODOWIND_LIBRARY_PATH
        add_cand(KAGRENAC_GODOWIND_LIBRARY_PATH);
#endif
        // Paths relative to the running vivec binary (Linux /proc/self/exe).
#if defined(__linux__)
        {
            std::error_code lec;
            fs::path self = fs::read_symlink("/proc/self/exe", lec);
            if (!lec && !self.empty()) {
                const fs::path dir = self.parent_path();
                for (const char* name : {
                    "libgodowind.android.arm64.so", "libgodowind.so", "godowind.dll", "libgodowind.dylib"}) {
                    add_cand(dir / name);
                    add_cand(dir / "godowind" / name);
                    add_cand(dir.parent_path() / "godowind" / name);
                    add_cand(dir.parent_path() / "lib" / name);
                }
                // Typical out-of-tree: <build>/vivec/vivec and <build>/godowind/libgodowind*.so
                add_cand(dir.parent_path() / "godowind" / "libgodowind.android.arm64.so");
                add_cand(dir.parent_path() / "godowind" / "libgodowind.so");
            }
        }
#endif
        // CWD / install tree fallbacks
        for (const char* name : {
            "libgodowind.android.arm64.so", "libgodowind.so", "godowind.dll", "libgodowind.dylib"}) {
            add_cand(fs::path(".") / name);
            add_cand(fs::path(".") / "godowind" / name);
            for (const char* platform : {"linux-x86_64", "android-armv8", "wasm"}) {
                for (const char* root : {"_build", "_prefix"}) {
                    const auto prefix = fs::path(root) / platform;
                    add_cand(prefix / "lib" / name);
                    add_cand(prefix / "bin" / name);
                    add_cand(prefix / "share" / "godowind" / "addons" / "godowind" / "bin" / name);
                }
            }
        }

        fs::path selected;
        for (const auto& candidate : candidates) {
            std::error_code file_ec;
            if (fs::is_regular_file(candidate, file_ec)) {
                selected = fs::weakly_canonical(candidate, file_ec);
                if (file_ec) selected = candidate;
                break;
            }
        }
        if (selected.empty()) {
            error = "Godowind GDExtension library was not found. Rebuild with "
                    "ENABLE_GODOT=ON so libgodowind is produced, or set "
                    "KAGRENAC_GODOWIND_LIBRARY to the full path of the .so "
                    "before running build-all --stream.";
            return false;
        }

        const std::string fname = selected.filename().string();
        const fs::path ffmpeg = selected.parent_path() / "libffmpeg.so";
        bool android = fname.find("android") != std::string::npos;
#ifdef __ANDROID__
        android = true;
#endif
        const char* library_name = android ? "libgodowind.android.arm64.so"
            : selected.extension() == ".dll" ? "godowind.dll"
            : selected.extension() == ".dylib" ? "libgodowind.dylib" : "libgodowind.so";
        fs::copy_file(selected, bin / library_name, fs::copy_options::overwrite_existing, ec);
        if (!ec && android && fs::is_regular_file(ffmpeg))
            fs::copy_file(ffmpeg, bin / "libffmpeg.so", fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "Cannot install Godowind extension: " + ec.message();
            return false;
        }

        std::ofstream readme(addons / "README.md");
        if (readme) {
            readme << "# Godowind\n\n"
                   << "GDExtension installed from:\n\n"
                   << "    " << selected.string() << "\n\n"
                   << "Open this Godot project, export APK (Android) or run the editor.\n"
                   << "Stream mode: pick Morrowind Data Files in the in-game menu.\n";
        }
        std::cout << "Installed Godowind GDExtension from:\n  " << selected
                  << "\n  -> " << bin << "\n";
        return true;
    }

    bool write_project_file() {
        const fs::path root = fs::path(ExportLayout::game_root(ctx));
        const fs::path project = root / "project.godot";
        std::error_code ec; fs::create_directories(root, ec);
        if (ec) { error = "Cannot create Godot project root: " + ec.message(); return false; }
        std::ofstream f(project);
        if (!f) { error = "Cannot write " + project.string(); return false; }
        const std::string main_scene = (ctx.build_mode == BuildMode::GodotStream)
            ? "res://scenes/main.tscn"
            : "res://data_files/" + ctx.identity.game_id + "/" + ctx.identity.plugin_name + "/scenes/world.tscn";
        f << "config_version=5\n\n[application]\nconfig/name=\"Kagrenac "
          << ctx.identity.plugin_name << "\"\nrun/main_scene=\"" << main_scene << "\"\n\n"
          << "[display]\nwindow/size/viewport_width=1280\nwindow/size/viewport_height=720\n\n"
          << "[rendering]\nrenderer/rendering_method=\"gl_compatibility\"\n"
          << "textures/vram_compression/import_etc2_astc=true\n"
          << "renderer/rendering_method.mobile=\"gl_compatibility\"\n";
        return static_cast<bool>(f);
    }

    bool write_project_shell() {
        const fs::path root = ExportLayout::game_root(ctx);
        const fs::path scripts = root / "scripts";
        const fs::path scenes = root / "scenes";
        const fs::path addons = root / "addons" / "godowind";
        std::error_code ec;
        fs::create_directories(scripts, ec);
        fs::create_directories(scenes, ec);
        fs::create_directories(addons, ec);
        if (ec) { error = "Cannot create Godot project shell: " + ec.message(); return false; }

        std::ofstream script(scripts / "kagrenac_main.gd");
        if (!script) { error = "Cannot write generated main script"; return false; }
        if (ctx.build_mode == BuildMode::GodotStream) {
            script << R"GDSCRIPT(extends Node3D

@export_dir var install_path: String = "${DATA_FILES_PATH}"
@export var starting_cell: String = "Seyda Neen, Census and Excise Office"

@onready var cells: Node3D = $World/Cells
@onready var terrain: Node3D = $World/Terrain
@onready var menu: Control = $Menu
@onready var status_label: Label = $Menu/Panel/Margin/VBox/Status
@onready var install_path_edit: LineEdit = $Menu/Panel/Margin/VBox/InstallRow/InstallPath
@onready var plugin_list: ItemList = $Menu/Panel/Margin/VBox/PluginList
@onready var game_choice: OptionButton = $Menu/Panel/Margin/VBox/GameRow/GameChoice
@onready var mode_choice: OptionButton = $Menu/Panel/Margin/VBox/ModeRow/ModeChoice
@onready var file_dialog: FileDialog = $InstallDialog

var runtime: GodowindRuntime
var current_cell: Node3D
var settings := ConfigFile.new()

func _ready() -> void:
    runtime = GodowindRuntime.new()
    add_child(runtime)
    $Menu/Panel/Margin/VBox/InstallRow/Browse.pressed.connect(_browse_install)
    $Menu/Panel/Margin/VBox/PluginRow/RefreshPlugins.pressed.connect(_refresh_plugins)
    $Menu/Panel/Margin/VBox/ActionRow/Start.pressed.connect(_start_game)
    $Menu/Panel/Margin/VBox/ActionRow/Reload.pressed.connect(_reload_game)
    $Menu/Panel/Margin/VBox/ActionRow/Exit.pressed.connect(_exit_game)
    $Menu/Panel/Margin/VBox/LoadTerrain.pressed.connect(_load_terrain)
    file_dialog.dir_selected.connect(_install_selected)
    game_choice.add_item("Morrowind (TES3)", 0)
    game_choice.add_item("Oblivion (planned)", 1)
    game_choice.select(0)
    game_choice.set_item_disabled(1, true)
    mode_choice.add_item("Stream from install (recommended)", 0)
    mode_choice.add_item("Baked project (build with Vivec)", 1)
    mode_choice.add_item("Hybrid project (build with Vivec)", 2)
    mode_choice.select(0)
    mode_choice.set_item_disabled(1, true)
    mode_choice.set_item_disabled(2, true)
    if settings.load("user://godowind.cfg") == OK:
        install_path = settings.get_value("game", "morrowind_install", install_path)
    install_path_edit.text = install_path
    _refresh_plugins()
    status_label.text = "Stream mode: select an install and plugins, then Start."

func _browse_install() -> void:
    file_dialog.current_path = install_path_edit.text
    file_dialog.popup_centered_ratio(0.85)

func _install_selected(path: String) -> void:
    install_path = path
    install_path_edit.text = path
    settings.set_value("game", "morrowind_install", path)
    settings.save("user://godowind.cfg")
    _refresh_plugins()

func _refresh_plugins() -> void:
    plugin_list.clear()
    install_path = install_path_edit.text.strip_edges()
    if install_path.is_empty():
        status_label.text = "Choose the Morrowind installation folder first."
        return
    runtime.set_data_files(install_path)
    var plugins: PackedStringArray = runtime.scan_plugins()
    var saved_plugins: PackedStringArray = settings.get_value("game", "selected_plugins", PackedStringArray())
    var base_index := -1
    var selected_saved := false
    for plugin in plugins:
        var index := plugin_list.add_item(plugin)
        if plugin.to_lower() == "morrowind.esm":
            base_index = index
        if saved_plugins.has(plugin):
            plugin_list.select(index)
            selected_saved = true
    if not selected_saved and base_index >= 0:
        plugin_list.select(base_index)
    if base_index >= 0:
        status_label.text = "Morrowind.esm is selected. Select Tribunal, Bloodmoon, or add-ons as needed."
    elif plugins.is_empty():
        status_label.text = "No plugins found. Select the game folder or its Data Files folder."
    else:
        status_label.text = "Morrowind.esm was not found in this install."

func _selected_plugins() -> PackedStringArray:
    var selected := PackedStringArray()
    for index in plugin_list.get_selected_items():
        selected.append(plugin_list.get_item_text(index))
    return selected

func _start_game() -> void:
    if game_choice.selected != 0:
        status_label.text = "Oblivion support is planned; Morrowind streaming is available now."
        return
    if mode_choice.selected != 0:
        status_label.text = "This shell is built for Stream mode. Use Vivec for baked or hybrid builds."
        return
    install_path = install_path_edit.text.strip_edges()
    if install_path.is_empty():
        status_label.text = "Select the Morrowind installation folder first."
        return
    settings.set_value("game", "morrowind_install", install_path)
    settings.set_value("game", "selected_plugins", _selected_plugins())
    settings.save("user://godowind.cfg")
    status_label.text = "Loading selected plugins and their masters..."
    runtime.set_data_files(install_path)
    if not runtime.load_game(_selected_plugins()):
        status_label.text = runtime.get_last_error()
        return
    runtime.unload_cells()
    current_cell = runtime.load_cell_into(starting_cell, cells)
    if current_cell == null:
        status_label.text = runtime.get_last_error()
        return
    var center: Vector3 = current_cell.get_meta("kagrenac_center", Vector3.ZERO)
    $World/Camera3D.global_position = center + Vector3(0, 1.7, 3.7)
    $World/Camera3D.look_at(center, Vector3.UP)
    menu.visible = false
    status_label.text = "Loaded: " + starting_cell

func _load_terrain() -> void:
    if runtime == null or not runtime.is_ready():
        status_label.text = "Start the game before loading terrain."
        return
    var gx := int($Menu/Panel/Margin/VBox/TerrainRow/GridX.text)
    var gy := int($Menu/Panel/Margin/VBox/TerrainRow/GridY.text)
    var tile: Node3D = runtime.load_terrain(gx, gy, terrain)
    if tile == null:
        status_label.text = runtime.get_last_error()
        return
    status_label.text = "Loaded terrain %d_%d" % [gx, gy]
    menu.visible = false

func _reload_game() -> void:
    runtime.unload_cells()
    current_cell = null
    menu.visible = true
    _refresh_plugins()
    _start_game()

func _exit_game() -> void:
    get_tree().quit()
)GDSCRIPT";
        } else {
            script << R"GDSCRIPT(extends Node3D

@export var world_scene: PackedScene

func _ready() -> void:
    if world_scene != null:
        add_child(world_scene.instantiate())
)GDSCRIPT";
        }

        script.flush();
        // Replace the placeholder with the workspace's active Data Files path.
        {
            std::ifstream in(scripts / "kagrenac_main.gd");
            std::string text((std::istreambuf_iterator<char>(in)), {});
            const std::string placeholder = "${DATA_FILES_PATH}";
            std::string value = ctx.data_files_root;
            std::string escaped;
            for (char c : value) { if (c == '\\' || c == '"') escaped.push_back('\\'); escaped.push_back(c); }
            size_t pos = text.find(placeholder);
            if (pos != std::string::npos) text.replace(pos, placeholder.size(), escaped);
            std::ofstream out_script(scripts / "kagrenac_main.gd", std::ios::trunc);
            out_script << text;
        }

        std::ofstream scene(scenes / "main.tscn");
        if (!scene) { error = "Cannot write generated main scene"; return false; }
        if (ctx.build_mode == BuildMode::GodotStream) {
            scene << R"TSCN([gd_scene load_steps=4 format=3]

[ext_resource type="Script" path="res://scripts/kagrenac_main.gd" id="1_script"]

[sub_resource type="Environment" id="Environment_main"]
background_mode = 1
background_color = Color(0.04, 0.05, 0.07, 1)
ambient_light_source = 3
ambient_light_color = Color(0.55, 0.55, 0.55, 1)
ambient_light_energy = 0.8

[sub_resource type="StyleBoxFlat" id="Style_panel"]
bg_color = Color(0.03, 0.03, 0.04, 0.9)
border_width_left = 2
border_width_top = 2
border_width_right = 2
border_width_bottom = 2
corner_radius_top_left = 8
corner_radius_top_right = 8
corner_radius_bottom_right = 8
corner_radius_bottom_left = 8

[node name="Kagrenac" type="Node3D"]
script = ExtResource("1_script")

[node name="World" type="Node3D" parent="."]

[node name="Cells" type="Node3D" parent="World"]

[node name="Terrain" type="Node3D" parent="World"]

[node name="Camera3D" type="Camera3D" parent="World"]
position = Vector3(0, 1.7, 4.6)
rotation_degrees = Vector3(-12, 180, 0)
current = true

[node name="Sun" type="DirectionalLight3D" parent="World"]
rotation_degrees = Vector3(-50, -30, 0)
light_energy = 1.0
shadow_enabled = true

[node name="Environment" type="WorldEnvironment" parent="World"]
environment = SubResource("Environment_main")

[node name="Menu" type="Control" parent="."]
layout_mode = 3
anchors_preset = 15
anchor_right = 1.0
anchor_bottom = 1.0
grow_horizontal = 2
grow_vertical = 2
mouse_filter = 0

[node name="BackgroundImage" type="TextureRect" parent="Menu"]
layout_mode = 1
anchors_preset = 15
anchor_right = 1.0
anchor_bottom = 1.0
grow_horizontal = 2
grow_vertical = 2
mouse_filter = 2
expand_mode = 1
stretch_mode = 6

[node name="BackgroundVideo" type="VideoStreamPlayer" parent="Menu"]
layout_mode = 1
anchors_preset = 15
anchor_right = 1.0
anchor_bottom = 1.0
grow_horizontal = 2
grow_vertical = 2
mouse_filter = 2
autoplay = false

[node name="Panel" type="PanelContainer" parent="Menu"]
layout_mode = 0
offset_left = 36.0
offset_top = 32.0
offset_right = 590.0
offset_bottom = 700.0
theme_override_styles/panel = SubResource("Style_panel")

[node name="Margin" type="MarginContainer" parent="Menu/Panel"]
layout_mode = 2
theme_override_constants/margin_left = 28
theme_override_constants/margin_top = 28
theme_override_constants/margin_right = 28
theme_override_constants/margin_bottom = 28

[node name="VBox" type="VBoxContainer" parent="Menu/Panel/Margin"]
layout_mode = 2
theme_override_constants/separation = 14

[node name="Title" type="Label" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2
theme_override_font_sizes/font_size = 30
text = "KAGRENAC"

[node name="Subtitle" type="Label" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2
text = "TES3 runtime launcher"

[node name="GameRow" type="HBoxContainer" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2

[node name="GameLabel" type="Label" parent="Menu/Panel/Margin/VBox/GameRow"]
layout_mode = 2
text = "Game"

[node name="GameChoice" type="OptionButton" parent="Menu/Panel/Margin/VBox/GameRow"]
layout_mode = 2
size_flags_horizontal = 3

[node name="ModeRow" type="HBoxContainer" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2

[node name="ModeLabel" type="Label" parent="Menu/Panel/Margin/VBox/ModeRow"]
layout_mode = 2
text = "Mode"

[node name="ModeChoice" type="OptionButton" parent="Menu/Panel/Margin/VBox/ModeRow"]
layout_mode = 2
size_flags_horizontal = 3

[node name="InstallRow" type="HBoxContainer" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2

[node name="InstallPath" type="LineEdit" parent="Menu/Panel/Margin/VBox/InstallRow"]
layout_mode = 2
size_flags_horizontal = 3
placeholder_text = "Morrowind installation folder"

[node name="Browse" type="Button" parent="Menu/Panel/Margin/VBox/InstallRow"]
layout_mode = 2
text = "Browse"

[node name="PluginRow" type="HBoxContainer" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2

[node name="PluginLabel" type="Label" parent="Menu/Panel/Margin/VBox/PluginRow"]
layout_mode = 2
size_flags_horizontal = 3
text = "Plugins (masters load automatically)"

[node name="RefreshPlugins" type="Button" parent="Menu/Panel/Margin/VBox/PluginRow"]
layout_mode = 2
text = "Scan"

[node name="PluginList" type="ItemList" parent="Menu/Panel/Margin/VBox"]
custom_minimum_size = Vector2(0, 170)
layout_mode = 2
size_flags_vertical = 3
select_mode = 1

[node name="Status" type="Label" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2
text = "Stream mode is selected for this project."
autowrap_mode = 2

[node name="ActionRow" type="HBoxContainer" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2

[node name="Start" type="Button" parent="Menu/Panel/Margin/VBox/ActionRow"]
layout_mode = 2
size_flags_horizontal = 3
text = "Start"

[node name="Reload" type="Button" parent="Menu/Panel/Margin/VBox/ActionRow"]
layout_mode = 2
size_flags_horizontal = 3
text = "Reload Cell"

[node name="Exit" type="Button" parent="Menu/Panel/Margin/VBox/ActionRow"]
layout_mode = 2
size_flags_horizontal = 3
text = "Exit"

[node name="TerrainRow" type="HBoxContainer" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2

[node name="GridX" type="LineEdit" parent="Menu/Panel/Margin/VBox/TerrainRow"]
custom_minimum_size = Vector2(80, 0)
layout_mode = 2
text = "0"

[node name="GridY" type="LineEdit" parent="Menu/Panel/Margin/VBox/TerrainRow"]
custom_minimum_size = Vector2(80, 0)
layout_mode = 2
text = "0"

[node name="LoadTerrain" type="Button" parent="Menu/Panel/Margin/VBox"]
layout_mode = 2
text = "Load Terrain"

[node name="InstallDialog" type="FileDialog" parent="."]
file_mode = 2
access = 2
use_native_dialog = false
title = "Select Morrowind installation folder or Data Files"
)TSCN";
        } else {
            const std::string world_path = "res://data_files/" + ctx.identity.game_id + "/" + ctx.identity.plugin_name + "/scenes/world.tscn";
            scene << "[gd_scene load_steps=3 format=3]\n\n"
                  << "[ext_resource type=\"Script\" path=\"res://scripts/kagrenac_main.gd\" id=\"1_script\"]\n"
                  << "[ext_resource type=\"PackedScene\" path=\"" << world_path << "\" id=\"2_world\"]\n\n"
                  << "[node name=\"Kagrenac\" type=\"Node3D\"]\n"
                  << "script = ExtResource(\"1_script\")\n"
                  << "world_scene = ExtResource(\"2_world\")\n";
        }

        // Every Godot build mode requires the actual native extension, not just
        // a descriptor. Deployment fails rather than creating a project that
        // cannot start.
        if (!deploy_godowind_extension(addons)) return false;
        return static_cast<bool>(script) && static_cast<bool>(scene);
    }

    bool build_scenes() {
        progress(0.0f, "Building scenes...");
        if (ctx.build_mode == BuildMode::GodotStream) {
            if (!write_project_shell()) return false;
            if (!write_project_file()) return false;
            progress(1.0f, "Streamed runtime project complete (no asset conversion)");
            return true;
        }
        SceneBuilder builder(ctx);
        if (!builder.build(world_data, bsa_info_loaded ? &bsa_info : nullptr)) {
            error = builder.error();
            return false;
        }
        if (ctx.build_mode == BuildMode::GodotProject || ctx.build_mode == BuildMode::GodotStream || ctx.build_mode == BuildMode::GodotHybrid) {
            if (!write_project_shell()) return false;
        }
        if (!write_project_file()) return false;
        progress(1.0f, "Scenes complete");
        return true;
    }
};

Pipeline::Pipeline() : m_impl(std::make_unique<Impl>()) {}
Pipeline::~Pipeline() = default;

void Pipeline::set_context(ConversionContext ctx) {
    m_impl->ctx = std::move(ctx);
}

const ConversionContext& Pipeline::context() const {
    return m_impl->ctx;
}

bool Pipeline::run() {
    if (!m_impl->clean_generated_output()) return false;
    // Default path: Parse → Godot stages. JSON is optional (Stage::Json) —
    // docs say export-tres does not require a JSON intermediate.
    std::vector<Stage> all_stages;
    if (m_impl->ctx.build_mode == BuildMode::EngineData) {
        all_stages = {Stage::Parse, Stage::ExtractBsa, Stage::Json, Stage::ConvertTextures, Stage::ConvertNif,
                      Stage::ConvertAudio, Stage::ConvertVideo, Stage::Terrain, Stage::Verify};
    } else if (m_impl->ctx.build_mode == BuildMode::GodotStream) {
        // Streaming mode does not inspect, parse, convert, extract, or bake the
        // Bethesda installation at build time. The generated app shell carries
        // only runtime configuration; Keening + Sunder do the real work later.
        all_stages = {Stage::Scenes, Stage::Verify};
    } else {
        all_stages = {Stage::Parse, Stage::ExtractBsa, Stage::ConvertTextures, Stage::ConvertNif, Stage::ConvertAudio,
                      Stage::ConvertVideo, Stage::Terrain, Stage::Tres, Stage::Scenes, Stage::Verify};
    }
    return run(all_stages);
}

bool Pipeline::run(const std::vector<Stage>& stages) {
    m_impl->error.clear();
    m_impl->report = ConversionReport{};
    
    for (Stage stage : stages) {
        if (!run(stage)) {
            return false;
        }
    }
    
    m_impl->report.ok = true;
    return true;
}

bool Pipeline::run(Stage stage) {
    // A streamed Godot project is a runtime shell, not an export job. Keep this
    // invariant here (rather than relying only on Pipeline::run()) so an
    // accidental caller cannot feed a conversion stage into streamed mode.
    if (m_impl->ctx.build_mode == BuildMode::GodotStream &&
        stage != Stage::Scenes && stage != Stage::Verify) {
        m_impl->error = "Stage '" + std::string(stage_name(stage)) +
                       "' is not valid for GodotStream; streamed mode performs no asset conversion at build time";
        m_impl->report.ok = false;
        m_impl->report.error = m_impl->error;
        m_impl->ctx.report(1.0f, "Rejected: " + std::string(stage_name(stage)));
        return false;
    }
    std::string stage_name_str = stage_name(stage);
    m_impl->ctx.report(0.0f, "Starting " + stage_name_str);
    
    bool ok = false;
    switch (stage) {
        case Stage::Parse:
            ok = m_impl->parse_plugin();
            break;
        case Stage::Json:
            ok = m_impl->write_json();
            break;
        case Stage::ExtractBsa:
            ok = m_impl->copy_source_archives();
            break;
        case Stage::ConvertTextures:
            ok = m_impl->convert_textures();
            break;
        case Stage::ConvertNif:
            ok = m_impl->convert_nif() && m_impl->convert_kf();
            break;
        case Stage::ConvertAudio:
            ok = m_impl->convert_audio();
            break;
        case Stage::ConvertVideo:
            ok = m_impl->convert_video();
            break;
        case Stage::Terrain:
            ok = m_impl->convert_terrain();
            break;
        case Stage::Tres:
            ok = m_impl->write_tres();
            break;
        case Stage::Scenes:
            ok = m_impl->build_scenes();
            break;
        case Stage::Verify: {
            const fs::path root = ExportLayout::plugin_root(m_impl->ctx);
            const fs::path scenes = ExportLayout::scenes_dir(m_impl->ctx);
            if (m_impl->ctx.build_mode == BuildMode::EngineData) {
                const fs::path json = ExportLayout::json_dir(m_impl->ctx);
                const bool has_manifest = fs::is_regular_file(json / "manifest.json");
                const bool has_data_root = fs::is_directory(ExportLayout::data_files_root(m_impl->ctx));
                if (!has_manifest || !has_data_root) {
                    m_impl->error = "Engine-data verification failed: converted data tree is incomplete";
                    ok = false;
                } else ok = true;
            } else if (m_impl->ctx.build_mode == BuildMode::GodotStream) {
                const fs::path project = ExportLayout::game_root(m_impl->ctx);
                const bool has_project = fs::is_regular_file(project / "project.godot");
                const bool has_main = fs::is_regular_file(project / "scenes" / "main.tscn");
                const bool has_script = fs::is_regular_file(project / "scripts" / "kagrenac_main.gd");
                const bool has_extension = fs::is_regular_file(project / "addons" / "godowind" / "godowind.gdextension");
                const bool has_extension_binary =
                    fs::is_regular_file(project / "addons" / "godowind" / "bin" / "libgodowind.so") ||
                    fs::is_regular_file(project / "addons" / "godowind" / "bin" / "libgodowind.android.arm64.so");
                if (!has_project || !has_main || !has_script || !has_extension || !has_extension_binary) {
                    m_impl->error = "Streamed Godot verification failed: runtime project shell is incomplete";
                    ok = false;
                } else ok = true;
            } else {
                const bool has_header = fs::is_regular_file(root / (m_impl->ctx.identity.plugin_name + ".header.json"));
                const bool has_world = fs::is_regular_file(root / "_world_summary.json");
                const bool has_scene_summary = fs::is_regular_file(scenes / "_summary.txt");
                const bool project_mode = m_impl->ctx.build_mode == BuildMode::GodotProject ||
                                           m_impl->ctx.build_mode == BuildMode::GodotStream ||
                                           m_impl->ctx.build_mode == BuildMode::GodotHybrid;
                const bool has_project = !project_mode || fs::is_regular_file(fs::path(ExportLayout::game_root(m_impl->ctx)) / "project.godot");
                const bool has_main = !project_mode || fs::is_regular_file(fs::path(ExportLayout::game_root(m_impl->ctx)) / "scenes" / "main.tscn");
                const fs::path project_root = fs::path(ExportLayout::game_root(m_impl->ctx));
                const bool has_extension = !project_mode || fs::is_regular_file(project_root / "addons" / "godowind" / "godowind.gdextension");
                const bool has_extension_binary = !project_mode ||
                    fs::is_regular_file(project_root / "addons" / "godowind" / "bin" / "libgodowind.so") ||
                    fs::is_regular_file(project_root / "addons" / "godowind" / "bin" / "libgodowind.android.arm64.so");
                if (!has_header || !has_world || !has_scene_summary || !has_project || !has_main || !has_extension || !has_extension_binary) {
                    m_impl->error = "Godot build verification failed: required output is missing";
                    ok = false;
                } else ok = true;
            }
            break;
        }
        default:
            m_impl->error = "Stage not implemented: " + stage_name_str;
            return false;
    }
    
    if (!ok) {
        m_impl->report.ok = false;
        m_impl->report.error = m_impl->error;
        m_impl->ctx.report(1.0f, "Failed: " + stage_name_str);
    } else {
        m_impl->ctx.report(1.0f, "Completed: " + stage_name_str);
    }
    
    return ok;
}

const std::string& Pipeline::error() const {
    return m_impl->error;
}

const ConversionReport& Pipeline::report() const {
    return m_impl->report;
}

const keening::tes3::WorldData* Pipeline::world_data() const {
    return m_impl->world_data_loaded ? &m_impl->world_data : nullptr;
}

const keening::PluginDocument* Pipeline::plugin() const {
    return m_impl->plugin.loaded() ? &m_impl->plugin : nullptr;
}

} // namespace wraithguard
