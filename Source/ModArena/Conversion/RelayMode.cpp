#include "RelayMode.h"
#include "RelayBuildables.h"
#include "RelayGrenades.h"
#include "RelayInsignia.h"
#include "RelayWard.h"
#include "RelayFilm.h"
#include "RelayMenu.h"
#include "../ArenaOpponent.h"
#include "../Fortress.h"
#include "../ArenaCatalog.h"
#include "../ArenaGear.h"
#include "../ArenaLagComp.h"
#include "../ArenaCadence.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"

ARelayState::ARelayState()
{
#if WITH_EDITOR
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=FParse::Param(FCommandLine::Get(),TEXT("RelayRolesProof"));
#endif
}
#if WITH_EDITOR
namespace RelayRolesProof { void Check(ARelayMode* Mode,AArenaState& State,float Dt); }
void ARelayState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("RelayRolesProof")))
        RelayRolesProof::Check(GetWorld()->GetAuthGameMode<ARelayMode>(),*this,Dt);
}
#endif

ARelayMode::ARelayMode()
{
    GameStateClass=ARelayState::StaticClass();
    RunnerClass=ARelayRunner::StaticClass();
    HUDClass=ARelayHUD::StaticClass();
}

namespace Relay
{
FVector RotaryAim(FVector Aim,uint8 Step)
{
    // A centered first round followed by a small deterministic rotary pattern.
    if(!Step) return Aim;
    const double Phase=(Step-1)*UE_TWO_PI/8.;
    const FVector Side=Aim.Rotation().RotateVector(FVector::RightVector);
    const FVector Up=FVector::CrossProduct(Aim,Side);
    return (Aim+.008*(Side*FMath::Cos(Phase)+Up*FMath::Sin(Phase))).GetSafeNormal();
}
}

bool ARelayMode::DamageModeActor(AArenaRunner* Attacker,AActor* Target,int32 Damage,const FHitResult& Hit,bool bBurst)
{
    if(auto* Build=Cast<ARelayBuildable>(Target)){
        Build->ApplyDamage(Damage,Attacker);
        return true;
    }
    return false;
}

void ARelayMode::DamageModeActorsInRadius(FVector Center,double Radius,int32 MaxDmg,ACharacter* InstigatorChar)
{
    if(!GetWorld() || Radius<=0. || MaxDmg<=0) return;
    for(TActorIterator<ARelayBuildable> It(GetWorld());It;++It){
        ARelayBuildable* Build=*It;
        if(!IsValid(Build) || Build->Health<=0) continue;
        const double Dist=FVector::Dist(Build->GetActorLocation()+FVector(0,0,50.),Center);
        if(Dist>=Radius) continue;
        const int32 Scaled=FMath::Max(1,FMath::RoundToInt(double(MaxDmg)*(1.-Dist/Radius)));
        Build->ApplyDamage(Scaled,InstigatorChar);
    }
}

bool ARelayMode::PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim)
{
    auto* RelayPlayer=Cast<ARelayRunner>(Player);
    if(!RelayPlayer) return false;
    const uint8 RoleId=RelayPlayer->RelayRole;
    // Attacking breaks Spy disguise and feign death immediately.
    if(RelayPlayer->DisguiseTeam>=0 || RelayPlayer->bFeigning){
        RelayPlayer->DisguiseTeam=-1;
        RelayPlayer->DisguiseRole=255;
        RelayPlayer->bFeigning=false;
        RelayPlayer->ForceNetUpdate();
    }
    const uint8 SubSlot=RelayPlayer->HasSecondaryWeapon()?(RelayPlayer->RelayWeaponSlot&1):0;
    // Shared backup Shotgun sidearm (SM_Tide) for Courier, Warden, Mender, Anchor, Weaver.
    if(SubSlot==1 && RoleId<=Relay::Weaver && RoleId!=Relay::Kite){
        const int32 ActiveKit=ArenaCatalog::Kit(Player);
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Player->Scorecard())
            Pool->PresentAction(Start,Player->Scorecard()->GetPlayerId(),uint8(ActiveKit),false);
        const FVector Right=Aim.Rotation().RotateVector(FVector::RightVector);
        const FVector Up=FVector::CrossProduct(Right,Aim).GetSafeNormal();
        for(int32 P=0;P<6;++P){
            const double Ang=UE_TWO_PI*P/6.;
            const FVector Dir=(P==0?Aim:(Aim+(Right*FMath::Cos(Ang)+Up*FMath::Sin(Ang))*0.045)).GetSafeNormal();
            FHitResult PelletHit;
            bool bGlass=false;
            {
                FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Player,Players);
                bGlass=TraceArenaPulse(Start,Start+Dir*2200.,Player,PelletHit);
            }
            if(bGlass) BreakWindow();
            ResolveCore(Player,false,Start,PelletHit.bBlockingHit?Dir:Dir*(2200./4000.),PelletHit,9,P==0,uint8(ActiveKit),false,true,false);
        }
        return true;
    }
    // Demoman (Warden) RMB launches remote-detonated sticky Detpipe traps (press Z to detonate!).
    if(RoleId==Relay::Warden && SubSlot==0 && Alternate){
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Player->Scorecard())
            Pool->PresentAction(Start,Player->Scorecard()->GetPlayerId(),RoleId,true);
        ARelayDetpipe::Launch(GetWorld(),RelayPlayer,Start,Aim);
        RelayPlayer->Feedback(5);
        return true;
    }
    if(RoleId<=Relay::Anchor) return LaunchRelayProjectile(Player,RoleId,Alternate,Start,Aim);
    if(RoleId==Relay::Pyro && SubSlot==1) return LaunchRelayProjectile(Player,Relay::Pyro,Alternate,Start,Aim);
    if(RoleId!=Relay::Kite && RoleId!=Relay::Weaver && RoleId!=Relay::Pyro && RoleId!=Relay::Spy && RoleId!=Relay::Engineer) return false;
    const int32 ActiveKit=ArenaCatalog::Kit(Player);
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Player->Scorecard())
        Pool->PresentAction(Start,Player->Scorecard()->GetPlayerId(),uint8(ActiveKit),Alternate);
    if(RoleId==Relay::Weaver && !Alternate){
        Aim=Relay::RotaryAim(Aim,RelayPlayer->RotaryStep);
        RelayPlayer->RotaryStep=RelayPlayer->RotaryStep%8+1;
    }
    const auto& Row=ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player));
    if(RoleId==Relay::Pyro && !Alternate){
        EmitFlame(*RelayPlayer,Start,Aim,Row.Primary,Row.BotRange);
        return true;
    }
    FHitResult Hit;
    bool bBrokeGlass=false;
    {
        FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Player,Players);
        bBrokeGlass=TraceArenaPulse(Start,Start+Aim*Row.BotRange,Player,Hit);
    }
    if(bBrokeGlass) BreakWindow();
    if(RoleId==Relay::Engineer && SubSlot==1){
        // Wrench: repairs/upgrades friendly Engineer buildables, repairs friendly Barrier, or hits enemies.
        if(auto* Build=Cast<ARelayBuildable>(Hit.GetActor()); Build && RelayPlayer->Scorecard() && Build->Team==RelayPlayer->Scorecard()->Team){
            if(Build->ApplyWrench(RelayPlayer)) RelayPlayer->Feedback(1);
            return true;
        }
        if(auto* Ally=Cast<ARelayRunner>(Hit.GetActor()); Ally && Ally!=RelayPlayer && Ally->Scorecard() &&
           RelayPlayer->Scorecard() && Ally->Scorecard()->Team==RelayPlayer->Scorecard()->Team && Ally->Health>0){
            Ally->Barrier=uint8(FMath::Min(25,int32(Ally->Barrier)+15));
            Ally->BarrierUntil=FMath::Max(Ally->BarrierUntil,Match->Elapsed+6.f);
            Ally->ForceNetUpdate();
            return true;
        }
    }
    // Spy Tranquilizer dart slows enemy movement for 5 seconds!
    if(RoleId==Relay::Spy && SubSlot==0){
        if(auto* Enemy=Cast<ARelayRunner>(Hit.GetActor()); Enemy && Enemy!=RelayPlayer && Enemy->Scorecard() &&
           RelayPlayer->Scorecard() && Enemy->Scorecard()->Team!=RelayPlayer->Scorecard()->Team && Enemy->Health>0){
            Enemy->SlowUntil=float(Match->GetServerWorldTimeSeconds())+5.f;
            Enemy->ForceNetUpdate();
        }
    }
    if(RoleId==Relay::Pyro && SubSlot==0 && Alternate){
        // Airblast pushback on nearby enemies.
        if(auto* Enemy=Cast<ARelayRunner>(Hit.GetActor()); Enemy && Enemy!=RelayPlayer && Enemy->Scorecard() &&
           RelayPlayer->Scorecard() && Enemy->Scorecard()->Team!=RelayPlayer->Scorecard()->Team && Enemy->Health>0){
            Enemy->LaunchCharacter(Aim*620.+FVector(0,0,220.),false,true);
        }
    }
    bool bBackstab=false;
    if(RoleId==Relay::Spy && SubSlot==1){
        if(auto* Enemy=Cast<ARelayRunner>(Hit.GetActor()); Enemy && Enemy!=RelayPlayer){
            bBackstab=FVector::DotProduct(Aim.GetSafeNormal2D(),Enemy->GetActorForwardVector().GetSafeNormal2D())>0.35;
        }
    }
    const bool Head=RoleId==Relay::Kite && !Alternate && FArenaLagComp::IsHeadHit(Hit);
    const int32 BaseDmg=(RoleId==Relay::Spy && SubSlot==1 && bBackstab)?115:(Alternate?Row.Secondary:Head?Relay::KiteHeadDamage:Row.Primary);
    // Alternate hits take the ordinary class counter path in ResolveCore for base 6 roles.
    const bool UseCounter=Alternate && RoleId<=Relay::Weaver;
    const FVector DisplayAim=Hit.bBlockingHit?Aim:Aim*(Row.BotRange/4000.);
    ResolveCore(Player,Alternate,Start,DisplayAim,Hit,UseCounter?0:BaseDmg,
        true,uint8(ActiveKit),false,RoleId!=Relay::Pyro,true,RoleId==Relay::Kite?EArenaFatalSource::Precision:EArenaFatalSource::Ordinary);
    return true;
}

bool ARelayRunner::SampleKiteCharge(bool Held)
{
    bSawKiteInput=true;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Held!=LocalKiteCharge.Active()){
        LocalKiteCharge.Set(Held,Now);
        ServerSetKiteCharge(Held);
    }
    return !Held || LocalKiteCharge.Ready(Now,UArenaGear::Delay(this,false));
}

void ARelayRunner::ServerSetKiteCharge_Implementation(bool Held)
{
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    const bool Valid=Held && RelayRole==Relay::Kite && Health>0 && !Frozen && State &&
        !State->bLobbyOpen && State->Winner<0 && State->Warmup<=0;
    ServerKiteCharge.Set(Valid,GetWorld()->GetTimeSeconds());
    if(!Valid) bKitePending=false;
}

bool ARelayRunner::AcceptKiteShot(float Now,bool Alternate)
{
    bKitePending=false;
    if(Alternate){
        ServerKiteCharge.Set(false,Now);
        return true;
    }
    if(CanFireKite(Now)) return true;
    // The charge RPC and the first shot can experience different delays.
    // Buffer at most one early request, never fire on a charge RPC alone.
    bKitePending=ServerKiteCharge.Active();
    return false;
}

bool ARelayRunner::CanFireKite(float Now) const
{
    // Bots submit individual firing decisions, never a held input stream.
    // Their rate is still limited by ServerPulse's normal deadline.
    if(Scorecard() && Scorecard()->IsABot()) return true;
    return ServerKiteCharge.Ready(Now+ArenaCadence::ServerTolerance,UArenaGear::Delay(this,false));
}

void ARelayMode::ConfigureMatch()
{
    Super::ConfigureMatch();
    bFullCrew=GetNetMode()==NM_Standalone && Match->bFromLobby && !Match->FreeRun &&
        UGameplayStatics::GetIntOption(OptionsString,TEXT("RelayCrew"),0)==1;
}

bool ARelayMode::UseAlternateStart(AArenaRunner* P,FVector& Location) const
{
    if(!bFullCrew || !Fortress || !P->Scorecard()) return false;
    const int32 Team=P->Scorecard()->Team;
    if(!FMath::IsWithinInclusive(Team,0,1)) return false;
    const auto& Starts=Fortress->Spawns[Team];
    if(Starts.IsEmpty()) return false;
    const int32 Seat=P->Slot/2;
    Location=Starts[Seat%Starts.Num()];
    // Stagger additional players toward the open route from each start.
    if(Seat>=Starts.Num()) Location.X+=FMath::Sign(-Location.X)*92.*(Seat/Starts.Num());
    return true;
}

void ARelayRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayRunner,RelayRole);
    DOREPLIFETIME(ARelayRunner,RelayWeaponSlot);
    DOREPLIFETIME(ARelayRunner,HasteUntil);
    DOREPLIFETIME(ARelayRunner,BarrierUntil);
    DOREPLIFETIME(ARelayRunner,Barrier);
    DOREPLIFETIME(ARelayRunner,BurningUntil);
    DOREPLIFETIME(ARelayRunner,Metal);
    DOREPLIFETIME(ARelayRunner,DisguiseTeam);
    DOREPLIFETIME(ARelayRunner,DisguiseRole);
    DOREPLIFETIME(ARelayRunner,bFeigning);
    DOREPLIFETIME(ARelayRunner,SlowUntil);
    DOREPLIFETIME(ARelayRunner,InfectedUntil);
    DOREPLIFETIME(ARelayRunner,ConcussedUntil);
    DOREPLIFETIME(ARelayRunner,PrimeStartedAt);
    DOREPLIFETIME(ARelayRunner,GrenadeStock);
    DOREPLIFETIME_CONDITION(ARelayRunner,ReadyAt,COND_OwnerOnly);
}

void ARelayRunner::ServerBuild_Implementation(uint8 BuildKind)
{
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!HasAuthority() || !State || State->bLobbyOpen || State->Winner>=0 || Health<=0 || Frozen ||
       RelayRole!=Relay::Engineer || BuildKind>uint8(ERelayBuildKind::TeleExit)) return;
    const FRotator YawRot(0.f,GetControlRotation().Yaw,0.f);
    const FVector PlaceAt=GetActorLocation()+YawRot.Vector()*115.;
    if(ARelayBuildable::Deploy(GetWorld(),this,static_cast<ERelayBuildKind>(BuildKind),PlaceAt,YawRot.Yaw))
        Feedback(12);
    else Feedback(8);
}

void ARelayRunner::ServerDetonatePipes_Implementation()
{
    if(!HasAuthority() || Health<=0 || RelayRole!=Relay::Warden) return;
    if(ARelayDetpipe::DetonateAllFor(GetWorld(),this)>0) Feedback(5);
}

void ARelayRunner::ServerToggleDisguise_Implementation()
{
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!HasAuthority() || !State || State->bLobbyOpen || State->Winner>=0 || Health<=0 ||
       RelayRole!=Relay::Spy || !Scorecard()) return;
    const int32 MyTeam=Scorecard()->Team;
    if(MyTeam!=0 && MyTeam!=1) return;
    // Cannot disguise while carrying enemy flag.
    if(State->Flags.Num()==2 && State->Flags[1-MyTeam].Carrier==Scorecard()->GetPlayerId()) return;
    if(DisguiseTeam>=0){
        DisguiseTeam=-1;
        DisguiseRole=255;
    }else{
        DisguiseTeam=1-MyTeam;
        DisguiseRole=uint8(Relay::Anchor);
    }
    ForceNetUpdate();
}

void ARelayRunner::ServerToggleFeign_Implementation()
{
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!HasAuthority() || !State || State->bLobbyOpen || State->Winner>=0 || Health<=0 || RelayRole!=Relay::Spy) return;
    bFeigning=!bFeigning;
    if(bFeigning) GetCharacterMovement()->StopMovementImmediately();
    ForceNetUpdate();
}

void ARelayRunner::ServerPrimeGrenade_Implementation(bool bStart)
{
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!HasAuthority() || !State || State->bLobbyOpen || State->Winner>=0 || State->Warmup>0 || Health<=0 || Frozen) return;
    const float Now=float(State->GetServerWorldTimeSeconds());
    if(bStart){
        if(PrimeStartedAt>=0.f || GrenadeStock==0) return;
        PrimeStartedAt=Now;
        ForceNetUpdate();
    }else if(PrimeStartedAt>=0.f){
        const float Held=FMath::Max(0.f,Now-PrimeStartedAt);
        const float Remaining=FMath::Max(0.f,4.0f-Held);
        PrimeStartedAt=-1.f;
        if(GrenadeStock>0) --GrenadeStock;
        const FVector Start=GetActorLocation()+FVector(0,0,58);
        const FVector Dir=GetControlRotation().Vector();
        ARelayGrenade::Launch(GetWorld(),this,ARelayGrenade::KindForRole(RelayRole),Start,Dir,Remaining,false);
        ForceNetUpdate();
    }
}

void ARelayRunner::SelectRole_Implementation(uint8 Choice)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>();
    if(Choice==RelayRole || !Mode || !Mode->Fortress || !Scorecard() || !Mode->Match ||
       Mode->Match->Winner>=0 || !Mode->Players.Contains(this)) return;
    if(Choice>=Relay::Count){
        if(!Scorecard()->IsABot()) RoleDenied(Relay::InvalidRole);
        return;
    }
    const int Side=Scorecard()->Team;
    if(Side<0 || Side>1 || Mode->Match->Flags.Num()!=2) return;
    if(Health==100 && !Frozen && Mode->Match->Flags[1-Side].Carrier!=Scorecard()->GetPlayerId()){
        for(const FVector& Start:Mode->Fortress->Spawns[Side]){
            if(FVector::DistSquared(GetActorLocation(),Start)>180.*180.) continue;
            Mode->ResetModeEffects(this,false);
            RelayRole=Choice;
            RelayWeaponSlot=0;
            Mode->Record(TEXT("relay.role"),this,RelayRole);
            ForceNetUpdate();
            return;
        }
    }
    if(!Scorecard()->IsABot()){
        const bool Carrying=Mode->Match->Flags[1-Side].Carrier==Scorecard()->GetPlayerId();
        RoleDenied(Carrying?Relay::CarryingFlag:Health!=100?Relay::NeedFullHealth:Relay::ReturnToSpawn);
    }
}

void ARelayRunner::ServerSelectWeaponSlot_Implementation(uint8 WeaponSlot)
{
    const uint8 Next=HasSecondaryWeapon()?(WeaponSlot&1):0;
    if(RelayWeaponSlot==Next) return;
    RelayWeaponSlot=Next;
    ForceNetUpdate();
}

void ARelayRunner::Tick(float Dt)
{
    const bool WasChoosing=bRoleMenu;
    bSawKiteInput=false;
    Super::Tick(Dt);
    // Menus, death and travel can bypass the normal input sampling path.
    if(!bSawKiteInput && LocalKiteCharge.Active()) SampleKiteCharge(false);
    if(HasAuthority() && bKitePending && CanFireKite(GetWorld()->GetTimeSeconds())){
        bKitePending=false;
        if(RelayRole==Relay::Kite && !Frozen && GetController()) ServerPulse(false);
    }
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    // Server auto-detonate primed class grenade at 4.0s (enables authentic handheld Conc-Jumping!).
    if(HasAuthority() && PrimeStartedAt>=0.f && State && Health>0){
        const float Now=float(State->GetServerWorldTimeSeconds());
        if(Now-PrimeStartedAt>=4.0f){
            PrimeStartedAt=-1.f;
            if(GrenadeStock>0) --GrenadeStock;
            const int32 MyTeam=Scorecard()?Scorecard()->Team:0;
            ARelayGrenade::DetonateEffect(GetWorld(),this,MyTeam,ARelayGrenade::KindForRole(RelayRole),GetActorLocation(),false);
            ForceNetUpdate();
        }
    }
    // Visual Spy Disguise outfit swap & Feign Death collapse on remote clients.
    if(GetNetMode()!=NM_DedicatedServer && !IsLocallyControlled() && Scorecard() && GetMesh()){
        const int32 ShownTeam=DisguiseTeam>=0?DisguiseTeam:Scorecard()->Team;
        if(VisualDisguiseTeam!=ShownTeam){
            VisualDisguiseTeam=ShownTeam;
            ArenaOpponent::Dress(GetMesh(),DressedStyle>=0?DressedStyle:Scorecard()->GetPlayerId(),ShownTeam);
        }
        if(bVisualFeigning!=bFeigning){
            bVisualFeigning=bFeigning;
            GetMesh()->SetRelativeLocationAndRotation(bFeigning?FVector(0,0,-80):FVector(0,0,-88),
                bFeigning?FRotator(86.f,-90.f,0.f):FRotator(0.f,-90.f,0.f));
        }
    }
    RelayInsignia::Update(*this);
    auto* PC=Cast<APlayerController>(GetController());
    RelayWard::Update(*this,State,Dt);
    UpdateFlame(State,Dt);
#if WITH_EDITOR
    if(State && Scorecard() && State->bFromLobby && State->Elapsed>.3f && State->Winner<0 &&
       GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("RelayObserve"))){
        const bool Show=Scorecard()->IsABot() && Health>0;
        const int32 Sample=(int32(Show)<<4)|(int32(Health>0)<<3)|int32(RelayRole);
        if(Sample!=ReviewState){
            if(!RelayInsignia::Verify(*this,Show)){
                UE_LOG(LogTemp,Error,TEXT("RELAY dress failure id=%d role=%d show=%d"),Scorecard()->GetPlayerId(),int(RelayRole),int(Show));
            }else{
                UE_LOG(LogTemp,Display,TEXT("RELAY dress id=%d role=%d show=%d alive=%d"),Scorecard()->GetPlayerId(),int(RelayRole),int(Show),int(Health>0));
            }
            ReviewState=Sample;
        }
    }
#endif
#if WITH_EDITOR
    if(PC && PC->IsLocalController() && State && FParse::Param(FCommandLine::Get(),TEXT("RelayMenuProof")))
        CheckRelayMenu(PC,*State);
#endif
    if(WasChoosing || bRoleMenu || bRoleRelease){
        NextPulse=FMath::Max(0.f,NextPulse-Dt);
        return;
    }
    if(!PC || !PC->IsLocalController() || bMenu || !State || State->bLobbyOpen || State->Winner>=0 ||
       bFrontTravel || Health<=0 || PC->IsInputKeyDown(Bindings.Key(EKeys::Tab))) return;
    if(PC->WasInputKeyJustPressed(Bindings.Key(EKeys::E)) && SupportReady()) ServerSupport();
    if(HasSecondaryWeapon() && (PC->WasInputKeyJustPressed(Bindings.Key(EKeys::Q)) ||
       PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) || PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))){
        ServerSelectWeaponSlot(1-RelayWeaponSlot);
    }
    // 4-second primeable class grenade (hold G to cook fuse, release to throw — hold 4s for handheld Conc-Jump!).
    const bool bHoldGrenade=PC->IsInputKeyDown(EKeys::G);
    if(bHoldGrenade && !bLocalPriming && GrenadeStock>0){
        bLocalPriming=true;
        ServerPrimeGrenade(true);
    }else if(!bHoldGrenade && bLocalPriming){
        bLocalPriming=false;
        ServerPrimeGrenade(false);
    }
    // Class signature hotkeys: Engineer buildables (Z/X/V/N), Spy disguise/feign (Z/X), Demoman Detpipes (Z).
    if(RelayRole==Relay::Engineer){
        if(PC->WasInputKeyJustPressed(EKeys::Z)) ServerBuild(uint8(ERelayBuildKind::Sentry));
        else if(PC->WasInputKeyJustPressed(EKeys::X)) ServerBuild(uint8(ERelayBuildKind::Dispenser));
        else if(PC->WasInputKeyJustPressed(EKeys::V)) ServerBuild(uint8(ERelayBuildKind::TeleEntrance));
        else if(PC->WasInputKeyJustPressed(EKeys::N)) ServerBuild(uint8(ERelayBuildKind::TeleExit));
    }else if(RelayRole==Relay::Spy){
        if(PC->WasInputKeyJustPressed(EKeys::Z)) ServerToggleDisguise();
        else if(PC->WasInputKeyJustPressed(EKeys::X)) ServerToggleFeign();
    }else if(RelayRole==Relay::Warden){
        if(PC->WasInputKeyJustPressed(EKeys::Z)) ServerDetonatePipes();
    }
    // Concussion view disorientation sway
    if(ConcussedUntil>float(State->GetServerWorldTimeSeconds())){
        const float T=float(State->GetServerWorldTimeSeconds());
        FRotator R=PC->GetControlRotation();
        R.Yaw+=FMath::Sin(T*5.5f)*22.f*Dt;
        R.Pitch=FMath::Clamp(R.Pitch+FMath::Cos(T*4.2f)*14.f*Dt,-87.,87.);
        PC->SetControlRotation(R);
    }
    for(uint8 I=0;I<Relay::Count;++I)
        if(PC->WasInputKeyJustPressed(Bindings.Key(RelayMenu::Key(I)))){SelectRole(I);break;}
}

void ARelayMode::TickInfection(ARelayRunner& Target,double Now)
{
    if(Target.Health<=0 || Target.InfectedUntil<=Now){
        if(Target.InfectedUntil>0.f){ Target.InfectedUntil=0.f; Target.ForceNetUpdate(); }
        return;
    }
    if(Now<Target.NextInfectTick) return;
    Target.NextInfectTick=Now+1.0;
    HurtPlayer(&Target,6,Target.Infector.Get(),nullptr,false,false,true);
    // Contagion: spreads to enemy teammates standing within 140 cm!
    if(Target.Scorecard()){
        const int32 VictimTeam=Target.Scorecard()->Team;
        for(auto& Other:Players){
            auto* Mate=Cast<ARelayRunner>(Other.Get());
            if(!Mate || Mate==&Target || Mate->Health<=0 || !Mate->Scorecard() || Mate->Scorecard()->Team!=VictimTeam) continue;
            if(Mate->InfectedUntil<=Now && FVector::DistSquared(Target.GetActorLocation(),Mate->GetActorLocation())<=140.*140.){
                Mate->InfectedUntil=float(Now)+8.f;
                Mate->Infector=Target.Infector;
                Mate->NextInfectTick=Now+1.0;
                Mate->ForceNetUpdate();
            }
        }
    }
}

void ARelayMode::AdvanceMode(float Dt)
{
#if WITH_EDITOR
    RelayFilm::Tick(*this,Dt);
#endif
    if(!Fortress || Match->Winner>=0) return;
    const double ServerNow=Match->GetServerWorldTimeSeconds();
    for(auto& P:Players){
        if(auto* R=Cast<ARelayRunner>(P.Get())){
            if(R->BurningUntil>0) TickBurn(*R,ServerNow);
            if(R->InfectedUntil>0) TickInfection(*R,ServerNow);
            if(R->Barrier && R->BarrierUntil<=Match->Elapsed){
                R->Barrier=0;
                R->BarrierUntil=0;
                R->ForceNetUpdate();
            }
        }
    }
    // Attack / Defend sequential Control Points progression (e.g. Dustbowl AD).
    if(Match->AttackDefendGame() && !Match->ControlPoints.IsEmpty()){
        int32 NextStage=INDEX_NONE;
        for(int32 I=0;I<Match->ControlPoints.Num();++I){
            if(Match->ControlPoints[I].OwnerTeam!=0){ NextStage=I; break; }
        }
        if(NextStage!=INDEX_NONE){
            auto& CP=Match->ControlPoints[NextStage];
            int32 RedOn=0, BlueOn=0;
            for(AArenaRunner* P:Players){
                if(!IsValid(P) || P->Health<=0 || !P->Scorecard()) continue;
                if(FVector::DistSquared2D(P->GetActorLocation(),CP.Position)<=FMath::Square(double(FMath::Max(160.f,CP.Radius)))){
                    if(P->Scorecard()->Team==0) ++RedOn;
                    else if(P->Scorecard()->Team==1) ++BlueOn;
                }
            }
            if(RedOn>0 && BlueOn==0){
                CP.CapturingTeam=0;
                CP.CaptureProgress=FMath::Min(1.f,CP.CaptureProgress+Dt*0.34f*float(RedOn));
                if(CP.CaptureProgress>=1.f){
                    CP.OwnerTeam=0;
                    CP.CaptureProgress=1.f;
                    Match->TeamScores.X=NextStage+1;
                    Match->Notice=FString::Printf(TEXT("ATTACKERS CAPTURED %s"),*CP.Label.ToString());
                    Match->OnControlPoints();
                    Match->ForceNetUpdate();
                    if(NextStage+1>=Match->ControlPoints.Num()){
                        Match->Winner=0;
                        Match->Notice=TEXT("ATTACKERS CAPTURED ALL STAGES");
                        Match->ForceNetUpdate();
                    }
                }
            }
        }
    }
    if(Match->Flags.Num()!=2) return;
    if((Recovery+=Dt)<1.f) return;
    Recovery=FMath::Fmod(Recovery,1.f);
    // Refill Engineer metal (+12/s near spawn) & Warden base defense heal pulse.
    for(auto& P:Players){
        auto* Eng=Cast<ARelayRunner>(P.Get());
        if(!Eng || Eng->RelayRole!=Relay::Engineer || Eng->Health<=0 || Eng->Metal>=200 || !Eng->Scorecard()) continue;
        const int32 Side=Eng->Scorecard()->Team;
        if(Side>=0 && Side<2 && FVector::DistSquared(Eng->GetActorLocation(),HomeFlags[Side])<700.*700.){
            Eng->Metal=FMath::Min(200,Eng->Metal+12);
            Eng->ForceNetUpdate();
        }
    }
    // A single pulse per defended base, even with multiple wardens.
    bool Active[2]={};
    for(auto& P:Players){
        auto* Defender=Cast<ARelayRunner>(P.Get());
        if(!Defender || Defender->RelayRole!=Relay::Warden || Defender->Health<=0 || !P->Scorecard()) continue;
        const int Side=P->Scorecard()->Team;
        if(Side>=0 && Side<2 && FVector::DistSquared(P->GetActorLocation(),HomeFlags[Side])<600.*600.) Active[Side]=true;
    }
    for(auto& P:Players){
        if(!P->Scorecard() || P->Health<=0 || P->Health>=100) continue;
        const int Side=P->Scorecard()->Team;
        if(Side>=0 && Side<2 && Active[Side] && FVector::DistSquared(P->GetActorLocation(),HomeFlags[Side])<600.*600.)
            P->Health=FMath::Min(P->Health+5,100);
    }
}

bool ARelayMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    auto* W=Cast<ARelayRunner>(A);
    auto* C=Cast<ARelayRunner>(B);
    if(!Fortress || !W || !C || !W->Scorecard() || !C->Scorecard()) return false;
    ResetRunner(W);
    ResetRunner(C);
    W->SelectRole(true);
    C->SelectRole(false);
    UE_LOG(LogTemp,Display,TEXT("RELAY spawn roles=%d,%d at=%s"),W->RelayRole,C->RelayRole,*W->GetActorLocation().ToString());
    if(!W->RelayRole || C->RelayRole || W->MovementScale()>=C->MovementScale()) return false;
    W->SetActorLocation(HomeFlags[0]+FVector(0,0,90));
    C->SetActorLocation(HomeFlags[0]+FVector(150,0,90));
    W->SelectRole(false);
    W->Health=C->Health=93;
    AdvanceMode(1.f);
    UE_LOG(LogTemp,Display,TEXT("RELAY hostile pulse=%d,%d"),W->Health,C->Health);
    if(!W->RelayRole || W->Health!=98 || C->Health!=93) return false;
    C->Scorecard()->Team=0;
    AdvanceMode(1.f);
    UE_LOG(LogTemp,Display,TEXT("RELAY friendly pulse=%d,%d"),W->Health,C->Health);
    if(W->Health!=100 || C->Health!=98) return false;
    // Same-side support reaches both runners, never damages a teammate,
    // and cannot refill an already spent barrier on a repeated request.
    W->ServerSupport();
    C->ServerSupport();
    if(W->Barrier!=25 || C->Barrier!=25 || W->HasteUntil<=Match->Elapsed || C->HasteUntil<=Match->Elapsed ||
       W->MovementScale()<1.f || C->MovementScale()<1.3f || W->SupportReady() || C->SupportReady()) return false;
    HurtPlayer(C,10,W);
    if(C->Barrier!=25 || C->Health!=98) return false;
    C->Scorecard()->Team=1;
    HurtPlayer(C,10,W);
    W->ServerSupport();
    if(C->Barrier!=15 || C->Health!=98 || W->Barrier!=25) return false;
    HurtPlayer(C,20,W);
    if(C->Barrier || C->Health!=93 || C->BarrierUntil!=0) return false;
    W->Grace=C->Grace=0;
    const float Original=C->ReadyAt;
    AlternateContact(W,C);
    AlternateContact(C,W);
    if(C->HasteUntil!=0 || C->ReadyAt!=Original-2.f || PlayerContact(W,true)!=95 ||
       PlayerContact(C,true)!=30 || PlayerContact(W,false)!=85 || PlayerContact(C,false)!=18) return false;
    // Recast with an enemy inside the radius. The first barrier has expired.
    W->BarrierUntil=Match->Elapsed;
    W->ReadyAt=0;
    if(FilterDamage(W,30)!=30) return false;
    W->ServerSupport();
    if(C->Barrier || W->Barrier!=25) return false;
    HurtPlayer(W,125,C);
    if(W->Health || W->Barrier || W->HasteUntil || W->SupportReady()) return false;
    ResetRunner(W);
    ResetRunner(C);
    W->SelectRole(false);
    C->SelectRole(true);
    if(W->RelayRole || !C->RelayRole || W->SupportReady() || C->SupportReady() ||
       W->Barrier || C->Barrier || W->HasteUntil || C->HasteUntil) return false;
    W->ServerSupport();
    if(W->HasteUntil || C->HasteUntil) return false;
    {
        // The role gate only reads the carrier. Restore the fixture state
        // without publishing a flag return for a pickup that never occurred.
        TGuardValue<int32> TestCarrier(Match->Flags[1].Carrier,W->Scorecard()->GetPlayerId());
        W->SelectRole(true);
        if(W->RelayRole) return false;
    }
    W->SelectRole(true);
    C->SelectRole(false);
    if(!W->RelayRole || C->RelayRole) return false;
    UE_LOG(LogTemp,Display,TEXT("RELAY support verified both sides, cooldown, expiry, counters, friendly, carrier, death"));
    ResetRunner(W);
    ResetRunner(C);
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RelayCrew")) && !CheckCrew(W,C)) return false;
#endif
    UE_LOG(LogTemp,Display,TEXT("RELAY roles verified"));
    return Super::CheckTeamRules(A,B);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Fortress.h"
#include "ArenaCatalog.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRelayWeaponsTest,
    "ModArena.Fortress.Weapons",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRelayWeaponsTest::RunTest(const FString&)
{
    const auto Items=ArenaCatalog::Rows(TEXT("relay"));
    if(!TestEqual(TEXT("class count"),Items.Num(),int32(Relay::Count))) return false;
    constexpr int32 Primary[]={18,85,22,95,62,16,14,26,32};
    constexpr int32 Delay[]={95,680,115,780,480,75,85,340,290};
    constexpr int32 Splash[]={0,80,0,85,0,0,65,0,0};
    static_assert(UE_ARRAY_COUNT(Primary)==Relay::Count);
    static_assert(UE_ARRAY_COUNT(Delay)==Relay::Count);
    static_assert(UE_ARRAY_COUNT(Splash)==Relay::Count);
    for(uint8 Role=0;Role<Relay::Count;++Role){
        const auto& Item=Items[Role];
        TestEqual(FString::Printf(TEXT("%s primary"),Item.Label),int32(Item.Primary),Primary[Role]);
        TestEqual(FString::Printf(TEXT("%s cadence"),Item.Label),int32(Item.DelayMS),Delay[Role]);
        TestEqual(FString::Printf(TEXT("%s splash"),Item.Label),Relay::SplashDamage(Role),Splash[Role]);
    }
    TestEqual(TEXT("Kite range"),int32(Items[Relay::Kite].BotRange),8000);
    TestEqual(TEXT("Weaver range"),int32(Items[Relay::Weaver].BotRange),4500);
    Relay::FKiteCharge Charge;
    Charge.Set(true,0.);
    Charge.Set(true,.3);
    TestFalse(TEXT("tap never fires early"),Charge.Ready(.479,.48f));
    TestTrue(TEXT("holding reaches the charged shot"),Charge.Ready(.48,.48f));
    Charge.Set(false,.5);
    TestFalse(TEXT("release cancels charge"),Charge.Ready(4.,.48f));
    Charge.Set(true,4.);
    TestFalse(TEXT("fresh press has no banked charge"),Charge.Ready(4.1,.48f));
    for(const FVector Aim:{FVector::ForwardVector,FVector::UpVector}){
        FVector Total=FVector::ZeroVector;
        for(uint8 Step=1;Step<=8;++Step){
            const FVector Round=Relay::RotaryAim(Aim,Step);
            const double Offset=(Round-Aim).Size();
            TestTrue(TEXT("slight rotary spread"),Offset>.0079 && Offset<.0081);
            Total+=Round;
        }
        TestTrue(TEXT("rotary cycle centered"),Total.GetSafeNormal().Equals(Aim,1.e-6));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaFortressRoutesAndClassesTest,
    "ModArena.Fortress.RoutesAndClasses",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaFortressRoutesAndClassesTest::RunTest(const FString&)
{
    // 1. FORT-6: Verify Sunlock (ctf_2fort) canyon routes, 4 starts/side, symmetric flags & crossing exits.
    FFortressMap Sunlock;
    TestTrue(TEXT("Sunlock.map.json loads cleanly"), FFortressMap::Load(TEXT("Sunlock"), Sunlock));
    TestEqual(TEXT("Sunlock Red has 4 spawns"), Sunlock.Spawns[0].Num(), 4);
    TestEqual(TEXT("Sunlock Blue has 4 spawns"), Sunlock.Spawns[1].Num(), 4);
    TestTrue(TEXT("Sunlock has multiple crossing routes"), Sunlock.Routes.Num() >= 2);
    TestTrue(TEXT("Sunlock flags are symmetric across X"),
        FMath::IsNearlyEqual(Sunlock.Flags[0].X, -Sunlock.Flags[1].X, 1.f));
    TestTrue(TEXT("Sunlock Red and Blue each have 4 spawn exits"),
        Sunlock.Exits[0].Num() == 4 && Sunlock.Exits[1].Num() == 4);

    // 2. FORT-7: Verify Cableworks (ctf_twinforts) 4 starts/side, 4+ lifts, ramp returns, elevated capture gallery!
    FFortressMap Cableworks;
    TestTrue(TEXT("Cableworks.map.json loads cleanly"), FFortressMap::Load(TEXT("Cableworks"), Cableworks));
    TestEqual(TEXT("Cableworks Red has 4 spawns"), Cableworks.Spawns[0].Num(), 4);
    TestEqual(TEXT("Cableworks Blue has 4 spawns"), Cableworks.Spawns[1].Num(), 4);
    TestTrue(TEXT("Cableworks has >= 4 lift pads"), Cableworks.Pads.Num() >= 4);
    TestTrue(TEXT("Cableworks has ramps and return routes on both sides"),
        Cableworks.Ramps.Num() >= 2 && !Cableworks.Returns[0].IsEmpty() && !Cableworks.Returns[1].IsEmpty());
    // Elevated gallery capture prevention: Capture zone Z is well above ground flag Z (> 200 cm)!
    TestTrue(TEXT("Cableworks Red capture gallery elevated above ground flag"),
        Cableworks.Captures[0].Z - Cableworks.Flags[0].Z >= 200.f);
    TestTrue(TEXT("Cableworks Blue capture gallery elevated above ground flag"),
        Cableworks.Captures[1].Z - Cableworks.Flags[1].Z >= 200.f);

    // 3. FORT-8: Verify all 9 Relay fortress classes have distinct combat damage, cadence, and pace.
    const auto RelayItems = ArenaCatalog::Rows(TEXT("relay"));
    TestEqual(TEXT("Relay catalog has all 9 distinct fortress classes"), RelayItems.Num(), int32(Relay::Count));
    TSet<int32> SeenPrimaries, SeenIntervals;
    for (int32 Role = 0; Role < RelayItems.Num(); ++Role)
    {
        const auto& Item = RelayItems[Role];
        TestTrue(FString::Printf(TEXT("Relay role %d has valid primary/secondary damage"), Role),
            Item.Primary > 0 && Item.Secondary > Item.Primary && Item.DelayMS > 0);
        SeenPrimaries.Add(Item.Primary);
        SeenIntervals.Add(Item.DelayMS);
    }
    TestEqual(TEXT("All 9 Relay classes have distinct primary damage values"), SeenPrimaries.Num(), int32(Relay::Count));
    TestEqual(TEXT("All 9 Relay classes have distinct firing intervals"), SeenIntervals.Num(), int32(Relay::Count));

    // Distinct class movement scales (Kite fastest, Anchor heaviest).
    ARelayRunner* Runner = NewObject<ARelayRunner>(GetTransientPackage());
    Runner->RelayRole = Relay::Kite;
    const float KiteSpeed = Runner->MovementScale();
    Runner->RelayRole = Relay::Courier;
    const float CourierSpeed = Runner->MovementScale();
    Runner->RelayRole = Relay::Anchor;
    const float AnchorSpeed = Runner->MovementScale();
    TestTrue(TEXT("Class mobility hierarchy: Kite > Courier > Anchor"),
        KiteSpeed > CourierSpeed && CourierSpeed > AnchorSpeed);

    return true;
}
#endif
