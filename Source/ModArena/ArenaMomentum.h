#pragma once

#include "CoreMinimal.h"
#include "BonePose.h"

class USkeletalMesh;
class USkeletalMeshComponent;

// The game thread tracks velocity, heading and the last support contact.
// Evaluation consumes only the numeric pose adjustments below.
struct FArenaMomentum
{
    void SetProfile(USkeletalMeshComponent* Mesh);
    void Advance(float Dt,FVector Velocity,FVector Facing,bool Grounded,float Load);
    void Apply(FCompactPose& Pose) const;

private:
    friend class FArenaMomentumTest;
    TWeakObjectPtr<USkeletalMeshComponent> Source;
    TWeakObjectPtr<USkeletalMesh> Model;
    float LeanScale=1.f, Response=1.f, StopDepth=1.f;
    FVector Flow=FVector::ZeroVector, LastHeading=FVector::ZeroVector;
    FTransform LastBase=FTransform::Identity;
    FVector Anchor=FVector::ZeroVector;
    float StopTime=0.f;
    bool bMoving=false;

    // X / Y are component-space tilt in degrees, Z is hip yaw lag.
    FVector Tilt=FVector::ZeroVector, TiltRate=FVector::ZeroVector;
    float Look=0.f, LookRate=0.f;
    float Weight=0.f, Plant=0.f, Sink=0.f;
    int32 Contact=INDEX_NONE;
    FVector ToeTarget=FVector::ZeroVector;
};
