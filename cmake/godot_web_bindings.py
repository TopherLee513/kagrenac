"""List generated C++ sources outside the Godowind godot-cpp 4.3 build profile."""

from contextlib import redirect_stdout
import sys

bindings, output, api, profile = sys.argv[1:]
sys.path.insert(0, bindings)
from binding_generator import get_file_list

# Use godot-cpp's own class, inheritance and method dependency resolution.
with redirect_stdout(sys.stderr):
    all_sources = get_file_list(api, output, sources=True)
    required = set(get_file_list(api, output, sources=True, profile_filepath=profile))

print(";".join(path for path in all_sources if path not in required))
