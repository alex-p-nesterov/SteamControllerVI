# SDL3 Input Backend POC

Status: implementation is on the \`feature/sdl3-input-backend\` branch. Hardware acceptance is pending.

This phase implements device discovery and physical input sampling only. It does not call GTA VI natives, inject game controls, install camera hooks, or implement the Luau UI.

## Implemented

- SDL 3.4.22 is pinned in CMake by release URL and SHA-256.
- The backend owns one SDL Gamepad subsystem reference and at most one opened \`SDL_Gamepad\`.
- Device enumeration records SDL instance ID, display name, path, type, VID/PID, product version and mapping string.
- Opening a device probes mapped buttons, axes, touchpad count/finger slots, gyro, accelerometer and generic rumble capabilities.
- Polling reads buttons, axes, touchpad finger state/coordinates/pressure and sensor samples.
- Steam Triton devices are identified by the Valve VID and SDL 3.4.22 product IDs 1302–1305. The backend decodes mapped QAM, left/right touchpad clicks, left/right stick touch and left/right Grip Sense into typed fields.
- The seven Steam-specific controls are removed from the generic button array after decoding, so they cannot be bound twice as both Misc buttons and typed controls.
- Disconnect clears the sample and closes the handle. Callers must treat \`false\` from \`update\` as no valid controller state.
- The backend has no SDL types in its public header. The data model is usable by later Normalizer and Mapper code.
- A standalone \`scvi_input_probe\` lists devices and prints live samples. Its optional \`--event-log\` mode records each SDL gamepad button DOWN/UP event with the SDL timestamp. It is separate from the VISE plugin and is intended for hardware validation.

## Deliberate limits

- No raw HID backend is included.
- SDL 3.4.22 has no public typed CapSense API. However, its Steam Triton mapping exposes the relevant digital states through mapped Gamepad buttons. The backend decodes those mapped states for Steam Triton only; no analog capacitance value or raw HID report is exposed.
- Haptics commands are not sent. The probe only reports generic rumble capability.
- The four SDL paddle enums are exposed independently. Their physical order on the Steam Controller must be verified by pressing each paddle separately.
- Device name is not used for classification. The device-family decoder uses the exact Valve vendor/product IDs that SDL 3.4.22 classifies as Steam Triton: 28DE:1302 (wired), 28DE:1303 (BLE), 28DE:1304 (Proteus receiver interface) and 28DE:1305 (Nereid receiver interface). Unknown Valve products remain generic SDL gamepads.
- SDL capability flags only mean that the backend reports a field. They do not prove that the current transport/firmware supplies correct values.
- SDL input is not injected into GTA VI. No native calls or game-memory operations are performed in this phase.

## Steam Triton mapped controls

The decoder uses the SDL 3.4.22 mapping and HIDAPI driver semantics:

| SDL mapped button | Typed field | Meaning |
|---|---|---|
| MISC1 | qam | Quick Access Menu |
| TOUCHPAD | left_touchpad_click | Left trackpad click |
| MISC2 | right_touchpad_click | Right trackpad click |
| MISC3 | left_stick_touch | Left thumbstick capacitive touch |
| MISC4 | right_stick_touch | Right thumbstick capacitive touch |
| MISC5 | left_grip_touch | Left Grip Sense |
| MISC6 | right_grip_touch | Right Grip Sense |

These are digital mapped states. They are not the public SDL 3.6+ CapSense API, and they do not expose raw capacitance measurements. For generic controllers, Misc buttons retain their generic meaning and are not rewritten.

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

Verify the SDL event queue without hardware: \`scvi_input_probe.exe --self-test-events\`.

Sample the first device for 30 seconds:

\`\`\`powershell
.\build\tools\Release\scvi_input_probe.exe --event-log --device-index 0 --duration-seconds 30
\`\`\`

Omit \`--duration-seconds\` to poll until Ctrl+C. When more than one device is present, select the intended controller explicitly. The index is the current SDL enumeration order and is not a persistent device identity.

### Reconnect watch mode

The controller must be connected when watch mode starts. The probe records its VID, PID, family and SDL GUID. After disconnect, it scans the device list every 500 ms and reopens the controller only when exactly one device matches that identity.

\`\`\`powershell
.\\build\\tools\\Release\\scvi_input_probe.exe --watch --device-index 0

# Run a bounded reconnect test
.\\build\\tools\\Release\\scvi_input_probe.exe --watch --device-index 0 --duration-seconds 600
\`\`\`

The mode does not silently select a device when multiple controllers match. It reports the ambiguity and waits. Keep the controller in the same connection mode during one run. USB-C, Puck and Bluetooth must be tested in separate runs because SDL may report different product identities for different transports.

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

The backend defaults to disabled SDL Gamepad event delivery and calls \`SDL_UpdateGamepads()\` for worker-friendly polling. The standalone probe can opt into \`--event-log\`: it enables gamepad events and drains the SDL event queue on the main thread. In this mode, the SDL event loop updates gamepad state and emits button transition events. The backend restores the previous gamepad-event enabled state when it shuts down.

References:

- [SDL 3.4.22 release](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22)
- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL_UpdateGamepads](https://wiki.libsdl.org/SDL3/SDL_UpdateGamepads)
- [SDL_GamepadButtonEvent](https://wiki.libsdl.org/SDL3/SDL_GamepadButtonEvent)
- [SDL_PollEvent](https://wiki.libsdl.org/SDL3/SDL_PollEvent)
- [SDL_SetGamepadEventsEnabled](https://wiki.libsdl.org/SDL3/SDL_SetGamepadEventsEnabled)
- [SDL Steam Controller tracking issue](https://github.com/libsdl-org/SDL/issues/15471)
