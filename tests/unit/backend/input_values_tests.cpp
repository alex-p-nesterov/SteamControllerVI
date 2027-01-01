#include "backend/input_values.hpp"
#include "test_support/test_framework.hpp"

#include <cmath>
#include <cstdint>
#include <limits>

namespace {

SCVI_TEST_CASE(test_stick_axis_normalization)
{
    SCVI_CHECK_NEAR(scvi::input::normalize_stick_axis(
                        std::numeric_limits<std::int16_t>::min()),
                    -1.0, 0.000001);
    SCVI_CHECK_NEAR(scvi::input::normalize_stick_axis(0), 0.0, 0.000001);
    SCVI_CHECK_NEAR(scvi::input::normalize_stick_axis(
                        std::numeric_limits<std::int16_t>::max()),
                    1.0, 0.000001);

    const float negative_mid = scvi::input::normalize_stick_axis(-16384);
    const float positive_mid = scvi::input::normalize_stick_axis(16384);
    SCVI_CHECK(negative_mid < 0.0F);
    SCVI_CHECK(positive_mid > 0.0F);
    SCVI_CHECK(negative_mid >= -1.0F && negative_mid <= 0.0F);
    SCVI_CHECK(positive_mid >= 0.0F && positive_mid <= 1.0F);
}

SCVI_TEST_CASE(test_trigger_axis_normalization)
{
    SCVI_CHECK_NEAR(scvi::input::normalize_trigger_axis(0), 0.0, 0.000001);
    SCVI_CHECK_NEAR(scvi::input::normalize_trigger_axis(16384), 16384.0 / 32767.0, 0.000001);
    SCVI_CHECK_NEAR(scvi::input::normalize_trigger_axis(32767), 1.0, 0.000001);
    SCVI_CHECK_NEAR(scvi::input::normalize_trigger_axis(-32768), 0.0, 0.000001);
}

SCVI_TEST_CASE(test_touch_sample_finite_validation)
{
    SCVI_CHECK(scvi::input::is_finite_touch_sample(0.0F, 0.0F, 0.0F));
    SCVI_CHECK(scvi::input::is_finite_touch_sample(1.0F, 1.0F, 1.0F));
    SCVI_CHECK(!scvi::input::is_finite_touch_sample(
        std::numeric_limits<float>::quiet_NaN(), 0.5F, 0.2F));
    SCVI_CHECK(!scvi::input::is_finite_touch_sample(
        0.5F, std::numeric_limits<float>::infinity(), 0.2F));
}

} // namespace
