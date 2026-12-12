#include "keening/tes3/mwscript/parser.hpp"

#include <cassert>
#include <string>

using keening::tes3::mwscript::Parser;
using keening::tes3::mwscript::StatementKind;

int main() {
    Parser parser;
    const auto valid = parser.parse(
        "begin DoorScript\n"
        "  short state ; local state\n"
        "  set state to 1\n"
        "  if ( state == 1 )\n"
        "    MessageBox, \"open; close\"\n"
        "    while state < 4\n"
        "      set state to state + 1\n"
        "    endwhile\n"
        "  else\n"
        "    Activate\n"
        "  endif\n"
        "end DoorScript\n");
    assert(valid.ok());
    assert(valid.scripts.size() == 1);
    assert(valid.scripts.front().kind == StatementKind::Script);
    assert(valid.scripts.front().children.size() == 3);
    assert(valid.scripts.front().children[0].kind == StatementKind::VariableDeclaration);
    assert(valid.scripts.front().children[1].kind == StatementKind::Assignment);
    assert(valid.scripts.front().children[2].kind == StatementKind::If);
    assert(valid.scripts.front().children[2].children.size() == 3);
    assert(valid.scripts.front().children[2].children[0].kind == StatementKind::Command);
    assert(valid.scripts.front().children[2].children[1].kind == StatementKind::While);
    assert(valid.scripts.front().children[2].children[1].children.size() == 1);
    assert(valid.scripts.front().children[2].children[2].kind == StatementKind::Else);
    assert(valid.scripts.front().children[2].children[2].children.size() == 1);
    assert(valid.scripts.front().children[2].children[2].children[0].kind == StatementKind::Command);

    const auto tokens = parser.parse("begin Script\n  set\tstate\tto\t1\n"
        "  \"door;name\"->Activate\nend script\n");
    if (!tokens.ok()) return 1;
    const auto& command = tokens.scripts.front().children[1].tokens;
    if (command.size() != 3 || command[0].column != 3 || command[1].text != "->") return 2;
    if (parser.parse("begin A\n set x to\nend B\n").diagnostics.size() != 2) return 3;

    const auto invalid = parser.parse(
        "set value to 1\n"
        "begin Broken\n"
        "  if\n"
        "  set value 2\n"
        "end Broken\n");
    assert(!invalid.ok());
    assert(invalid.diagnostics.size() >= 3);

    const auto unterminated = parser.parse("begin MissingEnd\n  while ready\nend MissingEnd\n");
    assert(!unterminated.ok());
    assert(unterminated.diagnostics.back().message.find("endwhile") != std::string::npos);
}
