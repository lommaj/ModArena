#pragma once

#include "CoreMinimal.h"
#include "ArenaCatalog.h"

class UPoseableMeshComponent;

// Weapon handling posture classes spanning all 36 ModArena catalog forms.
enum class EArenaGripStyle : uint8
{
    None = 0,
    OneHanded,
    TwoHandedRifle,
    HeavyLauncher,
    PairedDual,
    MeleeBlade,
    Count
};

struct FArenaHeldGripAnchor
{
    // Fine local offset in hand_r space (X=forward along bore, Y=right, Z=up) in cm.
    FVector LocalOffset = FVector::ZeroVector;
    // Fine local wrist alignment rotation in degrees.
    FRotator LocalRotation = FRotator::ZeroRotator;
    // Multiplier applied on top of base collector 3P hand scale.
    float ScaleMultiplier = 1.f;
};

struct FArenaGripInputs
{
    EArenaGripStyle Style = EArenaGripStyle::TwoHandedRifle;
    float Flash = 0.f;
    float Reveal = 1.f;
    float Run = 0.f;
    float Stride = 0.f;
    float Air = 0.f;
    bool bStable = false;
    bool bReduced = false;
};

struct FArenaGripBoneCache
{
    static constexpr int32 BoneCount = 17;
    static const FName BoneNames[BoneCount];

    TArray<FTransform> FullRefLocal;
    TArray<int32> FullParentIdx;
    int32 SkeletonIndices[BoneCount] = {};
    FTransform RefCS[BoneCount];
    bool bValid[BoneCount] = {};
    bool bInitialized = false;

    void InitializeFromMesh(const UPoseableMeshComponent* Glove);
};

namespace ArenaGripPose
{
    // Classify any of the 36 weapon forms into its authored grip family.
    EArenaGripStyle Classify(ArenaCatalog::EForm Form);

    // Return authored third-person hand_r grip anchor refinement for a weapon form.
    FArenaHeldGripAnchor HeldAnchor(ArenaCatalog::EForm Form);

    // Team-tinted cuff signal color for SK_Glove_R's Signal material slot.
    FLinearColor TeamSignalColor(int32 Team, const FLinearColor& WeaponLight);

    // Compute and apply non-accumulating component-space poses to all 17 articulated
    // bones (cuff, hand, index/middle/ring/pinky/thumb) on SK_Glove_R.
    // Returns true if bone transforms were updated.
    bool ApplyFirstPersonPose(UPoseableMeshComponent* Glove, const FArenaGripBoneCache& Cache, const FArenaGripInputs& Inputs);
}
