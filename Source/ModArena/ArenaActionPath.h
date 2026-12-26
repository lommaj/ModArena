#pragma once
#include "CoreMinimal.h"

inline constexpr const TCHAR* ArenaArcNeedle=TEXT("/Game/Pickups/Armory/Actions/SM_Arc158_Needle");
inline constexpr const TCHAR* ArenaArcStock=TEXT("/Game/Pickups/Armory/SM_Arc158");
inline int32 ArenaActionCount(const FString& Collector)
{
    return Collector==ArenaArcStock?3:1;
}

inline FString ArenaActionPath(const FString& Stock)
{
    return (Stock.StartsWith(TEXT("SM_Crew_"))?TEXT("/Game/Pickups/Relay/Crew/"):TEXT("/Game/Pickups/Armory/Actions/"))
        +Stock+TEXT("_Action");
}
