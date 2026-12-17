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
    constexpr int32 KitCount=4;
    const TCHAR* KitName(int32 Index);
    const TCHAR* KitId(int32 Index);
    struct FProfile
    {
        FString Display=TEXT("Player");
        int32 TeamPreference=-1,Outfit=0;
        int32 PreviewSide=-1,Angle=0;
        bool CloseUp=false;
        bool SetDisplay(const FString& Text);
        void Load();
        bool Apply() const;
    };
    FString LoginOptions();
    int32 PickTeam(const TArray<TObjectPtr<AArenaRunner>>& Players,const AArenaRunner* Joining);
}
