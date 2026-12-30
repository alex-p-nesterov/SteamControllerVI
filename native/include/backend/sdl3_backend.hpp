#pragma once

#include "backend/controller_state.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace scvi::input {

// Owns one SDL_GAMEPAD subsystem reference and at most one opened gamepad.
// Calls on a single instance must be serialized by its owner. No SDL types
// cross this interface, so the mapper and unit tests remain SDL-independent.
class Sdl3Backend final {
public:
    Sdl3Backend();
    ~Sdl3Backend();

    Sdl3Backend(const Sdl3Backend&) = delete;
    Sdl3Backend& operator=(const Sdl3Backend&) = delete;
    Sdl3Backend(Sdl3Backend&&) = delete;
    Sdl3Backend& operator=(Sdl3Backend&&) = delete;

    [[nodiscard]] bool initialize(std::string& error);
    void shutdown() noexcept;

    [[nodiscard]] bool initialized() const noexcept;
    [[nodiscard]] bool device_open() const noexcept;

    [[nodiscard]] std::vector<DeviceInfo> enumerate_devices(std::string* error = nullptr) const;
    [[nodiscard]] bool open_device(std::uint32_t instance_id, std::string& error);
    void close_device() noexcept;

    // Reads the current device state. If SDL gamepad events are disabled,
    // the backend calls SDL_UpdateGamepads(); otherwise the caller must pump
    // SDL events on the main thread before calling update(). On disconnect,
    // output is cleared, the handle is closed, and false is returned.
    [[nodiscard]] bool update(ControllerSample& output, std::string& error);

    [[nodiscard]] const DeviceInfo* current_device() const noexcept;
    [[nodiscard]] const BackendCapabilities& capabilities() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace scvi::input
