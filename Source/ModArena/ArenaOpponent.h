#pragma once

#include "CoreMinimal.h"
class AArenaState;
class USkeletalMeshComponent;
class USkinnedMeshComponent;

namespace ArenaOpponent
{
    const TCHAR* RosterPath(const AArenaState* State,int32 Style,int32 Team);
    void SnapshotMaterials(USkinnedMeshComponent* Target,const USkeletalMeshComponent* Source);
    // A fallen runner supplies its live outfit. Explicit legacy rigs still use split cuffs.
    // Pass OverrideAssetPath (e.g. TEXT("/Game/Rigs/Roster/SK_Q3_Ranger")) to force a specific roster model.
    void Dress(USkeletalMeshComponent* Mesh,int32 Style,int32 Team,bool bFallen=false,const TCHAR* OverrideAssetPath=nullptr,
               const USkeletalMeshComponent* Live=nullptr);
}
