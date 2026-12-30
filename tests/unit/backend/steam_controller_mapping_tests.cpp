#include "backend/steam_controller_mapping.hpp"
#include "test_support/test_framework.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

constexpr std::size_t index(scvi::input::Button button)
{
    return static_cast<std::size_t>(button);
}

void set_button(
    std::array<scvi::input::ButtonSample, scvi::input::kButtonCount>& buttons,
    scvi::input::Button button,
    bool pressed)
{
    buttons[index(button)] = {true, pressed};
}

SCVI_TEST_CASE(test_steam_triton_device_identification)
{
    using scvi::input::DeviceFamily;
    using scvi::input::identify_device_family;

    SCVI_CHECK(identify_device_family(0x28DE, 0x1302) == DeviceFamily::SteamTriton);
    SCVI_CHECK(identify_device_family(0x28DE, 0x1303) == DeviceFamily::SteamTriton);
    SCVI_CHECK(identify_device_family(0x28DE, 0x1304) == DeviceFamily::SteamTriton);
    SCVI_CHECK(identify_device_family(0x28DE, 0x1305) == DeviceFamily::SteamTriton);

    SCVI_CHECK(identify_device_family(0x28DE, 0x1102) == DeviceFamily::Generic);
    SCVI_CHECK(identify_device_family(0x28DE, 0x1205) == DeviceFamily::Generic);
    SCVI_CHECK(identify_device_family(0x045E, 0x1302) == DeviceFamily::Generic);
}

SCVI_TEST_CASE(test_steam_triton_auxiliary_button_decoding)
{
    using namespace scvi::input;

    std::array<ButtonSample, kButtonCount> mapped{};
    set_button(mapped, Button::Misc1, true);      // QAM
    set_button(mapped, Button::Touchpad, true);   // left touchpad click
    set_button(mapped, Button::Misc2, false);     // right touchpad click
    set_button(mapped, Button::Misc3, true);      // left stick touch
    set_button(mapped, Button::Misc4, false);     // right stick touch
    set_button(mapped, Button::Misc5, true);      // left grip touch
    set_button(mapped, Button::Misc6, false);     // right grip touch

    const SteamControllerSample decoded =
        decode_steam_controller_inputs(DeviceFamily::SteamTriton, mapped);

    SCVI_CHECK(decoded.recognized);
    SCVI_CHECK(decoded.qam.supported && decoded.qam.pressed);
    SCVI_CHECK(decoded.left_touchpad_click.supported &&
               decoded.left_touchpad_click.pressed);
    SCVI_CHECK(decoded.right_touchpad_click.supported &&
               !decoded.right_touchpad_click.pressed);
    SCVI_CHECK(decoded.left_stick_touch.supported &&
               decoded.left_stick_touch.pressed);
    SCVI_CHECK(decoded.right_stick_touch.supported &&
               !decoded.right_stick_touch.pressed);
    SCVI_CHECK(decoded.left_grip_touch.supported &&
               decoded.left_grip_touch.pressed);
    SCVI_CHECK(decoded.right_grip_touch.supported &&
               !decoded.right_grip_touch.pressed);
}

SCVI_TEST_CASE(test_steam_triton_alias_buttons_are_suppressed)
{
    using namespace scvi::input;

    std::array<ButtonSample, kButtonCount> buttons{};
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        buttons[i] = {true, true};
    }

    suppress_steam_controller_button_aliases(DeviceFamily::SteamTriton, buttons);

    SCVI_CHECK(buttons[index(Button::South)].supported);
    SCVI_CHECK(buttons[index(Button::LeftPaddleUpper)].supported);
    SCVI_CHECK(!buttons[index(Button::Misc1)].supported);
    SCVI_CHECK(!buttons[index(Button::Touchpad)].supported);
    SCVI_CHECK(!buttons[index(Button::Misc2)].supported);
    SCVI_CHECK(!buttons[index(Button::Misc3)].supported);
    SCVI_CHECK(!buttons[index(Button::Misc4)].supported);
    SCVI_CHECK(!buttons[index(Button::Misc5)].supported);
    SCVI_CHECK(!buttons[index(Button::Misc6)].supported);
}

SCVI_TEST_CASE(test_generic_gamepad_mapping_is_not_rewritten)
{
    using namespace scvi::input;

    std::array<ButtonSample, kButtonCount> buttons{};
    set_button(buttons, Button::Misc3, true);
    const SteamControllerSample decoded =
        decode_steam_controller_inputs(DeviceFamily::Generic, buttons);

    SCVI_CHECK(!decoded.recognized);
    SCVI_CHECK(!decoded.left_stick_touch.supported);

    suppress_steam_controller_button_aliases(DeviceFamily::Generic, buttons);
    SCVI_CHECK(buttons[index(Button::Misc3)].supported);
    SCVI_CHECK(buttons[index(Button::Misc3)].pressed);
}

} // namespace
