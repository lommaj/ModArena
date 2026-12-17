#pragma once
#include "CoreMinimal.h"

class USkeletalMeshComponent;
class USceneCaptureComponent2D;

namespace ArenaRookHair
{
    // Local, approved kit indices only. Keep these details independent of team.
    void Dress(USkeletalMeshComponent* Mesh,uint32 Style);
    void Clear(USkeletalMeshComponent* Mesh);
    void AddToPortrait(USkeletalMeshComponent* Mesh,USceneCaptureComponent2D* Capture);
}
