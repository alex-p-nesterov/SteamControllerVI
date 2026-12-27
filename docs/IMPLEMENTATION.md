# Implementation plan

## Phase 1 — establish the input source

1. Inspect the VISE SDK and runtime for a supported public controller/input API.
2. If no public API is available, test SDL3 as a separate backend process/module.
3. Verify device enumeration, connection type, button/axis reports, touch contacts, gyro availability, and disconnect handling on the actual Steam Controller 2026.
4. Record tested hardware/firmware and connection mode. Do not infer support from VID/PID alone.

## Phase 2 — normalize controller state

Define a backend-neutral state snapshot:

- buttons and rear paddles;
- left/right stick axes;
- left/right touchpad coordinates and contact state;
- gyro angular velocity and timestamp;
- device connection and capability flags.

Use timestamps and reset all edge/state data on disconnect to prevent stuck inputs.

## Phase 3 — mapping and calibration

Implement deadzones, sensitivity curves, inversion, gyro activation gates, touchpad modes, and per-profile mappings as pure functions. Add unit tests before connecting game input.

## Phase 4 — VISE integration

Use only documented VISE ABI functions. Keep game-native calls on the script tick thread. Do not call game natives from a window/input callback or render callback.

## Phase 5 — settings UI

Implement a VISE Luau UI Kit page with General, Touchpads, Gyroscope, Rear Paddles, Haptics, and Profiles sections. Validate configuration values before applying them to native code. Persist settings through the documented Luau storage API.

## Open technical questions

- Does the installed VISE runtime expose SDL3 to third-party plugins?
- Which SDL3 version and APIs are shipped by the target runtime?
- Is Steam Controller 2026 exposed through SDL Gamepad, SDL joystick/sensor, HIDAPI, or Steam Input in the target setup?
- What is the supported VISE route for delivering mapped input to the game?
- Which wired, 2.4 GHz, and Bluetooth modes have been verified?

These questions must be answered with source inspection and hardware tests before claiming end-to-end support.
