#pragma once

#include "CoreMinimal.h"

class AArenaState;
class UStaticMeshComponent;

// Upgrades authoritative and client-predicted projectile visuals from bare spheres
// to weapon-exact oriented 3D silhouettes across Base (Q3A), Unreal Shooter (UT99),
// Modern Strike (CS), and Squad Fortress (Q3F) with dynamic lighting and trails.
namespace ArenaProjectileArt
{
    enum class EArchetype : uint8
    {
        Rocket,
        Grenade,
        PlasmaBolt,
        BioGlob,
        RipperBlade,
        FlakShard,
        FlakShell,
        ShockCore,
        RedeemerNuke,
        Nail,
        TranslocatorDisc
    };

    MODARENA_API EArchetype Classify(uint8 Kind, bool bCircuit, bool bAlt = false, bool bShard = false, bool bRelay = false);
    MODARENA_API void Dress(UStaticMeshComponent* Core, AArenaState* State, uint8 Kind, bool bCircuit, bool bField,
                            bool bAlt = false, bool bShard = false, bool bRelay = false);
    MODARENA_API void Update(UStaticMeshComponent* Core, AArenaState* State, const FVector& At, const FVector& Velocity,
                             uint8 Kind, bool bCircuit, bool bField, float& TrailTimer, float Dt,
                             bool bAlt = false, bool bShard = false, bool bRelay = false,
                             FVector BeaconNormal = FVector::UpVector);
    MODARENA_API void Retire(UStaticMeshComponent* Core);
}
