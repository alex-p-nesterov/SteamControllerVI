#include "game_context.hpp"

namespace scvi {

GameMode classify_game_mode(const GameContextSignals& signals) noexcept
{
    if (signals.host_menu_open.value_or(false))
        return GameMode::Menu;

    if (!signals.player_valid)
        return GameMode::Unknown;

    if (signals.weapon_wheel_open.value_or(false))
        return GameMode::WeaponWheel;

    if (signals.swimming.value_or(false))
        return GameMode::Swimming;

    if (signals.in_vehicle.value_or(false)) {
        return signals.in_aircraft.value_or(false)
            ? GameMode::InAircraft
            : GameMode::InVehicle;
    }

    if (signals.aiming.value_or(false))
        return GameMode::Aiming;

    if (signals.on_foot.value_or(false))
        return GameMode::OnFoot;

    return GameMode::Unknown;
}

GameContext make_game_context(
    const GameContextSignals& signals,
    bool source_available) noexcept
{
    return {
        classify_game_mode(signals),
        source_available,
        signals.player_valid,
        signals.host_menu_open.value_or(false),
        signals.on_foot.value_or(false),
        signals.in_vehicle.value_or(false)
    };
}

bool GameContextTracker::update(const GameContext& next) noexcept
{
    if (has_current_ && current_ == next)
        return false;

    current_ = next;
    has_current_ = true;
    return true;
}

void GameContextTracker::reset() noexcept
{
    current_ = {};
    has_current_ = false;
}

const char* to_string(GameMode mode) noexcept
{
    switch (mode) {
    case GameMode::Unknown: return "Unknown";
    case GameMode::Menu: return "Menu";
    case GameMode::WeaponWheel: return "WeaponWheel";
    case GameMode::Swimming: return "Swimming";
    case GameMode::Aiming: return "Aiming";
    case GameMode::InAircraft: return "InAircraft";
    case GameMode::InVehicle: return "InVehicle";
    case GameMode::OnFoot: return "OnFoot";
    }
    return "Unknown";
}

const char* to_string(GameContextReadStatus status) noexcept
{
    switch (status) {
    case GameContextReadStatus::Ready: return "Ready";
    case GameContextReadStatus::Partial: return "Partial";
    case GameContextReadStatus::NativeCapabilityUnavailable:
        return "NativeCapabilityUnavailable";
    case GameContextReadStatus::PlayerUnavailable: return "PlayerUnavailable";
    case GameContextReadStatus::NativeCallsUnavailable: return "NativeCallsUnavailable";
    }
    return "Unknown";
}

} // namespace scvi
