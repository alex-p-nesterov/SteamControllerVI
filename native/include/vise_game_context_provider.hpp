#pragma once

#include "game_context.hpp"

#include <vise.h>
#include <vise_game.hpp>

namespace scvi {

// Calls only Native Functions verified by the pinned VISE SDK profile.
// The provider returns Unknown when the host does not expose the "natives" capability.
class ViseGameContextProvider final : public IGameContextProvider {
public:
    ViseGameContextProvider() noexcept = default;
    explicit ViseGameContextProvider(const vise_host_api_v1* host) noexcept;

    void bind(const vise_host_api_v1* host) noexcept;
    [[nodiscard]] GameContextReadResult read() noexcept override;

private:
    vise::Host host_{};
    vise::game::NativeInvoker invoker_{};
};

} // namespace scvi
