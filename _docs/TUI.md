# Vivec TUI

`vivec tui` is the interactive terminal interface for the command-line baker. It is intentionally dependency-free so it works in the native Termux environment without ncurses or a graphical runtime.

The TUI is organized by subsystem and keeps Wraithguard/Godowind commands contextual: a native Vivec build exposes Keening/Sunder/workspace commands, while a build with Wraithguard enabled also exposes Godot bake/project commands. The main menus cover workspace settings, plugin data, assets, media, Wraithguard/Godowind, and status.

The TUI is a front end over the same Vivec commands; it does not introduce a second conversion implementation.
