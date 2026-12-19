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
    if (IsInGameThread())
    {
        for (int32 I = 0; I < int32(EArenaAnimClip::Count); ++I)
        {
            ResolveClip(EArenaAnimClip(I));
        }
    }
}

UAnimSequence* FArenaLocomotionAnimProxy::ResolveClip(EArenaAnimClip Slot) const
{
    const int32 Idx = int32(Slot);
    if (Idx < 0 || Idx >= int32(EArenaAnimClip::Count)) return nullptr;
    if (UAnimSequence* Cached = CachedClips[Idx].Get()) return Cached;
    if (!IsInGameThread())
    {
        return CachedClips[int32(EArenaAnimClip::Idle)].Get();
    }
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
    auto FindIdx = [&](FName BoneName) -> FCompactPoseBoneIndex {
        const int32 SkelIdx = RefSkel.FindBoneIndex(BoneName);
        return SkelIdx != INDEX_NONE ? Bones.GetCompactPoseIndexFromSkeletonIndex(SkelIdx) : FCompactPoseBoneIndex(INDEX_NONE);
    };

    FCSPose<FCompactPose> CSPose;
    CSPose.InitPose(Output.Pose);

    auto RotateBoneCS = [&](FName BoneName, const FVector& Axis, float Degrees) {
        if (FMath::IsNearlyZero(Degrees, 0.05f)) return;
        const FCompactPoseBoneIndex Idx = FindIdx(BoneName);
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

    // Exact 2-bone analytical arm IK in component space: positions hand cleanly at
    // TargetPos with elbow pointing down-and-out (PoleDir), preventing unarmed jog
    // arm swings from pushing weapons behind the head or out into a T-pose.
    auto SolveArmIK = [&](FName UpperName, FName LowerName, FName HandName,
                          const FVector& TargetPos, const FVector& PoleDir,
                          const FQuat* DesiredHandRotCS, float Blend) {
        const FCompactPoseBoneIndex UpperIdx = FindIdx(UpperName);
        const FCompactPoseBoneIndex LowerIdx = FindIdx(LowerName);
        const FCompactPoseBoneIndex HandIdx  = FindIdx(HandName);
        if (!UpperIdx.IsValid() || !LowerIdx.IsValid() || !HandIdx.IsValid()) return;

        const FTransform Upper0 = CSPose.GetComponentSpaceTransform(UpperIdx);
        const FTransform Lower0 = CSPose.GetComponentSpaceTransform(LowerIdx);
        const FTransform Hand0  = CSPose.GetComponentSpaceTransform(HandIdx);

        const FVector UpperPos = Upper0.GetLocation();
        const FVector LowerPos = Lower0.GetLocation();
        const FVector HandPos  = Hand0.GetLocation();

        const double Len1 = FVector::Distance(UpperPos, LowerPos);
        const double Len2 = FVector::Distance(LowerPos, HandPos);
        if (Len1 < 1.0 || Len2 < 1.0) return;

        FVector ToTarget = TargetPos - UpperPos;
        const double RawDist = ToTarget.Size();
        const double MinDist = FMath::Abs(Len1 - Len2) + 1.5;
        const double MaxDist = (Len1 + Len2) * 0.992;
        const double Dist = FMath::Clamp(RawDist, MinDist, MaxDist);
        const FVector Dir = RawDist > 1e-3 ? (ToTarget / RawDist) : FVector::UnitY();

        const double CosA = FMath::Clamp((Len1 * Len1 + Dist * Dist - Len2 * Len2) / (2.0 * Len1 * Dist), -1.0, 1.0);
        const double SinA = FMath::Sqrt(FMath::Max(0.0, 1.0 - CosA * CosA));

        FVector BendDir = PoleDir - Dir * (PoleDir | Dir);
        if (!BendDir.Normalize()) BendDir = -FVector::UnitZ();

        const FVector SolvedLowerPos = UpperPos + Dir * (Len1 * CosA) + BendDir * (Len1 * SinA);
        const FVector ClampedTarget  = UpperPos + Dir * Dist;

        // 1. Rotate upper arm toward solved elbow (blending location cleanly for Blend < 1).
        const FVector OldUpperDir = (LowerPos - UpperPos).GetSafeNormal();
        const FVector NewUpperDir = (SolvedLowerPos - UpperPos).GetSafeNormal();
        const FQuat UpperSwing = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(OldUpperDir, NewUpperDir), Blend);
        FTransform NewUpper = Upper0;
        NewUpper.SetRotation((UpperSwing * Upper0.GetRotation()).GetNormalized());
        CSPose.SetComponentSpaceTransform(UpperIdx, NewUpper);

        // 2. Explicitly propagate lower arm position & rotation from UpperSwing, then swing forearm to TargetPos.
        //    (FCSPose does not auto-propagate to already-cached ComponentSpace child joints.)
        const FVector PropagatedLowerPos = UpperPos + UpperSwing.RotateVector(LowerPos - UpperPos);
        const FQuat   PropagatedLowerRot = (UpperSwing * Lower0.GetRotation()).GetNormalized();
        const FVector PropagatedHandPos  = UpperPos + UpperSwing.RotateVector(HandPos - UpperPos);

        const FVector OldLowerDir = (PropagatedHandPos - PropagatedLowerPos).GetSafeNormal();
        const FVector NewLowerDir = (ClampedTarget - PropagatedLowerPos).GetSafeNormal();
        const FQuat LowerSwing = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(OldLowerDir, NewLowerDir), Blend);
        FTransform NewLower = Lower0;
        NewLower.SetLocation(PropagatedLowerPos);
        NewLower.SetRotation((LowerSwing * PropagatedLowerRot).GetNormalized());
        CSPose.SetComponentSpaceTransform(LowerIdx, NewLower);

        // 3. Propagate hand position rigidly along forearm and orient wrist cleanly to aim weapon forward.
        const FVector FinalHandPos = PropagatedLowerPos + LowerSwing.RotateVector(PropagatedHandPos - PropagatedLowerPos);
        const FQuat   PropagatedHandRot = (LowerSwing * UpperSwing * Hand0.GetRotation()).GetNormalized();
        FTransform NewHand = Hand0;
        NewHand.SetLocation(FinalHandPos);
        if (DesiredHandRotCS)
        {
            NewHand.SetRotation(FQuat::Slerp(PropagatedHandRot, *DesiredHandRotCS, Blend).GetNormalized());
        }
        else
        {
            NewHand.SetRotation(PropagatedHandRot);
        }
        CSPose.SetComponentSpaceTransform(HandIdx, NewHand);
    };

    if (GripBlendAlpha > 0.01f && GripStyle != EArenaGripStyle::None)
    {
        const float W = GripBlendAlpha;
        const FCompactPoseBoneIndex SpineIdx = FindIdx(TEXT("spine_03"));
        const FCompactPoseBoneIndex ShRIdx   = FindIdx(TEXT("upperarm_r"));
        const FCompactPoseBoneIndex ShLIdx   = FindIdx(TEXT("upperarm_l"));
        if (SpineIdx.IsValid() && ShRIdx.IsValid() && ShLIdx.IsValid())
        {
            const FVector ShR = CSPose.GetComponentSpaceTransform(ShRIdx).GetLocation();
            const FVector ShL = CSPose.GetComponentSpaceTransform(ShLIdx).GetLocation();

            // Character faces +Y, up is +Z, character's right is -X.
            const float PitchRad = FMath::DegreesToRadians(FMath::Clamp(SmoothedPitchDeg + GripRecoilAlpha * 4.5f, -55.f, 55.f));
            const FQuat PitchQ(FVector::UnitX(), PitchRad);
            const FVector AimFwd   = PitchQ.RotateVector(FVector::UnitY());
            const FVector AimUp    = PitchQ.RotateVector(FVector::UnitZ());
            const FVector AimRight = FVector::CrossProduct(AimUp, AimFwd).GetSafeNormal();

            // Canonical upright forward weapon orientation in SK_Rook component space.
            const FQuat WeaponAimCS = FMatrix(AimFwd, AimRight, AimUp, FVector::ZeroVector).ToQuat();
            const FQuat DesiredHandR = (WeaponAimCS * ArenaGripPose::WeaponInHandRotation(GripStyle).Inverse()).GetNormalized();

            const double KickBack = GripRecoilAlpha * 3.5;
            FVector TargetR = ShR + AimFwd * (24.0 - KickBack) - AimUp * 18.0 + AimRight * -5.0;
            FVector TargetL = ShR + AimFwd * (40.0 - KickBack) - AimUp * 15.0 + AimRight * -14.0;
            bool bUseLeftSupport = true;

            switch (GripStyle)
            {
            case EArenaGripStyle::OneHanded:
                // Tactical two-hand pistol hold centered in front of chest.
                TargetR = ShR + AimFwd * (32.0 - KickBack) - AimUp * 14.0 + AimRight * -10.0;
                TargetL = TargetR - AimRight * 4.5 - AimUp * 2.5 - AimFwd * 2.0;
                break;

            case EArenaGripStyle::PairedDual:
                TargetR = ShR + AimFwd * (30.0 - KickBack) - AimUp * 16.0 + AimRight * 2.0;
                TargetL = ShL + AimFwd * (30.0 - KickBack) - AimUp * 16.0 - AimRight * 2.0;
                break;

            case EArenaGripStyle::MeleeBlade:
                TargetR = ShR + AimFwd * (24.0 + KickBack * 2.0) - AimUp * 20.0 + AimRight * -2.0;
                TargetL = ShL + AimFwd * 16.0 - AimUp * 24.0 - AimRight * 4.0;
                break;

            case EArenaGripStyle::HeavyLauncher:
                TargetR = ShR + AimFwd * (20.0 - KickBack) - AimUp * 12.0 + AimRight * -2.0;
                TargetL = TargetR + AimFwd * 18.0 - AimRight * 8.0 + AimUp * 2.0;
                break;

            case EArenaGripStyle::TwoHandedRifle:
            default:
                TargetR = ShR + AimFwd * (22.0 - KickBack) - AimUp * 18.0 + AimRight * -6.0;
                TargetL = TargetR + AimFwd * 19.0 - AimRight * 5.0 + AimUp * 1.5;
                break;
            }

            const FVector PoleR = (AimRight * 0.55 - AimFwd * 0.25 - AimUp * 0.90).GetSafeNormal();
            const FVector PoleL = (-AimRight * 0.55 - AimFwd * 0.25 - AimUp * 0.90).GetSafeNormal();

            SolveArmIK(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TargetR, PoleR, &DesiredHandR, W);
            if (bUseLeftSupport)
            {
                SolveArmIK(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TargetL, PoleL, nullptr, W);
            }
        }
    }

    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);

    // Curl right-hand (and supporting left-hand) fingers in local bone space around the grip
    // so third-person hands visibly close around every weapon instead of staying flat/splayed.
    if (GripBlendAlpha > 0.01f && GripStyle != EArenaGripStyle::None)
    {
        const float W = GripBlendAlpha;
        auto CurlLocal = [&](FName BoneName, const FVector& Axis, float Degrees) {
            const FCompactPoseBoneIndex Idx = FindIdx(BoneName);
            if (!Idx.IsValid()) return;
            FTransform& Local = Output.Pose[Idx];
            const FQuat Delta(Axis, FMath::DegreesToRadians(Degrees * W));
            Local.SetRotation((Local.GetRotation() * Delta).GetNormalized());
        };

        const bool bFist = (GripStyle == EArenaGripStyle::MeleeBlade);
        const float IdxCurl = bFist ? 48.f : 22.f;
        CurlLocal(TEXT("index_01_r"),  FVector::UnitZ(), IdxCurl);
        CurlLocal(TEXT("index_02_r"),  FVector::UnitZ(), bFist ? 58.f : 36.f);
        CurlLocal(TEXT("index_03_r"),  FVector::UnitZ(), bFist ? 42.f : 26.f);

        for (const TCHAR* Finger : { TEXT("middle"), TEXT("ring"), TEXT("pinky") })
        {
            CurlLocal(FName(*FString::Printf(TEXT("%s_01_r"), Finger)), FVector::UnitZ(), 52.f);
            CurlLocal(FName(*FString::Printf(TEXT("%s_02_r"), Finger)), FVector::UnitZ(), 62.f);
            CurlLocal(FName(*FString::Printf(TEXT("%s_03_r"), Finger)), FVector::UnitZ(), 42.f);
        }
        CurlLocal(TEXT("thumb_01_r"), FVector::UnitY(), -24.f);
        CurlLocal(TEXT("thumb_02_r"), FVector::UnitZ(), 32.f);

        // Gentle support cradle curl on left hand for rifles/launchers/pistols.
        for (const TCHAR* Finger : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
        {
            CurlLocal(FName(*FString::Printf(TEXT("%s_01_l"), Finger)), FVector::UnitZ(), 34.f);
            CurlLocal(FName(*FString::Printf(TEXT("%s_02_l"), Finger)), FVector::UnitZ(), 42.f);
        }
    }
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
        const bool bChanged =
            LastAppliedStyle != Proxy.AppearanceStyle ||
            !FMath::IsNearlyEqual(LastAppliedBlink, Proxy.Facial.BlinkAlpha, 0.004f) ||
            !FMath::IsNearlyEqual(LastAppliedTension, Proxy.Facial.BrowTension, 0.01f);
        if (bChanged)
        {
            if (USkeletalMeshComponent* SkelComp = GetSkelMeshComponent())
            {
                ArenaFacialMotion::ApplyMaterials(SkelComp, Proxy.Facial, Proxy.AppearanceStyle);
                LastAppliedBlink = Proxy.Facial.BlinkAlpha;
                LastAppliedTension = Proxy.Facial.BrowTension;
                LastAppliedStyle = Proxy.AppearanceStyle;
            }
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
