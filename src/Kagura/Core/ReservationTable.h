#pragma once

#include "Kagura/Core/Types.h"

#include <array>
#include <chrono>
#include <optional>
#include <vector>

namespace Kagura::Core
{
    class ReservationTable
    {
      public:
        static ReservationTable& GetSingleton();

        void ResetForLoad();

        std::optional<AcquiredCompatSlot> TryAcquireCompatSlot(SceneHandle scene, std::uint32_t generation, RequestId request);

        bool ReleaseCompatSlot(CompatThreadId tid, SceneHandle scene, std::uint32_t generation, RequestId request,
            OwnershipEpoch ownershipEpoch);

        bool TryReserveActor(RE::Actor* actor, SceneHandle scene, std::uint32_t generation, EntryKind entry,
            CompatThreadId compatThreadId);

        bool TryReserveActorByFormId(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation, EntryKind entry,
            CompatThreadId compatThreadId);

        bool ReleaseActor(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation,
            OwnershipEpoch ownershipEpoch);

        void ReleaseScene(SceneHandle scene, std::uint32_t generation, OwnershipEpoch ownershipEpoch);

        std::vector<CompatExpiration> CollectAndReleaseExpiredCompatSlots();

        std::vector<CompatExpiration> TakePendingExpirations();

        std::optional<ActorReservation> FindActor(RE::FormID actorFormId) const;

        bool IsActorReservedByOther(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation) const;

        void TickExpirations();

        [[nodiscard]] std::optional<CompatSlot> GetCompatSlot(CompatThreadId tid) const;

        [[nodiscard]] OwnershipEpoch GetTableEpoch() const noexcept { return _tableEpoch; }

      private:
        ReservationTable() = default;

        [[nodiscard]] bool MatchesSlotOwner(const CompatSlot& slot, SceneHandle scene, std::uint32_t generation,
            RequestId request, OwnershipEpoch ownershipEpoch) const noexcept;

        [[nodiscard]] bool IsSlotActiveForReservation(const CompatSlot& slot) const noexcept;

        [[nodiscard]] bool HasActiveSlotForRequest(RequestId request) const noexcept;

        void MergeIntoPending(std::vector<CompatExpiration>&& batch);

        [[nodiscard]] bool IsAlreadyPending(const CompatExpiration& entry) const noexcept;

        bool EndCompatSession(CompatThreadId tid, SceneHandle scene, std::uint32_t generation, RequestId request,
            OwnershipEpoch ownershipEpoch);

        void ReleaseActorsForCompatSession(SceneHandle scene, std::uint32_t generation, CompatThreadId compatThreadId,
            OwnershipEpoch ownershipEpoch);

        [[nodiscard]] OwnershipEpoch AllocateOwnershipEpoch() noexcept;

        OwnershipEpoch _tableEpoch{ 0 };
        std::array<CompatSlot, kCompatSlotCount> _compatSlots{};
        std::vector<ActorReservation> _actors;
        std::vector<CompatExpiration> _pendingExpirations;
    };
}