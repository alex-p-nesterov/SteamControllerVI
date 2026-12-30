#include "backend/sdl3_backend.hpp"

#include "backend/input_values.hpp"
#include "backend/steam_controller_mapping.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

namespace scvi::input {
namespace {

struct ButtonBinding {
    Button target;
    SDL_GamepadButton source;
};

constexpr std::array<ButtonBinding, kButtonCount> kButtonBindings{{
    {Button::South, SDL_GAMEPAD_BUTTON_SOUTH},
    {Button::East, SDL_GAMEPAD_BUTTON_EAST},
    {Button::West, SDL_GAMEPAD_BUTTON_WEST},
    {Button::North, SDL_GAMEPAD_BUTTON_NORTH},
    {Button::Back, SDL_GAMEPAD_BUTTON_BACK},
    {Button::Guide, SDL_GAMEPAD_BUTTON_GUIDE},
    {Button::Start, SDL_GAMEPAD_BUTTON_START},
    {Button::LeftStick, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {Button::RightStick, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {Button::LeftShoulder, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {Button::RightShoulder, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {Button::DpadUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {Button::DpadDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {Button::DpadLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {Button::DpadRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {Button::Misc1, SDL_GAMEPAD_BUTTON_MISC1},
    {Button::LeftPaddleUpper, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1},
    {Button::LeftPaddleLower, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2},
    {Button::RightPaddleUpper, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1},
    {Button::RightPaddleLower, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2},
    {Button::Touchpad, SDL_GAMEPAD_BUTTON_TOUCHPAD},
    {Button::Misc2, SDL_GAMEPAD_BUTTON_MISC2},
    {Button::Misc3, SDL_GAMEPAD_BUTTON_MISC3},
    {Button::Misc4, SDL_GAMEPAD_BUTTON_MISC4},
    {Button::Misc5, SDL_GAMEPAD_BUTTON_MISC5},
    {Button::Misc6, SDL_GAMEPAD_BUTTON_MISC6}
}};

struct AxisBinding {
    Axis target;
    SDL_GamepadAxis source;
    bool trigger;
};

constexpr std::array<AxisBinding, kAxisCount> kAxisBindings{{
    {Axis::LeftX, SDL_GAMEPAD_AXIS_LEFTX, false},
    {Axis::LeftY, SDL_GAMEPAD_AXIS_LEFTY, false},
    {Axis::RightX, SDL_GAMEPAD_AXIS_RIGHTX, false},
    {Axis::RightY, SDL_GAMEPAD_AXIS_RIGHTY, false},
    {Axis::LeftTrigger, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true},
    {Axis::RightTrigger, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true}
}};

std::string copy_c_string(const char* value)
{
    return value != nullptr ? std::string(value) : std::string{};
}

void set_error(std::string& destination, const char* prefix)
{
    const char* detail = SDL_GetError();
    destination = prefix;
    if (detail != nullptr && detail[0] != '\0') {
        destination += ": ";
        destination += detail;
    }
}

} // namespace

struct Sdl3Backend::Impl {
    bool initialized{false};
    bool gamepad_events_were_enabled{true};
    SDL_Gamepad* gamepad{nullptr};
    DeviceInfo device{};
    BackendCapabilities capabilities{};
    std::array<bool, kButtonCount> mapped_buttons{};

    void reset_open_device() noexcept
    {
        if (gamepad != nullptr) {
            SDL_CloseGamepad(gamepad);
            gamepad = nullptr;
        }
        device = {};
        capabilities = {};
        mapped_buttons.fill(false);
    }
};

Sdl3Backend::Sdl3Backend()
    : impl_(std::make_unique<Impl>())
{
}

Sdl3Backend::~Sdl3Backend()
{
    shutdown();
}

bool Sdl3Backend::initialize(std::string& error)
{
    error.clear();
    if (impl_->initialized) {
        return true;
    }

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        set_error(error, "SDL_InitSubSystem(SDL_INIT_GAMEPAD) failed");
        return false;
    }

    impl_->gamepad_events_were_enabled = SDL_GamepadEventsEnabled();
    SDL_SetGamepadEventsEnabled(false);
    impl_->initialized = true;
    return true;
}

void Sdl3Backend::shutdown() noexcept
{
    if (!impl_) {
        return;
    }

    impl_->reset_open_device();
    if (impl_->initialized) {
        SDL_SetGamepadEventsEnabled(impl_->gamepad_events_were_enabled);
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        impl_->initialized = false;
    }
}

bool Sdl3Backend::initialized() const noexcept
{
    return impl_ != nullptr && impl_->initialized;
}

bool Sdl3Backend::device_open() const noexcept
{
    return impl_ != nullptr && impl_->gamepad != nullptr;
}

std::vector<DeviceInfo> Sdl3Backend::enumerate_devices(std::string* error) const
{
    if (error != nullptr) {
        error->clear();
    }

    std::vector<DeviceInfo> devices;
    if (!initialized()) {
        if (error != nullptr) {
            *error = "SDL3 Gamepad subsystem is not initialized";
        }
        return devices;
    }

    // Event-driven callers pump SDL's event queue. Refresh device state
    // manually only when gamepad event delivery is disabled.
    if (!SDL_GamepadEventsEnabled()) {
        SDL_UpdateGamepads();
    }

    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids == nullptr) {
        if (count > 0 && error != nullptr) {
            set_error(*error, "SDL_GetGamepads failed");
        }
        return devices;
    }

    devices.reserve(static_cast<std::size_t>(std::max(0, count)));
    for (int index = 0; index < count; ++index) {
        const SDL_JoystickID id = ids[index];
        if (!SDL_IsGamepad(id)) {
            continue;
        }

        DeviceInfo info{};
        info.instance_id = static_cast<std::uint32_t>(id);
        info.name = copy_c_string(SDL_GetGamepadNameForID(id));
        char guid[33]{};
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, static_cast<int>(sizeof(guid)));
        info.guid = guid;
        info.path = copy_c_string(SDL_GetGamepadPathForID(id));
        info.vendor_id = SDL_GetGamepadVendorForID(id);
        info.product_id = SDL_GetGamepadProductForID(id);
        info.family = identify_device_family(info.vendor_id, info.product_id);
        info.product_version = SDL_GetGamepadProductVersionForID(id);
        info.type = copy_c_string(SDL_GetGamepadStringForType(SDL_GetGamepadTypeForID(id)));

        char* mapping = SDL_GetGamepadMappingForID(id);
        if (mapping != nullptr) {
            info.mapping = mapping;
            SDL_free(mapping);
        }

        devices.push_back(std::move(info));
    }

    SDL_free(ids);
    return devices;
}

bool Sdl3Backend::open_device(std::uint32_t instance_id, std::string& error)
{
    error.clear();
    if (!initialized()) {
        error = "SDL3 Gamepad subsystem is not initialized";
        return false;
    }

    close_device();

    const SDL_JoystickID id = static_cast<SDL_JoystickID>(instance_id);
    if (!SDL_IsGamepad(id)) {
        error = "The selected device is no longer available as a gamepad";
        return false;
    }

    SDL_Gamepad* gamepad = SDL_OpenGamepad(id);
    if (gamepad == nullptr) {
        set_error(error, "SDL_OpenGamepad failed");
        return false;
    }

    impl_->gamepad = gamepad;
    impl_->device.instance_id = instance_id;
    impl_->device.name = copy_c_string(SDL_GetGamepadName(gamepad));
    char guid[33]{};
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, static_cast<int>(sizeof(guid)));
    impl_->device.guid = guid;
    impl_->device.serial = copy_c_string(SDL_GetGamepadSerial(gamepad));
    impl_->device.path = copy_c_string(SDL_GetGamepadPath(gamepad));
    impl_->device.type = copy_c_string(SDL_GetGamepadStringForType(SDL_GetGamepadType(gamepad)));
    impl_->device.vendor_id = SDL_GetGamepadVendor(gamepad);
    impl_->device.product_id = SDL_GetGamepadProduct(gamepad);
    impl_->device.family = identify_device_family(
        impl_->device.vendor_id, impl_->device.product_id);
    impl_->device.product_version = SDL_GetGamepadProductVersion(gamepad);
    impl_->device.firmware_version = SDL_GetGamepadFirmwareVersion(gamepad);

    for (const ButtonBinding& binding : kButtonBindings) {
        const std::size_t index = static_cast<std::size_t>(binding.target);
        impl_->mapped_buttons[index] =
            SDL_GamepadHasButton(gamepad, binding.source);
        impl_->capabilities.buttons[index] = impl_->mapped_buttons[index];
    }

    if (impl_->device.family == DeviceFamily::SteamTriton) {
        auto& steam = impl_->capabilities.steam_controller;
        steam.recognized = true;
        const auto mapped = [this](Button button) {
            return impl_->mapped_buttons[static_cast<std::size_t>(button)];
        };
        steam.qam = mapped(Button::Misc1);
        steam.left_touchpad_click = mapped(Button::Touchpad);
        steam.right_touchpad_click = mapped(Button::Misc2);
        steam.left_stick_touch = mapped(Button::Misc3);
        steam.right_stick_touch = mapped(Button::Misc4);
        steam.left_grip_touch = mapped(Button::Misc5);
        steam.right_grip_touch = mapped(Button::Misc6);

        // These SDL mapping entries are semantic Steam Triton controls, not
        // generic game buttons. Expose them only through steam_controller.
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Misc1)] = false;
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Touchpad)] = false;
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Misc2)] = false;
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Misc3)] = false;
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Misc4)] = false;
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Misc5)] = false;
        impl_->capabilities.buttons[static_cast<std::size_t>(Button::Misc6)] = false;
    }

    for (const AxisBinding& binding : kAxisBindings) {
        const std::size_t index = static_cast<std::size_t>(binding.target);
        impl_->capabilities.axes[index] =
            SDL_GamepadHasAxis(gamepad, binding.source);
    }

    const int touchpad_count = SDL_GetNumGamepadTouchpads(gamepad);
    impl_->capabilities.touchpad_count = static_cast<std::size_t>(
        std::clamp(touchpad_count, 0, static_cast<int>(kMaxTouchpads)));
    for (std::size_t index = 0; index < impl_->capabilities.touchpad_count; ++index) {
        const int fingers = SDL_GetNumGamepadTouchpadFingers(
            gamepad, static_cast<int>(index));
        impl_->capabilities.touchpad_finger_slots[index] = static_cast<std::uint8_t>(
            std::clamp(fingers, 0, 255));
    }

    if (SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO)) {
        impl_->capabilities.gyro.present = true;
        impl_->capabilities.gyro.enabled =
            SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, true);
        impl_->capabilities.gyro.sample_rate_hz =
            SDL_GetGamepadSensorDataRate(gamepad, SDL_SENSOR_GYRO);
    }

    if (SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL)) {
        impl_->capabilities.accelerometer.present = true;
        impl_->capabilities.accelerometer.enabled =
            SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, true);
        impl_->capabilities.accelerometer.sample_rate_hz =
            SDL_GetGamepadSensorDataRate(gamepad, SDL_SENSOR_ACCEL);
    }

    const SDL_PropertiesID properties = SDL_GetGamepadProperties(gamepad);
    if (properties != 0) {
        impl_->capabilities.standard_rumble =
            SDL_GetBooleanProperty(properties, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
        impl_->capabilities.trigger_rumble =
            SDL_GetBooleanProperty(properties, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false);
    }

    return true;
}

void Sdl3Backend::close_device() noexcept
{
    if (impl_ != nullptr) {
        impl_->reset_open_device();
    }
}

bool Sdl3Backend::update(ControllerSample& output, std::string& error)
{
    output = {};
    error.clear();

    if (!device_open()) {
        error = "No gamepad is open";
        return false;
    }

    // Event-driven callers own SDL_PollEvent/SDL_PumpEvents on the main
    // thread. Retain manual updates for worker contexts with events disabled.
    if (!SDL_GamepadEventsEnabled()) {
        SDL_UpdateGamepads();
    }

    if (!SDL_GamepadConnected(impl_->gamepad)) {
        close_device();
        error = "The gamepad disconnected";
        return false;
    }

    ControllerSample sample{};
    sample.connected = true;
    sample.instance_id = impl_->device.instance_id;
    sample.timestamp_ns = SDL_GetTicksNS();

    for (const ButtonBinding& binding : kButtonBindings) {
        const std::size_t index = static_cast<std::size_t>(binding.target);
        ButtonSample& value = sample.buttons[index];
        value.supported = impl_->mapped_buttons[index];
        if (value.supported) {
            value.pressed = SDL_GetGamepadButton(impl_->gamepad, binding.source);
        }
    }

    sample.steam_controller = decode_steam_controller_inputs(
        impl_->device.family, sample.buttons);
    suppress_steam_controller_button_aliases(
        impl_->device.family, sample.buttons);

    for (const AxisBinding& binding : kAxisBindings) {
        const std::size_t index = static_cast<std::size_t>(binding.target);
        AxisSample& value = sample.axes[index];
        value.supported = impl_->capabilities.axes[index];
        if (value.supported) {
            const Sint16 raw = SDL_GetGamepadAxis(impl_->gamepad, binding.source);
            value.value = binding.trigger
                ? normalize_trigger_axis(raw)
                : normalize_stick_axis(raw);
        }
    }

    for (std::size_t touchpad_index = 0;
         touchpad_index < impl_->capabilities.touchpad_count;
         ++touchpad_index) {
        TouchpadSample& touchpad = sample.touchpads[touchpad_index];
        touchpad.supported = true;
        const std::size_t supported = impl_->capabilities.touchpad_finger_slots[touchpad_index];
        touchpad.supported_finger_count = static_cast<std::uint8_t>(supported);
        touchpad.sampled_finger_count = static_cast<std::uint8_t>(
            std::min(supported, kMaxTouchpadFingers));
        touchpad.finger_count_truncated = supported > kMaxTouchpadFingers;

        for (std::size_t finger_index = 0;
             finger_index < touchpad.sampled_finger_count;
             ++finger_index) {
            TouchFingerSample finger{};
            bool down = false;
            float x = 0.0F;
            float y = 0.0F;
            float pressure = 0.0F;
            const bool read = SDL_GetGamepadTouchpadFinger(
                impl_->gamepad,
                static_cast<int>(touchpad_index),
                static_cast<int>(finger_index),
                &down,
                &x,
                &y,
                &pressure);

            if (read && is_finite_touch_sample(x, y, pressure)) {
                finger.valid = true;
                finger.down = down;
                finger.x = x;
                finger.y = y;
                finger.pressure = pressure;
            }
            touchpad.fingers[finger_index] = finger;
        }
    }

    sample.gyro.available = impl_->capabilities.gyro.present;
    sample.gyro.enabled = impl_->capabilities.gyro.enabled;
    sample.gyro.sample_rate_hz = impl_->capabilities.gyro.sample_rate_hz;
    if (sample.gyro.available && sample.gyro.enabled) {
        std::array<float, 3> values{};
        if (SDL_GetGamepadSensorData(
                impl_->gamepad, SDL_SENSOR_GYRO, values.data(),
                static_cast<int>(values.size())) &&
            std::isfinite(values[0]) &&
            std::isfinite(values[1]) &&
            std::isfinite(values[2])) {
            sample.gyro.valid = true;
            sample.gyro.values = values;
        }
    }

    sample.accelerometer.available = impl_->capabilities.accelerometer.present;
    sample.accelerometer.enabled = impl_->capabilities.accelerometer.enabled;
    sample.accelerometer.sample_rate_hz =
        impl_->capabilities.accelerometer.sample_rate_hz;
    if (sample.accelerometer.available && sample.accelerometer.enabled) {
        std::array<float, 3> values{};
        if (SDL_GetGamepadSensorData(
                impl_->gamepad, SDL_SENSOR_ACCEL, values.data(),
                static_cast<int>(values.size())) &&
            std::isfinite(values[0]) &&
            std::isfinite(values[1]) &&
            std::isfinite(values[2])) {
            sample.accelerometer.valid = true;
            sample.accelerometer.values = values;
        }
    }

    output = std::move(sample);
    return true;
}

const DeviceInfo* Sdl3Backend::current_device() const noexcept
{
    return device_open() ? &impl_->device : nullptr;
}

const BackendCapabilities& Sdl3Backend::capabilities() const noexcept
{
    return impl_->capabilities;
}

} // namespace scvi::input
