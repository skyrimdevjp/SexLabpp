#include "Kagura/Core/ReservationClock.h"
#include "Kagura/Core/ReservationTable.h"

#include <cstdlib>
#include <print>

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
}

int main()
{
    using namespace Kagura::Core;

    SetSteadyClockForTests(nullptr);

    auto& table = ReservationTable::GetSingleton();
    table.ResetForLoad();

    SteadyTimePoint fakeNow{};
    SetSteadyClockForTests([&]() { return fakeNow; });

    constexpr RE::FormID kActor = 0x14;
    constexpr RE::FormID kActor2 = 0x15;

    // 15 枠まで確保、16 件目は失敗
    CompatThreadId lastTid = kInvalidCompatThreadId;
    for (RequestId req = 1; req <= 15; ++req) {
        const auto tid = table.TryAcquireCompatSlot(req, 1, req);
        Expect(tid >= 0, "slot acquire");
        lastTid = tid;
    }
    Expect(table.TryAcquireCompatSlot(99, 1, 99) == kInvalidCompatThreadId, "16th slot rejected");

    // 所有者不一致の解放は無効
    Expect(!table.ReleaseCompatSlot(0, 1, 2, 1), "release compat wrong generation");
    Expect(table.GetCompatSlot(0)->inUse, "slot still in use after wrong release");

    // 正しい解放で再利用
    Expect(table.ReleaseCompatSlot(0, 1, 1, 1), "release compat owned");
    const auto reused = table.TryAcquireCompatSlot(200, 1, 200);
    Expect(reused == 0, "slot reused at index 0");

    table.ResetForLoad();

    const auto tidA = table.TryAcquireCompatSlot(10, 1, 10);
    const auto tidB = table.TryAcquireCompatSlot(20, 1, 20);
    Expect(tidA >= 0 && tidB >= 0 && tidA != tidB, "two sessions");

    Expect(table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::CompatApi, tidA), "reserve A session1");
    Expect(!table.TryReserveActorByFormId(kActor, 20, 1, EntryKind::CompatApi, tidB), "cross-scene reserve blocked");
    Expect(table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::CompatApi, tidA), "idempotent reserve");

    Expect(!table.ReleaseActor(kActor, 20, 1), "release actor wrong scene");
    Expect(table.FindActor(kActor).has_value(), "actor still held");
    Expect(table.ReleaseActor(kActor, 10, 1), "release actor owned");
    Expect(!table.FindActor(kActor).has_value(), "actor released");

  // 期限切れ: 他セッションを巻き込まない
    table.ResetForLoad();
    fakeNow = SteadyTimePoint{};
    const auto t1 = table.TryAcquireCompatSlot(1, 1, 1);
    const auto t2 = table.TryAcquireCompatSlot(2, 1, 2);
    Expect(table.TryReserveActorByFormId(kActor, 1, 1, EntryKind::CompatApi, t1), "actor s1");
    Expect(table.TryReserveActorByFormId(kActor2, 2, 1, EntryKind::CompatApi, t2), "actor s2");

    fakeNow += ReservationTimeout() + std::chrono::milliseconds(1);
    const auto expired = table.CollectAndReleaseExpiredCompatSlots();
    Expect(expired.size() == 2, "both slots expired");
    Expect(!table.FindActor(kActor).has_value() && !table.FindActor(kActor2).has_value(), "actors cleared");
    Expect(table.TryAcquireCompatSlot(3, 1, 3) >= 0, "slots reusable after expiry");

    // 古い終了通知が新しい所有者の枠を解放しない
    table.ResetForLoad();
    const auto oldTid = table.TryAcquireCompatSlot(1, 1, 1);
    Expect(table.ReleaseCompatSlot(oldTid, 1, 1, 1), "release first owner");
    const auto newTid = table.TryAcquireCompatSlot(2, 1, 2);
    Expect(!table.ReleaseCompatSlot(newTid, 1, 1, 1), "stale release wrong owner");
    Expect(table.GetCompatSlot(newTid)->inUse, "new owner slot still in use");

    // 無効入力
    Expect(table.TryAcquireCompatSlot(0, 1, 1) == kInvalidCompatThreadId, "invalid scene");
    Expect(!table.TryReserveActorByFormId(0, 1, 1, EntryKind::CompatApi, 0), "invalid actor");
    Expect(!table.ReleaseActor(kActor, 0, 1), "invalid release scene");

    table.ResetForLoad();
    SetSteadyClockForTests(nullptr);

    if (g_failures != 0) {
        std::println(stderr, "{} test(s) failed", g_failures);
        return EXIT_FAILURE;
    }
    std::println("Kagura ReservationTable tests: PASS");
    return EXIT_SUCCESS;
}