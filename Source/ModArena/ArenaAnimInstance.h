#pragma once

#include "CoreMinimal.h"
#include "ArenaFacialMotion.h"
#include "ArenaGroundPose.h"
#include "ArenaMomentum.h"
#include "ArenaReaction.h"
#include "ArenaGripPose.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ArenaReactionNet.h"
#include "ArenaAnimInstance.generated.h"

class UAnimSequence;

enum class EArenaAnimClip : uint8
{
    Idle = 0,
    JogFwd,
    JogFwdRight,
    JogRight,
    JogBwdRight,
    JogBwd,
    JogBwdLeft,
    JogLeft,
    JogFwdLeft,
    Jump,
    Fall,
    Land,
    Count
};

enum class EArenaAirState : uint8
{
    Grounded = 0,
    Jumping,
    Falling,
    Landing
};

struct FArenaLocomotionAnimProxy : public FAnimInstanceProxy
{
    FArenaLocomotionAnimProxy() = default;
    explicit FArenaLocomotionAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

    virtual void Initialize(UAnimInstance* InAnimInstance) override;
    void AdvanceMotion(float DeltaSeconds);
    virtual bool Evaluate(FPoseContext& Output) override;

    void SetMotionInput(const FVector& InVelocity, const FVector& InFacing, float InAimPitchDeg, bool bInAirborne);
    void SetWeaponGripInput(ArenaCatalog::EForm InForm, bool bInCrouching, float InFireFlash);
    void SetFacialInput(EArenaFaceLifeState InLife, float InGazeYawDeg, float InGazePitchDeg, float InHurtAlpha, uint32 InAppearanceStyle);
    void ResetFacialForSpawn(int32 Seed);
    UAnimSequence* GetPrimaryClip(float& OutTime) const;

    // Exposed state for deterministic unit tests and debugging.
    EArenaAnimClip ActiveClip = EArenaAnimClip::Idle;
    EArenaAnimClip PrevClip = EArenaAnimClip::Idle;
    EArenaAirState AirState = EArenaAirState::Grounded;
    float BlendAlpha = 1.f;
    float ActiveTime = 0.f;
    float PrevTime = 0.f;
    float PlayRate = 1.f;
    float SmoothedPitchDeg = 0.f;
    float TargetPitchDeg = 0.f;
    float AimTargetDeg = 0.f;
    float WeaponPitchDeg = 0.f;
    float StopTime = 0.f;
    float LandTimer = 0.f;
    float JumpTimer = 0.f;
    FVector Velocity = FVector::ZeroVector;
    FVector Facing = FVector::ForwardVector;
    bool bAirborne = false;
    bool bWasAirborne = false;
    bool bSwimming = false;
    float FeignPhase = 0.f;
    float SwimWeight = 0.f, KickPhase = 0.f;
    FArenaGroundPose Ground;
    FArenaReaction Reaction;
    FArenaInjuryPose Injury;
    FArenaMomentum Momentum;
    struct FStock
    {
        float Compression=0, BackSpeed=0, Rise=0, PitchSpeed=0, Settle=0;
        ArenaCatalog::EForm Form=ArenaCatalog::EForm::Count;
        void Kick(ArenaCatalog::EForm Weapon,bool Alternate=false);
        void Advance(float Dt);
    } Stock;
    FStock DuetRightWrist, DuetLeftWrist;
    void ResetCombatMotion();
    ArenaCatalog::EForm GripForm = ArenaCatalog::EForm::Count;
    EArenaGripStyle GripStyle = EArenaGripStyle::None;
    bool bPairedDuet = false;
    float GripBlendAlpha = 0.f;
    float CrouchBlendAlpha = 0.f;
    float GripRecoilAlpha = 0.f;
    float BladeAlpha = 0.f;
    float ReloadProgress = 0.f;
    bool bFieldReload = false;
    bool bCrouching = false;
    FArenaFacialState Facial;
    EArenaFaceLifeState DesiredFaceLife = EArenaFaceLifeState::Alive;
    float DesiredGazeYawDeg = 0.f;
    float DesiredGazePitchDeg = 0.f;
    float DesiredHurtAlpha = 0.f;
    uint32 AppearanceStyle = 0;
    bool bFacialEnabled = false;

    // All eight mannequin jogs travel 600 cm/s before root locking.
    static float JogRate(double Speed) { return FMath::Clamp(float(Speed / 600.), .15f, 2.1f); }
    static EArenaAnimClip SelectGroundedClip(const FVector& Vel, const FVector& Face);

private:
    UAnimSequence* ResolveClip(EArenaAnimClip Slot) const;
    void TransitionTo(EArenaAnimClip Next);
    void ApplyUpperBodyPitch(FPoseContext& Output, float PitchDeg) const;
    void ApplyWeaponGripPose(FPoseContext& Output) const;
    void ApplyFacialHeadMotion(FPoseContext& Output) const;

    UAnimSequence* CachedClips[int32(EArenaAnimClip::Count)]{};
};

// Lightweight C++ UAnimInstance providing smooth 8-directional locomotion cross-fading,
// Jump/Fall/Land transitions, and procedural upper-body pitch Aim Offset across all
// Mannequin-compatible rigs (Manny, Quinn, Courier, Rook).
UCLASS(Transient)
class MODARENA_API UArenaLocomotionAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    void SetMotionState(const FVector& Velocity, const FVector& Facing, float AimPitchDeg, bool bAirborne);
    void SetWeaponGrip(ArenaCatalog::EForm InForm, bool bInCrouching = false, float InFireFlash = 0.f, float PreviewReload = -1.f, float PreviewBlade = 0.f);
    void SetFacialState(EArenaFaceLifeState InLife, float InGazeYawDeg, float InGazePitchDeg, float InHurtAlpha, uint32 InAppearanceStyle);
    void ResetFacialForSpawn(int32 Seed);
    UAnimSequence* GetActiveClipAndTime(float& OutTime) const;
    void ReactToHit(FName Bone, FVector WorldPoint, FVector WorldDirection, float Strength,
        bool bLab = false, bool bPlanted = true, float Age = 0.f);
    FArenaReactionCursor GuideReactionCursor;
    void PlayCombatImpact(const FArenaWounds& Event, double Now);
    void ClearReactions() { ReactionState = {}; }
    void SetFeignPhase(float Phase) { RequestedFeignPhase=Phase; }
    void UpdateInjury(const FArenaInjury& Marker, double Now) {Proxy.Injury.Sync(Marker,Now);}
    void ClearInjury() {Proxy.Injury={};}
    void ResetCombatMotion();
    void OnWeaponShot(ArenaCatalog::EForm Form,bool Alternate) {Proxy.Stock.Kick(Form,Alternate);}
    void OnDuetWristShot(bool Left,bool Alternate)
    {
        (Left?Proxy.DuetLeftWrist:Proxy.DuetRightWrist).Kick(ArenaCatalog::EForm::Duet,Alternate);
    }
    const FArenaReaction& GetReaction() const { return ReactionState; }

    const FArenaLocomotionAnimProxy& GetLocomotionProxy() const { return Proxy; }

protected:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return &Proxy; }
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override {}

private:
    friend struct FArenaLocomotionAnimProxy;
    // Keep all directions alive while the worker thread samples the proxy.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UAnimSequence>> MotionClips;

    float RequestedFeignPhase=0.f;
    FArenaReaction ReactionState;
    FArenaLocomotionAnimProxy Proxy{this};
    float LastAppliedBlink = -1.f;
    float LastAppliedTension = -1.f;
    uint32 LastAppliedStyle = 99u;
};
