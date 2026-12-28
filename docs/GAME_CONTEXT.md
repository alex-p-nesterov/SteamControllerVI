# Game context provider

## Status

The game-context foundation is implemented. Runtime native access remains capability-gated.

The pinned VISE SDK exposes the `natives` capability and a typed NativeInvoker. The VISE profile currently used by this repository may report no native capability while integration is unverified. In that case the provider does not call game natives and reports `NativeCapabilityUnavailable`. The normalized mode remains `Unknown`, except that the VISE host menu state can still be reported when its ABI function is available.

## Implemented files

- `native/include/game_context.hpp`: game modes, normalized context, provider interface and transition tracker.
- `native/src/game_context.cpp`: pure classification and state transition logic.
- `native/include/vise_game_context_provider.hpp` and `native/src/vise_game_context_provider.cpp`: VISE adapter.
- `tests/unit/game/game_context_tests.cpp`: portable tests for classification and transition logging gates.

## Current native coverage

The adapter calls only functions listed as binary-verified by the pinned VISE 1.0.2.1 SDK profile:

- `PLAYER::PLAYER_PED_ID` — obtain the local player ped handle.
- `PED::IS_PED_ON_FOOT` — detect on-foot state.
- `PED::GET_VEHICLE_PED_IS_USING` — detect a vehicle handle.

It also reads `Host::is_menu_open`. This is the VISE menu/UI state. It is not proof that the GTA VI pause menu is open.

Aiming, swimming, weapon-wheel and aircraft modes exist in the normalized model for future adapters. The current provider does not report them because their native calls are not verified in the pinned profile.

## Safety rules

- Check the `natives` capability before every native read path.
- Use only verified native hashes and signatures.
- Treat missing capability, missing player handle and failed native calls as unavailable data.
- Never convert a missing value to `false` and infer a game mode from it.
- Do not call game natives from camera detours or worker threads. The provider runs from the VISE script tick callback.
- Do not switch controller profiles until the profile selector is implemented and the source is verified.

## Diagnostics

The plugin writes VISE log entries when:
- the provider status changes (ready, partial, missing capability, missing player, or failed native calls);
- the normalized game context changes.

The log includes mode, source availability, player validity, VISE menu state, on-foot state and vehicle state. It does not write a line on every tick. This keeps the log useful and avoids per-frame noise.

## Tests

Run the portable suite:

```powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The unit tests do not require GTA VI or a VISE runtime. They verify the pure classifier and transition tracker. They do not prove runtime Native API availability.
