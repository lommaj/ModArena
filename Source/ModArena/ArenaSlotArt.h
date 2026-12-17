#pragma once

#include "CoreMinimal.h"

class AArenaState;

namespace ArenaSlotArt
{
bool Valid(const FString& Data,int32 Mask);

struct FRow
{
    FString Name;
    FLinearColor Tint=FLinearColor::Black;
    uint64 Icon=0;

    bool Pixel(int32 X,int32 Y) const
    {
        return uint32(X)<8 && uint32(Y)<8 && (Icon&(uint64(1)<<(63-8*Y-X)))!=0;
    }
};

struct FCatalog
{
    FRow Slots[9];
    const FRow* Find(int32 Slot) const
    {
        return uint32(Slot)<UE_ARRAY_COUNT(Slots) && Slots[Slot].Icon?&Slots[Slot]:nullptr;
    }
};

// Reject the entire presentation if any row fails. On failure Out is empty.
bool Parse(const FString& Data,int32 Mask,FCatalog& Out);

// Game thread. Borrow for the current draw only, indexed by physical slot.
const FCatalog& Resolve(const AArenaState& State);
FIntRect CellRect(int32 Width,int32 Height,int32 X,int32 Y);
}
