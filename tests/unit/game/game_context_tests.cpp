#include "game_context.hpp"
#include "test_support/test_framework.hpp"

#include <optional>

namespace {

SCVI_TEST_CASE(game_context_without_player_is_unknown)
{
    scvi::GameContextSignals signals{};
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::Unknown);
}

SCVI_TEST_CASE(game_context_host_menu_has_priority)
{
    scvi::GameContextSignals signals{};
    signals.host_menu_open = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::Menu);
}

SCVI_TEST_CASE(game_context_requires_explicit_on_foot_signal)
{
    scvi::GameContextSignals signals{};
    signals.player_valid = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::Unknown);

    signals.on_foot = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::OnFoot);
}

SCVI_TEST_CASE(game_context_vehicle_and_aircraft_precedence)
{
    scvi::GameContextSignals signals{};
    signals.player_valid = true;
    signals.on_foot = true;
    signals.in_vehicle = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::InVehicle);

    signals.in_aircraft = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::InAircraft);
}

SCVI_TEST_CASE(game_context_special_modes_have_deterministic_priority)
{
    scvi::GameContextSignals signals{};
    signals.player_valid = true;
    signals.in_vehicle = true;
    signals.swimming = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::Swimming);

    signals.weapon_wheel_open = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::WeaponWheel);

    signals.host_menu_open = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::Menu);
}

SCVI_TEST_CASE(game_context_aiming_is_used_when_no_higher_priority_mode_is_active)
{
    scvi::GameContextSignals signals{};
    signals.player_valid = true;
    signals.aiming = true;
    signals.on_foot = true;
    SCVI_CHECK(scvi::classify_game_mode(signals) == scvi::GameMode::Aiming);
}

SCVI_TEST_CASE(game_context_tracker_reports_only_changes)
{
    scvi::GameContextTracker tracker{};
    scvi::GameContext context{};
    SCVI_CHECK(tracker.update(context));
    SCVI_CHECK(!tracker.update(context));

    context.player_valid = true;
    context.mode = scvi::GameMode::OnFoot;
    SCVI_CHECK(tracker.update(context));
    SCVI_CHECK(!tracker.update(context));

    tracker.reset();
    SCVI_CHECK(tracker.update(context));
}

SCVI_TEST_CASE(game_context_builder_preserves_source_and_observed_flags)
{
    scvi::GameContextSignals signals{};
    signals.player_valid = true;
    signals.on_foot = true;

    const auto context = scvi::make_game_context(signals, true);
    SCVI_CHECK(context.source_available);
    SCVI_CHECK(context.player_valid);
    SCVI_CHECK(context.on_foot);
    SCVI_CHECK(context.mode == scvi::GameMode::OnFoot);
}

} // namespace
