#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace scvi::input {

inline constexpr std::size_t kMaxTouchpads = 2;
inline constexpr std::size_t kMaxTouchpadFingers = 4;

enum class Button : std::size_t {
    South = 0,
    East,
    West,
    North,
    Back,
    Guide,
    Start,
    LeftStick,
    RightStick,
    LeftShoulder,
    RightShoulder,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
    Misc1,
    LeftPaddleUpper,
    LeftPaddleLower,
    RightPaddleUpper,
    RightPaddleLower,
    Touchpad,
    Misc2,
    Misc3,
    Misc4,
    Misc5,
    Misc6,
    Count
};

inline constexpr std::size_t kButtonCount = static_cast<std::size_t>(Button::Count);

enum class Axis : std::size_t {
    LeftX = 0,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,
    Count
};

inline constexpr std::size_t kAxisCount = static_cast<std::size_t>(Axis::Count);

struct DeviceInfo {
    std::uint32_t instance_id{0};
    std::string name;
    std::string guid;
    std::string serial;
    std::string path;
    std::string type;
    std::string mapping;
    std::uint16_t vendor_id{0};
    std::uint16_t product_id{0};
    std::uint16_t product_version{0};
    std::uint16_t firmware_version{0};
};

struct SensorCapability {
    bool present{false};
    bool enabled{false};
    float sample_rate_hz{0.0F};
};

struct BackendCapabilities {
    std::array<bool, kButtonCount> buttons{};
    std::array<bool, kAxisCount> axes{};
    std::size_t touchpad_count{0};
    std::array<std::uint8_t, kMaxTouchpads> touchpad_finger_slots{};
    SensorCapability gyro{};
    SensorCapability accelerometer{};
    bool standard_rumble{false};
    bool trigger_rumble{false};

    // SDL 3.4.22 does not expose the controller's Grip Sense or stick-touch
    // state through its public Gamepad API. Keep these false until a verified
    // transport is added.
    bool grip_sense{false};
    bool thumbstick_touch{false};
};

struct ButtonSample {
    bool supported{false};
    bool pressed{false};
};

struct AxisSample {
    bool supported{false};
    float value{0.0F};
};

struct TouchFingerSample {
    bool valid{false};
    bool down{false};
    float x{0.0F};
    float y{0.0F};
    float pressure{0.0F};
};

struct TouchpadSample {
    bool supported{false};
    std::uint8_t supported_finger_count{0};
    std::uint8_t sampled_finger_count{0};
    bool finger_count_truncated{false};
    std::array<TouchFingerSample, kMaxTouchpadFingers> fingers{};
};

struct SensorSample {
    bool available{false};
    bool enabled{false};
    bool valid{false};
    float sample_rate_hz{0.0F};
    std::array<float, 3> values{};
};

struct ControllerSample {
    bool connected{false};
    std::uint32_t instance_id{0};
    std::uint64_t timestamp_ns{0};
    std::array<ButtonSample, kButtonCount> buttons{};
    std::array<AxisSample, kAxisCount> axes{};
    std::array<TouchpadSample, kMaxTouchpads> touchpads{};
    SensorSample gyro{};
    SensorSample accelerometer{};
};

} // namespace scvi::input
