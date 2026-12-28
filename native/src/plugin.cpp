#include "game_context.hpp"
#include "vise_game_context_provider.hpp"

#include <vise.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

constexpr char kName[] = "SteamControllerVI";
constexpr char kVersion[] = "0.1.0";
constexpr char kAuthor[] = "alex-p-nesterov";

const vise_host_api_v1* g_host = nullptr;
vise_handle_t g_tick_handle{};
scvi::ViseGameContextProvider g_game_context_provider{};
scvi::GameContextTracker g_game_context_tracker{};
scvi::GameContextReadStatus g_last_read_status =
    scvi::GameContextReadStatus::NativeCapabilityUnavailable;
bool g_has_read_status = false;

void log_message(vise_log_level_t level, const char* message) noexcept
{
    if (!g_host || !g_host->log || !message)
        return;

    vise_str_view_t view{message, 0};
    while (message[view.len] != '\0')
        ++view.len;

    g_host->log(g_host->ctx, level, view);
}

void log_context_change(const scvi::GameContext& context) noexcept
{
    char message[192]{};
    (void)std::snprintf(
        message,
        sizeof(message),
        "SteamControllerVI: game context changed: mode=%s source=%s player=%s menu=%s on_foot=%s vehicle=%s",
        scvi::to_string(context.mode),
        context.source_available ? "available" : "unavailable",
        context.player_valid ? "valid" : "invalid",
        context.host_menu_open ? "open" : "closed",
        context.on_foot ? "yes" : "no",
        context.in_vehicle ? "yes" : "no");
    log_message(VISE_LOG_INFO, message);
}

void log_context_status(scvi::GameContextReadStatus status) noexcept
{
    const char* message = "SteamControllerVI: game context status changed.";
    vise_log_level_t level = VISE_LOG_INFO;

    switch (status) {
    case scvi::GameContextReadStatus::Ready:
        message = "SteamControllerVI: VISE native game context is ready.";
        break;
    case scvi::GameContextReadStatus::Partial:
        level = VISE_LOG_WARN;
        message = "SteamControllerVI: game context is partial; one or more native calls are unavailable.";
        break;
    case scvi::GameContextReadStatus::NativeCapabilityUnavailable:
        level = VISE_LOG_WARN;
        message = "SteamControllerVI: VISE 'natives' capability is unavailable; native game state remains Unknown.";
        break;
    case scvi::GameContextReadStatus::PlayerUnavailable:
        level = VISE_LOG_WARN;
        message = "SteamControllerVI: local player handle is unavailable; game state remains Unknown.";
        break;
    case scvi::GameContextReadStatus::NativeCallsUnavailable:
        level = VISE_LOG_WARN;
        message = "SteamControllerVI: verified player state calls are unavailable; game state remains Unknown.";
        break;
    }

    log_message(level, message);
}

void VISE_CALL on_tick(void*, double dt_seconds) noexcept
{
    (void)dt_seconds;

    const scvi::GameContextReadResult result = g_game_context_provider.read();

    if (!g_has_read_status || result.status != g_last_read_status) {
        log_context_status(result.status);
        g_last_read_status = result.status;
        g_has_read_status = true;
    }

    if (g_game_context_tracker.update(result.context))
        log_context_change(result.context);
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    if (!host || !info)
        return VISE_ERR_INVALID_ARG;

    // Require only the stable ABI prefix used by this scaffold.
    constexpr std::size_t required_size =
        offsetof(vise_host_api_v1, unregister_tick) + sizeof(host->unregister_tick);

    if (host->size < required_size || host->abi_major != VISE_ABI_MAJOR ||
        !host->register_tick || !host->unregister_tick || !host->log) {
        return VISE_ERR_ABI_MISMATCH;
    }

    if (g_host)
        return VISE_ERR_ALREADY_REGISTERED;

    info->size = sizeof(*info);
    info->abi_major = VISE_ABI_MAJOR;
    info->abi_minor = 0; // Optional newer VISE functions are checked by the SDK wrapper.
    info->name = {kName, sizeof(kName) - 1};
    info->version = {kVersion, sizeof(kVersion) - 1};
    info->author = {kAuthor, sizeof(kAuthor) - 1};

    g_host = host;
    g_game_context_provider.bind(host);
    g_game_context_tracker.reset();
    g_has_read_status = false;

    const vise_status_t status =
        g_host->register_tick(g_host->ctx, &on_tick, nullptr, &g_tick_handle);

    if (status != VISE_OK) {
        g_host = nullptr;
        g_tick_handle = {};
        return status;
    }

    log_message(
        VISE_LOG_INFO,
        "SteamControllerVI: plugin loaded; game context monitoring enabled; controller backend is not implemented yet.");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host)
{
    if (!g_host || host != g_host)
        return;

    if (vise_handle_valid(g_tick_handle))
        (void)g_host->unregister_tick(g_host->ctx, g_tick_handle);

    log_message(VISE_LOG_INFO, "SteamControllerVI: plugin unloaded.");
    g_host = nullptr;
    g_tick_handle = {};
    g_game_context_provider.bind(nullptr);
    g_game_context_tracker.reset();
    g_has_read_status = false;
}
