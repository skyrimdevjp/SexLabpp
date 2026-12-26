#include "Kagura/Core/ReservationValidation.h"

namespace Kagura::Core
{
    bool IsValidSceneHandle(SceneHandle scene) noexcept
    {
        return scene != kInvalidSceneHandle && scene <= kMaxPositiveHandle;
    }

    bool IsValidRequestId(RequestId request) noexcept
    {
        return request != kInvalidRequestId && request <= kMaxPositiveHandle;
    }

    bool IsValidGeneration(std::uint32_t generation) noexcept
    {
        return generation != 0;
    }

    bool IsValidCompatThreadId(CompatThreadId tid) noexcept
    {
        return tid >= 0 && tid < kCompatSlotCount;
    }

    bool IsValidActorFormId(RE::FormID actorFormId) noexcept
    {
        return actorFormId != 0;
    }
}