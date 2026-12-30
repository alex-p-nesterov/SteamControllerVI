#include "backend/input_values.hpp"

#include <algorithm>
#include <cmath>

namespace scvi::input {

float normalize_stick_axis(std::int16_t value) noexcept
{
    if (value < 0) {
        return static_cast<float>(value) / 32768.0F;
    }
    return static_cast<float>(value) / 32767.0F;
}

float normalize_trigger_axis(std::int16_t value) noexcept
{
    const auto non_negative = std::max<std::int32_t>(0, value);
    return static_cast<float>(non_negative) / 32767.0F;
}

bool is_finite_touch_sample(float x, float y, float pressure) noexcept
{
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(pressure);
}

} // namespace scvi::input
