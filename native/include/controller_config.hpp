#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace scvi {

inline constexpr std::uint32_t kCurrentConfigSchemaVersion = 2;
inline constexpr std::size_t kMaxConfigBytes = 64U * 1024U;
inline constexpr std::size_t kMaxProfiles = 16U;

enum class LeftTouchpadMode : std::uint8_t {
    Disabled = 0,
    DPad,
    Joystick,
    RadialMenu
};

enum class RightTouchpadMode : std::uint8_t {
    Disabled = 0,
    MouseLook,
    Joystick
};

enum class TouchpadAlgorithm : std::uint8_t {
    Radial = 0,
    Hybrid,
    Absolute
};

enum class GyroActivation : std::uint8_t {
    Off = 0,
    Always,
    WhileTouchingRightPad,
    WhileAiming,
    WhileHoldingModifier
};

enum class PaddleActivation : std::uint8_t {
    Press = 0,
    Hold
};

enum class HapticsMode : std::uint8_t {
    Off = 0,
    BasicRumble,
    DeviceSpecific
};

struct LeftTouchpadConfig {
    bool enabled{true};
    LeftTouchpadMode mode{LeftTouchpadMode::DPad};
    TouchpadAlgorithm algorithm{TouchpadAlgorithm::Radial};
    float sensitivity_x{1.0F};
    float sensitivity_y{1.0F};
    float deadzone{0.08F};
    float smoothing{0.0F};
    bool click_required{false};
    bool eight_way{true};
};

struct RightTouchpadConfig {
    bool enabled{true};
    RightTouchpadMode mode{RightTouchpadMode::MouseLook};
    float sensitivity_x{1.0F};
    float sensitivity_y{1.0F};
    float deadzone{0.0F};
    float smoothing{0.10F};
    float acceleration{0.0F};
    bool invert_x{false};
    bool invert_y{false};
    float max_step{8.0F};
};

struct GyroConfig {
    bool enabled{true};
    GyroActivation activation{GyroActivation::WhileTouchingRightPad};
    float sensitivity_x{1.0F};
    float sensitivity_y{1.0F};
    float deadzone{0.02F};
    float smoothing{0.10F};
    bool invert_x{false};
    bool invert_y{false};
    float calibration_seconds{1.0F};
};

struct PaddleBinding {
    bool enabled{true};
    std::string action{"none"};
    PaddleActivation activation{PaddleActivation::Press};
    std::optional<std::string> modifier{};
};

struct RearPaddleConfig {
    PaddleBinding left_upper{};
    PaddleBinding left_lower{};
    PaddleBinding right_upper{};
    PaddleBinding right_lower{};
};

struct HapticsConfig {
    bool enabled{true};
    HapticsMode mode{HapticsMode::BasicRumble};
    float intensity{0.7F};
    std::uint32_t duration_ms{40U};
};

struct ControllerProfile {
    LeftTouchpadConfig left_touchpad{};
    RightTouchpadConfig right_touchpad{};
    GyroConfig gyro{};
    RearPaddleConfig rear_paddles{};
    HapticsConfig haptics{};
};

struct ControllerConfig {
    bool global_enabled{true};
    std::string active_profile{"default"};
    bool auto_profile_enabled{false};
    bool diagnostics_enabled{false};
    std::map<std::string, ControllerProfile, std::less<>> profiles{};
};

struct ConfigIssue {
    std::string path;
    std::string message;
};

struct ConfigValidationResult {
    std::vector<ConfigIssue> issues;

    [[nodiscard]] bool valid() const noexcept { return issues.empty(); }
};

struct ConfigLoadResult {
    bool success{false};
    bool migrated{false};
    ControllerConfig config{};
    std::vector<ConfigIssue> issues;
    std::vector<std::string> warnings;
};

[[nodiscard]] ControllerConfig default_config();
[[nodiscard]] ConfigValidationResult validate_config(const ControllerConfig& config);

// Accepts schema v1 and v2 JSON. A successful v1 load returns a v2 in-memory model.
[[nodiscard]] ConfigLoadResult parse_config_json(std::string_view json) noexcept;

// Returns nullopt when validation fails. The optional error output receives all issues.
[[nodiscard]] std::optional<std::string> serialize_config_json(
    const ControllerConfig& config,
    std::vector<ConfigIssue>* errors = nullptr) noexcept;

[[nodiscard]] const char* to_string(LeftTouchpadMode value) noexcept;
[[nodiscard]] const char* to_string(RightTouchpadMode value) noexcept;
[[nodiscard]] const char* to_string(TouchpadAlgorithm value) noexcept;
[[nodiscard]] const char* to_string(GyroActivation value) noexcept;
[[nodiscard]] const char* to_string(PaddleActivation value) noexcept;
[[nodiscard]] const char* to_string(HapticsMode value) noexcept;

} // namespace scvi
