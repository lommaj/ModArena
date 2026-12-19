#pragma once

#include "CoreMinimal.h"

class AArenaState;
class UStaticMeshComponent;

// Upgrades authoritative and client-predicted projectile visuals from bare spheres
// to oriented 3D weapon chassis (rockets with fins & exhaust light, tumbling
// grenades, spinning ripper blades, and plasma containment rings) plus Niagara
// exhaust contrails while keeping the root UStaticMeshComponent intact.
namespace ArenaProjectileArt
{
    enum class EArchetype : uint8
    {
        Rocket,
        Grenade,
        Disc,
        Plasma,
        Bolt
    };

    MODARENA_API EArchetype Classify(uint8 Kind, bool bCircuit);
    MODARENA_API void Dress(UStaticMeshComponent* Core, AArenaState* State, uint8 Kind, bool bCircuit, bool bField);
    MODARENA_API void Update(UStaticMeshComponent* Core, AArenaState* State, const FVector& At, const FVector& Velocity,
                             uint8 Kind, bool bCircuit, bool bField, float& TrailTimer, float Dt);
    MODARENA_API void Retire(UStaticMeshComponent* Core);
}
