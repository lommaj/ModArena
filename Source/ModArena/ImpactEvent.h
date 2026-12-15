#pragma once
#include "CoreMinimal.h"

// Presentation only. Sequence increases per rig, including across Rebuild.
// The event carries neither damage authority nor a reference to a match.
struct FArenaImpact
{
    FName Region;
    FVector Position;
    FVector Direction;
    float Intensity;
    uint32 Seed;
    uint32 Sequence;
    bool Cut;
};
