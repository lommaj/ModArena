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
        if (DefuserId == INDEX_NONE || DefuserId == DefuserCandidateId)
        {
            DefuserId = DefuserCandidateId;
            Phase = ESaltCorePhase::Defusing;
            DefuseProgress += SafeDt;
        }
    }
    else
    {
        DefuserId = INDEX_NONE;
        DefuseProgress = 0.f;
        Phase = ESaltCorePhase::Planted;
    }

    const float RequiredDefuse = bHasDefuseKit ? DefuseDurationKitSec : DefuseDurationStandardSec;

    // Require defusal strictly BEFORE server deadline: on exact tie (FuseRemaining <= 0), expiry wins.
    if (FuseRemaining <= 0.f)
    {
        bRoundResolved = true;
        Phase = ESaltCorePhase::Detonated;
        Outcome = ESaltDefusalOutcome::AttackersDetonated;
        return Outcome;
    }
    if (Phase == ESaltCorePhase::Defusing && DefuseProgress >= RequiredDefuse)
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
        return FMath::Clamp(FMath::RoundToInt(DefuseProgress / DefuseDurationKitSec * 100.f), 0, 100);
    }
    return 0;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltDefusalLifecycleTest,
    "ModArena.Salt.DefusalLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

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
#endif
