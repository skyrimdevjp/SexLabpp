#include "Kagura/Core/ThreadContext.h"

#include <atomic>
#include <cassert>
#include <thread>

namespace Kagura::Core
{
    namespace
    {
        std::atomic<std::thread::id> g_gameThread{};
    }

    void BindGameThreadFromCurrent() noexcept
    {
        g_gameThread.store(std::this_thread::get_id(), std::memory_order_release);
    }

    bool IsGameThread() noexcept
    {
        const auto bound = g_gameThread.load(std::memory_order_acquire);
        if (bound == std::thread::id{}) {
            return true;
        }
        return bound == std::this_thread::get_id();
    }

    void AssertGameThread() noexcept
    {
#ifndef KAGURA_UNIT_TEST
        const auto bound = g_gameThread.load(std::memory_order_acquire);
        if (bound == std::thread::id{}) {
            return;
        }
        assert(bound == std::this_thread::get_id() && "Kagura reservation table must run on the game thread");
#endif
    }
}