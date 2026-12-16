#pragma once
#include "CoreMinimal.h"

class AArenaRunner;

namespace ArenaIdentity
{
    // Preferences belong to the local player. Only the server assigns a
    // unique scoreboard name, team and one of the four built-in looks.
    constexpr int32 MaxName=20;
    FString Name();
    int32 Team();
    int32 Style();
    bool SaveName(const FString& Requested);
    void CycleTeam(int32 Direction);
    void CycleStyle(int32 Direction);
    FString LoginOptions();
    int32 PickTeam(const TArray<TObjectPtr<AArenaRunner>>& Players,const AArenaRunner* Joining);
}
