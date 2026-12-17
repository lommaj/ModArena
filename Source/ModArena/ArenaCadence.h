#pragma once

#include "CoreMinimal.h"

// Preserve the fraction of a normal frame spent waiting for the next input
// sample. Hitches, idle time and multiple skipped periods never earn actions.
namespace ArenaCadence
{
constexpr float MaxRemainder=1.f/30.f;
constexpr float ServerTolerance=.01f;

inline float Deadline(float Now,float Previous,float Period)
{
    // Previous is the earliest accepted server time. Keep the existing input
    // tolerance, but do not subtract it afresh from every consecutive period.
    // No client time, claimed rate or local remainder is trusted here.
    const float Late=Now-(Previous+ServerTolerance);
    const float Anchor=Previous>=0 && Late<=MaxRemainder+.0001f?
        Previous+ServerTolerance:Now;
    return Anchor+Period-ServerTolerance;
}

struct FHold
{
    uint64 Frame=MAX_uint64;
    uint32 Life=0;
    uint8 Slot=255;
    bool Alternate=false;

    bool Sample(uint64 CurrentFrame,uint32 CurrentLife,uint8 CurrentSlot,bool Secondary)
    {
        const bool Same=Frame!=MAX_uint64 && Frame+1==CurrentFrame && Life==CurrentLife &&
            Slot==CurrentSlot && Alternate==Secondary;
        Frame=CurrentFrame;
        Life=CurrentLife;
        Slot=CurrentSlot;
        Alternate=Secondary;
        return Same;
    }
};

inline float Restart(float Period,float Remaining,float Dt,bool SameHold)
{
    if(!SameHold || Dt<=0 || Dt>MaxRemainder+.0001f || Remaining<=-Dt || Remaining>0) return Period;
    return Period-FMath::Min(-Remaining,Period*.5f);
}
}
