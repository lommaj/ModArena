#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;
class UMaterialInterface;

namespace ArenaRookFace
{
    // Shares the head detail component's visibility, portrait and transfer.
    inline constexpr int32 Section=2;
    void Add(UProceduralMeshComponent* Part,UMaterialInterface* Skin,uint32 Style);
}
