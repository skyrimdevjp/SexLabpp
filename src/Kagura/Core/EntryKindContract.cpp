#include "Kagura/Core/EntryKindContract.h"

namespace Kagura::Core
{
    bool IsKnownEntryKind(EntryKind entry) noexcept
    {
        switch (entry) {
        case EntryKind::None:
        case EntryKind::CompatApi:
        case EntryKind::NativeApi:
            return true;
        default:
            return false;
        }
    }

    bool IsEntryKindAllowedForCompatSlot(EntryKind entry) noexcept
    {
        return entry == EntryKind::CompatApi;
    }
}