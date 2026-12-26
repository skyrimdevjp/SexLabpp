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
        Expect(table.TryAcquireCompatSlot(req, 1, req) >= 0, "slot acquire");
    }
    Expect(table.TryAcquireCompatSlot(99, 1, 99) == kInvalidCompatThreadId, "16th slot rejected");
    Expect(table.TryAcquireCompatSlot(1, 1, 1) == kInvalidCompatThreadId, "duplicate request blocked");

    Expect(!table.ReleaseCompatSlot(0, 1, 2, 1), "release compat wrong generation");
    Expect(table.GetCompatSlot(0)->inUse, "slot still in use after wrong release");

    Expect(table.TryReserveActorByFormId(kActor, 1, 1, EntryKind::CompatApi, 0), "reserve on slot 0");
    Expect(table.ReleaseCompatSlot(0, 1, 1, 1), "release compat owned");
    Expect(!table.FindActor(kActor).has_value(), "actors released with compat slot");

    const auto reused = table.TryAcquireCompatSlot(200, 1, 200);
    Expect(reused == 0, "slot reused at index 0");

    table.ResetForLoad();

    const auto tidA = table.TryAcquireCompatSlot(10, 1, 10);
    const auto tidB = table.TryAcquireCompatSlot(20, 1, 20);
    Expect(tidA >= 0 && tidB >= 0 && tidA != tidB, "two sessions");

    Expect(table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::CompatApi, tidA), "reserve A session1");
    Expect(!table.TryReserveActorByFormId(kActor, 20, 1, EntryKind::CompatApi, tidB), "cross-scene reserve blocked");
    Expect(table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::CompatApi, tidA), "idempotent reserve");
    Expect(!table.TryReserveActorByFormId(kActor, 10, 1, EntryKind::NativeApi, tidA), "NativeApi rejected");
    Expect(!table.TryReserveActorByFormId(kActor, 10, 1, static_cast<EntryKind>(99), tidA), "unknown EntryKind rejected");

    fakeNow += ReservationTimeout() - std::chrono::milliseconds(1);
    Expect(table.TryReserveActorByFormId(kActor2, 10, 1, EntryKind::CompatApi, tidA), "reserve before expiry");

    fakeNow += std::chrono::milliseconds(2);
    Expect(!table.TryReserveActorByFormId(kActor2, 10, 1, EntryKind::CompatApi, tidA), "reserve after expiry time blocked");

    fakeNow = SteadyTimePoint{};
    table.ResetForLoad();
    const auto t1 = table.TryAcquireCompatSlot(100, 1, 100);
    Expect(table.TryReserveActorByFormId(kActor, 100, 1, EntryKind::CompatApi, t1), "actor on t1");
    fakeNow += std::chrono::seconds(10);
    const auto t2 = table.TryAcquireCompatSlot(100, 1, 200);
    fakeNow += std::chrono::seconds(25);
    const auto expired = table.CollectAndReleaseExpiredCompatSlots();
    Expect(expired.size() == 1 && expired[0].compatThreadId == t1, "only first slot expired in same scene");
    Expect(!table.FindActor(kActor).has_value(), "expired session actors cleared");
    Expect(table.GetCompatSlot(t2)->inUse, "non-expired slot still active");
    Expect(table.TryReserveActorByFormId(kActor2, 100, 1, EntryKind::CompatApi, t2), "reserve on surviving slot");

    table.ResetForLoad();
    const auto oldTid = table.TryAcquireCompatSlot(1, 1, 1);
    Expect(table.ReleaseCompatSlot(oldTid, 1, 1, 1), "release first owner");
    const auto newTid = table.TryAcquireCompatSlot(2, 1, 2);
    Expect(!table.ReleaseCompatSlot(newTid, 1, 1, 1), "stale release wrong owner");
    Expect(table.GetCompatSlot(newTid)->inUse, "new owner slot still in use");

    const auto epochBefore = table.GetTableEpoch();
    table.ResetForLoad();
    Expect(table.GetTableEpoch() != epochBefore, "load epoch bumped");
    Expect(!table.ReleaseCompatSlot(oldTid, 1, 1, 1), "pre-load release invalid after ResetForLoad");

    Expect(table.TryAcquireCompatSlot(0, 1, 1) == kInvalidCompatThreadId, "invalid scene");
    Expect(table.TryAcquireCompatSlot(1, 1, 0) == kInvalidCompatThreadId, "invalid request");
    Expect(table.TryAcquireCompatSlot(kMaxPositiveHandle + 1, 1, 1) == kInvalidCompatThreadId, "31bit overflow scene");

    table.ResetForLoad();
    const auto boundTid = table.TryAcquireCompatSlot(7, 1, 7);
    std::atomic<bool> wrongThreadBlocked{ false };
    std::thread([&]() { wrongThreadBlocked = !table.TryReserveActorByFormId(kActor, 7, 1, EntryKind::CompatApi, boundTid); })
        .join();
    Expect(wrongThreadBlocked.load(), "wrong thread write rejected");

    table.ResetForLoad();
    SetSteadyClockForTests(nullptr);

    if (g_failures != 0) {
        std::println(stderr, "{} test(s) failed", g_failures);
        return EXIT_FAILURE;
    }
    std::println("Kagura ReservationTable tests: PASS");
    return EXIT_SUCCESS;
}