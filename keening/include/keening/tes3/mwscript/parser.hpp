#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace keening::tes3::mwscript {

enum class StatementKind {
    Script,
    VariableDeclaration,
    Assignment,
    If,
    ElseIf,
    Else,
    While,
    Command,
    End
};

enum class TokenKind { Word, Number, String, Symbol };

struct Token {
    TokenKind kind;
    std::size_t column;
    std::string text;
};

struct Statement {
    StatementKind kind = StatementKind::Command;
    std::size_t line = 1;
    std::string source;
    std::vector<Statement> children;
    std::vector<Token> tokens;
};

struct Diagnostic {
    std::size_t line = 1;
    std::size_t column = 1;
    std::string message;
};

struct ParseResult {
    std::vector<Statement> scripts;
    std::vector<Diagnostic> diagnostics;

    [[nodiscard]] bool ok() const noexcept { return diagnostics.empty(); }
};

/**
 * Parse MWScript's line-oriented block structure and common statement forms.
 * Statements retain source text and column-aware tokens. Expression evaluation
 * and command semantics are outside this parser.
 */
class Parser {
public:
    [[nodiscard]] ParseResult parse(const std::string& source) const;
    /** Parse an INFO result block whose commands are embedded without a
     * standalone begin/end script wrapper. */
    [[nodiscard]] ParseResult parse_fragment(const std::string& source) const;
};

} // namespace keening::tes3::mwscript
