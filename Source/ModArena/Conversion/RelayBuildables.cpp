#include "RelayBuildables.h"
#include "RelayMode.h"
#include "../ArenaGear.h"
#include "../ArenaVFX.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "../CanalPlay.h"

namespace
{
struct FBuildableVFXTimer
{
    float Primary = 0.f;
    float Secondary = 0.f;
};

TMap<TWeakObjectPtr<ARelayBuildable>, FBuildableVFXTimer>& BuildableVFXTimers()
{
    static TMap<TWeakObjectPtr<ARelayBuildable>, FBuildableVFXTimer> Timers;
    for (auto It = Timers.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid()) It.RemoveCurrent();
    }
    return Timers;
}
}

ARelayBuildable::ARelayBuildable()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(30.f);

    HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
    HitBox->InitBoxExtent(FVector(36.f, 36.f, 44.f));
    HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    SetRootComponent(HitBox);
}

void ARelayBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayBuildable, Kind);
    DOREPLIFETIME(ARelayBuildable, Team);
    DOREPLIFETIME(ARelayBuildable, OwnerPlayerId);
    DOREPLIFETIME(ARelayBuildable, Level);
    DOREPLIFETIME(ARelayBuildable, Health);
    DOREPLIFETIME(ARelayBuildable, MaxHealth);
    DOREPLIFETIME(ARelayBuildable, UpgradeProgress);
    DOREPLIFETIME(ARelayBuildable, TurretYaw);
    DOREPLIFETIME(ARelayBuildable, TurretPitch);
    DOREPLIFETIME(ARelayBuildable, Ammo);
    DOREPLIFETIME(ARelayBuildable, Rockets);
    DOREPLIFETIME(ARelayBuildable, ReadyAt);
    DOREPLIFETIME(ARelayBuildable, FiringSerial);
    DOREPLIFETIME(ARelayBuildable, Partner);
    DOREPLIFETIME(ARelayBuildable, PadReadyAt);
}

int32 ARelayBuildable::MetalCost(ERelayBuildKind InKind)
{
    switch (InKind)
    {
    case ERelayBuildKind::Sentry:       return 130;
    case ERelayBuildKind::Dispenser:    return 100;
    case ERelayBuildKind::TeleEntrance: return 125;
    case ERelayBuildKind::TeleExit:     return 125;
    default:                            return 100;
    }
}

bool ARelayBuildable::Online(const AArenaState& State) const
{
    return Health>0 && State.GetServerWorldTimeSeconds()>=ReadyAt;
}

bool ARelayBuildable::Placement(UWorld* World,ARelayRunner* Engineer,ERelayBuildKind Type,
    FVector At,float Yaw,FVector& Floor,FString& Reason)
{
    Floor=At-FVector(0,0,88);
    auto Deny=[&](const TCHAR* Msg){ Reason=Msg; return false; };
    if(!World || !Engineer || !Engineer->Scorecard() || Type>ERelayBuildKind::TeleExit)
        return Deny(TEXT("UNAVAILABLE"));
    const auto* State=World->GetGameState<AArenaState>();
    if(!State || State->Warmup>0 || State->bLobbyOpen || State->Winner>=0 || Engineer->Frozen ||
       Engineer->Health<=0 || Engineer->RelayRole!=Relay::Engineer || Engineer->Scorecard()->Team<0 ||
       Engineer->Scorecard()->Team>1 || Engineer->Scorecard()->IsOnlyASpectator())
        return Deny(TEXT("UNAVAILABLE"));
    const bool Pad=Type>=ERelayBuildKind::TeleEntrance;
    const int32 Id=Engineer->Scorecard()->GetPlayerId();
    FCollisionQueryParams Q(SCENE_QUERY_STAT(WorkshopSite),false,Engineer);
    for(TActorIterator<ARelayBuildable> It(World);It;++It)
        if(It->OwnerPlayerId==Id && It->Kind==Type) Q.AddIgnoredActor(*It);
    const auto Facing=FRotator(0,Yaw,0).Quaternion();
    const double Half=Pad?40.:(Type==ERelayBuildKind::Sentry?49.:32.);
    auto Support=[&](FVector Center,FVector& Point){
        FHitResult Hit;
        if(!World->LineTraceSingleByChannel(Hit,Center+FVector(0,0,28),Center-FVector(0,0,158),ECC_Visibility,Q) ||
            !Hit.GetActor() || Hit.GetActor()->IsA<ACharacter>() || Hit.GetActor()->IsA<ARelayBuildable>() ||
            Hit.ImpactNormal.Z<.99 || Hit.bStartPenetrating) return false;
        Point=Hit.ImpactPoint;
        return true;
    };
    if(!Support(At,Floor) || (State->Layout==TEXT("2Fort") && Canal::Underwater(Floor+FVector(0,0,5))))
        return Deny(TEXT("NEEDS LEVEL DRY GROUND"));
    if(Engineer->Metal<MetalCost(Type)) return Deny(TEXT("NEED METAL"));
    for(double X:{-1.,1.}) for(double Y:{-1.,1.}){
        FVector Corner;
        const double Offset=Pad?28.:32.;
        if(!Support(At+Facing.RotateVector({X*Offset,Y*Offset,0}),Corner) ||
           FMath::Abs(Corner.Z-Floor.Z)>2) return Deny(TEXT("UNSUPPORTED EDGE"));
    }
    const double H=Pad?190.:Type==ERelayBuildKind::Sentry?112.:76.;
    if(World->LineTraceTestByChannel(Engineer->GetActorLocation(),Floor+FVector(0,0,45),ECC_Visibility,Q) ||
       World->OverlapBlockingTestByChannel(Floor+FVector(0,0,H*.5+3),Facing,ECC_Visibility,
           FCollisionShape::MakeBox(FVector(Half,Half,H*.5)),Q))
        return Deny(TEXT("BLOCKED"));
    for(TActorIterator<ARelayBuildable> It(World);It;++It){
        if(It->OwnerPlayerId==Id && It->Kind==Type) continue;
        const auto Delta=It->GetActorLocation()-Floor;
        if(FMath::Abs(Delta.Z)<120 && Delta.Size2D()<Half+50) return Deny(TEXT("TOO CLOSE"));
    }
    Reason=TEXT("RELEASE TO BUILD");
    return true;
}

ARelayBuildable* ARelayBuildable::Deploy(UWorld* World, ARelayRunner* Engineer, ERelayBuildKind InKind, const FVector& At, float Yaw)
{
    if(!World || World->GetNetMode()==NM_Client || !Engineer || !Engineer->HasAuthority()) return nullptr;
    FVector Ground;
    FString Reason;
    if(!Placement(World,Engineer,InKind,At,Yaw,Ground,Reason)) return nullptr;
    const int32 OwnerId=Engineer->Scorecard()->GetPlayerId();
    const bool Pad=InKind>=ERelayBuildKind::TeleEntrance;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Obj=World->SpawnActor<ARelayBuildable>(Ground+FVector(0,0,Pad?10.:44.),FRotator(0,Yaw,0),Params);
    if(!Obj) return nullptr;
    Obj->Kind=InKind;
    Obj->Team=Engineer->Scorecard()->Team;
    Obj->OwnerPlayerId=OwnerId;
    Obj->Builder=Engineer;
    Obj->TurretYaw=Yaw;
    Obj->ReadyAt=World->GetGameState<AArenaState>()->GetServerWorldTimeSeconds()+AssemblyTime;
    if(Pad) Obj->HitBox->SetBoxExtent(FVector(40,40,10));
    for(TActorIterator<ARelayBuildable> It(World);It;++It)
        if(*It!=Obj && It->OwnerPlayerId==OwnerId && It->Kind==InKind) It->Destroy();
    Engineer->Metal-=MetalCost(InKind);
    Engineer->ForceNetUpdate();
    Obj->ForceNetUpdate();
    return Obj;
}

bool ARelayBuildable::ApplyWrench(ARelayRunner* Engineer)
{
    if (!HasAuthority() || !Engineer || !Engineer->Scorecard() || Engineer->Scorecard()->Team != Team) return false;
    if(Engineer->RelayRole!=Relay::Engineer || Engineer->Health<=0 || Engineer->Frozen || Health<=0) return false;
    if(const auto* State=GetWorld()->GetGameState<AArenaState>(); State && !Online(*State)) return false;
    bool bChanged = false;
    if (Health < MaxHealth && Engineer->Metal >= 15)
    {
        Health = FMath::Min(MaxHealth, Health + 35);
        Engineer->Metal = FMath::Max(0, Engineer->Metal - 15);
        bChanged = true;
    }
    else if(Kind==ERelayBuildKind::Sentry && (Ammo<=25 || (Level==3 && Rockets<=4)) && NeedsAmmo() && Engineer->Metal>=10){
        Ammo=FMath::Min(Clip,Ammo+40);
        if(Level==3) Rockets=FMath::Min(Rack,Rockets+4);
        Engineer->Metal-=10;
        bChanged=true;
    }
    else if (Kind == ERelayBuildKind::Sentry && Level < 3 && Engineer->Metal >= 25)
    {
        const int32 Spend = FMath::Min(25, Engineer->Metal);
        Engineer->Metal -= Spend;
        UpgradeProgress += Spend;
        if (UpgradeProgress >= 200)
        {
            UpgradeProgress = 0;
            ++Level;
            MaxHealth = Level == 2 ? 180 : 216;
            Health = MaxHealth;
            Ammo=Clip;
            if(Level==3) Rockets=Rack;
            if (Engineer->IsPlayerControlled())
                Engineer->ClientMedal(FString::Printf(TEXT("SENTRY LEVEL %d"), int32(Level)),
                    Level == 2 ? TEXT("TWIN ROTARY BARRELS ONLINE") : TEXT("QUAD ROCKET PODS ONLINE"), 1);
        }
        bChanged = true;
    }
    if (bChanged)
    {
        Engineer->ForceNetUpdate();
        ForceNetUpdate();
    }
    return bChanged;
}

void ARelayBuildable::ApplyDamage(int32 Amount, ACharacter* InstigatorChar)
{
    if (!HasAuthority() || Amount <= 0 || Health <= 0) return;
    if (const auto* Runner = Cast<AArenaRunner>(InstigatorChar); Runner && Runner->Scorecard() && Runner->Scorecard()->Team == Team)
        return; // No friendly fire on team buildings.
    Health = FMath::Max(0, Health - Amount);
    if (Health <= 0)
    {
        Breakdown();
        if (auto* Shooter = Cast<AArenaRunner>(InstigatorChar); Shooter && Shooter->IsPlayerControlled())
            Shooter->ClientMedal(TEXT("BUILDING DESTROYED"), TEXT("ENGINEER STRUCTURE DOWN"), 0);
        Destroy();
        return;
    }
    ForceNetUpdate();
}

void ARelayBuildable::Breakdown_Implementation()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    if(auto* State=GetWorld()->GetGameState<AArenaState>())
        if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()){
            Pool->PlayExplosion(GetActorLocation(),.85f,ArenaTimbre::EBlast::Comet);
            Pool->EmitShockwave(GetActorLocation(),FLinearColor(1,.46f,.08f),180,.35f,false);
        }
}

void ARelayBuildable::TickSentry(float Dt, AArenaState* State)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>();
    if(!Mode || State->Warmup>0) return;
    ActionCooldown=FMath::Max(0.f,ActionCooldown-Dt);
    RocketCooldown=FMath::Max(0.f,RocketCooldown-Dt);
    const FVector Pivot=GetActorLocation()+FVector(0,0,29);
    AArenaRunner* Best=nullptr;
    double RangeSq=1800.*1800.;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(SentryLOS),false,this);
    for(AArenaRunner* P:Mode->Players){
        if(!IsValid(P) || P->Health<=0 || P->Frozen || P->ProtectedNow() || !P->Scorecard() ||
           P->Scorecard()->Team==Team || P->Scorecard()->IsOnlyASpectator() || P->InvisTime>0) continue;
        if(const auto* Spy=Cast<ARelayRunner>(P);Spy && (Spy->bFeigning || Spy->DisguiseTeam==Team)) continue;
        const FVector Offset=P->GetActorLocation()-Pivot;
        if(Offset.SizeSquared()>=RangeSq || FMath::Abs(Offset.Rotation().Pitch)>20.) continue;
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Pivot,P->GetActorLocation(),ECC_Visibility,Q) || Hit.GetActor()==P){
            Best=P;
            RangeSq=Offset.SizeSquared();
        }
    }
    if(!Best){
        TurretYaw=FRotator::NormalizeAxis(TurretYaw+45.f*Dt);
        TurretPitch=FMath::FInterpConstantTo(TurretPitch,0.f,Dt,80.f);
        return;
    }
    const FVector Target=Best->GetActorLocation();
    const FRotator Desired=(Target-Pivot).Rotation();
    const auto Rotation=FMath::RInterpConstantTo(FRotator(TurretPitch,TurretYaw,0),Desired,Dt,225.f);
    TurretYaw=Rotation.Yaw;
    TurretPitch=Rotation.Pitch;
    if(!Rotation.Equals(Desired,2.5f)) return;
    if(ActionCooldown<=0 && Ammo>0){
        ActionCooldown=Level>=2?.13f:.26f;
        --Ammo;
        ++FiringSerial;
        FHitResult Contact;
        Contact.bBlockingHit=true;
        Contact.ImpactPoint=Target;
        Contact.ImpactNormal=-Desired.Vector();
        Contact.TraceStart=Pivot;
        Mode->HurtPlayer(Best,14,Builder.Get(),&Contact,false,false);
        if(auto* Pool=State->FindComponentByClass<UArenaGearPool>())
            Pool->PresentPulse(Builder.Get(),Pivot+Desired.Vector()*FMath::Min(46.,FMath::Sqrt(RangeSq)*.5),
                Target,-Desired.Vector(),false,8);
    }
    if(Level==3 && Rockets>0 && RocketCooldown<=0 && Best->Health>0){
        const FVector Port=Pivot+Rotation.RotateVector(FVector(11,Rockets%2?12.:-12.,20));
        FHitResult Block;
        if(GetWorld()->LineTraceSingleByChannel(Block,Pivot,Port,ECC_Visibility,Q)) return;
        if(Mode->LaunchRelayProjectile(Builder.Get(),Relay::Anchor,false,Port,(Target-Port).GetSafeNormal(),this)){
            --Rockets;
            RocketCooldown=2.6f;
            ForceNetUpdate();
        }
    }
}

void ARelayBuildable::TickDispenser(float Dt, AArenaState* State)
{
    auto* Mode = GetWorld()->GetAuthGameMode<ARelayMode>();
    if (!Mode || State->Winner >= 0 || State->bLobbyOpen) return;
    ActionCooldown -= Dt;
    if (ActionCooldown > 0.f) return;
    ActionCooldown = 1.0f;
    const FVector At = GetActorLocation();
    TArray<FVector_NetQuantize10> Served;
    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || !Cand->Scorecard() || Cand->Scorecard()->Team != Team) continue;
        if (FVector::DistSquared(At, Cand->GetActorLocation()) > 260. * 260.) continue;
        FCollisionQueryParams Clear(SCENE_QUERY_STAT(SupplyLine),false,this);
        Clear.AddIgnoredActor(Cand);
        if(GetWorld()->LineTraceTestByChannel(At,Cand->GetActorLocation(),ECC_Visibility,Clear)) continue;
        auto* Recipient=Cast<ARelayRunner>(Cand);
        if(!Recipient) continue;
        const bool ToppedUp=Recipient->RefillKit(false);
        const int32 BeforeHP=Recipient->Health, BeforeMetal=Recipient->Metal;
        if (Cand->Health < Recipient->MaxHP())
        {
            Cand->Health = FMath::Min(Recipient->MaxHP(), Cand->Health + 10);
            Cand->ForceNetUpdate();
        }
        if (Recipient->RelayRole == Relay::Engineer && Recipient->Metal < 200)
        {
            Recipient->Metal = FMath::Min(200, Recipient->Metal + 25);
            Recipient->ForceNetUpdate();
        }
        // Do not reveal a spy or advertise a refill to a full player.
        if(Recipient->DisguiseTeam<0 && !Recipient->bFeigning &&
           (ToppedUp || Recipient->Health!=BeforeHP || Recipient->Metal!=BeforeMetal))
            Served.Emplace(Recipient->GetActorLocation());
    }
    if(!Served.IsEmpty()) ShowSupply(Served);
}

void ARelayBuildable::ShowSupply_Implementation(const TArray<FVector_NetQuantize10>& Recipients)
{
    if(GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender() || GUsingNullRHI) return;
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State || State->bLobbyOpen || State->Winner>=0 || Health<=0) return;
    auto* FX=FArenaNiagaraPool::SharedForState(State);
    if(!FX) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->bStableView || Viewer->EffectsPreset==0);
    const FLinearColor Tint=Team?FLinearColor(.14f,.62f,1.f):FLinearColor(1.f,.34f,.12f);
    for(const auto& At:Recipients)
        FX->SpawnAbilityPulse(State,GetActorLocation(),At,Tint,.85f,TEXT("DispenserBeam"),Reduced);
}

void ARelayBuildable::ShowTransit_Implementation()
{
    if(GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender() || GUsingNullRHI) return;
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State || State->bLobbyOpen || State->Winner>=0 || Health<=0) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->bStableView || Viewer->EffectsPreset==0);
    const FLinearColor Tint=Kind==ERelayBuildKind::TeleExit?FLinearColor(1.f,.62f,.16f):FLinearColor(.16f,.78f,1.f);
    if(auto* FX=FArenaNiagaraPool::SharedForState(State))
        FX->SpawnAbilityPulse(State,GetActorLocation()+FVector(0,0,4),FVector::UpVector,Tint,.9f,TEXT("TeleVortex"),Reduced);
}

bool ARelayBuildable::Linked(const AArenaState& State) const
{
    return IsValid(Partner) && Partner->Partner==this && Partner->Team==Team &&
        Partner->OwnerPlayerId==OwnerPlayerId && Online(State) && Partner->Online(State);
}

bool ARelayBuildable::PadAvailable(const AArenaState& State) const
{
    return Linked(State) && State.GetServerWorldTimeSeconds()>=FMath::Max(PadReadyAt,Partner->PadReadyAt);
}

void ARelayBuildable::TickTeleporter(float Dt, AArenaState* State)
{
    if (Kind != ERelayBuildKind::TeleEntrance) return;
    auto* Mode = GetWorld()->GetAuthGameMode<ARelayMode>();
    if (!Mode || State->Winner >= 0 || State->bLobbyOpen) return;
    TeleCooldown = FMath::Max(0.f, TeleCooldown - Dt);
    ARelayBuildable* ExitPad = nullptr;
    for (TActorIterator<ARelayBuildable> It(GetWorld()); It; ++It)
    {
        if (It->OwnerPlayerId == OwnerPlayerId && It->Team==Team && It->Kind == ERelayBuildKind::TeleExit && It->Online(*State))
        {
            ExitPad = *It;
            break;
        }
    }
    if(Partner!=ExitPad){
        if(IsValid(Partner) && Partner->Partner==this) Partner->Partner=nullptr;
        Partner=ExitPad;
        if(ExitPad){
            ExitPad->Partner=this;
            ExitPad->PadReadyAt=PadReadyAt;
            ExitPad->ForceNetUpdate();
        }
        ForceNetUpdate();
    }
    if (!ExitPad || TeleCooldown>0.f) return;

    const FVector InAt = GetActorLocation();
    const FVector OutAt = ExitPad->GetActorLocation() + FVector(0, 0, 96);
    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || !Cand->Scorecard() || Cand->Scorecard()->Team != Team) continue;
        if (FVector::DistSquared(InAt, Cand->GetActorLocation()) > 95. * 95.) continue;
        auto* Capsule=Cand->GetCapsuleComponent();
        const float Radius=Capsule->GetScaledCapsuleRadius();
        const float Half=Capsule->GetScaledCapsuleHalfHeight();
        FCollisionQueryParams Clear(SCENE_QUERY_STAT(PadExit),false,Cand);
        Clear.AddIgnoredActor(ExitPad);
        TArray<AArenaRunner*,TInlineAllocator<4>> Occupants;
        bool Blocked=false;
        for(AArenaRunner* Other:Mode->Players){
            if(!IsValid(Other) || Other==Cand || Other->Health<=0 || !Other->Scorecard()) continue;
            auto* Cap=Other->GetCapsuleComponent();
            const double R=Cap->GetScaledCapsuleRadius();
            const FVector Delta=Other->GetActorLocation()-OutAt;
            const double DZ=FMath::Max(0.,FMath::Abs(Delta.Z)-(Half-Radius+Cap->GetScaledCapsuleHalfHeight()-R));
            if(Delta.SizeSquared2D()+DZ*DZ>=FMath::Square(Radius+R)) continue;
            if(Other->Scorecard()->Team==Team || Other->Frozen || Other->ProtectedNow()){ Blocked=true; break; }
            Occupants.Add(Other);
            Clear.AddIgnoredActor(Other);
        }
        if(Blocked || GetWorld()->OverlapBlockingTestByChannel(OutAt,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Radius,Half),Clear)) continue;
        if(!Cand->SetActorLocation(OutAt,false,nullptr,ETeleportType::TeleportPhysics)) continue;
        for(auto* Enemy:Occupants)
            Mode->HurtPlayer(Enemy,500,Cand,nullptr,true,true,true,EArenaFatalSource::Explosion);
        Cand->Feedback(11);
        TeleCooldown = 5.0f;
        PadReadyAt=ExitPad->PadReadyAt=State->GetServerWorldTimeSeconds()+TeleCooldown;
        ShowTransit();
        ExitPad->ShowTransit();
        ForceNetUpdate();
        ExitPad->ForceNetUpdate();
        break;
    }
}

void ARelayBuildable::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State = GetWorld() ? GetWorld()->GetGameState<AArenaState>() : nullptr;
    if (!State) return;
    if (HasAuthority())
    {
        if (State->bLobbyOpen || State->Winner >= 0 || !Builder.IsValid() || Builder->RelayRole != Relay::Engineer ||
            !Builder->Scorecard() || Builder->Scorecard()->Team!=Team || Builder->Scorecard()->GetPlayerId()!=OwnerPlayerId)
        {
            Destroy();
            return;
        }
        if(Online(*State) && State->Warmup<=0){
            if(Kind==ERelayBuildKind::Sentry) TickSentry(Dt,State);
            else if(Kind==ERelayBuildKind::Dispenser) TickDispenser(Dt,State);
            else TickTeleporter(Dt,State);
        }
    }
    if(GetNetMode()!=NM_DedicatedServer && !GUsingNullRHI) Present(*State,Dt);
    if(Kind==ERelayBuildKind::Sentry && GetNetMode()!=NM_DedicatedServer && FApp::CanEverRender() && !GUsingNullRHI && Health>0 && !State->bLobbyOpen && State->Winner<0)
    {
        if(FArenaNiagaraPool* FX=FArenaNiagaraPool::SharedForState(State))
        {
            const auto* PC=GetWorld()->GetFirstPlayerController();
            const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
            const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
            const bool bOnline=Online(*State);
            const FLinearColor TeamTint=Team?FLinearColor(.14f,.62f,1.f):FLinearColor(1.f,.34f,.12f);
            FBuildableVFXTimer& Timer=BuildableVFXTimers().FindOrAdd(this);
            Timer.Primary-=Dt;
            Timer.Secondary-=Dt;
            {
                if(Health*3<MaxHealth && Timer.Primary<=0.f)
                {
                    Timer.Primary=0.28f;
                    FX->SpawnAbilityPulse(State,GetActorLocation()+FVector(0,0,42),FVector::UpVector,
                        FLinearColor(.22f,.20f,.19f),0.78f,TEXT("SentrySmoke"),Reduced);
                }
                if(bOnline && !Reduced && Timer.Secondary<=0.f)
                {
                    Timer.Secondary=0.18f;
                    const FVector Pivot=GetActorLocation()+FVector(0,0,29);
                    const FVector Dir=FRotator(TurretPitch,TurretYaw,0).Vector();
                    FVector BeamEnd=Pivot+Dir*260.f;
                    FHitResult Hit;
                    FCollisionQueryParams Q(SCENE_QUERY_STAT(SentryLaser),false,this);
                    if(GetWorld()->LineTraceSingleByChannel(Hit,Pivot+Dir*20.f,BeamEnd,ECC_Visibility,Q))
                        BeamEnd=Hit.ImpactPoint;
                    FX->SpawnAbilityPulse(State,Pivot+Dir*24.f,BeamEnd,TeamTint,0.45f,TEXT("SentryLaser"),Reduced);
                }
            }
        }
    }
}
