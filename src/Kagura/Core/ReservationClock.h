#pragma once

#include <chrono>
#include <functional>

namespace Kagura::Core
{
    using SteadyTimePoint = std::chrono::steady_clock::time_point;
    using SteadyDuration = std::chrono::steady_clock::duration;

    SteadyTimePoint SteadyNow() noexcept;

    std::chrono::milliseconds ReservationTimeout() noexcept;

    // 単体試験用。nullptr で実時間に戻す。
    void SetSteadyClockForTests(std::function<SteadyTimePoint()> overrideFn);

}  // namespace Kagura::Core