#include "controller_config.hpp"

#include <cassert>

int main()
{
    const scvi::ControllerConfig config{};

    assert(config.left_pad == scvi::TouchpadMode::DPad);
    assert(config.right_pad == scvi::TouchpadMode::Mouse);
    assert(config.gyro_activation == scvi::GyroActivation::WhileAiming);
    assert(config.rear_left_enabled);
    assert(config.rear_right_enabled);
    assert(config.haptics_enabled);

    return 0;
}
