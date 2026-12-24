#include "RelayBuildables.h"
#include "RelayMode.h"
#include "../ArenaGear.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

namespace
{
struct FBuildMesh
{
    TArray<FVector> V, N;
    TArray<int32> T;
    TArray<FVector2D> UV;
    TArray<FLinearColor> C;

    void AddBox(const FVector& Center, const FVector& Half, const FLinearColor& Col)
    {
        const FVector P[8] = {
            Center + FVector(-Half.X, -Half.Y, -Half.Z), Center + FVector(Half.X, -Half.Y, -Half.Z),
            Center + FVector(Half.X, Half.Y, -Half.Z),   Center + FVector(-Half.X, Half.Y, -Half.Z),
            Center + FVector(-Half.X, -Half.Y, Half.Z),  Center + FVector(Half.X, -Half.Y, Half.Z),
            Center + FVector(Half.X, Half.Y, Half.Z),    Center + FVector(-Half.X, Half.Y, Half.Z),
        };
        auto Quad = [&](int32 A, int32 B, int32 D, int32 E) {
            const FVector Norm = FVector::CrossProduct(P[B] - P[A], P[D] - P[A]).GetSafeNormal();
            const int32 Base = V.Num();
            V.Add(P[A]); V.Add(P[B]); V.Add(P[D]); V.Add(P[E]);
            for (int32 I = 0; I < 4; ++I) { N.Add(Norm); C.Add(Col); }
            UV.Add({0,0}); UV.Add({1,0}); UV.Add({1,1}); UV.Add({0,1});
            T.Add(Base); T.Add(Base + 1); T.Add(Base + 2);
            T.Add(Base); T.Add(Base + 2); T.Add(Base + 3);
        };
        Quad(4,5,6,7); Quad(3,2,1,0); Quad(1,2,6,5); Quad(3,0,4,7); Quad(2,3,7,6); Quad(0,1,5,4);
    }

    void Apply(UProceduralMeshComponent* Comp, int32 Section) const
    {
        TArray<FProcMeshTangent> Tangents;
        Comp->CreateMeshSection_LinearColor(Section, V, T, N, UV, C, Tangents, false);
    }
};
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

ARelayBuildable* ARelayBuildable::Deploy(UWorld* World, ARelayRunner* Engineer, ERelayBuildKind InKind, const FVector& At, float Yaw)
{
    if (!World || World->GetNetMode() == NM_Client || !Engineer || !Engineer->Scorecard()) return nullptr;
    const int32 Cost = MetalCost(InKind);
    if (Engineer->Metal < Cost) return nullptr;
    const int32 OwnerId = Engineer->Scorecard()->GetPlayerId();

    // Replace any existing buildable of the same kind owned by this Engineer.
    for (TActorIterator<ARelayBuildable> It(World); It; ++It)
    {
        if (It->OwnerPlayerId == OwnerId && It->Kind == InKind)
        {
            It->Destroy();
        }
    }

    FHitResult Floor;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(RelayBuildFloor), false, Engineer);
    FVector PlaceAt = At;
    if (World->LineTraceSingleByChannel(Floor, At + FVector(0, 0, 80), At - FVector(0, 0, 220), ECC_Visibility, Q))
        PlaceAt = FVector(Floor.ImpactPoint) + FVector(0, 0, InKind == ERelayBuildKind::TeleEntrance || InKind == ERelayBuildKind::TeleExit ? 10. : 44.);

    auto* Obj = World->SpawnActor<ARelayBuildable>(PlaceAt, FRotator(0.f, Yaw, 0.f));
    if (!Obj) return nullptr;
    Obj->Kind = InKind;
    Obj->Team = Engineer->Scorecard()->Team;
    Obj->OwnerPlayerId = OwnerId;
    Obj->Builder = Engineer;
    Obj->Level = 1;
    Obj->MaxHealth = 150;
    Obj->Health = 150;
    Obj->TurretYaw = Yaw;
    if (InKind == ERelayBuildKind::TeleEntrance || InKind == ERelayBuildKind::TeleExit)
        Obj->HitBox->SetBoxExtent(FVector(42.f, 42.f, 12.f));

    Engineer->Metal = FMath::Max(0, Engineer->Metal - Cost);
    Engineer->ForceNetUpdate();
    Obj->ForceNetUpdate();
    return Obj;
}

bool ARelayBuildable::ApplyWrench(ARelayRunner* Engineer)
{
    if (!HasAuthority() || !Engineer || !Engineer->Scorecard() || Engineer->Scorecard()->Team != Team) return false;
    bool bChanged = false;
    if (Health < MaxHealth && Engineer->Metal >= 15)
    {
        Health = FMath::Min(MaxHealth, Health + 35);
        Engineer->Metal = FMath::Max(0, Engineer->Metal - 15);
        bChanged = true;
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
        if (auto* State = GetWorld()->GetGameState<AArenaState>())
        {
            if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
            {
                Pool->PlayExplosion(GetActorLocation(), 0.85f, ArenaTimbre::EBlast::Comet);
                Pool->EmitShockwave(GetActorLocation(), FLinearColor(1.f, .46f, .08f), 180.f, 0.35f, false);
            }
        }
        if (auto* Shooter = Cast<AArenaRunner>(InstigatorChar); Shooter && Shooter->IsPlayerControlled())
            Shooter->ClientMedal(TEXT("BUILDING DESTROYED"), TEXT("ENGINEER STRUCTURE DOWN"), 0);
        Destroy();
        return;
    }
    ForceNetUpdate();
}

void ARelayBuildable::RebuildVisual(AArenaState* State)
{
    if (!State || !State->Alloy || GetNetMode() == NM_DedicatedServer) return;
    if (!Visual)
    {
        Visual = NewObject<UProceduralMeshComponent>(this);
        Visual->SetMobility(EComponentMobility::Movable);
        Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Visual->SetCastShadow(true);
        Visual->SetupAttachment(HitBox);
        Visual->RegisterComponent();
    }
    BuiltVisualLevel = Level;
    const FLinearColor TeamCol = Team == 0 ? FLinearColor(.92f, .16f, .10f) : FLinearColor(.12f, .54f, 1.f);
    const FLinearColor Steel(.16f, .19f, .22f);
    const FLinearColor GlowCol = Kind == ERelayBuildKind::TeleEntrance ? FLinearColor(.14f, 1.f, .62f)
        : Kind == ERelayBuildKind::TeleExit ? FLinearColor(1.f, .76f, .12f) : TeamCol;

    FBuildMesh BaseM, AccentM;
    if (Kind == ERelayBuildKind::Sentry)
    {
        // Tripod legs + central chassis
        BaseM.AddBox({0, 0, -28}, {26, 26, 12}, Steel);
        BaseM.AddBox({0, 0, 0}, {18, 18, 22}, Steel);
        // Rotating head + barrels scaled by Level 1/2/3
        AccentM.AddBox({4, 0, 20}, {22, 18, 14}, TeamCol);
        BaseM.AddBox({34, 0, 20}, {18, 5, 5}, Steel);
        if (Level >= 2)
        {
            BaseM.AddBox({36, -15, 20}, {20, 4, 4}, Steel);
            BaseM.AddBox({36, 15, 20}, {20, 4, 4}, Steel);
        }
        if (Level >= 3)
        {
            AccentM.AddBox({4, 0, 38}, {18, 22, 10}, TeamCol);
        }
    }
    else if (Kind == ERelayBuildKind::Dispenser)
    {
        BaseM.AddBox({0, 0, 0}, {26, 20, 40}, Steel);
        AccentM.AddBox({0, 0, 12}, {28, 22, 16}, TeamCol);
    }
    else
    {
        // Flat glowing teleporter pad
        BaseM.AddBox({0, 0, -2}, {40, 40, 6}, Steel);
        AccentM.AddBox({0, 0, 5}, {30, 30, 3}, GlowCol);
    }

    BaseM.Apply(Visual, 0);
    AccentM.Apply(Visual, 1);
    if (auto* Mat0 = UMaterialInstanceDynamic::Create(State->Alloy, Visual))
    {
        Mat0->SetVectorParameterValue(TEXT("Tint"), Steel);
        Mat0->SetScalarParameterValue(TEXT("Metal"), 0.85f);
        Mat0->SetScalarParameterValue(TEXT("Rough"), 0.35f);
        Mat0->SetScalarParameterValue(TEXT("Glow"), 0.f);
        Visual->SetMaterial(0, Mat0);
    }
    if (auto* Mat1 = UMaterialInstanceDynamic::Create(State->Alloy, Visual))
    {
        Mat1->SetVectorParameterValue(TEXT("Tint"), GlowCol);
        Mat1->SetScalarParameterValue(TEXT("Metal"), 0.45f);
        Mat1->SetScalarParameterValue(TEXT("Rough"), 0.25f);
        Mat1->SetScalarParameterValue(TEXT("Glow"), Kind >= ERelayBuildKind::TeleEntrance ? 5.f : 1.5f);
        Visual->SetMaterial(1, Mat1);
    }
}

void ARelayBuildable::TickSentry(float Dt, AArenaState* State)
{
    auto* Mode = GetWorld()->GetAuthGameMode<ARelayMode>();
    if (!Mode || State->Winner >= 0 || State->bLobbyOpen) return;
    ActionCooldown = FMath::Max(0.f, ActionCooldown - Dt);
    RocketCooldown = FMath::Max(0.f, RocketCooldown - Dt);

    const FVector Muzzle = GetActorLocation() + FVector(0, 0, 22);
    AArenaRunner* Best = nullptr;
    double BestDistSq = 1800. * 1800.;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(SentryLOS), false, this);
    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || Cand->Frozen || Cand->ProtectedNow() || !Cand->Scorecard()) continue;
        if (Cand->Scorecard()->Team == Team) continue;
        // Disguised or feigning Spies fool Enemy Sentry Guns!
        if (const auto* RC = Cast<ARelayRunner>(Cand); RC && (RC->bFeigning || RC->DisguiseTeam == Team)) continue;
        const double D2 = FVector::DistSquared(Muzzle, Cand->GetActorLocation());
        if (D2 >= BestDistSq) continue;
        FHitResult Hit;
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, Cand->GetActorLocation(), ECC_Visibility, Q) || Hit.GetActor() == Cand)
        {
            Best = Cand;
            BestDistSq = D2;
        }
    }
    if (!Best)
    {
        TurretYaw = FMath::Fmod(TurretYaw + 45.f * Dt, 360.f);
        return;
    }
    const FVector Aim = (Best->GetActorLocation() - Muzzle).GetSafeNormal();
    TurretYaw = float(Aim.Rotation().Yaw);
    if (ActionCooldown <= 0.f)
    {
        ActionCooldown = Level >= 2 ? 0.13f : 0.26f;
        FHitResult Hit;
        Hit.bBlockingHit = true;
        Hit.ImpactPoint = Best->GetActorLocation();
        Hit.ImpactNormal = -Aim;
        Hit.TraceStart = Muzzle;
        Mode->HurtPlayer(Best, 14, Builder.Get(), &Hit, false, false);
        if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
            Pool->PresentPulse(Builder.Get(), Muzzle, Best->GetActorLocation(), -Aim, false, 8);
    }
    if (Level >= 3 && RocketCooldown <= 0.f)
    {
        RocketCooldown = 2.6f;
        FHitResult Hit;
        Hit.bBlockingHit = true;
        Hit.ImpactPoint = Best->GetActorLocation();
        Hit.ImpactNormal = -Aim;
        Mode->HurtPlayer(Best, 65, Builder.Get(), &Hit, true, true, false, EArenaFatalSource::Explosion);
        if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
        {
            Pool->PlayExplosion(Best->GetActorLocation(), 0.7f, ArenaTimbre::EBlast::Standard);
            Pool->PresentPulse(Builder.Get(), Muzzle + FVector(0, 0, 16), Best->GetActorLocation(), -Aim, true, 3);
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
    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || !Cand->Scorecard() || Cand->Scorecard()->Team != Team) continue;
        if (FVector::DistSquared(At, Cand->GetActorLocation()) > 260. * 260.) continue;
        if (Cand->Health < 100)
        {
            Cand->Health = FMath::Min(100, Cand->Health + 10);
            Cand->ForceNetUpdate();
        }
        if (auto* RC = Cast<ARelayRunner>(Cand); RC && RC->RelayRole == Relay::Engineer && RC->Metal < 200)
        {
            RC->Metal = FMath::Min(200, RC->Metal + 25);
            RC->ForceNetUpdate();
        }
    }
}

void ARelayBuildable::TickTeleporter(float Dt, AArenaState* State)
{
    if (Kind != ERelayBuildKind::TeleEntrance) return;
    auto* Mode = GetWorld()->GetAuthGameMode<ARelayMode>();
    if (!Mode || State->Winner >= 0 || State->bLobbyOpen) return;
    TeleCooldown = FMath::Max(0.f, TeleCooldown - Dt);
    if (TeleCooldown > 0.f) return;

    ARelayBuildable* ExitPad = nullptr;
    for (TActorIterator<ARelayBuildable> It(GetWorld()); It; ++It)
    {
        if (It->OwnerPlayerId == OwnerPlayerId && It->Kind == ERelayBuildKind::TeleExit && It->Health > 0)
        {
            ExitPad = *It;
            break;
        }
    }
    if (!ExitPad) return;

    const FVector InAt = GetActorLocation();
    const FVector OutAt = ExitPad->GetActorLocation() + FVector(0, 0, 96);
    for (AArenaRunner* Cand : Mode->Players)
    {
        if (!IsValid(Cand) || Cand->Health <= 0 || !Cand->Scorecard() || Cand->Scorecard()->Team != Team) continue;
        if (FVector::DistSquared(InAt, Cand->GetActorLocation()) > 95. * 95.) continue;
        // Telefrag any enemy standing on the exit pad!
        for (AArenaRunner* Enemy : Mode->Players)
        {
            if (IsValid(Enemy) && Enemy != Cand && Enemy->Health > 0 && Enemy->Scorecard() && Enemy->Scorecard()->Team != Team &&
                FVector::DistSquared(Enemy->GetActorLocation(), OutAt) < 105. * 105.)
            {
                Mode->HurtPlayer(Enemy, 500, Cand, nullptr, true, true, true, EArenaFatalSource::Explosion);
            }
        }
        Cand->SetActorLocation(OutAt, false, nullptr, ETeleportType::TeleportPhysics);
        Cand->Feedback(11);
        TeleCooldown = 5.0f;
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
        if (State->bLobbyOpen || State->Winner >= 0 || !Builder.IsValid() || Builder->RelayRole != Relay::Engineer)
        {
            Destroy();
            return;
        }
        if (Kind == ERelayBuildKind::Sentry) TickSentry(Dt, State);
        else if (Kind == ERelayBuildKind::Dispenser) TickDispenser(Dt, State);
        else TickTeleporter(Dt, State);
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        if (!Visual || BuiltVisualLevel != Level) RebuildVisual(State);
        if (Visual && Kind == ERelayBuildKind::Sentry)
            SetActorRotation(FRotator(0.f, TurretYaw, 0.f));
    }
}
