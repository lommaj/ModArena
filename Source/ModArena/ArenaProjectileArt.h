#pragma once

#include "CoreMinimal.h"

class AArenaState;
class UStaticMeshComponent;

// Upgrades authoritative and client-predicted projectile visuals from bare spheres
// to weapon-exact oriented 3D silhouettes across Base (Q3A), Unreal Shooter (UT99),
// Modern Strike (CS), and Squad Fortress (Q3F) with dynamic lighting and trails.
namespace ArenaProjectileArt
{
    // Per-flight presentation only. Never feed the rendered position back to prediction.
    struct FBarrelExit
    {
        int32 Player=INDEX_NONE;
        FVector First=FVector::ZeroVector, Tip=FVector::ZeroVector, Previous=FVector::ZeroVector;
        uint64 Frame=0;
        // Visual handoff for the removable Translocator disc only.
        TSharedPtr<struct FDiscPose> Disc;
        TSharedPtr<struct FOwnerPose> Pose;
        bool Started=false, Finished=false, Owner=false, RightPort=false;
#if WITH_EDITOR
        bool Audit=false, TrailSeen=false;
#endif
        FVector Position(const FVector& Point) const
        {
            const double Weight=1.-FMath::SmoothStep(0.,240.,FVector::Distance(First,Point));
            return Point+(Tip-First)*Weight;
        }
    };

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
                             FVector BeaconNormal = FVector::UpVector, FBarrelExit* Exit = nullptr);
    MODARENA_API void Retire(UStaticMeshComponent* Core);
    void FrameDetpipe(UStaticMeshComponent* Shell, AArenaState& State, FBarrelExit& Exit,
                      int32 Player, const FVector& At, bool Stuck);
}
