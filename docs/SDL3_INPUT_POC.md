# SDL3 Input Backend POC

Status: implementation is on the \`feature/sdl3-input-backend\` branch. Hardware acceptance is pending.

This phase implements device discovery and physical input sampling only. It does not call GTA VI natives, inject game controls, install camera hooks, or implement the Luau UI.

## Implemented

- SDL 3.4.22 is pinned in CMake by release URL and SHA-256.
- The backend owns one SDL Gamepad subsystem reference and at most one opened \`SDL_Gamepad\`.
- Device enumeration records SDL instance ID, display name, path, type, VID/PID, product version and mapping string.
- Opening a device probes mapped buttons, axes, touchpad count/finger slots, gyro, accelerometer and generic rumble capabilities.
- Polling reads buttons, axes, touchpad finger state/coordinates/pressure and sensor samples.
- Disconnect clears the sample and closes the handle. Callers must treat \`false\` from \`update\` as no valid controller state.
- The backend has no SDL types in its public header. The data model is usable by later Normalizer and Mapper code.
- A standalone \`scvi_input_probe\` lists devices and prints live samples. It is separate from the VISE plugin and is intended for hardware validation.

## Deliberate limits

- No raw HID backend is included.
- Grip Sense and thumbstick capacitive-touch values are reported as unavailable by this SDL 3.4.22 implementation. Do not infer them from unrelated controls.
- Haptics commands are not sent. The probe only reports generic rumble capability.
- The four SDL paddle enums are exposed independently. Their physical order on the Steam Controller must be verified by pressing each paddle separately.
- Device name and VID/PID are diagnostic fields, not a hard-coded allowlist. No unsupported device is silently treated as a Steam Controller.
- SDL capability flags only mean that the backend reports a field. They do not prove that the current transport/firmware supplies correct values.
- SDL input is not injected into GTA VI. No native calls or game-memory operations are performed in this phase.

## Build the probe on Windows

A VISE SDK is not required when building only the probe and tests.

\`\`\`powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON -DSCVI_BUILD_INPUT_PROBE=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
\`\`\`

CMake downloads the pinned SDL 3.4.22 source archive when no matching static SDL package is installed. To use only preinstalled packages, set \`-DSCVI_FETCH_DEPENDENCIES=OFF\`.

## Run the probe

List SDL-recognized gamepads:

\`\`\`powershell
.\build\tools\Release\scvi_input_probe.exe --list
\`\`\`

Sample the first device for 30 seconds:

\`\`\`powershell
.\build\tools\Release\scvi_input_probe.exe --device-index 0 --duration-seconds 30
\`\`\`

Omit \`--duration-seconds\` to poll until Ctrl+C. When more than one device is present, select the intended controller explicitly. The index is the current SDL enumeration order and is not a persistent device identity.

## Hardware acceptance matrix

Run each row on the same Windows installation and record the actual controller firmware version when SDL reports it.

| Connection | Steam Client | Required checks |
|---|---|---|
| USB-C | Closed | Detect, buttons, sticks, triggers, touchpads, gyro, accelerometer, paddles |
| USB-C | Running | Repeat all checks; detect mapping changes or duplicate handling |
| Puck 2.4 GHz | Closed | Detect, all available fields, disconnect/reconnect |
| Puck 2.4 GHz | Running | Repeat all checks and compare capabilities |
| Bluetooth | Closed | Detect, all available fields, disconnect/reconnect |
| Bluetooth | Running | Repeat all checks and compare capabilities |

For every run record:

- Windows build;
- SDL version (expected: 3.4.22);
- Steam Client state;
- controller connection mode;
- name, path, VID/PID and firmware version if available;
- touchpad and finger-slot counts;
- buttons and axes exposed by SDL;
- sensor availability and sample rates;
- result of pressing each rear paddle separately;
- any stale values after release/disconnect;
- errors and test date.

Repeat at least 10 unplug/reconnect cycles for each connection mode before marking reconnect support as accepted.

## Known SDL/Windows caveats

SDL 3.4.10 added support for the new Steam Controller generation, but the upstream Windows tracking discussion documents differences related to Steam Client state, input ownership and individual fields. Therefore the probe must be run with Steam both open and closed. A successful SDL enumeration is not proof that all physical controls or sensors work in every transport mode.

The current implementation intentionally disables SDL Gamepad event delivery for its own SDL instance and calls \`SDL_UpdateGamepads()\` before enumeration and sampling. SDL documents this as the required manual update path when gamepad events are disabled. The backend restores the previous gamepad-event enabled state when it shuts down.

References:

- [SDL 3.4.22 release](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22)
- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL_UpdateGamepads](https://wiki.libsdl.org/SDL3/SDL_UpdateGamepads)
- [SDL Steam Controller tracking issue](https://github.com/libsdl-org/SDL/issues/15471)
