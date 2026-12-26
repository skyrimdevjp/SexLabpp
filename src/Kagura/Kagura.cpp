#include "Kagura/Kagura.h"
#include "Kagura/Core/ReservationTable.h"
#include "Kagura/Core/ThreadContext.h"

namespace Kagura
{
    void Init()
    {
        Core::BindGameThreadFromCurrent();
        Core::ReservationTable::GetSingleton().ResetForLoad();
        logger::info("Kagura core initialized (P1 S0/S1 reservation table)");
    }

    void Shutdown()
    {
        if (!Core::IsGameThread()) {
            logger::critical("Kagura::Shutdown called off game thread — reset skipped");
            return;
        }
        Core::ReservationTable::GetSingleton().ResetForLoad();
    }
}