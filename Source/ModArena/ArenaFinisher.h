#pragma once

#include "Core/ArenaRules.h"
#include "GameFramework/Character.h"

// Shared death presentation. Never infer a volley from damage, rapid fire,
// current weapon selection or a previous hit. Distances are in centimetres.
namespace ArenaFinisher
{
constexpr double CloseRange = 300.;

inline EArenaFatalSource Volley(const FVector& Origin, const FHitResult& Hit, int32 PelletCount)
{
    return PelletCount>=4 && Hit.bBlockingHit &&
        FVector::DistSquared(Origin,Hit.ImpactPoint)<=FMath::Square(CloseRange)
        ? EArenaFatalSource::CloseVolley : EArenaFatalSource::Ordinary;
}

// Confirm the chest after resolving the bone on the killing contact.
inline bool Chest(const FHitResult& Hit)
{
    const FName Bone=Hit.BoneName;
    if (!Bone.IsNone()) return Bone=="spine_02" || Bone=="spine_03" || Bone=="spine_04" || Bone=="spine_05";
    // A fast projectile can meet the movement capsule before the next
    // substep reaches the skeleton. Use only the central upper torso here.
    if (const ACharacter* Victim=Cast<ACharacter>(Hit.GetActor())){
        const FVector Local=Victim->GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
        return Local.Z>=8. && Local.Z<=48. && FMath::Abs(Local.Y)<=14.;
    }
    return false;
}

// Only an actual hit on a removable branch can take it off. The torso
// stays intact unless the server selected an explicit breakup.
inline float CutChance(FName Joint, uint8 Severity)
{
    const float Load=FMath::Clamp(Severity/100.f,0.f,1.f);
    if (Joint=="hand_l" || Joint=="hand_r" || Joint=="foot_l" || Joint=="foot_r")
        return 1.f;
    if (Joint=="lowerarm_l" || Joint=="lowerarm_r" || Joint=="calf_l" || Joint=="calf_r")
        return .72f+.24f*Load;
    if (Joint=="upperarm_l" || Joint=="upperarm_r" || Joint=="thigh_l" || Joint=="thigh_r")
        return .25f+.30f*Load;
    return 0.f;
}

// Read the whole branch before HideBoneByName terminates its physics bodies.
float BranchMass(const USkeletalMeshComponent& Mesh,FName Joint);

// For a given impact energy, launch speed falls with the square root of
// the detached mass. The floor protects against tiny or missing bodies.
inline double LaunchScale(double Kg)
{
    return FMath::Sqrt(2./FMath::Max(.5,Kg));
}
}
