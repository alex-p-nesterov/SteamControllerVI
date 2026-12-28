#include "vise_game_context_provider.hpp"

namespace scvi {

ViseGameContextProvider::ViseGameContextProvider(const vise_host_api_v1* host) noexcept
{
    bind(host);
}

void ViseGameContextProvider::bind(const vise_host_api_v1* host) noexcept
{
    host_ = vise::Host(host);
    invoker_.bind(host_);
}

GameContextReadResult ViseGameContextProvider::read() noexcept
{
    GameContextSignals signals{};

    int32_t menu_open = 0;
    if (host_.is_menu_open(&menu_open) == VISE_OK)
        signals.host_menu_open = menu_open != 0;

    if (!invoker_.ready()) {
        const bool menu_source_available = signals.host_menu_open.has_value();
        return {
            make_game_context(signals, menu_source_available),
            GameContextReadStatus::NativeCapabilityUnavailable
        };
    }

    const auto ped = invoker_.try_call<vise::NativeHandle>(
        vise::natives::PLAYER::PLAYER_PED_ID);

    if (!ped.has_value() || !ped->valid()) {
        return {
            make_game_context(signals, true),
            GameContextReadStatus::PlayerUnavailable
        };
    }

    signals.player_valid = true;

    const auto on_foot = invoker_.try_call<bool>(
        vise::natives::PED::IS_PED_ON_FOOT, *ped);
    const auto vehicle = invoker_.try_call<vise::NativeHandle>(
        vise::natives::PED::GET_VEHICLE_PED_IS_USING, *ped, false);

    if (on_foot.has_value())
        signals.on_foot = *on_foot;
    if (vehicle.has_value())
        signals.in_vehicle = vehicle->valid();

    if (!on_foot.has_value() && !vehicle.has_value()) {
        return {
            make_game_context(signals, true),
            GameContextReadStatus::NativeCallsUnavailable
        };
    }

    const bool partial = !on_foot.has_value() || !vehicle.has_value();
    return {
        make_game_context(signals, true),
        partial ? GameContextReadStatus::Partial : GameContextReadStatus::Ready
    };
}

} // namespace scvi
