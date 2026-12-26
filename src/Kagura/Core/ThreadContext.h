#pragma once

namespace Kagura::Core
{
    void BindGameThreadFromCurrent() noexcept;

    [[nodiscard]] bool IsGameThread() noexcept;

    void AssertGameThread() noexcept;

}  // namespace Kagura::Core