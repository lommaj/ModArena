#pragma once
#include "CoreMinimal.h"

class USceneCaptureComponent2D;
class USkeletalMeshComponent;

namespace ArenaCrest
{
    // Owns only the three tagged cosmetic children of a dressed Rook.
    void Dress(USkeletalMeshComponent* Mesh,int32 Team);
    void Clear(USkeletalMeshComponent* Mesh);
    void ShowOnly(USkeletalMeshComponent* Mesh,USceneCaptureComponent2D* Capture);
}
