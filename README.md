# SteamControllerVI

A VISE native mod project for Steam Controller 2026 input on GTA VI.

**Status:** native configuration foundation and initial VISE game-context provider implemented. A manual GTA VI smoke test confirmed on-foot and in-vehicle detection in one session. SDL3/HID device discovery, Steam Controller decoding, game-input injection, and the in-game settings UI are not implemented yet.

## Goals

- Detect and read Steam Controller 2026 through a verified input backend.
- Support both touchpads, gyro, rear paddles, and haptics where the active backend exposes them.
- Provide editable profiles for on-foot, driving, aiming, and flying.
- Keep hardware I/O in native code. Keep presentation and user-editable settings in Luau.
- Fail safely when the controller or optional input backend is unavailable.

## Architecture

```text
Steam Controller 2026
        |
        v
Input backend (SDL3 / HIDAPI — to be implemented and verified)
        |
        v
native controller state + mapping
        |
        v
VISE plugin / game-input adapter
        ^
        |
Luau settings UI <-> JSON configuration
```

The backend is intentionally not selected or linked yet. Do not assume that VISE exposes its internal SDL3 instance to third-party plugins. Confirm the supported input path before adding SDL3 calls or hooking functions.

## Repository layout

- `native/` — VISE C++20 plugin and controller mapping core.
- `luau/` — planned VISE settings UI.
- `config/` — default profile and configuration schema.
- `docs/` — implementation notes and verification checklist.
- `tests/` — native C++ test runner, config unit tests and planned test-layer structure.
- `THIRD_PARTY_NOTICES.md` — third-party dependency licenses.

## Requirements

- Windows x64.
- Visual Studio 2022 with the C++ workload.
- CMake 3.24 or newer.
- VISE Developer SDK matching the installed VISE runtime.

## Build

Set `VISE_SDK_INCLUDE_DIR` to the SDK `include` directory. It must contain `vise.h`.

```powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR="C:/path/to/VISE-SDK/include"
cmake --build build --config Release
```

The build uses the pinned nlohmann/json 3.12.0 dependency. CMake downloads the verified release archive when that exact package is not installed. Set `-DSCVI_FETCH_DEPENDENCIES=OFF` to require an installed package for offline builds.

The plugin output is written to `build/native/Release/SteamControllerVI.asi` (Visual Studio multi-config generator).

## Documentation

See [development roadmap](docs/ROADMAP.md) for implementation stages, current status and acceptance criteria.

See [docs/README.md](docs/README.md) for the full implementation guide. The documentation set includes:

- [Implementation guide](docs/IMPLEMENTATION_GUIDE.md) — architecture, dependencies, stages and lifecycle.
- [Native implementation](docs/NATIVE_IMPLEMENTATION.md) — C++ modules, worker lifecycle, Event Bus bridge and CMake integration.
- [Game context provider](docs/GAME_CONTEXT.md) — VISE player-state reads, runtime smoke-test evidence, transition logs and limitations.
- [SDL3 input backend](docs/INPUT_BACKEND.md) — device discovery, touchpads, paddles, sensors and haptics.
- [Mapper algorithms](docs/MAPPER_AND_ALGORITHMS.md) — normalized state, deadzones, D-pad sectors, gyro and paddle state machine.
- [Game input and camera hook](docs/GAME_INPUT_AND_CAMERA_HOOK.md) — VISE hooks, build checks, VODKA conflicts and output-path limitations.
- [Luau UI and profiles](docs/UI_AND_PROFILES.md) — UI Kit, Event Bus, storage, schema v2 and four paddle bindings.
- [Configuration core](docs/CONFIGURATION_IMPLEMENTATION.md) — implemented C++ model, validation, JSON parsing, serialization and v1 migration.
- [Testing and release](docs/TESTING_AND_RELEASE.md) — hardware matrix, unit tests, diagnostics and release gates.

The documents distinguish implemented scaffold code from planned work and experimental features. Read the camera-hook and game-output limitations before implementing input injection.

## GitHub Actions

The Windows CI workflow builds the Windows x64 plugin, runs the native tests, and uploads the package as the `SteamControllerVI-windows-x64` artifact. A separate Ubuntu/Clang job runs the portable native test suite with AddressSanitizer and UndefinedBehaviorSanitizer. The package contains `SteamControllerVI.asi`, the default configuration, the JSON schema, and the required notices. Artifacts are retained for 14 days.

To download a build, open **Actions**, select **CI and Windows x64 artifact**, open a successful run, and download the artifact from the Artifacts section.

The **Cleanup GitHub Actions runs** workflow is manual. Select one mode:

- `all` — all completed workflow runs.
- `failed` — runs with conclusion `failure`.
- `older_than_1_day` — completed runs created more than 24 hours ago.

The workflow starts in dry-run mode. Review its run summary first. To delete runs, set `dry_run` to `false` and enter `DELETE` in the confirmation field. The cleanup excludes the current cleanup run and all queued or running workflows. Deleting a workflow run also removes its logs and artifacts. It does not delete Actions caches.

The shared test harness and current coverage are documented in [tests/README.md](tests/README.md). Configuration and GameContext unit tests are implemented. A separate manual GTA VI/VISE smoke test confirmed basic player/on-foot/vehicle reads; backend, mapper, broader VISE integration, camera, game-output and hardware test groups remain planned.

## Current implementation

- [x] Initial repository structure.
- [x] CMake build entry point.
- [x] Minimal VISE C ABI plugin lifecycle.
- [x] Configuration defaults and schema v2.
- [x] Native JSON validation, serialization and schema v1 migration.
- [x] Controller configuration types, strict validation, serialization, migration and unit tests.
- [x] Initial GameContext provider, VISE adapter and transition diagnostics; basic OnFoot/InVehicle runtime smoke test recorded.
- [ ] SDL3/HID backend.
- [ ] Steam Controller 2026 device identification and capability probing.
- [ ] Gyro and touchpad calibration.
- [ ] VISE Luau settings UI and persistence bridge.
- [ ] Game input adapter and end-to-end testing.

## Safety and compatibility

Do not hard-code device IDs or claim support for a connection mode until it has been tested on the actual controller and backend. Keep the hardware backend behind an interface so SDL3, HIDAPI, or a future VISE input API can be evaluated independently.

## License

MIT. See [LICENSE](LICENSE).
