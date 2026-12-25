#include "RelayGrenades.h"
#include "RelayMode.h"
#include "RelayBuildables.h"
#include "../ArenaGear.h"
#include "../ArenaBlastContact.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
    return !World->LineTraceTestByChannel(Origin,Target.GetActorLocation(),ECC_Visibility,Q);
}

namespace RelayBlast
{
constexpr uint8 PipeBurst=5;
constexpr uint8 Disarm=6;
static float Radius(ERelayGrenadeKind Kind)
{
    return Kind==ERelayGrenadeKind::Conc?360.f:Kind==ERelayGrenadeKind::EMP?380.f:320.f;
}

static UStaticMeshComponent* ShellMesh(AActor* Object,AArenaState* State,const TCHAR* Key,
    FLinearColor Color,float Size,float Fallback)
{
    const FString Path=FString::Printf(TEXT("/Game/Pickups/Relay/Crew/SM_Crew_%s.SM_Crew_%s"),Key,Key);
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
    const FLinearColor Tint=Type==ERelayGrenadeKind::Conc?FLinearColor(.12f,.92f,1.f):
        Type==ERelayGrenadeKind::EMP?FLinearColor(.62f,.24f,1.f):
        Type==ERelayGrenadeKind::Napalm?FLinearColor(1.f,.38f,.04f):FLinearColor(1.f,.54f,.08f);
    const bool Energy=Type==ERelayGrenadeKind::Conc || Type==ERelayGrenadeKind::EMP;
    Pool->PlayExplosion(At,bChild?.65f:Kind==RelayBlast::PipeBurst?.95f:1.f,
        Energy?ArenaTimbre::EBlast::Eclipse:ArenaTimbre::EBlast::Comet);
    Pool->EmitShockwave(At,Tint,RelayBlast::Radius(Type),.42f,!bChild);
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
            : Kind == ERelayGrenadeKind::Napalm ? FLinearColor(1.f,.38f,.04f) : FLinearColor(1.f,.64f,.10f);
        Shell=RelayBlast::ShellMesh(this,State,Keys[uint8(Kind)],Col,bSubmunition?.68f:1.f,bSubmunition?.14f:.20f);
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
}
