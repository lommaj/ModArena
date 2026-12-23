#pragma once
#include "CoreMinimal.h"
#include "BonePose.h"

class USkeletalMeshComponent;

// Only numerical data crosses from the game thread to pose evaluation.
struct FArenaGroundPose
{
    struct FSupport
    {
        double Height = 0.;
        FVector Normal = FVector::UpVector;
        FVector Point = FVector::ZeroVector;
    };
    FSupport Feet[2];
    bool bActive = false;

    void Sample(USkeletalMeshComponent* Mesh, float Dt, bool bGrounded, bool bReacting);
    // Signed pelvis translation already applied for uneven terrain.
    double Apply(FCompactPose& Pose, bool bJogging) const;
};
