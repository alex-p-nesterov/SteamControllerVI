# SteamControllerVI

A VISE native mod project for Steam Controller 2026 input on GTA VI.

**Status:** the configuration foundation is implemented on `main`. The `feature/sdl3-input-backend` branch adds an SDL 3.4.22 backend, a standalone device/input probe and input conversion unit tests. Physical Steam Controller validation is still pending. Game-input injection, camera integration and the in-game settings UI are not implemented.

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
Input backend (SDL3 3.4.22 — implemented on feature branch; hardware validation pending)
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

The current backend is a separate SDL3 instance. It does not assume that VISE exposes its internal SDL instance. It reads physical input only; it does not call GTA VI natives, inject game controls or install hooks. See `docs/SDL3_INPUT_POC.md` for the current boundaries and hardware acceptance matrix.

## Repository layout

- `native/` — VISE C++20 plugin, backend-independent controller state and SDL3 backend.
- `luau/` — planned VISE settings UI.
- `config/` — default profile and configuration schema.
- `docs/` — implementation notes and verification checklist.
- `tools/` — standalone SDL3 controller diagnostic probe.
- `tests/` — native C++ test runner, configuration tests and input conversion tests.
- `THIRD_PARTY_NOTICES.md` — third-party dependency licenses.

## Requirements

- Windows x64.
- Visual Studio 2022 with the C++ workload.
- CMake 3.24 or newer.
- SDL 3.4.22 (CMake fetches the pinned static source build by default).
- VISE Developer SDK matching the installed VISE runtime (only when building the `.asi` plugin).

## Build

Build the plugin and standalone input probe:

```powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR="C:/path/to/VISE-SDK/include" -DSCVI_BUILD_INPUT_PROBE=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

To build the SDL3 probe and tests without the VISE SDK or `.asi` plugin:

```powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON -DSCVI_BUILD_INPUT_PROBE=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

See [SDL3 Input POC](docs/SDL3_INPUT_POC.md) for probe commands and the hardware matrix.

The build uses the pinned nlohmann/json 3.12.0 dependency. CMake downloads the verified release archive when that exact package is not installed. Set `-DSCVI_FETCH_DEPENDENCIES=OFF` to require an installed package for offline builds.

The plugin output is written to `build/native/Release/SteamControllerVI.asi` (Visual Studio multi-config generator).

## Documentation

See [development roadmap](docs/ROADMAP.md) for implementation stages, current status and acceptance criteria.

See [docs/README.md](docs/README.md) for the full implementation guide. The documentation set includes:

- [Implementation guide](docs/IMPLEMENTATION_GUIDE.md) — architecture, dependencies, stages and lifecycle.
- [Native implementation](docs/NATIVE_IMPLEMENTATION.md) — C++ modules, worker lifecycle, Event Bus bridge and CMake integration.
- [SDL3 input backend](docs/INPUT_BACKEND.md) — device discovery, touchpads, paddles, sensors and haptics.
- [SDL3 Input POC](docs/SDL3_INPUT_POC.md) — build/run the probe and record hardware validation.
- [Mapper algorithms](docs/MAPPER_AND_ALGORITHMS.md) — normalized state, deadzones, D-pad sectors, gyro and paddle state machine.
- [Game input and camera hook](docs/GAME_INPUT_AND_CAMERA_HOOK.md) — VISE hooks, build checks, VODKA conflicts and output-path limitations.
- [Luau UI and profiles](docs/UI_AND_PROFILES.md) — UI Kit, Event Bus, storage, schema v2 and four paddle bindings.
- [Configuration core](docs/CONFIGURATION_IMPLEMENTATION.md) — implemented C++ model, validation, JSON parsing, serialization and v1 migration.
- [Testing and release](docs/TESTING_AND_RELEASE.md) — hardware matrix, unit tests, diagnostics and release gates.

The documents distinguish implemented scaffold code from planned work and experimental features. Read the camera-hook and game-output limitations before implementing input injection.

## GitHub Actions

The Windows CI workflow builds the Windows x64 plugin and standalone SDL3 probe, runs the native tests, and uploads separate plugin and probe artifacts. A separate Ubuntu/Clang job runs the portable native tests with AddressSanitizer and UndefinedBehaviorSanitizer. The probe artifact is for physical input diagnostics; CI does not claim that a Steam Controller was attached or tested. Artifacts are retained for 14 days.

To download a build, open **Actions**, select **CI and Windows x64 artifact**, open a successful run, and download the artifact from the Artifacts section.

The **Cleanup GitHub Actions runs** workflow is manual. Select one mode:

- `all` — all completed workflow runs.
- `failed` — runs with conclusion `failure`.
- `older_than_1_day` — completed runs created more than 24 hours ago.

The workflow starts in dry-run mode. Review its run summary first. To delete runs, set `dry_run` to `false` and enter `DELETE` in the confirmation field. The cleanup excludes the current cleanup run and all queued or running workflows. Deleting a workflow run also removes its logs and artifacts. It does not delete Actions caches.

The shared test harness and current coverage are documented in [tests/README.md](tests/README.md). Implemented tests cover configuration, pure input-value conversion and Steam Triton-specific semantic mapping. Physical SDL device, VISE runtime, game output and hardware integration still require their respective environments.

## Current implementation

- [x] Initial repository structure.
- [x] CMake build entry point.
- [x] Minimal VISE C ABI plugin lifecycle.
- [x] Configuration defaults and schema v2.
- [x] Native JSON validation, serialization and schema v1 migration.
- [x] Controller configuration types, strict validation, serialization, migration and unit tests.
- [x] SDL 3.4.22 backend library and standalone input probe (feature branch).
- [x] SDL device enumeration, open/close, capability probing and input sampling (feature branch).
- [x] Steam Triton QAM, touchpad clicks, thumbstick touch and Grip Sense mapped into typed input fields (feature branch).
- [ ] Physical Steam Controller validation over USB-C, Puck 2.4 GHz and Bluetooth.
- [ ] Gyro and touchpad calibration.
- [ ] VISE Luau settings UI and persistence bridge.
- [ ] Game input adapter and end-to-end testing.

## Safety and compatibility

Do not hard-code device IDs or claim support for a connection mode until it has been tested on the actual controller. SDL capabilities are runtime observations, not proof that every field is correct. The backend remains behind an SDL-independent state model so a later verified transport can be evaluated independently.

## License

MIT. See [LICENSE](LICENSE).
