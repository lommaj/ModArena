#pragma once

#include "CoreMinimal.h"
#include "ArenaCatalog.h"

class UPoseableMeshComponent;
class UStaticMesh;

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
    // Weapon-specific root translation (in SK_Glove_R component space) that seats the
    // glove's palm and trigger finger directly onto the equipped mesh's pistol grip.
    FVector RootOffset = FVector::ZeroVector;
    float Flash = 0.f;
    float Reveal = 1.f;
    float Run = 0.f;
    float Stride = 0.f;
    float Air = 0.f;
    bool bStable = false;
    bool bReduced = false;
    bool bKnot = false;
    bool bWrench = false;
    bool bChime = false;
    bool bFold = false;
    bool bVault = false;
    bool bVortex = false;
    bool bPulse = false;
    bool bFlux = false;
    bool bChorus = false;
    bool bMinigun = false;
    bool bHammer = false;
    bool bTranslocator = false;
    bool bAnchor = false;
    bool bGlacier = false;
    bool bVeil = false;
    bool bSaltDeagle = false;
    bool bDeagle = false;
    bool bInjector = false;
    bool bCloseGrip = false;
    bool bDuetLeft = false;
};

struct FArenaGripBoneCache
{
    static constexpr int32 BoneCount = 17;
    static const FName BoneNames[BoneCount];

    TArray<FTransform> FullRefLocal;
    TArray<int32> FullParentIdx;
    int32 RootBoneIdx = INDEX_NONE;
    FName RootBoneName = TEXT("WristRig_R");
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

    // Measure (and cache) the weapon-local pistol-grip / handle centroid in cm from LOD0 geometry.
    bool PrecomputedWeaponGrip(ArenaCatalog::EForm Form, FVector& OutGrip);
    FVector MeasureWeaponGrip(const UStaticMesh* Mesh, ArenaCatalog::EForm Form);

    // Compute the SK_Glove_R root translation needed to place the glove's palm & trigger finger
    // onto the equipped weapon's pistol grip while staying safely clear of the aiming reticle.
    FVector FirstPersonGloveOffset(const UStaticMesh* Mesh, ArenaCatalog::EForm Form);

    // Canonical weapon-in-hand_r local rotation and palm center shared between MakeHeldCore
    // and UArenaLocomotionAnimInstance's 2-bone arm IK solver on SK_Mannequin / SK_Rook.
    FQuat WeaponInHandRotation(EArenaGripStyle Style);
    FVector HandPalmLocalOffset();
    FVector SupportPalmLocalOffset();
    constexpr double HeldScale = 1.25;
    inline const FVector LanceCuff(-16.,0.,0.);
    struct FContact
    {
        FVector Rear;
        FVector Front;
        bool bSupported = true;
    };
    const FContact* Contacts(ArenaCatalog::EForm Form);

    // Return authored third-person hand_r grip anchor refinement for a weapon form.
    FArenaHeldGripAnchor HeldAnchor(ArenaCatalog::EForm Form);

    // Team-tinted cuff signal color for SK_Glove_R's Signal material slot.
    FLinearColor TeamSignalColor(int32 Team, const FLinearColor& WeaponLight);

    // Compute and apply non-accumulating component-space poses to WristRig_R and all 17
    // articulated bones (cuff, hand, index/middle/ring/pinky/thumb) on SK_Glove_R.
    bool ApplyFirstPersonPose(UPoseableMeshComponent* Glove, const FArenaGripBoneCache& Cache, const FArenaGripInputs& Inputs);

    // Dedicated anatomical support-hand forend cradle / palm-cup pose (no extended trigger finger)
    // used on the left/off-hand glove when holding rifles, SMGs, shotguns, and launchers.
    bool ApplyFirstPersonSupportPose(UPoseableMeshComponent* Glove, const FArenaGripBoneCache& Cache,
        ArenaCatalog::EForm Form, float Pressure = 0.f, bool bLeftHand = false, bool bInjector = false,
        float ReloadGrip = 0.f, float Hook = 0.f);
}
