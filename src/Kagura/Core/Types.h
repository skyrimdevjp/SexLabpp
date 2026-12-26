#pragma once

#include <chrono>
#include <cstdint>

#ifdef KAGURA_UNIT_TEST
#include "Kagura/Core/UnitTestStubs.h"
#endif

namespace Kagura::Core
{
    using SceneHandle = std::uint32_t;
    using RequestId = std::uint32_t;
    using CompatThreadId = int;
    using OwnershipEpoch = std::uint32_t;

    constexpr SceneHandle kInvalidSceneHandle = 0;
    constexpr RequestId kInvalidRequestId = 0;
    constexpr OwnershipEpoch kInvalidOwnershipEpoch = 0;
    constexpr CompatThreadId kCompatSlotCount = 15;
    constexpr CompatThreadId kInvalidCompatThreadId = -1;

    enum class EntryKind : std::uint8_t
    {
        None = 0,
        CompatApi,
        NativeApi,
    };

    struct AcquiredCompatSlot
    {
        CompatThreadId compatThreadId{ kInvalidCompatThreadId };
        OwnershipEpoch ownershipEpoch{ kInvalidOwnershipEpoch };
    };

    struct ActorReservation
    {
        RE::FormID actorFormId{ 0 };
        SceneHandle ownerScene{ kInvalidSceneHandle };
        std::uint32_t ownerGeneration{ 0 };
        OwnershipEpoch ownershipEpoch{ kInvalidOwnershipEpoch };
        EntryKind entry{ EntryKind::None };
        CompatThreadId compatThreadId{ kInvalidCompatThreadId };
    };

    struct CompatSlot
    {
        bool inUse{ false };
        OwnershipEpoch ownershipEpoch{ kInvalidOwnershipEpoch };
        SceneHandle ownerScene{ kInvalidSceneHandle };
        std::uint32_t ownerGeneration{ 0 };
        RequestId ownerRequest{ kInvalidRequestId };
        std::chrono::steady_clock::time_point expiresAt{};
    };

    struct CompatExpiration
    {
        SceneHandle scene{ kInvalidSceneHandle };
        std::uint32_t generation{ 0 };
        RequestId request{ kInvalidRequestId };
        CompatThreadId compatThreadId{ kInvalidCompatThreadId };
        OwnershipEpoch ownershipEpoch{ kInvalidOwnershipEpoch };
    };
}