# Game context provider

## Status

**Manual runtime smoke test observed in GTA VI on 2026-12-28.**

The VISE log supplied from the game session confirms that the adapter read live player state:
- `source=available` and `player=valid` were reported;
- `OnFoot` was observed when `on_foot=yes`;
- `InVehicle` was observed when `vehicle=yes`;
- the sample showed script-tick rates from approximately 24.5 to 27.7 Hz.

This confirms the basic player, on-foot and vehicle read path in that tested session. It does not establish support for every GTA VI build or VISE runtime. The adapter continues to check the `natives` capability before every native read and returns `Unknown` when required data is unavailable.

The sample also contains intermediate `Unknown` contexts between concrete states. Their duration and cause have not yet been established. The log showed `menu=closed`; opening the VISE menu was not tested. The VISE menu flag is not the GTA VI pause-menu state.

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

The plugin sends log entries through the VISE host logger (`host->log`). It does not create or manage a separate log file. The VISE runtime controls the final output destination.

The plugin writes entries when:
- the provider status changes (ready, partial, missing capability, missing player, or failed native calls);
- the normalized game context changes.

Each context entry includes mode, source availability, player validity, VISE menu state, on-foot state and vehicle state. It does not write a line on every tick. This avoids per-frame log noise.

The 2026-12-28 runtime sample showed these entries in the VISE log output. It included `OnFoot`, `InVehicle` and intermediate `Unknown` states. The current implementation does not debounce or suppress short `Unknown` transitions.

## Tests

Run the portable suite:

```powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The unit tests do not require GTA VI or a VISE runtime. They verify the pure classifier and transition tracker. The manual runtime smoke test recorded above is separate from these automated tests. It confirms the basic read path only; it does not prove aiming, swimming, aircraft, weapon-wheel or GTA pause-menu detection.
