#include "Conversion/SaltDefusal.h"

void FSaltDefusalState::ResetForRound(int32 InAttackingTeam)
{
    Phase = ESaltCorePhase::Carried;
    Outcome = ESaltDefusalOutcome::None;
    CarrierId = INDEX_NONE;
    DefuserId = INDEX_NONE;
    PlantedSite = INDEX_NONE;
    AttackingTeam = (InAttackingTeam == 1) ? 1 : 0;
    CoreLocation = FVector::ZeroVector;
    PlantProgress = 0.f;
    FuseRemaining = 0.f;
    DefuseProgress = 0.f;
    bDefuserHasKit = false;
    bRoundResolved = false;
}

bool FSaltDefusalState::AssignCarrier(int32 AttackerId, const FVector& AtLocation)
{
    if (bRoundResolved || AttackerId < 0) return false;
    Phase = ESaltCorePhase::Carried;
    CarrierId = AttackerId;
    CoreLocation = AtLocation;
    PlantProgress = 0.f;
    return true;
}

bool FSaltDefusalState::DropCore(int32 PlayerId, const FVector& DropLocation)
{
    if (bRoundResolved || CarrierId != PlayerId) return false;
    if (Phase != ESaltCorePhase::Carried && Phase != ESaltCorePhase::Planting) return false;
    CarrierId = INDEX_NONE;
    Phase = ESaltCorePhase::Dropped;
    CoreLocation = DropLocation;
    PlantProgress = 0.f;
    return true;
}

bool FSaltDefusalState::TryRecoverCore(int32 AttackerId, bool bIsAttacker, bool bAlive, const FVector& AttackerPos)
{
    if (bRoundResolved || !bIsAttacker || !bAlive || AttackerId < 0) return false;
    if (Phase != ESaltCorePhase::Dropped || CarrierId != INDEX_NONE) return false;
    if (FVector::DistSquared2D(AttackerPos, CoreLocation) > FMath::Square(PickupRadiusCm)) return false;
    if (FMath::Abs(AttackerPos.Z - CoreLocation.Z) > 200.0) return false;   // not through the floor between two levels
    CarrierId = AttackerId;
    Phase = ESaltCorePhase::Carried;
    CoreLocation = AttackerPos;
    return true;
}

bool FSaltDefusalState::StepPlant(int32 PlayerId, int32 SiteIndex, bool bHoldingPlant, bool bInsideSite, const FVector& CarrierPos, float Dt)
{
    if (bRoundResolved || CarrierId != PlayerId) return false;
    if (Phase != ESaltCorePhase::Carried && Phase != ESaltCorePhase::Planting) return false;
    CoreLocation = CarrierPos;

    if (!bHoldingPlant || !bInsideSite || (SiteIndex != 0 && SiteIndex != 1))
    {
        PlantProgress = 0.f;
        Phase = ESaltCorePhase::Carried;
        return false;
    }

    Phase = ESaltCorePhase::Planting;
    PlantProgress += FMath::Max(0.f, Dt);
    if (PlantProgress >= PlantDurationSec)
    {
        Phase = ESaltCorePhase::Planted;
        PlantedSite = SiteIndex;
        CarrierId = INDEX_NONE;
        PlantProgress = PlantDurationSec;
        FuseRemaining = DetonationTimerSec;
        DefuseProgress = 0.f;
        bDefuserHasKit = false;
        DefuserId = INDEX_NONE;
        return true;
    }
    return false;
}

ESaltDefusalOutcome FSaltDefusalState::StepRound(
    float Dt,
    bool bRoundClockExpired,
    int32 AliveAttackers,
    int32 AliveDefenders,
    int32 DefuserCandidateId,
    bool bHoldingDefuse,
    const FVector& DefuserPos,
    bool bHasDefuseKit)
{
    if (bRoundResolved)
    {
        return ESaltDefusalOutcome::None; // Single terminal event lock per round.
    }

    const float SafeDt = FMath::Max(0.f, Dt);
    const bool bCorePlanted = (Phase == ESaltCorePhase::Planted || Phase == ESaltCorePhase::Defusing);

    if (!bCorePlanted)
    {
        if (AliveDefenders <= 0 && AliveAttackers > 0)
        {
            bRoundResolved = true;
            Outcome = ESaltDefusalOutcome::AttackersWipe;
            return Outcome;
        }
        if (AliveAttackers <= 0)
        {
            bRoundResolved = true;
            Outcome = ESaltDefusalOutcome::DefendersWipe;
            return Outcome;
        }
        if (bRoundClockExpired)
        {
            bRoundResolved = true;
            Outcome = ESaltDefusalOutcome::DefendersTimeout;
            return Outcome;
        }
        return ESaltDefusalOutcome::None;
    }

    // Post-plant: Eliminating all attackers NEVER ends the round early; the fuse stays live.
    FuseRemaining = FMath::Max(0.f, FuseRemaining - SafeDt);

    const bool bValidDefuser = (DefuserCandidateId >= 0) && bHoldingDefuse && (AliveDefenders > 0)
        && FVector::DistSquared2D(DefuserPos, CoreLocation) <= FMath::Square(DefuseRadiusCm);

    if (bValidDefuser)
    {
        // A replacement starts its own hold, even on an uninterrupted tick.
        if (DefuserId != DefuserCandidateId)
        {
            DefuserId = DefuserCandidateId;
            DefuseProgress = 0.f;
        }
        bDefuserHasKit = bHasDefuseKit;
        Phase = ESaltCorePhase::Defusing;
        DefuseProgress += SafeDt;
    }
    else
    {
        DefuserId = INDEX_NONE;
        DefuseProgress = 0.f;
        bDefuserHasKit = false;
        Phase = ESaltCorePhase::Planted;
    }

    // Require defusal strictly BEFORE server deadline: on exact tie (FuseRemaining <= 0), expiry wins.
    if (FuseRemaining <= 0.f)
    {
        bRoundResolved = true;
        Phase = ESaltCorePhase::Detonated;
        Outcome = ESaltDefusalOutcome::AttackersDetonated;
        return Outcome;
    }
    if (Phase == ESaltCorePhase::Defusing && DefuseProgress >= RequiredDefuseSeconds())
    {
        bRoundResolved = true;
        Phase = ESaltCorePhase::Defused;
        Outcome = ESaltDefusalOutcome::DefendersDefused;
        return Outcome;
    }

    return ESaltDefusalOutcome::None;
}

int32 FSaltDefusalState::WinningTeam() const
{
    switch (Outcome)
    {
    case ESaltDefusalOutcome::AttackersDetonated:
    case ESaltDefusalOutcome::AttackersWipe:
        return AttackingTeam;
    case ESaltDefusalOutcome::DefendersDefused:
    case ESaltDefusalOutcome::DefendersWipe:
    case ESaltDefusalOutcome::DefendersTimeout:
        return 1 - AttackingTeam;
    default:
        return INDEX_NONE;
    }
}

int32 FSaltDefusalState::ProgressPercent() const
{
    if (Phase == ESaltCorePhase::Planting)
    {
        return FMath::Clamp(FMath::RoundToInt(PlantProgress / PlantDurationSec * 100.f), 0, 100);
    }
    if (Phase == ESaltCorePhase::Defusing)
    {
        return FMath::Clamp(FMath::RoundToInt(DefuseProgress / RequiredDefuseSeconds() * 100.f), 0, 99);
    }
    return 0;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltDefuseOwnershipTest,
    "ModArena.Salt.DefuseOwnership",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSaltDefuseOwnershipTest::RunTest(const FString&)
{
    using Result = ESaltDefusalOutcome;
    const FVector Site(19., 23., 0.);
    FSaltDefusalState State;
    auto Plant = [&]()
    {
        State.ResetForRound(0);
        State.AssignCarrier(10, Site);
        return State.StepPlant(10, 0, true, true, Site, FSaltDefusalState::PlantDurationSec);
    };
    auto Hold = [&](float Dt, int32 Id, bool Kit)
    {
        return State.StepRound(Dt, false, 1, 2, Id, true, Site, Kit);
    };
    if (!TestTrue(TEXT("Plant for progress comparison"), Plant())) return false;
    TestEqual(TEXT("Standard still holding"), Hold(2.5f, 20, false), Result::None);
    TestEqual(TEXT("Standard quarter"), State.ProgressPercent(), 25);
    TestEqual(TEXT("Standard not finished at five seconds"), Hold(2.5f, 20, false), Result::None);
    TestEqual(TEXT("Standard halfway"), State.ProgressPercent(), 50);
    TestTrue(TEXT("Active defender wins either order"),
        State.PreferDefuser(20, 21) && !State.PreferDefuser(21, 20) &&
        State.PreferDefuser(21, INDEX_NONE) && !State.PreferDefuser(INDEX_NONE, INDEX_NONE));
    TestEqual(TEXT("Standard just short"), Hold(4.96875f, 20, false), Result::None);
    TestEqual(TEXT("No early completion indication"), State.ProgressPercent(), 99);
    TestEqual(TEXT("Standard completes at ten seconds"), Hold(.03125f, 20, false), Result::DefendersDefused);

    if (!TestTrue(TEXT("Plant for direct replacement"), Plant())) return false;
    TestEqual(TEXT("First defender past five seconds"), Hold(5.25f, 20, false), Result::None);
    TestEqual(TEXT("Kit cannot finish someone else's hold"), Hold(.25f, 21, true), Result::None);
    TestTrue(TEXT("New owner starts from zero"), State.DefuserId == 21 &&
        State.DefuseProgress == .25f && State.ProgressPercent() == 5);
    TestEqual(TEXT("Kit half time still live"), Hold(2.25f, 21, true), Result::None);
    TestEqual(TEXT("Kit halfway"), State.ProgressPercent(), 50);
    TestEqual(TEXT("Kit finishes at five seconds"), Hold(2.5f, 21, true), Result::DefendersDefused);
    TestEqual(TEXT("New defender receives credit"), State.DefuserId, 21);
    TestEqual(TEXT("No duplicate finish"), Hold(1.f, 20, false), Result::None);

    if (!TestTrue(TEXT("Plant for interrupt and deadline"), Plant())) return false;
    TestFalse(TEXT("Round reset clears kit"), State.bDefuserHasKit);
    Hold(4.f, 21, true);
    Hold(.5f, 20, false);
    TestTrue(TEXT("Reverse replacement resets duration and clock"), State.DefuserId == 20 &&
        !State.bDefuserHasKit && State.ProgressPercent() == 5);
    State.StepRound(.25f, false, 1, 2);
    TestTrue(TEXT("Release clears hold"), State.DefuserId == INDEX_NONE &&
        State.Phase == ESaltCorePhase::Planted && State.DefuseProgress == 0.f);
    Hold(1.f, 21, true);
    State.StepRound(.25f, false, 1, 2, 21, true, Site + FVector(200., 0., 0.), true);
    TestTrue(TEXT("Range break clears kit and progress"), !State.bDefuserHasKit &&
        State.DefuserId == INDEX_NONE && State.ProgressPercent() == 0);
    State.StepRound(State.FuseRemaining - 10.f, false, 1, 2);
    TestEqual(TEXT("Standard exact deadline still detonates"), Hold(10.f, 20, false), Result::AttackersDetonated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltDefusalLifecycleTest,
    "ModArena.Salt.DefusalLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSaltDefusalLifecycleTest::RunTest(const FString&)
{
    FSaltDefusalState State;
    const FVector SiteA(-1200.f, 0.f, 0.f);
    const FVector SiteB(1200.f, 0.f, 0.f);

    // 1. Round 1 (Team 0 attacks Site A): interrupted plant resets progress, then carrier disconnect drops core,
    //    defender cannot steal, simultaneous claims allow only 1 teammate recovery.
    State.ResetForRound(0);
    TestTrue(TEXT("Assign initial carrier"), State.AssignCarrier(10, SiteA));
    TestFalse(TEXT("Partial plant 2.0s not complete"), State.StepPlant(10, 0, true, true, SiteA, 2.0f));
    TestEqual(TEXT("Phase is Planting"), State.Phase, ESaltCorePhase::Planting);
    // Interrupt by stepping off site
    TestFalse(TEXT("Stepping off site interrupts plant"), State.StepPlant(10, 0, true, false, SiteA + FVector(300.f, 0.f, 0.f), 0.1f));
    TestEqual(TEXT("Interrupted plant resets progress to 0"), State.PlantProgress, 0.f);
    TestEqual(TEXT("Phase returns to Carried"), State.Phase, ESaltCorePhase::Carried);

    // Carrier disconnects -> core drops
    TestTrue(TEXT("Carrier disconnect drops core"), State.DropCore(10, SiteA));
    TestEqual(TEXT("Core phase is Dropped"), State.Phase, ESaltCorePhase::Dropped);
    TestFalse(TEXT("Defender cannot recover attacker core"), State.TryRecoverCore(20, false, true, SiteA));
    TestFalse(TEXT("Dead attacker cannot recover core"), State.TryRecoverCore(11, true, false, SiteA));
    TestTrue(TEXT("First eligible teammate recovers core"), State.TryRecoverCore(11, true, true, SiteA));
    TestFalse(TEXT("Simultaneous second teammate claim refused"), State.TryRecoverCore(12, true, true, SiteA));

    // Complete plant at Site A (3.2s)
    TestTrue(TEXT("Teammate completes plant at Site A"), State.StepPlant(11, 0, true, true, SiteA, 3.2f));
    TestEqual(TEXT("Core planted"), State.Phase, ESaltCorePhase::Planted);
    TestEqual(TEXT("Planted at Site A"), State.PlantedSite, 0);
    TestEqual(TEXT("40s detonation timer armed"), State.FuseRemaining, 40.0f);

    // 2. Last attacker eliminated AFTER plant -> round MUST stay live while fuse runs!
    TestEqual(TEXT("Post-plant attacker wipe keeps round live"),
        State.StepRound(10.0f, false, 0, 1), ESaltDefusalOutcome::None);
    TestEqual(TEXT("Fuse ticked to 30s"), State.FuseRemaining, 30.0f);

    // Last-tick defusal strictly BEFORE deadline (kit = 5s; fuse starts at 5.05s -> finishes with 0.05s left!)
    TestEqual(TEXT("Fuse runs down to 5.05s"), State.StepRound(24.95f, false, 0, 1), ESaltDefusalOutcome::None);
    TestEqual(TEXT("Defusal finishes 50ms before detonation -> Defenders win"),
        State.StepRound(5.0f, false, 0, 1, 20, true, SiteA, true), ESaltDefusalOutcome::DefendersDefused);
    TestEqual(TEXT("Winning team is Defenders (Team 1)"), State.WinningTeam(), 1);
    // Single terminal award lock prevents duplicate outcome on subsequent ticks/reconnects!
    TestEqual(TEXT("Subsequent ticks after resolution return None"),
        State.StepRound(1.0f, true, 0, 0), ESaltDefusalOutcome::None);

    // 3. Round 2 (Sides swapped: Team 1 attacks Site B) — exact tie on fuse expiry favors Detonation!
    State.ResetForRound(1);
    TestTrue(TEXT("Clean reset clears Site and Outcome"), State.PlantedSite == INDEX_NONE && !State.bRoundResolved);
    State.AssignCarrier(20, SiteB);
    TestTrue(TEXT("Plant at Site B succeeds"), State.StepPlant(20, 1, true, true, SiteB, 3.2f));
    TestEqual(TEXT("Fuse ticks to exactly 5.0s"), State.StepRound(35.0f, false, 1, 1), ESaltDefusalOutcome::None);
    // Defuser takes 5.0s while FuseRemaining is 5.0s -> exact tie (FuseRemaining == 0.0) -> Detonation wins strictly!
    TestEqual(TEXT("Exact tie on expiry awards Detonation to Attackers"),
        State.StepRound(5.0f, false, 1, 1, 10, true, SiteB, true), ESaltDefusalOutcome::AttackersDetonated);
    TestEqual(TEXT("Winning team is Attackers (Team 1)"), State.WinningTeam(), 1);

    // 4. Pre-plant attacker wipe & pre-plant timeout both award Defenders cleanly.
    State.ResetForRound(0);
    State.AssignCarrier(10, SiteA);
    TestEqual(TEXT("Pre-plant attacker wipe awards Defenders"),
        State.StepRound(0.5f, false, 0, 2), ESaltDefusalOutcome::DefendersWipe);
    TestEqual(TEXT("Defenders (Team 1) win pre-plant wipe"), State.WinningTeam(), 1);

    State.ResetForRound(0);
    State.AssignCarrier(10, SiteA);
    TestEqual(TEXT("Pre-plant clock expiry awards DefendersTimeout"),
        State.StepRound(0.5f, true, 2, 2), ESaltDefusalOutcome::DefendersTimeout);
    TestEqual(TEXT("Defenders (Team 1) win timeout"), State.WinningTeam(), 1);

    return true;
}

#include "Core/ArenaGameState.h"
#include "Mods/ArenaCustomMap.h"
#include "Engine/World.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltDustBasinTimingsTest,
    "ModArena.Salt.DustBasinTimings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSaltDustBasinTimingsTest::RunTest(const FString&)
{
    const FString MapPath = FPaths::ProjectDir() / TEXT("Mods/Examples/DustBasin.custommap.json");
    FArenaCustomMap Map;
    FString Err;
    TestTrue(TEXT("DustBasin.custommap.json loads and validates"), FArenaCustomMap::LoadFromFile(MapPath, Map, Err));
    TestEqual(TEXT("DustBasin has 10 spawns (5v5)"), Map.Spawns.Num(), 10);
    TestEqual(TEXT("DustBasin has 2 tactical sites (A and B)"), Map.Flags.Num(), 2);
    TestEqual(TEXT("DustBasin peer digest is 64 hex chars"), Map.PeerDigest.Len(), 64);

    // Measure approach and rotation timings at exact SaltRun movement speed (820 * 0.73 = 598.6 cm/s).
    constexpr float SaltSpeed = 820.f * 0.73f;
    const FVector SiteA = Map.Flags[0];
    const FVector SiteB = Map.Flags[1];
    const FVector AttackerCenter = Map.Spawns[2].At;
    const FVector DefenderCenter = Map.Spawns[7].At;

    const float AttackerToA = FVector::Dist2D(AttackerCenter, SiteA) / SaltSpeed;
    const float AttackerToB = FVector::Dist2D(AttackerCenter, SiteB) / SaltSpeed;
    const float DefenderToA = FVector::Dist2D(DefenderCenter, SiteA) / SaltSpeed;
    const float DefenderToB = FVector::Dist2D(DefenderCenter, SiteB) / SaltSpeed;
    const float RotateAB    = FVector::Dist2D(SiteA, SiteB) / SaltSpeed;

    TestTrue(TEXT("Defenders reach Site A before Attackers"), DefenderToA < AttackerToA);
    TestTrue(TEXT("Defenders reach Site B before Attackers"), DefenderToB < AttackerToB);
    TestTrue(TEXT("Symmetric Site A and B approach timing"), FMath::IsNearlyEqual(AttackerToA, AttackerToB, 0.1f));
    TestTrue(TEXT("A-to-B rotation fits well inside 40s retake window (3..9s)"), RotateAB >= 3.0f && RotateAB <= 9.0f);

    // Build live geometry into a transient world and verify 100% spawn-to-spawn sight screening!
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ModArenaDustBasinTestWorld"));
    TestNotNull(TEXT("Transient DustBasin world created"), World);
    if (!World) return false;

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AArenaState* ArenaState = World->SpawnActor<AArenaState>(AArenaState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
    const int32 SolidCount = Map.BuildIntoState(*ArenaState);
    TestTrue(TEXT("DustBasin built solid collision geometry"), SolidCount >= 15);

    FCollisionQueryParams Q(SCENE_QUERY_STAT(DustBasinSpawnSafety), false);
    for (int32 A = 0; A < 5; ++A)
    {
        for (int32 D = 5; D < 10; ++D)
        {
            const FVector From = Map.Spawns[A].At + FVector(0.f, 0.f, 150.f);
            const FVector To   = Map.Spawns[D].At + FVector(0.f, 0.f, 150.f);
            TestTrue(FString::Printf(TEXT("Spawn safety blocked between Attacker %d and Defender %d"), A, D - 5),
                World->LineTraceTestByChannel(From, To, ECC_Visibility, Q));
        }
    }

    // Play full Site A plant + retake + defuse, then Site B plant + detonation + clean rematch reset.
    FSaltDefusalState MatchDefusal;
    MatchDefusal.ResetForRound(0);
    MatchDefusal.AssignCarrier(1, AttackerCenter);
    TestTrue(TEXT("DustBasin Site A plant succeeds"), MatchDefusal.StepPlant(1, 0, true, true, SiteA, 3.2f));
    TestEqual(TEXT("DustBasin Site A retake defusal succeeds"),
        MatchDefusal.StepRound(5.0f, false, 0, 1, 6, true, SiteA, true), ESaltDefusalOutcome::DefendersDefused);

    MatchDefusal.ResetForRound(1);
    MatchDefusal.AssignCarrier(6, DefenderCenter);
    TestTrue(TEXT("DustBasin Site B plant succeeds after side swap"), MatchDefusal.StepPlant(6, 1, true, true, SiteB, 3.2f));
    TestEqual(TEXT("DustBasin Site B detonation wins for Attackers"),
        MatchDefusal.StepRound(40.0f, false, 1, 1), ESaltDefusalOutcome::AttackersDetonated);

    World->DestroyWorld(false);
    return true;
}
#endif
