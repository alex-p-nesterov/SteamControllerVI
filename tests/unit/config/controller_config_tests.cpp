#include "controller_config.hpp"
#include "test_support/test_framework.hpp"

#include <cmath>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {


bool has_issue(const std::vector<scvi::ConfigIssue>& issues, std::string_view text)
{
    for (const auto& issue : issues) {
        if (issue.path.find(text) != std::string::npos ||
            issue.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void replace_once(std::string& value, std::string_view from, std::string_view to)
{
    const auto position = value.find(from);
    SCVI_CHECK(position != std::string::npos);
    if (position != std::string::npos) {
        value.replace(position, from.size(), std::string(to));
    }
}


void replace_number_after_key(
    std::string& value, std::string_view key, std::string_view replacement)
{
    const std::string token = std::string(R"(")") + std::string(key) + R"(":)";
    const auto key_position = value.find(token);
    SCVI_CHECK(key_position != std::string::npos);
    if (key_position == std::string::npos) {
        return;
    }

    const auto number_start = value.find_first_of("-0123456789", key_position + token.size());
    SCVI_CHECK(number_start != std::string::npos);
    if (number_start == std::string::npos) {
        return;
    }

    const auto number_end = value.find_first_not_of("0123456789.eE+-", number_start);
    value.replace(number_start,
                  number_end == std::string::npos ? std::string::npos : number_end - number_start,
                  std::string(replacement));
}

SCVI_TEST_CASE(test_defaults)
{
    const scvi::ControllerConfig config = scvi::default_config();
    SCVI_CHECK(config.global_enabled);
    SCVI_CHECK(config.active_profile == "default");
    SCVI_CHECK(!config.auto_profile_enabled);
    SCVI_CHECK(!config.diagnostics_enabled);
    SCVI_CHECK(config.profiles.size() == 1U);
    SCVI_CHECK(config.profiles.contains("default"));

    const auto& profile = config.profiles.at("default");
    SCVI_CHECK(profile.left_touchpad.mode == scvi::LeftTouchpadMode::DPad);
    SCVI_CHECK(profile.right_touchpad.mode == scvi::RightTouchpadMode::MouseLook);
    SCVI_CHECK(profile.gyro.activation == scvi::GyroActivation::WhileTouchingRightPad);
    SCVI_CHECK(profile.rear_paddles.left_upper.action == "none");
    SCVI_CHECK(profile.rear_paddles.left_lower.action == "none");
    SCVI_CHECK(profile.rear_paddles.right_upper.action == "none");
    SCVI_CHECK(profile.rear_paddles.right_lower.action == "none");
    SCVI_CHECK(profile.haptics.mode == scvi::HapticsMode::BasicRumble);
    SCVI_CHECK(scvi::validate_config(config).valid());
}

SCVI_TEST_CASE(test_validation_ranges_and_names)
{
    auto config = scvi::default_config();
    config.profiles.at("default").right_touchpad.max_step = 0.0F;
    config.profiles.at("default").gyro.sensitivity_x =
        std::numeric_limits<float>::quiet_NaN();
    config.profiles.at("default").rear_paddles.left_upper.action = "Invalid Action";
    const auto invalid = scvi::validate_config(config);
    SCVI_CHECK(!invalid.valid());
    SCVI_CHECK(has_issue(invalid.issues, "max_step"));
    SCVI_CHECK(has_issue(invalid.issues, "sensitivity_x"));
    SCVI_CHECK(has_issue(invalid.issues, "action"));

    auto missing_profile = scvi::default_config();
    missing_profile.active_profile = "unknown";
    SCVI_CHECK(has_issue(scvi::validate_config(missing_profile).issues, "active_profile"));

    auto invalid_profile_name = scvi::default_config();
    invalid_profile_name.profiles.emplace("../bad", scvi::ControllerProfile{});
    SCVI_CHECK(has_issue(scvi::validate_config(invalid_profile_name).issues, "../bad"));
}

SCVI_TEST_CASE(test_v2_round_trip)
{
    auto config = scvi::default_config();
    config.auto_profile_enabled = true;
    config.diagnostics_enabled = true;
    config.profiles.emplace("driving", scvi::ControllerProfile{});
    auto& driving = config.profiles.at("driving");
    driving.left_touchpad.mode = scvi::LeftTouchpadMode::RadialMenu;
    driving.left_touchpad.algorithm = scvi::TouchpadAlgorithm::Hybrid;
    driving.left_touchpad.sensitivity_x = 1.7F;
    driving.right_touchpad.acceleration = 0.8F;
    driving.gyro.activation = scvi::GyroActivation::WhileHoldingModifier;
    driving.rear_paddles.left_upper.action = "handbrake";
    driving.rear_paddles.left_upper.activation = scvi::PaddleActivation::Hold;
    driving.rear_paddles.left_upper.modifier = "shift_layer";
    driving.rear_paddles.right_lower.enabled = false;
    driving.haptics.duration_ms = 80U;
    config.active_profile = "driving";

    std::vector<scvi::ConfigIssue> serialization_errors;
    const auto json = scvi::serialize_config_json(config, &serialization_errors);
    SCVI_CHECK(json.has_value());
    SCVI_CHECK(serialization_errors.empty());
    if (!json.has_value()) {
        return;
    }

    const auto loaded = scvi::parse_config_json(*json);
    SCVI_CHECK(loaded.success);
    SCVI_CHECK(!loaded.migrated);
    SCVI_CHECK(loaded.issues.empty());
    SCVI_CHECK(loaded.config.active_profile == "driving");
    SCVI_CHECK(loaded.config.auto_profile_enabled);
    SCVI_CHECK(loaded.config.diagnostics_enabled);
    SCVI_CHECK(loaded.config.profiles.size() == 2U);

    const auto& restored = loaded.config.profiles.at("driving");
    SCVI_CHECK(restored.left_touchpad.mode == scvi::LeftTouchpadMode::RadialMenu);
    SCVI_CHECK(restored.left_touchpad.algorithm == scvi::TouchpadAlgorithm::Hybrid);
    SCVI_CHECK(std::fabs(restored.left_touchpad.sensitivity_x - 1.7F) < 0.0001F);
    SCVI_CHECK(std::fabs(restored.right_touchpad.acceleration - 0.8F) < 0.0001F);
    SCVI_CHECK(restored.gyro.activation == scvi::GyroActivation::WhileHoldingModifier);
    SCVI_CHECK(restored.rear_paddles.left_upper.action == "handbrake");
    SCVI_CHECK(restored.rear_paddles.left_upper.activation == scvi::PaddleActivation::Hold);
    SCVI_CHECK(restored.rear_paddles.left_upper.modifier == "shift_layer");
    SCVI_CHECK(!restored.rear_paddles.right_lower.enabled);
    SCVI_CHECK(restored.haptics.duration_ms == 80U);
}

SCVI_TEST_CASE(test_v1_migration)
{
    const std::string legacy = R"json(
{
  "schema_version": 1,
  "active_profile": "default",
  "profiles": {
    "default": {
      "left_touchpad": { "mode": "dpad", "deadzone": 0.1 },
      "right_touchpad": {
        "mode": "mouse",
        "sensitivity_x": 1.2,
        "sensitivity_y": 0.9,
        "deadzone": 0.03,
        "invert_x": true,
        "invert_y": false
      },
      "gyro": {
        "enabled": true,
        "activation": "while_aiming",
        "sensitivity_x": 1.1,
        "sensitivity_y": 1.3,
        "deadzone": 0.02,
        "invert_x": false,
        "invert_y": true
      },
      "rear_paddles": {
        "left_enabled": false,
        "right_enabled": true,
        "left_action": "sprint",
        "right_action": "jump"
      },
      "haptics": { "enabled": true, "intensity": 0.5 }
    }
  }
}
)json";

    const auto migrated = scvi::parse_config_json(legacy);
    SCVI_CHECK(migrated.success);
    SCVI_CHECK(migrated.migrated);
    SCVI_CHECK(migrated.issues.empty());
    SCVI_CHECK(migrated.config.active_profile == "default");

    const auto& profile = migrated.config.profiles.at("default");
    SCVI_CHECK(profile.right_touchpad.mode == scvi::RightTouchpadMode::MouseLook);
    SCVI_CHECK(std::fabs(profile.right_touchpad.sensitivity_x - 1.2F) < 0.0001F);
    SCVI_CHECK(profile.right_touchpad.invert_x);
    SCVI_CHECK(profile.gyro.activation == scvi::GyroActivation::WhileAiming);
    SCVI_CHECK(!profile.rear_paddles.left_upper.enabled);
    SCVI_CHECK(!profile.rear_paddles.left_lower.enabled);
    SCVI_CHECK(profile.rear_paddles.left_upper.action == "none");
    SCVI_CHECK(profile.rear_paddles.left_lower.action == "sprint");
    SCVI_CHECK(profile.rear_paddles.right_upper.enabled);
    SCVI_CHECK(profile.rear_paddles.right_lower.enabled);
    SCVI_CHECK(profile.rear_paddles.right_upper.action == "none");
    SCVI_CHECK(profile.rear_paddles.right_lower.action == "jump");
    SCVI_CHECK(profile.haptics.mode == scvi::HapticsMode::BasicRumble);
    SCVI_CHECK(std::fabs(profile.haptics.intensity - 0.5F) < 0.0001F);
    SCVI_CHECK(!migrated.warnings.empty());

    const auto serialized = scvi::serialize_config_json(migrated.config);
    SCVI_CHECK(serialized.has_value());
    if (serialized.has_value()) {
        const auto reloaded = scvi::parse_config_json(*serialized);
        SCVI_CHECK(reloaded.success);
        SCVI_CHECK(!reloaded.migrated);
        SCVI_CHECK(reloaded.config.profiles.at("default").rear_paddles.left_lower.action == "sprint");
    }
}

SCVI_TEST_CASE(test_invalid_json_and_schema)
{
    SCVI_CHECK(!scvi::parse_config_json("").success);
    SCVI_CHECK(!scvi::parse_config_json("{not-json}").success);
    SCVI_CHECK(!scvi::parse_config_json(R"({"schema_version": 99})").success);
    SCVI_CHECK(!scvi::parse_config_json(R"({"schema_version": "2"})").success);

    std::string oversized(scvi::kMaxConfigBytes + 1U, ' ');
    SCVI_CHECK(!scvi::parse_config_json(oversized).success);

    auto config = scvi::default_config();
    const auto valid_json = scvi::serialize_config_json(config);
    SCVI_CHECK(valid_json.has_value());
    if (!valid_json.has_value()) {
        return;
    }

    std::string unknown_field = *valid_json;
    replace_once(unknown_field, R"("global_enabled": true)", 
                 R"("global_enabled": true, "unexpected": true)");
    const auto unknown = scvi::parse_config_json(unknown_field);
    SCVI_CHECK(!unknown.success);
    SCVI_CHECK(has_issue(unknown.issues, "unexpected"));

    std::string out_of_range = *valid_json;
    replace_number_after_key(out_of_range, "deadzone", "0.8");
    const auto invalid_range = scvi::parse_config_json(out_of_range);
    SCVI_CHECK(!invalid_range.success);
    SCVI_CHECK(has_issue(invalid_range.issues, "deadzone"));

    std::string unknown_enum = *valid_json;
    replace_once(unknown_enum, R"("mode": "mouse_look")",
                 R"("mode": "not_a_mode")");
    const auto invalid_enum = scvi::parse_config_json(unknown_enum);
    SCVI_CHECK(!invalid_enum.success);
    SCVI_CHECK(has_issue(invalid_enum.issues, "mode"));

    std::string wrong_type = *valid_json;
    replace_once(wrong_type, R"("global_enabled": true)", R"("global_enabled": "yes")");
    const auto invalid_type = scvi::parse_config_json(wrong_type);
    SCVI_CHECK(!invalid_type.success);
    SCVI_CHECK(has_issue(invalid_type.issues, "global_enabled"));

    std::string missing_field = *valid_json;
    replace_once(missing_field, R"("eight_way": true,)", R"("placeholder": true,)");
    const auto missing = scvi::parse_config_json(missing_field);
    SCVI_CHECK(!missing.success);
    SCVI_CHECK(has_issue(missing.issues, "eight_way"));
}

SCVI_TEST_CASE(test_canonical_json_files)
{
    std::ifstream default_file("config/default.json", std::ios::binary);
    SCVI_CHECK(default_file.good());
    if (!default_file.good()) {
        return;
    }
    const std::string default_json{
        std::istreambuf_iterator<char>(default_file),
        std::istreambuf_iterator<char>()};
    const auto defaults = scvi::parse_config_json(default_json);
    SCVI_CHECK(defaults.success);
    SCVI_CHECK(!defaults.migrated);
    SCVI_CHECK(defaults.config.active_profile == "default");

    std::ifstream schema_file("config/schema.json", std::ios::binary);
    SCVI_CHECK(schema_file.good());
    if (!schema_file.good()) {
        return;
    }
    const std::string schema_text{
        std::istreambuf_iterator<char>(schema_file),
        std::istreambuf_iterator<char>()};
    const auto schema = nlohmann::json::parse(schema_text, nullptr, false);
    SCVI_CHECK(!schema.is_discarded());
    if (!schema.is_discarded()) {
        SCVI_CHECK(schema.is_object());
        SCVI_CHECK(schema.value("$schema", std::string{}) ==
              "https://json-schema.org/draft/2020-12/schema");
        SCVI_CHECK(schema["properties"]["schema_version"]["const"] == 2);
    }
}

SCVI_TEST_CASE(test_serializer_rejects_invalid_config)
{
    auto config = scvi::default_config();
    config.profiles.at("default").haptics.intensity = 1.5F;
    std::vector<scvi::ConfigIssue> errors;
    const auto serialized = scvi::serialize_config_json(config, &errors);
    SCVI_CHECK(!serialized.has_value());
    SCVI_CHECK(!errors.empty());
    SCVI_CHECK(has_issue(errors, "intensity"));
}

} // namespace

