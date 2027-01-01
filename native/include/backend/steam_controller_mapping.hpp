#pragma once

#include "backend/controller_state.hpp"

#include <array>
#include <cstdint>

namespace scvi::input {

// Identifies only the Steam Triton generation and its supported receiver IDs.
// Unknown Valve products remain Generic until their mapping is verified.
[[nodiscard]] DeviceFamily identify_device_family(
    std::uint16_t vendor_id,
    std::uint16_t product_id) noexcept;

[[nodiscard]] const char* device_family_name(DeviceFamily family) noexcept;

// Converts SDL 3.4.22's Steam Triton mapped Misc/Touchpad buttons into named
// controls. The input array must contain the raw mapped button states before
// generic aliases are suppressed.
[[nodiscard]] SteamControllerSample decode_steam_controller_inputs(
    DeviceFamily family,
    const std::array<ButtonSample, kButtonCount>& mapped_buttons) noexcept;

// Prevents Steam Triton auxiliary controls from leaking into generic button
// bindings after they have been promoted to typed fields.
void suppress_steam_controller_button_aliases(
    DeviceFamily family,
    std::array<ButtonSample, kButtonCount>& buttons) noexcept;

} // namespace scvi::input
