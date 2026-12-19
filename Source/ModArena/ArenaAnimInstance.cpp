#include "ArenaAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
static const TCHAR* const ClipPaths[int32(EArenaAnimClip::Count)] = {
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd_Right"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Right"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd_Right"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd_Left"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Left"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd_Left"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop"),
    TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Land")
};

static bool IsLoopingClip(EArenaAnimClip Slot)
{
    return Slot != EArenaAnimClip::Jump && Slot != EArenaAnimClip::Land;
}
}

void FArenaLocomotionAnimProxy::Initialize(UAnimInstance* InAnimInstance)
{
    FAnimInstanceProxy::Initialize(InAnimInstance);
    ActiveClip = EArenaAnimClip::Idle;
    PrevClip = EArenaAnimClip::Idle;
    AirState = EArenaAirState::Grounded;
    BlendAlpha = 1.f;
    ActiveTime = 0.f;
    PrevTime = 0.f;
    PlayRate = 1.f;
    SmoothedPitchDeg = 0.f;
    TargetPitchDeg = 0.f;
    LandTimer = 0.f;
    JumpTimer = 0.f;
    bAirborne = false;
    bWasAirborne = false;
    GripStyle = EArenaGripStyle::None;
    GripBlendAlpha = 0.f;
    CrouchBlendAlpha = 0.f;
    GripRecoilAlpha = 0.f;
    bCrouching = false;
    DesiredFaceLife = EArenaFaceLifeState::Alive;
    DesiredGazeYawDeg = 0.f;
    DesiredGazePitchDeg = 0.f;
    DesiredHurtAlpha = 0.f;
    AppearanceStyle = 0;
    bFacialEnabled = false;
    Facial.ResetForSpawn(17);
}

UAnimSequence* FArenaLocomotionAnimProxy::ResolveClip(EArenaAnimClip Slot) const
{
    const int32 Idx = int32(Slot);
    if (Idx < 0 || Idx >= int32(EArenaAnimClip::Count)) return nullptr;
    if (UAnimSequence* Cached = CachedClips[Idx].Get()) return Cached;
    UAnimSequence* Loaded = LoadObject<UAnimSequence>(nullptr, ClipPaths[Idx]);
    if (!Loaded && Slot != EArenaAnimClip::Idle)
    {
        Loaded = LoadObject<UAnimSequence>(nullptr, ClipPaths[int32(EArenaAnimClip::Idle)]);
    }
    CachedClips[Idx] = Loaded;
    return Loaded;
}

EArenaAnimClip FArenaLocomotionAnimProxy::SelectGroundedClip(const FVector& Vel, const FVector& Face)
{
    const double Speed = Vel.Size2D();
    if (Speed < 38.0) return EArenaAnimClip::Idle;

    const FVector Forward = Face.GetSafeNormal2D();
    if (Forward.IsNearlyZero()) return EArenaAnimClip::JogFwd;
    const FVector Right = FVector::UpVector ^ Forward;

    const double Along = Forward | Vel;
    const double Across = Right | Vel;
    // Sector angle in degrees: 0=Fwd, +90=Right, +/-180=Bwd, -90=Left.
    const double AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Across, Along));
    // Divide 360 deg into 8 clean 45-degree sectors centered on cardinals and diagonals.
    const int32 Sector = (FMath::FloorToInt((AngleDeg + 202.5) / 45.0) + 4) & 7;
    switch (Sector)
    {
    case 0: return EArenaAnimClip::JogFwd;
    case 1: return EArenaAnimClip::JogFwdRight;
    case 2: return EArenaAnimClip::JogRight;
    case 3: return EArenaAnimClip::JogBwdRight;
    case 4: return EArenaAnimClip::JogBwd;
    case 5: return EArenaAnimClip::JogBwdLeft;
    case 6: return EArenaAnimClip::JogLeft;
    default: return EArenaAnimClip::JogFwdLeft;
    }
}

void FArenaLocomotionAnimProxy::TransitionTo(EArenaAnimClip Next)
{
    if (Next == ActiveClip) return;
    PrevClip = ActiveClip;
    PrevTime = ActiveTime;
    ActiveClip = Next;
    BlendAlpha = 0.f;
    // Preserve normalized stride phase across grounded directional clips so footfalls stay smooth.
    const bool BothLocomotion =
        PrevClip >= EArenaAnimClip::JogFwd && PrevClip <= EArenaAnimClip::JogFwdLeft &&
        ActiveClip >= EArenaAnimClip::JogFwd && ActiveClip <= EArenaAnimClip::JogFwdLeft;
    if (!BothLocomotion)
    {
        ActiveTime = 0.f;
    }
}

void FArenaLocomotionAnimProxy::SetMotionInput(const FVector& InVelocity, const FVector& InFacing, float InAimPitchDeg, bool bInAirborne)
{
    Velocity = InVelocity;
    Facing = InFacing.IsNearlyZero() ? FVector::ForwardVector : InFacing;
    TargetPitchDeg = FMath::Clamp(FRotator::NormalizeAxis(InAimPitchDeg), -65.f, 65.f);
    bAirborne = bInAirborne || FMath::Abs(InVelocity.Z) > 110.0;
}

void FArenaLocomotionAnimProxy::SetWeaponGripInput(EArenaGripStyle InStyle, bool bInCrouching, float InFireFlash)
{
    GripStyle = InStyle;
    bCrouching = bInCrouching;
    GripRecoilAlpha = FMath::Clamp(InFireFlash / 0.085f, 0.f, 1.f);
}

void FArenaLocomotionAnimProxy::SetFacialInput(EArenaFaceLifeState InLife, float InGazeYawDeg, float InGazePitchDeg, float InHurtAlpha, uint32 InAppearanceStyle)
{
    DesiredFaceLife = InLife;
    DesiredGazeYawDeg = InGazeYawDeg;
    DesiredGazePitchDeg = InGazePitchDeg;
    DesiredHurtAlpha = InHurtAlpha;
    AppearanceStyle = InAppearanceStyle % 4u;
    bFacialEnabled = true;
}

void FArenaLocomotionAnimProxy::ResetFacialForSpawn(int32 Seed)
{
    Facial.ResetForSpawn(Seed);
    DesiredFaceLife = EArenaFaceLifeState::Alive;
    DesiredGazeYawDeg = 0.f;
    DesiredGazePitchDeg = 0.f;
    DesiredHurtAlpha = 0.f;
    bFacialEnabled = true;
}

void FArenaLocomotionAnimProxy::Update(float DeltaSeconds)
{
    const float Dt = FMath::Clamp(DeltaSeconds, 0.f, 0.1f);

    // Smooth upper-body aim pitch toward replicated control/look pitch.
    SmoothedPitchDeg = FMath::FInterpTo(SmoothedPitchDeg, TargetPitchDeg, Dt, 14.f);
    GripBlendAlpha = FMath::FInterpTo(GripBlendAlpha, GripStyle != EArenaGripStyle::None ? 1.f : 0.f, Dt, 12.f);
    CrouchBlendAlpha = FMath::FInterpTo(CrouchBlendAlpha, bCrouching ? 1.f : 0.f, Dt, 10.f);
    if (bFacialEnabled)
    {
        Facial.Update(Dt, DesiredFaceLife, DesiredGazeYawDeg, DesiredGazePitchDeg, DesiredHurtAlpha);
    }

    // Update airborne state machine (Grounded -> Jumping -> Falling -> Landing -> Grounded).
    if (bAirborne)
    {
        LandTimer = 0.f;
        if (!bWasAirborne && Velocity.Z > 40.0)
        {
            AirState = EArenaAirState::Jumping;
            JumpTimer = 0.26f;
        }
        else if (AirState == EArenaAirState::Jumping)
        {
            JumpTimer = FMath::Max(0.f, JumpTimer - Dt);
            if (JumpTimer <= 0.f || Velocity.Z < -40.0) AirState = EArenaAirState::Falling;
        }
        else
        {
            AirState = EArenaAirState::Falling;
        }
    }
    else
    {
        if (bWasAirborne)
        {
            AirState = EArenaAirState::Landing;
            LandTimer = 0.16f;
        }
        else if (AirState == EArenaAirState::Landing)
        {
            LandTimer = FMath::Max(0.f, LandTimer - Dt);
            if (LandTimer <= 0.f) AirState = EArenaAirState::Grounded;
        }
        else
        {
            AirState = EArenaAirState::Grounded;
        }
    }
    bWasAirborne = bAirborne;

    EArenaAnimClip Desired = EArenaAnimClip::Idle;
    switch (AirState)
    {
    case EArenaAirState::Jumping: Desired = EArenaAnimClip::Jump; break;
    case EArenaAirState::Falling: Desired = EArenaAnimClip::Fall; break;
    case EArenaAirState::Landing: Desired = EArenaAnimClip::Land; break;
    default: Desired = SelectGroundedClip(Velocity, Facing); break;
    }
    TransitionTo(Desired);

    const double Speed2D = Velocity.Size2D();
    const bool bIsJog = ActiveClip >= EArenaAnimClip::JogFwd && ActiveClip <= EArenaAnimClip::JogFwdLeft;
    PlayRate = bIsJog ? FMath::Clamp(float(Speed2D / 425.0), 0.55f, 1.65f) : 1.f;

    // Cross-fade over ~0.13s (faster 0.08s on jump/land).
    const float BlendDuration = (AirState != EArenaAirState::Grounded) ? 0.08f : 0.13f;
    if (BlendAlpha < 1.f)
    {
        BlendAlpha = FMath::Clamp(BlendAlpha + (Dt / BlendDuration), 0.f, 1.f);
    }

    auto AdvanceClip = [&](EArenaAnimClip Slot, float& Time, float Rate) {
        if (UAnimSequence* Seq = ResolveClip(Slot))
        {
            const float Len = FMath::Max(0.01f, Seq->GetPlayLength());
            Time += Dt * Rate;
            if (IsLoopingClip(Slot)) Time = FMath::Fmod(Time, Len);
            else Time = FMath::Clamp(Time, 0.f, Len);
        }
    };
    AdvanceClip(ActiveClip, ActiveTime, PlayRate);
    if (BlendAlpha < 1.f)
    {
        AdvanceClip(PrevClip, PrevTime, PlayRate);
    }
}

void FArenaLocomotionAnimProxy::ApplyUpperBodyPitch(FPoseContext& Output, float PitchDeg) const
{
    if (FMath::Abs(PitchDeg) < 0.25f) return;
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    if (!Bones.IsValid()) return;

    struct FSpineWeight { FName Name; float Weight; };
    static const FSpineWeight Chain[4] = {
        { TEXT("spine_02"), 0.22f },
        { TEXT("spine_03"), 0.33f },
        { TEXT("neck_01"),  0.20f },
        { TEXT("head"),     0.25f }
    };

    FCSPose<FCompactPose> CSPose;
    CSPose.InitPose(Output.Pose);

    // UE Mannequin faces +Y in mesh component space; +X is lateral right, so rotating around +X pitches up/down.
    for (const FSpineWeight& Entry : Chain)
    {
        const FCompactPoseBoneIndex Idx = Bones.GetCompactPoseIndexFromSkeletonIndex(
            Bones.GetSkeletonAsset() ? Bones.GetSkeletonAsset()->GetReferenceSkeleton().FindBoneIndex(Entry.Name) : INDEX_NONE);
        if (!Idx.IsValid()) continue;
        FTransform BoneCS = CSPose.GetComponentSpaceTransform(Idx);
        const FQuat Delta(FVector::UnitX(), FMath::DegreesToRadians(PitchDeg * Entry.Weight));
        BoneCS.SetRotation((Delta * BoneCS.GetRotation()).GetNormalized());
        CSPose.SetComponentSpaceTransform(Idx, BoneCS);
    }
    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);
}

void FArenaLocomotionAnimProxy::ApplyWeaponGripPose(FPoseContext& Output) const
{
    if (GripBlendAlpha < 0.01f && CrouchBlendAlpha < 0.01f) return;
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    if (!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;

    const FReferenceSkeleton& RefSkel = Bones.GetSkeletonAsset()->GetReferenceSkeleton();
    FCSPose<FCompactPose> CSPose;
    CSPose.InitPose(Output.Pose);

    auto RotateBoneCS = [&](FName BoneName, const FVector& Axis, float Degrees) {
        if (FMath::IsNearlyZero(Degrees, 0.05f)) return;
        const int32 SkelIdx = RefSkel.FindBoneIndex(BoneName);
        if (SkelIdx == INDEX_NONE) return;
        const FCompactPoseBoneIndex Idx = Bones.GetCompactPoseIndexFromSkeletonIndex(SkelIdx);
        if (!Idx.IsValid()) return;
        FTransform BoneCS = CSPose.GetComponentSpaceTransform(Idx);
        const FQuat Delta(Axis, FMath::DegreesToRadians(Degrees));
        BoneCS.SetRotation((Delta * BoneCS.GetRotation()).GetNormalized());
        CSPose.SetComponentSpaceTransform(Idx, BoneCS);
    };

    // Subtle upper-torso tactical crouch lean so 3P grips stay level when crouched.
    if (CrouchBlendAlpha > 0.01f)
    {
        RotateBoneCS(TEXT("spine_01"), FVector::UnitX(), -8.f * CrouchBlendAlpha);
        RotateBoneCS(TEXT("spine_02"), FVector::UnitX(), -6.f * CrouchBlendAlpha);
    }

    if (GripBlendAlpha > 0.01f && GripStyle != EArenaGripStyle::None)
    {
        const float W = GripBlendAlpha;
        const float Kick = GripRecoilAlpha * 6.5f * W;

        // UE Mannequin faces +Y, +X is lateral right, +Z is up.
        // Rotating upperarm/lowerarm around +X raises the arm forward into firing posture.
        switch (GripStyle)
        {
        case EArenaGripStyle::OneHanded:
            RotateBoneCS(TEXT("upperarm_r"), FVector::UnitX(), (42.f + Kick) * W);
            RotateBoneCS(TEXT("lowerarm_r"), FVector::UnitX(), (18.f + Kick * 0.5f) * W);
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitX(), 18.f * W);
            RotateBoneCS(TEXT("lowerarm_l"), FVector::UnitZ(), -18.f * W);
            break;

        case EArenaGripStyle::PairedDual:
            RotateBoneCS(TEXT("upperarm_r"), FVector::UnitX(), (38.f + Kick) * W);
            RotateBoneCS(TEXT("lowerarm_r"), FVector::UnitX(), 16.f * W);
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitX(), (36.f + Kick * 0.6f) * W);
            RotateBoneCS(TEXT("lowerarm_l"), FVector::UnitX(), 16.f * W);
            break;

        case EArenaGripStyle::MeleeBlade:
            RotateBoneCS(TEXT("upperarm_r"), FVector::UnitX(), (28.f + Kick * 1.4f) * W);
            RotateBoneCS(TEXT("lowerarm_r"), FVector::UnitZ(), 24.f * W);
            RotateBoneCS(TEXT("hand_r"),     FVector::UnitY(), -16.f * W);
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitX(), 20.f * W);
            break;

        case EArenaGripStyle::HeavyLauncher:
            RotateBoneCS(TEXT("clavicle_r"), FVector::UnitZ(), -6.f * W);
            RotateBoneCS(TEXT("upperarm_r"), FVector::UnitX(), (48.f + Kick * 1.2f) * W);
            RotateBoneCS(TEXT("lowerarm_r"), FVector::UnitX(), 22.f * W);
            // Left support hand sweeps across chest to cradle launcher forend.
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitX(), (44.f + Kick * 0.6f) * W);
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitZ(), -26.f * W);
            RotateBoneCS(TEXT("lowerarm_l"), FVector::UnitZ(), -22.f * W);
            break;

        case EArenaGripStyle::TwoHandedRifle:
        default:
            RotateBoneCS(TEXT("upperarm_r"), FVector::UnitX(), (44.f + Kick) * W);
            RotateBoneCS(TEXT("lowerarm_r"), FVector::UnitX(), 20.f * W);
            // Left support arm crosses forward to meet rifle handguard.
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitX(), (42.f + Kick * 0.5f) * W);
            RotateBoneCS(TEXT("upperarm_l"), FVector::UnitZ(), -28.f * W);
            RotateBoneCS(TEXT("lowerarm_l"), FVector::UnitZ(), -24.f * W);
            break;
        }
    }

    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);
}

void FArenaLocomotionAnimProxy::ApplyFacialHeadMotion(FPoseContext& Output) const
{
    if (!bFacialEnabled) return;
    const float YawDeg = Facial.EffectiveGazeYawDeg();
    const float PitchDeg = Facial.EffectiveGazePitchDeg();
    if (FMath::Abs(YawDeg) < 0.05f && FMath::Abs(PitchDeg) < 0.05f) return;

    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    if (!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;
    const FReferenceSkeleton& RefSkel = Bones.GetSkeletonAsset()->GetReferenceSkeleton();

    struct FHeadChain { FName Name; float Weight; };
    static const FHeadChain Chain[3] = {
        { TEXT("neck_01"), 0.25f },
        { TEXT("neck_02"), 0.25f },
        { TEXT("head"),    0.50f }
    };

    FCSPose<FCompactPose> CSPose;
    CSPose.InitPose(Output.Pose);

    for (const FHeadChain& Entry : Chain)
    {
        const int32 SkelIdx = RefSkel.FindBoneIndex(Entry.Name);
        if (SkelIdx == INDEX_NONE) continue;
        const FCompactPoseBoneIndex Idx = Bones.GetCompactPoseIndexFromSkeletonIndex(SkelIdx);
        if (!Idx.IsValid()) continue;
        FTransform BoneCS = CSPose.GetComponentSpaceTransform(Idx);
        const FQuat YawQ(FVector::UnitZ(), FMath::DegreesToRadians(YawDeg * Entry.Weight));
        const FQuat PitchQ(FVector::UnitX(), FMath::DegreesToRadians(PitchDeg * Entry.Weight));
        BoneCS.SetRotation((YawQ * PitchQ * BoneCS.GetRotation()).GetNormalized());
        CSPose.SetComponentSpaceTransform(Idx, BoneCS);
    }

    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);
}

bool FArenaLocomotionAnimProxy::Evaluate(FPoseContext& Output)
{
    UAnimSequence* ActiveSeq = ResolveClip(ActiveClip);
    if (!ActiveSeq)
    {
        Output.ResetToRefPose();
        return true;
    }

    FAnimationPoseData OutData(Output);
    if (BlendAlpha >= 0.999f || PrevClip == ActiveClip)
    {
        ActiveSeq->GetAnimationPose(OutData, FAnimExtractContext(double(ActiveTime), false));
    }
    else
    {
        UAnimSequence* PrevSeq = ResolveClip(PrevClip);
        if (!PrevSeq)
        {
            ActiveSeq->GetAnimationPose(OutData, FAnimExtractContext(double(ActiveTime), false));
        }
        else
        {
            FCompactPose PoseA, PoseB;
            PoseA.SetBoneContainer(&Output.Pose.GetBoneContainer());
            PoseB.SetBoneContainer(&Output.Pose.GetBoneContainer());
            FBlendedCurve CurveA, CurveB;
            CurveA.InitFrom(Output.Curve);
            CurveB.InitFrom(Output.Curve);
            UE::Anim::FStackAttributeContainer AttrA, AttrB;
            FAnimationPoseData DataA(PoseA, CurveA, AttrA);
            FAnimationPoseData DataB(PoseB, CurveB, AttrB);

            ActiveSeq->GetAnimationPose(DataA, FAnimExtractContext(double(ActiveTime), false));
            PrevSeq->GetAnimationPose(DataB, FAnimExtractContext(double(PrevTime), false));

            // Smoothstep easing prevents harsh linear velocity derivatives at start/end of cross-fade.
            const float Smooth = BlendAlpha * BlendAlpha * (3.f - 2.f * BlendAlpha);
            FAnimationRuntime::BlendTwoPosesTogether(DataA, DataB, Smooth, OutData);
        }
    }

    ApplyUpperBodyPitch(Output, SmoothedPitchDeg);
    ApplyWeaponGripPose(Output);
    ApplyFacialHeadMotion(Output);
    return true;
}

UAnimSequence* FArenaLocomotionAnimProxy::GetPrimaryClip(float& OutTime) const
{
    OutTime = ActiveTime;
    return ResolveClip(ActiveClip);
}

void UArenaLocomotionAnimInstance::SetMotionState(const FVector& Velocity, const FVector& Facing, float AimPitchDeg, bool bAirborne)
{
    Proxy.SetMotionInput(Velocity, Facing, AimPitchDeg, bAirborne);
}

void UArenaLocomotionAnimInstance::SetWeaponGrip(EArenaGripStyle InStyle, bool bInCrouching, float InFireFlash)
{
    Proxy.SetWeaponGripInput(InStyle, bInCrouching, InFireFlash);
}

void UArenaLocomotionAnimInstance::SetFacialState(EArenaFaceLifeState InLife, float InGazeYawDeg, float InGazePitchDeg, float InHurtAlpha, uint32 InAppearanceStyle)
{
    Proxy.SetFacialInput(InLife, InGazeYawDeg, InGazePitchDeg, InHurtAlpha, InAppearanceStyle);
}

void UArenaLocomotionAnimInstance::ResetFacialForSpawn(int32 Seed)
{
    Proxy.ResetFacialForSpawn(Seed);
}

void UArenaLocomotionAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    if (Proxy.bFacialEnabled)
    {
        if (USkeletalMeshComponent* SkelComp = GetSkelMeshComponent())
        {
            ArenaFacialMotion::ApplyMaterials(SkelComp, Proxy.Facial, Proxy.AppearanceStyle);
        }
    }
}

UAnimSequence* UArenaLocomotionAnimInstance::GetActiveClipAndTime(float& OutTime) const
{
    return Proxy.GetPrimaryClip(OutTime);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "ArenaOpponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaLocomotionAnimTest, "ModArena.Cast.LocomotionAnim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaLocomotionAnimTest::RunTest(const FString&)
{
    // 1. Verify all 9 grounded directional sectors (Idle + 8 cardinal/diagonal directions).
    const FVector Fwd(1.0, 0.0, 0.0);
    TestEqual(TEXT("Idle below threshold"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(10, 0, 0), Fwd), EArenaAnimClip::Idle);
    TestEqual(TEXT("Forward"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(425, 0, 0), Fwd), EArenaAnimClip::JogFwd);
    TestEqual(TEXT("Forward-Right"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(300, 300, 0), Fwd), EArenaAnimClip::JogFwdRight);
    TestEqual(TEXT("Strafe Right"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(0, 425, 0), Fwd), EArenaAnimClip::JogRight);
    TestEqual(TEXT("Backward-Right"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(-300, 300, 0), Fwd), EArenaAnimClip::JogBwdRight);
    TestEqual(TEXT("Backpedal"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(-425, 0, 0), Fwd), EArenaAnimClip::JogBwd);
    TestEqual(TEXT("Backward-Left"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(-300, -300, 0), Fwd), EArenaAnimClip::JogBwdLeft);
    TestEqual(TEXT("Strafe Left"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(0, -425, 0), Fwd), EArenaAnimClip::JogLeft);
    TestEqual(TEXT("Forward-Left"), FArenaLocomotionAnimProxy::SelectGroundedClip(FVector(300, -300, 0), Fwd), EArenaAnimClip::JogFwdLeft);

    // 2. Live USkeletalMeshComponent test with Rook rig, cross-fade blending, airborne transitions, and pitch Aim Offset.
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Locomotion test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());

    AActor* Host = World->SpawnActor<AActor>();
    auto* Mesh = NewObject<USkeletalMeshComponent>(Host);
    Host->SetRootComponent(Mesh);
    Mesh->RegisterComponent();
    ArenaOpponent::Dress(Mesh, 0, 0);
    if (!TestNotNull(TEXT("Rook skeletal mesh loaded"), Mesh->GetSkeletalMeshAsset())) return false;

    Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
    Mesh->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
    Mesh->InitAnim(true);
    auto* Anim = Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
    if (!TestNotNull(TEXT("UArenaLocomotionAnimInstance created"), Anim)) return false;

    // Strafe right -> settle -> sudden strafe-left reversal must cross-fade smoothly (0 < BlendAlpha < 1 on next frame).
    Anim->SetMotionState(FVector(0, 425, 0), Fwd, 0.f, false);
    for (int32 I = 0; I < 15; ++I) Mesh->TickAnimation(0.016f, false);
    TestEqual(TEXT("Settled strafe right"), Anim->GetLocomotionProxy().ActiveClip, EArenaAnimClip::JogRight);
    TestTrue(TEXT("Blend completed"), Anim->GetLocomotionProxy().BlendAlpha >= 0.99f);

    Anim->SetMotionState(FVector(0, -425, 0), Fwd, 0.f, false);
    Mesh->TickAnimation(0.016f, false);
    TestEqual(TEXT("Switched target to strafe left"), Anim->GetLocomotionProxy().ActiveClip, EArenaAnimClip::JogLeft);
    TestEqual(TEXT("Preserved previous clip for cross-fade"), Anim->GetLocomotionProxy().PrevClip, EArenaAnimClip::JogRight);
    TestTrue(TEXT("Smooth cross-fade in progress (no instant snap)"),
        Anim->GetLocomotionProxy().BlendAlpha > 0.05f && Anim->GetLocomotionProxy().BlendAlpha < 0.5f);

    // Jump -> Fall -> Land -> Grounded cycle.
    Anim->SetMotionState(FVector(300, 0, 420), Fwd, 0.f, true);
    Mesh->TickAnimation(0.016f, false);
    TestEqual(TEXT("Airborne upward enters Jumping"), Anim->GetLocomotionProxy().AirState, EArenaAirState::Jumping);
    TestEqual(TEXT("Jumping uses MM_Jump"), Anim->GetLocomotionProxy().ActiveClip, EArenaAnimClip::Jump);

    Anim->SetMotionState(FVector(300, 0, -240), Fwd, 0.f, true);
    Mesh->TickAnimation(0.016f, false);
    TestEqual(TEXT("Descending enters Falling"), Anim->GetLocomotionProxy().AirState, EArenaAirState::Falling);
    TestEqual(TEXT("Falling uses MM_Fall_Loop"), Anim->GetLocomotionProxy().ActiveClip, EArenaAnimClip::Fall);

    Anim->SetMotionState(FVector(300, 0, 0), Fwd, 0.f, false);
    Mesh->TickAnimation(0.016f, false);
    TestEqual(TEXT("Touchdown enters Landing"), Anim->GetLocomotionProxy().AirState, EArenaAirState::Landing);
    TestEqual(TEXT("Landing uses MM_Land"), Anim->GetLocomotionProxy().ActiveClip, EArenaAnimClip::Land);

    for (int32 I = 0; I < 15; ++I) Mesh->TickAnimation(0.016f, false);
    TestEqual(TEXT("Landing returns to Grounded"), Anim->GetLocomotionProxy().AirState, EArenaAirState::Grounded);

    // Upper-body pitch Aim Offset clamps to [-65, +65] and moves head bone pitch cleanly.
    Anim->SetMotionState(FVector::ZeroVector, Fwd, 0.f, false);
    for (int32 I = 0; I < 20; ++I) Mesh->TickAnimation(0.02f, false);
    Mesh->RefreshBoneTransforms();
    const FVector NeutralHead = Mesh->GetBoneLocation(TEXT("head"), EBoneSpaces::ComponentSpace);

    Anim->SetMotionState(FVector::ZeroVector, Fwd, 85.f, false);
    for (int32 I = 0; I < 30; ++I) Mesh->TickAnimation(0.02f, false);
    Mesh->RefreshBoneTransforms();
    TestTrue(TEXT("Pitch clamped to +65 deg"), FMath::IsNearlyEqual(Anim->GetLocomotionProxy().TargetPitchDeg, 65.f, 0.01f));
    TestTrue(TEXT("Smoothed pitch approaches +65 deg"), Anim->GetLocomotionProxy().SmoothedPitchDeg > 55.f);
    const FVector UpHead = Mesh->GetBoneLocation(TEXT("head"), EBoneSpaces::ComponentSpace);
    TestTrue(TEXT("Aim Offset physically pitches upper body/head"), !UpHead.Equals(NeutralHead, 1.0));
    TestTrue(TEXT("hand_r weapon socket preserved"), Mesh->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE);

    return !HasAnyErrors();
}
#endif
