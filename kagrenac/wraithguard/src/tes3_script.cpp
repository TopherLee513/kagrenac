#include "wraithguard/core/tes3_script.hpp"

#include <keening/tes3/world_data.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>

namespace wraithguard::tes3 {
namespace {

std::string lower_ascii(std::string_view value) {
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return result;
}

template <typename Records>
std::string find_base_script(const Records& records, std::string_view object_id) {
    const auto wanted = lower_ascii(object_id);
    for (const auto& record : records) {
        if constexpr (requires { record.editor_id; record.script_id; }) {
            if (lower_ascii(record.editor_id) == wanted && !record.script_id.empty())
                return record.script_id;
        }
    }
    return {};
}

std::string find_base_script(const keening::tes3::WorldData& world,
                             std::string_view object_id) {
#define FIND_TES3_SCRIPT(member) \
    if (const auto script = find_base_script(world.member, object_id); !script.empty()) return script
    FIND_TES3_SCRIPT(statics);
    FIND_TES3_SCRIPT(containers);
    FIND_TES3_SCRIPT(doors);
    FIND_TES3_SCRIPT(activators);
    FIND_TES3_SCRIPT(lights);
    FIND_TES3_SCRIPT(weapons);
    FIND_TES3_SCRIPT(armors);
    FIND_TES3_SCRIPT(clothings);
    FIND_TES3_SCRIPT(books);
    FIND_TES3_SCRIPT(alchemies);
    FIND_TES3_SCRIPT(ingredients);
    FIND_TES3_SCRIPT(misc_items);
    FIND_TES3_SCRIPT(keys);
    FIND_TES3_SCRIPT(apparatuses);
    FIND_TES3_SCRIPT(repair_items);
    FIND_TES3_SCRIPT(lockpicks);
    FIND_TES3_SCRIPT(probes);
    FIND_TES3_SCRIPT(npcs);
    FIND_TES3_SCRIPT(creatures);
    FIND_TES3_SCRIPT(spells);
#undef FIND_TES3_SCRIPT
    return {};
}

bool has_script_record(const keening::tes3::WorldData& world, std::string_view script_id) {
    const auto wanted = lower_ascii(script_id);
    return std::any_of(world.scripts.begin(), world.scripts.end(), [&](const auto& script) {
        return lower_ascii(script.editor_id) == wanted;
    });
}

bool is_reference_argument(std::string_view command, std::size_t argument) {
    const auto name = lower_ascii(command);
    if (name == "positioncell") return argument == 4;
    if (name == "changeweather" || name == "startscript" || name == "getitemcount" ||
        name == "additem" || name == "removeitem") return argument == 0;
    return false;
}

bool is_quest_argument(std::string_view command, std::size_t argument) {
    const auto name = lower_ascii(command);
    return argument == 0 && (name == "journal" || name == "setjournalindex" ||
        name == "getjournalindex");
}

bool basic_executor_supports(std::string_view command) {
    const auto name = lower_ascii(command);
    return name == "return" || name == "inc" || name == "dec" || name == "mod"
        || name == "enablemagicmenu" || name == "disablemagicmenu" || name == "messagebox"
        || name == "journal" || name == "setjournalindex" || name == "additem"
        || name == "removeitem" || name == "enablemapmenu"
        || name == "enableplayerjumping" || name == "enableplayerfighting"
        || name == "enableplayermagic" || name == "aitravel" || name == "aiwander"
        || name == "forcesneak" || name == "clearforcesneak"
        || name == "startscript" || name == "stopscript" || name == "addtopic"
        || name == "choice" || name == "goodbye" || name == "moddisposition"
        || name == "setfight" || name == "modpcfacrep" || name == "modreputation"
        || name == "setreputation" || name == "pcjoinfaction" || name == "pcleavefaction"
        || name == "pcexpell" || name == "pcclearexpelled" || name == "pcraiserank"
        || name == "pclowerrank";
}

void append_unique(std::vector<std::string>& values, const std::string& value) {
    if (value.empty()) return;
    const auto key = lower_ascii(value);
    const bool exists = std::any_of(values.begin(), values.end(), [&](const auto& current) {
        return lower_ascii(current) == key;
    });
    if (!exists) values.push_back(value);
}

std::string unquote(std::string value);

void collect_commands(const keening::tes3::mwscript::Statement& statement,
                      ScriptAnalysis& analysis) {
    using keening::tes3::mwscript::StatementKind;
    if (statement.kind == StatementKind::Command && !statement.tokens.empty()) {
        const auto& tokens = statement.tokens;
        ScriptCommand command;
        command.line = statement.line;
        std::size_t first_argument = 1;
        if (tokens.size() >= 3 && tokens[1].text == "->") {
            command.receiver = tokens[0].text;
            command.name = tokens[2].text;
            first_argument = 3;
            append_unique(analysis.referenced_objects, command.receiver);
        } else {
            command.name = tokens[0].text;
        }
        command.basic_executor_supported = basic_executor_supports(command.name);
        for (std::size_t index = first_argument; index < tokens.size(); ++index) {
            command.arguments.push_back(tokens[index].text);
            const auto argument_index = index - first_argument;
            if (is_quest_argument(command.name, argument_index))
                append_unique(analysis.referenced_quests, unquote(tokens[index].text));
            const auto command_name = lower_ascii(command.name);
            const bool item_reference = (command_name == "getitemcount" ||
                command_name == "additem" || command_name == "removeitem")
                && argument_index == 0;
            if ((tokens[index].kind == keening::tes3::mwscript::TokenKind::String || item_reference) &&
                is_reference_argument(command.name, argument_index)) {
                auto reference = tokens[index].text;
                if (reference.size() >= 2 && reference.front() == '"' && reference.back() == '"')
                    reference = reference.substr(1, reference.size() - 2);
                append_unique(analysis.referenced_objects, reference);
            }
        }
        analysis.commands.push_back(std::move(command));
    }
    for (const auto& child : statement.children) collect_commands(child, analysis);
}

std::string unquote(std::string value) {
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
        return value.substr(1, value.size() - 2);
    return value;
}

double value_of(std::string_view name, const ScriptContext& context,
                const std::unordered_map<std::string, double>& locals) {
    const auto key = lower_ascii(name);
    if (key == "menumode") return context.menu_mode ? 1.0 : 0.0;
    if (key == "xbox") return context.xbox ? 1.0 : 0.0;
    if (key == "onpcadd") return lower_ascii(context.event) == "onpcadd" ? 1.0 : 0.0;
    if (key == "onactivate") return lower_ascii(context.event) == "onactivate" ? 1.0 : 0.0;
    if (const auto found = locals.find(key); found != locals.end()) return found->second;
    if (const auto found = context.globals.find(key); found != context.globals.end()) return found->second;
    char* end = nullptr;
    const std::string numeric(name);
    const double value = std::strtod(numeric.c_str(), &end);
    return end == numeric.c_str() ? 0.0 : value;
}

class ArithmeticExpression {
public:
    ArithmeticExpression(const std::vector<keening::tes3::mwscript::Token>& tokens,
                         std::size_t begin, std::size_t end,
                         const ScriptContext& context,
                         const std::unordered_map<std::string, double>& locals,
                         const std::unordered_map<std::string, int32_t>& journals,
                         const std::unordered_map<std::string, int32_t>& item_counts)
        : m_tokens(tokens), m_index(begin), m_end(end), m_context(context), m_locals(locals),
          m_journals(journals), m_item_counts(item_counts) {}

    double evaluate() { return parse_sum(); }

private:
    double parse_sum() {
        double value = parse_product();
        while (m_index < m_end) {
            const auto& op = m_tokens[m_index].text;
            if (op != "+" && op != "-") break;
            ++m_index;
            const double rhs = parse_product();
            value = op == "+" ? value + rhs : value - rhs;
        }
        return value;
    }

    double parse_product() {
        double value = parse_unary();
        while (m_index < m_end) {
            const auto& op = m_tokens[m_index].text;
            if (op != "*" && op != "/") break;
            ++m_index;
            const double rhs = parse_unary();
            if (op == "*") value *= rhs;
            else if (rhs == 0.0) value = 0.0;
            else value /= rhs;
        }
        return value;
    }

    double parse_unary() {
        if (m_index < m_end && (m_tokens[m_index].text == "+" || m_tokens[m_index].text == "-")) {
            const bool negate = m_tokens[m_index++].text == "-";
            const double value = parse_unary();
            return negate ? -value : value;
        }
        return parse_primary();
    }

    double parse_primary() {
        if (m_index >= m_end) return 0.0;
        if (m_tokens[m_index].text == "(") {
            ++m_index;
            const double value = parse_sum();
            if (m_index < m_end && m_tokens[m_index].text == ")") ++m_index;
            return value;
        }
        const auto name = lower_ascii(m_tokens[m_index].text);
        if (name == "getdistance" && m_index + 1 < m_end) {
            ++m_index;
            if (m_index < m_end && m_tokens[m_index].text == ",") ++m_index;
            if (m_index < m_end) {
                const auto target = lower_ascii(unquote(m_tokens[m_index++].text));
                const auto key = "getdistance:" + target;
                if (const auto found = m_context.function_values.find(key);
                    found != m_context.function_values.end()) return found->second;
            }
            return 0.0;
        }
        if (name == "getsecondspassed") {
            ++m_index;
            if (const auto found = m_context.function_values.find(name);
                found != m_context.function_values.end()) return found->second;
            return 0.0;
        }
        if (m_index + 2 < m_end && m_tokens[m_index + 1].text == "->") {
            const auto receiver = lower_ascii(unquote(m_tokens[m_index].text));
            const auto method = lower_ascii(m_tokens[m_index + 2].text);
            if (method == "getaipackagedone") {
                m_index += 3;
                const auto key = "getaipackagedone:" + receiver;
                if (const auto found = m_context.function_values.find(key);
                    found != m_context.function_values.end()) return found->second;
                return 0.0;
            }
        }
        if (name == "getaipackagedone") {
            ++m_index;
            if (const auto found = m_context.function_values.find(name);
                found != m_context.function_values.end()) return found->second;
            return 0.0;
        }
        if ((name == "getjournalindex" || name == "getitemcount") && m_index + 1 < m_end) {
            const std::string key = lower_ascii(unquote(m_tokens[m_index + 1].text));
            m_index += 2;
            if (name == "getjournalindex") {
                const auto found = m_journals.find(key);
                return found == m_journals.end() ? 0.0 : static_cast<double>(found->second);
            }
            const auto found = m_item_counts.find(key);
            return found == m_item_counts.end() ? 0.0 : static_cast<double>(found->second);
        }
        if (m_index + 3 < m_end && m_tokens[m_index + 1].text == "->" &&
            lower_ascii(m_tokens[m_index + 2].text) == "getitemcount") {
            const std::string receiver = lower_ascii(unquote(m_tokens[m_index].text));
            const std::string key = lower_ascii(unquote(m_tokens[m_index + 3].text));
            m_index += 4;
            const auto found = m_item_counts.find(receiver + ":" + key);
            if (found != m_item_counts.end()) return static_cast<double>(found->second);
            if (receiver != "player") return 0.0;
            const auto player_item = m_item_counts.find(key);
            return player_item == m_item_counts.end() ? 0.0 : static_cast<double>(player_item->second);
        }
        return value_of(m_tokens[m_index++].text, m_context, m_locals);
    }

    const std::vector<keening::tes3::mwscript::Token>& m_tokens;
    std::size_t m_index;
    std::size_t m_end;
    const ScriptContext& m_context;
    const std::unordered_map<std::string, double>& m_locals;
    const std::unordered_map<std::string, int32_t>& m_journals;
    const std::unordered_map<std::string, int32_t>& m_item_counts;
};

double expression_value(const std::vector<keening::tes3::mwscript::Token>& tokens,
                        std::size_t begin, std::size_t end,
                        const ScriptContext& context,
                        const std::unordered_map<std::string, double>& locals,
                        const std::unordered_map<std::string, int32_t>& journals,
                        const std::unordered_map<std::string, int32_t>& item_counts) {
    if (begin >= end) return 0.0;
    return ArithmeticExpression(tokens, begin, end, context, locals, journals, item_counts).evaluate();
}

bool condition_value(const keening::tes3::mwscript::Statement& statement,
                     const ScriptContext& context,
                     const std::unordered_map<std::string, double>& locals,
                     const std::unordered_map<std::string, int32_t>& journals,
                     const std::unordered_map<std::string, int32_t>& item_counts) {
    const auto& tokens = statement.tokens;
    std::size_t begin = 1;
    std::size_t end = tokens.size();
    if (begin < end && tokens[begin].text == "(" && tokens[end - 1].text == ")") {
        int depth = 0;
        bool wraps_condition = true;
        for (std::size_t i = begin; i < end; ++i) {
            if (tokens[i].text == "(") ++depth;
            else if (tokens[i].text == ")" && --depth == 0 && i + 1 != end) {
                wraps_condition = false;
                break;
            }
        }
        if (wraps_condition) { ++begin; --end; }
    }
    if (begin >= end) return false;
    std::size_t comparison = end;
    int depth = 0;
    for (std::size_t i = begin; i < end; ++i) {
        if (tokens[i].text == "(") ++depth;
        else if (tokens[i].text == ")") --depth;
        else if (depth == 0 && (tokens[i].text == "==" || tokens[i].text == "!=" ||
                 tokens[i].text == ">" || tokens[i].text == "<" ||
                 tokens[i].text == ">=" || tokens[i].text == "<=")) {
            comparison = i;
            break;
        }
    }
    const double lhs = expression_value(tokens, begin, comparison, context, locals, journals, item_counts);
    if (comparison == end) return lhs != 0.0;
    if (comparison + 1 >= end) return false;
    const std::string& op = tokens[comparison].text;
    const double rhs = expression_value(tokens, comparison + 1, end, context, locals, journals, item_counts);
    if (op == "==") return lhs == rhs;
    if (op == "!=") return lhs != rhs;
    if (op == ">") return lhs > rhs;
    if (op == "<") return lhs < rhs;
    if (op == ">=") return lhs >= rhs;
    if (op == "<=") return lhs <= rhs;
    return false;
}

bool run_statements(const std::vector<keening::tes3::mwscript::Statement>& statements,
                    ScriptContext& context,
                    std::unordered_map<std::string, double>& locals,
                    std::unordered_map<std::string, int32_t>& journals,
                    std::unordered_map<std::string, int32_t>& item_counts,
                    std::vector<ScriptAction>& actions) {
    using keening::tes3::mwscript::StatementKind;
    for (const auto& statement : statements) {
        if (statement.kind == StatementKind::Script) {
            if (run_statements(statement.children, context, locals, journals, item_counts, actions)) return true;
            continue;
        }
        if (statement.kind == StatementKind::If) {
            std::vector<keening::tes3::mwscript::Statement> true_branch;
            const keening::tes3::mwscript::Statement* selected_branch = nullptr;
            for (const auto& child : statement.children) {
                if (child.kind == StatementKind::Else || child.kind == StatementKind::ElseIf) {
                    if (selected_branch == nullptr && child.kind == StatementKind::ElseIf &&
                        condition_value(child, context, locals, journals, item_counts)) selected_branch = &child;
                    else if (selected_branch == nullptr && child.kind == StatementKind::Else)
                        selected_branch = &child;
                } else {
                    true_branch.push_back(child);
                }
            }
            if (condition_value(statement, context, locals, journals, item_counts)) {
                if (run_statements(true_branch, context, locals, journals, item_counts, actions)) return true;
            } else if (selected_branch != nullptr) {
                if (run_statements(selected_branch->children, context, locals, journals, item_counts, actions)) return true;
            }
            continue;
        }
        if (statement.kind == StatementKind::While) {
            // Retail scripts are data, so cap iterations to prevent malformed
            // or unexpectedly stateful loops from blocking the game thread.
            constexpr std::size_t kMaxWhileIterations = 1024;
            for (std::size_t iteration = 0; iteration < kMaxWhileIterations &&
                    condition_value(statement, context, locals, journals, item_counts); ++iteration) {
                if (run_statements(statement.children, context, locals, journals, item_counts, actions))
                    return true;
            }
            continue;
        }
        if (statement.kind == StatementKind::Assignment && statement.tokens.size() >= 4) {
            const auto& tokens = statement.tokens;
            const auto key = lower_ascii(tokens[1].text);
            const double value = expression_value(tokens, 3, tokens.size(), context, locals,
                                                  journals, item_counts);
            if (locals.contains(key) || !context.globals.contains(key)) locals[key] = value;
            else context.globals[key] = value;
            continue;
        }
        if (statement.kind != StatementKind::Command || statement.tokens.empty()) continue;
        const auto& tokens = statement.tokens;
        std::size_t name_index = 0;
        std::string receiver;
        if (tokens.size() >= 3 && tokens[1].text == "->") {
            receiver = tokens[0].text;
            name_index = 2;
        }
        const auto name = lower_ascii(tokens[name_index].text);
        if (receiver.empty() && lower_ascii(context.event) == "dialogue" &&
            (name == "additem" || name == "removeitem" || name == "moddisposition"
                || name == "setfight")) {
            receiver = context.dialogue_speaker_id.empty()
                ? "Player" : context.dialogue_speaker_id;
        }
        if (name == "return") return true;
        if (name == "inc" || name == "dec" || name == "mod") {
            if (name_index + 1 >= tokens.size()) continue;
            const auto key = lower_ascii(tokens[name_index + 1].text);
            auto local = locals.find(key);
            auto global = context.globals.find(key);
            double& value = local != locals.end() || global == context.globals.end()
                ? locals[key] : global->second;
            if (name == "inc") value += 1.0;
            else if (name == "dec") value -= 1.0;
            else if (name_index + 2 < tokens.size()) {
                const double divisor = expression_value(tokens, name_index + 2,
                    tokens.size(), context, locals, journals, item_counts);
                if (divisor != 0.0) value = std::fmod(value, divisor);
            }
            continue;
        }
        if (name == "enablemagicmenu") {
            ScriptAction action;
            action.kind = ScriptAction::Kind::EnableMagicMenu;
            actions.push_back(std::move(action));
        } else if (name == "disablemagicmenu") {
            ScriptAction action;
            action.kind = ScriptAction::Kind::DisableMagicMenu;
            actions.push_back(std::move(action));
        } else if (name == "enablemapmenu" || name == "enableplayerjumping"
                   || name == "enableplayerfighting" || name == "enableplayermagic") {
            ScriptAction action;
            if (name == "enablemapmenu") action.kind = ScriptAction::Kind::EnableMapMenu;
            else if (name == "enableplayerjumping")
                action.kind = ScriptAction::Kind::EnablePlayerJumping;
            else if (name == "enableplayerfighting")
                action.kind = ScriptAction::Kind::EnablePlayerFighting;
            else action.kind = ScriptAction::Kind::EnablePlayerMagic;
            actions.push_back(std::move(action));
        } else if (name == "forcesneak" || name == "clearforcesneak") {
            ScriptAction action;
            action.kind = name == "forcesneak" ? ScriptAction::Kind::ForceSneak
                                                 : ScriptAction::Kind::ClearForceSneak;
            action.receiver = std::move(receiver);
            actions.push_back(std::move(action));
        } else if (name == "aitravel" || name == "aiwander") {
            ScriptAction action;
            action.kind = name == "aitravel" ? ScriptAction::Kind::AiTravel
                                               : ScriptAction::Kind::AiWander;
            action.receiver = std::move(receiver);
            for (std::size_t index = name_index + 1; index < tokens.size(); ++index) {
                if (tokens[index].text == ",") continue;
                action.numeric_arguments.push_back(expression_value(
                    tokens, index, index + 1, context, locals, journals, item_counts));
            }
            actions.push_back(std::move(action));
        } else if ((name == "startscript" || name == "stopscript") &&
                   name_index + 1 < tokens.size()) {
            ScriptAction action;
            action.kind = name == "startscript" ? ScriptAction::Kind::StartScript
                                                  : ScriptAction::Kind::StopScript;
            action.script_id = unquote(tokens[name_index + 1].text);
            actions.push_back(std::move(action));
        } else if (name == "addtopic" && name_index + 1 < tokens.size()) {
            ScriptAction action;
            action.kind = ScriptAction::Kind::AddTopic;
            action.topic_id = unquote(tokens[name_index + 1].text);
            actions.push_back(std::move(action));
        } else if (name == "choice") {
            ScriptAction action;
            action.kind = ScriptAction::Kind::DialogueChoice;
            for (std::size_t index = name_index + 1; index + 1 < tokens.size();) {
                if (tokens[index].text == ",") {
                    ++index;
                    continue;
                }
                const auto label = unquote(tokens[index].text);
                ++index;
                if (tokens[index].text == ",") ++index;
                if (index >= tokens.size()) break;
                const double value = expression_value(tokens, index, index + 1,
                    context, locals, journals, item_counts);
                action.choice_labels.push_back(label);
                action.choice_values.push_back(static_cast<int32_t>(value));
                ++index;
            }
            if (!action.choice_labels.empty()) actions.push_back(std::move(action));
        } else if (name == "goodbye") {
            ScriptAction action;
            action.kind = ScriptAction::Kind::Goodbye;
            actions.push_back(std::move(action));
        } else if ((name == "moddisposition" || name == "setfight")
                && name_index + 1 < tokens.size()) {
            ScriptAction action;
            action.kind = name == "moddisposition" ? ScriptAction::Kind::ModDisposition
                                                     : ScriptAction::Kind::SetFight;
            action.receiver = std::move(receiver);
            action.actor_value = static_cast<int32_t>(expression_value(tokens,
                name_index + 1, name_index + 2, context, locals, journals, item_counts));
            actions.push_back(std::move(action));
        } else if (name == "modpcfacrep" && name_index + 2 < tokens.size()) {
            ScriptAction action;
            action.kind = ScriptAction::Kind::ModifyPlayerFactionReputation;
            action.actor_value = static_cast<int32_t>(expression_value(tokens,
                name_index + 1, name_index + 2, context, locals, journals, item_counts));
            action.faction_id = unquote(tokens[name_index + 2].text);
            actions.push_back(std::move(action));
        } else if (name == "modreputation" && name_index + 1 < tokens.size()) {
            ScriptAction action;
            action.kind = ScriptAction::Kind::ModifyPlayerReputation;
            action.actor_value = static_cast<int32_t>(expression_value(tokens,
                name_index + 1, name_index + 2, context, locals, journals, item_counts));
            actions.push_back(std::move(action));
        } else if (name == "setreputation" && name_index + 1 < tokens.size()) {
            ScriptAction action;
            action.kind = ScriptAction::Kind::SetPlayerReputation;
            action.actor_value = static_cast<int32_t>(expression_value(tokens,
                name_index + 1, name_index + 2, context, locals, journals, item_counts));
            actions.push_back(std::move(action));
        } else if ((name == "pcjoinfaction" || name == "pcleavefaction"
                    || name == "pcexpell" || name == "pcclearexpelled"
                    || name == "pcraiserank" || name == "pclowerrank")
                   && name_index + 1 < tokens.size()) {
            ScriptAction action;
            if (name == "pcjoinfaction")
                action.kind = ScriptAction::Kind::JoinPlayerFaction;
            else if (name == "pcleavefaction")
                action.kind = ScriptAction::Kind::LeavePlayerFaction;
            else if (name == "pcexpell")
                action.kind = ScriptAction::Kind::ExpelPlayerFaction;
            else if (name == "pcclearexpelled")
                action.kind = ScriptAction::Kind::ClearPlayerFactionExpulsion;
            else if (name == "pcraiserank")
                action.kind = ScriptAction::Kind::RaisePlayerFactionRank;
            else
                action.kind = ScriptAction::Kind::LowerPlayerFactionRank;
            action.faction_id = unquote(tokens[name_index + 1].text);
            actions.push_back(std::move(action));
        } else if (name == "messagebox") {
            ScriptAction action;
            action.kind = ScriptAction::Kind::MessageBox;
            if (tokens.size() > 1) action.text = unquote(tokens[1].text);
            for (std::size_t index = 2; index < tokens.size(); ++index)
                action.buttons.push_back(unquote(tokens[index].text));
            actions.push_back(std::move(action));
        } else if ((name == "journal" || name == "setjournalindex") && tokens.size() >= 3) {
            ScriptAction action;
            action.kind = ScriptAction::Kind::JournalUpdate;
            action.quest_id = unquote(tokens[1].text);
            action.journal_index = static_cast<int32_t>(value_of(tokens[2].text, context, locals));
            action.adds_journal_entry = name == "journal";
            auto& current_index = journals[lower_ascii(action.quest_id)];
            if (name == "journal") current_index = std::max(current_index, action.journal_index);
            else current_index = action.journal_index;
            actions.push_back(std::move(action));
        } else if (name == "additem" || name == "removeitem") {
            std::vector<std::string> arguments;
            for (std::size_t index = name_index + 1; index < tokens.size(); ++index) {
                if (tokens[index].text == ",") continue;
                arguments.push_back(tokens[index].text);
            }
            if (arguments.size() < 2) continue;
            ScriptAction action;
            action.kind = name == "additem" ? ScriptAction::Kind::AddItem
                                              : ScriptAction::Kind::RemoveItem;
            action.receiver = std::move(receiver);
            action.item_id = unquote(arguments[0]);
            action.item_count = static_cast<int32_t>(value_of(arguments[1], context, locals));
            const auto item_key = lower_ascii(action.item_id);
            if (lower_ascii(action.receiver) == "player" && action.item_count > 0) {
                auto& held_count = item_counts[item_key];
                if (name == "additem") held_count += action.item_count;
                else if (held_count >= action.item_count) held_count -= action.item_count;
            }
            actions.push_back(std::move(action));
        }
    }
    return false;
}

} // namespace

ScriptAnalysis analyze_script(const keening::tes3::ScriptRecord& script) {
    ScriptAnalysis result;
    result.script_id = script.editor_id;
    const auto parsed = script.parse_source();
    if (!parsed.ok()) return result;
    for (const auto& root : parsed.scripts) collect_commands(root, result);
    return result;
}

ObjectScriptBinding resolve_object_script(
    const keening::tes3::WorldData& world, const keening::tes3::CellReference& reference) {
    ObjectScriptBinding result;
    result.object_id = reference.object_id;
    result.script_id = reference.script_id;
    result.from_reference = !result.script_id.empty();
    if (result.script_id.empty()) result.script_id = find_base_script(world, reference.object_id);
    if (!result.script_id.empty()) result.script_record_found = has_script_record(world, result.script_id);
    return result;
}

std::vector<ScriptAction> execute_basic_script(const keening::tes3::ScriptRecord& script,
                                               const ScriptContext& context,
                                               std::unordered_map<std::string, double>& local_state,
                                               std::unordered_map<std::string, int32_t>* journal_state,
                                               std::unordered_map<std::string, double>* global_state) {
    std::vector<ScriptAction> actions;
    const auto parsed = script.parse_source();
    if (!parsed.ok()) return actions;
    auto journals = context.journal_indices;
    auto item_counts = context.item_counts;
    if (journal_state) {
        for (const auto& [quest_id, index] : *journal_state)
            journals[lower_ascii(quest_id)] = index;
    }
    ScriptContext execution_context = context;
    if (global_state) {
        for (const auto& [name, value] : *global_state)
            execution_context.globals[lower_ascii(name)] = value;
    }
    for (const auto& variable : script.variables) {
        if (!variable.name.empty())
            local_state.try_emplace(lower_ascii(variable.name), variable.value);
    }
    run_statements(parsed.scripts, execution_context, local_state, journals, item_counts, actions);
    if (journal_state) *journal_state = std::move(journals);
    if (global_state) *global_state = std::move(execution_context.globals);
    return actions;
}

} // namespace wraithguard::tes3
