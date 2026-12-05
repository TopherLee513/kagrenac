# XBOX360 REXGLUE

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Feasibility

- [x] Inspect installed SDK package and CLI help
- [x] Identify supported host architecture from the installed executable
- [x] Identify exported runtime APIs from public headers and shim inventory
- [x] Review the installed tool license and third-party notices
- [x] Determine integration suitability
- [x] Document limitations

## Optional integration

- [ ] Pin SDK revision
- [ ] Configurable SDK path
- [ ] Optional ENABLE_REXGLUE
- [ ] No unconditional downloads
- [ ] Keep portable core independent
- [ ] Minimal supported integration prototype
- [ ] Lifecycle, input and resource tests
- [ ] Verify host execution

## Native Xbox 360 (future separate branch)

- [ ] Identify legally usable native toolchain
- [ ] Verify PowerPC compiler and ABI
- [ ] Graphics, audio and input APIs
- [ ] Filesystem and memory constraints
- [ ] Build and package executable
- [ ] Test real hardware

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `4ab768e` + local changes | ReXGlue CLI version 0.12.0 ran using the host's installed Steam runtime loader and a newer local C++ runtime. `--help` and `list shim --json` worked. The CLI is an x86_64 Linux host executable. | ReXGlue recompiles supported Xbox 360 code for host execution. It is not a native Xbox 360 compiler or deployment tool. The installed runtime license is separate from the GPL-2.0-or-later tool, and the SDK says titles do not link the ReXGlue tool. No game XEX was present for a project initialization or recompilation test. The installed host SDK also requires glibc 2.38 and newer libstdc++ than the Mint 21.1 host provides directly. |
| `4ab768e` + local changes | `cmake --build --preset cli-desktop --parallel 2` completed with no rebuild required. `ctest --preset cli-desktop`: 10/10 passed. | ReXGlue research documentation only; core desktop build and tests remain green. |

## Decision

Keep ReXGlue as an optional host-side reverse-engineering and compatibility
test path. Do not add its runtime or dependencies to Kagrenac's console targets.
Consider an optional integration only after a user-owned, redistributable XEX
fixture and license review for the SDK runtime are available. Native Xbox 360
support remains a separate, unimplemented toolchain effort.
| | | |
