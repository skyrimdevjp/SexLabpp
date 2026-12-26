#pragma once

namespace Kagura::Core
{
    // v3 §9.3 / PR #1 第5項: 占有表はゲーム（メイン）スレッド専用。Papyrus VM からは直接触らない。
    void BindGameThreadFromCurrent() noexcept;

    void AssertGameThread() noexcept;

}  // namespace Kagura::Core