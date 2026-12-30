#pragma once

#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// Block maps written by a plan: one solid with every room cut out of it, so no wall, floor or ceiling can leave a gap.
namespace BlockPlan
{
using SaltMapCommon::ESaltMat;
struct FLook { FLinearColor Tint; int32 Kind; ESaltMat Mat; };
struct FBlock { double X0, Y0, X1, Y1, Z0, Z1; int32 Look; };
struct FSlope { bool bEast; double From, To, Across, Width, FromZ, ToZ, Base; int32 Look; };
struct FSign { FVector At; double Yaw; const TCHAR* Words; FLinearColor Col; };
struct FLampAt { FVector At; FLinearColor Col; float Power, Radius; };
struct FPlan
{
    const TCHAR* Map;
    FBox World;
    TArrayView<const FLook> Looks;
    TArrayView<const FBlock> Blocks;
    const TArray<FBlock>& Core;      // Core lies 3 cm inside and is never seen: it stops shots along a joint
    const TArray<FSlope>& Slopes;
    const TArray<SaltMap::FSaltLadder>& Ladders;
    const TArray<TArray<FVector>>& Lanes, &Jumps;      // Jumps: gaps crossed in low gravity, from and to
    const TArray<FSign>& Signs;
    const TArray<FLampAt>& Lamps;
};
const FPlan* Find(const FString& Layout);
void Build(AArenaState& S, const FPlan& Plan);
}
