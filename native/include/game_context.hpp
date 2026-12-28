#pragma once

#include <optional>

namespace scvi {

enum class GameMode {
    Unknown,
    Menu,
    WeaponWheel,
    Swimming,
    Aiming,
    InAircraft,
    InVehicle,
    OnFoot
};

struct GameContextSignals {
    bool player_valid{false};
    std::optional<bool> host_menu_open{};
    std::optional<bool> weapon_wheel_open{};
    std::optional<bool> swimming{};
    std::optional<bool> aiming{};
    std::optional<bool> in_vehicle{};
    std::optional<bool> in_aircraft{};
    std::optional<bool> on_foot{};
};

struct GameContext {
    GameMode mode{GameMode::Unknown};
    bool source_available{false};
    bool player_valid{false};
    bool host_menu_open{false};
    bool on_foot{false};
    bool in_vehicle{false};

    friend bool operator==(const GameContext&, const GameContext&) = default;
};

enum class GameContextReadStatus {
    Ready,
    Partial,
    NativeCapabilityUnavailable,
    PlayerUnavailable,
    NativeCallsUnavailable
};

struct GameContextReadResult {
    GameContext context{};
    GameContextReadStatus status{GameContextReadStatus::NativeCapabilityUnavailable};
};

class IGameContextProvider {
public:
    virtual ~IGameContextProvider() = default;
    [[nodiscard]] virtual GameContextReadResult read() noexcept = 0;
};

class GameContextTracker {
public:
    // Returns true for the first sample and whenever the normalized context changes.
    [[nodiscard]] bool update(const GameContext& next) noexcept;
    void reset() noexcept;

private:
    GameContext current_{};
    bool has_current_{false};
};

[[nodiscard]] GameMode classify_game_mode(const GameContextSignals& signals) noexcept;
[[nodiscard]] GameContext make_game_context(
    const GameContextSignals& signals,
    bool source_available) noexcept;
[[nodiscard]] const char* to_string(GameMode mode) noexcept;
[[nodiscard]] const char* to_string(GameContextReadStatus status) noexcept;

} // namespace scvi
