#ifdef KAGURA_UNIT_TEST
#include "Kagura/Core/UnitTestStubs.h"
#endif

#include "Kagura/Core/ReservationTable.h"

#include "Kagura/Core/EntryKindContract.h"
#include "Kagura/Core/ReservationClock.h"
#include "Kagura/Core/ReservationValidation.h"
#include "Kagura/Core/ThreadContext.h"

namespace Kagura::Core
{
    ReservationTable& ReservationTable::GetSingleton()
    {
        static ReservationTable table;
        return table;
    }

    bool ReservationTable::MatchesSlotOwner(const CompatSlot& slot, SceneHandle scene, std::uint32_t generation,
        RequestId request) const noexcept
    {
        return slot.inUse && slot.tableEpoch == _tableEpoch && slot.ownerScene == scene &&
            slot.ownerGeneration == generation && slot.ownerRequest == request;
    }

    bool ReservationTable::IsSlotActiveForReservation(const CompatSlot& slot) const noexcept
    {
        if (!slot.inUse || slot.expired || slot.tableEpoch != _tableEpoch)
            return false;
        return SteadyNow() < slot.expiresAt;
    }

    bool ReservationTable::HasActiveSlotForRequest(RequestId request) const noexcept
    {
        for (const auto& slot : _compatSlots) {
            if (slot.inUse && !slot.expired && slot.tableEpoch == _tableEpoch && slot.ownerRequest == request)
                return true;
        }
        return false;
    }

    void ReservationTable::ResetForLoad()
    {
        if (!IsGameThread())
            return;

        ++_tableEpoch;
        if (_tableEpoch == 0)
            _tableEpoch = 1;

        _compatSlots = {};
        _actors.clear();
    }

    CompatThreadId ReservationTable::TryAcquireCompatSlot(SceneHandle scene, std::uint32_t generation, RequestId request)
    {
        if (!IsGameThread())
            return kInvalidCompatThreadId;

        if (!IsValidSceneHandle(scene) || !IsValidGeneration(generation) || !IsValidRequestId(request))
            return kInvalidCompatThreadId;

        if (HasActiveSlotForRequest(request))
            return kInvalidCompatThreadId;

        TickExpirations();

        const auto now = SteadyNow();
        for (CompatThreadId i = 0; i < kCompatSlotCount; ++i) {
            auto& slot = _compatSlots[static_cast<std::size_t>(i)];
            if (slot.inUse)
                continue;

            slot = {};
            slot.inUse = true;
            slot.tableEpoch = _tableEpoch;
            slot.ownerScene = scene;
            slot.ownerGeneration = generation;
            slot.ownerRequest = request;
            slot.expiresAt = now + ReservationTimeout();
            return i;
        }
        return kInvalidCompatThreadId;
    }

    bool ReservationTable::EndCompatSession(CompatThreadId tid, SceneHandle scene, std::uint32_t generation,
        RequestId request)
    {
        if (!IsValidCompatThreadId(tid) || !IsValidSceneHandle(scene) || !IsValidGeneration(generation) ||
            !IsValidRequestId(request))
            return false;

        auto& slot = _compatSlots[static_cast<std::size_t>(tid)];
        if (!slot.inUse) {
            return slot.tableEpoch == _tableEpoch && slot.ownerScene == scene && slot.ownerGeneration == generation &&
                slot.ownerRequest == request;
        }
        if (!MatchesSlotOwner(slot, scene, generation, request))
            return false;

        ReleaseActorsForCompatSession(scene, generation, tid);
        slot = {};
        return true;
    }

    bool ReservationTable::ReleaseCompatSlot(CompatThreadId tid, SceneHandle scene, std::uint32_t generation,
        RequestId request)
    {
        if (!IsGameThread())
            return false;
        return EndCompatSession(tid, scene, generation, request);
    }

    bool ReservationTable::TryReserveActor(RE::Actor* actor, SceneHandle scene, std::uint32_t generation, EntryKind entry,
        CompatThreadId compatThreadId)
    {
        if (!actor)
            return false;
        return TryReserveActorByFormId(actor->GetFormID(), scene, generation, entry, compatThreadId);
    }

    bool ReservationTable::TryReserveActorByFormId(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation,
        EntryKind entry, CompatThreadId compatThreadId)
    {
        if (!IsGameThread())
            return false;

        if (!IsValidActorFormId(actorFormId) || !IsValidSceneHandle(scene) || !IsValidGeneration(generation) ||
            !IsValidCompatThreadId(compatThreadId))
            return false;

        if (!IsKnownEntryKind(entry) || !IsEntryKindAllowedForCompatSlot(entry))
            return false;

        const auto& slot = _compatSlots[static_cast<std::size_t>(compatThreadId)];
        if (!IsSlotActiveForReservation(slot) || slot.ownerScene != scene || slot.ownerGeneration != generation)
            return false;

        if (const auto existing = FindActor(actorFormId)) {
            if (existing->ownerScene == scene && existing->ownerGeneration == generation && existing->entry == entry &&
                existing->compatThreadId == compatThreadId)
                return true;
            return false;
        }

        if (IsActorReservedByOther(actorFormId, scene, generation))
            return false;

        _actors.push_back(ActorReservation{
            .actorFormId = actorFormId,
            .ownerScene = scene,
            .ownerGeneration = generation,
            .entry = entry,
            .compatThreadId = compatThreadId,
        });
        return true;
    }

    bool ReservationTable::ReleaseActor(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation)
    {
        if (!IsGameThread())
            return false;

        if (!IsValidActorFormId(actorFormId) || !IsValidSceneHandle(scene) || !IsValidGeneration(generation))
            return false;

        const auto before = _actors.size();
        std::erase_if(_actors, [&](const ActorReservation& row) {
            return row.actorFormId == actorFormId && row.ownerScene == scene && row.ownerGeneration == generation;
        });
        return _actors.size() != before;
    }

    void ReservationTable::ReleaseScene(SceneHandle scene, std::uint32_t generation)
    {
        if (!IsGameThread())
            return;

        if (!IsValidSceneHandle(scene) || !IsValidGeneration(generation))
            return;

        for (CompatThreadId i = 0; i < kCompatSlotCount; ++i) {
            auto& slot = _compatSlots[static_cast<std::size_t>(i)];
            if (slot.inUse && slot.tableEpoch == _tableEpoch && slot.ownerScene == scene &&
                slot.ownerGeneration == generation) {
                ReleaseActorsForCompatSession(scene, generation, i);
                slot = {};
            }
        }
        std::erase_if(_actors, [scene, generation](const ActorReservation& row) {
            return row.ownerScene == scene && row.ownerGeneration == generation;
        });
    }

    void ReservationTable::ReleaseActorsForCompatSession(SceneHandle scene, std::uint32_t generation,
        CompatThreadId compatThreadId)
    {
        std::erase_if(_actors, [&](const ActorReservation& row) {
            return row.ownerScene == scene && row.ownerGeneration == generation && row.compatThreadId == compatThreadId;
        });
    }

    std::optional<ActorReservation> ReservationTable::FindActor(RE::FormID actorFormId) const
    {
        if (!IsGameThread())
            return std::nullopt;

        for (const auto& row : _actors) {
            if (row.actorFormId == actorFormId)
                return row;
        }
        return std::nullopt;
    }

    bool ReservationTable::IsActorReservedByOther(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation) const
    {
        const auto found = FindActor(actorFormId);
        if (!found)
            return false;
        return found->ownerScene != scene || found->ownerGeneration != generation;
    }

    void ReservationTable::TickExpirations()
    {
        if (!IsGameThread())
            return;
        CollectAndReleaseExpiredCompatSlots();
    }

    std::vector<CompatExpiration> ReservationTable::CollectAndReleaseExpiredCompatSlots()
    {
        std::vector<CompatExpiration> expired;
        if (!IsGameThread())
            return expired;

        const auto now = SteadyNow();

        for (CompatThreadId i = 0; i < kCompatSlotCount; ++i) {
            auto& slot = _compatSlots[static_cast<std::size_t>(i)];
            if (!slot.inUse || slot.expired || slot.tableEpoch != _tableEpoch || now < slot.expiresAt)
                continue;

            const auto scene = slot.ownerScene;
            const auto generation = slot.ownerGeneration;
            const auto request = slot.ownerRequest;

#ifndef KAGURA_UNIT_TEST
            logger::warn("Kagura: compat slot expired (scene {} gen {} request {})", scene, generation, request);
#endif

            expired.push_back(CompatExpiration{
                .scene = scene,
                .generation = generation,
                .request = request,
                .compatThreadId = i,
            });

            ReleaseActorsForCompatSession(scene, generation, i);
            slot = {};
        }
        return expired;
    }

    std::optional<CompatSlot> ReservationTable::GetCompatSlot(CompatThreadId tid) const
    {
        if (!IsGameThread() || !IsValidCompatThreadId(tid))
            return std::nullopt;
        return _compatSlots[static_cast<std::size_t>(tid)];
    }
}