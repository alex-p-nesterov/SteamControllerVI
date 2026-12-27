# Mapper: структуры данных и алгоритмы преобразования ввода

Дата документа: 2026-12-27.

## 1. Назначение

Mapper преобразует нормализованное состояние контроллера в логические действия игры. Он не должен зависеть от SDL, VISE, Luau или GTA VI memory layout.

Вход Mapper:
- NormalizedInputState;
- активный ControllerProfile;
- runtime capability snapshot;
- runtime context (focus, pause, aiming, vehicle, active layer);
- monotonic timestamp / delta time.

Выход Mapper:
- GameActionFrame;
- CameraDelta;
- HapticRequest;
- MapperDiagnostics.

Один входной snapshot при одной конфигурации и одинаковом runtime context должен давать одинаковый OutputFrame. Это позволяет тестировать Mapper offline.

## 2. Предлагаемые C++ data types

Пример целевой модели. Она расширяет текущую упрощённую модель в native/include/controller_config.hpp.

~~~cpp
#pragma once

#include <array>
#include <cstdint>

namespace scvi {

enum class TouchpadMode : std::uint8_t {
    Disabled,
    DPad,
    MouseLook,
    Joystick,
    RadialMenu
};

enum class TouchpadAlgorithm : std::uint8_t {
    Radial,
    Hybrid,
    Absolute
};

enum class GyroActivation : std::uint8_t {
    Off,
    Always,
    WhileTouchingRightPad,
    WhileAiming,
    WhileHoldingModifier
};

enum class PaddleActivation : std::uint8_t {
    Press,
    Hold
};

enum class LogicalAction : std::uint16_t {
    None,
    FaceA,
    FaceB,
    FaceX,
    FaceY,
    LeftShoulder,
    RightShoulder,
    View,
    Menu,
    LeftStickClick,
    RightStickClick,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
    LayerModifier
};

struct AxisSettings {
    float sensitivity_x{1.0F};
    float sensitivity_y{1.0F};
    float deadzone{0.08F};
    float smoothing{0.0F};
    bool invert_x{false};
    bool invert_y{false};
};

struct TouchpadSettings {
    bool enabled{true};
    TouchpadMode mode{TouchpadMode::DPad};
    TouchpadAlgorithm algorithm{TouchpadAlgorithm::Radial};
    AxisSettings axes{};
    bool click_required{false};
    bool eight_way{true};
    float acceleration{0.0F};
    float max_step{8.0F};
};

struct GyroSettings {
    bool enabled{true};
    GyroActivation activation{GyroActivation::WhileTouchingRightPad};
    AxisSettings axes{1.0F, 1.0F, 0.02F, 0.10F, false, false};
    float calibration_seconds{1.0F};
};

struct PaddleBinding {
    bool enabled{true};
    LogicalAction action{LogicalAction::None};
    PaddleActivation activation{PaddleActivation::Press};
    LogicalAction modifier{LogicalAction::None};
};

struct HapticsSettings {
    bool enabled{true};
    float intensity{0.7F};
    std::uint32_t duration_ms{40};
};

struct ControllerProfile {
    TouchpadSettings left_touchpad{};
    TouchpadSettings right_touchpad{
        true, TouchpadMode::MouseLook, TouchpadAlgorithm::Radial,
        AxisSettings{1.0F, 1.0F, 0.0F, 0.10F, false, false},
        false, false, 0.0F, 8.0F
    };
    GyroSettings gyro{};
    std::array<PaddleBinding, 4> paddles{};
    HapticsSettings haptics{};
};

} // namespace scvi
~~~

Это проектный пример типов, а не существующий код. Сверить defaults и layout при расширении текущего ControllerConfig. Не использовать прямую сериализацию C++ struct memory как JSON или disk format: bool padding, enum width и ABI могут меняться.

## 3. Normalized input state

Минимальная логическая схема:

~~~cpp
struct Vec2 {
    float x = 0.0F;
    float y = 0.0F;
};

struct TouchState {
    bool down = false;
    bool click = false;
    float x = 0.0F;
    float y = 0.0F;
    float pressure = 0.0F;
    std::uint8_t finger_count = 0;
    std::uint64_t timestamp_ns = 0;
};

struct SensorState {
    Vec2 gyro_xy{};
    Vec2 accel_xy{};
    float gyro_z = 0.0F;
    float accel_z = 0.0F;
    bool gyro_valid = false;
    bool accel_valid = false;
    std::uint64_t gyro_timestamp_ns = 0;
    std::uint64_t accel_timestamp_ns = 0;
};

struct NormalizedInputState {
    std::uint64_t sequence = 0;
    std::uint64_t timestamp_ns = 0;

    std::array<bool, 4> paddles{};
    std::array<bool, 4> face_buttons{};
    std::array<bool, 4> dpad{};
    std::array<bool, 2> shoulders{};

    Vec2 left_stick{};
    Vec2 right_stick{};
    float left_trigger = 0.0F;
    float right_trigger = 0.0F;

    std::array<TouchState, 2> touchpads{};
    SensorState sensors{};

    bool connected = false;
    bool focused = true;
    bool menu_open = false;
};
~~~

Implementation may use richer types, but fields must have explicit units and coordinate conventions.

Нормализация:
- все входные floating-point values проверяются через std::isfinite;
- stick values приводятся к диапазону [-1, 1];
- trigger values приводятся к [0, 1];
- touch x/y приводятся к [0, 1];
- gyro остаётся в rad/s;
- accel остаётся в m/s²;
- время использует monotonic clock;
- invalid sample помечается invalid, а не заменяется произвольным числом.

Не смешивать wall-clock timestamps и steady-clock timestamps.

## 4. Mapper output frame

Output должен представлять желаемое состояние на текущем кадре, а не неясную последовательность команд.

Пример:

~~~cpp
struct ActionState {
    bool down = false;
    bool pressed = false;
    bool released = false;
};

struct CameraDelta {
    float dx = 0.0F;
    float dy = 0.0F;
    bool valid = false;
};

struct OutputFrame {
    std::array<ActionState, 32> actions{};
    Vec2 left_stick{};
    Vec2 right_stick{};
    float left_trigger = 0.0F;
    float right_trigger = 0.0F;
    CameraDelta camera{};
    std::uint64_t source_sequence = 0;
};
~~~

Logical action count and index mapping must be defined in one enum/map. Do not rely on magic array indices scattered across modules.

pressed means transition false -> true. released means transition true -> false. down means current logical state.

GameControlSink must receive both current down state and transitions, or an equivalent event queue that cannot lose short presses.

## 5. Radial deadzone

For centered vector v=(x,y):
- r = sqrt(x*x + y*y);
- if r <= deadzone, output (0,0);
- otherwise rescale remaining radius to [0,1].

~~~cpp
Vec2 apply_radial_deadzone(Vec2 v, float deadzone)
{
    const float r = std::sqrt(v.x * v.x + v.y * v.y);

    if (!std::isfinite(r) || r <= deadzone) {
        return {};
    }

    const float normalized = std::min(1.0F, (r - deadzone) / (1.0F - deadzone));
    const float scale = normalized / r;

    return { v.x * scale, v.y * scale };
}
~~~

Preconditions:
- clamp deadzone to [0, 0.95] before calling;
- normalize input vector first;
- if deadzone >= 1, return zero instead of dividing by zero;
- test vectors near zero and at the edge;
- do not apply axial deadzone independently to X/Y if diagonal magnitude should remain uniform.

## 6. D-pad sectors

For 8-way D-pad, map angle into one of eight sectors.

Coordinate note:
- SDL touch y grows down the display;
- Mapper may invert y to make positive Y mean up;
- choose one convention and use it in all tests.

Suggested algorithm:
1. Convert normalized touch coordinates to centered vector [-1,1].
2. Apply radial deadzone.
3. If radius is inside deadzone, output neutral.
4. Calculate angle = atan2(y, x).
5. Quantize into 8 sectors with 45-degree width.
6. Apply hysteresis before changing current sector.
7. Emit direction state transitions.

Sector center angles in mathematical coordinates:
- right: 0 degrees;
- up-right: 45;
- up: 90;
- up-left: 135;
- left: 180;
- down-left: 225;
- down: 270;
- down-right: 315.

If 4-way mode:
- quantize into four 90-degree sectors;
- choose horizontal or vertical axis by largest magnitude;
- define tie-breaking to be deterministic.

### Hysteresis

Without hysteresis, a touch near a sector boundary can rapidly alternate between two directions.

Use two thresholds:
- enter threshold for new sector;
- retain threshold for current sector.

Alternative: add a small angular guard band around each boundary. Store current sector and change only when input angle exceeds the next boundary by the configured hysteresis angle.

Recommended starting hysteresis: 4 degrees. This is a tuning default, not a hardware constant.

Test:
- exact boundary;
- boundary - epsilon;
- boundary + epsilon;
- slow movement across boundary;
- noisy movement around boundary;
- touch lift and re-touch.

## 7. Absolute and relative touchpad mapping

### Absolute

Absolute mode maps touch position to an axis range:
- center origin may be fixed at 0.5/0.5;
- deadzone suppresses near-center output;
- magnitude increases with distance from center;
- release returns to zero.

### Relative

Relative mode maps movement between consecutive samples:
- current - previous;
- first sample after touch down only establishes origin;
- each valid delta is scaled;
- on touch release, previous sample is invalidated.

### Hybrid

Hybrid mode can use absolute position near center and relative movement in an outer region. Do not implement Hybrid until a specific expected feel is defined and test cases are written. Keep the first release to D-pad, Joystick and Mouse Look if scope needs to remain small.

## 8. Right touchpad mouse-look response

Base delta:
- dx = current_x - previous_x;
- dy = current_y - previous_y.

Apply:
1. finite check;
2. axis inversion;
3. deadzone;
4. sensitivity;
5. optional acceleration;
6. smoothing;
7. max step;
8. bounded accumulation.

### Sensitivity

~~~cpp
dx *= sensitivity_x;
dy *= sensitivity_y;
~~~

### Deadzone

A simple per-axis threshold:
- if abs(dx) < deadzone_x, set dx=0;
- if abs(dy) < deadzone_y, set dy=0.

For relative mouse movement, deadzone should be very small. A large deadzone can discard slow deliberate movement. Radial deadzone is more appropriate for centered analog stick input than for touchpad sample delta.

### Acceleration

Recommended optional response:
- magnitude = sqrt(dx*dx + dy*dy);
- multiplier = 1 + acceleration * min(magnitude, cap);
- output = delta * multiplier.

Keep acceleration default 0.0. Test slow precision and fast swipes separately.

### Smoothing

One-pole low-pass:
- filtered = previous_filtered + alpha * (input - previous_filtered).

For time-based alpha:
- alpha = 1 - exp(-dt / tau).

A simple fixed alpha is easier but frame-rate dependent. Prefer a time-based filter for variable sample rates.

Reset filter state on touch release, reconnect and profile change.

### Fractional remainder

If target camera interface uses integer-like deltas, keep fractional remainder between updates:

~~~cpp
remainder_x += delta_x;
const float emit_x = std::trunc(remainder_x);
remainder_x -= emit_x;
~~~

Use this only if the downstream camera units require integer steps. If downstream stores float, pass floats and do not quantize unnecessarily.

## 9. Gyro to relative camera delta

Gyro measures angular velocity in radians per second.

For a sample:
- omega_x, omega_y — calibrated rates in rad/s;
- dt — elapsed seconds;
- delta_angle = omega * dt;
- apply axis mapping, sensitivity, inversion and response curve.

~~~cpp
const float yaw_delta = gyro_yaw_rad_s * dt_seconds * sensitivity_x;
const float pitch_delta = gyro_pitch_rad_s * dt_seconds * sensitivity_y;
~~~

The sign and axis assignment must be calibrated on the physical controller. Do not assume the displayed sensor X/Y map directly to camera yaw/pitch without testing.

For mouse-like gyro aim:
- use a stable timestamp;
- clamp dt to avoid large jumps after scheduling stalls;
- reject stale samples;
- subtract calibrated bias;
- apply deadzone;
- filter;
- gate by activation condition;
- limit output step;
- reset on disconnect or profile change.

Suggested dt clamp for mapper safety: minimum 0.001 s and maximum 0.050 s. This is a software guard for initial testing, not a guaranteed sensor interval. Measure actual sample timing.

## 10. Activation gates

Define activation as a pure function of input state, profile and context.

~~~cpp
bool gyro_is_active(
    GyroActivation mode,
    const NormalizedInputState& input,
    bool aiming,
    bool modifier_down)
{
    switch (mode) {
    case GyroActivation::Off:
        return false;
    case GyroActivation::Always:
        return input.connected && input.focused && !input.menu_open;
    case GyroActivation::WhileTouchingRightPad:
        return input.touchpads[1].down &&
               input.focused && !input.menu_open;
    case GyroActivation::WhileAiming:
        return aiming && input.focused && !input.menu_open;
    case GyroActivation::WhileHoldingModifier:
        return modifier_down && input.focused && !input.menu_open;
    }
    return false;
}
~~~

This sample assumes touchpad index 1 is right pad. Confirm this mapping at runtime for the actual SDL device. If aiming context is not verified, pass false and show feature unavailable.

## 11. Paddle state machine

Each paddle maps a physical boolean to one logical action.

Press mode:
- detect false -> true;
- emit pressed=true;
- logical action may be a one-shot only if the selected GameControlSink supports edge actions;
- do not keep it down after a one-shot unless action definition requires it.

Hold mode:
- logical down mirrors physical down;
- rising edge sets pressed;
- falling edge sets released.

When a binding changes while the paddle is held:
- release the old logical action;
- apply new binding on next clean edge;
- do not leave old action stuck.

When device disconnects:
- release all held actions;
- clear all debounce and edge state.

If two paddles map to the same action, maintain per-source contributor bits or a reference count. Releasing one paddle must not release the logical action while the other paddle remains held.

## 12. Output merge

OutputFrame may contain the same logical action from:
- physical button;
- paddle binding;
- left touchpad D-pad;
- modifier layer.

Merge by action with contributor tracking:
- down = any contributor down;
- pressed = previous aggregate down false and new aggregate down true;
- released = previous aggregate down true and new aggregate down false.

Do not OR pressed/released events naively per source. Compute aggregate transitions after merge.

## 13. Runtime reset rules

Reset transient state when:
- device disconnects;
- VISE plugin shuts down;
- window loses focus;
- game pauses;
- overlay captures input;
- profile changes;
- touchpad mode changes;
- calibration starts;
- camera hook is removed;
- game output backend reports failure.

Reset:
- current touchpad sector;
- previous touch position;
- gyro filter history when needed;
- fractional remainder;
- acceleration history;
- button edge state;
- active modifier layer;
- camera delta mailbox;
- pending haptic requests.

## 14. Tuning defaults

Values are initial UI settings, not physical constants:

| Parameter | Default | Range |
|---|---:|---:|
| touchpad sensitivity | 1.0 | 0.1–5.0 |
| right pad deadzone | 0.0 | 0.0–0.4 |
| left pad D-pad deadzone | 0.08 | 0.0–0.4 |
| gyro deadzone | 0.02 | 0.0–0.2 |
| smoothing | 0.10 | 0.0–0.95 |
| acceleration | 0.0 | 0.0–2.0 |
| camera max step | 8.0 | Tune per build |
| D-pad hysteresis | 4 degrees | 0–15 degrees |
| gyro calibration | 1.0 s | 0.5–5.0 s |
| gyro max dt | 0.050 s | Fixed safety clamp for first implementation |

All settings must be validated in C++. Luau may repeat validation for immediate UI feedback, but the native plugin is the authoritative validator.

## 15. Mapper tests

Minimum unit test groups:
- normalization boundaries;
- NaN and infinity rejection;
- radial deadzone;
- 4-way D-pad;
- 8-way D-pad;
- hysteresis;
- left pad click-required behavior;
- absolute mapping;
- relative movement;
- first touch sample;
- touch release;
- fractional remainder;
- acceleration;
- smoothing at different dt;
- gyro bias subtraction;
- gyro activation modes;
- dt clamp;
- paddle press;
- paddle hold;
- binding change while held;
- contributor merging;
- disconnect release;
- profile change reset.

## 16. References

- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL touchpad data](https://wiki.libsdl.org/SDL3/SDL_GetGamepadTouchpadFinger)
- [SDL gyro data](https://wiki.libsdl.org/SDL3/SDL_GetGamepadSensorData)
- [VISE UI Kit](https://github.com/letilav0/VISE/blob/main/docs/ui/kit.md)
- [Steam Controller specifications](https://store.steampowered.com/hardware/steamcontroller)
- [SteamControllerVI implementation guide](IMPLEMENTATION_GUIDE.md)
- [SteamControllerVI input backend](INPUT_BACKEND.md)
