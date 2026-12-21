#pragma once

#include "CoreMinimal.h"
class USkeletalMeshComponent;

namespace ArenaOpponent
{
    // Opt into split cuffs when dressing a fallen rig before physics takes over.
    // Pass OverrideAssetPath (e.g. TEXT("/Game/Rigs/Roster/SK_Q3_Ranger")) to force a specific roster model.
    void Dress(USkeletalMeshComponent* Mesh,int32 Style,int32 Team,bool bFallen=false,const TCHAR* OverrideAssetPath=nullptr);
}
