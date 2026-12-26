#pragma once

#include "Kagura/Core/Types.h"

#include <chrono>
#include <optional>
#include <vector>

namespace Kagura::Core
{
    // v3 §9.3: 互換枠 15 と Actor 占有。P1 S1。ゲームスレッドから呼ぶ想定。
    class ReservationTable
    {
      public:
        static ReservationTable& GetSingleton();

        void ResetForLoad();

        CompatThreadId TryAcquireCompatSlot(SceneHandle scene, std::uint32_t generation, RequestId request);

        // 所有者・世代が一致するときだけ枠を解放する。不一致は false（枠は変更しない）。
        bool ReleaseCompatSlot(CompatThreadId tid, SceneHandle scene, std::uint32_t generation, RequestId request);

        bool TryReserveActor(RE::Actor* actor, SceneHandle scene, std::uint32_t generation, EntryKind entry,
            CompatThreadId compatThreadId);

        bool TryReserveActorByFormId(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation, EntryKind entry,
            CompatThreadId compatThreadId);

        // 所有者・世代が一致するときだけ Actor 占有を解放する。
        bool ReleaseActor(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation);

        void ReleaseScene(SceneHandle scene, std::uint32_t generation);

        std::vector<CompatExpiration> CollectAndReleaseExpiredCompatSlots();

        std::optional<ActorReservation> FindActor(RE::FormID actorFormId) const;

        bool IsActorReservedByOther(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation) const;

        void TickExpirations();

        [[nodiscard]] std::optional<CompatSlot> GetCompatSlot(CompatThreadId tid) const;

      private:
        ReservationTable() = default;

        void ReleaseActorsForCompatSession(SceneHandle scene, std::uint32_t generation, CompatThreadId compatThreadId);

        std::array<CompatSlot, kCompatSlotCount> _compatSlots{};
        std::vector<ActorReservation> _actors;
    };
}