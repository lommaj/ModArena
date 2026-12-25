#pragma once
#include "CoreMinimal.h"

class AArenaState;
namespace Skyline
{
    void LaunchPad(AArenaState& S,FVector At,FVector Target,float Radius,FLinearColor Color);
    bool CladArena(AArenaState& S);
    void Dress(AArenaState& S);
}
