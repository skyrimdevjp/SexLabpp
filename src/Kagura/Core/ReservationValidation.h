#pragma once

#include "Kagura/Core/Types.h"

namespace Kagura::Core
{
    [[nodiscard]] bool IsValidSceneHandle(SceneHandle scene) noexcept;
    [[nodiscard]] bool IsValidRequestId(RequestId request) noexcept;
    [[nodiscard]] bool IsValidGeneration(std::uint32_t generation) noexcept;
    [[nodiscard]] bool IsValidCompatThreadId(CompatThreadId tid) noexcept;
    [[nodiscard]] bool IsValidActorFormId(RE::FormID actorFormId) noexcept;
}