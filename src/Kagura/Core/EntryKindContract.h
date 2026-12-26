#pragma once

#include "Kagura/Core/Types.h"

namespace Kagura::Core
{
    // P1 S0/S1: 互換 15 枠は CompatApi のみ。NativeApi は枠を使わず、S2 以降で実装予定。
    [[nodiscard]] bool IsKnownEntryKind(EntryKind entry) noexcept;

    [[nodiscard]] bool IsEntryKindAllowedForCompatSlot(EntryKind entry) noexcept;
}