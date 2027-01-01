#pragma once

#include <cstdint>

namespace scvi::input {

// Converts SDL's signed thumbstick range [-32768, 32767] to [-1.0, 1.0].
[[nodiscard]] float normalize_stick_axis(std::int16_t value) noexcept;

// Converts SDL's trigger range [0, 32767] to [0.0, 1.0].
[[nodiscard]] float normalize_trigger_axis(std::int16_t value) noexcept;

// Touchpad coordinates and pressure are passed through only when all values
// are finite. The caller retains the original values and decides how to map
// out-of-range samples.
[[nodiscard]] bool is_finite_touch_sample(
    float x,
    float y,
    float pressure) noexcept;

} // namespace scvi::input
