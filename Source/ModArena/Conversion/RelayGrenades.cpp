#include "RelayGrenades.h"
#include "ArenaHandRelease.h"
#include "RelayMode.h"
#include "RelayBuildables.h"
#include "../ArenaGear.h"
#include "../ArenaVFX.h"
#include "../ArenaBlastContact.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

bool RelayBlast::Reaches(const AActor& Target,FVector Origin,const AActor* Source)
{
    UWorld* World=Target.GetWorld();
    if(!World) return false;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(RelayBlastCover),false,Source);
    Q.AddIgnoredActor(&Target);
    // A shot can disarm a mine, but its small shootable hull isn't blast cover.
    for(TActorIterator<ARelayDetpipe> It(World);It;++It) Q.AddIgnoredActor(*It);
    // Players should not act as blast-proof walls shielding targets behind them.
    for(TActorIterator<AArenaRunner> It(World);It;++It) Q.AddIgnoredActor(*It);
    return !World->LineTraceTestByChannel(Origin,Target.GetActorLocation(),ECC_Visibility,Q);
}

namespace RelayBlast
{
constexpr uint8 PipeBurst=5;
constexpr uint8 Disarm=6;
constexpr uint8 DetpackBurst=7;
FLinearColor PrimeSignal(ERelayGrenadeKind Kind,float Elapsed,bool Reduced)
{
    // The original cast shell has steady amber inserts, not a countdown.
    if(Kind==ERelayGrenadeKind::Frag) return FLinearColor(1.f,.64f,.10f)*2.5f;
    const bool Jump=Kind==ERelayGrenadeKind::Conc;
    if(Kind==ERelayGrenadeKind::MIRV || Kind==ERelayGrenadeKind::Napalm){
        const float Power=Reduced?.8f:.61f+.95f*FMath::SmoothStep(0.f,4.f,Elapsed);
        const FLinearColor Hue=Kind==ERelayGrenadeKind::MIRV ?
            FLinearColor(.035f,.79f,.88f):FLinearColor(1.f,.256f,.012f);
        return FLinearColor(Hue.R*Power,Hue.G*Power,Hue.B*Power);
    }
    if(!Jump && Kind!=ERelayGrenadeKind::EMP) return FLinearColor::Black;
    const float Gain=Reduced?1.1f:.65f+1.85f*FMath::SmoothStep(0.f,4.f,Elapsed);
    return Jump?FLinearColor(.015f*Gain,.805f*Gain,Gain):FLinearColor(.15f*Gain,.61f*Gain,Gain);
}
static float Radius(ERelayGrenadeKind Kind)
{
    return Kind==ERelayGrenadeKind::Conc?360.f:Kind==ERelayGrenadeKind::EMP?380.f:320.f;
}

static UStaticMeshComponent* ShellMesh(AActor* Object,AArenaState* State,const TCHAR* Key,
    FLinearColor Color,float Size,float Fallback)
{
    const FString Path=FCString::Strcmp(Key,TEXT("Conc"))==0?FString(TEXT("/Game/Pickups/Armory/SM_CrewConc158")):
        FCString::Strcmp(Key,TEXT("EMP"))==0?FString(TEXT("/Game/Pickups/Armory/SM_CrewEMP158")):
        FCString::Strcmp(Key,TEXT("MIRV"))==0?FString(TEXT("/Game/Pickups/Armory/SM_CrewMIRV158")):
        FCString::Strcmp(Key,TEXT("Napalm"))==0?FString(TEXT("/Game/Pickups/Armory/SM_CrewNapalm158")):
        FCString::Strcmp(Key,TEXT("Detpipe"))==0?FString(TEXT("/Game/Pickups/Armory/SM_CrewDetpipe158")):
        FString::Printf(TEXT("/Game/Pickups/Relay/Crew/SM_Crew_%s.SM_Crew_%s"),Key,Key);
    auto* Model=LoadObject<UStaticMesh>(nullptr,*Path);
    auto* Mesh=NewObject<UStaticMeshComponent>(Object);
    Mesh->SetStaticMesh(Model?Model:State->Sphere.Get());
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetRelativeScale3D(FVector(Model?Size:Fallback));
    Mesh->SetupAttachment(Object->GetRootComponent());
    const auto Slots=Mesh->GetMaterialSlotNames();
    for(int32 I=0;I<Mesh->GetNumMaterials();++I){
        const FName Slot=Slots.IsValidIndex(I)?Slots[I]:NAME_None;
        if(Model && Slot!=TEXT("Signal") && Slot!=TEXT("Ion")) continue;
        if(auto* MID=Mesh->CreateDynamicMaterialInstance(I,Model?nullptr:State->Alloy.Get())){
            MID->SetVectorParameterValue(TEXT("Tint"),Color);
            if(Model) MID->SetVectorParameterValue(TEXT("Signal"),Color*2.5f);
            else MID->SetScalarParameterValue(TEXT("Glow"),6.f);
        }
    }
    Mesh->RegisterComponent();
    return Mesh;
}

static void BlastObjects(UWorld* World,ARelayRunner* Source,int32 Team,FVector At,double Range,int32 Damage)
{
    if(Damage<=0) return;
    TArray<ARelayBuildable*> Buildings;
    TArray<ARelayDetpipe*> Traps;
    for(TActorIterator<ARelayBuildable> It(World);It;++It)
        if(It->Team!=Team && FVector::DistSquared(At,It->GetActorLocation())<=Range*Range && Reaches(**It,At,Source))
            Buildings.Add(*It);
    for(TActorIterator<ARelayDetpipe> It(World);It;++It)
        if(It->Team!=Team && FVector::DistSquared(At,It->GetActorLocation())<=Range*Range && Reaches(**It,At,Source))
            Traps.Add(*It);
    for(auto* B:Buildings) B->ApplyDamage(Damage,Source);
    for(auto* T:Traps) T->ApplyDamage(Damage,Source);
}
}

// Route short-lived effects through the persistent game state. A cooked
// grenade can resolve without ever spawning a replicated projectile.
void ARelayState::ShowOrdnance_Implementation(FVector_NetQuantize At,uint8 Kind,bool bChild)
{
    if(GetNetMode()==NM_DedicatedServer) return;
    auto* Pool=FindComponentByClass<UArenaGearPool>();
    if(!Pool) return;
    if(Kind==RelayBlast::Disarm){
        Pool->EmitShockwave(At,FLinearColor(.3f,.9f,1.f),50.f,.15f,false);
        return;
    }
    const auto Type=ERelayGrenadeKind(Kind);
    if(Type==ERelayGrenadeKind::Conc || Type==ERelayGrenadeKind::EMP){
        const auto Tint=Type==ERelayGrenadeKind::Conc?FLinearColor(.12f,.92f,1.f):FLinearColor(.62f,.24f,1.f);
        Pool->PlayExplosion(At,bChild?.65f:1.f,ArenaTimbre::EBlast::Eclipse);
        Pool->EmitShockwave(At,Tint,RelayBlast::Radius(Type),.42f,!bChild);
        return;
    }
    // Conventional ordnance scatters particles and fragments. SpawnBlast owns
    // the single explosion sound when rendering is available.
    const float Scale=Kind==RelayBlast::DetpackBurst?1.45f:bChild?.65f:Kind==RelayBlast::PipeBurst?.95f:1.f;
    auto* FX=FArenaNiagaraPool::SharedForState(this);
    if(!FX){
        Pool->PlayExplosion(At,Scale,ArenaTimbre::EBlast::Comet);
        return;
    }
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    const auto Tint=Kind==RelayBlast::DetpackBurst?FLinearColor(1.f,.42f,.05f):
        Type==ERelayGrenadeKind::Napalm?FLinearColor(1.f,.38f,.04f):FLinearColor(1.f,.54f,.08f);
    FX->SpawnBlast(this,At,Tint,Scale,Reduced,1.f,ArenaTimbre::EBlast::Comet);
    if(!Reduced) Pool->EmitGrenadeDebris(At);
}

ARelayGrenade::ARelayGrenade()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(35.f);
}

void ARelayGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayGrenade, Kind);
    DOREPLIFETIME(ARelayGrenade, bSubmunition);
    DOREPLIFETIME_CONDITION(ARelayGrenade, SignalEnd, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ARelayGrenade, ReleasePlayer, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ARelayGrenade, ReleaseLife, COND_InitialOnly);
    DOREPLIFETIME(ARelayGrenade, ReleasedAt);
}

void ARelayGrenade::OnRep_ReleasedAt()
{
    if(ReleasedAt>=0. || !Release) return;
    if(Shell) Shell->SetRelativeTransform(FTransform::Identity);
    Release.Reset();
}

static FName RelayReleaseProp(ERelayGrenadeKind Kind)
{
    using K=ERelayGrenadeKind;
    switch(Kind){
    case K::Frag: return TEXT("SM_Crew_Frag");
    case K::Conc: return TEXT("SM_CrewConc158");
    case K::MIRV: return TEXT("SM_CrewMIRV158");
    case K::EMP: return TEXT("SM_CrewEMP158");
    case K::Napalm: return TEXT("SM_CrewNapalm158");
    default: return NAME_None;
    }
}

void ARelayGrenade::SampleRelease()
{
    Release=FArenaHandRelease::Sample(*this,ReleasePlayer,ReleaseLife,ReleasedAt,RelayReleaseProp(Kind));
    if(!Release || !Release->Prime) return;
    // Retire the sampled owner prop even when the first sweep cancels blending.
    // A late packet must never borrow the grip of a newer throw.
    auto* OwnerPawn=Release->Source.Get();
    if(!OwnerPawn || !RelayBlast::HandOffPrime(*OwnerPawn,Kind,ReleasedAt)) Release.Reset();
}

void ARelayGrenade::PostNetInit()
{
    Super::PostNetInit();
    if(!bSubmunition && !HasAuthority()) SampleRelease();
}

ERelayGrenadeKind ARelayGrenade::KindForRole(uint8 RelayRole)
{
    switch (RelayRole)
    {
    case Relay::Courier:
    case Relay::Mender:   return ERelayGrenadeKind::Conc;
    case Relay::Warden:
    case Relay::Weaver:   return ERelayGrenadeKind::MIRV;
    case Relay::Engineer: return ERelayGrenadeKind::EMP;
    case Relay::Pyro:     return ERelayGrenadeKind::Napalm;
    default:              return ERelayGrenadeKind::Frag;
    }
}

ARelayGrenade* ARelayGrenade::Launch(UWorld* World, ARelayRunner* Source, ERelayGrenadeKind InKind, const FVector& At, const FVector& Dir, float FuseSec, bool bIsChild)
{
    if (!World || World->GetNetMode() == NM_Client || !Source || !Source->Scorecard()) return nullptr;
    if(!bIsChild){
        if(Source->bFeigning || Source->Frozen || Source->Health<=0) return nullptr;
        Source->BreakDisguise();
    }
    if (FuseSec <= 0.05f)
    {
        DetonateEffect(World, Source, Source->Scorecard()->Team, InKind, At, bIsChild);
        return nullptr;
    }
    auto* Obj = World->SpawnActor<ARelayGrenade>(At, Dir.Rotation());
    if (!Obj) return nullptr;
    Obj->Kind = InKind;
    Obj->bSubmunition = bIsChild;
    Obj->Thrower = Source;
    Obj->Team = Source->Scorecard()->Team;
    Obj->Velocity = Dir.GetSafeNormal() * (bIsChild ? 420. : 1040.) + FVector(0, 0, bIsChild ? 260. : 220.);
    Obj->FuseRemaining = FuseSec;
    if(!bIsChild){
        if(const auto* GS=World->GetGameState<AArenaState>()){
            Obj->ReleasePlayer=Source->Scorecard()->GetPlayerId();
            Obj->ReleaseLife=Source->Wounds.Life;
            Obj->ReleasedAt=GS->GetServerWorldTimeSeconds();
            Obj->SampleRelease();
        }
    }
    if(InKind!=ERelayGrenadeKind::Frag){
        if(const auto* GS=World->GetGameState<AArenaState>())
            Obj->SignalEnd=float(GS->GetServerWorldTimeSeconds())+FuseSec;
    }
    Obj->ForceNetUpdate();
    return Obj;
}

void ARelayGrenade::DetonateEffect(UWorld* World, ARelayRunner* Source, int32 InTeam, ERelayGrenadeKind InKind, const FVector& At, bool bIsChild)
{
    auto* Mode = World ? World->GetAuthGameMode<ARelayMode>() : nullptr;
    auto* State = World ? World->GetGameState<AArenaState>() : nullptr;
    if (!Mode || !State || State->Winner>=0 || State->bLobbyOpen || State->Warmup>0) return;

    const float Radius=RelayBlast::Radius(InKind);
    if(auto* RelayState=Cast<ARelayState>(State)) RelayState->ShowOrdnance(At,uint8(InKind),bIsChild);

    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || Cand->Frozen || !Cand->Scorecard()) continue;
        const double Dist = FVector::Distance(At, Cand->GetActorLocation());
        if (Dist > Radius) continue;
        const bool bSelf = (Cand == Source);
        const bool bAlly = (Cand->Scorecard()->Team == InTeam) && !bSelf;
        if (bAlly || (!bSelf && Cand->ProtectedNow()) || !RelayBlast::Reaches(*Cand,At,Source)) continue;

        if (InKind == ERelayGrenadeKind::Conc)
        {
            // Authentic TFC Conc-Jump: huge directional knockback with ZERO damage!
            FVector Push = (Cand->GetActorLocation() - At).GetSafeNormal();
            if (Push.IsNearlyZero()) Push = FVector::UpVector;
            Push.Z = FMath::Max(Push.Z, 0.55);
            Push.Normalize();
            const double Mag = (bSelf ? 980. : 840.) * (1. - 0.35 * (Dist / Radius));
            Cand->LaunchCharacter(Push * Mag + FVector(0, 0, bSelf ? 420. : 240.), false, true);
            if (!bSelf)
            {
                if (auto* RC = Cast<ARelayRunner>(Cand))
                {
                    RC->ConcussedUntil = float(State->GetServerWorldTimeSeconds()) + 3.5f;
                    RC->ForceNetUpdate();
                }
            }
            continue;
        }
        const double Falloff = 1. - 0.65 * (Dist / Radius);
        const int32 Peak = InKind==ERelayGrenadeKind::Napalm ? 42 : InKind==ERelayGrenadeKind::EMP ? 75 :
            bIsChild ? 70 : InKind==ERelayGrenadeKind::MIRV ? 85 : 110;
        const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
        const int32 Before=Cand->Health;
        Mode->HurtPlayer(Cand,FMath::RoundToInt(Peak*Falloff),bSelf?nullptr:Source,&Hit,false,true,false,
            EArenaFatalSource::Explosion,bSelf);
        if(InKind==ERelayGrenadeKind::Napalm && !bSelf && Source && Cand->Health<Before)
            if(auto* RC=Cast<ARelayRunner>(Cand))
                RelayBlast::Ignite(*RC,*Source,State->GetServerWorldTimeSeconds(),5.5);
    }

    const int32 BuildDmg = InKind == ERelayGrenadeKind::EMP ? 180 : InKind == ERelayGrenadeKind::Conc ? 0 : 90;
    RelayBlast::BlastObjects(World,Source,InTeam,At,Radius,BuildDmg);

    // MIRV splits into 4 secondary bomblets!
    if (InKind == ERelayGrenadeKind::MIRV && !bIsChild && Source)
    {
        for (int32 I = 0; I < 4; ++I)
        {
            const double Ang = UE_TWO_PI * I / 4. + 0.4;
            const FVector SubDir(FMath::Cos(Ang), FMath::Sin(Ang), 0.75);
            Launch(World, Source, ERelayGrenadeKind::MIRV, At, SubDir, 1.0f, true);
        }
    }
}

void ARelayGrenade::Explode()
{
    DetonateEffect(GetWorld(), Thrower.Get(), Team, Kind, GetActorLocation(), bSubmunition);
    Destroy();
}

void ARelayGrenade::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State = GetWorld() ? GetWorld()->GetGameState<AArenaState>() : nullptr;
    if (!State) return;
    if (HasAuthority())
    {
        if (State->bLobbyOpen || State->Winner >= 0) { Destroy(); return; }
        if(ReleasePlayer!=INDEX_NONE && State->GetServerWorldTimeSeconds()-ReleasedAt>.10){
            ReleasePlayer=INDEX_NONE; ReleaseLife=0;
        }
        FuseRemaining -= Dt;
        if (!Velocity.IsNearlyZero())
        {
            Velocity.Z -= 980. * Dt;
            const FVector At = GetActorLocation();
            const FVector Next = At + Velocity * Dt;
            FHitResult Hit;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(RelayGrenadeMove), false, Thrower.Get());
            if (GetWorld()->SweepSingleByChannel(Hit, At, Next, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.f), Q))
            {
                if(ReleasedAt>=0.){
                    ReleasePlayer=INDEX_NONE; ReleaseLife=0; ReleasedAt=-1.;
                    OnRep_ReleasedAt();
                    ForceNetUpdate();
                }
                SetActorLocation(FVector(Hit.Location) + FVector(Hit.ImpactNormal) * 2.);
                Velocity = Velocity.MirrorByVector(Hit.ImpactNormal) * 0.52;
                if (Hit.ImpactNormal.Z > 0.65f && Velocity.SizeSquared() < 90. * 90.) Velocity = FVector::ZeroVector;
            }
            else SetActorLocation(Next);
        }
        if (FuseRemaining <= 0.f) { Explode(); return; }
    }
    if (GetNetMode() != NM_DedicatedServer && !Shell && State->Sphere && State->Alloy)
    {
        static const TCHAR* Keys[]={TEXT("Frag"),TEXT("Conc"),TEXT("MIRV"),TEXT("EMP"),TEXT("Napalm")};
        const FLinearColor Col = Kind == ERelayGrenadeKind::Conc ? FLinearColor(.12f,.92f,1.f)
            : Kind == ERelayGrenadeKind::EMP ? FLinearColor(.62f,.24f,1.f)
            : Kind == ERelayGrenadeKind::MIRV ? FLinearColor(.035f,.79f,.88f)
            : Kind == ERelayGrenadeKind::Napalm ? FLinearColor(1.f,.38f,.04f) : FLinearColor(1.f,.64f,.10f);
        Shell=RelayBlast::ShellMesh(this,State,Keys[uint8(Kind)],Col,bSubmunition?.68f:1.f,bSubmunition?.14f:.20f);
        if(Shell->GetStaticMesh()==State->Sphere.Get()) Release.Reset();
        if(Kind!=ERelayGrenadeKind::Frag){
            const int32 Slot=Shell->GetMaterialIndex(TEXT("Ion"));
            if(Slot!=INDEX_NONE) Band=Cast<UMaterialInstanceDynamic>(Shell->GetMaterial(Slot));
        }
    }
    if(Shell && Release){
        Shell->SetWorldLocation(Release->Draw(*this,*Shell,GetActorLocation(),1.));
        if(Release->Start<0.) Release.Reset();
    }
    if(auto* Panel=Band.Get()){
        const auto* PC=GetWorld()->GetFirstPlayerController();
        const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        const bool Reduced=!Viewer || Viewer->bReduced || Viewer->bStableView || Viewer->EffectsPreset==0;
        // The secondary fuse runs the same display over one second.
        const float Age=SignalEnd<0.f?0.f:4.f+(float(State->GetServerWorldTimeSeconds())-SignalEnd)*(bSubmunition?4.f:1.f);
        Panel->SetVectorParameterValue(TEXT("Signal"),RelayBlast::PrimeSignal(Kind,Age,Reduced));
    }
}

ARelayDetpipe::ARelayDetpipe()
{
    PrimaryActorTick.bCanEverTick = true;
    auto* Hull=CreateDefaultSubobject<USphereComponent>(TEXT("ShotTarget"));
    Hull->InitSphereRadius(10.f);
    Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Hull->SetGenerateOverlapEvents(false);
    Hull->SetCanEverAffectNavigation(false);
    SetRootComponent(Hull);
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(30.f);
}

void ARelayDetpipe::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayDetpipe, Team);
    DOREPLIFETIME(ARelayDetpipe, OwnerPlayerId);
    DOREPLIFETIME(ARelayDetpipe, bStuck);
    DOREPLIFETIME_CONDITION(ARelayDetpipe, PipeLaunchedAt, COND_InitialOnly);
}

int32 ARelayDetpipe::CountFor(const ARelayRunner* Runner)
{
    if(!Runner || !Runner->GetWorld() || !Runner->Scorecard()) return 0;
    int32 Count=0;
    for(TActorIterator<ARelayDetpipe> It(Runner->GetWorld());It;++It)
        if(It->OwnerPlayerId==Runner->Scorecard()->GetPlayerId() && !It->IsActorBeingDestroyed()) ++Count;
    return Count;
}

void ARelayDetpipe::ApplyDamage(int32 Damage,AArenaRunner* Attacker)
{
    if(!HasAuthority() || !Attacker || !Attacker->Scorecard() ||
       Attacker->Scorecard()->Team==Team || Damage<=0 || Durability<=0) return;
    Durability-=Damage;
    if(Durability<=0){
        if(auto* State=GetWorld()->GetGameState<ARelayState>())
            State->ShowOrdnance(GetActorLocation(),RelayBlast::Disarm,false);
        Destroy();
    }
}

ARelayDetpipe* ARelayDetpipe::Launch(UWorld* World, ARelayRunner* Source, const FVector& At, const FVector& Dir)
{
    if (!World || World->GetNetMode() == NM_Client || !Source || !Source->Scorecard()) return nullptr;
    const int32 Id = Source->Scorecard()->GetPlayerId();
    TArray<ARelayDetpipe*> Owned;
    for (TActorIterator<ARelayDetpipe> It(World); It; ++It)
        if (It->OwnerPlayerId == Id) Owned.Add(*It);
    // Max 8 active sticky detpipes per Demoman (FIFO cap).
    Owned.StableSort([](const ARelayDetpipe& A,const ARelayDetpipe& B){
        return A.GetGameTimeSinceCreation()>B.GetGameTimeSinceCreation();
    });
    while (Owned.Num() >= Limit)
    {
        Owned[0]->Destroy();
        Owned.RemoveAt(0);
    }
    auto* Pipe = World->SpawnActor<ARelayDetpipe>(At, Dir.Rotation());
    if (!Pipe) return nullptr;
    Pipe->Team = Source->Scorecard()->Team;
    Pipe->OwnerPlayerId = Id;
    if(const auto* State=World->GetGameState<AArenaState>()) Pipe->PipeLaunchedAt=State->GetServerWorldTimeSeconds();
    Pipe->Thrower = Source;
    Pipe->Velocity = Dir.GetSafeNormal() * 1120. + FVector(0, 0, 220.);
    Pipe->ForceNetUpdate();
    return Pipe;
}

int32 ARelayDetpipe::DetonateAllFor(UWorld* World, ARelayRunner* Owner)
{
    if (!World || World->GetNetMode() == NM_Client || !Owner || !Owner->Scorecard() ||
        Owner->Health<=0 || Owner->Frozen || Owner->RelayRole!=Relay::Warden) return 0;
    const int32 Id = Owner->Scorecard()->GetPlayerId();
    TArray<ARelayDetpipe*> Mines;
    for (TActorIterator<ARelayDetpipe> It(World); It; ++It)
        if (It->OwnerPlayerId == Id && It->Thrower.Get()==Owner) Mines.Add(*It);
    for (ARelayDetpipe* M : Mines) M->Detonate();
    return Mines.Num();
}

void ARelayDetpipe::Detonate()
{
    auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ARelayMode>() : nullptr;
    auto* State = GetWorld() ? GetWorld()->GetGameState<AArenaState>() : nullptr;
    const FVector At = GetActorLocation();
    if (!State || State->Winner>=0 || State->Warmup>0 || State->bLobbyOpen) { Destroy(); return; }
    if(auto* RelayState=Cast<ARelayState>(State)) RelayState->ShowOrdnance(At,RelayBlast::PipeBurst,false);
    if (Mode)
    {
        for (AArenaRunner* Cand : Mode->Players)
        {
            if (!IsValid(Cand) || Cand->Health <= 0 || Cand->Frozen || !Cand->Scorecard()) continue;
            const double Dist = FVector::Distance(At, Cand->GetActorLocation());
            if (Dist > 320. || !RelayBlast::Reaches(*Cand,At,Thrower.Get())) continue;
            if (Cand == Thrower.Get())
            {
                // Classic sticky-jump launch for Demoman!
                Mode->BoostFromBlast(Cand, At);
                continue;
            }
            if (Cand->ProtectedNow() || Cand->Scorecard()->Team == Team) continue;
            const int32 Dmg = FMath::RoundToInt(115. * (1. - 0.65 * (Dist / 320.)));
            const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
            Mode->HurtPlayer(Cand, Dmg, Thrower.Get(), &Hit, true, true, false, EArenaFatalSource::Explosion);
        }
        RelayBlast::BlastObjects(GetWorld(),Thrower.Get(),Team,At,320.,110);
    }
    Destroy();
}

void ARelayDetpipe::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State = GetWorld() ? GetWorld()->GetGameState<AArenaState>() : nullptr;
    if (!State) return;
    if (HasAuthority())
    {
        if (State->bLobbyOpen || State->Winner >= 0 || !Thrower.IsValid() || Thrower->RelayRole != Relay::Warden ||
            Thrower->Health<=0 || !Thrower->Scorecard() || Thrower->Scorecard()->Team!=Team)
        {
            Destroy();
            return;
        }
        if (!bStuck)
        {
            Velocity.Z -= 920. * Dt;
            const FVector At = GetActorLocation();
            const FVector Next = At + Velocity * Dt;
            FHitResult Hit;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(RelayDetpipe), false, Thrower.Get());
            Q.AddIgnoredActor(this);
            // Mount to the level, never leave a floating trap in a player's wake.
            if(auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>())
                for(AArenaRunner* P:Mode->Players) if(P) Q.AddIgnoredActor(P);
            for(TActorIterator<ARelayDetpipe> It(GetWorld());It;++It) Q.AddIgnoredActor(*It);
            for(TActorIterator<ARelayBuildable> It(GetWorld());It;++It) Q.AddIgnoredActor(*It);
            if (GetWorld()->SweepSingleByChannel(Hit, At, Next, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(7.f), Q))
            {
                // Lay the long axis along the mounting surface. A charge should
                // rest against the wall, not hover 10 cm off it or poke through.
                const FVector Tangent=FVector::VectorPlaneProject(Velocity,Hit.ImpactNormal).GetSafeNormal();
                SetActorLocationAndRotation(FVector(Hit.Location)-FVector(Hit.ImpactNormal)*2.,
                    FRotationMatrix::MakeFromZX(Hit.ImpactNormal,Tangent).Rotator());
                Velocity = FVector::ZeroVector;
                bStuck = true;
                ForceNetUpdate();
            }
            else SetActorLocation(Next);
            if(GetActorLocation().Z<-2000. || GetGameTimeSinceCreation()>8.f){Destroy();return;}
        }
    }
    if (GetNetMode() != NM_DedicatedServer && !Shell && State->Sphere && State->Alloy)
    {
        Shell=RelayBlast::ShellMesh(this,State,TEXT("Detpipe"),
            Team==0?FLinearColor(1.f,.18f,.06f):FLinearColor(.12f,.62f,1.f),1.f,.22f);
    }
    // Never restart an old flight at the current muzzle. An exit already
    // observed from launch must still reach its normal end or seat on impact.
    if(!PipeExit.Started && !PipeExit.Finished){
        const double Age=State->GetServerWorldTimeSeconds()-PipeLaunchedAt;
        if(PipeLaunchedAt<0. || Age<-.05 || Age>.10 || bStuck) PipeExit.Finished=true;
    }
    if(Shell && !bSeated && !PipeExit.Finished && Shell->GetMaterialIndex(TEXT("Ion"))!=INDEX_NONE)
        ArenaProjectileArt::FrameDetpipe(Shell,*State,PipeExit,OwnerPlayerId,GetActorLocation(),bStuck);
    // The replicated hit center sits 5 cm from the surface. Only close the
    // visual gap at the 4.66 cm rubber rim, leaving the shootable hull alone.
    if(Shell && bStuck && !bSeated){
        const int32 Slot=Shell->GetMaterialIndex(TEXT("Ion"));
        if(Slot!=INDEX_NONE){
            Shell->SetRelativeLocation(FVector(0.,0.,-.34));
            if(auto* Disc=Cast<UMaterialInstanceDynamic>(Shell->GetMaterial(Slot))){
                const FLinearColor Color=Team==0?FLinearColor(1.f,.18f,.06f):FLinearColor(.12f,.62f,1.f);
                Disc->SetVectorParameterValue(TEXT("Signal"),Color*.78f);
            }
        }
        bSeated=true;
    }
}

ARelayDetpack::ARelayDetpack()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(15.f);
}

void ARelayDetpack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayDetpack, Team);
    DOREPLIFETIME(ARelayDetpack, OwnerPlayerId);
    DOREPLIFETIME(ARelayDetpack, FuseRemaining);
    DOREPLIFETIME(ARelayDetpack, bArmed);
}

float ARelayDetpack::SanitizeFuse(float FuseSeconds)
{
    if (FuseSeconds <= 10.f) return 5.f;
    if (FuseSeconds <= 35.f) return 20.f;
    return 50.f;
}

int32 ARelayDetpack::CountFor(const ARelayRunner* Runner)
{
    if (!Runner || !Runner->GetWorld() || !Runner->Scorecard()) return 0;
    const int32 Id = Runner->Scorecard()->GetPlayerId();
    int32 Count = 0;
    for (TActorIterator<ARelayDetpack> It(Runner->GetWorld()); It; ++It)
    {
        if (It->OwnerPlayerId == Id && !It->IsActorBeingDestroyed()) ++Count;
    }
    return Count;
}

ARelayDetpack* ARelayDetpack::PlantDetpack(UWorld* World, ARelayRunner* Source, const FVector& At, float FuseSeconds)
{
    if (!World || World->GetNetMode() == NM_Client || !Source || !Source->Scorecard()) return nullptr;
    if (Source->RelayRole != Relay::Warden || Source->Health <= 0 || Source->Frozen || Source->bFeigning) return nullptr;
    if (CountFor(Source) >= 1) return nullptr;

    FVector PlantPos = At;
    FHitResult FloorHit;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(RelayDetpackFloor), false, Source);
    if (auto* Mode = World->GetAuthGameMode<ARelayMode>())
        for (AArenaRunner* P : Mode->Players) if (P) Q.AddIgnoredActor(P);
    if (World->LineTraceSingleByChannel(FloorHit, At + FVector(0, 0, 20), At - FVector(0, 0, 160), ECC_Visibility, Q))
    {
        PlantPos = FVector(FloorHit.Location) + FVector(0, 0, 2);
    }

    auto* Pack = World->SpawnActor<ARelayDetpack>(PlantPos, FRotator(0.f, Source->GetActorRotation().Yaw, 0.f));
    if (!Pack) return nullptr;
    Pack->Team = Source->Scorecard()->Team;
    Pack->OwnerPlayerId = Source->Scorecard()->GetPlayerId();
    Pack->Planter = Source;
    Pack->FuseRemaining = SanitizeFuse(FuseSeconds);
    Pack->bArmed = true;
    Pack->ForceNetUpdate();
    Source->BreakDisguise();
    UE_LOG(LogTemp, Display, TEXT("RELAY detpack planted by=%d team=%d fuse=%.0f at=%s"),
        Pack->OwnerPlayerId, Pack->Team, Pack->FuseRemaining, *PlantPos.ToString());
    return Pack;
}

bool ARelayDetpack::TryDisarmBy(ARelayRunner* Disarmer)
{
    if (!HasAuthority() || !bArmed || IsActorBeingDestroyed() || !Disarmer || !Disarmer->Scorecard()) return false;
    if (Disarmer->Health <= 0 || Disarmer->Frozen || Disarmer->bFeigning) return false;
    if (Disarmer->RelayRole != Relay::Courier || Disarmer->Scorecard()->Team == Team) return false;
    if (FVector::DistSquared(GetActorLocation(), Disarmer->GetActorLocation()) > FMath::Square(double(DisarmRadius))) return false;

    bArmed = false;
    UE_LOG(LogTemp, Display, TEXT("RELAY detpack disarmed by=%d team=%d"), Disarmer->Scorecard()->GetPlayerId(), Disarmer->Scorecard()->Team);
    if (auto* State = GetWorld() ? GetWorld()->GetGameState<ARelayState>() : nullptr)
    {
        State->Announce(TEXT("relay.detpack_disarmed"), Disarmer->Scorecard()->GetPlayerId(), Team, TEXT("DETPACK"));
        State->ShowOrdnance(GetActorLocation(), RelayBlast::Disarm, false);
    }
    Destroy();
    return true;
}

int32 ARelayDetpack::BreachGratesInRadius(UWorld* World, const FVector& Origin, float Radius)
{
    if (!World || Radius <= 0.f) return 0;
    const double RadiusSq = FMath::Square(double(Radius));
    int32 Breached = 0;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        TInlineComponentArray<UPrimitiveComponent*> Comps(*It);
        for (UPrimitiveComponent* Comp : Comps)
        {
            if (!IsValid(Comp) || !Comp->ComponentHasTag(TEXT("FortressGrate"))) continue;
            if (Comp->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Comp->bHiddenInGame) continue;
            const double DistSq = Comp->Bounds.GetBox().IsValid
                ? Comp->Bounds.GetBox().ComputeSquaredDistanceToPoint(Origin)
                : FVector::DistSquared(Comp->GetComponentLocation(), Origin);
            if (DistSq > RadiusSq) continue;
            Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Comp->SetHiddenInGame(true);
            Comp->SetVisibility(false, true);
            Comp->ComponentTags.AddUnique(TEXT("FortressGrateBreached"));
            ++Breached;
            UE_LOG(LogTemp, Display, TEXT("RELAY grate breached at %s"), *Comp->GetComponentLocation().ToString());
        }
    }
    return Breached;
}

void ARelayDetpack::Detonate()
{
    if (!HasAuthority() || IsActorBeingDestroyed()) return;
    bArmed = false;
    UWorld* World = GetWorld();
    auto* Mode = World ? World->GetAuthGameMode<ARelayMode>() : nullptr;
    auto* State = World ? World->GetGameState<AArenaState>() : nullptr;
    const FVector At = GetActorLocation();
    if (!State || State->Winner >= 0 || State->Warmup > 0 || State->bLobbyOpen)
    {
        Destroy();
        return;
    }

    // Breach any FortressGrate within blast radius first so the opening is clear immediately.
    const int32 Breached = BreachGratesInRadius(World, At, BlastRadius);
    if (auto* RelayState = Cast<ARelayState>(State))
    {
        RelayState->ShowOrdnance(At, RelayBlast::DetpackBurst, false);
    }
    UE_LOG(LogTemp, Display, TEXT("RELAY detpack detonated team=%d breached=%d at=%s"), Team, Breached, *At.ToString());

    if (Mode)
    {
        for (AArenaRunner* Cand : Mode->Players)
        {
            if (!IsValid(Cand) || Cand->Health <= 0 || Cand->Frozen || !Cand->Scorecard()) continue;
            const double Dist = FVector::Distance(At, Cand->GetActorLocation());
            if (Dist > BlastRadius) continue;
            const bool bSelf = (Cand == Planter.Get());
            const bool bAlly = (Cand->Scorecard()->Team == Team) && !bSelf;
            if (bAlly || (!bSelf && Cand->ProtectedNow()) || !RelayBlast::Reaches(*Cand, At, Planter.Get())) continue;
            const int32 Dmg = FMath::RoundToInt(MaxDamage * (1. - 0.65 * (Dist / BlastRadius)));
            const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
            Mode->HurtPlayer(Cand, Dmg, bSelf ? nullptr : Planter.Get(), &Hit, false, true, false,
                EArenaFatalSource::Explosion, bSelf);
        }
        RelayBlast::BlastObjects(World, Planter.Get(), Team, At, BlastRadius, 300);
    }
    Destroy();
}

void ARelayDetpack::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State = GetWorld() ? GetWorld()->GetGameState<AArenaState>() : nullptr;
    if (!State) return;
    if (HasAuthority())
    {
        if (!bArmed || State->bLobbyOpen || State->Winner >= 0)
        {
            Destroy();
            return;
        }
        if (auto* Mode = GetWorld()->GetAuthGameMode<ARelayMode>())
        {
            for (AArenaRunner* Cand : Mode->Players)
            {
                if (auto* RC = Cast<ARelayRunner>(Cand))
                {
                    if (FVector::DistSquared(GetActorLocation(), RC->GetActorLocation()) <= FMath::Square(double(DisarmRadius)))
                    {
                        if (TryDisarmBy(RC)) return;
                    }
                }
            }
        }
        FuseRemaining -= Dt;
        if (FuseRemaining <= 0.f)
        {
            Detonate();
            return;
        }
    }
    if (GetNetMode() != NM_DedicatedServer && !GUsingNullRHI)
    {
        if (!Shell)
        {
            const FLinearColor Col = Team == 0 ? FLinearColor(1.f, 0.35f, 0.05f) : FLinearColor(0.18f, 0.65f, 1.f);
            if (auto* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Pickups/Relay/Crew/SM_Crew_Detpack.SM_Crew_Detpack")))
            {
                Shell = NewObject<UStaticMeshComponent>(this);
                Shell->SetStaticMesh(Model);
                Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Shell->SetRelativeScale3D(FVector(1.f));
                Shell->SetupAttachment(GetRootComponent());
                Shell->RegisterComponent();
            }
            else if (State->Block || State->Sphere)
            {
                Shell = NewObject<UStaticMeshComponent>(this);
                Shell->SetStaticMesh(State->Block ? State->Block.Get() : State->Sphere.Get());
                Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Shell->SetRelativeScale3D(State->Block ? FVector(0.32f, 0.24f, 0.16f) : FVector(0.28f));
                Shell->SetupAttachment(GetRootComponent());
                if (State->Alloy)
                {
                    if (auto* MID = Shell->CreateDynamicMaterialInstance(0, State->Alloy.Get()))
                    {
                        MID->SetVectorParameterValue(TEXT("Tint"), Col);
                        MID->SetScalarParameterValue(TEXT("Glow"), 2.f);
                    }
                }
                Shell->RegisterComponent();
            }
        }
        if (!StatusLight)
        {
            StatusLight = NewObject<UPointLightComponent>(this);
            StatusLight->SetMobility(EComponentMobility::Movable);
            StatusLight->SetRelativeLocation(FVector(0.f, 0.f, 18.f));
            StatusLight->SetAttenuationRadius(180.f);
            StatusLight->SetCastShadows(false);
            StatusLight->SetupAttachment(GetRootComponent());
            StatusLight->RegisterComponent();
        }
        if (StatusLight)
        {
            const float Rate = FuseRemaining <= 5.f ? 8.f : FuseRemaining <= 20.f ? 4.f : 2.f;
            PulsePhase += Dt * Rate;
            const float Pulse = 0.5f + 0.5f * FMath::Sin(PulsePhase);
            const FLinearColor Amber(1.f, 0.55f, 0.05f);
            const FLinearColor Red(1.f, 0.08f, 0.02f);
            StatusLight->SetLightColor(FMath::Lerp(Amber, Red, FuseRemaining <= 5.f ? Pulse : 0.35f * Pulse));
            StatusLight->SetIntensity(FMath::Lerp(120.f, 950.f, Pulse));
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayOrdnanceEffectsTest,"ModArena.Fortress.OrdnanceEffects",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FRelayOrdnanceEffectsTest::RunTest(const FString&)
{
    using E=ERelayGrenadeKind;
    for(const auto Kind:{E::Conc,E::EMP,E::MIRV,E::Napalm}){
        const auto Light=[Kind](float Age,bool Reduced=false){return RelayBlast::PrimeSignal(Kind,Age,Reduced);};
        TestTrue(TEXT("Signal rises with server age"),Light(0).B<Light(2).B && Light(2).B<Light(4).B);
        TestTrue(TEXT("Signal bounded under clock correction"),Light(-1).Equals(Light(0)) && Light(5).Equals(Light(4)));
        TestTrue(TEXT("No intensity ramp under reduced motion"),Light(0,true).Equals(Light(4,true)));
    }
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Relay ordnance world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ARelayState>();
    auto* Gear=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    if(!TestNotNull(TEXT("Ordnance presenter"),Gear)) return false;
    ON_SCOPE_EXIT { FArenaNiagaraPool::UpdateSharedForState(State,0,true); };
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    if(!TestTrue(TEXT("Local viewer"),PC && Viewer)) return false;
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    Viewer->Volume=0.f;
    World->SetGameState(State);
    State->bLobbyOpen=false;
    State->Winner=-1;
    Viewer->bStableView=Viewer->bReduced=false;
    Viewer->EffectsPreset=1;
    for(const auto Kind:{E::Frag,E::Conc,E::EMP,E::MIRV,E::Napalm}){
        auto* Prop=World->SpawnActor<ARelayGrenade>();
        if(!TestNotNull(TEXT("Flight fixture"),Prop)) return false;
        const TCHAR* ExpectedMesh=Kind==E::Frag?TEXT("SM_Crew_Frag"):Kind==E::Conc?TEXT("SM_CrewConc158"):Kind==E::EMP?TEXT("SM_CrewEMP158"):
            Kind==E::MIRV?TEXT("SM_CrewMIRV158"):TEXT("SM_CrewNapalm158");
        TestEqual(TEXT("Release samples the matching held mesh"),RelayReleaseProp(Kind),FName(ExpectedMesh));
        Prop->Kind=Kind;
        Prop->SignalEnd=float(State->GetServerWorldTimeSeconds())+2.1f;
        Prop->Tick(.016f);
        auto* Mesh=Prop->FindComponentByClass<UStaticMeshComponent>();
        if(!TestTrue(TEXT("Flight uses reviewed prop without collision"),Mesh && Mesh->GetStaticMesh() &&
            Mesh->GetStaticMesh()->GetName()==ExpectedMesh &&
            !Mesh->IsCollisionEnabled())) return false;
        const int32 Slot=Mesh->GetMaterialIndex(TEXT("Ion"));
        auto* Panel=Slot==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
        if(!TestNotNull(TEXT("Flight signal instance"),Panel)) return false;
        const FLinearColor Expected=RelayBlast::PrimeSignal(Kind,1.9f,false);
        TestTrue(TEXT("Independent band responds to prime signal"),
            Panel->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Expected));
        Viewer->bReduced=true;
        Prop->Tick(.016f);
        TestTrue(TEXT("Flight honors reduced effects"),
            Panel->K2_GetVectorParameterValue(TEXT("Signal")).Equals(RelayBlast::PrimeSignal(Kind,1.9f,true)));
        Viewer->bReduced=false;
        if(Kind==E::MIRV){
            auto* Child=World->SpawnActor<ARelayGrenade>();
            if(!TestNotNull(TEXT("MIRV child fixture"),Child)) return false;
            Child->Kind=Kind;
            Child->bSubmunition=true;
            Child->SignalEnd=float(State->GetServerWorldTimeSeconds())+.5f;
            Child->FuseRemaining=.5f;
            Child->Tick(.016f);
            auto* ChildMesh=Child->FindComponentByClass<UStaticMeshComponent>();
            if(!TestTrue(TEXT("MIRV parent and child have independent scale"),ChildMesh &&
                ChildMesh->GetStaticMesh()==Mesh->GetStaticMesh() && ChildMesh->GetRelativeScale3D().Equals(FVector(.68),.001) &&
                Mesh->GetRelativeScale3D().Equals(FVector(1.),.001))) return false;
            auto* Lamp=Cast<UMaterialInstanceDynamic>(ChildMesh->GetMaterial(Slot));
            TestTrue(TEXT("MIRV mid-fuse signal for one-second children"),Lamp && Lamp!=Panel &&
                Lamp->K2_GetVectorParameterValue(TEXT("Signal")).Equals(RelayBlast::PrimeSignal(Kind,2.f,false)));
        }
        // The test's transient world owns the fixtures and tears them down.
    }
    auto Tick=[&](float Dt){ Gear->TickComponent(Dt,LEVELTICK_All,&Gear->PrimaryComponentTick); };
    auto Rings=[&](){
        int32 Count=0;
        TInlineComponentArray<UProceduralMeshComponent*> Meshes(State);
        for(auto* Mesh:Meshes) if(Mesh->IsVisible() && Mesh->GetNumSections()>0) ++Count;
        return Count;
    };
    const FVector At(0,0,200);
    auto* FX=FArenaNiagaraPool::SharedForState(State);
    if(!FX) AddInfo(TEXT("Headless run checks fallback only. Use a renderer for burst, debris and energy cues."));
    struct FCase { uint8 Kind; bool Child; };
    const FCase Cases[]={{uint8(E::Frag),false},{uint8(E::MIRV),false},{uint8(E::MIRV),true},
        {uint8(E::Napalm),false},{RelayBlast::PipeBurst,false},{RelayBlast::DetpackBurst,false}};
    for(int32 Setting:{0,1,2}){
        const bool Reduced=Setting!=0;
        Viewer->EffectsPreset=Setting==1?0:1;
        Viewer->bReduced=Setting==2;
        for(const auto& Case:Cases){
            State->ShowOrdnance(At,Case.Kind,Case.Child);
            Tick(.08f);
            TestEqual(TEXT("No conventional torus geometry"),Rings(),0);
            if(!FX) continue;
            TestTrue(TEXT("One short particle burst"),FX->Active==1 && FX->Entries.Num()==1 &&
                FX->Entries[0].Kind==FArenaNiagaraPool::EKind::Blast && FX->Shockwaves.IsEmpty());
            int32 Fragments=0,Dust=0;
            TInlineComponentArray<UStaticMeshComponent*> Meshes(State);
            for(auto* Mesh:Meshes) if(Mesh->IsVisible() && !Mesh->IsCollisionEnabled()){
                if(Mesh->GetStaticMesh()==State->Block) ++Fragments;
                else if(Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName()==TEXT("Plane")) ++Dust;
            }
            TestEqual(TEXT("Debris follows effects setting"),Fragments,Reduced?0:24);
            TestEqual(TEXT("Dust follows effects setting"),Dust,Reduced?0:6);
            Tick(1.f);
            TestEqual(TEXT("Particle burst retired"),FX->Active,0);
        }
        if(!FX) continue;
        for(uint8 Cue:{uint8(E::EMP),uint8(E::Conc),RelayBlast::Disarm}){
            State->ShowOrdnance(At,Cue,false);
            Tick(.08f);
            TestEqual(TEXT("Special cues keep their own geometry"),Rings(),Reduced?0:Cue==RelayBlast::Disarm?1:3);
            TestEqual(TEXT("No conventional burst on special cues"),FX->Active,0);
            Tick(1.f);
            TestEqual(TEXT("Cue retired"),Rings(),0);
        }
    }
    if(FX){
        Viewer->bReduced=false;
        Viewer->EffectsPreset=1;
        for(int32 I=0;I<4;++I)
            State->ShowOrdnance(At+FVector((I&1)*100.,(I>>1)*100.,0.),uint8(E::MIRV),true);
        Tick(.08f);
        TestEqual(TEXT("Concurrent MIRV child bursts"),FX->Active,4);
        TestEqual(TEXT("No rings on overlapping MIRV bursts"),Rings(),0);
        Tick(1.f);
        TestEqual(TEXT("Concurrent child bursts retired"),FX->Active,0);
    }
    return !HasAnyErrors();
}
#endif
