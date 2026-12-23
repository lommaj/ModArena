#pragma once

#include "CoreMinimal.h"
#include "BonePose.h"

class USkeletalMeshComponent;
struct FArenaInjury;

// Secondary motion outlives the short strike. Evaluate against the sampled
// pose, so the limp follows the real supporting foot in every jog direction.
struct FArenaInjuryPose
{
    float Leg=0, Arm=0, Distress=0, Breath=0;
    float LegBias=0, ArmBias=0; // anatomical left -1, right +1
    void Sync(const FArenaInjury& Marker, double Now);
    void Advance(float Dt);
    void Apply(FCompactPose& Pose, double GroundSpeed, bool Grounded, float Load) const;
    bool Active() const {return Leg+Arm+Distress>.001f;}
private:
    struct FChannel
    {
        float Age=100.f, Strength=0.f;
        float Weight(float Duration) const;
    };
    FChannel Limb, Shoulder, Chest;
    float FootSide=0, HandSide=0;
    double Time=0;
};

// Component-space reaction, independent of the input and movement simulations.
// Only the animation instance samples world geometry. The worker gets a copy.
struct FArenaReaction
{
    struct FJoint
    {
        FVector Angle = FVector::ZeroVector; // rotation vector in degrees
        FVector Speed = FVector::ZeroVector;
    };
    struct FFloor
    {
        double Height = 0.;
        FVector Normal = FVector::UpVector;
    };
    FJoint Shoulder[2], Elbow[2], Hip[2], Shin[2], Torso, Neck;
    float Guard[2]{};
    float Knee = 0.f, Brace = 0.f, Step = 0.f, Collapse = 0.f;
    int32 KneeSide = 0; // -1 left, +1 right
    // Knee is the load envelope. Only stance zero actually touches a knee down.
    uint8 Stance = 0, UpperStyle = 0;
    // Underdamped for ~90 ms snap and ~360 ms recovery so individual rounds
    // read clearly at match distance instead of vanishing in 12 frames.
    float Resistance = 1.f, Damping = .56f;
    bool bFullBody = false;
    bool Active() const { return Remaining > 0.f; }
    double TravelCm() const { return Travel.Size(); }
    // Offset is from the struck joint to contact in mesh space. Strength is normalized.
    void Strike(FName Bone, FVector Offset, FVector Direction, float Strength, bool FullBody,
                bool bPlanted = true, bool bGrounded = true, float Age = 0.f, float Variation = 0.f,
                uint8 Style = 0, bool bCombat = false);
    void Advance(float Dt, bool bGrounded = true, bool bRunning = false);
    void LoadStride(bool Right,float Strength);
    float Stumble=0.f;
    float StumbleRate=0.f;
    void SampleGround(USkeletalMeshComponent* Mesh);
    void Apply(FCompactPose& Pose, bool bArmed, double GroundShift) const;

private:
    float Remaining = 0.f, Hold = 0.f, BraceHold = 0.f, StepHold = 0.f, CollapseHold = 0.f;
    float GuardSpeed[2]{};
    uint8 GuardStyle[2]{};
    FJoint Flinch; // follow-through of the chest and shoulder line
    FVector Travel=FVector::ZeroVector, TravelRate=FVector::ZeroVector; // pelvis displacement in cm
    FVector2D ImpactDir2D=FVector2D(0.,-1.); // component-space horizontal hit direction for directional stagger
    float KneeRate = 0.f, BraceRate = 0.f, StepRate = 0.f, CollapseRate = 0.f;
    float Push = 0.f, PushRate = 0.f, RecoveryBias = 0.f;
    FFloor Feet[2], Patella;
    // Component-space ankle targets shared by the floor probes and leg IK.
    FVector StandingFoot(bool Rear) const
    {
        if (Stance==1)
            return Rear ? FVector(-KneeSide*18.,-43.,0.) : FVector(KneeSide*18.,24.,0.);
        return Rear ? FVector(-KneeSide*22.,-8.,0.) : FVector(KneeSide*38.,6.,0.);
    }
};
