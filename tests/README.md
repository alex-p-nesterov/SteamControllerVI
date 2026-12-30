# Native test suite

## Current layout

```text
tests/
  test_main.cpp
  test_support/
    test_framework.hpp
  unit/
    config/
      controller_config_tests.cpp
    mapper/        # Add tests with the Mapper implementation.
    normalizer/    # Add tests with normalized state and calibration.
    backend/       # Input conversion and Steam Triton mapping tests are implemented; add backend contracts here.
  integration/
    backend/      # SDL adapter integration; requires the backend implementation.
    vise/          # Requires a VISE runtime or a documented host test double.
    game/          # Requires a supported GTA VI build and verified adapters.
  hardware/        # Manual/automated test records for physical controllers.
```

Only the current source files are built. `unit/backend/input_values_tests.cpp` tests pure axis/touch conversion. `unit/backend/steam_controller_mapping_tests.cpp` covers Steam Triton VID/PID classification, typed decoding of QAM/touchpad/stick/grip signals, generic-button alias suppression and the guarantee that generic gamepads are not rewritten. The SDL adapter itself is built by Windows CI, but device integration and physical hardware behavior remain unverified. Add each new test source explicitly to `SCVI_TEST_SOURCES` in `tests/CMakeLists.txt`. Do not add empty or speculative production interfaces only to make a test compile.

## Test runner

`test_support/test_framework.hpp` provides a small dependency-free runner:

- `SCVI_TEST_CASE(name)` registers a test.
- `SCVI_CHECK(expression)` records a non-fatal assertion.
- `SCVI_CHECK_NEAR(actual, expected, tolerance)` checks finite numeric values.
- `SCVI_CHECK_THROWS(expression)` checks that an expression throws.

The runner reports each case and returns a non-zero exit code on failed checks or uncaught exceptions. Keep tests independent. Avoid shared mutable state between test cases.

Example:

```cpp
#include "test_support/test_framework.hpp"

SCVI_TEST_CASE(normalizer_rejects_non_finite_input)
{
    const float value = 0.0F;
    SCVI_CHECK_NEAR(value, 0.0F, 0.0001F);
}
```

## Test layers and when to add them

| Layer | Location | Purpose | Runtime |
|---|---|---|---|
| Unit | `unit/<module>/` | Pure logic, validation, state transitions and boundary conditions | No game or device |
| Contract | `unit/<module>/` | Verify implementation against an interface using fakes/mocks | No game or device |
| Backend integration | `integration/backend/` | SDL open/read/close, device events and capability mapping | SDL runtime; hardware optional for fake-device tests |
| VISE integration | `integration/vise/` | ABI checks, lifecycle, Event Bus and callback lifetime | VISE runtime or maintained host test double |
| Game integration | `integration/game/` | GameControlSink and camera hook behavior | Supported GTA VI build |
| Hardware | `hardware/` | USB, Puck 2.4 GHz, Bluetooth, sensors, paddles, rumble and reconnect | Physical controller |

A test must target behavior in implemented code. When the related module does not exist, document its future test cases here and in the roadmap. Do not mark the test as passing or implemented.

## Required test cases by module

### Config (implemented)

- Defaults and model invariants.
- Numeric ranges and identifiers.
- Schema v2 serialize/parse round trip.
- Schema v1 migration and warning behavior.
- Invalid JSON, unsupported versions, unknown/missing fields and wrong types.
- Canonical JSON and schema files.
- Rejection of invalid serialization.

### Normalizer (add with implementation)

- NaN/Inf, out-of-range and stale samples.
- Axis sign and coordinate conversion.
- Touch down/up edge and timestamp ordering.
- Pressure and sensor units/ranges.
- Disconnect resets transient state.

### Mapper (add with implementation)

- D-pad 4-way/8-way boundaries, deadzone and hysteresis.
- Relative touchpad delta, first-sample behavior and fractional remainder.
- Gyro calibration, filtering, activation gates and bounds.
- Four paddles tested independently in press and hold modes.
- Profile/layer changes and reset behavior.
- Disconnect releases all logical actions.

### Input values and Steam Triton mapping (implemented)

- Symmetric stick axis conversion across -32768..32767.
- Trigger conversion across 0..32767, with negative values clamped to zero.
- Rejection of non-finite touch coordinates and pressure.
- Exact Steam Triton VID/PID family recognition.
- Mapped MISC/TOUCHPAD button decoding into QAM, left/right touchpad clicks, left/right stick touch and left/right Grip Sense.
- Suppression of the seven promoted aliases from the generic button array.
- Generic SDL gamepads keep their original Misc button semantics.

### SDL backend integration (pending)

- No controller present.
- Open failure and partial capability sets.
- Device removal/reconnect.
- Handle ownership and exactly-once close.
- Touchpad, sensor, paddle and rumble capability mapping.
- SDL virtual gamepad test for button/axis mapping where supported.

### VISE bridge (add with implementation)

- ABI major/minor and host-table size gates.
- Missing optional function pointer.
- Subscribe/emit/unsubscribe lifecycle.
- Payload limits, malformed JSON and borrowed string-view lifetime.
- Callback exceptions do not cross the C ABI.
- Reload and shutdown do not leave duplicate registrations.

### Output adapters (add with implementation)

- GameControlSink maps every supported control correctly.
- Held controls release on disconnect, focus loss and shutdown.
- Camera mailbox bounds, overflow and reset.
- Hook rejects unsupported build fingerprints and prologue mismatch.
- Detour performs no allocation, locks, logging or game-native calls.

## CI and local commands

Windows CI builds the plugin, SDL backend and standalone `scvi_input_probe`, and runs this suite with MSVC warnings treated as errors. It publishes the probe as a separate artifact. This proves compilation only; it does not prove that a physical Steam Controller was attached.

A separate portable CI job runs the same native unit suite with AddressSanitizer and UndefinedBehaviorSanitizer:

```powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

```sh
cmake -S . -B build-sanitized -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON -DSCVI_ENABLE_TEST_SANITIZERS=ON
cmake --build build-sanitized --parallel
ctest --test-dir build-sanitized --output-on-failure
```

Sanitizers cover only code linked into the test executable. They do not prove hardware, VISE-runtime, hook or in-game behavior.
