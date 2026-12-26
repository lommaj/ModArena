#include "ArenaAnimInstance.h"
#include "ArenaGear.h"
#include "Conversion/RelayField.h"
#include "Conversion/RelayMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/ArenaRules.h"
#include "ArenaViewModel.h"
#include "HAL/IConsoleManager.h"
#include "Conversion/SaltRun.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<float> LabReactionResistance(TEXT("ma.Lab.ReactionResistance"),1.f,
    TEXT("Gore Lab joint frequency multiplier, range 0.7 to 1.6."));
static TAutoConsoleVariable<float> LabReactionDamping(TEXT("ma.Lab.ReactionDamping"),1.f,
    TEXT("Gore Lab joint damping ratio, range 0.75 to 1.4."));
#endif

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

static bool IsJog(EArenaAnimClip Slot)
{
    return Slot >= EArenaAnimClip::JogFwd && Slot <= EArenaAnimClip::JogFwdLeft;
}

// Each asset contains three full strides, with different starting feet.
// Measured left stance centers as fractions of a single stride, clockwise
// from forward. Match the planted foot across a change of direction.
static float StancePhase(EArenaAnimClip Slot)
{
    constexpr float Phase[] = {0.f, 0.f, .47f, .58f, .59f, .58f, .08f, 0.f};
    return Phase[int32(Slot) - int32(EArenaAnimClip::JogFwd)];
}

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
    AimTargetDeg = WeaponPitchDeg = 0.f;
    StopTime = 0.f;
    LandTimer = 0.f;
    JumpTimer = 0.f;
    bAirborne = false;
    bWasAirborne = false;
    Ground = {};
    Reaction = {};
    ResetCombatMotion();
    Momentum.SetProfile(InAnimInstance->GetSkelMeshComponent());
    GripForm = ArenaCatalog::EForm::Count;
    GripStyle = EArenaGripStyle::None;
    bPairedDuet = false;
    GripBlendAlpha = 0.f;
    CrouchBlendAlpha = 0.f;
    GripRecoilAlpha = 0.f;
    BladeAlpha = 0.f;
    ReloadProgress = 0.f;
    bCrouching = false;
    DesiredFaceLife = EArenaFaceLifeState::Alive;
    DesiredGazeYawDeg = 0.f;
    DesiredGazePitchDeg = 0.f;
    DesiredHurtAlpha = 0.f;
    AppearanceStyle = 0;
    bFacialEnabled = false;
    Facial.ResetForSpawn(17);
    check(IsInGameThread());
    auto& Clips = CastChecked<UArenaLocomotionAnimInstance>(InAnimInstance)->MotionClips;
    Clips.SetNum(int32(EArenaAnimClip::Count));
    for (int32 I = 0; I < Clips.Num(); ++I)
    {
        if (!Clips[I]) Clips[I] = LoadObject<UAnimSequence>(nullptr, ClipPaths[I]);
        CachedClips[I] = Clips[I].Get();
    }
}

UAnimSequence* FArenaLocomotionAnimProxy::ResolveClip(EArenaAnimClip Slot) const
{
    const int32 I = int32(Slot);
    if (I < 0 || I >= int32(EArenaAnimClip::Count)) return nullptr;
    if (CachedClips[I]) return CachedClips[I];
    if (Slot >= EArenaAnimClip::JogFwd && Slot <= EArenaAnimClip::JogFwdLeft && CachedClips[int32(EArenaAnimClip::JogFwd)])
        return CachedClips[int32(EArenaAnimClip::JogFwd)];
    return CachedClips[int32(EArenaAnimClip::Idle)];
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
    ActiveTime = 0.f;
    if (IsJog(PrevClip) && IsJog(ActiveClip))
    {
        const auto* From = ResolveClip(PrevClip);
        const auto* To = ResolveClip(ActiveClip);
        if (From && To && From->GetPlayLength() > 0.f)
        {
            const float Offset = (StancePhase(ActiveClip) - StancePhase(PrevClip)) / 3.f;
            ActiveTime = FMath::Frac(1.f + PrevTime / From->GetPlayLength() + Offset) * To->GetPlayLength();
        }
    }
}

void FArenaLocomotionAnimProxy::SetMotionInput(const FVector& InVelocity, const FVector& InFacing, float InAimPitchDeg, bool bInAirborne)
{
    Velocity = InVelocity;
    Facing = InFacing.IsNearlyZero() ? FVector::ForwardVector : InFacing;
    // The eyes and weapon have more travel than the spine.
    AimTargetDeg = FMath::Clamp(float(FRotator::NormalizeAxis(InAimPitchDeg)), -87.f, 87.f);
    TargetPitchDeg = FMath::Clamp(AimTargetDeg, -65.f, 65.f);
    bAirborne = bInAirborne || FMath::Abs(InVelocity.Z) > 110.0;
}

void FArenaLocomotionAnimProxy::SetWeaponGripInput(ArenaCatalog::EForm InForm, bool bInCrouching, float InFireFlash)
{
    GripForm = InForm;
    bPairedDuet = false;
    GripStyle = ArenaGripPose::Classify(InForm);
    bCrouching = bInCrouching;
    BladeAlpha = 0.f;
    GripRecoilAlpha = GripStyle == EArenaGripStyle::MeleeBlade ? 0.f : FMath::Clamp(InFireFlash / 0.085f, 0.f, 1.f);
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

void FArenaLocomotionAnimProxy::FStock::Kick(ArenaCatalog::EForm Weapon,bool Alternate)
{
    const auto Style=ArenaGripPose::Classify(Weapon);
    if (Style==EArenaGripStyle::None || Style==EArenaGripStyle::MeleeBlade ||
        Weapon==ArenaCatalog::EForm::Flux) return;
    if (Form!=Weapon) *this={};
    Form=Weapon;
    // Fuel pressure pushes into the shoulder without ratcheting the
    // barrel upward every 85 ms. Airblast retains its discrete kick.
    if(Weapon==ArenaCatalog::EForm::Flamethrower && !Alternate){
        BackSpeed=FMath::Min(36.f,BackSpeed+30.f);
        Settle=.25f;
        return;
    }
    // Committed shots drive a short stock impulse and slower muzzle climb.
    // Sustained fire adds to the existing spring instead of restarting it.
    const bool Heavy=Style==EArenaGripStyle::HeavyLauncher || Weapon==ArenaCatalog::EForm::Tide;
    const bool Stream=Weapon==ArenaCatalog::EForm::Arc || Weapon==ArenaCatalog::EForm::Nova;
    const float Scale=Heavy?1.24f:Stream?.6f:1.f;
    BackSpeed=FMath::Min(215.f,BackSpeed+180.f*Scale);
    PitchSpeed=FMath::Min(178.f,PitchSpeed+138.f*Scale);
    Settle=.42f;
}

void FArenaLocomotionAnimProxy::FStock::Advance(float Dt)
{
    if (Settle<=0.f || Dt<=0.f) return;
    Settle=FMath::Max(0.f,Settle-Dt);
    if (!Settle){ *this={}; return; }
    FMath::SpringDamper(Compression,BackSpeed,0.f,0.f,Dt,4.3f,.84f);
    FMath::SpringDamper(Rise,PitchSpeed,0.f,0.f,Dt,2.75f,.72f);
    Compression=FMath::Clamp(Compression,-.3f,3.8f);
    Rise=FMath::Clamp(Rise,-.55f,5.5f);
}

void FArenaLocomotionAnimProxy::ResetCombatMotion()
{
    Injury={};
    Stock={};
    DuetRightWrist=DuetLeftWrist={};
    Momentum={};
    GripRecoilAlpha=0.f;
}

void UArenaLocomotionAnimInstance::ResetCombatMotion()
{
    Proxy.ResetCombatMotion();
    Proxy.Momentum.SetProfile(GetSkelMeshComponent());
}

void FArenaLocomotionAnimProxy::AdvanceMotion(float DeltaSeconds)
{
    const float Dt = FMath::Clamp(DeltaSeconds, 0.f, 0.1f);

    Injury.Advance(Dt);
    if (Stock.Form!=GripForm || ReloadProgress>0.f) Stock={};
    Stock.Advance(Dt);
    if(bPairedDuet){
        DuetRightWrist.Advance(Dt);
        DuetLeftWrist.Advance(Dt);
    }else if(DuetRightWrist.Settle>0.f || DuetLeftWrist.Settle>0.f){
        DuetRightWrist=DuetLeftWrist={};
    }

    // Smooth upper-body aim pitch toward replicated control/look pitch.
    SmoothedPitchDeg = FMath::Lerp(SmoothedPitchDeg, TargetPitchDeg, 1.f - FMath::Exp(-16.f*Dt));
    WeaponPitchDeg = FMath::Lerp(WeaponPitchDeg, AimTargetDeg, 1.f - FMath::Exp(-38.f*Dt));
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
    SwimWeight=FMath::FInterpConstantTo(SwimWeight,bSwimming?1.f:0.f,Dt,5.f);
    if(bSwimming) Desired=EArenaAnimClip::Idle;
    if(SwimWeight>0.f) KickPhase=FMath::Fmod(KickPhase+Dt*(4.2f+FMath::Min(float(Velocity.Size2D())*.021f,6.f)),2.f*PI);
    // Crossing zero speed for one tick during a reversal shouldn't insert
    // an idle pose between the two moving poses.
    if (Desired == EArenaAnimClip::Idle && IsJog(ActiveClip))
    {
        StopTime += Dt;
        if (StopTime < .06f) Desired = ActiveClip;
    }
    else StopTime = 0.f;
    TransitionTo(Desired);
    const float Load=FMath::Max3(Reaction.Knee,Reaction.Brace,Reaction.Step);
    Momentum.Advance(Dt,Velocity,Facing,!bSwimming && AirState==EArenaAirState::Grounded,Load);

    const double Speed2D = Velocity.Size2D();
    PlayRate = IsJog(ActiveClip) ? JogRate(Speed2D) : 1.f;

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
        float PreviousRate = IsJog(PrevClip) ? JogRate(Speed2D) : 1.f;
        if (IsJog(PrevClip) && IsJog(ActiveClip))
        {
            const auto* From = ResolveClip(PrevClip);
            const auto* To = ResolveClip(ActiveClip);
            if (From && To && To->GetPlayLength() > 0.f)
                PreviousRate = PlayRate * From->GetPlayLength() / To->GetPlayLength();
        }
        AdvanceClip(PrevClip, PrevTime, PreviousRate);
    }
}

void FArenaLocomotionAnimProxy::ApplyUpperBodyPitch(FPoseContext& Output, float PitchDeg) const
{
    if (FMath::Abs(PitchDeg) < 0.25f) return;
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    if (!Bones.IsValid()) return;

    // Parent-first increments move the shoulders with the chest. Begin
    // flexion at the waist and take less extension when looking overhead.
    struct FSpineWeight { FName Name; float Down, Up; };
    static const FSpineWeight Chain[] = {
        { TEXT("spine_01"), .26f, .10f },
        { TEXT("spine_02"), .24f, .15f },
        { TEXT("spine_03"), .20f, .18f },
        { TEXT("neck_01"),  .13f, .24f },
        { TEXT("head"),     .12f, .24f }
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
        const FQuat Delta(FVector::UnitX(), FMath::DegreesToRadians(PitchDeg * (PitchDeg<0.f?Entry.Down:Entry.Up)));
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

    if (Stock.Settle>0.f)
    {
        RotateBoneCS(TEXT("spine_03"),FVector::UnitX(),Stock.Compression*.45f);
        RotateBoneCS(TEXT("clavicle_r"),FVector::UnitZ(),Stock.Compression*1.1f);
    }

    // Exact 2-bone analytical arm IK in component space: positions hand cleanly at
    // TargetPos with elbow pointing down-and-out (PoleDir), preventing unarmed jog
    // arm swings from pushing weapons behind the head or out into a T-pose.
    auto SolveArmIK = [&](FName UpperName, FName LowerName, FName HandName,
                          const FVector& TargetPos, const FVector& PoleDir,
                          const FQuat* DesiredHandRotCS, float Blend, float WristWeight=1.f) {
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
            NewHand.SetRotation(FQuat::Slerp(PropagatedHandRot, *DesiredHandRotCS, Blend*WristWeight).GetNormalized());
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
            const float KickPitch=bPairedDuet?DuetRightWrist.Rise:Stock.Settle>0.f ? Stock.Rise :
                GripForm==ArenaCatalog::EForm::Flamethrower ? 0.f : GripRecoilAlpha*4.5f;
            const float PitchRad = FMath::DegreesToRadians(FMath::Clamp(WeaponPitchDeg + KickPitch, -87.f, 89.f));
            const FQuat PitchQ(FVector::UnitX(), PitchRad);
            const FVector AimFwd   = PitchQ.RotateVector(FVector::UnitY());
            const FVector AimUp    = PitchQ.RotateVector(FVector::UnitZ());
            const FVector AimRight = FVector::CrossProduct(AimUp, AimFwd).GetSafeNormal();

            // Canonical upright forward weapon orientation in SK_Rook component space.
            const FQuat WeaponAimCS = FMatrix(AimFwd, AimRight, AimUp, FVector::ZeroVector).ToQuat();
            FQuat DesiredHandR = (WeaponAimCS * ArenaGripPose::WeaponInHandRotation(GripStyle).Inverse()).GetNormalized();

            const double KickBack = bPairedDuet?DuetRightWrist.Compression:Stock.Settle>0.f ? Stock.Compression : GripRecoilAlpha*3.5;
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
                // Extend toward the target and level the angled blade at contact.
                TargetR = ShR + AimFwd * (24.0 + 24.0 * BladeAlpha) - AimUp * (20.0 - 6.0 * BladeAlpha)
                    - AimRight * (2.0 + 5.0 * BladeAlpha);
                DesiredHandR = FQuat(AimRight, FMath::DegreesToRadians(19.0 * BladeAlpha)) * DesiredHandR;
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

            // Clear the abdomen when pointing at the floor. Translate the
            // hands together before solving the support palm from the stock.
            const double Clearance=10.*FMath::SmoothStep(35.f,85.f,-WeaponPitchDeg);
            TargetR+=FVector::UnitY()*Clearance;
            TargetL+=FVector::UnitY()*Clearance;

            // Draw the stock in toward the uninjured side and lower the
            // elbow under load. Derive both palms from the adjusted rear grip.
            const float Sore=ReloadProgress>0.f || GripStyle==EArenaGripStyle::MeleeBlade ?
                0.f : Injury.Arm*(1.f-Reaction.Knee);
            const FVector Unload=(-AimFwd*2.1-AimUp*2.85-AimRight*(2.45*Injury.ArmBias))*Sore;
            TargetR+=Unload;
            TargetL+=Unload;
            // The injector has a forward contact stroke, with both hands
            // tracking the same rigid grip spacing through the extension.
            if(GripForm==ArenaCatalog::EForm::Mender && BladeAlpha>0.f)
                TargetR+=(AimFwd*14.-AimRight*3.+AimUp*4.)*BladeAlpha;
            const auto* Contact = ArenaGripPose::Contacts(GripForm);
            FQuat SupportRotation = FQuat::Identity;
            if (bPairedDuet)
            {
                // The spine and shoulder still absorb the shared impulse above.
                // Each wrist recovers from its own accepted shots.
                const float LeftPitch=FMath::DegreesToRadians(FMath::Clamp(WeaponPitchDeg+DuetLeftWrist.Rise,-87.f,89.f));
                const FQuat LeftKick(FVector::UnitX(),LeftPitch-PitchRad);
                const FVector LeftReach=AimFwd*(30.-DuetLeftWrist.Compression)-AimUp*16.;
                TargetL=ShL+LeftKick.RotateVector(LeftReach)-AimRight*2.+FVector::UnitY()*Clearance+Unload;
                SupportRotation=(LeftKick*WeaponAimCS*ArenaGear::DuetLeftRotation().Inverse()).GetNormalized();
            }
            else if (Contact && Contact->bSupported)
            {
                // Bring the stock inside the shoulder. Solve the off hand from the
                // same rigid grip spacing as the mesh, including pitch and recoil.
                TargetR -= AimRight * 5.0 + AimFwd * 2.0;
                const FVector PalmR = TargetR + DesiredHandR.RotateVector(ArenaGripPose::HandPalmLocalOffset());
                const FVector PalmL = PalmR + WeaponAimCS.RotateVector(
                    (Contact->Front - Contact->Rear) * ArenaGripPose::HeldScale);
                SupportRotation = FRotationMatrix::MakeFromXY(AimFwd * .75 + AimRight * .66 + AimUp * .15, -AimUp).ToQuat();
                TargetL = PalmL - SupportRotation.RotateVector(ArenaGripPose::SupportPalmLocalOffset());
            }
            else if (Contact)
            {
                // Keep one-handed weapons' off hand in a compact torso guard (never T-pose).
                bUseLeftSupport = true;
                TargetL = ShL + AimFwd * 18.0 - AimUp * 20.0 + AimRight * 4.0;
                SupportRotation = FRotationMatrix::MakeFromXY(AimFwd * .8 + AimRight * .5, -AimUp).ToQuat();
            }

            float WristWeight=Contact?1.f:0.f;
            if(bFieldReload && ReloadProgress>0.f && ReloadProgress<1.f){
                // Match the viewmodel's dip and fore-end withdrawal. Relay
                // mechanisms are integral, with no detached Salt magazine.
                const double Dip=FMath::Sin(PI*ReloadProgress);
                const double Pull=FMath::Sin(2.*PI*ReloadProgress);
                const bool Tube=GripForm==ArenaCatalog::EForm::Anchor || GripForm==ArenaCatalog::EForm::Incendiary;
                const FQuat Weapon=(WeaponAimCS*FRotator((Tube?17.:-9.)*Dip,4.*Pull,-23.*Dip).Quaternion()).GetNormalized();
                DesiredHandR=(Weapon*ArenaGripPose::WeaponInHandRotation(GripStyle).Inverse()).GetNormalized();
                const FVector Slide=WeaponAimCS.RotateVector(FVector(-5.*Dip,3.*Dip,-6.*Dip));
                TargetR+=Slide;
                TargetL+=Slide;
                if(Contact && Contact->bSupported){
                    const FVector Palm=TargetR+DesiredHandR.RotateVector(ArenaGripPose::HandPalmLocalOffset());
                    SupportRotation=FRotationMatrix::MakeFromXY(Weapon.GetAxisX()*.75+Weapon.GetAxisY()*.66+
                        Weapon.GetAxisZ()*.15,-Weapon.GetAxisZ()).ToQuat();
                    TargetL=Palm+Weapon.RotateVector((Contact->Front-Contact->Rear)*ArenaGripPose::HeldScale)-
                        SupportRotation.RotateVector(ArenaGripPose::SupportPalmLocalOffset());
                }
                if(GripForm!=ArenaCatalog::EForm::Weaver)
                    TargetL+=Weapon.RotateVector(FVector(-9.*Dip,-2.*Dip,-6.*Dip+3.*Pull));
            }else if(ReloadProgress>0.f && ReloadProgress<1.f){
                const auto Pose=ArenaView::HeldReloadPose(GripForm,ReloadProgress);
                FVector Rear;
                if(Pose.Weight>0 && ArenaGripPose::PrecomputedWeaponGrip(GripForm,Rear)){
                    const FQuat Cant=FQuat::Slerp(FQuat::Identity,Pose.Weapon.GetRotation(),Pose.Weight);
                    const FQuat Weapon=(WeaponAimCS*Cant).GetNormalized();
                    DesiredHandR=(Weapon*ArenaGripPose::WeaponInHandRotation(GripStyle).Inverse()).GetNormalized();
                    TargetR+=WeaponAimCS.RotateVector(Pose.Weapon.GetTranslation())*Pose.Weight;
                    const auto Anchor=ArenaGripPose::HeldAnchor(GripForm);
                    const FVector Grip=TargetR+DesiredHandR.RotateVector(ArenaGripPose::HandPalmLocalOffset());
                    const FVector Palm=Grip+Weapon.RotateVector((Pose.Palm-Rear+Anchor.LocalOffset)*ArenaGripPose::HeldScale);
                    SupportRotation=FRotationMatrix::MakeFromXY(Weapon.GetAxisX()*.62+Weapon.GetAxisY()*.74+
                        Weapon.GetAxisZ()*.26,-Weapon.GetAxisZ()).ToQuat();
                    WristWeight=Pose.Weight;
                    TargetL=FMath::Lerp(TargetL,Palm-SupportRotation.RotateVector(ArenaGripPose::SupportPalmLocalOffset()),double(WristWeight));
                }
            }
            const double ElbowR=.55-.32*Sore*FMath::Max(0.f,Injury.ArmBias);
            const double ElbowL=.55-.32*Sore*FMath::Max(0.f,-Injury.ArmBias);
            FVector PoleR = (AimRight * ElbowR - AimFwd * 0.25 - AimUp * 0.90).GetSafeNormal();
            const FVector PoleL = (-AimRight * ElbowL - AimFwd * 0.25 - AimUp * 0.90).GetSafeNormal();

            if (GripForm==ArenaCatalog::EForm::Sleeve && Contact)
            {
                // Solve from the elbow out. The wrist-to-cuff vector includes
                // the palm offset, so the forearm passes through the open ring.
                const auto Lower=FindIdx(TEXT("lowerarm_r"));
                const auto Hand=FindIdx(TEXT("hand_r"));
                if (Lower.IsValid() && Hand.IsValid())
                {
                    const FVector Elbow=CSPose.GetComponentSpaceTransform(Lower).GetLocation();
                    const FVector Wrist=CSPose.GetComponentSpaceTransform(Hand).GetLocation();
                    const FVector ToCuff=DesiredHandR.RotateVector(ArenaGripPose::HandPalmLocalOffset())+
                        WeaponAimCS.RotateVector((ArenaGripPose::LanceCuff-Contact->Rear)*ArenaGripPose::HeldScale);
                    PoleR=(AimFwd*(17.-KickBack)+AimRight*(ElbowR*16.)-AimUp*22.+
                        FVector::UnitY()*Clearance+Unload).GetSafeNormal();
                    TargetR=ShR+PoleR*FVector::Distance(ShR,Elbow)-ToCuff.GetSafeNormal()*FVector::Distance(Elbow,Wrist);
                }
            }
            // The Heavy's lateral handle puts the left wrist beyond arm
            // length at steep pitches. Bring both targets back together
            // before the two independent arm solves clamp their distances.
            if (GripForm==ArenaCatalog::EForm::Weaver && Contact && Contact->bSupported)
            {
                const auto Lower=FindIdx(TEXT("lowerarm_l"));
                const auto Hand=FindIdx(TEXT("hand_l"));
                if (Lower.IsValid() && Hand.IsValid())
                {
                    const FVector Elbow=CSPose.GetComponentSpaceTransform(Lower).GetLocation();
                    const FVector Wrist=CSPose.GetComponentSpaceTransform(Hand).GetLocation();
                    const double Reach=.992*(FVector::Distance(ShL,Elbow)+FVector::Distance(Elbow,Wrist));
                    const FVector Span=TargetL-ShL;
                    const FVector Shift=Span.GetClampedToMaxSize(Reach)-Span;
                    TargetL+=Shift;
                    TargetR+=Shift;
                }
            }
            SolveArmIK(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TargetR, PoleR, &DesiredHandR, W);
            if (bUseLeftSupport)
            {
                SolveArmIK(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TargetL, PoleL, &SupportRotation, W, WristWeight);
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
            // Both mirrored chains flex around local -Z. Use the bind pose so
            // the amount of curl does not change with the running clip.
            const FQuat Bind = Output.Pose.GetBoneContainer().GetRefPoseTransform(Idx).GetRotation();
            const FQuat Closed = Bind * FQuat(Axis, FMath::DegreesToRadians(Degrees));
            Local.SetRotation(FQuat::Slerp(Local.GetRotation(), Closed, W).GetNormalized());
        };

        const bool bFist = (GripStyle == EArenaGripStyle::MeleeBlade || GripForm == ArenaCatalog::EForm::Flux);
        const bool bHeavy = (GripStyle == EArenaGripStyle::HeavyLauncher);
        const auto TriggerPull=[](const FStock& Hand){return FMath::Clamp((Hand.Settle-.335f)/.085f,0.f,1.f);};
        const float RightPull=bPairedDuet?TriggerPull(DuetRightWrist):GripRecoilAlpha;
        const float IdxCurl = bFist ? 34.f : (bHeavy ? 10.f : 7.f) + RightPull * 14.f;
        CurlLocal(TEXT("index_01_r"),  -FVector::UnitZ(), IdxCurl);
        CurlLocal(TEXT("index_02_r"),  -FVector::UnitZ(), bFist ? 50.f : 26.f + RightPull * 10.f);
        CurlLocal(TEXT("index_03_r"),  -FVector::UnitZ(), bFist ? 44.f : 28.f);

        const float R1 = bFist ? 38.f : (bHeavy ? 28.f : 34.f);
        const float R2 = bFist ? 56.f : (bHeavy ? 46.f : 52.f);
        const float R3 = bFist ? 36.f : (bHeavy ? 26.f : 30.f);
        for (const TCHAR* Finger : { TEXT("middle"), TEXT("ring"), TEXT("pinky") })
        {
            CurlLocal(FName(*FString::Printf(TEXT("%s_01_r"), Finger)), -FVector::UnitZ(), R1);
            CurlLocal(FName(*FString::Printf(TEXT("%s_02_r"), Finger)), -FVector::UnitZ(), R2);
            CurlLocal(FName(*FString::Printf(TEXT("%s_03_r"), Finger)), -FVector::UnitZ(), R3);
        }
        CurlLocal(TEXT("thumb_01_r"), FVector::UnitY(), -26.f);
        CurlLocal(TEXT("thumb_02_r"), -FVector::UnitZ(), 34.f);
        CurlLocal(TEXT("thumb_03_r"), -FVector::UnitZ(), 20.f);

        if (bFist) return;
        if (bPairedDuet)
        {
            const float LeftPull=TriggerPull(DuetLeftWrist);
            CurlLocal(TEXT("index_01_l"), -FVector::UnitZ(), 7.f + LeftPull * 14.f);
            CurlLocal(TEXT("index_02_l"), -FVector::UnitZ(), 26.f + LeftPull * 10.f);
            CurlLocal(TEXT("index_03_l"), -FVector::UnitZ(), 28.f);
            for (const TCHAR* Finger : { TEXT("middle"), TEXT("ring"), TEXT("pinky") })
            {
                CurlLocal(FName(*FString::Printf(TEXT("%s_01_l"), Finger)), -FVector::UnitZ(), R1);
                CurlLocal(FName(*FString::Printf(TEXT("%s_02_l"), Finger)), -FVector::UnitZ(), R2);
                CurlLocal(FName(*FString::Printf(TEXT("%s_03_l"), Finger)), -FVector::UnitZ(), R3);
            }
            CurlLocal(TEXT("thumb_01_l"), FVector::UnitY(), 26.f);
            CurlLocal(TEXT("thumb_02_l"), -FVector::UnitZ(), 34.f);
            CurlLocal(TEXT("thumb_03_l"), -FVector::UnitZ(), 20.f);
            return;
        }
        // Articulated left-hand forend cradle / support wrap across all 3 phalanges + thumb.
        const float L1 = bHeavy ? 16.f : (GripStyle == EArenaGripStyle::OneHanded ? 26.f : 22.f);
        const float L2 = bHeavy ? 28.f : (GripStyle == EArenaGripStyle::OneHanded ? 40.f : 34.f);
        const float L3 = bHeavy ? 14.f : (GripStyle == EArenaGripStyle::OneHanded ? 24.f : 18.f);
        for (const TCHAR* Finger : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
        {
            CurlLocal(FName(*FString::Printf(TEXT("%s_01_l"), Finger)), -FVector::UnitZ(), L1);
            CurlLocal(FName(*FString::Printf(TEXT("%s_02_l"), Finger)), -FVector::UnitZ(), L2);
            CurlLocal(FName(*FString::Printf(TEXT("%s_03_l"), Finger)), -FVector::UnitZ(), L3);
        }
        CurlLocal(TEXT("thumb_01_l"), FVector::UnitY(), 20.f);
        CurlLocal(TEXT("thumb_02_l"), -FVector::UnitZ(), 22.f);
        CurlLocal(TEXT("thumb_03_l"), -FVector::UnitZ(), 14.f);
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

// The unarmed side runs turn the chest up to 70 degrees and swing the
// arms. Distribute counter-rotation along the spine before aim and grip IK.
// Keep the pelvis, footwork, breathing and all local translations intact.
static void StabilizeArmedPose(FPoseContext& Output, float Weight)
{
    if (Weight <= .01f) return;
    auto& Pose = Output.Pose;
    const FBoneContainer& Bones = Pose.GetBoneContainer();
    if (!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;
    const auto& Ref = Bones.GetSkeletonAsset()->GetReferenceSkeleton();
    auto Find = [&](FName Name)
    {
        const int32 Index = Ref.FindBoneIndex(Name);
        return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.GetCompactPoseIndexFromSkeletonIndex(Index);
    };

    // Work from the pelvis up so each joint inherits the prior correction.
    const auto Pelvis = Find(TEXT("pelvis"));
    if (!Pelvis.IsValid()) return;
    FQuat Parent = Pose[Pelvis].GetRotation();
    // Lean into the weapon so the grip clears the chest even on the
    // back half of a running stride. Negative X brings +Z toward +Y.
    const FQuat Lean(FVector::UnitX(), FMath::DegreesToRadians(-12.));
    FQuat Bind = Lean * Pose.GetRefPose(Pelvis).GetRotation();
    struct FJoint { FName Name; float Strength; };
    static const FJoint Spine[] = {
        {TEXT("spine_01"), .32f}, {TEXT("spine_02"), .36f}, {TEXT("spine_03"), .42f},
        {TEXT("spine_04"), .46f}, {TEXT("spine_05"), .52f}
    };
    for (const FJoint& Joint : Spine)
    {
        const auto I = Find(Joint.Name);
        if (!I.IsValid()) continue;
        Bind = (Bind * Pose.GetRefPose(I).GetRotation()).GetNormalized();
        const FQuat Corrected = FQuat::Slerp(Parent * Pose[I].GetRotation(), Bind, Weight * Joint.Strength);
        Pose[I].SetRotation((Parent.Inverse() * Corrected).GetNormalized());
        Parent = Corrected;
    }

    // Remove the runner's compensating neck twist and elbow roll. The
    // two-bone solver then starts from a consistent arm plane on both sides.
    static const FJoint Upper[] = {
        {TEXT("neck_01"), .94f}, {TEXT("neck_02"), .94f}, {TEXT("head"), .94f},
        {TEXT("clavicle_l"), .85f}, {TEXT("clavicle_r"), .85f},
        {TEXT("upperarm_l"), 1.f}, {TEXT("upperarm_r"), 1.f},
        {TEXT("lowerarm_l"), 1.f}, {TEXT("lowerarm_r"), 1.f}
    };
    for (const FJoint& Joint : Upper)
    {
        const auto I = Find(Joint.Name);
        if (I.IsValid())
            Pose[I].SetRotation(FQuat::Slerp(Pose[I].GetRotation(), Pose.GetRefPose(I).GetRotation(), Weight * Joint.Strength).GetNormalized());
    }
}

bool FArenaLocomotionAnimProxy::Evaluate(FPoseContext& Output)
{
    UAnimSequence* ActiveSeq = ResolveClip(ActiveClip);
    if (!ActiveSeq)
    {
        Output.ResetToRefPose();
        if(FeignPhase>0.f) RelayField::ApplyFeign(Output,FeignPhase);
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

    StabilizeArmedPose(Output, GripStyle == EArenaGripStyle::None ? 0.f : GripBlendAlpha);
    ApplyUpperBodyPitch(Output, SmoothedPitchDeg);
    ApplyWeaponGripPose(Output);
    ApplyFacialHeadMotion(Output);
    Momentum.Apply(Output.Pose);
    // Armed tread. Flex the hips and knees in opposite phases, with
    // delayed lower legs. Leave spine aim, grips and the collision root alone.
    if(SwimWeight>0.f){
        const auto& Bones=Output.Pose.GetBoneContainer();
        FCSPose<FCompactPose> Pose;
        Pose.InitPose(Output.Pose);
        auto Bend=[&](FName Joint,float Degrees){
            if(!Bones.GetSkeletonAsset()) return;
            const int32 Index=Bones.GetSkeletonAsset()->GetReferenceSkeleton().FindBoneIndex(Joint);
            if(Index==INDEX_NONE) return;
            const auto Bone=Bones.GetCompactPoseIndexFromSkeletonIndex(Index);
            if(!Bone.IsValid()) return;
            auto T=Pose.GetComponentSpaceTransform(Bone);
            const FQuat Delta(FVector::UnitX(),FMath::DegreesToRadians(Degrees*SwimWeight));
            T.SetRotation((Delta*T.GetRotation()).GetNormalized());
            Pose.SetComponentSpaceTransform(Bone,T);
        };
        const float Stroke=FMath::Clamp(float(Velocity.Size2D())/370.f,0.f,1.f);
        for(int32 Side=0;Side<2;++Side){
            const float Phase=KickPhase+Side*PI;
            const float Flex=23.f-19.f*Stroke+(13.f+9.f*Stroke)*FMath::Sin(Phase);
            Bend(Side?TEXT("thigh_r"):TEXT("thigh_l"),Flex);
            Bend(Side?TEXT("calf_r"):TEXT("calf_l"),-43.f-16.f*FMath::Sin(Phase-.95f));
            Bend(Side?TEXT("foot_r"):TEXT("foot_l"),-10.f+7.f*FMath::Sin(Phase-1.5f));
        }
        FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose),Output.Pose);
    }
    const double GroundShift=bSwimming?0.:Ground.Apply(Output.Pose, IsJog(ActiveClip));
    Injury.Apply(Output.Pose,Velocity.Size2D(),!bSwimming && AirState==EArenaAirState::Grounded,
        FMath::Max3(Reaction.Knee,Reaction.Brace,Reaction.Step));
    // Apply after grip IK so a weapon target cannot erase a reaction.
    if (Reaction.Active()) Reaction.Apply(Output.Pose, GripStyle != EArenaGripStyle::None, GroundShift);
    if(FeignPhase>0.f) RelayField::ApplyFeign(Output,FeignPhase);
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

void UArenaLocomotionAnimInstance::SetWeaponGrip(ArenaCatalog::EForm InForm, bool bInCrouching, float InFireFlash, float PreviewReload, float PreviewBlade)
{
    Proxy.SetWeaponGripInput(InForm, bInCrouching, InFireFlash);
    if(InForm==ArenaCatalog::EForm::Duet){
        const auto* Owner=GetOwningActor();
        const auto* Gear=Owner?Owner->FindComponentByClass<UArenaGear>():nullptr;
        Proxy.bPairedDuet=Gear && Gear->IsDualWielding();
    }
    // Snapshot the replicated interval here. Pose evaluation can run on a worker.
    Proxy.ReloadProgress=0.f;
    Proxy.bFieldReload=false;
    if(const auto* Salt=Cast<ASaltRunner>(GetOwningActor())){
        if(InForm==ArenaCatalog::EForm::Knot && Salt->Kit==SaltShop::Knot && Salt->Health>0)
            Proxy.BladeAlpha=SaltShop::BladeThrust(Salt->GetWorld()->GetTimeSeconds()-Salt->BladeStartedAt);
        const auto* State=Salt->GetWorld()->GetGameState<ASaltRunState>();
        if(State && Salt->Health>0 && Salt->Ammo.Kit==Salt->Kit && Salt->Ammo.Reloading())
            Proxy.ReloadProgress=Salt->Ammo.Progress(State->GetServerWorldTimeSeconds());
    }else if(const auto* Field=Cast<ARelayRunner>(GetOwningActor()); Field && Field->Health>0 &&
             !Field->bFeigning && Field->DisguiseTeam<0){
        if(Field->HasContactTool()){
            Proxy.BladeAlpha=Field->ContactWeight();
            Proxy.GripRecoilAlpha=0.f;
            Proxy.Stock={};
        }else if(Field->ReloadEnd>0.f){
            Proxy.ReloadProgress=Field->LoadProgress();
            Proxy.bFieldReload=true;
        }
    }
#if WITH_EDITOR
    if(PreviewReload>=0.f) Proxy.ReloadProgress=PreviewReload;
    if(PreviewBlade>0.f && InForm==ArenaCatalog::EForm::Knot) Proxy.BladeAlpha=PreviewBlade;
#endif
}

void UArenaLocomotionAnimInstance::SetFacialState(EArenaFaceLifeState InLife, float InGazeYawDeg, float InGazePitchDeg, float InHurtAlpha, uint32 InAppearanceStyle)
{
    Proxy.SetFacialInput(InLife, InGazeYawDeg, InGazePitchDeg, InHurtAlpha, InAppearanceStyle);
}

void UArenaLocomotionAnimInstance::ResetFacialForSpawn(int32 Seed)
{
    ClearReactions();
    Proxy.ResetFacialForSpawn(Seed);
}

void UArenaLocomotionAnimInstance::ReactToHit(FName Bone, FVector WorldPoint, FVector WorldDirection,
    float Strength, bool bLab, bool bPlanted, float Age)
{
    check(IsInGameThread());
    USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    if (!Mesh || !Mesh->GetSkeletalMeshAsset() || Mesh->IsSimulatingPhysics()) return;
    const int32 Id = Mesh->GetBoneIndex(Bone);
    if (Id == INDEX_NONE || Mesh->IsBoneHidden(Id)) return;
    const auto& Base = Mesh->GetComponentTransform();
    const auto Anchor = Mesh->GetBoneTransform(Id).GetLocation();
#if !UE_BUILD_SHIPPING
    if (bLab)
    {
        ReactionState.Resistance = LabReactionResistance.GetValueOnGameThread();
        ReactionState.Damping = LabReactionDamping.GetValueOnGameThread();
    }
#endif
    ReactionState.Strike(Bone, Base.InverseTransformVector(WorldPoint - Anchor),
        Base.InverseTransformVectorNoScale(WorldDirection), Strength, bLab, bPlanted, !Proxy.bAirborne, Age);
}

void UArenaLocomotionAnimInstance::PlayCombatImpact(const FArenaWounds& Event, double Now)
{
    // Recreate overlapping hits on the authoritative timeline. Late packets
    // resume at the matching phase rather than starting another full drop.
    static const FName DistalJoints[]={"lowerarm_l","lowerarm_r","calf_l","calf_r","head","spine_03"};
    static const FName ProximalJoints[]={"upperarm_l","upperarm_r","thigh_l","thigh_r","head","spine_03"};
    auto BoneFor=[](uint8 Region,uint8 Proximal){
        return (Proximal && Region<4)?ProximalJoints[Region]:DistalJoints[Region];
    };
    FArenaReaction Response;
    double Clock=0.;
    // A valid contact can predate creation of the sender's skeletal mesh.
    // Preserve that single visible hit without inventing planted support.
    if(Event.Recent.IsEmpty() && Event.Serial && Event.Energy && Event.Region<6 &&
       Now>=Event.At-.25 && Now-Event.At<=.45)
    {
        const auto* Mesh=GetSkelMeshComponent();
        FVector Direction=Event.Direction;
        if(Mesh) Direction=Mesh->GetComponentTransform().InverseTransformVectorNoScale(Direction);
        if(Direction.IsNearlyZero()) Direction=FVector(0,-1,0);
        const bool Missing=Event.Region<4 && (Event.Missing&(1<<Event.Region));
        Response.Strike(Missing?DistalJoints[5]:BoneFor(Event.Region,Event.Proximal),FVector::ZeroVector,Direction,
            Event.Energy==1?.62f:.92f,true,false,!Proxy.bAirborne,0.f,0.f,0,true);
        Clock=Event.At;
    }
    for(const auto& H : Event.Recent)
    {
        if(H.Region>5 || H.Strength==0 || !FMath::IsFinite(H.At) || Now-H.At>2.15 || H.At>Now+.25) continue;
        if(Response.Active()) Response.Advance(float(FMath::Max(0.,H.At-Clock)),H.Support!=0,H.Support==1 || H.Support==3);
        Clock=H.At;
        // A severed branch cannot support a new guard or a kneeling pose.
        const bool Lost=H.Region<4 && (Event.Missing & (1<<H.Region));
        const bool Unsupported=(H.Region==2 || H.Region==3) && (Event.Missing&12);
        // Use immutable replicated fields. The event serial and index can both
        // change when a later burst replays this very same contact.
        const uint32 Seed=HashCombineFast(GetTypeHash(H.At),uint32(Event.Life));
        const float Variation=FRandomStream(int32(Seed)).GetFraction()*2.f-1.f;
        const FVector Travel=H.LocalDirection.IsNearlyZero()?FVector(0,-1,0):FVector(H.LocalDirection);
        Response.Strike(Lost || Unsupported?DistalJoints[5]:BoneFor(H.Region,H.Proximal),H.LocalOffset,Travel,
            H.Strength*.01f,true,H.Support==2,H.Support!=0,0.f,Variation,H.Style,true);
        if(!Lost && !Unsupported && (H.Region==2 || H.Region==3) && (H.Support==1 || H.Support==3))
            Response.LoadStride(H.Region==3, FMath::Max(.55f, H.Strength*.01f)*(H.Support==3?1.15f:.85f));
    }
    if(Response.Active()) Response.Advance(float(FMath::Max(0.,Now-Clock)),!Proxy.bAirborne,
        Proxy.Velocity.SizeSquared2D()>175.*175.);
    ReactionState=Response;
}

void UArenaLocomotionAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    // Advance once per animation tick, including fixed-step subframes. The
    // engine coalesces proxy Update calls within a single render frame.
    Proxy.Momentum.SetProfile(GetSkelMeshComponent());
    const auto* OwnerCharacter=Cast<ACharacter>(TryGetPawnOwner());
    Proxy.FeignPhase=RequestedFeignPhase;
    Proxy.bSwimming=OwnerCharacter && OwnerCharacter->GetCharacterMovement()->IsSwimming();
    Proxy.AdvanceMotion(DeltaSeconds);
    if (ReactionState.Active())
    {
        ReactionState.Advance(DeltaSeconds, !Proxy.bAirborne, Proxy.Velocity.SizeSquared2D()>175.*175.);
        if (ReactionState.bFullBody) ReactionState.SampleGround(GetSkelMeshComponent());
        Proxy.Reaction = ReactionState;
    }
    else if (Proxy.Reaction.Active()) Proxy.Reaction = {};
    Proxy.Ground.Sample(GetSkelMeshComponent(), DeltaSeconds,
        !Proxy.bSwimming && !Proxy.bAirborne && Proxy.AirState == EArenaAirState::Grounded,
        ReactionState.Active() && ReactionState.bFullBody);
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
#include "ArenaTeamBots.h"
#include "LabRigProfile.h"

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
    Mesh->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, RelayRig::Primary));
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

    // Sample actual component-space movement, independent of actor translation.
    for (const TCHAR* Name : {TEXT("SK_Q3_Ranger"), TEXT("SK_Q3_Visor"), TEXT("SK_CS_CT"), TEXT("SK_CS_T"),
                              TEXT("SK_UT_Xan"), TEXT("SK_UT_Commando"), TEXT("SK_Q3F_Trooper"), TEXT("SK_Variant_Cryo")})
    {
        const FString Path = FString(TEXT("/Game/Rigs/Roster/")) + Name;
        ArenaOpponent::Dress(Mesh, 0, 0, false, *Path);
        TestEqual(TEXT("Equipped requested roster mesh"), GetNameSafe(Mesh->GetSkeletalMeshAsset()), FString(Name));
        for (int32 Side : {1, -1})
        {
            FBox Left(ForceInit), Right(ForceInit), Hip(ForceInit);
            FVector LastToe = FVector::ZeroVector;
            double Drift = 0;
            int32 Contacts = 0;
            for (int32 Frame = 0; Frame < 60; ++Frame)
            {
                ArenaBotMotion::Update(Mesh, FVector(0, Side * 820, 0), Fwd);
                Mesh->TickAnimation(1.f / 60.f, false);
                Mesh->RefreshBoneTransforms();
                if (Frame < 12) continue;
                // Mesh faces +Y. Right strafe moves the capsule along local -X.
                const FVector Toe = Mesh->GetBoneLocation(TEXT("ball_l"), EBoneSpaces::ComponentSpace);
                if (Frame > 12 && Toe.Z < 3.5 && LastToe.Z < 3.5)
                {
                    Drift += FMath::Abs((Toe.X - LastToe.X) * 60. - Side * 820.);
                    ++Contacts;
                }
                LastToe = Toe;
                Hip += Mesh->GetBoneLocation(TEXT("pelvis"), EBoneSpaces::ComponentSpace);
                Left += Mesh->GetBoneLocation(TEXT("foot_l"), EBoneSpaces::ComponentSpace);
                Right += Mesh->GetBoneLocation(TEXT("foot_r"), EBoneSpaces::ComponentSpace);
            }
            AddInfo(FString::Printf(TEXT("STRIDE %s %d hip %.2f foot %.2f contacts %d drift %.1f"),Name, Side, Hip.GetSize().X,Left.GetSize().X,Contacts,Drift/FMath::Max(1,Contacts)));
            TestTrue(TEXT("Planted toe drift under 15% of ground speed"), Contacts >= 4 && Drift / Contacts < 820. * .15);
            TestTrue(TEXT("Hip stays near capsule"), Hip.GetSize().X < 55.);
            TestTrue(FString::Printf(TEXT("%s strafe %d both feet move laterally (%.1f, %.1f cm)"),
                Name, Side, Left.GetSize().X, Right.GetSize().X), Left.GetSize().X > 10 && Right.GetSize().X > 10);
        }

        // Read the posed joints rather than the requested angles. The rig
        // faces +Y. Aiming must not move the feet or separate the two grips.
        using FormType=ArenaCatalog::EForm;
        for(const auto Form:{FormType::Flamethrower,FormType::Pulse,FormType::Bloom,FormType::Spark,FormType::Sleeve,FormType::Weaver,
                FormType::Surge,FormType::Frost,FormType::Incendiary,FormType::Vault}){
            const auto* Contact=ArenaGripPose::Contacts(Form);
            if(!TestNotNull(TEXT("Pitch grip"),Contact)) continue;
            FQuat Level;
            FVector FootL,FootR;
            double WorstAim=0,WorstGap=0,WorstFoot=0,Down=0,Up=0;
            for(const float Pitch:{0.f,-45.f,-82.f,45.f,82.f}){
                ArenaBotMotion::Update(Mesh,FVector::ZeroVector,Fwd,Pitch,false,Form);
                for(int32 Frame=0;Frame<30;++Frame) Mesh->TickAnimation(1.f/60.f,false);
                Mesh->RefreshBoneTransforms();
                const auto Joint=[&](FName Bone){return Mesh->GetBoneTransform(Mesh->GetBoneIndex(Bone),FTransform::Identity);};
                const FQuat Chest=Joint(TEXT("spine_03")).GetRotation();
                if(Pitch==0){
                    Level=Chest;
                    FootL=Joint(TEXT("foot_l")).GetLocation();
                    FootR=Joint(TEXT("foot_r")).GetLocation();
                }
                const FVector Forward=(Chest*Level.Inverse()).RotateVector(FVector::UnitY());
                if(Pitch==-45) Down=Forward.Rotation().Pitch;
                if(Pitch==45) Up=Forward.Rotation().Pitch;
                WorstFoot=FMath::Max3(WorstFoot,FVector::Distance(FootL,Joint(TEXT("foot_l")).GetLocation()),
                    FVector::Distance(FootR,Joint(TEXT("foot_r")).GetLocation()));
                const auto Hand=Joint(TEXT("hand_r"));
                const FQuat Gun=Hand.GetRotation()*ArenaGripPose::WeaponInHandRotation(ArenaGripPose::Classify(Form));
                const FVector Expected=FQuat(FVector::UnitX(),FMath::DegreesToRadians(Pitch)).RotateVector(FVector::UnitY());
                WorstAim=FMath::Max(WorstAim,FMath::RadiansToDegrees(FMath::Acos(Gun.GetAxisX().Dot(Expected))));
                if(Contact->bSupported){
                    const FVector Front=Hand.TransformPosition(ArenaGripPose::HandPalmLocalOffset())+
                        Gun.RotateVector((Contact->Front-Contact->Rear)*ArenaGripPose::HeldScale);
                    const FVector Palm=Joint(TEXT("hand_l")).TransformPosition(ArenaGripPose::SupportPalmLocalOffset());
                    WorstGap=FMath::Max(WorstGap,FVector::Distance(Front,Palm));
                }else if(Form==FormType::Sleeve){
                    const FVector Cuff=Hand.TransformPosition(ArenaGripPose::HandPalmLocalOffset())+
                        Gun.RotateVector((ArenaGripPose::LanceCuff-Contact->Rear)*ArenaGripPose::HeldScale);
                    WorstGap=FMath::Max(WorstGap,FMath::PointDistToSegment(Cuff,
                        Joint(TEXT("lowerarm_r")).GetLocation(),Hand.GetLocation()));
                }
            }
            const FString Angles=FString::Printf(TEXT("AIM_POSE %s form=%d barrel=%.2f grip=%.2f feet=%.2f chest=%.1f/%.1f"),
                Name,int32(Form),WorstAim,WorstGap,WorstFoot,Down,Up);
            AddInfo(Angles);
            TestTrue(Angles,WorstAim<.75 && WorstGap<1. && WorstFoot<2. && Down<-24 && Up>13);
        }

        // Run through repeated zero-speed crossings with the weapon raised.
        // Measure both collarbones in component space so actor travel is excluded.
        const bool bRanger = FCString::Strcmp(Name, TEXT("SK_Q3_Ranger")) == 0;
        for (const auto& Row : ArenaCatalog::Base)
        {
            const auto Grip = Row.Form;
            if (!bRanger && Grip != ArenaCatalog::EForm::Pulse && Grip != ArenaCatalog::EForm::Vortex) continue;
            const auto* Contact = ArenaGripPose::Contacts(Grip);
            if (!TestNotNull(TEXT("Base weapon grip points"), Contact)) continue;
            double MaxGap = 0, AimError = 0;
            FQuat LastL = FQuat::Identity, LastR = FQuat::Identity;
            double Peak = 0.;
            for (int32 Frame = -15; Frame < 90; ++Frame)
            {
                const double Speed = 380. * FMath::Cos(Frame * UE_PI / 30.);
                ArenaBotMotion::Update(Mesh, FVector(0, Speed, 0), Fwd, 0, false, Grip, false, Frame == 30 ? .085f : 0.f);
                Mesh->TickAnimation(1.f / 30.f, false);
                Mesh->RefreshBoneTransforms();
                const auto L = Mesh->GetBoneTransform(Mesh->GetBoneIndex(TEXT("clavicle_l")), FTransform::Identity).GetRotation();
                const auto R = Mesh->GetBoneTransform(Mesh->GetBoneIndex(TEXT("clavicle_r")), FTransform::Identity).GetRotation();
                if (Frame > 0)
                    Peak = FMath::Max(Peak, FMath::Max(LastL.AngularDistance(L), LastR.AngularDistance(R)));
                if (Frame >= 0)
                {
                    const auto Wrist = [&](FName Bone) { return Mesh->GetBoneTransform(Mesh->GetBoneIndex(Bone), FTransform::Identity); };
                    const auto Hand = Wrist(TEXT("hand_r"));
                    const FQuat Gun = Hand.GetRotation() * ArenaGripPose::WeaponInHandRotation(ArenaGripPose::Classify(Grip));
                    const FVector Expected = FQuat(FVector::UnitX(), FMath::DegreesToRadians(Frame == 30 ? 4.5 : 0.)).RotateVector(FVector::UnitY());
                    AimError = FMath::Max(AimError, FMath::Acos(FVector::DotProduct(Gun.GetAxisX(), Expected)));
                    if (Contact->bSupported)
                    {
                        const FVector Front = Hand.TransformPosition(ArenaGripPose::HandPalmLocalOffset()) +
                            Gun.RotateVector((Contact->Front - Contact->Rear) * ArenaGripPose::HeldScale);
                        const FVector Palm = Wrist(TEXT("hand_l")).TransformPosition(ArenaGripPose::SupportPalmLocalOffset());
                        MaxGap = FMath::Max(MaxGap, FVector::Distance(Front, Palm));
                    }
                }
                LastL = L;
                LastR = R;
            }
            TestTrue(FString::Printf(TEXT("%s %s support gap %.3f cm"),Name,Row.Action,MaxGap), MaxGap < 1.);
            TestTrue(FString::Printf(TEXT("%s %s aim error %.3f degrees"),Name,Row.Action,FMath::RadiansToDegrees(AimError)), AimError < FMath::DegreesToRadians(.5));
            TestTrue(FString::Printf(TEXT("%s grip %d collar rotation per tick %.2f degrees"),
                Name, int32(Grip), FMath::RadiansToDegrees(Peak)), Peak < FMath::DegreesToRadians(10.));
        }
    }
    return !HasAnyErrors();
}
#endif
