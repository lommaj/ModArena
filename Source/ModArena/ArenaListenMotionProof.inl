#include "ArenaMechanismProof.h"
// Editor-only addition to -RoomProof, one local player per loopback process.
#include "LabRigProfile.h"
#include "Animation/AnimSequence.h"
#include "ArenaAnimInstance.h"
#include "ArenaGear.h"
#include "ArenaGripPose.h"
#include "Conversion/RelayMode.h"
#include "Conversion/SaltRun.h"
#include "ProceduralMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "InputKeyEventArgs.h"
#include "UObject/Package.h"

namespace ArenaListenMotion
{
struct FTrace
{
    TWeakObjectPtr<AArenaState> World;
    TWeakObjectPtr<AArenaRunner> Subject;
    int32 Phase=0;
    FVector Start=FVector::ZeroVector;
    float Since=-1, StartClock=0;
    bool Forward=false,Right=false;
    bool Ordered=false;
    float LiveSince=-1;
};

static bool Observe(AArenaRunner& Local,AArenaState& S,bool Host)
{
    static FTrace Trace;
    if(Trace.World.Get()!=&S){
        Trace=FTrace{};
        Trace.World=&S;
    }
    // Use the same class selection and shop RPCs as manual play. Neither
    // player starts moving until live play and replicated equipment settle.
    if(auto* Salt=Cast<ASaltRunner>(&Local)){
        // The guest's normal exit returns Salt to Lobby immediately. Only
        // accept this after all four live samples have already passed.
        if(Host && Trace.Phase==4 && S.Flow.Phase=="Lobby") return true;
        if(!Trace.Ordered && S.Flow.Phase=="Buy"){
            Salt->ServerOrder(1,false,S.Flow.Serial);
            Trace.Ordered=true;
        }
        if(S.Flow.Phase!="Live") return false;
    }
    if(auto* RelayPlayer=Cast<ARelayRunner>(&Local); RelayPlayer && !Trace.Ordered){
        RelayPlayer->SelectRole(Relay::Anchor);
        Trace.Ordered=true;
    }
    if(Trace.LiveSince<0) Trace.LiveSince=S.Elapsed;
    const float Time=S.Elapsed-Trace.LiveSince;
    // Let the guest exit before the host. The host must have observed the
    // stopped guest while connected, never infer idle from disconnection.
    if(Trace.Phase==4) return Time>=(Host?5.f:4.f);
    auto* PC=Cast<APlayerController>(Local.GetController());
    if(!PC) return false;
    auto Hold=[PC](FKey Key,bool Down,bool& WasDown){
        if(Down==WasDown) return;
        WasDown=Down;
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    Hold(EKeys::W,Time>=.65f && Time<1.12f,Trace.Forward);
    Hold(EKeys::D,Time>=1.96f && Time<2.36f,Trace.Right);

    AArenaRunner* Other=nullptr;
    for(const auto& Card:S.PlayerArray)
        if(Card && Card.Get()!=Local.Scorecard() && !Card->IsABot()) Other=Cast<AArenaRunner>(Card->GetPawn());
    auto* Body=IsValid(Other)?Other->GetMesh():nullptr;
    const auto* Anim=Body?Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance()):nullptr;
    float Clock=0;
    const auto* Clip=Anim?Anim->GetActiveClipAndTime(Clock):nullptr;
    const auto* Model=Body?Body->GetSkeletalMeshAsset():nullptr;
    const FVector Velocity=Body?Other->GetVelocity():FVector::ZeroVector;
    if(Time>=3.85f){
        UE_LOG(LogTemp,Error,TEXT("ROOMPROOF motion failed host=%d phase=%d clip=%s mesh=%s velocity=%s"),
            int32(Host),Trace.Phase,*GetNameSafe(Clip),*GetNameSafe(Model),*Velocity.ToCompactString());
        FPlatformMisc::RequestExit(false);
        return false;
    }
    if(!Body || !Other->Scorecard() || S.PlayerArray.Num()!=2 || Other->IsLocallyControlled() ||
       Other->HasAuthority()!=Host || Other->Health<=0 || Other->Frozen || !Body->IsVisible() ||
       !Model ||
       (Trace.Phase>0 && Trace.Subject.Get()!=Other)) return false;

    const auto* Gear=Other->FindComponentByClass<UArenaGear>();
    const auto& Row=ArenaCatalog::View(&S,Gear?Gear->ConfirmedSlot():0,ArenaCatalog::Kit(Other));
    const FName WeaponTag(*(FString(TEXT("ArenaForm."))+Row.Action));
    TInlineComponentArray<UProceduralMeshComponent*> Parts(Other);
    int32 Held=0;
    for(auto* Part:Parts)
        if(Part->IsRegistered() && Part->GetAttachParent()==Body && Part->GetAttachSocketName()==TEXT("hand_r")
            && Part->ComponentHasTag(WeaponTag) && Part->IsVisible() && ArenaMechanismProof::Complete(Part)) ++Held;

    // Check the actual animation node and signed progress along the actor's
    // axis over multiple observations. A playing clip on a stationary pawn,
    // or a moving pawn with the wrong clip, cannot advance the proof.
    const int32 Index=Trace.Phase==3?0:Trace.Phase;
    const FVector Axis=Index==1?Other->GetActorForwardVector():Other->GetActorRightVector();
    const bool Moving=Index!=0;
    const bool RightSpeed=Moving?(Velocity|Axis)>125.:Velocity.Size2D()<2.;
    if(!Clip || Body->bPauseAnims || Anim->GetLocomotionProxy().PlayRate<=0 ||
       Held!=1 || Anim->GetLocomotionProxy().GripForm!=Row.Form ||
       Anim->GetLocomotionProxy().GripStyle!=ArenaGripPose::Classify(Row.Form) ||
       Clip->GetOutermost()->GetName()!=RelayRig::Clips[Index].Path ||
       !RightSpeed || (Trace.Phase==3 && Time<2.65f)){
        Trace.Since=-1;
        return false;
    }
    if(Trace.Since<0){
        Trace.Subject=Other;
        Trace.StartClock=Clock;
        Trace.Start=Other->GetActorLocation();
        Trace.Since=Time;
        return false;
    }
    const FVector Travel=Other->GetActorLocation()-Trace.Start;
    if(!Moving && Travel.Size2D()>2.){
        Trace.Since=-1;
        return false;
    }
    if(Time-Trace.Since<(Moving?.06f:.12f) || (Moving && (Travel|Axis)<48.)) return false;
    // A selected sequence alone does not show the remote character animating.
    if(FMath::Abs(Clock-Trace.StartClock)<.01f) return false;
    UE_LOG(LogTemp,Display,TEXT("ROOMPROOF motion host=%d peer=%d phase=%d clip=%s speed=%.1f distance=%.1f mesh=%s clock=%.3f->%.3f weapon=%s"),
        int32(Host),Other->Scorecard()->GetPlayerId(),Trace.Phase,*Clip->GetName(),Velocity.Size2D(),Travel.Size2D(),*Model->GetName(),Trace.StartClock,Clock,Row.Action);
    ++Trace.Phase;
    Trace.Since=-1;
    return false;
}
}
