#include "Kagura/Core/ReservationValidation.h"

namespace Kagura::Core
{
    bool IsValidSceneHandle(SceneHandle scene) noexcept
    {
        return scene != kInvalidSceneHandle;
    }

    bool IsValidRequestId(RequestId request) noexcept
    {
        return request != kInvalidRequestId;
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