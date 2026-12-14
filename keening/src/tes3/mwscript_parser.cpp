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

std::vector<Token> tokenize(std::string_view text, std::size_t column) {
    std::vector<Token> tokens;
    for (std::size_t i = 0; i < text.size();) {
        if (std::isspace(static_cast<unsigned char>(text[i]))) {
            ++i;
            continue;
        }
        const auto start = i++;
        const char first = text[start];
        auto kind = TokenKind::Symbol;
        if (first == '"') {
            kind = TokenKind::String;
            while (i < text.size()) {
                const char c = text[i++];
                if (c == '"') break;
                if (c == '\\' && i < text.size()) ++i;
            }
        } else if (std::isdigit(static_cast<unsigned char>(first)) ||
                   (first == '.' && i < text.size() &&
                    std::isdigit(static_cast<unsigned char>(text[i])))) {
            kind = TokenKind::Number;
            while (i < text.size() &&
                   (std::isdigit(static_cast<unsigned char>(text[i])) || text[i] == '.')) ++i;
        } else if (std::isalpha(static_cast<unsigned char>(first)) || first == '_') {
            kind = TokenKind::Word;
            while (i < text.size() &&
                   (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_')) ++i;
        } else if (i < text.size() &&
                   ((first == '-' && text[i] == '>') ||
                    ((first == '=' || first == '!' || first == '<' || first == '>') && text[i] == '='))) {
            ++i;
        }
        tokens.push_back({kind, column + start, std::string(text.substr(start, i - start))});
    }
    return tokens;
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

        Statement statement;
        statement.line = line_number;
        statement.source = line;
        statement.tokens = tokenize(line, raw_line.find(line) + 1);
        const auto word = lower(statement.tokens.front().text);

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
            const auto& opening = blocks.back().statement->tokens;
            if (statement.tokens.size() > 1 &&
                (statement.tokens.size() != 2 || opening.size() < 2 ||
                 lower(statement.tokens[1].text) != lower(opening[1].text))) {
                result.diagnostics.push_back({line_number, statement.tokens[1].column,
                                              "end name does not match begin"});
            }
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
            if (statement.tokens.size() == 1) {
                result.diagnostics.push_back({line_number, 1, "elseif requires a condition"});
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
            const auto& tokens = statement.tokens;
            const auto separator = std::find_if(tokens.begin() + 1, tokens.end(), [](const Token& token) {
                return token.kind == TokenKind::Word && lower(token.text) == "to";
            });
            if (separator == tokens.end() || separator == tokens.begin() + 1 ||
                separator + 1 == tokens.end()) {
                result.diagnostics.push_back({line_number, tokens.front().column,
                                              "set requires a target and a value separated by 'to'"});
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

ParseResult Parser::parse_fragment(const std::string& source) const {
    constexpr std::string_view prefix = "begin __mwscript_fragment\n";
    std::string wrapped(prefix);
    wrapped += source;
    if (!source.empty() && source.back() != '\n') wrapped.push_back('\n');
    wrapped += "end __mwscript_fragment";
    auto result = parse(wrapped);
    for (auto& diagnostic : result.diagnostics) {
        if (diagnostic.line > 1) --diagnostic.line;
    }
    return result;
}

} // namespace keening::tes3::mwscript
