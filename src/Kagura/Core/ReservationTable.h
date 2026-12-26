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

        CompatThreadId TryAcquireCompatSlot(SceneHandle scene, std::uint32_t generation, RequestId request);

        bool ReleaseCompatSlot(CompatThreadId tid, SceneHandle scene, std::uint32_t generation, RequestId request);

        bool TryReserveActor(RE::Actor* actor, SceneHandle scene, std::uint32_t generation, EntryKind entry,
            CompatThreadId compatThreadId);

        bool TryReserveActorByFormId(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation, EntryKind entry,
            CompatThreadId compatThreadId);

        bool ReleaseActor(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation);

        void ReleaseScene(SceneHandle scene, std::uint32_t generation);

        std::vector<CompatExpiration> CollectAndReleaseExpiredCompatSlots();

        std::optional<ActorReservation> FindActor(RE::FormID actorFormId) const;

        bool IsActorReservedByOther(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation) const;

        void TickExpirations();

        [[nodiscard]] std::optional<CompatSlot> GetCompatSlot(CompatThreadId tid) const;

        [[nodiscard]] std::uint32_t GetTableEpoch() const noexcept { return _tableEpoch; }

      private:
        ReservationTable() = default;

        [[nodiscard]] bool MatchesSlotOwner(const CompatSlot& slot, SceneHandle scene, std::uint32_t generation,
            RequestId request) const noexcept;

        [[nodiscard]] bool IsSlotActiveForReservation(const CompatSlot& slot) const noexcept;

        [[nodiscard]] bool HasActiveSlotForRequest(RequestId request) const noexcept;

        bool EndCompatSession(CompatThreadId tid, SceneHandle scene, std::uint32_t generation, RequestId request);

        void ReleaseActorsForCompatSession(SceneHandle scene, std::uint32_t generation, CompatThreadId compatThreadId);

        std::uint32_t _tableEpoch{ 1 };
        std::array<CompatSlot, kCompatSlotCount> _compatSlots{};
        std::vector<ActorReservation> _actors;
    };
}