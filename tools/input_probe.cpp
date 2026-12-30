#include "backend/controller_state.hpp"
#include "backend/sdl3_backend.hpp"
#include "backend/steam_controller_mapping.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

volatile std::sig_atomic_t g_running = 1;

void handle_signal(int)
{
    g_running = 0;
}

struct Options {
    bool list_only{false};
    bool watch_reconnect{false};
    bool event_log{false};
    bool self_test_events{false};
    std::optional<std::size_t> device_index;
    std::uint32_t duration_seconds{0};
};

void print_usage()
{
    std::cout
        << "SteamControllerVI SDL3 input probe\n\n"
        << "Usage:\n"
        << "  scvi_input_probe --list\n"
        << "  scvi_input_probe --self-test-events\n"
        << "  scvi_input_probe [--event-log] [--device-index N] [--duration-seconds N]\n"
        << "  scvi_input_probe --watch [--event-log] [--device-index N] [--duration-seconds N]\n\n"
        << "Without --duration-seconds, polling continues until Ctrl+C.\n"
        << "--event-log records every SDL gamepad button DOWN/UP event.\n"
        << "--self-test-events tests the SDL event queue without hardware.\n"
        << "--watch reopens the initially selected device after reconnect.\n";
}

bool parse_unsigned(std::string_view text, std::uint32_t& value)
{
    if (text.empty()) {
        return false;
    }

    std::uint32_t parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        return false;
    }

    value = parsed;
    return true;
}

bool parse_options(int argc, char** argv, Options& options)
{
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument(argv[index]);

        if (argument == "--help" || argument == "-h") {
            print_usage();
            return false;
        }
        if (argument == "--list") {
            options.list_only = true;
            continue;
        }
        if (argument == "--watch") {
            options.watch_reconnect = true;
            continue;
        }
        if (argument == "--event-log") {
            options.event_log = true;
            continue;
        }
        if (argument == "--self-test-events") {
            options.self_test_events = true;
            continue;
        }
        if (argument == "--device-index" || argument == "--duration-seconds") {
            if (index + 1 >= argc) {
                std::cerr << "Missing value for " << argument << ".\n";
                return false;
            }

            std::uint32_t value = 0;
            if (!parse_unsigned(argv[++index], value)) {
                std::cerr << "Invalid non-negative integer for " << argument << ".\n";
                return false;
            }

            if (argument == "--device-index") {
                options.device_index = static_cast<std::size_t>(value);
            } else {
                options.duration_seconds = value;
            }
            continue;
        }

        std::cerr << "Unknown argument: " << argument << '\n';
        return false;
    }

    if (options.list_only && (options.event_log || options.self_test_events)) {
        std::cerr << "--list cannot be combined with event logging options.\n";
        return false;
    }
    if (options.self_test_events &&
        (options.event_log || options.watch_reconnect || options.device_index.has_value() ||
         options.duration_seconds > 0)) {
        std::cerr << "--self-test-events cannot be combined with device options.\n";
        return false;
    }

    return true;
}

constexpr std::array<std::string_view, scvi::input::kButtonCount> kButtonNames{{
    "A", "B", "X", "Y", "Back", "Guide", "Start", "L3", "R3",
    "LB", "RB", "DPadUp", "DPadDown", "DPadLeft", "DPadRight", "Misc1",
    "LeftPaddleUpper", "LeftPaddleLower", "RightPaddleUpper", "RightPaddleLower",
    "TouchpadClick", "Misc2", "Misc3", "Misc4", "Misc5", "Misc6"
}};

constexpr std::array<std::string_view, scvi::input::kAxisCount> kAxisNames{{
    "LeftX", "LeftY", "RightX", "RightY", "LeftTrigger", "RightTrigger"
}};

void print_devices(const std::vector<scvi::input::DeviceInfo>& devices)
{
    if (devices.empty()) {
        std::cout << "No SDL gamepads detected.\n";
        return;
    }

    std::cout << "Detected " << devices.size() << " SDL gamepad(s):\n";
    for (std::size_t index = 0; index < devices.size(); ++index) {
        const auto& device = devices[index];
        std::cout << "  [" << index << "] "
                  << (device.name.empty() ? "(unnamed device)" : device.name)
                  << " | instance=" << device.instance_id
                  << " | GUID=" << (device.guid.empty() ? "unknown" : device.guid)
                  << " | VID:PID=" << std::hex << std::setfill('0')
                  << std::setw(4) << device.vendor_id << ':'
                  << std::setw(4) << device.product_id << std::dec
                  << " | type=" << (device.type.empty() ? "unknown" : device.type)
                  << " | family=" << scvi::input::device_family_name(device.family)
                  << '\n';
        if (!device.path.empty()) {
            std::cout << "      path: " << device.path << '\n';
        }
        if (!device.serial.empty()) {
            std::cout << "      serial: " << device.serial << '\n';
        }
        if (!device.mapping.empty()) {
            std::cout << "      mapping: " << device.mapping << '\n';
        }
    }
}

void print_capabilities(
    const scvi::input::BackendCapabilities& capabilities,
    const scvi::input::DeviceInfo& device)
{
    std::cout << "\nOpened device: " << device.name << '\n'
              << "Identity: " << device.vendor_id << ':' << device.product_id
              << " | product version=" << device.product_version
              << " | firmware version=" << device.firmware_version
              << " | family=" << scvi::input::device_family_name(device.family)
              << " | GUID=" << device.guid << '\n';
    if (!device.serial.empty()) {
        std::cout << "Serial: " << device.serial << '\n';
    }
    std::cout << "Axes:";
    for (std::size_t index = 0; index < capabilities.axes.size(); ++index) {
        if (capabilities.axes[index]) {
            std::cout << ' ' << kAxisNames[index];
        }
    }

    std::cout << "\nButtons:";
    for (std::size_t index = 0; index < capabilities.buttons.size(); ++index) {
        if (capabilities.buttons[index]) {
            std::cout << ' ' << kButtonNames[index];
        }
    }

    std::cout << "\nTouchpads: " << capabilities.touchpad_count;
    for (std::size_t index = 0; index < capabilities.touchpad_count; ++index) {
        std::cout << " [pad " << index << ": "
                  << static_cast<unsigned>(capabilities.touchpad_finger_slots[index])
                  << " finger slot(s)]";
    }

    std::cout << "\nGyroscope: " << (capabilities.gyro.present ? "present" : "unavailable")
              << (capabilities.gyro.enabled ? ", enabled" : ", disabled")
              << " | sample rate=" << capabilities.gyro.sample_rate_hz << " Hz\n"
              << "Accelerometer: "
              << (capabilities.accelerometer.present ? "present" : "unavailable")
              << (capabilities.accelerometer.enabled ? ", enabled" : ", disabled")
              << " | sample rate=" << capabilities.accelerometer.sample_rate_hz << " Hz\n"
              << "Standard rumble: " << (capabilities.standard_rumble ? "yes" : "no")
              << " | trigger rumble: " << (capabilities.trigger_rumble ? "yes" : "no")
              << '\n';

    if (capabilities.steam_controller.recognized) {
        const auto yes_no = [](bool supported) {
            return supported ? "yes" : "no";
        };
        const auto& steam = capabilities.steam_controller;
        std::cout << "Steam Controller mapped controls:"
                  << "\n  QAM: " << yes_no(steam.qam)
                  << " | left touchpad click: " << yes_no(steam.left_touchpad_click)
                  << " | right touchpad click: " << yes_no(steam.right_touchpad_click)
                  << "\n  Left stick touch: " << yes_no(steam.left_stick_touch)
                  << " | right stick touch: " << yes_no(steam.right_stick_touch)
                  << "\n  Left Grip Sense: " << yes_no(steam.left_grip_touch)
                  << " | right Grip Sense: " << yes_no(steam.right_grip_touch)
                  << '\n';
    }
}

bool matches_reconnect_target(
    const scvi::input::DeviceInfo& candidate,
    const scvi::input::DeviceInfo& target)
{
    if (candidate.vendor_id != target.vendor_id ||
        candidate.product_id != target.product_id ||
        candidate.family != target.family) {
        return false;
    }

    // Do not guess when SDL did not provide a stable GUID.
    return !target.guid.empty() && candidate.guid == target.guid;
}

void print_sample(const scvi::input::ControllerSample& sample)
{
    std::cout << std::fixed << std::setprecision(2)
              << "\nInput sample @" << sample.timestamp_ns << " ns\n"
              << "  Buttons down:";
    bool any_button = false;
    for (std::size_t index = 0; index < sample.buttons.size(); ++index) {
        if (sample.buttons[index].supported && sample.buttons[index].pressed) {
            std::cout << ' ' << kButtonNames[index];
            any_button = true;
        }
    }
    if (!any_button) {
        std::cout << " none";
    }

    if (sample.steam_controller.recognized) {
        const auto state = [](const scvi::input::DigitalInputSample& input) {
            if (!input.supported) {
                return "unsupported";
            }
            return input.pressed ? "down" : "up";
        };
        const auto& steam = sample.steam_controller;
        std::cout << "\n  Steam controls:"
                  << " QAM=" << state(steam.qam)
                  << " LeftTouchpadClick=" << state(steam.left_touchpad_click)
                  << " RightTouchpadClick=" << state(steam.right_touchpad_click)
                  << "\n    LeftStickTouch=" << state(steam.left_stick_touch)
                  << " RightStickTouch=" << state(steam.right_stick_touch)
                  << "\n    LeftGripTouch=" << state(steam.left_grip_touch)
                  << " RightGripTouch=" << state(steam.right_grip_touch);
    }

    std::cout << "\n  Axes:";
    for (std::size_t index = 0; index < sample.axes.size(); ++index) {
        if (sample.axes[index].supported) {
            std::cout << ' ' << kAxisNames[index] << '=' << sample.axes[index].value;
        }
    }

    for (std::size_t pad_index = 0; pad_index < sample.touchpads.size(); ++pad_index) {
        const auto& pad = sample.touchpads[pad_index];
        if (!pad.supported) {
            continue;
        }

        std::cout << "\n  Touchpad " << pad_index << ':';
        bool any_finger = false;
        for (std::size_t finger_index = 0; finger_index < pad.fingers.size(); ++finger_index) {
            const auto& finger = pad.fingers[finger_index];
            if (finger.valid && finger.down) {
                std::cout << " finger" << finger_index
                          << "=(" << finger.x << ',' << finger.y
                          << ", pressure=" << finger.pressure << ')';
                any_finger = true;
            }
        }
        if (!any_finger) {
            std::cout << " no touch";
        }
    }

    if (sample.gyro.available) {
        std::cout << "\n  Gyro:";
        if (sample.gyro.valid) {
            std::cout << " (" << sample.gyro.values[0] << ", "
                      << sample.gyro.values[1] << ", "
                      << sample.gyro.values[2] << ") rad/s";
        } else {
            std::cout << " no valid sample";
        }
    }

    if (sample.accelerometer.available) {
        std::cout << "\n  Accelerometer:";
        if (sample.accelerometer.valid) {
            std::cout << " (" << sample.accelerometer.values[0] << ", "
                      << sample.accelerometer.values[1] << ", "
                      << sample.accelerometer.values[2] << ") m/s^2";
        } else {
            std::cout << " no valid sample";
        }
    }

    std::cout << '\n';
}

constexpr std::array<SDL_GamepadButton, 4> kPaddleButtons{{
    SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,
    SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,
    SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,
    SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2
}};

constexpr std::array<std::string_view, 4> kPaddleNames{{
    "LeftPaddleUpper",
    "LeftPaddleLower",
    "RightPaddleUpper",
    "RightPaddleLower"
}};

struct PaddleEventTransition {
    SDL_GamepadButton button;
    bool down;
};

struct PaddleEventCounts {
    std::array<std::uint32_t, kPaddleButtons.size()> down{};
    std::array<std::uint32_t, kPaddleButtons.size()> up{};
    std::vector<PaddleEventTransition> sequence;
};

const char* gamepad_button_name(SDL_GamepadButton button) noexcept
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1:
        return "LeftPaddleUpper";
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2:
        return "LeftPaddleLower";
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1:
        return "RightPaddleUpper";
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2:
        return "RightPaddleLower";
    default:
        if (const char* name = SDL_GetGamepadStringForButton(button)) {
            return name;
        }
        return "Unknown";
    }
}

std::optional<std::size_t> paddle_index(SDL_GamepadButton button) noexcept
{
    for (std::size_t index = 0; index < kPaddleButtons.size(); ++index) {
        if (kPaddleButtons[index] == button) {
            return index;
        }
    }
    return std::nullopt;
}

void drain_gamepad_button_events(
    SDL_JoystickID selected_instance_id,
    PaddleEventCounts& counts)
{
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
            event.type != SDL_EVENT_GAMEPAD_BUTTON_UP) {
            continue;
        }

        const SDL_GamepadButtonEvent& button_event = event.gbutton;
        if (button_event.which != selected_instance_id) {
            continue;
        }

        const auto button = static_cast<SDL_GamepadButton>(button_event.button);
        const bool down = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        std::cout << "Button event @" << button_event.timestamp << " ns"
                  << " | instance=" << button_event.which
                  << " | " << gamepad_button_name(button)
                  << " | " << (down ? "DOWN" : "UP") << '\n';

        if (const auto index = paddle_index(button)) {
            counts.sequence.push_back({button, down});
            if (down) {
                ++counts.down[*index];
            } else {
                ++counts.up[*index];
            }
        }
    }
}

void print_paddle_event_totals(const PaddleEventCounts& counts)
{
    std::cout << "\nPaddle event totals:\n";
    for (std::size_t index = 0; index < kPaddleButtons.size(); ++index) {
        std::cout << "  " << kPaddleNames[index]
                  << ": DOWN=" << counts.down[index]
                  << " UP=" << counts.up[index] << '\n';
    }
}

int run_event_log_self_test()
{
    SDL_SetGamepadEventsEnabled(true);
    if (!SDL_GamepadEventsEnabled() ||
        !SDL_EventEnabled(SDL_EVENT_GAMEPAD_BUTTON_DOWN) ||
        !SDL_EventEnabled(SDL_EVENT_GAMEPAD_BUTTON_UP)) {
        std::cerr << "SDL gamepad button events could not be enabled.\n";
        return 1;
    }

    // Drain events left by SDL initialization before injecting test events.
    SDL_Event discarded{};
    while (SDL_PollEvent(&discarded)) {
    }

    constexpr SDL_JoystickID test_instance_id = 0x53435649U;
    for (const SDL_GamepadButton button : kPaddleButtons) {
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.type = down
                ? SDL_EVENT_GAMEPAD_BUTTON_DOWN
                : SDL_EVENT_GAMEPAD_BUTTON_UP;
            event.gbutton.timestamp = SDL_GetTicksNS();
            event.gbutton.which = test_instance_id;
            event.gbutton.button = static_cast<Uint8>(button);
            event.gbutton.down = down;
            if (!SDL_PushEvent(&event)) {
                std::cerr << "Could not enqueue synthetic gamepad event: "
                          << SDL_GetError() << '\n';
                return 1;
            }
        }
    }

    PaddleEventCounts counts{};
    drain_gamepad_button_events(test_instance_id, counts);
    print_paddle_event_totals(counts);

    for (std::size_t index = 0; index < kPaddleButtons.size(); ++index) {
        if (counts.down[index] != 1 || counts.up[index] != 1) {
            std::cerr << "SDL event queue self-test failed for "
                      << kPaddleNames[index] << ".\n";
            return 1;
        }
    }

    if (counts.sequence.size() != kPaddleButtons.size() * 2) {
        std::cerr << "SDL event queue self-test received an unexpected number "
                  << "of paddle transitions.\n";
        return 1;
    }
    for (std::size_t index = 0; index < counts.sequence.size(); ++index) {
        const SDL_GamepadButton expected_button = kPaddleButtons[index / 2];
        const bool expected_down = index % 2 == 0;
        if (counts.sequence[index].button != expected_button ||
            counts.sequence[index].down != expected_down) {
            std::cerr << "SDL event queue self-test received paddle transitions "
                      << "in an unexpected order.\n";
            return 1;
        }
    }

    std::cout << "SDL gamepad event queue self-test passed.\n";
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 &&
        (std::string_view(argv[1]) == "--help" || std::string_view(argv[1]) == "-h")) {
        print_usage();
        return 0;
    }

    Options options{};
    if (!parse_options(argc, argv, options)) {
        return 2;
    }

    const int linked_sdl_version = SDL_GetVersion();
    std::cout << "SDL headers: "
              << SDL_MAJOR_VERSION << '.' << SDL_MINOR_VERSION << '.' << SDL_MICRO_VERSION
              << " | linked library: "
              << SDL_VERSIONNUM_MAJOR(linked_sdl_version) << '.'
              << SDL_VERSIONNUM_MINOR(linked_sdl_version) << '.'
              << SDL_VERSIONNUM_MICRO(linked_sdl_version) << "\n";

    scvi::input::Sdl3Backend backend;
    std::string error;
    if (!backend.initialize(error)) {
        std::cerr << "SDL initialization failed: " << error << '\n';
        return 1;
    }

    if (options.self_test_events) {
        const int result = run_event_log_self_test();
        backend.shutdown();
        return result;
    }

    const auto devices = backend.enumerate_devices(&error);
    if (!error.empty()) {
        std::cerr << "Device enumeration failed: " << error << '\n';
        return 1;
    }

    print_devices(devices);
    if (options.list_only) {
        return 0;
    }
    if (devices.empty()) {
        std::cerr << "Connect a controller and run the probe again.\n";
        return 3;
    }

    std::size_t selected_index = 0;
    if (options.device_index.has_value()) {
        selected_index = *options.device_index;
    } else if (devices.size() > 1) {
        std::cout << "Select a device index: ";
        if (!(std::cin >> selected_index)) {
            std::cerr << "Invalid device selection.\n";
            return 2;
        }
    }

    if (selected_index >= devices.size()) {
        std::cerr << "Device index is out of range.\n";
        return 2;
    }

    const scvi::input::DeviceInfo reconnect_target = devices[selected_index];

    if (!backend.open_device(reconnect_target.instance_id, error)) {
        std::cerr << "Could not open selected gamepad: " << error << '\n';
        return 1;
    }

    const auto* device = backend.current_device();
    if (device == nullptr) {
        std::cerr << "Backend opened no device.\n";
        return 1;
    }
    print_capabilities(backend.capabilities(), *device);

    SDL_JoystickID active_instance_id =
        static_cast<SDL_JoystickID>(reconnect_target.instance_id);
    PaddleEventCounts paddle_event_counts{};
    if (options.event_log) {
        SDL_SetGamepadEventsEnabled(true);
        if (!SDL_GamepadEventsEnabled()) {
            std::cerr << "Could not enable SDL gamepad events.\n";
            backend.close_device();
            backend.shutdown();
            return 1;
        }
        std::cout << "\nButton event logging enabled. "
                  << "Each SDL button DOWN/UP transition is recorded.\n";
    }

    std::signal(SIGINT, handle_signal);
    const auto start = std::chrono::steady_clock::now();
    auto last_print = start - std::chrono::seconds(1);
    auto last_scan = start - std::chrono::seconds(1);
    bool waiting_message_printed = false;

    std::cout << "\nPolling input. Press Ctrl+C to stop.\n";
    if (options.watch_reconnect) {
        std::cout << "Reconnect watch target: VID:PID="
                  << std::hex << std::setfill('0')
                  << std::setw(4) << reconnect_target.vendor_id << ':'
                  << std::setw(4) << reconnect_target.product_id << std::dec
                  << " | GUID=" << reconnect_target.guid << '\n'
                  << "Watch mode reopens only one unambiguous matching device.\n";
    }

    while (g_running != 0) {
        const auto now = std::chrono::steady_clock::now();

        if (options.event_log) {
            drain_gamepad_button_events(active_instance_id, paddle_event_counts);
        }

        if (options.duration_seconds > 0 &&
            now - start >= std::chrono::seconds(options.duration_seconds)) {
            break;
        }

        if (backend.device_open()) {
            scvi::input::ControllerSample sample{};
            if (!backend.update(sample, error)) {
                std::cerr << "Input polling stopped: " << error << '\n';
                active_instance_id = 0;
                if (!options.watch_reconnect) {
                    break;
                }
                last_scan = now - std::chrono::seconds(1);
            } else if (now - last_print >= std::chrono::milliseconds(250)) {
                print_sample(sample);
                last_print = now;
            }
        }

        if (!backend.device_open()) {
            if (!options.watch_reconnect) {
                break;
            }

            if (now - last_scan >= std::chrono::milliseconds(500)) {
                last_scan = now;
                std::string enumeration_error;
                const auto current_devices = backend.enumerate_devices(&enumeration_error);
                if (!enumeration_error.empty()) {
                    std::cerr << "Device enumeration failed: "
                              << enumeration_error << '\n';
                } else {
                    std::size_t match_count = 0;
                    std::uint32_t matching_instance_id = 0;
                    for (const auto& candidate : current_devices) {
                        if (matches_reconnect_target(candidate, reconnect_target)) {
                            ++match_count;
                            matching_instance_id = candidate.instance_id;
                        }
                    }

                    if (match_count == 1) {
                        if (backend.open_device(matching_instance_id, error)) {
                            const auto* reconnected_device = backend.current_device();
                            if (reconnected_device != nullptr) {
                                active_instance_id =
                                    static_cast<SDL_JoystickID>(reconnected_device->instance_id);
                                std::cout << "\nReconnected device: "
                                          << reconnected_device->name
                                          << " | instance="
                                          << reconnected_device->instance_id << '\n';
                                print_capabilities(backend.capabilities(), *reconnected_device);
                            }
                            waiting_message_printed = false;
                            last_print = now - std::chrono::seconds(1);
                        } else {
                            std::cerr << "Could not reopen matching device: "
                                      << error << '\n';
                        }
                    } else if (match_count > 1) {
                        if (!waiting_message_printed) {
                            std::cerr << "Multiple devices match the reconnect identity. "
                                      << "Refusing ambiguous auto-selection.\n";
                            waiting_message_printed = true;
                        }
                    } else if (!waiting_message_printed) {
                        std::cout << "Waiting for the selected controller to reconnect...\n";
                        waiting_message_printed = true;
                    }
                }
            }
        }

        std::this_thread::sleep_for(
            options.event_log ? std::chrono::milliseconds(1)
                              : std::chrono::milliseconds(8));
    }

    if (options.event_log) {
        print_paddle_event_totals(paddle_event_counts);
    }

    backend.close_device();
    backend.shutdown();
    std::cout << "Probe stopped.\n";
    return 0;
}
