#include "ArenaGripPose.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

const FName FArenaGripBoneCache::BoneNames[FArenaGripBoneCache::BoneCount] = {
    TEXT("cuff"),
    TEXT("hand"),
    TEXT("index_01"),  TEXT("index_02"),  TEXT("index_03"),
    TEXT("middle_01"), TEXT("middle_02"), TEXT("middle_03"),
    TEXT("ring_01"),   TEXT("ring_02"),   TEXT("ring_03"),
    TEXT("pinky_01"),  TEXT("pinky_02"),  TEXT("pinky_03"),
    TEXT("thumb_01"),  TEXT("thumb_02"),  TEXT("thumb_03")
};

void FArenaGripBoneCache::InitializeFromMesh(const UPoseableMeshComponent* Glove)
{
    bInitialized = false;
    FullRefLocal.Reset();
    FullParentIdx.Reset();
    for (int32 I = 0; I < BoneCount; ++I)
    {
        SkeletonIndices[I] = INDEX_NONE;
        RefCS[I] = FTransform::Identity;
        bValid[I] = false;
    }
    if (!Glove) return;
    const USkinnedAsset* Asset = Glove->GetSkinnedAsset();
    if (!Asset) return;
    const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
    const int32 TotalBones = Ref.GetNum();
    if (TotalBones <= 0) return;

    FullRefLocal = Ref.GetRefBonePose();
    FullParentIdx.SetNumUninitialized(TotalBones);
    TArray<FTransform> AllCS;
    AllCS.SetNumUninitialized(TotalBones);
    for (int32 B = 0; B < TotalBones; ++B)
    {
        const int32 Parent = Ref.GetParentIndex(B);
        FullParentIdx[B] = Parent;
        AllCS[B] = (Parent != INDEX_NONE) ? (FullRefLocal[B] * AllCS[Parent]) : FullRefLocal[B];
    }

    int32 Found = 0;
    for (int32 I = 0; I < BoneCount; ++I)
    {
        const int32 BoneIdx = Ref.FindBoneIndex(BoneNames[I]);
        if (BoneIdx == INDEX_NONE) continue;
        SkeletonIndices[I] = BoneIdx;
        RefCS[I] = AllCS[BoneIdx];
        bValid[I] = true;
        ++Found;
    }
    bInitialized = Found > 0;
}

namespace ArenaGripPose
{
EArenaGripStyle Classify(ArenaCatalog::EForm Form)
{
    using ArenaCatalog::EForm;
    switch (Form)
    {
    // Compact sidearms & one-handed utility tools
    case EForm::Spark:
    case EForm::Veil:
    case EForm::Kite:
        return EArenaGripStyle::OneHanded;

    // Dual-emitter / paired & rotary gauntlet grips
    case EForm::Duet:
    case EForm::Flux:
        return EArenaGripStyle::PairedDual;

    // Close-quarters combat blade
    case EForm::Knot:
        return EArenaGripStyle::MeleeBlade;

    // Heavy launchers, cannons, and high-recoil launchers
    case EForm::Comet:
    case EForm::Vortex:
    case EForm::Arc:
    case EForm::Eclipse:
    case EForm::Crown:
    case EForm::Warden:
        return EArenaGripStyle::HeavyLauncher;

    // Carbines, rifles, shotguns, SMGs, railguns, and beam rifles
    case EForm::Pulse:
    case EForm::Tide:
    case EForm::Nova:
    case EForm::Prism:
    case EForm::Beam:
    case EForm::Frost:
    case EForm::Surge:
    case EForm::Wave:
    case EForm::Skip:
    case EForm::Reach:
    case EForm::Fold:
    case EForm::Chime:
    case EForm::SaltPrism:
    case EForm::Loop:
    case EForm::Vault:
    case EForm::Chorus:
    case EForm::Needle:
    case EForm::Nexus:
    case EForm::Bloom:
    case EForm::Wisp:
    case EForm::Courier:
    case EForm::Mender:
    case EForm::Anchor:
    case EForm::Weaver:
    default:
        return EArenaGripStyle::TwoHandedRifle;
    }
}

FArenaHeldGripAnchor HeldAnchor(ArenaCatalog::EForm Form)
{
    using ArenaCatalog::EForm;
    const EArenaGripStyle Style = Classify(Form);
    switch (Style)
    {
    case EArenaGripStyle::OneHanded:
        return { FVector(1.8, 0.0, 1.2), FRotator(-3.f, 0.f, 0.f), 0.94f };
    case EArenaGripStyle::PairedDual:
        return { FVector(2.2, -0.8, 0.8), FRotator(-2.f, 4.f, 0.f), 0.98f };
    case EArenaGripStyle::MeleeBlade:
        return { FVector(1.0, 0.0, 2.4), FRotator(-14.f, 6.f, -8.f), 0.92f };
    case EArenaGripStyle::HeavyLauncher:
        return { FVector(-1.5, 0.6, 2.2), FRotator(4.f, -2.f, 0.f), 1.06f };
    case EArenaGripStyle::TwoHandedRifle:
    default:
        // Long precision rifles benefit from slightly recessed stock alignment.
        if (Form == EForm::SaltPrism || Form == EForm::Prism || Form == EForm::Needle || Form == EForm::Beam)
        {
            return { FVector(-1.2, 0.0, 1.0), FRotator(2.f, 0.f, 0.f), 1.02f };
        }
        return { FVector(0.5, 0.0, 0.8), FRotator(0.f, 0.f, 0.f), 1.0f };
    }
}

FLinearColor TeamSignalColor(int32 Team, const FLinearColor& WeaponLight)
{
    if (Team == 0) return FLinearColor(1.0f, 0.085f, 0.045f, 1.0f);
    if (Team == 1) return FLinearColor(0.055f, 0.44f, 1.0f, 1.0f);
    return WeaponLight;
}

bool ApplyFirstPersonPose(UPoseableMeshComponent* Glove, const FArenaGripBoneCache& Cache, const FArenaGripInputs& Inputs)
{
    if (!Glove || !Glove->GetSkinnedAsset() || !Cache.bInitialized) return false;

    const float FirePulse = FMath::Clamp(Inputs.Flash / 0.085f, 0.f, 1.f);
    const float MotionScale = Inputs.bStable ? 0.f : (Inputs.bReduced ? 0.22f : 1.f);
    const float RevealFrac = Inputs.bStable ? 0.f : FMath::Square(1.f - FMath::Clamp(Inputs.Reveal, 0.f, 1.f));

    // Style-specific baseline finger and wrist shaping (small bounded degrees so
    // SK_Glove_R vertices never invade reticle clearance or near-clip margins).
    float IndexBaseDeg = 0.f;
    float GripTightenDeg = 0.f;
    float ThumbBraceDeg = 0.f;
    float WristPitchDeg = 0.f;
    float WristRollDeg = 0.f;
    switch (Inputs.Style)
    {
    case EArenaGripStyle::OneHanded:
        IndexBaseDeg = -1.2f;
        GripTightenDeg = 1.6f;
        ThumbBraceDeg = 2.0f;
        WristPitchDeg = -1.0f;
        WristRollDeg = 0.8f;
        break;
    case EArenaGripStyle::PairedDual:
        IndexBaseDeg = -0.6f;
        GripTightenDeg = 1.2f;
        ThumbBraceDeg = 1.4f;
        WristPitchDeg = -0.5f;
        WristRollDeg = -1.4f;
        break;
    case EArenaGripStyle::MeleeBlade:
        IndexBaseDeg = -3.2f;
        GripTightenDeg = 3.4f;
        ThumbBraceDeg = 3.0f;
        WristPitchDeg = -1.8f;
        WristRollDeg = -2.2f;
        break;
    case EArenaGripStyle::HeavyLauncher:
        IndexBaseDeg = 0.8f;
        GripTightenDeg = -0.8f;
        ThumbBraceDeg = -1.0f;
        WristPitchDeg = 1.2f;
        WristRollDeg = 0.5f;
        break;
    case EArenaGripStyle::TwoHandedRifle:
    default:
        break;
    }

    // Dynamic trigger travel: open slightly at rest, squeeze cleanly back to authored trigger point on FirePulse.
    const float IndexRelax = Inputs.bStable ? 0.f : (Inputs.bReduced ? 0.55f : 2.5f) * (1.f - FirePulse);
    const float GripSqueeze = GripTightenDeg + FirePulse * MotionScale * 1.8f;
    const float CuffRecoil = MotionScale * (-FMath::Clamp(Inputs.Air, -1.f, 1.f) * 1.1f + RevealFrac * 3.0f);
    const float CuffSway = MotionScale * FMath::Clamp(Inputs.Run, 0.f, 1.3f) * FMath::Sin(Inputs.Stride) * 0.8f;
    const float ThumbDynamic = ThumbBraceDeg + FirePulse * MotionScale * 1.2f;

    // Collect component-space delta rotations per articulated bone, then run exact
    // parent-to-child forward kinematics so rigid finger bone lengths stay 100% intact.
    const int32 TotalBones = Cache.FullRefLocal.Num();
    if (TotalBones <= 0) return false;

    TArray<FQuat> BoneDeltaCS;
    BoneDeltaCS.Init(FQuat::Identity, TotalBones);

    auto SetDelta = [&](int32 Slot, const FVector& Axis, float Degrees) {
        if (!Cache.bValid[Slot] || FMath::IsNearlyZero(Degrees, 1e-4f)) return;
        const int32 SkelIdx = Cache.SkeletonIndices[Slot];
        if (BoneDeltaCS.IsValidIndex(SkelIdx))
        {
            BoneDeltaCS[SkelIdx] = (FQuat(Axis, FMath::DegreesToRadians(Degrees)) * BoneDeltaCS[SkelIdx]).GetNormalized();
        }
    };

    // 0: cuff, 1: hand
    SetDelta(0, FVector::RightVector, CuffRecoil + WristPitchDeg * 0.4f);
    SetDelta(1, FVector::ForwardVector, WristRollDeg + CuffSway);

    // 2..4: index_01..03 (trigger finger: exact ref pose at FirePulse=1 or Stable on TwoHandedRifle)
    SetDelta(2, FVector::UpVector, IndexBaseDeg * 0.4f);
    SetDelta(3, FVector::UpVector, IndexBaseDeg + IndexRelax);
    SetDelta(4, FVector::UpVector, IndexBaseDeg * 0.5f);

    // 5..7: middle_01..03
    SetDelta(5, FVector::UpVector, -GripSqueeze * 0.35f);
    SetDelta(6, FVector::UpVector, -GripSqueeze * 0.65f);
    SetDelta(7, FVector::UpVector, -GripSqueeze * 0.45f);

    // 8..10: ring_01..03
    SetDelta(8, FVector::UpVector, -GripSqueeze * 0.35f);
    SetDelta(9, FVector::UpVector, -GripSqueeze * 0.60f);
    SetDelta(10, FVector::UpVector, -GripSqueeze * 0.40f);

    // 11..13: pinky_01..03
    SetDelta(11, FVector::UpVector, -GripSqueeze * 0.30f);
    SetDelta(12, FVector::UpVector, -GripSqueeze * 0.55f);
    SetDelta(13, FVector::UpVector, -GripSqueeze * 0.35f);

    // 14..16: thumb_01..03
    SetDelta(14, FVector::RightVector, ThumbDynamic * 0.45f);
    SetDelta(15, FVector::RightVector, ThumbDynamic * 0.55f);
    SetDelta(16, FVector::RightVector, ThumbDynamic * 0.35f);

    TArray<FTransform> PosedCS;
    PosedCS.SetNumUninitialized(TotalBones);
    for (int32 B = 0; B < TotalBones; ++B)
    {
        const int32 Parent = Cache.FullParentIdx[B];
        FTransform CS = (Parent != INDEX_NONE) ? (Cache.FullRefLocal[B] * PosedCS[Parent]) : Cache.FullRefLocal[B];
        if (!BoneDeltaCS[B].IsIdentity())
        {
            CS.SetRotation((BoneDeltaCS[B] * CS.GetRotation()).GetNormalized());
        }
        PosedCS[B] = CS;
    }

    for (int32 I = 0; I < FArenaGripBoneCache::BoneCount; ++I)
    {
        if (!Cache.bValid[I]) continue;
        Glove->SetBoneTransformByName(FArenaGripBoneCache::BoneNames[I], PosedCS[Cache.SkeletonIndices[I]], EBoneSpaces::ComponentSpace);
    }

    return true;
}
} // namespace ArenaGripPose

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "ArenaAnimInstance.h"
#include "ArenaOpponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaHandsAndGripsTest, "ModArena.Gear.HandsAndGrips",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaHandsAndGripsTest::RunTest(const FString&)
{
    // 1. Exhaustive classification across all 36 catalog forms covering all 5 grip styles.
    TSet<EArenaGripStyle> SeenStyles;
    for (uint32 I = 0; I < uint32(ArenaCatalog::EForm::Count); ++I)
    {
        const auto Form = static_cast<ArenaCatalog::EForm>(I);
        const EArenaGripStyle Style = ArenaGripPose::Classify(Form);
        if (!TestTrue(TEXT("Every catalog form maps to a valid grip style"),
            Style > EArenaGripStyle::None && Style < EArenaGripStyle::Count))
        {
            return false;
        }
        SeenStyles.Add(Style);
        const FArenaHeldGripAnchor Anchor = ArenaGripPose::HeldAnchor(Form);
        if (!TestTrue(TEXT("Held anchor finite and sane scale"),
            !Anchor.LocalOffset.ContainsNaN() && !Anchor.LocalRotation.ContainsNaN() &&
            Anchor.ScaleMultiplier >= 0.8f && Anchor.ScaleMultiplier <= 1.25f))
        {
            return false;
        }
    }
    if (!TestEqual(TEXT("All five grip styles represented across catalog"), SeenStyles.Num(), 5)) return false;

    // 2. Team cuff signal colors stay distinct across Red, Blue, and FFA.
    const FLinearColor RedSig = ArenaGripPose::TeamSignalColor(0, FLinearColor::Green);
    const FLinearColor BlueSig = ArenaGripPose::TeamSignalColor(1, FLinearColor::Green);
    const FLinearColor FFASig = ArenaGripPose::TeamSignalColor(-1, FLinearColor::Green);
    TestTrue(TEXT("Red team glove signal is red-dominant"), RedSig.R > RedSig.B * 5.f);
    TestTrue(TEXT("Blue team glove signal is blue-dominant"), BlueSig.B > BlueSig.R * 5.f);
    TestTrue(TEXT("FFA glove signal preserves weapon light"), FFASig.Equals(FLinearColor::Green, 1e-4f));

    // 3. Verify SK_Glove_R bone cache and non-accumulating pose application.
    USkeletalMesh* GloveMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Rigs/Grip/SK_Glove_R"));
    if (!TestNotNull(TEXT("SK_Glove_R loaded"), GloveMesh)) return false;
    TestTrue(TEXT("SK_Glove_R has Signal material slot"),
        GloveMesh->GetMaterials().IndexOfByPredicate([](const FSkeletalMaterial& M) { return M.MaterialSlotName == TEXT("Signal"); }) != INDEX_NONE);

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HandsAndGripsTestWorld"));
    if (!TestNotNull(TEXT("Created test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    AActor* Host = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Spawned host actor"), Host)) return false;

    auto* Glove = NewObject<UPoseableMeshComponent>(Host);
    Glove->SetSkinnedAssetAndUpdate(GloveMesh);
    Glove->RegisterComponentWithWorld(World);

    FArenaGripBoneCache Cache;
    Cache.InitializeFromMesh(Glove);
    if (!TestTrue(TEXT("Bone cache initialized"), Cache.bInitialized)) return false;
    int32 ValidBones = 0;
    for (int32 I = 0; I < FArenaGripBoneCache::BoneCount; ++I)
    {
        if (Cache.bValid[I]) ++ValidBones;
    }
    TestEqual(TEXT("All 17 articulated glove bones present"), ValidBones, FArenaGripBoneCache::BoneCount);

    // Stable view holds exact deterministic pose over repeated frames (zero drift).
    FArenaGripInputs StableIn;
    StableIn.Style = EArenaGripStyle::TwoHandedRifle;
    StableIn.bStable = true;
    TestTrue(TEXT("Apply stable pose"), ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, StableIn));
    const FTransform StableIndex0 = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    const FTransform StableCuff0 = Glove->GetBoneTransformByName(TEXT("cuff"), EBoneSpaces::ComponentSpace);
    for (int32 Step = 0; Step < 60; ++Step)
    {
        StableIn.Flash = (Step % 3 == 0) ? 0.085f : 0.f;
        StableIn.Run = 1.2f;
        StableIn.Stride = Step * 0.25f;
        ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, StableIn);
    }
    const FTransform StableIndex1 = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    const FTransform StableCuff1 = Glove->GetBoneTransformByName(TEXT("cuff"), EBoneSpaces::ComponentSpace);
    TestTrue(TEXT("Stable view index_02 zero drift"), StableIndex0.Equals(StableIndex1, 1e-4));
    TestTrue(TEXT("Stable view cuff zero drift"), StableCuff0.Equals(StableCuff1, 1e-4));

    // Active fire moves trigger finger relative to rest and returns cleanly without accumulation.
    FArenaGripInputs RestIn;
    RestIn.Style = EArenaGripStyle::OneHanded;
    RestIn.Flash = 0.f;
    ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, RestIn);
    const FTransform RestIdx = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);

    FArenaGripInputs FireIn = RestIn;
    FireIn.Flash = 0.085f;
    ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, FireIn);
    const FTransform FireIdx = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    TestFalse(TEXT("Firing animates trigger finger"), RestIdx.Equals(FireIdx, 1e-3));

    ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, RestIn);
    const FTransform ReturnIdx = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    TestTrue(TEXT("Trigger finger returns cleanly without drift"), RestIdx.Equals(ReturnIdx, 1e-4));

    // Melee blade curls fingers distinctly from HeavyLauncher.
    FArenaGripInputs BladeIn;
    BladeIn.Style = EArenaGripStyle::MeleeBlade;
    ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, BladeIn);
    const FTransform BladeMid = Glove->GetBoneTransformByName(TEXT("middle_02"), EBoneSpaces::ComponentSpace);

    FArenaGripInputs HeavyIn;
    HeavyIn.Style = EArenaGripStyle::HeavyLauncher;
    ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, HeavyIn);
    const FTransform HeavyMid = Glove->GetBoneTransformByName(TEXT("middle_02"), EBoneSpaces::ComponentSpace);
    TestFalse(TEXT("MeleeBlade and HeavyLauncher produce distinct finger grips"), BladeMid.Equals(HeavyMid, 1e-3));

    // 4. Verify 3P locomotion anim instance arm/support-hand grip posture on SK_Rook.
    USkeletalMesh* RookMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Rigs/Rook/SK_Rook"));
    if (!TestNotNull(TEXT("SK_Rook loaded"), RookMesh)) return false;

    auto* Body = NewObject<USkeletalMeshComponent>(Host);
    Body->SetSkeletalMesh(RookMesh);
    Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
    Body->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
    Body->RegisterComponentWithWorld(World);
    Body->InitAnim(true);

    auto* Anim = Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
    if (!TestNotNull(TEXT("AnimInstance active on SK_Rook"), Anim)) return false;

    for (EArenaGripStyle Style : { EArenaGripStyle::OneHanded, EArenaGripStyle::TwoHandedRifle,
        EArenaGripStyle::HeavyLauncher, EArenaGripStyle::PairedDual, EArenaGripStyle::MeleeBlade })
    {
        Anim->SetMotionState(FVector(320.f, 0.f, 0.f), FVector::ForwardVector, 12.f, false);
        Anim->SetWeaponGrip(Style, Style == EArenaGripStyle::TwoHandedRifle, 0.05f);
        Body->TickAnimation(0.18f, false);
        Body->RefreshBoneTransforms();
        TestEqual(TEXT("3P AnimInstance active grip style"), Anim->GetLocomotionProxy().GripStyle, Style);
        TestTrue(TEXT("3P grip blend converged"), Anim->GetLocomotionProxy().GripBlendAlpha > 0.5f);
        const FTransform HandR = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("hand_r")));
        const FTransform HandL = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("hand_l")));
        TestFalse(TEXT("3P hand_r transform valid"), HandR.ContainsNaN());
        TestFalse(TEXT("3P hand_l transform valid"), HandL.ContainsNaN());
    }

    return true;
}
#endif
