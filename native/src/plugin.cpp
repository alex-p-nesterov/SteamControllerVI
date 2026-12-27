#include <vise.h>

#include <cstddef>
#include <cstdint>

namespace {

constexpr char kName[] = "SteamControllerVI";
constexpr char kVersion[] = "0.1.0";
constexpr char kAuthor[] = "alex-p-nesterov";

const vise_host_api_v1* g_host = nullptr;
vise_handle_t g_tick_handle{};

void VISE_CALL on_tick(void*, double) noexcept
{
    // Hardware polling and game-input translation are not implemented yet.
}

void log_message(vise_log_level_t level, const char* message) noexcept
{
    if (!g_host || !g_host->log || !message)
        return;

    vise_str_view_t view{message, 0};
    while (message[view.len] != '\0')
        ++view.len;

    g_host->log(g_host->ctx, level, view);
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
    info->abi_minor = 0; // Uses only the stable ABI 1.0 tick/log functions.
    info->name = {kName, sizeof(kName) - 1};
    info->version = {kVersion, sizeof(kVersion) - 1};
    info->author = {kAuthor, sizeof(kAuthor) - 1};

    g_host = host;
    const vise_status_t status =
        g_host->register_tick(g_host->ctx, &on_tick, nullptr, &g_tick_handle);

    if (status != VISE_OK) {
        g_host = nullptr;
        g_tick_handle = {};
        return status;
    }

    log_message(VISE_LOG_INFO,
                "SteamControllerVI: plugin loaded; controller backend is not implemented yet.");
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
}
