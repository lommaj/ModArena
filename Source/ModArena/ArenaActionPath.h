#pragma once
#include "CoreMinimal.h"

inline FString ArenaActionPath(const FString& Stock)
{
    return (Stock.StartsWith(TEXT("SM_Crew_"))?TEXT("/Game/Pickups/Relay/Crew/"):TEXT("/Game/Pickups/Armory/Actions/"))
        +Stock+TEXT("_Action");
}
