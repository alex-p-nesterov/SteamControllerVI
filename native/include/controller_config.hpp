#pragma once

#include <cstdint>

namespace scvi {

enum class TouchpadMode : std::uint8_t {
    Disabled = 0,
    DPad = 1,
    Mouse = 2,
    Joystick = 3
};

enum class GyroActivation : std::uint8_t {
    Off = 0,
    AlwaysOn = 1,
    WhileTouchingRightPad = 2,
    WhileAiming = 3
};

struct AxisSettings {
    float sensitivity_x{1.0F};
    float sensitivity_y{1.0F};
    float deadzone{0.08F};
    bool invert_x{false};
    bool invert_y{false};
};

struct ControllerConfig {
    TouchpadMode left_pad{TouchpadMode::DPad};
    TouchpadMode right_pad{TouchpadMode::Mouse};
    AxisSettings right_pad_axes{};
    AxisSettings gyro_axes{1.0F, 1.0F, 0.02F, false, false};
    GyroActivation gyro_activation{GyroActivation::WhileAiming};
    bool rear_left_enabled{true};
    bool rear_right_enabled{true};
    bool haptics_enabled{true};
};

} // namespace scvi
