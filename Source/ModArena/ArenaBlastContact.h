#pragma once

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"

// For radial damage already accepted by the caller's range and cover test.
// A target-only query finds the exposed surface without selecting a different
// victim or changing falloff. Never use this helper for a direct weapon hit.
namespace ArenaBlast
{
inline FHitResult Contact(ACharacter& Target,const FVector& Origin)
{
    auto* Capsule=Target.GetCapsuleComponent();
    const FVector Center=Target.GetActorLocation();
    FHitResult Hit;
    if(!Origin.Equals(Center) &&
       Capsule->LineTraceComponent(Hit,Origin,Center,FCollisionQueryParams::DefaultQueryParam) &&
       !Hit.bStartPenetrating && !Origin.Equals(Hit.ImpactPoint)){
        Hit.TraceStart=Origin;
        Hit.TraceEnd=Center;
        return Hit;
    }
    // Fuses can expire inside a capsule. Preserve the outward impulse even
    // when there is no entry surface. A coincident center pushes upward.
    const FVector Normal=(Origin-Center).GetSafeNormal(UE_SMALL_NUMBER,-FVector::UpVector);
    Hit=FHitResult(&Target,Capsule,Center,Normal);
    Hit.TraceStart=Origin;
    Hit.TraceEnd=Center;
    return Hit;
}
}
