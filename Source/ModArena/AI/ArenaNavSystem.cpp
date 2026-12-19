#include "AI/ArenaNavSystem.h"
#include "Core/ArenaLog.h"
#include "Engine/World.h"
#include "Navigation/NavLinkProxy.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

FArenaBotSkillProfile FArenaBotSkillProfile::ForDifficulty(EArenaBotSkill Tier)
{
    FArenaBotSkillProfile P;
    P.Tier = Tier;
    switch (Tier)
    {
    case EArenaBotSkill::Nightmare:
        P.StrafeJumpMinDistance = 420.f;
        P.PickupAnticipationSec = 5.0f;
        P.RocketJumpMinHealth = 50;
        P.EscortLeadDistance = 300.f;
        P.EscortLateralOffset = 200.f;
        P.bEnableStrafeJump = true;
        P.bEnableRocketJump = true;
        break;
    case EArenaBotSkill::Hard:
        P.StrafeJumpMinDistance = 540.f;
        P.PickupAnticipationSec = 3.5f;
        P.RocketJumpMinHealth = 60;
        P.EscortLeadDistance = 260.f;
        P.EscortLateralOffset = 180.f;
        P.bEnableStrafeJump = true;
        P.bEnableRocketJump = true;
        break;
    case EArenaBotSkill::Normal:
    default:
        P.StrafeJumpMinDistance = 750.f;
        P.PickupAnticipationSec = 1.5f;
        P.RocketJumpMinHealth = 80;
        P.EscortLeadDistance = 220.f;
        P.EscortLateralOffset = 160.f;
        P.bEnableStrafeJump = false;
        P.bEnableRocketJump = false;
        break;
    }
    return P;
}

bool FArenaBotSkillProfile::ShouldStrafeJump(bool bOnGround, float HorizontalSpeed, float MaxWalkSpeed, float DistanceToGoal) const
{
    if (!bEnableStrafeJump || !bOnGround || MaxWalkSpeed <= 1.f) return false;
    return HorizontalSpeed >= MaxWalkSpeed * 0.80f && DistanceToGoal >= StrafeJumpMinDistance;
}

float FArenaBotSkillProfile::ScorePickupPriority(int32 CurrentHP, int32 CurrentArmor, bool bIsArmor, bool bIsHealth, float RespawnRemainingSec, float DistanceCm) const
{
    if (RespawnRemainingSec > PickupAnticipationSec) return 0.f;
    float Urgency = 0.25f;
    if (bIsHealth)
    {
        Urgency = FMath::Clamp((100.f - float(CurrentHP)) / 80.f, 0.f, 1.5f);
    }
    else if (bIsArmor)
    {
        Urgency = FMath::Clamp((100.f - float(CurrentArmor)) / 90.f, 0.2f, 1.35f);
    }
    const float DistFactor = 1.f / (1.f + FMath::Max(0.f, DistanceCm) / 900.f);
    const float TimingFactor = RespawnRemainingSec <= 0.f ? 1.f : FMath::Lerp(0.95f, 0.55f, RespawnRemainingSec / FMath::Max(0.1f, PickupAnticipationSec));
    return Urgency * DistFactor * TimingFactor;
}

bool FArenaBotSkillProfile::ShouldRocketJump(bool bRocketJumpSwitchOn, bool bOnGround, int32 CurrentHP, float VerticalDeltaCm, float HorizontalDistCm) const
{
    if (!bEnableRocketJump || !bRocketJumpSwitchOn || !bOnGround) return false;
    return CurrentHP >= RocketJumpMinHealth && VerticalDeltaCm >= 180.f && HorizontalDistCm <= 950.f;
}

FVector FArenaBotSkillProfile::ComputeEscortGoal(const FVector& CarrierPos, const FVector& CarrierVel, int32 EscortSlot) const
{
    const FVector Dir = CarrierVel.SizeSquared2D() > 100.f
        ? CarrierVel.GetSafeNormal2D()
        : FVector::ForwardVector;
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal2D();
    const float SideSign = (EscortSlot % 2 == 0) ? 1.f : -1.f;
    return CarrierPos + Dir * EscortLeadDistance + Right * (EscortLateralOffset * SideSign);
}

TArray<TWeakObjectPtr<ANavLinkProxy>> FArenaNavSystem::SpawnJumpPadLinks(UWorld* World, const TArray<FVector>& JumpPads, float ApexHeightCm)
{
    TArray<TWeakObjectPtr<ANavLinkProxy>> Result;
    if (!World || JumpPads.IsEmpty()) return Result;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    for (const FVector& Pad : JumpPads)
    {
        ANavLinkProxy* Link = World->SpawnActor<ANavLinkProxy>(ANavLinkProxy::StaticClass(), Pad, FRotator::ZeroRotator, Params);
        if (!Link) continue;
        Link->bSmartLinkIsRelevant = false;
        if (Link->PointLinks.IsEmpty())
        {
            Link->PointLinks.AddDefaulted();
        }
        FNavigationLink& Pt = Link->PointLinks[0];
        Pt.Left = FVector::ZeroVector;
        Pt.Right = FVector(0.f, 0.f, ApexHeightCm);
        Pt.Direction = ENavLinkDirection::LeftToRight;
        Pt.SnapRadius = 110.f;
        Pt.SnapHeight = 140.f;
        Result.Add(Link);
    }

    if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
    {
        NavSys->Build();
    }
    UE_LOG(LogModArenaAI, Verbose, TEXT("Spawned %d ANavLinkProxy jump-pad links"), Result.Num());
    return Result;
}

void FArenaNavSystem::DestroyNavLinks(TArray<TWeakObjectPtr<ANavLinkProxy>>& Links)
{
    for (TWeakObjectPtr<ANavLinkProxy>& Link : Links)
    {
        if (Link.IsValid())
        {
            Link->Destroy();
        }
    }
    Links.Reset();
}

bool FArenaNavSystem::FindNavPath(UWorld* World, const FVector& From, const FVector& To, TArray<FVector>& OutPoints)
{
    OutPoints.Reset();
    if (!World) return false;
    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if (!NavSys) return false;

    UNavigationPath* NavPath = NavSys->FindPathToLocationSynchronously(World, From, To);
    if (!NavPath || !NavPath->IsValid() || NavPath->PathPoints.Num() < 2)
    {
        return false;
    }

    // Store in reverse stack order to match FNetwork::Plan consumption order (Pop from back).
    for (int32 I = NavPath->PathPoints.Num() - 1; I >= 1; --I)
    {
        OutPoints.Add(NavPath->PathPoints[I]);
    }
    return !OutPoints.IsEmpty();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaAINavAndSkillTest,
    "ModArena.AI.NavAndSkillBehaviors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaAINavAndSkillTest::RunTest(const FString&)
{
    const FArenaBotSkillProfile Normal    = FArenaBotSkillProfile::ForDifficulty(EArenaBotSkill::Normal);
    const FArenaBotSkillProfile Hard      = FArenaBotSkillProfile::ForDifficulty(EArenaBotSkill::Hard);
    const FArenaBotSkillProfile Nightmare = FArenaBotSkillProfile::ForDifficulty(EArenaBotSkill::Nightmare);

    // 1. Skill-scaled strafe-jumping
    TestFalse(TEXT("Normal bots do not strafe-jump"), Normal.ShouldStrafeJump(true, 800.f, 820.f, 900.f));
    TestTrue(TEXT("Hard bots strafe-jump on open straightaways"), Hard.ShouldStrafeJump(true, 760.f, 820.f, 800.f));
    TestFalse(TEXT("Hard bots skip strafe-jump when airborne"), Hard.ShouldStrafeJump(false, 760.f, 820.f, 800.f));
    TestFalse(TEXT("Hard bots skip strafe-jump when close to goal"), Hard.ShouldStrafeJump(true, 760.f, 820.f, 200.f));

    // 2. Pickup timing & urgency scoring
    const float LowHpScore = Hard.ScorePickupPriority(25, 0, false, true, 0.f, 400.f);
    const float FullHpScore = Hard.ScorePickupPriority(100, 0, false, true, 0.f, 400.f);
    TestTrue(TEXT("Injured bot prioritizes health pickup over full-HP bot"), LowHpScore > FullHpScore + 0.5f);
    TestTrue(TEXT("Nightmare bot pre-rotates 4.5s before armor respawn"),
        Nightmare.ScorePickupPriority(100, 10, true, false, 4.5f, 350.f) > 0.f);
    TestEqual(TEXT("Normal bot ignores pickups > 2s away from respawn"),
        Normal.ScorePickupPriority(100, 10, true, false, 4.5f, 350.f), 0.f);

    // 3. Rocket-jump gating
    TestTrue(TEXT("Hard bot rocket-jumps when switch enabled, high vertical delta, healthy"),
        Hard.ShouldRocketJump(true, true, 90, 260.f, 400.f));
    TestFalse(TEXT("No rocket-jump when switch disabled"),
        Hard.ShouldRocketJump(false, true, 90, 260.f, 400.f));
    TestFalse(TEXT("No rocket-jump when health too low"),
        Hard.ShouldRocketJump(true, true, 30, 260.f, 400.f));

    // 4. Flag-carrier escort flank positions
    const FVector CarrierPos(0.f, 0.f, 90.f);
    const FVector CarrierVel(600.f, 0.f, 0.f);
    const FVector EscortRight = Hard.ComputeEscortGoal(CarrierPos, CarrierVel, 0);
    const FVector EscortLeft  = Hard.ComputeEscortGoal(CarrierPos, CarrierVel, 1);
    TestTrue(TEXT("Escort leads carrier along velocity vector"), EscortRight.X > CarrierPos.X + 200.f);
    TestTrue(TEXT("Even/odd escort slots flank opposite sides"), EscortRight.Y * EscortLeft.Y < 0.f);

    // 5. ANavLinkProxy jump-pad spawning and teardown in transient world
    UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ModArenaNavTestWorld"));
    TestNotNull(TEXT("Transient Nav test world created"), TestWorld);
    if (TestWorld)
    {
        const TArray<FVector> Pads = { FVector(-1050.f, -820.f, 12.f), FVector(1050.f, 820.f, 12.f) };
        TArray<TWeakObjectPtr<ANavLinkProxy>> Links = FArenaNavSystem::SpawnJumpPadLinks(TestWorld, Pads);
        TestEqual(TEXT("Spawned 2 ANavLinkProxy actors for jump pads"), Links.Num(), 2);
        FArenaNavSystem::DestroyNavLinks(Links);
        TestEqual(TEXT("Destroyed NavLink proxies cleanly"), Links.Num(), 0);
        TestWorld->DestroyWorld(false);
    }
    return true;
}
#endif
