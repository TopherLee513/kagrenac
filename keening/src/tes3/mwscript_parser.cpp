#include "keening/tes3/mwscript/parser.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string_view>

namespace keening::tes3::mwscript {
namespace {

std::string trim(std::string value) {
    const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char c) {
        return std::isspace(c) != 0;
    });
    if (first == value.end()) return {};
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char c) {
        return std::isspace(c) != 0;
    }).base();
    return {first, last};
}

std::string lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string first_word(const std::string& line) {
    const auto end = line.find_first_of(" \t");
    return lower(std::string_view(line).substr(0, end));
}

struct OpenBlock {
    Statement* statement = nullptr;
    std::string expected_end;
    std::size_t line = 1;
    Statement* branch_owner = nullptr;
    bool has_else = false;
};

} // namespace

ParseResult Parser::parse(const std::string& source) const {
    ParseResult result;
    std::istringstream input(source);
    std::string raw_line;
    std::vector<OpenBlock> blocks;
    std::size_t line_number = 0;

    while (std::getline(input, raw_line)) {
        ++line_number;
        if (!raw_line.empty() && raw_line.back() == '\r') raw_line.pop_back();
        auto line = trim(raw_line);
        if (line.empty() || line.front() == ';') continue;

        // Strip comments only outside a quoted string.
        bool quoted = false;
        bool escaped = false;
        for (std::size_t i = 0; i < line.size(); ++i) {
            const char c = line[i];
            if (escaped) { escaped = false; continue; }
            if (c == '\\' && quoted) { escaped = true; continue; }
            if (c == '"') { quoted = !quoted; continue; }
            if (c == ';' && !quoted) { line = trim(line.substr(0, i)); break; }
        }
        if (line.empty()) continue;
        if (quoted) {
            result.diagnostics.push_back({line_number, raw_line.size() + 1,
                                          "unterminated string literal"});
            continue;
        }

        const auto word = first_word(line);
        Statement statement;
        statement.line = line_number;
        statement.source = line;

        if (word == "begin") {
            if (!blocks.empty()) {
                result.diagnostics.push_back({line_number, 1, "begin cannot be nested inside another block"});
                continue;
            }
            const auto name = trim(line.substr(std::min<std::size_t>(line.size(), 5)));
            if (name.empty()) {
                result.diagnostics.push_back({line_number, 1, "begin requires a script name"});
                continue;
            }
            statement.kind = StatementKind::Script;
            result.scripts.push_back(std::move(statement));
            blocks.push_back({&result.scripts.back(), "end", line_number, nullptr, false});
            continue;
        }

        if (word == "end") {
            if (blocks.empty()) {
                result.diagnostics.push_back({line_number, 1, "end without an open block"});
                continue;
            }
            if (blocks.back().expected_end != "end") {
                result.diagnostics.push_back({line_number, 1, "end closes the wrong block"});
                continue;
            }
            statement.kind = StatementKind::End;
            blocks.pop_back();
            continue;
        }

        if (blocks.empty()) {
            result.diagnostics.push_back({line_number, 1, "statement appears outside a begin/end script"});
            continue;
        }

        Statement* parent = blocks.back().statement;
        if (word == "if") {
            if (trim(line.substr(2)).empty()) {
                result.diagnostics.push_back({line_number, 1, "if statement requires a condition"});
                continue;
            }
            statement.kind = StatementKind::If;
            parent->children.push_back(std::move(statement));
            Statement* if_statement = &parent->children.back();
            blocks.push_back({if_statement, "endif", line_number, if_statement, false});
        } else if (word == "elseif") {
            if (blocks.size() < 2 || blocks.back().expected_end != "endif" \
                    || blocks.back().branch_owner == nullptr || blocks.back().has_else) {
                result.diagnostics.push_back({line_number, 1, "elseif without an open if block"});
                continue;
            }
            statement.kind = StatementKind::ElseIf;
            Statement* owner = blocks.back().branch_owner;
            owner->children.push_back(std::move(statement));
            blocks.back().statement = &owner->children.back();
        } else if (word == "else") {
            if (blocks.size() < 2 || blocks.back().expected_end != "endif" \
                    || blocks.back().branch_owner == nullptr || blocks.back().has_else) {
                result.diagnostics.push_back({line_number, 1, "else without an open if block"});
                continue;
            }
            statement.kind = StatementKind::Else;
            Statement* owner = blocks.back().branch_owner;
            owner->children.push_back(std::move(statement));
            blocks.back().statement = &owner->children.back();
            blocks.back().has_else = true;
        } else if (word == "endif") {
            if (blocks.back().expected_end != "endif") {
                result.diagnostics.push_back({line_number, 1, "endif without an open if block"});
                continue;
            }
            blocks.pop_back();
        } else if (word == "while") {
            if (trim(line.substr(5)).empty()) {
                result.diagnostics.push_back({line_number, 1, "while statement requires a condition"});
                continue;
            }
            statement.kind = StatementKind::While;
            parent->children.push_back(std::move(statement));
            blocks.push_back({&parent->children.back(), "endwhile", line_number, nullptr, false});
        } else if (word == "endwhile") {
            if (blocks.back().expected_end != "endwhile") {
                result.diagnostics.push_back({line_number, 1, "endwhile without an open while block"});
                continue;
            }
            blocks.pop_back();
        } else if (word == "short" || word == "long" || word == "float" || word == "string") {
            if (trim(line.substr(word.size())).empty()) {
                result.diagnostics.push_back({line_number, 1, "variable declaration requires a name"});
                continue;
            }
            statement.kind = StatementKind::VariableDeclaration;
            parent->children.push_back(std::move(statement));
        } else if (word == "set") {
            if (lower(line).find(" to ") == std::string::npos) {
                result.diagnostics.push_back({line_number, 1, "set statement requires 'to'"});
                continue;
            }
            statement.kind = StatementKind::Assignment;
            parent->children.push_back(std::move(statement));
        } else {
            statement.kind = StatementKind::Command;
            parent->children.push_back(std::move(statement));
        }
    }

    for (const auto& block : blocks) {
        result.diagnostics.push_back({block.line, 1, "unterminated block; expected " + block.expected_end});
    }
    return result;
}

} // namespace keening::tes3::mwscript
