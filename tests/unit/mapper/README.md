# Mapper unit tests

Planned test group. No Mapper production API exists yet.

When the Mapper is implemented, add tests for D-pad sectors, hysteresis, touchpad deltas, gyro filtering/calibration, paddle edge semantics, profile changes and reset behavior. Keep the tests deterministic and independent of SDL, VISE and GTA VI.

Add executable test sources to `SCVI_TEST_SOURCES` in `tests/CMakeLists.txt` in the same change as the Mapper implementation.
