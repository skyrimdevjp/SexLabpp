#include "Kagura/Core/ReservationClock.h"
#include "Kagura/Core/ReservationTable.h"
#include "Kagura/Core/ReservationValidation.h"
#include "Kagura/Core/ThreadContext.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <print>
#include <thread>

namespace
{
    int g_failures{ 0 };

    void Expect(bool condition, const char* message)
    {
        if (!condition) {
            std::println(stderr, "FAIL: {}", message);
            ++g_failures;
        }
    }

    Kagura::Core::AcquiredCompatSlot Acq(Kagura::Core::ReservationTable& table, Kagura::Core::SceneHandle scene,
        std::uint32_t gen, Kagura::Core::RequestId request)
    {
        const auto slot = table.TryAcquireCompatSlot(scene, gen, request);
        if (!slot)
            return {};
        return *slot;
    }
}

int main()
{
    using namespace Kagura::Core;

    BindGameThreadFromCurrent();
    SetSteadyClockForTests(nullptr);

    auto& table = ReservationTable::GetSingleton();
    table.ResetForLoad();

    SteadyTimePoint fakeNow{};
    SetSteadyClockForTests([&]() { return fakeNow; });

    constexpr RE::FormID kActor = 0x14;
    constexpr RE::FormID kActor2 = 0x15;

    for (RequestId req = 1; req <= 15; ++req) {
        Expect(Acq(table, req, 1, req).compatThreadId >= 0, "slot acquire");
    }
    Expect(!table.TryAcquireCompatSlot(99, 1, 99).has_value(), "16th slot rejected");
    Expect(!table.TryAcquireCompatSlot(1, 1, 1).has_value(), "duplicate request blocked");

    table.ResetForLoad();
    const auto slot0 = Acq(table, 1, 1, 1);

    Expect(!table.ReleaseCompatSlot(0, 1, 2, 1, slot0.ownershipEpoch), "release compat wrong generation");
    Expect(table.GetCompatSlot(0)->inUse, "slot still in use after wrong release");

    Expect(table.TryReserveActorByFormId(kActor, 1, 1, EntryKind::CompatApi, slot0.compatThreadId), "reserve on slot 0");
    Expect(table.ReleaseCompatSlot(slot0.compatThreadId, 1, 1, 1, slot0.ownershipEpoch), "release compat owned");
    Expect(!table.FindActor(kActor).has_value(), "actors released with compat slot");

    const auto reused = Acq(table, 200, 1, 200);
    Expect(reused.compatThreadId == 0, "slot reused at index 0");

    table.ResetForLoad();

    const auto a = Acq(table, 10, 1, 10);
    const auto b = Acq(table, 20, 1, 20);
    Expect(a.compatThreadId >= 0 && b.compatThreadId >= 0 && a.compatThreadId != b.compatThreadId, "two sessions");

    Expect(table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::CompatApi, a.compatThreadId), "reserve A session1");
    Expect(!table.TryReserveActorByFormId(kActor, 20, 1, EntryKind::CompatApi, b.compatThreadId), "cross-scene reserve blocked");
    Expect(!table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::NativeApi, a.compatThreadId), "NativeApi rejected");

    fakeNow += ReservationTimeout() - std::chrono::milliseconds(1);
    Expect(table.TryReserveActorByFormId(kActor2, 10, 1, EntryKind::CompatApi, a.compatThreadId), "reserve before expiry");
    fakeNow += std::chrono::milliseconds(2);
    Expect(!table.TryReserveActorByFormId(kActor2, 10, 1, EntryKind::CompatApi, a.compatThreadId),
        "reserve after expiry time blocked");

    fakeNow = SteadyTimePoint{};
    table.ResetForLoad();
    const auto t1 = Acq(table, 100, 1, 100);
    Expect(table.TryReserveActorByFormId(kActor, 100, 1, EntryKind::CompatApi, t1.compatThreadId), "actor on t1");
    fakeNow += std::chrono::seconds(10);
    const auto t2 = Acq(table, 100, 1, 200);
    fakeNow += std::chrono::seconds(25);
    const auto expired = table.CollectAndReleaseExpiredCompatSlots();
    Expect(expired.size() == 1 && expired[0].compatThreadId == t1.compatThreadId, "only first slot expired");
    Expect(!table.FindActor(kActor).has_value(), "expired session actors cleared");
    Expect(table.GetCompatSlot(t2.compatThreadId)->inUse, "non-expired slot still active");

    // ロード前後で同じ識別子・古い ownershipEpoch を拒否
    table.ResetForLoad();
    const auto pre = Acq(table, 1, 1, 1);
    const auto staleEpoch = pre.ownershipEpoch;
    table.ResetForLoad();
    const auto post = Acq(table, 1, 1, 1);
    Expect(post.ownershipEpoch != staleEpoch, "epoch changed on load");
    Expect(!table.ReleaseCompatSlot(pre.compatThreadId, 1, 1, 1, staleEpoch), "stale epoch release rejected");
    Expect(table.GetCompatSlot(post.compatThreadId)->inUse, "new session intact");

    // 同一ロード内の再取得 — 古いトークンでの解放拒否
    table.ResetForLoad();
    const auto round1 = Acq(table, 1, 1, 1);
    const auto token1 = round1.ownershipEpoch;
    Expect(table.ReleaseCompatSlot(round1.compatThreadId, 1, 1, 1, token1), "release after first acquire");
    const auto round2 = Acq(table, 1, 1, 1);
    Expect(round2.compatThreadId == round1.compatThreadId, "slot index reused");
    Expect(round2.ownershipEpoch != token1, "new token on re-acquire");
    Expect(!table.ReleaseCompatSlot(round1.compatThreadId, 1, 1, 1, token1), "stale release same load rejected");
    Expect(table.GetCompatSlot(round2.compatThreadId)->inUse, "re-acquired session intact");

    // 新規枠取得時に他枠期限切れ → pending に残る
    table.ResetForLoad();
    fakeNow = SteadyTimePoint{};
    Acq(table, 2, 1, 2);
    fakeNow += ReservationTimeout() + std::chrono::milliseconds(1);
    Expect(table.TryAcquireCompatSlot(3, 1, 3).has_value(), "acquire after other slot expired");
    Expect(table.TakePendingExpirations().size() == 1, "expiration retained in pending");
    Expect(table.TakePendingExpirations().empty(), "pending drain is single-shot");

    table.ResetForLoad();
    fakeNow = SteadyTimePoint{};
    (void)Acq(table, 50, 1, 50);
    fakeNow += ReservationTimeout() + std::chrono::milliseconds(1);
    table.TickExpirations();
    Expect(table.TakePendingExpirations().size() == 1, "tick surfaces one expiration");
    table.TickExpirations();
    Expect(table.TakePendingExpirations().empty(), "expiration not duplicated on second tick");

    // 未バインドスレッド
    table.ResetForLoad();
    {
        ReservationTable& fresh = ReservationTable::GetSingleton();
        fresh.ResetForLoad();
        std::thread other([&]() { Expect(!fresh.TryAcquireCompatSlot(1, 1, 1).has_value(), "unbound/other thread acquire"); });
        other.join();
    }

    BindGameThreadFromCurrent();
    table.ResetForLoad();

    Expect(!table.TryAcquireCompatSlot(0, 1, 1).has_value(), "invalid scene");
    Expect(table.TryAcquireCompatSlot(kMaxPositiveHandle + 1, 1, 1) == std::nullopt, "31bit overflow scene");

    const auto bound = Acq(table, 7, 1, 7);
    std::atomic<bool> wrongThreadBlocked{ false };
    std::atomic<bool> wrongThreadQuerySafe{ false };
    std::thread([&]() {
        wrongThreadBlocked = !table.TryReserveActorByFormId(kActor, 7, 1, EntryKind::CompatApi, bound.compatThreadId);
        wrongThreadQuerySafe = table.IsActorReservedByOther(kActor, 7, 1);
    }).join();
    Expect(wrongThreadBlocked.load(), "wrong thread write rejected");
    Expect(wrongThreadQuerySafe.load(), "wrong thread query not treated as free");

    table.ResetForLoad();
    SetSteadyClockForTests(nullptr);

    if (g_failures != 0) {
        std::println(stderr, "{} test(s) failed", g_failures);
        return EXIT_FAILURE;
    }
    std::println("Kagura ReservationTable tests: PASS");
    return EXIT_SUCCESS;
}