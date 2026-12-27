#include "controller_config.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

namespace scvi {
namespace {

using Json = nlohmann::json;

const Json& empty_object()
{
    static const Json value = Json::object();
    return value;
}

std::string child_path(std::string_view parent, std::string_view child)
{
    std::string result(parent);
    if (!result.empty()) {
        result.push_back('.');
    }
    result.append(child);
    return result;
}

void add_issue(std::vector<ConfigIssue>& issues, std::string path, std::string message)
{
    issues.push_back({std::move(path), std::move(message)});
}

const Json& object_at(
    const Json& value,
    const std::string& path,
    std::vector<ConfigIssue>& issues)
{
    if (!value.is_object()) {
        add_issue(issues, path, "must be a JSON object");
        return empty_object();
    }
    return value;
}

void check_keys(
    const Json& object,
    const std::string& path,
    std::initializer_list<std::string_view> allowed,
    std::vector<ConfigIssue>& issues)
{
    for (auto it = object.begin(); it != object.end(); ++it) {
        const auto found = std::find(allowed.begin(), allowed.end(), it.key());
        if (found == allowed.end()) {
            add_issue(issues, child_path(path, it.key()), "unknown field");
        }
    }
}

const Json* field_at(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    bool required = true)
{
    const auto found = object.find(key);
    if (found == object.end()) {
        if (required) {
            add_issue(issues, child_path(path, key), "required field is missing");
        }
        return nullptr;
    }
    return &*found;
}

bool read_bool(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    bool fallback)
{
    const Json* value = field_at(object, key, path, issues);
    if (value == nullptr) {
        return fallback;
    }
    if (!value->is_boolean()) {
        add_issue(issues, child_path(path, key), "must be a boolean");
        return fallback;
    }
    return value->get<bool>();
}

std::string read_string(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    std::string fallback = {})
{
    const Json* value = field_at(object, key, path, issues);
    if (value == nullptr) {
        return fallback;
    }
    if (!value->is_string()) {
        add_issue(issues, child_path(path, key), "must be a string");
        return fallback;
    }
    return value->get<std::string>();
}

std::optional<std::string> read_optional_string(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues)
{
    const Json* value = field_at(object, key, path, issues);
    if (value == nullptr || value->is_null()) {
        return std::nullopt;
    }
    if (!value->is_string()) {
        add_issue(issues, child_path(path, key), "must be a string or null");
        return std::nullopt;
    }
    return value->get<std::string>();
}

float read_float(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    float fallback)
{
    const Json* value = field_at(object, key, path, issues);
    if (value == nullptr) {
        return fallback;
    }
    if (!value->is_number()) {
        add_issue(issues, child_path(path, key), "must be a number");
        return fallback;
    }

    const double number = value->get<double>();
    const double max_float = static_cast<double>(std::numeric_limits<float>::max());
    if (!std::isfinite(number) || number < -max_float || number > max_float) {
        add_issue(issues, child_path(path, key), "must be a finite float value");
        return fallback;
    }
    return static_cast<float>(number);
}

std::uint32_t read_uint32(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    std::uint32_t fallback)
{
    const Json* value = field_at(object, key, path, issues);
    if (value == nullptr) {
        return fallback;
    }

    if (!value->is_number_integer() && !value->is_number_unsigned()) {
        add_issue(issues, child_path(path, key), "must be an integer");
        return fallback;
    }

    std::uint64_t number = 0U;
    if (value->is_number_unsigned()) {
        number = value->get<std::uint64_t>();
    } else {
        const auto signed_number = value->get<std::int64_t>();
        if (signed_number < 0) {
            add_issue(issues, child_path(path, key), "must be between 0 and 4294967295");
            return fallback;
        }
        number = static_cast<std::uint64_t>(signed_number);
    }

    if (number > static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())) {
        add_issue(issues, child_path(path, key), "must be between 0 and 4294967295");
        return fallback;
    }
    return static_cast<std::uint32_t>(number);
}

template <typename Enum, typename Parser>
Enum read_enum(
    const Json& object,
    const std::string& key,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    Enum fallback,
    Parser parser)
{
    const std::string value = read_string(object, key, path, issues);
    const auto parsed = parser(value);
    if (!parsed.has_value()) {
        add_issue(issues, child_path(path, key), "contains an unsupported value: " + value);
        return fallback;
    }
    return *parsed;
}

std::optional<LeftTouchpadMode> parse_left_mode(std::string_view value)
{
    if (value == "disabled") return LeftTouchpadMode::Disabled;
    if (value == "dpad") return LeftTouchpadMode::DPad;
    if (value == "joystick") return LeftTouchpadMode::Joystick;
    if (value == "radial_menu") return LeftTouchpadMode::RadialMenu;
    return std::nullopt;
}

std::optional<RightTouchpadMode> parse_right_mode(std::string_view value)
{
    if (value == "disabled") return RightTouchpadMode::Disabled;
    if (value == "mouse_look") return RightTouchpadMode::MouseLook;
    if (value == "joystick") return RightTouchpadMode::Joystick;
    return std::nullopt;
}

std::optional<TouchpadAlgorithm> parse_touchpad_algorithm(std::string_view value)
{
    if (value == "radial") return TouchpadAlgorithm::Radial;
    if (value == "hybrid") return TouchpadAlgorithm::Hybrid;
    if (value == "absolute") return TouchpadAlgorithm::Absolute;
    return std::nullopt;
}

std::optional<GyroActivation> parse_gyro_activation(std::string_view value)
{
    if (value == "off") return GyroActivation::Off;
    if (value == "always") return GyroActivation::Always;
    if (value == "while_touching_right_pad") return GyroActivation::WhileTouchingRightPad;
    if (value == "while_aiming") return GyroActivation::WhileAiming;
    if (value == "while_holding_modifier") return GyroActivation::WhileHoldingModifier;
    return std::nullopt;
}

std::optional<PaddleActivation> parse_paddle_activation(std::string_view value)
{
    if (value == "press") return PaddleActivation::Press;
    if (value == "hold") return PaddleActivation::Hold;
    return std::nullopt;
}

std::optional<HapticsMode> parse_haptics_mode(std::string_view value)
{
    if (value == "off") return HapticsMode::Off;
    if (value == "basic_rumble") return HapticsMode::BasicRumble;
    if (value == "device_specific") return HapticsMode::DeviceSpecific;
    return std::nullopt;
}

bool valid_identifier(std::string_view value, bool allow_dash)
{
    if (value.empty() || value.size() > 64U) {
        return false;
    }

    const auto is_lower = [](char ch) { return ch >= 'a' && ch <= 'z'; };
    const auto is_digit = [](char ch) { return ch >= '0' && ch <= '9'; };

    if (!is_lower(value.front()) && !is_digit(value.front())) {
        return false;
    }

    return std::all_of(value.begin(), value.end(), [&](char ch) {
        return is_lower(ch) || is_digit(ch) || ch == '_' || (allow_dash && ch == '-');
    });
}

void validate_range(
    float value,
    float minimum,
    float maximum,
    const std::string& path,
    std::vector<ConfigIssue>& issues)
{
    if (!std::isfinite(value) || value < minimum || value > maximum) {
        add_issue(
            issues,
            path,
            "must be finite and between " + std::to_string(minimum) +
                " and " + std::to_string(maximum));
    }
}

void validate_paddle(
    const PaddleBinding& binding,
    const std::string& path,
    std::vector<ConfigIssue>& issues)
{
    if (!valid_identifier(binding.action, false)) {
        add_issue(issues, child_path(path, "action"),
                  "must be a lowercase action identifier (for example: none, jump, sprint)");
    }

    if (binding.modifier.has_value() &&
        !valid_identifier(*binding.modifier, false)) {
        add_issue(issues, child_path(path, "modifier"),
                  "must be null or a lowercase modifier identifier");
    }

    if (to_string(binding.activation) == nullptr) {
        add_issue(issues, child_path(path, "activation"), "contains an invalid enum value");
    }
}

void validate_profile(
    const ControllerProfile& profile,
    const std::string& name,
    std::vector<ConfigIssue>& issues)
{
    const std::string left = child_path(name, "left_touchpad");
    validate_range(profile.left_touchpad.sensitivity_x, 0.1F, 5.0F,
                   child_path(left, "sensitivity_x"), issues);
    validate_range(profile.left_touchpad.sensitivity_y, 0.1F, 5.0F,
                   child_path(left, "sensitivity_y"), issues);
    validate_range(profile.left_touchpad.deadzone, 0.0F, 0.4F,
                   child_path(left, "deadzone"), issues);
    validate_range(profile.left_touchpad.smoothing, 0.0F, 0.95F,
                   child_path(left, "smoothing"), issues);
    if (to_string(profile.left_touchpad.mode) == nullptr) {
        add_issue(issues, child_path(left, "mode"), "contains an invalid enum value");
    }
    if (to_string(profile.left_touchpad.algorithm) == nullptr) {
        add_issue(issues, child_path(left, "algorithm"), "contains an invalid enum value");
    }

    const std::string right = child_path(name, "right_touchpad");
    validate_range(profile.right_touchpad.sensitivity_x, 0.1F, 5.0F,
                   child_path(right, "sensitivity_x"), issues);
    validate_range(profile.right_touchpad.sensitivity_y, 0.1F, 5.0F,
                   child_path(right, "sensitivity_y"), issues);
    validate_range(profile.right_touchpad.deadzone, 0.0F, 0.4F,
                   child_path(right, "deadzone"), issues);
    validate_range(profile.right_touchpad.smoothing, 0.0F, 0.95F,
                   child_path(right, "smoothing"), issues);
    validate_range(profile.right_touchpad.acceleration, 0.0F, 2.0F,
                   child_path(right, "acceleration"), issues);
    validate_range(profile.right_touchpad.max_step, 0.1F, 100.0F,
                   child_path(right, "max_step"), issues);
    if (to_string(profile.right_touchpad.mode) == nullptr) {
        add_issue(issues, child_path(right, "mode"), "contains an invalid enum value");
    }

    const std::string gyro = child_path(name, "gyro");
    validate_range(profile.gyro.sensitivity_x, 0.1F, 5.0F,
                   child_path(gyro, "sensitivity_x"), issues);
    validate_range(profile.gyro.sensitivity_y, 0.1F, 5.0F,
                   child_path(gyro, "sensitivity_y"), issues);
    validate_range(profile.gyro.deadzone, 0.0F, 0.2F,
                   child_path(gyro, "deadzone"), issues);
    validate_range(profile.gyro.smoothing, 0.0F, 0.95F,
                   child_path(gyro, "smoothing"), issues);
    validate_range(profile.gyro.calibration_seconds, 0.5F, 5.0F,
                   child_path(gyro, "calibration_seconds"), issues);
    if (to_string(profile.gyro.activation) == nullptr) {
        add_issue(issues, child_path(gyro, "activation"), "contains an invalid enum value");
    }

    const std::string paddles = child_path(name, "rear_paddles");
    validate_paddle(profile.rear_paddles.left_upper,
                    child_path(paddles, "left_upper"), issues);
    validate_paddle(profile.rear_paddles.left_lower,
                    child_path(paddles, "left_lower"), issues);
    validate_paddle(profile.rear_paddles.right_upper,
                    child_path(paddles, "right_upper"), issues);
    validate_paddle(profile.rear_paddles.right_lower,
                    child_path(paddles, "right_lower"), issues);

    const std::string haptics = child_path(name, "haptics");
    validate_range(profile.haptics.intensity, 0.0F, 1.0F,
                   child_path(haptics, "intensity"), issues);
    if (profile.haptics.duration_ms < 5U || profile.haptics.duration_ms > 500U) {
        add_issue(issues, child_path(haptics, "duration_ms"),
                  "must be between 5 and 500 milliseconds");
    }
    if (to_string(profile.haptics.mode) == nullptr) {
        add_issue(issues, child_path(haptics, "mode"), "contains an invalid enum value");
    }
}

LeftTouchpadConfig read_left_touchpad(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path,
        {"enabled", "mode", "algorithm", "sensitivity_x", "sensitivity_y",
         "deadzone", "smoothing", "click_required", "eight_way"}, issues);

    LeftTouchpadConfig result;
    result.enabled = read_bool(object, "enabled", path, issues, result.enabled);
    result.mode = read_enum(object, "mode", path, issues, result.mode, parse_left_mode);
    result.algorithm = read_enum(
        object, "algorithm", path, issues, result.algorithm, parse_touchpad_algorithm);
    result.sensitivity_x = read_float(
        object, "sensitivity_x", path, issues, result.sensitivity_x);
    result.sensitivity_y = read_float(
        object, "sensitivity_y", path, issues, result.sensitivity_y);
    result.deadzone = read_float(object, "deadzone", path, issues, result.deadzone);
    result.smoothing = read_float(object, "smoothing", path, issues, result.smoothing);
    result.click_required = read_bool(
        object, "click_required", path, issues, result.click_required);
    result.eight_way = read_bool(object, "eight_way", path, issues, result.eight_way);
    return result;
}

RightTouchpadConfig read_right_touchpad(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path,
        {"enabled", "mode", "sensitivity_x", "sensitivity_y", "deadzone",
         "smoothing", "acceleration", "invert_x", "invert_y", "max_step"}, issues);

    RightTouchpadConfig result;
    result.enabled = read_bool(object, "enabled", path, issues, result.enabled);
    result.mode = read_enum(object, "mode", path, issues, result.mode, parse_right_mode);
    result.sensitivity_x = read_float(
        object, "sensitivity_x", path, issues, result.sensitivity_x);
    result.sensitivity_y = read_float(
        object, "sensitivity_y", path, issues, result.sensitivity_y);
    result.deadzone = read_float(object, "deadzone", path, issues, result.deadzone);
    result.smoothing = read_float(object, "smoothing", path, issues, result.smoothing);
    result.acceleration = read_float(
        object, "acceleration", path, issues, result.acceleration);
    result.invert_x = read_bool(object, "invert_x", path, issues, result.invert_x);
    result.invert_y = read_bool(object, "invert_y", path, issues, result.invert_y);
    result.max_step = read_float(object, "max_step", path, issues, result.max_step);
    return result;
}

GyroConfig read_gyro(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path,
        {"enabled", "activation", "sensitivity_x", "sensitivity_y", "deadzone",
         "smoothing", "invert_x", "invert_y", "calibration_seconds"}, issues);

    GyroConfig result;
    result.enabled = read_bool(object, "enabled", path, issues, result.enabled);
    result.activation = read_enum(
        object, "activation", path, issues, result.activation, parse_gyro_activation);
    result.sensitivity_x = read_float(
        object, "sensitivity_x", path, issues, result.sensitivity_x);
    result.sensitivity_y = read_float(
        object, "sensitivity_y", path, issues, result.sensitivity_y);
    result.deadzone = read_float(object, "deadzone", path, issues, result.deadzone);
    result.smoothing = read_float(object, "smoothing", path, issues, result.smoothing);
    result.invert_x = read_bool(object, "invert_x", path, issues, result.invert_x);
    result.invert_y = read_bool(object, "invert_y", path, issues, result.invert_y);
    result.calibration_seconds = read_float(
        object, "calibration_seconds", path, issues, result.calibration_seconds);
    return result;
}

PaddleBinding read_paddle(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path, {"enabled", "action", "activation", "modifier"}, issues);

    PaddleBinding result;
    result.enabled = read_bool(object, "enabled", path, issues, result.enabled);
    result.action = read_string(object, "action", path, issues, result.action);
    result.activation = read_enum(
        object, "activation", path, issues, result.activation, parse_paddle_activation);
    result.modifier = read_optional_string(object, "modifier", path, issues);
    return result;
}

RearPaddleConfig read_rear_paddles(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path,
        {"left_upper", "left_lower", "right_upper", "right_lower"}, issues);

    RearPaddleConfig result;
    const Json* left_upper = field_at(object, "left_upper", path, issues);
    const Json* left_lower = field_at(object, "left_lower", path, issues);
    const Json* right_upper = field_at(object, "right_upper", path, issues);
    const Json* right_lower = field_at(object, "right_lower", path, issues);
    if (left_upper != nullptr) {
        result.left_upper = read_paddle(*left_upper, child_path(path, "left_upper"), issues);
    }
    if (left_lower != nullptr) {
        result.left_lower = read_paddle(*left_lower, child_path(path, "left_lower"), issues);
    }
    if (right_upper != nullptr) {
        result.right_upper = read_paddle(*right_upper, child_path(path, "right_upper"), issues);
    }
    if (right_lower != nullptr) {
        result.right_lower = read_paddle(*right_lower, child_path(path, "right_lower"), issues);
    }
    return result;
}

HapticsConfig read_haptics(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path, {"enabled", "mode", "intensity", "duration_ms"}, issues);

    HapticsConfig result;
    result.enabled = read_bool(object, "enabled", path, issues, result.enabled);
    result.mode = read_enum(object, "mode", path, issues, result.mode, parse_haptics_mode);
    result.intensity = read_float(object, "intensity", path, issues, result.intensity);
    result.duration_ms = read_uint32(
        object, "duration_ms", path, issues, result.duration_ms);
    return result;
}

ControllerProfile read_profile_v2(
    const Json& value, const std::string& path, std::vector<ConfigIssue>& issues)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path,
        {"left_touchpad", "right_touchpad", "gyro", "rear_paddles", "haptics"}, issues);

    ControllerProfile result;
    const Json* left = field_at(object, "left_touchpad", path, issues);
    const Json* right = field_at(object, "right_touchpad", path, issues);
    const Json* gyro = field_at(object, "gyro", path, issues);
    const Json* paddles = field_at(object, "rear_paddles", path, issues);
    const Json* haptics = field_at(object, "haptics", path, issues);

    if (left != nullptr) {
        result.left_touchpad = read_left_touchpad(
            *left, child_path(path, "left_touchpad"), issues);
    }
    if (right != nullptr) {
        result.right_touchpad = read_right_touchpad(
            *right, child_path(path, "right_touchpad"), issues);
    }
    if (gyro != nullptr) {
        result.gyro = read_gyro(*gyro, child_path(path, "gyro"), issues);
    }
    if (paddles != nullptr) {
        result.rear_paddles = read_rear_paddles(
            *paddles, child_path(path, "rear_paddles"), issues);
    }
    if (haptics != nullptr) {
        result.haptics = read_haptics(*haptics, child_path(path, "haptics"), issues);
    }
    return result;
}

std::optional<LeftTouchpadMode> parse_legacy_left_mode(std::string_view value)
{
    if (value == "disabled") return LeftTouchpadMode::Disabled;
    if (value == "dpad") return LeftTouchpadMode::DPad;
    if (value == "joystick") return LeftTouchpadMode::Joystick;
    return std::nullopt;
}

std::optional<RightTouchpadMode> parse_legacy_right_mode(std::string_view value)
{
    if (value == "disabled") return RightTouchpadMode::Disabled;
    if (value == "mouse") return RightTouchpadMode::MouseLook;
    if (value == "joystick") return RightTouchpadMode::Joystick;
    return std::nullopt;
}

std::optional<GyroActivation> parse_legacy_gyro_activation(std::string_view value)
{
    if (value == "off") return GyroActivation::Off;
    if (value == "always_on" || value == "always") return GyroActivation::Always;
    if (value == "while_touching_right_pad") return GyroActivation::WhileTouchingRightPad;
    if (value == "while_aiming") return GyroActivation::WhileAiming;
    return std::nullopt;
}

ControllerProfile read_profile_v1(
    const Json& value,
    const std::string& path,
    std::vector<ConfigIssue>& issues,
    std::vector<std::string>& warnings)
{
    const Json& object = object_at(value, path, issues);
    check_keys(object, path,
        {"left_touchpad", "right_touchpad", "gyro", "rear_paddles", "haptics"}, issues);

    ControllerProfile result;

    const Json* left_value = field_at(object, "left_touchpad", path, issues);
    if (left_value != nullptr) {
        const std::string section_path = child_path(path, "left_touchpad");
        const Json& left = object_at(*left_value, section_path, issues);
        check_keys(left, section_path, {"mode", "deadzone"}, issues);
        result.left_touchpad.mode = read_enum(
            left, "mode", section_path, issues, result.left_touchpad.mode,
            parse_legacy_left_mode);
        result.left_touchpad.enabled =
            result.left_touchpad.mode != LeftTouchpadMode::Disabled;
        result.left_touchpad.deadzone = read_float(
            left, "deadzone", section_path, issues, result.left_touchpad.deadzone);
    }

    const Json* right_value = field_at(object, "right_touchpad", path, issues);
    if (right_value != nullptr) {
        const std::string section_path = child_path(path, "right_touchpad");
        const Json& right = object_at(*right_value, section_path, issues);
        check_keys(right, section_path,
            {"mode", "sensitivity_x", "sensitivity_y", "deadzone", "invert_x", "invert_y"},
            issues);
        result.right_touchpad.mode = read_enum(
            right, "mode", section_path, issues, result.right_touchpad.mode,
            parse_legacy_right_mode);
        result.right_touchpad.enabled =
            result.right_touchpad.mode != RightTouchpadMode::Disabled;
        result.right_touchpad.sensitivity_x = read_float(
            right, "sensitivity_x", section_path, issues,
            result.right_touchpad.sensitivity_x);
        result.right_touchpad.sensitivity_y = read_float(
            right, "sensitivity_y", section_path, issues,
            result.right_touchpad.sensitivity_y);
        result.right_touchpad.deadzone = read_float(
            right, "deadzone", section_path, issues, result.right_touchpad.deadzone);
        result.right_touchpad.invert_x = read_bool(
            right, "invert_x", section_path, issues, result.right_touchpad.invert_x);
        result.right_touchpad.invert_y = read_bool(
            right, "invert_y", section_path, issues, result.right_touchpad.invert_y);
    }

    const Json* gyro_value = field_at(object, "gyro", path, issues);
    if (gyro_value != nullptr) {
        const std::string section_path = child_path(path, "gyro");
        const Json& gyro = object_at(*gyro_value, section_path, issues);
        check_keys(gyro, section_path,
            {"enabled", "activation", "sensitivity_x", "sensitivity_y",
             "deadzone", "invert_x", "invert_y"}, issues);
        result.gyro.enabled = read_bool(
            gyro, "enabled", section_path, issues, result.gyro.enabled);
        result.gyro.activation = read_enum(
            gyro, "activation", section_path, issues, result.gyro.activation,
            parse_legacy_gyro_activation);
        result.gyro.sensitivity_x = read_float(
            gyro, "sensitivity_x", section_path, issues, result.gyro.sensitivity_x);
        result.gyro.sensitivity_y = read_float(
            gyro, "sensitivity_y", section_path, issues, result.gyro.sensitivity_y);
        result.gyro.deadzone = read_float(
            gyro, "deadzone", section_path, issues, result.gyro.deadzone);
        result.gyro.invert_x = read_bool(
            gyro, "invert_x", section_path, issues, result.gyro.invert_x);
        result.gyro.invert_y = read_bool(
            gyro, "invert_y", section_path, issues, result.gyro.invert_y);
    }

    const Json* paddle_value = field_at(object, "rear_paddles", path, issues);
    if (paddle_value != nullptr) {
        const std::string section_path = child_path(path, "rear_paddles");
        const Json& paddles = object_at(*paddle_value, section_path, issues);
        check_keys(paddles, section_path,
            {"left_enabled", "right_enabled", "left_action", "right_action"}, issues);
        const bool left_enabled = read_bool(
            paddles, "left_enabled", section_path, issues, true);
        const bool right_enabled = read_bool(
            paddles, "right_enabled", section_path, issues, true);
        const std::string left_action = read_string(
            paddles, "left_action", section_path, issues, "none");
        const std::string right_action = read_string(
            paddles, "right_action", section_path, issues, "none");

        result.rear_paddles.left_upper.enabled = left_enabled;
        result.rear_paddles.left_lower.enabled = left_enabled;
        result.rear_paddles.right_upper.enabled = right_enabled;
        result.rear_paddles.right_lower.enabled = right_enabled;

        // v1 only had one action per side. Preserve it on the lower paddle.
        result.rear_paddles.left_lower.action = left_action;
        result.rear_paddles.right_lower.action = right_action;
        result.rear_paddles.left_upper.action = "none";
        result.rear_paddles.right_upper.action = "none";

        warnings.emplace_back(
            path + ".rear_paddles: legacy side actions were mapped to left_lower/right_lower; "
                   "upper paddle actions are set to none.");
    }

    const Json* haptics_value = field_at(object, "haptics", path, issues);
    if (haptics_value != nullptr) {
        const std::string section_path = child_path(path, "haptics");
        const Json& haptics = object_at(*haptics_value, section_path, issues);
        check_keys(haptics, section_path, {"enabled", "intensity"}, issues);
        result.haptics.enabled = read_bool(
            haptics, "enabled", section_path, issues, result.haptics.enabled);
        result.haptics.mode = result.haptics.enabled
            ? HapticsMode::BasicRumble
            : HapticsMode::Off;
        result.haptics.intensity = read_float(
            haptics, "intensity", section_path, issues, result.haptics.intensity);
    }

    if (result.gyro.activation == GyroActivation::WhileAiming) {
        warnings.emplace_back(
            path + ".gyro.activation: while_aiming was preserved. "
                   "The runtime must report this mode unavailable until a verified aim-state source exists.");
    }
    return result;
}

ConfigLoadResult parse_v2(const Json& root)
{
    ConfigLoadResult result;
    const std::string root_path = "$";
    check_keys(root, root_path,
        {"schema_version", "global_enabled", "active_profile",
         "auto_profile_enabled", "diagnostics_enabled", "profiles"}, result.issues);

    result.config.global_enabled =
        read_bool(root, "global_enabled", root_path, result.issues, true);
    result.config.active_profile =
        read_string(root, "active_profile", root_path, result.issues, "default");
    result.config.auto_profile_enabled =
        read_bool(root, "auto_profile_enabled", root_path, result.issues, false);
    result.config.diagnostics_enabled =
        read_bool(root, "diagnostics_enabled", root_path, result.issues, false);

    const Json* profiles_value = field_at(root, "profiles", root_path, result.issues);
    if (profiles_value != nullptr) {
        const Json& profiles = object_at(*profiles_value, "$.profiles", result.issues);
        if (profiles.size() > kMaxProfiles) {
            add_issue(result.issues, "$.profiles", "must not contain more than 16 profiles");
        }
        result.config.profiles.clear();
        for (auto it = profiles.begin(); it != profiles.end(); ++it) {
            const std::string path = child_path("$.profiles", it.key());
            result.config.profiles.emplace(
                it.key(), read_profile_v2(it.value(), path, result.issues));
        }
    }

    const auto validation = validate_config(result.config);
    result.issues.insert(
        result.issues.end(), validation.issues.begin(), validation.issues.end());
    result.success = result.issues.empty();
    return result;
}

ConfigLoadResult parse_v1(const Json& root)
{
    ConfigLoadResult result;
    result.migrated = true;
    check_keys(root, "$", {"schema_version", "active_profile", "profiles"}, result.issues);
    result.config.global_enabled = true;
    result.config.auto_profile_enabled = false;
    result.config.diagnostics_enabled = false;
    result.config.active_profile =
        read_string(root, "active_profile", "$", result.issues, "default");

    const Json* profiles_value = field_at(root, "profiles", "$", result.issues);
    if (profiles_value != nullptr) {
        const Json& profiles = object_at(*profiles_value, "$.profiles", result.issues);
        if (profiles.size() > kMaxProfiles) {
            add_issue(result.issues, "$.profiles", "must not contain more than 16 profiles");
        }
        result.config.profiles.clear();
        for (auto it = profiles.begin(); it != profiles.end(); ++it) {
            const std::string path = child_path("$.profiles", it.key());
            result.config.profiles.emplace(
                it.key(), read_profile_v1(it.value(), path, result.issues, result.warnings));
        }
    }

    result.warnings.emplace_back(
        "schema v1 had one action per side. Actions were preserved on the lower paddles; "
        "upper paddles remain unbound.");
    const auto validation = validate_config(result.config);
    result.issues.insert(
        result.issues.end(), validation.issues.begin(), validation.issues.end());
    result.success = result.issues.empty();
    return result;
}

Json serialize_paddle(const PaddleBinding& value)
{
    return Json{
        {"enabled", value.enabled},
        {"action", value.action},
        {"activation", to_string(value.activation)},
        {"modifier", value.modifier.has_value() ? Json(*value.modifier) : Json(nullptr)}
    };
}

Json serialize_profile(const ControllerProfile& value)
{
    return Json{
        {"left_touchpad", {
            {"enabled", value.left_touchpad.enabled},
            {"mode", to_string(value.left_touchpad.mode)},
            {"algorithm", to_string(value.left_touchpad.algorithm)},
            {"sensitivity_x", value.left_touchpad.sensitivity_x},
            {"sensitivity_y", value.left_touchpad.sensitivity_y},
            {"deadzone", value.left_touchpad.deadzone},
            {"smoothing", value.left_touchpad.smoothing},
            {"click_required", value.left_touchpad.click_required},
            {"eight_way", value.left_touchpad.eight_way}
        }},
        {"right_touchpad", {
            {"enabled", value.right_touchpad.enabled},
            {"mode", to_string(value.right_touchpad.mode)},
            {"sensitivity_x", value.right_touchpad.sensitivity_x},
            {"sensitivity_y", value.right_touchpad.sensitivity_y},
            {"deadzone", value.right_touchpad.deadzone},
            {"smoothing", value.right_touchpad.smoothing},
            {"acceleration", value.right_touchpad.acceleration},
            {"invert_x", value.right_touchpad.invert_x},
            {"invert_y", value.right_touchpad.invert_y},
            {"max_step", value.right_touchpad.max_step}
        }},
        {"gyro", {
            {"enabled", value.gyro.enabled},
            {"activation", to_string(value.gyro.activation)},
            {"sensitivity_x", value.gyro.sensitivity_x},
            {"sensitivity_y", value.gyro.sensitivity_y},
            {"deadzone", value.gyro.deadzone},
            {"smoothing", value.gyro.smoothing},
            {"invert_x", value.gyro.invert_x},
            {"invert_y", value.gyro.invert_y},
            {"calibration_seconds", value.gyro.calibration_seconds}
        }},
        {"rear_paddles", {
            {"left_upper", serialize_paddle(value.rear_paddles.left_upper)},
            {"left_lower", serialize_paddle(value.rear_paddles.left_lower)},
            {"right_upper", serialize_paddle(value.rear_paddles.right_upper)},
            {"right_lower", serialize_paddle(value.rear_paddles.right_lower)}
        }},
        {"haptics", {
            {"enabled", value.haptics.enabled},
            {"mode", to_string(value.haptics.mode)},
            {"intensity", value.haptics.intensity},
            {"duration_ms", value.haptics.duration_ms}
        }}
    };
}

} // namespace

ControllerConfig default_config()
{
    ControllerConfig config;
    config.profiles.emplace("default", ControllerProfile{});
    return config;
}

ConfigValidationResult validate_config(const ControllerConfig& config)
{
    ConfigValidationResult result;

    if (!valid_identifier(config.active_profile, true)) {
        add_issue(result.issues, "$.active_profile",
                  "must be a lowercase profile identifier");
    }
    if (config.profiles.empty()) {
        add_issue(result.issues, "$.profiles", "must contain at least one profile");
    }
    if (config.profiles.size() > kMaxProfiles) {
        add_issue(result.issues, "$.profiles", "must not contain more than 16 profiles");
    }
    if (config.profiles.find(config.active_profile) == config.profiles.end()) {
        add_issue(result.issues, "$.active_profile", "does not name an existing profile");
    }

    for (const auto& entry : config.profiles) {
        const std::string path = child_path("$.profiles", entry.first);
        if (!valid_identifier(entry.first, true)) {
            add_issue(result.issues, path,
                      "profile name must be a lowercase identifier using letters, digits, '_' or '-'");
        }
        validate_profile(entry.second, path, result.issues);
    }

    return result;
}

ConfigLoadResult parse_config_json(std::string_view json)
{
    ConfigLoadResult result;
    try {
        if (json.empty()) {
            add_issue(result.issues, "$", "configuration is empty");
            return result;
        }
        if (json.size() > kMaxConfigBytes) {
            add_issue(result.issues, "$", "configuration exceeds the 64 KiB size limit");
            return result;
        }

        const Json root = Json::parse(json.begin(), json.end());
        if (!root.is_object()) {
            add_issue(result.issues, "$", "root value must be a JSON object");
            return result;
        }

        const auto version_it = root.find("schema_version");
        if (version_it == root.end() ||
            (!version_it->is_number_integer() && !version_it->is_number_unsigned())) {
            add_issue(result.issues, "$.schema_version", "must be the integer 1 or 2");
            return result;
        }

        if (version_it->is_number_unsigned()) {
            const auto version = version_it->get<std::uint64_t>();
            if (version == 1U) {
                return parse_v1(root);
            }
            if (version == static_cast<std::uint64_t>(kCurrentConfigSchemaVersion)) {
                return parse_v2(root);
            }
        } else {
            const auto version = version_it->get<std::int64_t>();
            if (version == 1) {
                return parse_v1(root);
            }
            if (version == static_cast<std::int64_t>(kCurrentConfigSchemaVersion)) {
                return parse_v2(root);
            }
        }

        add_issue(result.issues, "$.schema_version", "unsupported configuration schema version");
        return result;
    } catch (const nlohmann::json::parse_error& error) {
        add_issue(result.issues, "$", "invalid JSON at byte " +
            std::to_string(error.byte) + ": " + error.what());
    } catch (const std::exception& error) {
        add_issue(result.issues, "$", std::string("configuration parsing failed: ") + error.what());
    } catch (...) {
        add_issue(result.issues, "$", "configuration parsing failed with an unknown error");
    }
    return result;
}

std::optional<std::string> serialize_config_json(
    const ControllerConfig& config,
    std::vector<ConfigIssue>* errors)
{
    try {
        const ConfigValidationResult validation = validate_config(config);
        if (!validation.valid()) {
            if (errors != nullptr) {
                *errors = validation.issues;
            }
            return std::nullopt;
        }

        Json profiles = Json::object();
        for (const auto& entry : config.profiles) {
            profiles[entry.first] = serialize_profile(entry.second);
        }

        const Json root{
            {"schema_version", kCurrentConfigSchemaVersion},
            {"global_enabled", config.global_enabled},
            {"active_profile", config.active_profile},
            {"auto_profile_enabled", config.auto_profile_enabled},
            {"diagnostics_enabled", config.diagnostics_enabled},
            {"profiles", std::move(profiles)}
        };
        if (errors != nullptr) {
            errors->clear();
        }
        return root.dump(2);
    } catch (const std::exception& error) {
        if (errors != nullptr) {
            errors->clear();
            add_issue(*errors, "$", std::string("configuration serialization failed: ") +
                                      error.what());
        }
    } catch (...) {
        if (errors != nullptr) {
            errors->clear();
            add_issue(*errors, "$", "configuration serialization failed");
        }
    }
    return std::nullopt;
}

const char* to_string(LeftTouchpadMode value) noexcept
{
    switch (value) {
    case LeftTouchpadMode::Disabled: return "disabled";
    case LeftTouchpadMode::DPad: return "dpad";
    case LeftTouchpadMode::Joystick: return "joystick";
    case LeftTouchpadMode::RadialMenu: return "radial_menu";
    }
    return nullptr;
}

const char* to_string(RightTouchpadMode value) noexcept
{
    switch (value) {
    case RightTouchpadMode::Disabled: return "disabled";
    case RightTouchpadMode::MouseLook: return "mouse_look";
    case RightTouchpadMode::Joystick: return "joystick";
    }
    return nullptr;
}

const char* to_string(TouchpadAlgorithm value) noexcept
{
    switch (value) {
    case TouchpadAlgorithm::Radial: return "radial";
    case TouchpadAlgorithm::Hybrid: return "hybrid";
    case TouchpadAlgorithm::Absolute: return "absolute";
    }
    return nullptr;
}

const char* to_string(GyroActivation value) noexcept
{
    switch (value) {
    case GyroActivation::Off: return "off";
    case GyroActivation::Always: return "always";
    case GyroActivation::WhileTouchingRightPad: return "while_touching_right_pad";
    case GyroActivation::WhileAiming: return "while_aiming";
    case GyroActivation::WhileHoldingModifier: return "while_holding_modifier";
    }
    return nullptr;
}

const char* to_string(PaddleActivation value) noexcept
{
    switch (value) {
    case PaddleActivation::Press: return "press";
    case PaddleActivation::Hold: return "hold";
    }
    return nullptr;
}

const char* to_string(HapticsMode value) noexcept
{
    switch (value) {
    case HapticsMode::Off: return "off";
    case HapticsMode::BasicRumble: return "basic_rumble";
    case HapticsMode::DeviceSpecific: return "device_specific";
    }
    return nullptr;
}

} // namespace scvi
