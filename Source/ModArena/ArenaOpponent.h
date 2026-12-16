#pragma once

#include "CoreMinimal.h"
class USkeletalMeshComponent;

namespace ArenaOpponent
{
    // Opt into split cuffs when dressing a fallen rig before physics takes over.
    void Dress(USkeletalMeshComponent* Mesh,int32 Style,int32 Team,bool bFallen=false);
}
