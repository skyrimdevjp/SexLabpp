#include "Kagura/Core/ReservationClock.h"

namespace Kagura::Core
{
    namespace
    {
        std::function<SteadyTimePoint()>* TestClockOverride() noexcept
        {
            static std::function<SteadyTimePoint()> fn;
            return &fn;
        }
    }

    SteadyTimePoint SteadyNow() noexcept
    {
        const auto& hook = *TestClockOverride();
        if (hook)
            return hook();
        return std::chrono::steady_clock::now();
    }

    std::chrono::milliseconds ReservationTimeout() noexcept
    {
        return std::chrono::seconds(30);
    }

    void SetSteadyClockForTests(std::function<SteadyTimePoint()> overrideFn)
    {
        *TestClockOverride() = std::move(overrideFn);
    }
}