#include "RelayField.h"
#include "RelayMode.h"
#include "../ArenaAnimInstance.h"
#include "../ArenaCatalog.h"
#include "../ArenaGear.h"
#include "../ArenaLagComp.h"
#include "../CanalPlay.h"
#include "Animation/Skeleton.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace RelayField
{
static bool Active(const AArenaState* State,const ARelayRunner& Runner)
{
    const auto* Card=Runner.Scorecard();
    return Runner.HasAuthority() && State && State->Ready && !State->bLobbyOpen &&
        State->Warmup<=0 && State->Winner<0 && Runner.Health>0 && !Runner.Frozen &&
        Card && (Card->Team==0 || Card->Team==1) && !Card->IsOnlyASpectator();
}

static bool CanHide(const AArenaState* State,const ARelayRunner& Spy)
{
    if(!Active(State,Spy) || Spy.RelayRole!=Relay::Spy || Spy.PrimeStartedAt>=0.f ||
        Spy.NextMaskAt>State->GetServerWorldTimeSeconds() || Spy.BurningUntil>State->GetServerWorldTimeSeconds() ||
        Spy.InfectedUntil>State->GetServerWorldTimeSeconds()) return false;
    const int32 Id=Spy.Scorecard()->GetPlayerId();
    return !State->Flags.ContainsByPredicate([Id](const auto& Flag){return Flag.Carrier>=0 && Flag.Carrier==Id;});
}

static bool ClearPath(const ARelayRunner& From,const ARelayRunner& To,double Range)
{
    const FVector Start=From.GetActorLocation(),End=To.GetActorLocation();
    if(FVector::DistSquared(Start,End)>Range*Range) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RelayFieldSight),false,&From);
    Query.AddIgnoredActor(&To);
    return !From.GetWorld()->LineTraceTestByChannel(Start,End,ECC_Visibility,Query);
}

int32 Scan(ARelayMode& Mode,ARelayRunner& Scout,double Range)
{
    if(!Mode.HasAuthority() || Scout.RelayRole!=Relay::Courier || !Active(Mode.Match,Scout)) return 0;
    int32 Revealed=0;
    for(auto& Entry:Mode.Players){
        auto* Enemy=Cast<ARelayRunner>(Entry.Get());
        if(!IsValid(Enemy) || Enemy->RelayRole!=Relay::Spy || (!Enemy->bFeigning && Enemy->DisguiseTeam<0) ||
           !Active(Mode.Match,*Enemy) || Enemy->Scorecard()->Team==Scout.Scorecard()->Team ||
           !ClearPath(Scout,*Enemy,Range)) continue;
        Enemy->BreakDisguise();
        Enemy->NextMaskAt=Mode.Match->GetServerWorldTimeSeconds()+4.;
        Enemy->ClientMedal(TEXT("EXPOSED"),TEXT("SCOUT DETECTED YOU   4s"),2);
        ++Revealed;
    }
    if(Revealed) Scout.ClientMedal(TEXT("SPY EXPOSED"),TEXT("DISGUISE DISABLED   4s"),1);
    return Revealed;
}

bool NeedsCare(const ARelayRunner& Runner)
{
    const auto* State=Runner.GetWorld()->GetGameState<AArenaState>();
    const double Now=State?State->GetServerWorldTimeSeconds():0.;
    return Runner.Health>0 && (Runner.Health<Runner.MaxHP() || Runner.InfectedUntil>Now ||
        Runner.BurningUntil>Now || Runner.SlowUntil>Now || Runner.ConcussedUntil>Now);
}

int32 Treat(ARelayRunner& Patient,int32 Dose,bool Overheal,double Now)
{
    if(!Patient.HasAuthority() || Patient.Health<=0 || Patient.Frozen || Dose<=0) return 0;
    const int32 Added=FMath::Clamp(Patient.MaxHP()+(Overheal?25:0)-Patient.Health,0,Dose);
    Patient.Health+=Added;
    if(Overheal && Patient.Health>Patient.MaxHP()) Patient.NextOverhealDecay=Now+4.;
    Patient.Extinguish();
    Patient.SlowUntil=Patient.InfectedUntil=Patient.ConcussedUntil=0.f;
    Patient.Infector.Reset();
    Patient.NextInfectTick=0.;
    Patient.ForceNetUpdate();
    return Added;
}

bool Infect(ARelayRunner& Medic,ARelayRunner& Victim,double Now,double Expires)
{
    if(!Medic.HasAuthority() || !Medic.Scorecard() || !Victim.Scorecard() ||
        Medic.Scorecard()->Team==Victim.Scorecard()->Team || Victim.Health<=0 ||
        Victim.Frozen || Victim.ProtectedNow() || Expires<=Now) return false;
    if(Victim.InfectedUntil<=Now) Victim.NextInfectTick=Now+1.;
    Victim.InfectedUntil=FMath::Max(Victim.InfectedUntil,float(Expires));
    Victim.Infector=&Medic;
    Victim.BreakDisguise();
    Victim.ForceNetUpdate();
    return true;
}
}

void ARelayRunner::BreakDisguise()
{
    if(!HasAuthority() || (DisguiseTeam<0 && !bFeigning && DisguiseRole==255)) return;
    DisguiseTeam=-1;
    DisguiseRole=255;
    bFeigning=false;
    if(const auto* State=GetWorld()->GetGameState<AArenaState>())
        NextMaskAt=FMath::Max(NextMaskAt,State->GetServerWorldTimeSeconds()+.6);
    ForceNetUpdate();
}

void ARelayRunner::ServerSelectDisguise_Implementation(uint8 Choice)
{
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    if(Choice>=Relay::Count || bFeigning || !RelayField::CanHide(State,*this)) return;
    DisguiseRole=Choice;
    DisguiseTeam=1-Scorecard()->Team;
    ForceNetUpdate();
}

void ARelayRunner::ServerToggleDisguise_Implementation()
{
    if(DisguiseTeam>=0) BreakDisguise();
    else ServerSelectDisguise_Implementation(Relay::Anchor);
}

void ARelayRunner::ServerToggleFeign_Implementation()
{
    if(bFeigning){ BreakDisguise(); return; }
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!RelayField::CanHide(State,*this) || !GetCharacterMovement()->IsMovingOnGround()) return;
    bFeigning=true;
    StopJumping();
    GetCharacterMovement()->StopMovementImmediately();
    ForceNetUpdate();
}

int32 ARelayRunner::PredictToolContact()
{
    LocalContactAt=GetWorld()->GetTimeSeconds();
    LastToolOutcome=Relay::EToolOutcome::None;
    PendingToolId=0;
    if(RelayRole!=Relay::Mender && RelayRole!=Relay::Engineer) return 0;
    PendingToolRole=RelayRole;
    PendingToolLife=Wounds.Life;
    NextToolId=NextToolId==MAX_int32?1:NextToolId+1;
    PendingToolId=NextToolId;
    return PendingToolId;
}

bool ARelayRunner::AwaitingToolOutcome() const
{
    const double Age=GetWorld()->GetTimeSeconds()-LocalContactAt;
    return PendingToolId>0 && Wounds.Life==PendingToolLife && RelayRole==PendingToolRole &&
        HasContactTool() && Health>0 && !Frozen && !bFeigning && Age>=0. && Age<.28;
}

void ARelayRunner::ReportTool(Relay::EToolOutcome Outcome)
{
    if(HasAuthority() && IsPlayerControlled()) ClientToolOutcome(uint8(Outcome),ReportingToolId);
}

void ARelayRunner::ClientToolOutcome_Implementation(uint8 Result,int32 Request)
{
    using E=Relay::EToolOutcome;
#if WITH_EDITOR
    ++ProofToolReplies;
    ProofToolEcho=Request;
    ProofToolResult=Result;
#endif
    // Reject stale successes AND misses before touching a newer display.
    // Only a synchronous authority-side action may omit the prediction.
    if(Request!=0 || !HasAuthority()){
        if(Request!=PendingToolId || !AwaitingToolOutcome()) return;
        PendingToolId=0;
    }
    LastToolOutcome=E::None;
    if(!IsLocallyControlled() || !IsPlayerControlled() || !HasContactTool() || Health<=0 || Frozen || bFeigning) return;
    const auto Outcome=E(Result);
    const bool Wrench=Outcome>=E::Repair && Outcome<=E::Barrier;
    const bool Injector=Outcome>=E::Heal && Outcome<=E::Debuff;
    if(!((RelayRole==Relay::Engineer && Wrench) || (RelayRole==Relay::Mender && Injector))) return;
    LastToolOutcome=Outcome;
    // Reliable Feedback(1) precedes this correlated service receipt.
    // Keep the reticle and sound, but don't replay HIT when the tool
    // caption ends. Enemy wrench impacts have no service outcome.
    if(Cue==1 && Outcome!=E::Barrier) CueTime=0.f;
    LastToolAt=Request?LocalContactAt:GetWorld()->GetTimeSeconds();
}

float ARelayRunner::ToolPulse(Relay::EToolOutcome& Out) const
{
    using E=Relay::EToolOutcome;
    Out=E::None;
    if(LastToolOutcome==E::None || !IsLocallyControlled() || !IsPlayerControlled() ||
       !HasContactTool() || Health<=0 || Frozen || bFeigning || LocalContactAt>LastToolAt ||
       RelayRole!=(LastToolOutcome<=E::Barrier?Relay::Engineer:Relay::Mender)) return 0.f;
    const double Age=GetWorld()->GetTimeSeconds()-LastToolAt;
    if(Age<0. || Age>=.28) return 0.f;
    Out=LastToolOutcome;
    return float(1.-Age/.28);
}

void ARelayMode::MedicalContact(ARelayRunner* Source,FVector Start,FVector Aim)
{
    if(!HasAuthority() || !IsValid(Source) || !RelayField::Active(Match,*Source) ||
        Source->RelayRole!=Relay::Mender || Source->RelayWeaponSlot!=1 || !Players.Contains(Source)) return;
    using EOutcome=Relay::EToolOutcome;
    EOutcome Outcome=EOutcome::None;
    ON_SCOPE_EXIT { Source->ReportTool(Outcome); };
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
        Pool->PresentAction(Start,Source->Scorecard()->GetPlayerId(),uint8(ArenaCatalog::Kit(Source)),false);
    const double Now=Match->GetServerWorldTimeSeconds();
    FHitResult Contact;
    {
        FArenaLagComp::FScope Rewind(LagComp.Get(),Now,Source,Players);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RelayMedical),false,Source);
        FArenaLagComp::Trace(GetWorld(),Players,LagComp.Get(),Start,Start+Aim.GetSafeNormal()*200.,Source,Contact,Query);
    }
    auto* Target=Cast<ARelayRunner>(Contact.GetActor());
    if(!IsValid(Target) || Target==Source || !RelayField::Active(Match,*Target)) return;
    if(Target->Scorecard()->Team==Source->Scorecard()->Team){
        // NeedsCare includes missing health. Only a real ailment earns a cure.
        const bool Ailment=Target->BurningUntil>Now || Target->InfectedUntil>Now ||
            Target->SlowUntil>Now || Target->ConcussedUntil>Now;
        const bool Cure=RelayField::NeedsCare(*Target);
        const int32 Added=RelayField::Treat(*Target,30,true,Now);
        if(Added || Cure){
            Outcome=Ailment?EOutcome::Cure:Target->Health>Target->MaxHP()?EOutcome::Overheal:EOutcome::Heal;
            Record(TEXT("relay.restore"),Target,Added);
            Record(TEXT("relay.assist"),Source,Relay::Mender);
            Source->Feedback(1);
        }
    }else if(RelayField::Infect(*Source,*Target,Now,Now+10.)){
        Outcome=EOutcome::Debuff;
        Record(TEXT("relay.counter"),Source,Relay::Mender);
        Source->Feedback(1);
    }
}

void ARelayMode::TickInfection(ARelayRunner& Target,double Now)
{
    auto* OwnerMedic=Target.Infector.Get();
    if(!OwnerMedic || !OwnerMedic->Scorecard() || !Target.Scorecard() ||
       OwnerMedic->Scorecard()->Team==Target.Scorecard()->Team || Target.Health<=0 ||
       Target.InfectedUntil<=0 || Target.ProtectedNow() || Target.Frozen){
        Target.InfectedUntil=0.f;
        Target.Infector.Reset();
        Target.NextInfectTick=0.;
        return;
    }
    const double End=Target.InfectedUntil;
    if(Now>=Target.NextInfectTick && Target.NextInfectTick<=End+.001){
        Target.NextInfectTick+=1.;
        HurtPlayer(&Target,6,OwnerMedic,nullptr,false,false,true);
        if(Target.Health<=0 || !Target.InfectedUntil) return;
        // A chain never outlives its original infection or hops through a wall.
        for(auto& P:Players){
            auto* Ally=Cast<ARelayRunner>(P.Get());
            if(!IsValid(Ally) || Ally==&Target || !Ally->Scorecard() || Ally->InfectedUntil>Now ||
               Ally->Scorecard()->Team!=Target.Scorecard()->Team || !RelayField::ClearPath(Target,*Ally,140.)) continue;
            RelayField::Infect(*OwnerMedic,*Ally,Now,FMath::Min(Now+8.,End));
        }
    }
    if(Now>=End){
        Target.InfectedUntil=0.f;
        Target.Infector.Reset();
        Target.NextInfectTick=0.;
        Target.ForceNetUpdate();
    }
}

void ARelayMode::TickField(ARelayRunner& Target,double Now)
{
    if(!RelayField::Active(Match,Target)) return;
    if(Target.Health>Target.MaxHP() && Now>=Target.NextOverhealDecay){
        Target.Health=FMath::Max(Target.MaxHP(),Target.Health-2);
        Target.NextOverhealDecay=Now+1.;
        Target.ForceNetUpdate();
    }
    if(Target.RelayRole==Relay::Courier && Now>=Target.NextScanAt){
        Target.NextScanAt=Now+.15;
        RelayField::Scan(*this,Target,215.);
    }
    if((Target.DisguiseTeam>=0 || Target.bFeigning) && (!RelayField::CanHide(Match,Target) ||
       (Target.bFeigning && !Target.GetCharacterMovement()->IsMovingOnGround()))) Target.BreakDisguise();
}

struct FRelayFeign
{
    float Phase=0.f;
    bool bFollowYaw=true;
};

void ARelayRunner::UpdateFeign(float Dt)
{
    const bool Down=bFeigning && RelayRole==Relay::Spy && Health>0 && !Frozen;
    if(!Down && !FeignView) return;
    if(!FeignView){
        FeignView=MakeShared<FRelayFeign>();
        FeignView->bFollowYaw=bUseControllerRotationYaw;
    }
    // The player can look around without spinning the body on the ground.
    bUseControllerRotationYaw=Down?false:FeignView->bFollowYaw;
    bVisualFeigning=Down;
    float& Phase=FeignView->Phase;
    Phase=Health<=0?0.f:FMath::FInterpConstantTo(Phase,Down?1.f:0.f,Dt,Down?1.60f:2.35f);
    if(auto* Anim=Cast<UArenaLocomotionAnimInstance>(GetMesh()->GetAnimInstance()))
        Anim->SetFeignPhase(Phase);
    if(!Down && Phase<=0.f) FeignView.Reset();
}

void ARelayRunner::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaTime,OutResult);
    if(!FeignView || Health<=0 || bFollowingFrag || GuidedMissileId) return;
    const float Weight=FMath::SmoothStep(0.f,1.f,FeignView->Phase);
    const double Floor=GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    OutResult.Location.Z=FMath::Lerp(OutResult.Location.Z,Floor+23.,double(Weight));
    OutResult.Rotation.Roll+=11.*Weight;
    if(const auto* S=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr; S && Canal::ActiveUnderwater(OutResult.Location,S->Layout==TEXT("2Fort"))){
        Canal::Grade(OutResult.PostProcessSettings);
        OutResult.PostProcessBlendWeight=1;
    }
}

// Evaluated on the animation worker with no game-thread state. Build the
// downed pose from bind directions so a reload, sprint or high aim cannot
// leave a limb floating. Component +Y is forward on the arena's -90° mesh.
void RelayField::ApplyFeign(FPoseContext& Output,float Phase)
{
    const auto& Bones=Output.Pose.GetBoneContainer();
    if(!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;
    const auto& Ref=Bones.GetSkeletonAsset()->GetReferenceSkeleton();
    const auto Find=[&](FName Name){
        const int32 I=Ref.FindBoneIndex(Name);
        return I==INDEX_NONE?FCompactPoseBoneIndex(INDEX_NONE):Bones.GetCompactPoseIndexFromSkeletonIndex(I);
    };
    const auto Hip=Find(TEXT("pelvis"));
    if(!Hip.IsValid()) return;
    const float Fall=FMath::SmoothStep(0.f,.95f,Phase);
    const float Drop=FMath::SmoothStep(.20f,.89f,Phase);
    const float Bend=FMath::Sin(Phase*PI);
    const float Shift=FMath::SmoothStep(0.f,.36f,Phase);
    FCompactPose Rest;
    Rest.SetBoneContainer(&Bones);
    Rest.ResetToRefPose();
    FCSPose<FCompactPose> Body;
    Body.InitPose(Rest);
    auto Root=Body.GetComponentSpaceTransform(Hip);
    const FVector SideAxis=FVector::UnitX();
    const FQuat Tilt(SideAxis,FMath::DegreesToRadians(90.f*Fall));
    const FQuat Twist(FVector::UnitY(),FMath::DegreesToRadians(7.f*Fall));
    Root.SetRotation((Twist*Tilt*Root.GetRotation()).GetNormalized());
    Root.SetTranslation(FVector(0.,-14.*Bend, FMath::Lerp(Root.GetTranslation().Z,14.,double(Drop))-9.*Bend));
    Body.SetComponentSpaceTransform(Hip,Root);
    auto Turn=[&](FName Name,FVector Axis,float Degrees){
        const auto Id=Find(Name);
        if(!Id.IsValid()) return;
        auto T=Body.GetComponentSpaceTransform(Id);
        T.SetRotation((FQuat(Axis,FMath::DegreesToRadians(Degrees))*T.GetRotation()).GetNormalized());
        Body.SetComponentSpaceTransform(Id,T);
    };
    auto Limb=[&](FName Name,FName Child,FVector Dir){
        const auto Id=Find(Name),Tip=Find(Child);
        if(!Id.IsValid() || !Tip.IsValid()) return;
        auto T=Body.GetComponentSpaceTransform(Id);
        const FVector Old=T.GetRotation().RotateVector(Rest[Tip].GetTranslation()).GetSafeNormal();
        if(Old.IsNearlyZero()) return;
        T.SetRotation((FQuat::FindBetweenNormals(Old,Dir.GetSafeNormal())*T.GetRotation()).GetNormalized());
        Body.SetComponentSpaceTransform(Id,T);
    };
    Turn(TEXT("spine_01"),SideAxis,-11.f*Bend);
    Turn(TEXT("spine_03"),SideAxis,-9.f*Bend);
    Turn(TEXT("neck_01"),FVector::UnitY(),16.f*Fall);
    Turn(TEXT("head"),FVector::UnitY(),24.f*Fall);
    // Knees fold first, then one leg straightens and the other remains bent.
    Limb(TEXT("thigh_l"),TEXT("calf_l"),Tilt.RotateVector({.18,.06+.50*Bend,-1.}));
    Limb(TEXT("calf_l"),TEXT("foot_l"),Tilt.RotateVector({.13,-.18-.85*Bend,-1.}));
    Limb(TEXT("thigh_r"),TEXT("calf_r"),Tilt.RotateVector({-.31,.42+.80*Bend,-1.}));
    Limb(TEXT("calf_r"),TEXT("foot_r"),Tilt.RotateVector({-.10,-.51-.70*Bend,-1.}));
    Turn(TEXT("foot_l"),FVector::UnitY(),31.f*Fall);
    Turn(TEXT("foot_r"),FVector::UnitY(),-34.f*Fall);
    // A braced elbow and an outstretched arm settle at different times.
    const float Arms=FMath::SmoothStep(.08f,1.f,Phase);
    Limb(TEXT("upperarm_l"),TEXT("lowerarm_l"),Tilt.RotateVector({.58,.30*Bend-.23*Arms,-1.}));
    Limb(TEXT("lowerarm_l"),TEXT("hand_l"),Tilt.RotateVector({-.64,.97*Bend+.31*Arms,-.78}));
    Limb(TEXT("upperarm_r"),TEXT("lowerarm_r"),Tilt.RotateVector({-.99,.30*Bend-.15*Arms,-.55}));
    Limb(TEXT("lowerarm_r"),TEXT("hand_r"),Tilt.RotateVector({-.93,.75*Bend-.05*Arms,.45*Arms-.14}));
    Turn(TEXT("hand_l"),FVector::UnitZ(),21.f*Arms);
    Turn(TEXT("hand_r"),FVector::UnitZ(),-12.f*Arms);
    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Body),Rest);
    for(const FCompactPoseBoneIndex I:Output.Pose.ForEachBoneIndex())
        Output.Pose[I].BlendWith(Rest[I],Shift);
}

// Local prediction and the accepted third-person action use independent clocks.
// A late confirmation must not make the owner jab a second time.
float ARelayRunner::ContactWeight(bool Predicted) const
{
    if(!HasContactTool() || Health<=0 || Frozen || bFeigning) return 0.f;
    const double Age=GetWorld()->GetTimeSeconds()-(Predicted?LocalContactAt:ContactStartedAt);
    const double End=RelayRole==Relay::Spy?.22:RelayRole==Relay::Engineer?.30:.38;
    if(Age<=0. || Age>=End) return 0.f;
    const double T=Age/End;
    return float(FMath::SmoothStep(0.,.32,T)*(1.-FMath::SmoothStep(.40,1.,T)));
}
