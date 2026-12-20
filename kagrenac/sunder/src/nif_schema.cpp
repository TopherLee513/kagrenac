/**
 * @file sunder/src/nif_schema.cpp
 * @brief nif schema.
 */

#include "sunder/nif_schema.hpp"
#include "sunder/nif_reader.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <optional>
#include <sstream>
#include <rapidxml/rapidxml.hpp>

namespace sunder::nif {

namespace {

std::string g_default_nif_xml_path;

std::string trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    return s;
}


} // namespace

NifSchema& NifSchema::instance() {
    static NifSchema s;
    return s;
}

std::string default_nif_xml_path() {
    if (!g_default_nif_xml_path.empty()) return g_default_nif_xml_path;
#ifdef KAGRENAC_NIF_XML
    return std::string(KAGRENAC_NIF_XML);
#else
    // Common checkout layouts relative to cwd / binary
    static const char* candidates[] = {
        "third_party/nif.xml",
        "../third_party/nif.xml",
        "../../third_party/nif.xml",
        "nif.xml",
    };
    for (const char* c : candidates) {
        std::ifstream in(c);
        if (in.good()) return c;
    }
    return "third_party/nif.xml";
#endif
}

bool configure_default_nif_xml_path(const std::string& path, std::string& error) {
    if (path.empty()) {
        error = "nif.xml path cannot be empty";
        return false;
    }
    if (NifSchema::instance().loaded()) {
        error = "nif.xml path cannot change after the process-wide schema is loaded";
        return false;
    }
    g_default_nif_xml_path = path;
    error.clear();
    return true;
}

bool NifSchema::load(const std::string& path, std::string& error) {
    // nif.xml is the process-wide format authority. Once the first schema has
    // been accepted, silently replacing it would make different NIF/KF files
    // in one process interpret the same block differently.
    if (loaded_) {
        if (path_ == path) return true;
        error = "nif.xml schema already loaded for this process: " + path_;
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open nif.xml: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    if (!parse_xml(ss.str(), error)) return false;
    path_ = path;
    loaded_ = true;
    return true;
}

bool NifSchema::has_type(const std::string& name) const {
    return types_.count(name) > 0;
}

uint32_t NifSchema::parse_version_token(const std::string& s) {
    // Accept "4.0.0.2", "V4_0_0_2", "10.1.0.0", hex-ish empty → 0
    if (s.empty()) return 0;
    std::string t = s;
    if (!t.empty() && (t[0] == 'V' || t[0] == 'v')) t.erase(0, 1);
    for (char& c : t) if (c == '_') c = '.';
    // strip non version tokens (versets etc.)
    unsigned parts[4] = {0, 0, 0, 0};
    int n = 0;
    size_t i = 0;
    while (i < t.size() && n < 4) {
        if (!std::isdigit(static_cast<unsigned char>(t[i]))) { ++i; continue; }
        unsigned v = 0;
        while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) {
            v = v * 10 + (t[i] - '0');
            ++i;
        }
        parts[n++] = v;
        if (i < t.size() && t[i] == '.') ++i;
    }
    if (n == 0) return 0;
    return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
}

bool NifSchema::version_in_range(uint32_t file_version, const std::string& since,
                                 const std::string& until) const {
    if (!since.empty()) {
        uint32_t s = parse_version_token(since);
        if (s != 0 && file_version < s) return false;
    }
    if (!until.empty()) {
        uint32_t u = parse_version_token(until);
        if (u != 0 && file_version > u) return false;
    }
    return true;
}

bool NifSchema::field_active(const SchemaField& f, uint32_t file_version,
                             uint32_t user_version, uint32_t bs_stream_version) const {
    if (!version_in_range(file_version, f.since, f.until)) return false;
    // nif.xml lists both HavokMaterial.Unknown Int (until 10.0.1.2) and the
    // Oblivion material enum (BSVER < 16). Retail 10.0.1.2 writes one uint.
    if (f.type == "OblivionHavokMaterial" && file_version <= 0x0A000102u) return false;
    if (!f.vercond.empty()) {
        const std::string& vc = f.vercond;
        auto version_value = [](const std::string& token) {
            unsigned parts[4] = {0, 0, 0, 0};
            size_t i = 0; unsigned n = 0;
            while (i < token.size() && n < 4) {
                if (!std::isdigit(static_cast<unsigned char>(token[i]))) { ++i; continue; }
                unsigned v = 0;
                while (i < token.size() && std::isdigit(static_cast<unsigned char>(token[i])))
                    v = v * 10 + static_cast<unsigned>(token[i++] - '0');
                parts[n++] = v;
            }
            return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
        };
        auto comparison = [&](uint32_t lhs, const std::string& expression, bool packed_rhs = false) {
            for (const auto& op : {std::string("#GTE#"), std::string("#LTE#"),
                                   std::string("#GT#"), std::string("#LT#"),
                                   std::string("#EQ#"), std::string("==")}) {
                const size_t pos = expression.find(op);
                if (pos == std::string::npos) continue;
                const std::string rhs_text = trim(expression.substr(pos + op.size()));
                uint32_t rhs = 0;
                if (packed_rhs) rhs = version_value(rhs_text);
                else { try { rhs = static_cast<uint32_t>(std::stoul(rhs_text)); } catch (...) { return false; } }
                if (op == "#GTE#") return lhs >= rhs;
                if (op == "#LTE#") return lhs <= rhs;
                if (op == "#GT#") return lhs > rhs;
                if (op == "#LT#") return lhs < rhs;
                return lhs == rhs;
            }
            return false;
        };
        auto atom = [&](std::string value) {
            value = trim(std::move(value));
            while (value.size() >= 2 && value.front() == '(' && value.back() == ')')
                value = trim(value.substr(1, value.size() - 2));
            bool negate = false;
            if (!value.empty() && value.front() == '!') { negate = true; value.erase(0, 1); }
            bool result = false;
            if (value.find("#BSVER#") != std::string::npos)
                result = comparison(bs_stream_version, value);
            else if (value.find("#USER#") != std::string::npos)
                result = comparison(user_version, value);
            else if (value.find("#VER#") != std::string::npos)
                result = comparison(file_version, value, true);
            else if (value == "#BSSTREAM#") result = bs_stream_version != 0;
            else if (value == "#BS202#") result = file_version >= 0x14020005u;
            else if (value == "#NI_BS_LTE_16#") result = bs_stream_version != 0 && bs_stream_version <= 16;
            else if (value == "#NI_BS_LTE_FO3#") result = file_version <= 0x14020007u;
            else if (value == "#NI_BS_LT_FO3#") result = file_version < 0x14020007u;
            else if (value == "#NI_BS_LTE_FO4#") result = bs_stream_version != 0 && bs_stream_version < 130;
            else if (value == "#NI_BS_LT_FO4#") result = bs_stream_version != 0 && bs_stream_version < 130;
            else if (value == "#NI_BS_LT_SSE#") result = bs_stream_version != 0 && bs_stream_version < 100;
            else if (value == "#BS_GTE_FO3#") result = bs_stream_version >= 34;
            else if (value == "#BS_GT_FO3#") result = bs_stream_version > 34;
            else if (value == "#BS_GTE_SKY#" || value == "#BS_SSE#" || value == "#BS_GTE_SSE#") result = bs_stream_version >= 100;
            else if (value == "#BS_GTE_130#") result = bs_stream_version >= 130;
            else if (value == "#BS_GT_130#") result = bs_stream_version > 130;
            else if (value == "#BS_GTE_132#") result = bs_stream_version >= 132;
            else if (value == "#BS_GTE_152#") result = bs_stream_version >= 152;
            else if (value == "#BS_FO4#") result = bs_stream_version >= 130;
            else if (value == "#BS_FO4_2#") result = bs_stream_version >= 155;
            else if (value == "#BS_F76#") result = bs_stream_version >= 170;
            else if (value == "#DIVINITY2#") result = false;
            else if (value == "#NISTREAM#") result = bs_stream_version == 0;
            else if (value == "!#BS202#") result = file_version < 0x14020005u;
            return negate ? !result : result;
        };
        // nif.xml's current conditions are simple conjunctions/disjunctions;
        // preserve parenthesized clauses while splitting at the outer level.
        std::function<bool(std::string)> eval = [&](std::string expression) {
            expression = trim(std::move(expression));
            while (expression.size() >= 2 && expression.front() == '(' && expression.back() == ')')
                expression = trim(expression.substr(1, expression.size() - 2));
            for (const std::string op : {" #OR# ", " #AND# "}) {
                int depth = 0;
                for (size_t i = 0; i + op.size() <= expression.size(); ++i) {
                    if (expression[i] == '(') ++depth;
                    else if (expression[i] == ')') --depth;
                    if (depth == 0 && expression.compare(i, op.size(), op) == 0) {
                        const bool left = eval(expression.substr(0, i));
                        const bool right = eval(expression.substr(i + op.size()));
                        return op.find("OR") != std::string::npos ? left || right : left && right;
                    }
                }
            }
            return atom(expression);
        };
        if (!eval(vc)) return false;
    }
    return true;
}

bool NifSchema::parse_xml(const std::string& xml, std::string& error) {
    types_.clear();

    auto add_basic = [&](const std::string& name, int size, bool is_bool = false) {
        SchemaType t;
        t.name = name;
        t.kind = "basic";
        t.fixed_size = size;
        t.is_bool = is_bool;
        t.is_integral = true;
        types_[name] = t;
    };
    add_basic("uint64", 8); add_basic("int64", 8); add_basic("ulittle32", 4);
    add_basic("uint", 4); add_basic("int", 4); add_basic("ushort", 2); add_basic("short", 2);
    add_basic("char", 1); add_basic("sbyte", 1); add_basic("byte", 1); add_basic("normbyte", 1);
    add_basic("BlockTypeIndex", 2); add_basic("FileVersion", 4); add_basic("float", 4); add_basic("hfloat", 2);
    add_basic("Ptr", 4); add_basic("Ref", 4); add_basic("StringOffset", 4); add_basic("NiFixedString", 4);
    SchemaType boolean; boolean.name = "bool"; boolean.kind = "basic"; boolean.fixed_size = -1;
    boolean.is_bool = true; boolean.is_integral = true; types_["bool"] = boolean;

    std::vector<char> buffer(xml.begin(), xml.end());
    buffer.push_back('\0');
    rapidxml::xml_document<> doc;
    try {
        doc.parse<rapidxml::parse_declaration_node | rapidxml::parse_comment_nodes>(buffer.data());
    } catch (const rapidxml::parse_error& e) {
        error = std::string("nif.xml parse error: ") + e.what();
        return false;
    }

    const auto copy = [](const char* s) { return std::string(s ? s : ""); };
    std::function<void(rapidxml::xml_node<>*)> visit = [&](rapidxml::xml_node<>* node) {
        for (; node; node = node->next_sibling()) {
            const std::string name = copy(node->name());
            if (name == "basic" || name == "enum" || name == "bitflags" || name == "bitfield" ||
                name == "struct" || name == "compound" || name == "niobject") {
                SchemaType t;
                t.name = copy(node->first_attribute("name") ? node->first_attribute("name")->value() : "");
                if (t.name.empty()) { visit(node->first_node()); continue; }
                t.kind = (name == "niobject") ? "niobject" : name;
                t.inherit = copy(node->first_attribute("inherit") ? node->first_attribute("inherit")->value() : "");
                t.abstract = copy(node->first_attribute("abstract") ? node->first_attribute("abstract")->value() : "") == "true";
                const std::string size = copy(node->first_attribute("size") ? node->first_attribute("size")->value() : "");
                if (!size.empty()) { try { t.fixed_size = std::stoi(size); } catch (...) { t.fixed_size = -1; } }
                t.storage = copy(node->first_attribute("storage") ? node->first_attribute("storage")->value() : "");
                t.is_integral = name == "enum" || name == "bitflags" || name == "bitfield";
                if (name == "basic") {
                    const std::string sz = copy(node->first_attribute("size") ? node->first_attribute("size")->value() : "");
                    if (!sz.empty()) { try { t.fixed_size = std::stoi(sz); } catch (...) {} }
                    t.is_bool = copy(node->first_attribute("boolean") ? node->first_attribute("boolean")->value() : "") == "true";
                    t.is_integral = copy(node->first_attribute("integral") ? node->first_attribute("integral")->value() : "true") != "false";
                }
                for (auto* f = node->first_node("field"); f; f = f->next_sibling("field")) {
                    SchemaField sf;
                    auto av = [&](const char* key) -> std::string { auto* a = f->first_attribute(key); return a ? copy(a->value()) : std::string{}; };
                    sf.name=av("name"); sf.type=av("type"); sf.tmpl=av("template"); sf.length=av("length");
                    sf.width=av("width"); sf.cond=av("cond"); sf.since=av("since"); sf.until=av("until");
                    sf.vercond=av("vercond"); sf.arg=av("arg"); t.fields.push_back(std::move(sf));
                }
                types_[t.name] = std::move(t);
            }
            visit(node->first_node());
        }
    };
    visit(doc.first_node());

    // The XML deliberately uses a variable-sized `string` basic type. Its
    // wire representation is a uint32 byte count followed by UTF-8 bytes in
    // TES3-era files, matching Reader::sized_string().
    SchemaType string_type; string_type.name = "string"; string_type.kind = "basic"; string_type.fixed_size = -1;
    types_["string"] = string_type;
    SchemaType sized_string = string_type; sized_string.name = "SizedString"; types_["SizedString"] = sized_string;

    if (types_.size() < 50) {
        error = "nif.xml parse produced too few types — file corrupt or incomplete?";
        return false;
    }
    return true;
}
int NifSchema::basic_size(const std::string& type_name, uint32_t file_version) const {
    auto it = types_.find(type_name);
    if (it == types_.end()) return -1;
    const SchemaType& t = it->second;
    if (t.is_bool || type_name == "bool") {
        // nif.xml: 32-bit up to and including 4.0.0.2, 8-bit from 4.1.0.1 on
        return (file_version <= 0x04000002u) ? 4 : 1;
    }
    if (t.kind == "enum" || t.kind == "bitflags" || t.kind == "bitfield") {
        return basic_size(t.storage.empty() ? "uint" : t.storage, file_version);
    }
    if (t.fixed_size > 0) return t.fixed_size;
    return -1;
}

std::vector<SchemaField> NifSchema::expanded_fields(const std::string& type_name,
                                                    uint32_t file_version, uint32_t user_version,
                                                    uint32_t bs_stream_version) const {
    std::vector<SchemaField> out;
    std::vector<std::string> chain;
    std::string cur = type_name;
    while (!cur.empty()) {
        auto it = types_.find(cur);
        if (it == types_.end()) break;
        chain.push_back(cur);
        cur = it->second.inherit;
    }
    std::reverse(chain.begin(), chain.end());
    for (const auto& n : chain) {
        auto it = types_.find(n);
        if (it == types_.end()) continue;
        for (const auto& f : it->second.fields) {
            if (field_active(f, file_version, user_version, bs_stream_version))
                out.push_back(f);
        }
    }
    return out;
}

int64_t NifSchema::eval_length(const std::string& expr,
                               const std::unordered_map<std::string, int64_t>& vars) const {
    if (expr.empty()) return 1;
    std::function<int64_t(std::string)> evaluate = [&](std::string value) -> int64_t {
        value = trim(std::move(value));
        while (value.size() >= 2 && value.front() == '(' && value.back() == ')') {
            int depth = 0;
            bool wraps_all = true;
            for (size_t i = 0; i < value.size(); ++i) {
                if (value[i] == '(') ++depth;
                else if (value[i] == ')') --depth;
                if (depth == 0 && i + 1 < value.size()) { wraps_all = false; break; }
            }
            if (!wraps_all) break;
            value = trim(value.substr(1, value.size() - 2));
        }
        const auto split_top_level = [&](const std::string& op, bool from_right)
            -> std::optional<std::pair<std::string, std::string>> {
            int depth = 0;
            std::optional<size_t> found;
            for (size_t i = 0; i + op.size() <= value.size(); ++i) {
                if (value[i] == '(') { ++depth; continue; }
                if (value[i] == ')') { --depth; continue; }
                if (depth == 0 && value.compare(i, op.size(), op) == 0) {
                    found = i;
                    if (!from_right) break;
                    i += op.size() - 1;
                }
            }
            if (!found) return std::nullopt;
            return std::make_pair(trim(value.substr(0, *found)),
                                  trim(value.substr(*found + op.size())));
        };
        for (const auto& op : {std::string(" #BITOR# "), std::string(" #BITAND# "),
                               std::string(" + "), std::string(" - "),
                               std::string(" / ")}) {
            if (auto parts = split_top_level(op, op != " #BITOR# " && op != " #BITAND# ")) {
                const int64_t lhs = evaluate(parts->first);
                const int64_t rhs = evaluate(parts->second);
                if (lhs < 0 || rhs < 0) return -1;
                if (op == " #BITOR# ") return lhs | rhs;
                if (op == " #BITAND# ") return lhs & rhs;
                if (op == " + ") return lhs + rhs;
                if (op == " - ") return lhs - rhs;
                return rhs == 0 ? -1 : lhs / rhs;
            }
        }
        bool all_digit = !value.empty();
        for (char c : value) if (!std::isdigit(static_cast<unsigned char>(c))) { all_digit = false; break; }
        if (all_digit) {
            try { return std::stoll(value); } catch (...) { return -1; }
        }
        auto it = vars.find(value);
        if (it != vars.end()) return it->second;
        for (const auto& kv : vars) {
            if (kv.first.size() != value.size()) continue;
            bool equal = true;
            for (size_t i = 0; i < value.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(kv.first[i])) !=
                    std::tolower(static_cast<unsigned char>(value[i]))) { equal = false; break; }
            }
            if (equal) return kv.second;
        }
        return -1;
    };
    return evaluate(expr);
}

bool NifSchema::eval_cond(const std::string& cond,
                          const std::unordered_map<std::string, int64_t>& vars) const {
    if (cond.empty()) return true;

    // Unknown operands keep the field. Under-reading an unsized block shifts
    // every later block, which is worse than retaining an optional field.
    std::function<std::optional<bool>(std::string)> evaluate = [&](std::string value)
        -> std::optional<bool> {
        value = trim(std::move(value));
        while (value.size() >= 2 && value.front() == '(' && value.back() == ')') {
            int depth = 0;
            bool wraps_all = true;
            for (size_t i = 0; i < value.size(); ++i) {
                if (value[i] == '(') ++depth;
                else if (value[i] == ')') --depth;
                if (depth == 0 && i + 1 < value.size()) { wraps_all = false; break; }
            }
            if (!wraps_all) break;
            value = trim(value.substr(1, value.size() - 2));
        }
        if (!value.empty() && value.front() == '!') {
            const auto inner = evaluate(value.substr(1));
            if (!inner) return std::nullopt;
            return !*inner;
        }

        const auto split_top = [&](const std::string& op)
            -> std::optional<std::pair<std::string, std::string>> {
            int depth = 0;
            for (size_t i = 0; i + op.size() <= value.size(); ++i) {
                if (value[i] == '(') ++depth;
                else if (value[i] == ')') --depth;
                else if (depth == 0 && value.compare(i, op.size(), op) == 0) {
                    return std::make_pair(trim(value.substr(0, i)),
                                          trim(value.substr(i + op.size())));
                }
            }
            return std::nullopt;
        };
        for (const auto& op : {std::string(" #GTE# "), std::string(" #LTE# "),
                               std::string(" #GT# "), std::string(" #LT# "),
                               std::string(" != "), std::string(" == ")}) {
            const auto parts = split_top(op);
            if (!parts) continue;
            const int64_t lhs = eval_length(parts->first, vars);
            const int64_t rhs = eval_length(parts->second, vars);
            if (lhs < 0 || rhs < 0) return std::nullopt;
            if (op == " #GTE# ") return lhs >= rhs;
            if (op == " #LTE# ") return lhs <= rhs;
            if (op == " #GT# ") return lhs > rhs;
            if (op == " #LT# ") return lhs < rhs;
            if (op == " != ") return lhs != rhs;
            return lhs == rhs;
        }
        const int64_t bare = eval_length(value, vars);
        if (bare < 0) return std::nullopt;
        return bare != 0;
    };

    const auto result = evaluate(cond);
    return result ? *result : true;
}

bool NifSchema::skip_field(Reader& r, const SchemaField& f, uint32_t file_version,
                           uint32_t user_version, uint32_t bs_stream_version,
                           std::unordered_map<std::string, int64_t>& vars,
                           std::string& error) const {
    if (!eval_cond(f.cond, vars)) {
        // Paired optional fields often reference the preceding presence flag
        // even when that flag itself is conditional (for example decal slots
        // omitted when Texture Count is too small). Treat an absent flag as 0.
        if (f.type == "bool") vars[f.name] = 0;
        // Mutually exclusive Bethesda and pre-Bethesda geometry flag fields
        // share later length expressions; an inactive flag field contributes
        // zero bits to those expressions.
        if (f.name == "BS Data Flags" || f.name == "Data Flags") vars[f.name] = 0;
        return true;
    }

    std::string type = f.type;
    if (type == "#T#" || type.empty()) type = f.tmpl.empty() ? type : f.tmpl;

    int arg = 0;
    if (!f.arg.empty()) {
        int64_t av = eval_length(f.arg, vars);
        if (av >= 0) arg = static_cast<int>(av);
        else {
            // arg may be literal interpolation type
            try { arg = std::stoi(f.arg); } catch (...) { arg = 1; }
        }
    }

    int64_t count = 1;
    if (!f.length.empty()) {
        count = eval_length(f.length, vars);
        if (count < 0) {
            error = "schema: unknown length '" + f.length + "' for field " + f.name;
            return false;
        }
        if (count > 16 * 1024 * 1024) {
            error = "schema: absurd length " + std::to_string(count) + " for " + f.name;
            return false;
        }
    }
    if (count == 0) {
        vars[f.name] = 0;
        return true;
    }
    int64_t width = 1;
    if (!f.width.empty()) {
        width = eval_length(f.width, vars);
        if (width < 0) {
            error = "schema: unknown width '" + f.width + "' for field " + f.name;
            return false;
        }
    }
    const int64_t total = count * width;

    // Record integral field values for later length/cond references
    auto record_integral = [&](int64_t v) {
        if (total > 1) vars[f.name] += v;
        else vars[f.name] = v;
    };
    if (total > 1) vars[f.name] = 0;
    const auto type_definition = types_.find(type);
    const bool integral_type = type_definition != types_.end() &&
        (type_definition->second.is_integral || type_definition->second.kind == "enum" ||
         type_definition->second.kind == "bitflags" || type_definition->second.kind == "bitfield");

    for (int64_t i = 0; i < total; ++i) {
        const int sz = basic_size(type, file_version);
        if (sz > 0) {
            // Capture value for uint/ushort/byte/bool used as counts
            if (total == 1 && (integral_type || type == "uint" || type == "ushort" || type == "byte" ||
                               type == "int" || type == "short" || type == "bool" ||
                               type == "Ref" || type == "Ptr")) {
                if (sz == 4) {
                    uint32_t v = 0;
                    if (!r.u32(v)) { error = r.error(); return false; }
                    record_integral(static_cast<int64_t>(v));
                } else if (sz == 2) {
                    uint16_t v = 0;
                    if (!r.u16(v)) { error = r.error(); return false; }
                    record_integral(static_cast<int64_t>(v));
                } else if (sz == 1) {
                    uint8_t v = 0;
                    if (!r.u8(v)) { error = r.error(); return false; }
                    record_integral(static_cast<int64_t>(v));
                } else {
                    if (!r.skip(static_cast<size_t>(sz))) { error = r.error(); return false; }
                }
            } else {
                // Enum/bitflag fields are not merely opaque bytes: their values
                // can be referenced by later schema conditions/arguments. This
                // is especially important for NiKeyframeData::Interpolation,
                // where the interpolation mode controls the per-key payload.
                bool capture = false;
                if (auto it_type = types_.find(type); it_type != types_.end()) {
                    capture = (it_type->second.kind == "enum" ||
                               it_type->second.kind == "bitflags" ||
                               it_type->second.kind == "bitfield");
                }
                if (capture && total == 1) {
                    if (sz == 4) {
                        uint32_t v = 0;
                        if (!r.u32(v)) { error = r.error(); return false; }
                        record_integral(static_cast<int64_t>(v));
                    } else if (sz == 2) {
                        uint16_t v = 0;
                        if (!r.u16(v)) { error = r.error(); return false; }
                        record_integral(static_cast<int64_t>(v));
                    } else if (sz == 1) {
                        uint8_t v = 0;
                        if (!r.u8(v)) { error = r.error(); return false; }
                        record_integral(static_cast<int64_t>(v));
                    } else if (!r.skip(static_cast<size_t>(sz))) {
                        error = r.error(); return false;
                    }
                } else if (!r.skip(static_cast<size_t>(sz))) {
                    error = r.error(); return false;
                }
            }
            continue;
        }

        // Nested type
        if (!skip_type(r, type, file_version, user_version, bs_stream_version,
                       f.tmpl, arg, vars, error))
            return false;
    }
    return true;
}

bool NifSchema::skip_type(Reader& r, const std::string& type_name, uint32_t file_version,
                          uint32_t user_version, uint32_t bs_stream_version,
                          const std::string& tmpl, int arg,
                          std::unordered_map<std::string, int64_t>& vars,
                          std::string& error) const {
    std::string name = type_name;
    if (name == "#T#") name = tmpl;
    if (name.empty()) {
        error = "schema: empty type";
        return false;
    }
    // TES4's 10.1.0.104–10.1.0.111 blend interpolators have fields that
    // changed widths and presence across minor versions. Decode this small
    // inheritance chain explicitly because the schema skip path must preserve
    // following block alignment in sizeless 10.x files.
    const bool blend_interpolator = name == "NiBlendInterpolator" ||
        name == "NiBlendBoolInterpolator" || name == "NiBlendFloatInterpolator" ||
        name == "NiBlendPoint3Interpolator" || name == "NiBlendTransformInterpolator";
    if (blend_interpolator && file_version >= 0x0A010068u && file_version <= 0x0A01006Cu) {
        // This transform variant has an extra manager byte before the array;
        // scalar/point variants begin directly with Array Size in retail files.
        if (name == "NiBlendTransformInterpolator" && !r.skip(1)) {
            error = r.error(); return false;
        }
        uint16_t array_size = 0;
        if (!r.u16(array_size) || !r.skip(2)) { error = r.error(); return false; }
        if (array_size > 4096) { error = "invalid legacy blend interpolator array size"; return false; }
        for (uint16_t item = 0; item < array_size; ++item) {
            if (!r.skip(4 + 4 + 4 + 4 + 4)) { error = r.error(); return false; }
        }
        if (!r.skip(1 + 4 + 1 + 2 + 2)) { error = r.error(); return false; }
        if (file_version >= 0x0A01006Cu) {
            if (!r.skip(4 + 4)) { error = r.error(); return false; }
        }
        if (!r.skip(4 + 4)) { error = r.error(); return false; }
        if (name == "NiBlendBoolInterpolator") return r.skip(1);
        if (name == "NiBlendFloatInterpolator") return r.skip(4);
        if (name == "NiBlendPoint3Interpolator") return r.skip(12);
        if (name == "NiBlendTransformInterpolator")
            return r.skip(12 + 16 + 4 + 3); // NiQuatTransform and TRS-valid flags.
        return true;
    }

    if (name == "string" || name == "SizedString") {
        // Bethesda 20.0 NIF streams use 0xffffffff for an absent string in
        // fields that still use the legacy length-prefixed encoding.  The
        // string-table encoding introduced at 20.1 uses the same sentinel,
        // but has its own branch in Document::read_string.  Treating this as
        // a 4 GiB string rejects otherwise valid particle modifier blocks.
        uint32_t length = 0;
        if (file_version >= 0x14010001u) {
            if (!r.skip(sizeof(uint32_t))) { error = r.error(); return false; }
        } else if (file_version >= 0x14000000u) {
            if (!r.u32(length)) { error = r.error(); return false; }
            if (length == UINT32_MAX) return true;
            if (length > 1024u * 1024u || length > r.remaining()) {
                error = "invalid NIF string length " + std::to_string(length);
                return false;
            }
            if (!r.skip(length)) { error = r.error(); return false; }
        } else {
            std::string value;
            if (!r.sized_string(value)) { error = r.error(); return false; }
        }
        return true;
    }
    if (name == "HeaderString" || name == "LineString") {
        std::string value;
        if (!r.line_string(value)) { error = r.error(); return false; }
        return true;
    }

    // Special-case Key with arg=1 and template byte (NiVisData): Time float + Value byte
    if (name == "Key") {
        // Time
        if (!r.skip(4)) { error = r.error(); return false; }
        std::string val_type = tmpl.empty() ? "float" : tmpl;
        if (arg == 1) {
            int sz = basic_size(val_type, file_version);
            if (sz < 0) sz = 4;
            if (!r.skip(static_cast<size_t>(sz))) { error = r.error(); return false; }
            return true;
        }
        // arg 2: + forward/back; arg 3: + TBC — rare in TES3 particle paths
        int sz = basic_size(val_type, file_version);
        if (sz < 0) sz = 4;
        if (!r.skip(static_cast<size_t>(sz))) { error = r.error(); return false; }
        if (arg == 2) {
            if (!r.skip(static_cast<size_t>(sz * 2))) { error = r.error(); return false; }
        } else if (arg == 3) {
            if (!r.skip(12)) { error = r.error(); return false; } // TBC 3 floats
        }
        return true;
    }

    auto it = types_.find(name);
    if (it == types_.end()) {
        // Unknown type name — cannot skip safely
        error = "schema: unknown type " + name;
        return false;
    }
    const SchemaType& t = it->second;

    if (t.kind == "basic" || t.kind == "enum" || t.kind == "bitflags") {
        int sz = basic_size(name, file_version);
        if (sz < 0) {
            error = "schema: unsized basic " + name;
            return false;
        }
        if (!r.skip(static_cast<size_t>(sz))) { error = r.error(); return false; }
        return true;
    }

    // Fixed-size struct shortcut
    if (t.fixed_size > 0 && t.fields.empty()) {
        if (!r.skip(static_cast<size_t>(t.fixed_size))) { error = r.error(); return false; }
        return true;
    }

    // Expand inheritance + active fields
    auto fields = expanded_fields(name, file_version, user_version, bs_stream_version);
    // Local vars for this compound (also inherit outer for template cases)
    std::unordered_map<std::string, int64_t> local = vars;
    if (file_version < 0x14020005u) local["BS Data Flags"] = 0;
    if (arg != 0) local["#ARG#"] = arg;
    // Num Rotation Keys can be zero, in which case Rotation Type is omitted.
    // Seed its value so the conditional XYZ fields consume no bytes.
    if (name == "NiKeyframeData" || name == "NiTransformData")
        local["Rotation Type"] = 0;

    for (const auto& f : fields) {
        SchemaField ff = f;
        if (ff.type == "#T#") ff.type = tmpl.empty() ? ff.tmpl : tmpl;
        if (ff.tmpl == "#T#") ff.tmpl = tmpl;
        if (!skip_field(r, ff, file_version, user_version, bs_stream_version, local, error)) {
            if (error.find(name) == std::string::npos)
                error = name + "." + ff.name + ": " + error;
            return false;
        }
    }
    // Propagate useful count vars upward
    for (const auto& kv : local) {
        if (kv.first.find("Num") != std::string::npos ||
            kv.first.find("Has") != std::string::npos ||
            kv.first.find("Count") != std::string::npos)
            vars[kv.first] = kv.second;
    }
    return true;
}

bool NifSchema::skip_block(Reader& r, const std::string& type_name, uint32_t file_version,
                           std::string& error, uint32_t user_version,
                           uint32_t bs_stream_version) const {
    if (!loaded_) {
        error = "nif.xml schema not loaded";
        return false;
    }
    if (!has_type(type_name)) {
        error = "schema: type not in nif.xml: " + type_name;
        return false;
    }
    std::unordered_map<std::string, int64_t> vars;
    return skip_type(r, type_name, file_version, user_version, bs_stream_version,
                     {}, 0, vars, error);
}

} // namespace sunder::nif
