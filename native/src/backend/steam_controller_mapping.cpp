#include "backend/steam_controller_mapping.hpp"

namespace scvi::input {
namespace {

constexpr std::uint16_t kValveVendorId = 0x28DE;
constexpr std::size_t button_index(Button button) noexcept
{
    return static_cast<std::size_t>(button);
}

DigitalInputSample as_digital_input(const ButtonSample& button) noexcept
{
    return {button.supported, button.pressed};
}

} // namespace

DeviceFamily identify_device_family(
    std::uint16_t vendor_id,
    std::uint16_t product_id) noexcept
{
    if (vendor_id != kValveVendorId) {
        return DeviceFamily::Generic;
    }

    // SDL 3.4.22 controller_list.h classifies 1302/1303 as the Triton wired
    // and BLE devices, and 1304/1305 as the Proteus/Nereid receiver interfaces.
    switch (product_id) {
    case 0x1302:
    case 0x1303:
    case 0x1304:
    case 0x1305:
        return DeviceFamily::SteamTriton;
    default:
        return DeviceFamily::Generic;
    }
}

const char* device_family_name(DeviceFamily family) noexcept
{
    switch (family) {
    case DeviceFamily::SteamTriton:
        return "Steam Controller Triton";
    case DeviceFamily::Generic:
    default:
        return "Generic SDL Gamepad";
    }
}

SteamControllerSample decode_steam_controller_inputs(
    DeviceFamily family,
    const std::array<ButtonSample, kButtonCount>& mapped_buttons) noexcept
{
    SteamControllerSample sample{};
    if (family != DeviceFamily::SteamTriton) {
        return sample;
    }

    sample.recognized = true;
    sample.qam = as_digital_input(mapped_buttons[button_index(Button::Misc1)]);
    sample.left_touchpad_click =
        as_digital_input(mapped_buttons[button_index(Button::Touchpad)]);
    sample.right_touchpad_click =
        as_digital_input(mapped_buttons[button_index(Button::Misc2)]);
    sample.left_stick_touch =
        as_digital_input(mapped_buttons[button_index(Button::Misc3)]);
    sample.right_stick_touch =
        as_digital_input(mapped_buttons[button_index(Button::Misc4)]);
    sample.left_grip_touch =
        as_digital_input(mapped_buttons[button_index(Button::Misc5)]);
    sample.right_grip_touch =
        as_digital_input(mapped_buttons[button_index(Button::Misc6)]);
    return sample;
}

void suppress_steam_controller_button_aliases(
    DeviceFamily family,
    std::array<ButtonSample, kButtonCount>& buttons) noexcept
{
    if (family != DeviceFamily::SteamTriton) {
        return;
    }

    constexpr std::array<Button, 7> aliases{{
        Button::Misc1,
        Button::Touchpad,
        Button::Misc2,
        Button::Misc3,
        Button::Misc4,
        Button::Misc5,
        Button::Misc6
    }};

    for (const Button button : aliases) {
        buttons[button_index(button)] = {};
    }
}

} // namespace scvi::input
