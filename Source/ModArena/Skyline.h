#pragma once
#include "CoreMinimal.h"

class AArenaState;
class AActor;
namespace Skyline
{
    void LaunchPad(AArenaState& S,FVector At,FVector Target,float Radius,FLinearColor Color);
    bool CladArena(AArenaState& S);
    void Dress(AArenaState& S);
    void DressNeonFort(AArenaState& S);
    bool NeonFortReady();
    bool DressOutpost(AArenaState& S);
    bool HasOutpost(const AActor& S);
    bool DressDesert(AArenaState& S);
    bool HasDesert(const AActor& S);
    float DesertFill();
    void DressNukeNight(AArenaState& S);
    bool HasNukeNight(const AActor& S);
    float NukeNightFill();
    float OutpostFill(const AActor& S,float Day);
    float NeonFortFill(const AArenaState& S,float Day);
}
