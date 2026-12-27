# Configuration core — implementation status

This document records the implemented native configuration foundation for schema v2.

## Canonical files

- `config/default.json` is the canonical initial v2 profile.
- `config/schema.json` is the JSON Schema Draft 2020-12 contract.
- `native/include/controller_config.hpp` contains the typed C++ model.
- `native/src/controller_config.cpp` contains defaults, validation, JSON parsing, serialization, and v1 migration.
- `tests/controller_config_tests.cpp` tests the model and parser.

The C++ model contains global settings, named profiles, both touchpads, gyro, four independent rear paddles, and haptics. Paddle action identifiers are stored as lowercase identifiers. A particular action is only usable when a later game-output adapter supports it.

## Validation rules

The native parser is authoritative. It does not trust validation performed by Luau or JSON Schema.

- Accept schema versions 1 and 2. Version 1 is converted to the v2 in-memory model.
- Reject unknown fields and unknown enum values.
- Reject missing required values and wrong JSON types.
- Reject invalid profile and action identifiers.
- Reject non-finite floats and values outside the documented ranges.
- Reject payloads larger than 64 KiB.
- Do not partially apply an invalid configuration.
- Serialize only a configuration that passes native validation.

Continuous values are validated, not silently clamped. UI sliders may constrain user input, but native code remains the final authority.

## Schema v1 migration

The old schema stored one rear action and one enabled flag per side. It cannot identify which of the two physical paddles previously carried that action.

Migration is therefore deterministic and loss-aware:

1. Copy the old left/right enabled flags to both paddles on that side.
2. Preserve the old left action on `left_lower`; preserve the old right action on `right_lower`.
3. Set `left_upper` and `right_upper` actions to `none`.
4. Preserve touchpad, gyro, and haptics values where there is an equivalent v2 setting.
5. Map legacy right touchpad `mouse` to `mouse_look`, and legacy gyro `always_on` to `always`.
6. Reject legacy modes that have no unambiguous v2 equivalent.
7. Emit a warning describing the paddle mapping, and emit an additional warning when a `while_aiming` preference is preserved.

The migration keeps a saved `while_aiming` preference. It does not claim that the target game build provides a verified aim-state source. A later runtime activation gate must disable that mode and report it as unavailable until the source is verified.

Migration returns a v2 model in memory. The caller must persist it only after `success == true`. The native layer does not write to Luau storage.

## Dependency

JSON parsing uses the header-only `nlohmann/json` library, pinned to release `v3.12.0` by the official release archive SHA-256 in the root CMake file. CMake first looks for that exact installed package version. When absent, `SCVI_FETCH_DEPENDENCIES=ON` downloads the pinned archive.

For offline builds, install the exact package version and configure with:

```powershell
cmake -S . -B build -A x64 -DSCVI_FETCH_DEPENDENCIES=OFF
```

## Verification

The standalone test target covers:

- schema v2 defaults and validation;
- v2 serialization and parse round trip;
- four independent paddle values;
- v1 migration and warning behavior;
- malformed JSON, unknown schema versions and unknown properties;
- wrong JSON types, missing fields, invalid ranges, over-sized input;
- invalid in-memory configurations rejected by the serializer.

Run the suite with:

```powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The configuration foundation does not implement SDL input, Mapper behavior, VISE Event Bus integration, Luau UI, game input injection, or Camera Hook. Those remain separate implementation stages.
