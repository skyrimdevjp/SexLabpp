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
        RequestId request, OwnershipEpoch ownershipEpoch) const noexcept
    {
        return slot.inUse && slot.ownershipEpoch == ownershipEpoch && slot.ownerScene == scene &&
            slot.ownerGeneration == generation && slot.ownerRequest == request;
    }

    bool ReservationTable::IsSlotActiveForReservation(const CompatSlot& slot) const noexcept
    {
        if (!slot.inUse)
            return false;
        return SteadyNow() < slot.expiresAt;
    }

    bool ReservationTable::HasActiveSlotForRequest(RequestId request) const noexcept
    {
        for (const auto& slot : _compatSlots) {
            if (slot.inUse && slot.ownerRequest == request)
                return true;
        }
        return false;
    }

    bool ReservationTable::IsAlreadyPending(const CompatExpiration& entry) const noexcept
    {
        for (const auto& pending : _pendingExpirations) {
            if (pending.compatThreadId == entry.compatThreadId && pending.request == entry.request &&
                pending.ownershipEpoch == entry.ownershipEpoch)
                return true;
        }
        return false;
    }

    void ReservationTable::MergeIntoPending(std::vector<CompatExpiration>&& batch)
    {
        for (auto& entry : batch) {
            if (IsAlreadyPending(entry))
                continue;
            _pendingExpirations.push_back(entry);
        }
    }

    OwnershipEpoch ReservationTable::AllocateOwnershipEpoch() noexcept
    {
        ++_tableEpoch;
        if (_tableEpoch == 0)
            _tableEpoch = 1;
        return _tableEpoch;
    }

    void ReservationTable::ResetForLoad()
    {
        if (!IsGameThread()) {
#ifndef KAGURA_UNIT_TEST
            logger::critical("Kagura: ResetForLoad on wrong thread — skipped");
#endif
            return;
        }

        (void)AllocateOwnershipEpoch();

        _compatSlots = {};
        _actors.clear();
        _pendingExpirations.clear();
    }

    std::optional<AcquiredCompatSlot> ReservationTable::TryAcquireCompatSlot(SceneHandle scene, std::uint32_t generation,
        RequestId request)
    {
        if (!IsGameThread())
            return std::nullopt;

        if (!IsValidSceneHandle(scene) || !IsValidGeneration(generation) || !IsValidRequestId(request))
            return std::nullopt;

        TickExpirations();

        if (HasActiveSlotForRequest(request))
            return std::nullopt;

        const auto now = SteadyNow();
        for (CompatThreadId i = 0; i < kCompatSlotCount; ++i) {
            auto& slot = _compatSlots[static_cast<std::size_t>(i)];
            if (slot.inUse)
                continue;

            const OwnershipEpoch issuedEpoch = AllocateOwnershipEpoch();
            slot = {};
            slot.inUse = true;
            slot.ownershipEpoch = issuedEpoch;
            slot.ownerScene = scene;
            slot.ownerGeneration = generation;
            slot.ownerRequest = request;
            slot.expiresAt = now + ReservationTimeout();

            return AcquiredCompatSlot{
                .compatThreadId = i,
                .ownershipEpoch = issuedEpoch,
            };
        }
        return std::nullopt;
    }

    bool ReservationTable::EndCompatSession(CompatThreadId tid, SceneHandle scene, std::uint32_t generation,
        RequestId request, OwnershipEpoch ownershipEpoch)
    {
        if (!IsValidCompatThreadId(tid) || !IsValidSceneHandle(scene) || !IsValidGeneration(generation) ||
            !IsValidRequestId(request) || ownershipEpoch == kInvalidOwnershipEpoch)
            return false;

        auto& slot = _compatSlots[static_cast<std::size_t>(tid)];
        if (!slot.inUse)
            return false;
        if (!MatchesSlotOwner(slot, scene, generation, request, ownershipEpoch))
            return false;

        ReleaseActorsForCompatSession(scene, generation, tid, ownershipEpoch);
        slot = {};
        return true;
    }

    bool ReservationTable::ReleaseCompatSlot(CompatThreadId tid, SceneHandle scene, std::uint32_t generation,
        RequestId request, OwnershipEpoch ownershipEpoch)
    {
        if (!IsGameThread())
            return false;
        return EndCompatSession(tid, scene, generation, request, ownershipEpoch);
    }

    bool ReservationTable::TryReserveActor(RE::Actor* actor, SceneHandle scene, std::uint32_t generation, EntryKind entry,
        CompatThreadId compatThreadId)
    {
        if (!IsGameThread())
            return false;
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

        const OwnershipEpoch slotEpoch = slot.ownershipEpoch;

        if (const auto existing = FindActor(actorFormId)) {
            if (existing->ownerScene == scene && existing->ownerGeneration == generation && existing->entry == entry &&
                existing->compatThreadId == compatThreadId && existing->ownershipEpoch == slotEpoch)
                return true;
            return false;
        }

        _actors.push_back(ActorReservation{
            .actorFormId = actorFormId,
            .ownerScene = scene,
            .ownerGeneration = generation,
            .ownershipEpoch = slotEpoch,
            .entry = entry,
            .compatThreadId = compatThreadId,
        });
        return true;
    }

    bool ReservationTable::ReleaseActor(RE::FormID actorFormId, SceneHandle scene, std::uint32_t generation,
        OwnershipEpoch ownershipEpoch)
    {
        if (!IsGameThread())
            return false;

        if (!IsValidActorFormId(actorFormId) || !IsValidSceneHandle(scene) || !IsValidGeneration(generation) ||
            ownershipEpoch == kInvalidOwnershipEpoch)
            return false;

        const auto before = _actors.size();
        std::erase_if(_actors, [&](const ActorReservation& row) {
            return row.actorFormId == actorFormId && row.ownerScene == scene && row.ownerGeneration == generation &&
                row.ownershipEpoch == ownershipEpoch;
        });
        return _actors.size() != before;
    }

    void ReservationTable::ReleaseScene(SceneHandle scene, std::uint32_t generation, OwnershipEpoch ownershipEpoch)
    {
        if (!IsGameThread())
            return;

        if (!IsValidSceneHandle(scene) || !IsValidGeneration(generation) || ownershipEpoch == kInvalidOwnershipEpoch)
            return;

        for (CompatThreadId i = 0; i < kCompatSlotCount; ++i) {
            auto& slot = _compatSlots[static_cast<std::size_t>(i)];
            if (slot.inUse && slot.ownershipEpoch == ownershipEpoch && slot.ownerScene == scene &&
                slot.ownerGeneration == generation) {
                ReleaseActorsForCompatSession(scene, generation, i, ownershipEpoch);
                slot = {};
            }
        }
        std::erase_if(_actors, [scene, generation, ownershipEpoch](const ActorReservation& row) {
            return row.ownerScene == scene && row.ownerGeneration == generation && row.ownershipEpoch == ownershipEpoch;
        });
    }

    void ReservationTable::ReleaseActorsForCompatSession(SceneHandle scene, std::uint32_t generation,
        CompatThreadId compatThreadId, OwnershipEpoch ownershipEpoch)
    {
        std::erase_if(_actors, [&](const ActorReservation& row) {
            return row.ownerScene == scene && row.ownerGeneration == generation && row.compatThreadId == compatThreadId &&
                row.ownershipEpoch == ownershipEpoch;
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
        if (!IsGameThread())
            return true;

        const auto found = FindActor(actorFormId);
        if (!found)
            return false;
        return found->ownerScene != scene || found->ownerGeneration != generation;
    }

    void ReservationTable::TickExpirations()
    {
        if (!IsGameThread())
            return;
        (void)CollectAndReleaseExpiredCompatSlots();
    }

    std::vector<CompatExpiration> ReservationTable::TakePendingExpirations()
    {
        if (!IsGameThread())
            return {};
        std::vector<CompatExpiration> out;
        out.swap(_pendingExpirations);
        return out;
    }

    std::vector<CompatExpiration> ReservationTable::CollectAndReleaseExpiredCompatSlots()
    {
        std::vector<CompatExpiration> expired;
        if (!IsGameThread())
            return expired;

        const auto now = SteadyNow();

        for (CompatThreadId i = 0; i < kCompatSlotCount; ++i) {
            auto& slot = _compatSlots[static_cast<std::size_t>(i)];
            if (!slot.inUse || now < slot.expiresAt)
                continue;

            const CompatExpiration entry{
                .scene = slot.ownerScene,
                .generation = slot.ownerGeneration,
                .request = slot.ownerRequest,
                .compatThreadId = i,
                .ownershipEpoch = slot.ownershipEpoch,
            };

#ifndef KAGURA_UNIT_TEST
            logger::warn("Kagura: compat slot expired (scene {} gen {} request {} epoch {})", entry.scene,
                entry.generation, entry.request, entry.ownershipEpoch);
#endif

            expired.push_back(entry);
            ReleaseActorsForCompatSession(entry.scene, entry.generation, i, entry.ownershipEpoch);
            slot = {};
        }
        MergeIntoPending(std::move(expired));
        return expired;
    }

    std::optional<CompatSlot> ReservationTable::GetCompatSlot(CompatThreadId tid) const
    {
        if (!IsGameThread() || !IsValidCompatThreadId(tid))
            return std::nullopt;
        return _compatSlots[static_cast<std::size_t>(tid)];
    }
}