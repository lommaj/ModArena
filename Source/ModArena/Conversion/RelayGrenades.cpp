#include "RelayGrenades.h"
#include "RelayMode.h"
#include "RelayBuildables.h"
#include "../ArenaGear.h"
#include "../ArenaBlastContact.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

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
    if (!Mode || !State) return;

    const FLinearColor Tint = InKind == ERelayGrenadeKind::Conc ? FLinearColor(.12f, .92f, 1.f)
        : InKind == ERelayGrenadeKind::EMP ? FLinearColor(.62f, .24f, 1.f)
        : InKind == ERelayGrenadeKind::Napalm ? FLinearColor(1.f, .38f, .04f)
        : FLinearColor(1.f, .54f, .08f);
    const float Radius = InKind == ERelayGrenadeKind::Conc ? 360.f : InKind == ERelayGrenadeKind::EMP ? 380.f : 320.f;

    if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
    {
        Pool->PlayExplosion(At, bIsChild ? 0.65f : 1.0f, InKind == ERelayGrenadeKind::Conc || InKind == ERelayGrenadeKind::EMP
            ? ArenaTimbre::EBlast::Eclipse : ArenaTimbre::EBlast::Comet);
        Pool->EmitShockwave(At, Tint, Radius, 0.42f, !bIsChild);
    }

    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || Cand->Frozen || !Cand->Scorecard()) continue;
        const double Dist = FVector::Distance(At, Cand->GetActorLocation());
        if (Dist > Radius) continue;
        const bool bSelf = (Cand == Source);
        const bool bAlly = (Cand->Scorecard()->Team == InTeam) && !bSelf;
        if (bAlly) continue;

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
        if (bSelf) continue;
        const double Falloff = 1. - 0.65 * (Dist / Radius);
        if (InKind == ERelayGrenadeKind::Napalm)
        {
            if (auto* RC = Cast<ARelayRunner>(Cand))
            {
                RC->BurningUntil = float(State->GetServerWorldTimeSeconds()) + 5.5f;
                RC->Igniter = Source;
                RC->ForceNetUpdate();
            }
            const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
            Mode->HurtPlayer(Cand, FMath::RoundToInt(42. * Falloff), Source, &Hit, false, true);
        }
        else if (InKind == ERelayGrenadeKind::EMP)
        {
            const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
            Mode->HurtPlayer(Cand, FMath::RoundToInt(75. * Falloff), Source, &Hit, false, true);
        }
        else
        {
            const int32 Peak = bIsChild ? 70 : (InKind == ERelayGrenadeKind::MIRV ? 85 : 110);
            const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
            Mode->HurtPlayer(Cand, FMath::RoundToInt(Peak * Falloff), Source, &Hit, false, true, false, EArenaFatalSource::Explosion);
        }
    }

    // Damage enemy Engineer buildables (EMP deals 180 burst!)
    const int32 BuildDmg = InKind == ERelayGrenadeKind::EMP ? 180 : InKind == ERelayGrenadeKind::Conc ? 0 : 90;
    if (BuildDmg > 0)
    {
        TArray<ARelayBuildable*> Targets;
        for (TActorIterator<ARelayBuildable> It(World); It; ++It)
        {
            if (It->Team != InTeam && FVector::Distance(At, It->GetActorLocation()) <= Radius)
                Targets.Add(*It);
        }
        for (ARelayBuildable* B : Targets) B->ApplyDamage(BuildDmg, Source);
    }

    // MIRV splits into 4 secondary bomblets!
    if (InKind == ERelayGrenadeKind::MIRV && !bIsChild && Source)
    {
        for (int32 I = 0; I < 4; ++I)
        {
            const double Ang = UE_TWO_PI * I / 4. + 0.4;
            const FVector SubDir(FMath::Cos(Ang), FMath::Sin(Ang), 0.75);
            Launch(World, Source, ERelayGrenadeKind::MIRV, At + FVector(0, 0, 18), SubDir, 1.0f, true);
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
        Shell = NewObject<UStaticMeshComponent>(this);
        Shell->SetStaticMesh(State->Sphere);
        Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shell->SetWorldScale3D(FVector(bSubmunition ? 0.14f : 0.20f));
        Shell->SetupAttachment(RootComponent);
        if (auto* MID = UMaterialInstanceDynamic::Create(State->Alloy, Shell))
        {
            const FLinearColor Col = Kind == ERelayGrenadeKind::Conc ? FLinearColor(.12f, .92f, 1.f)
                : Kind == ERelayGrenadeKind::EMP ? FLinearColor(.62f, .24f, 1.f)
                : Kind == ERelayGrenadeKind::Napalm ? FLinearColor(1.f, .38f, .04f) : FLinearColor(1.f, .64f, .10f);
            MID->SetVectorParameterValue(TEXT("Tint"), Col);
            MID->SetScalarParameterValue(TEXT("Glow"), 6.f);
            Shell->SetMaterial(0, MID);
        }
        Shell->RegisterComponent();
    }
}

ARelayDetpipe::ARelayDetpipe()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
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
}

ARelayDetpipe* ARelayDetpipe::Launch(UWorld* World, ARelayRunner* Source, const FVector& At, const FVector& Dir)
{
    if (!World || World->GetNetMode() == NM_Client || !Source || !Source->Scorecard()) return nullptr;
    const int32 Id = Source->Scorecard()->GetPlayerId();
    TArray<ARelayDetpipe*> Owned;
    for (TActorIterator<ARelayDetpipe> It(World); It; ++It)
        if (It->OwnerPlayerId == Id) Owned.Add(*It);
    // Max 8 active sticky detpipes per Demoman (FIFO cap).
    while (Owned.Num() >= 8)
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
    if (!World || World->GetNetMode() == NM_Client || !Owner || !Owner->Scorecard()) return 0;
    const int32 Id = Owner->Scorecard()->GetPlayerId();
    TArray<ARelayDetpipe*> Mines;
    for (TActorIterator<ARelayDetpipe> It(World); It; ++It)
        if (It->OwnerPlayerId == Id) Mines.Add(*It);
    for (ARelayDetpipe* M : Mines) M->Detonate();
    return Mines.Num();
}

void ARelayDetpipe::Detonate()
{
    auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ARelayMode>() : nullptr;
    auto* State = GetWorld() ? GetWorld()->GetGameState<AArenaState>() : nullptr;
    const FVector At = GetActorLocation();
    if (State)
    {
        if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
        {
            Pool->PlayExplosion(At, 0.95f, ArenaTimbre::EBlast::Comet);
            Pool->EmitShockwave(At, FLinearColor(1.f, .52f, .06f), 320.f, 0.4f, true);
        }
    }
    if (Mode)
    {
        for (AArenaRunner* Cand : Mode->Players)
        {
            if (!IsValid(Cand) || Cand->Health <= 0 || Cand->Frozen || !Cand->Scorecard()) continue;
            const double Dist = FVector::Distance(At, Cand->GetActorLocation());
            if (Dist > 320.) continue;
            if (Cand == Thrower.Get())
            {
                // Classic sticky-jump launch for Demoman!
                Mode->BoostFromBlast(Cand, At);
                continue;
            }
            if (Cand->Scorecard()->Team == Team) continue;
            const int32 Dmg = FMath::RoundToInt(115. * (1. - 0.65 * (Dist / 320.)));
            const FHitResult Hit = ArenaBlast::Contact(*Cand, At);
            Mode->HurtPlayer(Cand, Dmg, Thrower.Get(), &Hit, true, true, false, EArenaFatalSource::Explosion);
        }
        TArray<ARelayBuildable*> Builds;
        for (TActorIterator<ARelayBuildable> It(GetWorld()); It; ++It)
            if (It->Team != Team && FVector::Distance(At, It->GetActorLocation()) <= 320.) Builds.Add(*It);
        for (ARelayBuildable* B : Builds) B->ApplyDamage(110, Thrower.Get());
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
        if (State->bLobbyOpen || State->Winner >= 0 || !Thrower.IsValid() || Thrower->RelayRole != Relay::Warden)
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
            if (GetWorld()->SweepSingleByChannel(Hit, At, Next, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(7.f), Q))
            {
                SetActorLocation(FVector(Hit.Location) + FVector(Hit.ImpactNormal) * 3.);
                Velocity = FVector::ZeroVector;
                bStuck = true;
                ForceNetUpdate();
            }
            else SetActorLocation(Next);
        }
    }
    if (GetNetMode() != NM_DedicatedServer && !Shell && State->Sphere && State->Alloy)
    {
        Shell = NewObject<UStaticMeshComponent>(this);
        Shell->SetStaticMesh(State->Sphere);
        Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shell->SetWorldScale3D(FVector(0.22f));
        Shell->SetupAttachment(RootComponent);
        if (auto* MID = UMaterialInstanceDynamic::Create(State->Alloy, Shell))
        {
            MID->SetVectorParameterValue(TEXT("Tint"), Team == 0 ? FLinearColor(1.f, .18f, .06f) : FLinearColor(.12f, .62f, 1.f));
            MID->SetScalarParameterValue(TEXT("Glow"), 7.f);
            Shell->SetMaterial(0, MID);
        }
        Shell->RegisterComponent();
    }
}
