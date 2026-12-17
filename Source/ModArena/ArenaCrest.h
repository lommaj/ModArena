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
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    // World-space grid on the carrier cloth. No access to the team's glyph.
    enum class EPanel { Chest,Back,Left,Right };
    bool Surface(USkeletalMeshComponent& Mesh,EPanel Panel,int32 Grid,TArray<FVector>& Out);
#endif
}
