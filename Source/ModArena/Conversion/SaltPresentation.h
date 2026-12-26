#pragma once
#include "SaltRun.h"

// Camera and world cues use the same replicated selector as the HUD.
// A newly relevant shooter can arrive after the multicast. In that case
// preserve the default quiet report instead of inventing a loud reveal.
namespace SaltPresentation
{
inline bool QuietCarbine(const AArenaRunner* Source)
{
    const auto* Salt=Cast<ASaltRunner>(Source);
    return !Salt || Salt->bSuppressed;
}

inline bool QuietCarbine(const AArenaState* State,int32 SourceId)
{
    if(State && SourceId!=INDEX_NONE){
        for(const auto& Player:State->PlayerArray)
            if(Player && Player->GetPlayerId()==SourceId)
                return QuietCarbine(Cast<AArenaRunner>(Player->GetPawn()));
    }
    return true;
}

inline FLinearColor Selector(bool Quiet)
{
    return FLinearColor(1.f,.28f,.04f)*(Quiet?1.5f:.02f);
}
}
