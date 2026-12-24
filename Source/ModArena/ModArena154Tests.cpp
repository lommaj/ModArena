#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Fortress.h"
#include "SaltClassicMaps.h"
#include "Conversion/CircuitMode.h"
#include "Conversion/RelayMode.h"
#include "Conversion/RelayBuildables.h"
#include "Conversion/RelayGrenades.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltShop.h"
#include "Conversion/SaltBallistics.h"
#include "Conversion/SaltGrenades.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#include "AssetCompilingManager.h"
#include "PreviewScene.h"
#include "Components/SkyLightComponent.h"

namespace
{
struct FScopedTestWorld
{
    UWorld* World = nullptr;
    FScopedTestWorld()
    {
        World = UWorld::CreateWorld(EWorldType::Game, false);
        FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
        Ctx.SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
    }
    ~FScopedTestWorld()
    {
        if (World)
        {
            GEngine->DestroyWorldContext(World);
            World->DestroyWorld(false);
            World = nullptr;
        }
    }
};
}

// ============================================================================
// Phase 1 (#363, #364, #365): Base Arena Classic Maps, Duel, Clan Arena, BFG10K, Powerups
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FModArena154BaseArenaTest,
    "ModArena.154.BaseArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FModArena154BaseArenaTest::RunTest(const FString&)
{
    // Playlist descriptors for Duel, Clan Arena, Domination, Attack/Defend
    TestTrue(TEXT("DUEL playlist recognized"), FArenaPlaylistDescriptor::FromName(TEXT("DUEL")).IsDuelPlaylist());
    TestTrue(TEXT("CLANARENA playlist recognized"), FArenaPlaylistDescriptor::FromName(TEXT("CLANARENA")).IsClanArenaPlaylist());
    TestTrue(TEXT("CLANARENA is team playlist"), FArenaPlaylistDescriptor::FromName(TEXT("CLANARENA")).IsTeamPlaylist());

    // BFG10K catalog slot & form
    TestEqual(TEXT("BaseSize expanded to 10 for BFG10K"), ArenaCatalog::BaseSize, 10);
    TestEqual(TEXT("Legacy ArenaCatalog::Size preserved at 9"), ArenaCatalog::Size, 9);
    const auto ArenaRows = ArenaCatalog::Rows(TEXT("arena"));
    TestEqual(TEXT("Arena catalog has 10 rows"), ArenaRows.Num(), 10);
    if (ArenaRows.IsValidIndex(9))
    {
        const auto& BFG = ArenaRows[9];
        TestEqual(TEXT("Slot 9 is BFG10K"), BFG.Form, ArenaCatalog::EForm::BFG10K);
        TestTrue(TEXT("BFG10K has heavy primary damage"), BFG.Primary >= 90);
    }

    // Build all 3 classic Q3A maps in an isolated test world
    FScopedTestWorld Env;
    for (const TCHAR* Layout : {TEXT("LongestYard"), TEXT("CampingGrounds"), TEXT("SpaceCTF")})
    {
        AArenaState* State = Env.World->SpawnActor<AArenaState>();
        State->Layout = Layout;
        State->BuildGeometry();
        TestFalse(FString::Printf(TEXT("%s has valid spawn"), Layout), State->Spawn.IsNearlyZero());
        TestTrue(FString::Printf(TEXT("%s has jump pads or teleporters"), Layout),
            !State->PadLaunches.IsEmpty() || !State->Teleporters.IsEmpty());
        if (FString(Layout) == TEXT("LongestYard") || FString(Layout) == TEXT("SpaceCTF"))
            TestTrue(FString::Printf(TEXT("%s has void hazard zone"), Layout), !State->HazardZones.IsEmpty());
        State->Destroy();
    }
    return true;
}

// ============================================================================
// Phase 2 (#366, #367, #368): Unreal Shooter Maps, Domination, Dual Enforcers
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FModArena154UnrealShooterTest,
    "ModArena.154.UnrealShooter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FModArena154UnrealShooterTest::RunTest(const FString&)
{
    TestTrue(TEXT("DOM playlist recognized"), FArenaPlaylistDescriptor::FromName(TEXT("DOM")).IsDominationPlaylist());
    TestTrue(TEXT("DOM is team playlist"), FArenaPlaylistDescriptor::FromName(TEXT("DOM")).IsTeamPlaylist());

    FScopedTestWorld Env;
    for (const TCHAR* Layout : {TEXT("Deck16"), TEXT("FacingWorlds"), TEXT("Morpheus")})
    {
        AArenaState* State = Env.World->SpawnActor<AArenaState>();
        State->Layout = Layout;
        State->BuildGeometry();
        TestFalse(FString::Printf(TEXT("%s has valid spawn"), Layout), State->Spawn.IsNearlyZero());
        if (FString(Layout) == TEXT("Deck16"))
            TestTrue(TEXT("Deck16 has slime/acid hazard zone"), !State->HazardZones.IsEmpty());
        if (FString(Layout) == TEXT("FacingWorlds"))
            TestTrue(TEXT("FacingWorlds has sniper tower teleporters"), State->Teleporters.Num() >= 2);
        if (FString(Layout) == TEXT("Morpheus"))
            TestTrue(TEXT("Morpheus has skyscraper jump pads"), !State->PadLaunches.IsEmpty());
        State->Destroy();
    }

    // Dual Enforcers cadence verification
    AArenaState* CircuitState = Env.World->SpawnActor<AArenaState>();
    CircuitState->GameModeClass = ACircuitMode::StaticClass();
    AArenaRunner* Runner = Env.World->SpawnActor<AArenaRunner>();
    UArenaGear* Gear = Runner->FindComponentByClass<UArenaGear>();
    if (TestNotNull(TEXT("Runner has UArenaGear"), Gear))
    {
        const float SingleDelay = UArenaGear::Delay(Runner, false);
        TestTrue(TEXT("GrantDualDuet succeeds"), Gear->GrantDualDuet());
        TestTrue(TEXT("IsDualWielding is true"), Gear->IsDualWielding());
        const float DualDelay = UArenaGear::Delay(Runner, false);
        TestTrue(TEXT("Dual Enforcers fire faster than single Enforcer"), DualDelay < SingleDelay * 0.7f);
    }
    return true;
}

// ============================================================================
// Phase 3 (#369, #370, #371): Modern Strike Classic Maps, Material Penetration,
// M4A1-S / Deagle / Molotov + Smoke Extinguish, Crouch/Walk Movement Inaccuracy
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FModArena154ModernStrikeTest,
    "ModArena.154.ModernStrike",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FModArena154ModernStrikeTest::RunTest(const FString&)
{
    // New weapons & Molotov in catalog/shop
    TestEqual(TEXT("SaltSize expanded to 11"), ArenaCatalog::SaltSize, 11);
    TestEqual(TEXT("M4A1S price is $2900"), SaltShop::DollarCost(SaltShop::M4A1S), 2900);
    TestEqual(TEXT("Deagle price is $700"), SaltShop::DollarCost(SaltShop::Deagle), 700);
    TestEqual(TEXT("Molotov price is $400"), SaltShop::MolotovCost, 400);

    // Classic CS maps recognized & buildable
    FScopedTestWorld Env;
    for (const TCHAR* Layout : {TEXT("DustII"), TEXT("Inferno"), TEXT("Nuke"), TEXT("Office")})
    {
        TestTrue(FString::Printf(TEXT("%s recognized by SaltMap::IsSaltLayout"), Layout), SaltMap::IsSaltLayout(Layout));
        ASaltRunState* State = Env.World->SpawnActor<ASaltRunState>();
        State->Layout = Layout;
        State->BuildGeometry();
        TestFalse(FString::Printf(TEXT("%s spawn non-zero"), Layout), State->Spawn.IsNearlyZero());
        TArray<UStaticMeshComponent*> Comps;
        State->GetComponents<UStaticMeshComponent>(Comps);
        int32 BrickCount = 0, PenetrableCount = 0;
        for (const UStaticMeshComponent* C : Comps)
        {
            if (C->ComponentHasTag(SaltBallistics::MatBrick)) ++BrickCount;
            if (C->ComponentHasTag(SaltBallistics::CoverTag)) ++PenetrableCount;
        }
        TestTrue(FString::Printf(TEXT("%s has solid Brick surfaces"), Layout), BrickCount >= 4);
        TestTrue(FString::Printf(TEXT("%s has penetrable Wood/Drywall/Metal/Sandstone surfaces"), Layout), PenetrableCount >= 4);
        State->Destroy();
    }
    TestTrue(TEXT("Office is a hostage rescue map"), SaltMap::IsHostageMap(TEXT("Office")));
    TestFalse(TEXT("DustII is bomb defusal, not hostage"), SaltMap::IsHostageMap(TEXT("DustII")));

    // Material-calibrated bullet penetration: Brick NEVER penetrated; Wood/Drywall/Metal calibrated!
    ASaltRunState* PenState = Env.World->SpawnActor<ASaltRunState>();
    ASaltRunner* Shooter = Env.World->SpawnActor<ASaltRunner>();
    const FVector Start(0, 0, 500), End(1000, 0, 500);
    auto* Wall = PenState->Panel(FVector(250, 0, 500), FVector(100, 400, 400), FLinearColor::White, 0, true);
    auto* Backstop = PenState->Panel(FVector(600, 0, 500), FVector(20, 400, 400), FLinearColor::White, 0, true);

    auto TestMat = [&](FName MatTag, int32 CaliberDepth, bool ExpectedPass, const TCHAR* Desc)
    {
        Wall->ComponentTags.Reset();
        if (MatTag != SaltBallistics::MatBrick) Wall->ComponentTags.Add(SaltBallistics::CoverTag);
        Wall->ComponentTags.Add(MatTag);
        FHitResult Hit;
        Env.World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility);
        const float Scale = SaltBallistics::PassCover(Env.World, Shooter, Start, End, CaliberDepth, Hit);
        TestEqual(Desc, Hit.GetComponent() == Backstop, ExpectedPass);
        if (ExpectedPass) TestTrue(TEXT("Wallbang attenuates damage"), Scale > 0.f && Scale < 1.f);
    };

    // 100 cm thick wall tests:
    TestMat(SaltBallistics::MatBrick, 225, false, TEXT("AWP (225) NEVER penetrates Brick"));
    TestMat(SaltBallistics::MatWood, 55, true, TEXT("Pistol (55) penetrates 100cm Wood (0.45x = 45 <= 55)"));
    TestMat(SaltBallistics::MatDrywall, 70, true, TEXT("SMG (70) penetrates 100cm Drywall (0.55x = 55 <= 70)"));
    TestMat(SaltBallistics::MatMetal, 55, false, TEXT("Pistol (55) blocked by 100cm Sheet Metal (0.85x = 85 > 55)"));
    TestMat(SaltBallistics::MatMetal, 165, true, TEXT("AK/M4A1S (165) penetrates 100cm Sheet Metal (0.85x = 85 <= 165)"));
    TestMat(SaltBallistics::MatSandstone, 165, true, TEXT("AK/M4A1S (165) penetrates 100cm Sandstone (1.10x = 110 <= 165)"));

    // Walk / Crouch movement scale
    Shooter->bSilentWalk = false; Shooter->bSaltCrouched = false;
    TestNearlyEqual(TEXT("Normal walk speed is 1.0x"), Shooter->MovementScale(), 1.0f, 0.01f);
    Shooter->bSilentWalk = true;
    TestTrue(TEXT("Shift silent walk slows runner"), Shooter->MovementScale() < 0.7f);
    Shooter->bSilentWalk = false; Shooter->bSaltCrouched = true;
    TestTrue(TEXT("Ctrl crouch slows runner"), Shooter->MovementScale() < 0.6f);

    return true;
}

// ============================================================================
// Phase 4 (#372, #373, #374): Squad Fortress Maps, Attack/Defend, Engineer
// Buildables, Spy Disguise/Feign/Tranquilizer, Detpipes, Class Grenades
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FModArena154SquadFortressTest,
    "ModArena.154.SquadFortress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FModArena154SquadFortressTest::RunTest(const FString&)
{
    TestTrue(TEXT("AD playlist recognized"), FArenaPlaylistDescriptor::FromName(TEXT("AD")).IsAttackDefendPlaylist());

    // All 4 classic Fortress JSON maps load & validate cleanly
    for (const TCHAR* Layout : {TEXT("2Fort"), TEXT("Well"), TEXT("Badlands"), TEXT("Dustbowl")})
    {
        TestTrue(FString::Printf(TEXT("%s recognized by IsFortressLayout"), Layout), FFortressMap::IsFortressLayout(Layout));
        FFortressMap Map;
        TestTrue(FString::Printf(TEXT("%s.map.json loads cleanly"), Layout), FFortressMap::Load(Layout, Map));
        TestEqual(FString::Printf(TEXT("%s Red has 4 spawns"), Layout), Map.Spawns[0].Num(), 4);
        TestEqual(FString::Printf(TEXT("%s Blue has 4 spawns"), Layout), Map.Spawns[1].Num(), 4);
        TestTrue(FString::Printf(TEXT("%s has >=3 crossing routes"), Layout), Map.Routes.Num() >= 3);
        if (FString(Layout) == TEXT("Dustbowl"))
        {
            TestTrue(TEXT("Dustbowl is Attack/Defend mode"), Map.bAttackDefend);
            TestEqual(TEXT("Dustbowl has 3 sequential Control Points"), Map.ControlPoints.Num(), 3);
        }
    }

    // Engineer Sentry upgrade & EMP/damage handling + Class Grenade mapping
    TestEqual(TEXT("Courier/Scout throws Conc grenade"), ARelayGrenade::KindForRole(Relay::Courier), ERelayGrenadeKind::Conc);
    TestEqual(TEXT("Warden/Demoman throws MIRV grenade"), ARelayGrenade::KindForRole(Relay::Warden), ERelayGrenadeKind::MIRV);
    TestEqual(TEXT("Engineer throws EMP grenade"), ARelayGrenade::KindForRole(Relay::Engineer), ERelayGrenadeKind::EMP);
    TestEqual(TEXT("Pyro throws Napalm grenade"), ARelayGrenade::KindForRole(Relay::Pyro), ERelayGrenadeKind::Napalm);

    FScopedTestWorld Env;
    ARelayState* RelayState = Env.World->SpawnActor<ARelayState>();
    ARelayRunner* Eng = Env.World->SpawnActor<ARelayRunner>();
    AArenaPlayer* EngPS = Env.World->SpawnActor<AArenaPlayer>();
    EngPS->Team = 0;
    Eng->SetPlayerState(EngPS);
    Eng->RelayRole = Relay::Engineer;
    Eng->Metal = 200;
    TestTrue(TEXT("Engineer has secondary weapon (Wrench)"), Eng->HasSecondaryWeapon());

    ARelayBuildable* Sentry = Env.World->SpawnActor<ARelayBuildable>(FVector(0, 0, 50), FRotator::ZeroRotator);
    Sentry->Kind = ERelayBuildKind::Sentry;
    Sentry->Team = 0;
    Sentry->Level = 1;
    Sentry->Health = 150;
    Sentry->MaxHealth = 150;
    TestEqual(TEXT("Sentry spawns at Level 1"), int32(Sentry->Level), 1);
    TestEqual(TEXT("Sentry Lv1 health is 150"), Sentry->Health, 150);
    // 8 wrench swings (25 metal each = 200 metal) upgrades Sentry from Lv1 -> Lv2!
    for (int32 Swing = 0; Swing < 8; ++Swing) Sentry->ApplyWrench(Eng);
    TestEqual(TEXT("Sentry upgraded to Level 2 after 200 metal"), int32(Sentry->Level), 2);
    TestEqual(TEXT("Sentry Lv2 max health is 180"), Sentry->MaxHealth, 180);
    TestEqual(TEXT("Engineer metal depleted to 0"), Eng->Metal, 0);

    // Damage destroys Sentry
    Sentry->ApplyDamage(250, nullptr);
    TestTrue(TEXT("Sentry destroyed when health reaches 0"), Sentry->Health <= 0);

    return true;
}

// ============================================================================
// Visual Evidence Capture for v1.5.4 Release Page (4 New Classic Maps)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FModArena154CaptureShowcaseTest,
    "ModArena.154.CaptureShowcase",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FModArena154CaptureShowcaseTest::RunTest(const FString&)
{
    FString OutDir;
    if (!FParse::Value(FCommandLine::Get(), TEXT("ShowcaseOut="), OutDir) || OutDir.IsEmpty())
    {
        AddInfo(TEXT("Pass -ShowcaseOut=<dir> to render 1.5.4 map showcase shots."));
        return true;
    }
    IFileManager::Get().MakeDirectory(*OutDir, true);

    struct FMapShot { const TCHAR* Layout; bool bSalt; FVector CamPos; FVector LookAt; const TCHAR* File; };
    static const FMapShot Shots[] = {
        {TEXT("LongestYard"),  false, FVector(-2050, -1850, 920),  FVector(150, 0, 220),    TEXT("map_154_longestyard")},
        {TEXT("FacingWorlds"), false, FVector(0, -4400, 1620),     FVector(0, 0, 480),      TEXT("map_154_facingworlds")},
        {TEXT("DustII"),       true,  FVector(-620, -1580, 560),   FVector(1050, -340, 110),TEXT("map_154_dustii")},
        {TEXT("Dustbowl"),     false, FVector(-2850, -1750, 960),  FVector(400, 0, 220),    TEXT("map_154_dustbowl")}
    };

    constexpr int32 W = 1280, H = 720;
    for (const FMapShot& S : Shots)
    {
        FPreviewScene Stage(FPreviewScene::ConstructionValues()
            .SetEditor(true).SetTransactional(false).SetCreateDefaultLighting(true).SetForceMipsResident(true));
        Stage.SetLightDirection(FRotator(-38.f, 54.f, 0.f));
        Stage.SetLightBrightness(4.2f);
        Stage.SetLightColor(FColor(255, 244, 224));
        Stage.SetSkyBrightness(1.45f);
        if (Stage.SkyLight) Stage.SkyLight->RecaptureSky();

        AArenaState* State = S.bSalt
            ? static_cast<AArenaState*>(Stage.GetWorld()->SpawnActor<ASaltRunState>())
            : Stage.GetWorld()->SpawnActor<AArenaState>();
        State->Layout = S.Layout;
        State->SetActorHiddenInGame(false);
        State->BuildGeometry();

        FAssetCompilingManager::Get().FinishAllCompilation();
        if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
        FlushRenderingCommands();

        auto* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient);
        Target->RenderTargetFormat = RTF_RGBA8_SRGB;
        Target->ClearColor = FLinearColor(0.03f, 0.05f, 0.09f, 1.f);
        Target->InitAutoFormat(W, H);
        Target->UpdateResourceImmediate(true);

        auto* Cap = NewObject<USceneCaptureComponent2D>(GetTransientPackage(), NAME_None, RF_Transient);
        Cap->TextureTarget = Target;
        Cap->CaptureSource = SCS_FinalColorLDR;
        Cap->bCaptureEveryFrame = false;
        Cap->bCaptureOnMovement = false;
        Cap->FOVAngle = 72.f;
        Cap->PostProcessBlendWeight = 1.f;
        Cap->PostProcessSettings.bOverride_AutoExposureMethod = true;
        Cap->PostProcessSettings.AutoExposureMethod = AEM_Manual;
        Cap->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
        Cap->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
        Cap->PostProcessSettings.bOverride_AutoExposureBias = true;
        Cap->PostProcessSettings.AutoExposureBias = 0.25f;
        Stage.AddComponent(Cap, FTransform((S.LookAt - S.CamPos).Rotation(), S.CamPos));

        Stage.GetWorld()->SendAllEndOfFrameUpdates();
        Cap->CaptureScene();
        FlushRenderingCommands();
        Cap->CaptureScene();
        FlushRenderingCommands();

        TArray<FColor> Pixels;
        if (FTextureRenderTargetResource* Res = Target->GameThread_GetRenderTargetResource())
        {
            Res->ReadPixels(Pixels);
            if (Pixels.Num() == W * H)
            {
                const FString Dest = OutDir / (FString(S.File) + TEXT(".bgra"));
                FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * 4), *Dest);
                UE_LOG(LogTemp, Display, TEXT("SHOWCASE_CAPTURED %s"), *Dest);
            }
        }
        State->Destroy();
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
