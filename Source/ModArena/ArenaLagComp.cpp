#include "ArenaLagComp.h"
#include "Core/ArenaLog.h"
#include "Core/ArenaRunner.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Engine/World.h"

void FArenaLagComp::FTrack::Push(double Time, const FVector& Location, const FRotator& Rotation, uint16 Life)
{
    if (Count > 0)
    {
        const FSample& Latest = Samples[(Head + HistoryCapacity - 1) % HistoryCapacity];
        if (Latest.Life != Life || Time < Latest.Time)
        {
            Reset();
        }
        else if (Time <= Latest.Time + 1e-4)
        {
            Samples[(Head + HistoryCapacity - 1) % HistoryCapacity] = { Time, Location, Rotation, Life };
            return;
        }
    }
    Samples[Head] = { Time, Location, Rotation, Life };
    Head = (Head + 1) % HistoryCapacity;
    if (Count < HistoryCapacity) ++Count;
}

bool FArenaLagComp::FTrack::Sample(double TargetTime, uint16 RequiredLife, FVector& OutLocation, FRotator& OutRotation) const
{
    if (Count <= 0) return false;
    const int32 OldestIndex = (Head + HistoryCapacity - Count) % HistoryCapacity;
    const int32 NewestIndex = (Head + HistoryCapacity - 1) % HistoryCapacity;
    const FSample& Newest = Samples[NewestIndex];
    if (Newest.Life != RequiredLife) return false;
    if (TargetTime >= Newest.Time) return false;

    // Walk backward from newest to oldest to bracket TargetTime.
    int32 PrevIdx = NewestIndex;
    for (int32 Step = 1; Step < Count; ++Step)
    {
        const int32 CurrIdx = (Head + HistoryCapacity - 1 - Step) % HistoryCapacity;
        const FSample& Newer = Samples[PrevIdx];
        const FSample& Older = Samples[CurrIdx];
        if (Older.Life != RequiredLife) return false;
        if (Older.Time <= TargetTime)
        {
            // Reject teleports / large discontinuities so we never smear a hitbox across the arena.
            if (FVector::DistSquared(Older.Location, Newer.Location) > 400.0 * 400.0)
            {
                OutLocation = Newer.Location;
                OutRotation = Newer.Rotation;
                return true;
            }
            const double Span = Newer.Time - Older.Time;
            const double Alpha = Span > 1e-6 ? FMath::Clamp((TargetTime - Older.Time) / Span, 0.0, 1.0) : 1.0;
            OutLocation = FMath::Lerp(Older.Location, Newer.Location, Alpha);
            OutRotation = FQuat::Slerp(Older.Rotation.Quaternion(), Newer.Rotation.Quaternion(), Alpha).Rotator();
            return true;
        }
        PrevIdx = CurrIdx;
    }

    const FSample& Oldest = Samples[OldestIndex];
    // Never extrapolate backward before the runner's earliest recorded pose in this life.
    if (Oldest.Life != RequiredLife || (Oldest.Time - TargetTime) > 0.02) return false;
    OutLocation = Oldest.Location;
    OutRotation = Oldest.Rotation;
    return true;
}

void FArenaLagComp::Record(double ServerTime, const TArray<TObjectPtr<AArenaRunner>>& Players)
{
    for (auto It = Tracks.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid()) It.RemoveCurrent();
    }
    for (const TObjectPtr<AArenaRunner>& Entry : Players)
    {
        const AArenaRunner* Runner = Entry.Get();
        if (!IsValid(Runner)) continue;
        if (Runner->Health <= 0 || Runner->Frozen || Runner->IsHidden())
        {
            Tracks.Remove(Runner);
            continue;
        }
        Tracks.FindOrAdd(Runner).Push(ServerTime, Runner->GetActorLocation(), Runner->GetActorRotation(), Runner->Wounds.Life);
    }
}

void FArenaLagComp::Clear(const AArenaRunner* Runner)
{
    if (Runner) Tracks.Remove(Runner);
}

double FArenaLagComp::RewindSeconds(const AArenaRunner* Shooter)
{
    if (!IsValid(Shooter) || Shooter->IsLocallyControlled()) return 0.0;
    const AArenaPlayer* Card = Shooter->Scorecard();
    if (!Card || Card->IsABot()) return 0.0;
    const double PingMs = double(Card->GetPingInMilliseconds());
    if (!FMath::IsFinite(PingMs) || PingMs <= 0.0) return 0.0;
    return FMath::Clamp(0.5 * PingMs * 0.001, 0.0, MaxRewindSeconds);
}

bool FArenaLagComp::IsHeadHit(const FHitResult& Hit)
{
    if (!Hit.BoneName.IsNone()) return Hit.BoneName == TEXT("head");
    const AArenaRunner* Target = Cast<AArenaRunner>(Hit.GetActor());
    if (!Target || !Hit.bBlockingHit || Hit.bStartPenetrating) return false;
    const UCapsuleComponent* Capsule = Target->GetCapsuleComponent();
    if (!Capsule || Hit.GetComponent() != Capsule) return false;
    // Runner eyes are 66 cm above center on an 88 cm half-height capsule.
    // Fall back only on unresolved capsule contacts at or above eye level.
    const double Height = FVector::DotProduct(FVector(Hit.ImpactPoint) - Capsule->GetComponentLocation(), Capsule->GetUpVector());
    return Height >= Capsule->GetScaledCapsuleHalfHeight() * (66.0 / 88.0);
}

void FArenaLagComp::RefineRunnerHit(const FVector& Start, const FVector& End, const ACharacter* Source, FHitResult& Hit)
{
    if (!Hit.bBlockingHit) return;
    AArenaRunner* Target = Cast<AArenaRunner>(Hit.GetActor());
    if (!IsValid(Target) || Target == Source) return;
    USkeletalMeshComponent* Mesh = Target->GetMesh();
    if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Mesh->GetPhysicsAsset()) return;
    if (Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision) return;

    FHitResult BoneHit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaBoneTrace), false, Source);
    if (Mesh->LineTraceComponent(BoneHit, Start, End, Query) && BoneHit.bBlockingHit && !BoneHit.BoneName.IsNone())
    {
        Hit.BoneName = BoneHit.BoneName;
        Hit.ImpactPoint = BoneHit.ImpactPoint;
        Hit.ImpactNormal = BoneHit.ImpactNormal;
        Hit.Location = BoneHit.Location;
        Hit.Distance = BoneHit.Distance;
        Hit.Component = Mesh;
    }
}

FArenaLagComp::FScope::FScope(FArenaLagComp* Comp, double ServerTime, const AArenaRunner* Shooter,
                              const TArray<TObjectPtr<AArenaRunner>>& Players, double ExplicitRewind)
{
    if (!Comp || !IsValid(Shooter)) return;
    const double Rewind = ExplicitRewind >= 0.0 ? FMath::Clamp(ExplicitRewind, 0.0, MaxRewindSeconds) : RewindSeconds(Shooter);
    if (Rewind <= 0.004) return;
    const double TargetTime = ServerTime - Rewind;
    for (const TObjectPtr<AArenaRunner>& Entry : Players)
    {
        AArenaRunner* Target = Entry.Get();
        if (!IsValid(Target) || Target == Shooter || Target->Health <= 0 || Target->Frozen || Target->IsHidden()) continue;
        const FTrack* Track = Comp->Tracks.Find(Target);
        if (!Track) continue;
        FVector RewoundLoc;
        FRotator RewoundRot;
        if (!Track->Sample(TargetTime, Target->Wounds.Life, RewoundLoc, RewoundRot)) continue;
        const FVector OriginalLoc = Target->GetActorLocation();
        const FRotator OriginalRot = Target->GetActorRotation();
        if (OriginalLoc.Equals(RewoundLoc, 0.1) && OriginalRot.Equals(RewoundRot, 0.1)) continue;
        Saved.Add({ Target, OriginalLoc, OriginalRot });
        Target->SetActorLocationAndRotation(RewoundLoc, RewoundRot, false, nullptr, ETeleportType::TeleportPhysics);
    }
}

FArenaLagComp::FScope::~FScope()
{
    for (const FBackup& Entry : Saved)
    {
        if (AArenaRunner* Target = Entry.Runner.Get())
        {
            Target->SetActorLocationAndRotation(Entry.Location, Entry.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaLagCompTest, "ModArena.Net.LagComp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaLagCompTest::RunTest(const FString&)
{
    FArenaLagComp::FTrack Track;
    // Simulate a runner strafing at 800 cm/s over 0.40s at 50 Hz.
    for (int32 I = 0; I <= 20; ++I)
    {
        const double T = 10.0 + I * 0.02;
        Track.Push(T, FVector(I * 16.0, 0.0, 92.0), FRotator(0.0, I * 2.0, 0.0), 1);
    }
    FVector Loc;
    FRotator Rot;
    // Halfway between t=10.20 (X=160) and t=10.22 (X=176) -> X=168.
    TestTrue(TEXT("interpolates midpoint linearly"),
        Track.Sample(10.21, 1, Loc, Rot) && Loc.Equals(FVector(168.0, 0.0, 92.0), 0.05) && FMath::IsNearlyEqual(Rot.Yaw, 21.0, 0.1));
    // Rewind cap respects exact boundary.
    TestTrue(TEXT("samples at 250ms rewind"),
        Track.Sample(10.40 - FArenaLagComp::MaxRewindSeconds, 1, Loc, Rot) && Loc.Equals(FVector(120.0, 0.0, 92.0), 0.05));
    // Future timestamps return false (stay at live server pose).
    TestFalse(TEXT("future timestamp uses live pose"), Track.Sample(10.45, 1, Loc, Rot));
    // Respawn / life change never interpolates across lives.
    TestFalse(TEXT("mismatched life rejected"), Track.Sample(10.21, 2, Loc, Rot));
    Track.Push(10.42, FVector(-1000.0, 0.0, 92.0), FRotator::ZeroRotator, 2);
    TestFalse(TEXT("prior life history cleared on respawn"), Track.Sample(10.21, 2, Loc, Rot));
    // Teleport discontinuity (>400 cm in one step) does not smear hitbox across arena.
    Track.Reset();
    Track.Push(20.0, FVector(0.0, 0.0, 92.0), FRotator::ZeroRotator, 3);
    Track.Push(20.02, FVector(900.0, 0.0, 92.0), FRotator::ZeroRotator, 3);
    TestTrue(TEXT("teleport clamps to post-teleport pose"),
        Track.Sample(20.01, 3, Loc, Rot) && Loc.Equals(FVector(900.0, 0.0, 92.0), 0.05));
    // Ring buffer wraparound beyond HistoryCapacity.
    Track.Reset();
    for (int32 I = 0; I < FArenaLagComp::HistoryCapacity + 10; ++I)
    {
        Track.Push(30.0 + I * 0.01, FVector(I * 10.0, 0.0, 92.0), FRotator::ZeroRotator, 4);
    }
    TestTrue(TEXT("ring buffer wraparound preserves recent history"),
        Track.Sample(30.0 + (FArenaLagComp::HistoryCapacity + 4.5) * 0.01, 4, Loc, Rot) &&
        Loc.Equals(FVector((FArenaLagComp::HistoryCapacity + 4.5) * 10.0, 0.0, 92.0), 0.05));

    // Live-world 100 ms simulated RTT (50 ms half-RTT) moving-target trace at 820 cm/s + wall occlusion + 250 ms clamp.
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("LagComp test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AArenaRunner* Shooter = World->SpawnActor<AArenaRunner>(FVector(0.0, 0.0, 92.0), FRotator::ZeroRotator, Spawn);
    AArenaRunner* Target = World->SpawnActor<AArenaRunner>(FVector(800.0, 0.0, 92.0), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Shooter"), Shooter) || !TestNotNull(TEXT("Target"), Target)) return false;
    Shooter->Health = 100;
    Target->Health = 100;
    Target->Wounds.Life = 1;
    TArray<TObjectPtr<AArenaRunner>> Roster = { Shooter, Target };

    FArenaLagComp Comp;
    // Target strafes +Y at 820 cm/s from t=1.00..1.30 (246 cm total travel).
    constexpr double Speed = 820.0;
    for (int32 I = 0; I <= 15; ++I)
    {
        const double T = 1.0 + I * 0.02;
        Target->SetActorLocationAndRotation(FVector(800.0, (T - 1.0) * Speed, 92.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
        Comp.Record(T, Roster);
    }
    const FVector LiveLoc = Target->GetActorLocation(); // Y = 246.0 cm at t = 1.30s
    // At 100 ms RTT (0.05s half-RTT), shooter aims at where target was at t=1.25s -> Y = 205.0 cm.
    const FVector AimAt100Ms(800.0, 0.25 * Speed, 92.0);
    const FVector Start(0.0, AimAt100Ms.Y, 92.0);
    const FVector End(1200.0, AimAt100Ms.Y, 92.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(LagCompTest), false, Shooter);

    FHitResult NoRewindHit;
    World->LineTraceSingleByChannel(NoRewindHit, Start, End, ECC_Visibility, Query);
    TestTrue(TEXT("uncompensated 100ms RTT shot misses 820cm/s strafer"), !NoRewindHit.bBlockingHit || NoRewindHit.GetActor() != Target);

    {
        FArenaLagComp::FScope Rewind(&Comp, 1.30, Shooter, Roster, 0.05);
        TestTrue(TEXT("100ms RTT rewind scope active"), Rewind.Active());
        FHitResult RewoundHit;
        World->LineTraceSingleByChannel(RewoundHit, Start, End, ECC_Visibility, Query);
        TestTrue(TEXT("100ms RTT rewound hitscan connects on moving target"), RewoundHit.bBlockingHit && RewoundHit.GetActor() == Target);
        TestFalse(TEXT("Center capsule contact stays a body hit"), FArenaLagComp::IsHeadHit(RewoundHit));
        FHitResult HighHit;
        const FVector Above(0., 0., 70.);
        World->LineTraceSingleByChannel(HighHit, Start + Above, End + Above, ECC_Visibility, Query);
        TestTrue(TEXT("Upper capsule fallback uses rewound pose"), HighHit.GetActor() == Target && FArenaLagComp::IsHeadHit(HighHit));
        HighHit.BoneName = TEXT("upperarm_l");
        TestFalse(TEXT("Actual limb bone overrides capsule fallback"), FArenaLagComp::IsHeadHit(HighHit));
        RewoundHit.BoneName = TEXT("head");
        TestTrue(TEXT("Actual head bone overrides capsule fallback"), FArenaLagComp::IsHeadHit(RewoundHit));
    }
    TestTrue(TEXT("target pose restored cleanly after rewind scope"), Target->GetActorLocation().Equals(LiveLoc, 0.1));

    // Excessive latency (800 ms RTT / 0.40s explicit rewind) clamps strictly to MaxRewindSeconds (0.25s -> t=1.05s, Y=41 cm).
    {
        FArenaLagComp::FScope Clamped(&Comp, 1.30, Shooter, Roster, 0.40);
        const FVector ClampedPos(800.0, 0.05 * Speed, 92.0);
        TestTrue(TEXT("400ms rewind clamps cleanly to 250ms max"), Target->GetActorLocation().Equals(ClampedPos, 0.5));
        FHitResult ClampedHit;
        World->LineTraceSingleByChannel(ClampedHit, FVector(0.0, ClampedPos.Y, 92.0), FVector(1200.0, ClampedPos.Y, 92.0), ECC_Visibility, Query);
        TestTrue(TEXT("clamped 250ms pose receives valid hit"), ClampedHit.bBlockingHit && ClampedHit.GetActor() == Target);
    }

    // Solid world geometry between shooter and rewound target always blocks the shot.
    AActor* Wall = World->SpawnActor<AActor>(FVector(400.0, AimAt100Ms.Y, 92.0), FRotator::ZeroRotator, Spawn);
    auto* Box = NewObject<UBoxComponent>(Wall);
    Box->InitBoxExtent(FVector(20.0, 200.0, 200.0));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetRootComponent(Box);
    Box->RegisterComponent();
    Wall->SetActorLocation(FVector(400.0, AimAt100Ms.Y, 92.0));
    {
        FArenaLagComp::FScope Occluded(&Comp, 1.30, Shooter, Roster, 0.05);
        FHitResult WallHit;
        World->LineTraceSingleByChannel(WallHit, Start, End, ECC_Visibility, Query);
        TestTrue(TEXT("world wall always blocks rewound hitscan shot"), WallHit.bBlockingHit && WallHit.GetActor() == Wall);
        TestFalse(TEXT("Wall cannot be a capsule head contact"), FArenaLagComp::IsHeadHit(WallHit));
    }

    return !HasAnyErrors();
}
#endif
