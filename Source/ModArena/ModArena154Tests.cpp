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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCisternTraversal,"ModArena.Maps.Cistern",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FCisternTraversal::RunTest(const FString&)
{
    FScopedTestWorld Env;
    auto* World=Env.World;
    auto* State=World->SpawnActor<ASaltRunState>();
    State->Layout=TEXT("DustII");
    State->BuildGeometry();
    const auto Hull=FCollisionShape::MakeCapsule(34,88);
    auto CheckStanding=[&](const FVector& Feet){
        const FVector D(0,0,10);
        return World->SweepTestByChannel(Feet+D,Feet-D,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(2)) &&
            !World->OverlapBlockingTestByChannel(Feet+FVector(0,0,92),FQuat::Identity,ECC_Pawn,Hull);
    };
    for(int I=0;I<2;++I){
        const FVector P=SaltMap::Site(State->Layout,I);
        TestTrue(TEXT("Objective clear"),CheckStanding(P));
        for(int J=0;J<24;++J)
            TestTrue(TEXT("Plant perimeter clear"),CheckStanding(P+FVector(SaltMap::SiteRadius(State->Layout),0,0).RotateAngleAxis(J*15.,FVector::UpVector)));
        for(int J=0;J<6;++J){
            auto Start=SaltMap::Start(State->Layout,I,J);
            TestTrue(TEXT("Spawn supported"),CheckStanding(Start-FVector(0,0,92)));
            const FVector Eye(0,0,68);
            for(int K=0;K<6;++K)
                TestTrue(TEXT("Spawn screened"),World->LineTraceTestByChannel(Start+Eye,SaltMap::Start(State->Layout,1-I,K)+Eye,ECC_Visibility));
        }
    }
    for(const auto& Lane:SaltMap::CisternRoutes()){
        for(int I=1;I<Lane.Num();++I){
            const FVector A=Lane[I-1],B=Lane[I],Offset(0,0,96);
            FHitResult Hit;
            if(World->SweepSingleByChannel(Hit,A+Offset,B+Offset,FQuat::Identity,ECC_Pawn,Hull))
                AddError(TEXT("Blocked lane ")+A.ToString()+TEXT(" to ")+B.ToString()+TEXT(" at ")+Hit.ImpactPoint.ToString());
            const int N=FMath::CeilToInt(FVector::Distance(A,B)/35.);
            for(int J=0;J<=N;++J){
                auto P=FMath::Lerp(A,B,double(J)/N);
                if(!CheckStanding(P)){
                    AddError(TEXT("No standing space ")+P.ToString());
                    break;
                }
            }
        }
    }
    // Exercise actual visibility traces, including touching panels and stone backing.
    auto Fire=[&](FVector A,FVector B,int Depth,bool Blocked,double ExpectedDepth){
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit,A,B,ECC_Visibility);
        const double Expected=1.;
        double Scale=Expected;
        if(Hit.bBlockingHit) Scale=SaltBallistics::PassCover(World,nullptr,A,B,Depth,Hit);
        TestEqual(TEXT("Obstruction from ")+A.ToString(),bool(Hit.bBlockingHit),Blocked);
        if(ExpectedDepth==0)
            TestTrue(TEXT("Damage scale from ")+A.ToString(),FMath::IsNearlyEqual(double(Scale),1.,.001));
        else if(ExpectedDepth>0 && Depth>0)
            TestTrue(TEXT("Damage scale attenuated from ")+A.ToString(),Scale>0. && Scale<1.);
        if(ExpectedDepth>0 && Blocked && Depth==35)
            TestTrue(TEXT("Masonry still blocks"),Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(SaltBallistics::MatBrick));
    };
    auto P=[](double X,double Y,double Z){return FVector((512-Y)*13.5,(X-512)*13.5,Z);};
    // Mid doors: open centre, one leaf square on and at a slant, then the jamb.
    Fire(P(468,350,-28),P(468,400,-28),35,false,0);
    Fire(P(455,355,-28),P(455,395,-28),0,true,0);
    Fire(P(455,355,-28),P(455,395,-28),35,false,9);
    Fire(P(452,355,-28),P(457,395,-28),35,false,9);
    Fire(P(440,352,-28),P(440,410,-28),225,true,0);
    // The Long Doors crate stands against the east wall of the passage.
    Fire(P(705,588,365),P(733.5,588,365),35,false,6.3);
    Fire(P(705,588,365),P(742,588,365),35,true,6.3);
    Fire(P(668,400,275),P(668,430.6,275),35,false,12.6);
    Fire(P(668,400,275),P(668,430.6,275),10,true,6.3);
    // The open space under a cart and above a scooter must stay clear.
    Fire(P(894,434,301),P(914,434,301),0,true,0);
    Fire(P(894,434,301),P(914,434,301),35,false,6.3);
    Fire(P(894,434,254),P(914,434,254),0,false,0);
    Fire(P(861,67,680),P(861,49,680),35,false,6.3);
    Fire(P(746,125,663),P(746,107,663),0,false,0);
    FHitResult Body;
    World->LineTraceSingleByChannel(Body,P(746,125,557),P(746,107,557),ECC_Visibility);
    TestTrue(TEXT("Scooter engine casing is metal"),Body.GetComponent() &&
        Body.GetComponent()->ComponentHasTag(SaltBallistics::MatMetal));
    FHitResult Front;
    World->LineTraceSingleByChannel(Front,P(721,612,365),P(721,569,365),ECC_Visibility);
    TestTrue(TEXT("Slatted cover face"),Front.GetComponent() && Front.GetComponent()->ComponentHasTag(TEXT("FortKeyCrate")) &&
        Front.ImpactPoint.Equals(P(721,601,365),.5));
    TestFalse(TEXT("Inside Long Doors sightline"),World->LineTraceTestByChannel(P(700,650,375),P(700,575,375),ECC_Visibility));
    TestTrue(TEXT("Upper and lower crossings both walkable"),CheckStanding(P(650,240,510)) && CheckStanding(P(650,240,-178)));
    // CS:GO floor levels. T spawn overlooks the map; top mid, the catwalk and
    // the yard outside Long are level with Long itself.
    for(const FVector& Spot:{P(390,930,608),P(180,700,220),P(475,650,215),P(522,520,215),P(690,700,215),
            P(880,420,215),P(885,682,-353),P(945,640,387),P(230,480,313),P(400,411,-129),P(595,250,-178),P(880,60,594)})
        TestTrue(TEXT("Floor level at ")+Spot.ToString(),CheckStanding(Spot));
    // Solid ground separates the passage from the nook beside the pit, so the
    // doors are the only way onto Long from the T side.
    for(double V:{570.,610.,650.,685.})
        TestTrue(TEXT("No way round Long Doors"),World->LineTraceTestByChannel(P(732,V,330),P(782,V,330),ECC_Visibility));
    // No line of sight past a hinge or over a door leaf.
    const FVector Slits[][2]={
        {P(690,676.3,365),P(682,680.5,365)},{P(725,676.3,365),P(733,680.5,365)},
        {P(690,552.7,365),P(682,548.5,365)},{P(725,552.7,365),P(733,548.5,365)},
        {P(455,355,180),P(455,395,180)},{P(695,655,573),P(695,690,573)},
        {P(695,575,573),P(695,540,573)},{P(245,222,578),P(285,222,578)}};
    for(const auto& Slit:Slits)
        TestTrue(TEXT("Door sealed at ")+Slit[0].ToString(),World->LineTraceTestByChannel(Slit[0],Slit[1],ECC_Visibility));
    // Ramps and the crates standing on them are solid down to the ground, so
    // neither a shot nor a grenade gets underneath.
    auto Stops=[&](FVector From,FVector To,FVector At,const TCHAR* Kind){
        for(double Radius:{0.,5.}){
            FHitResult Hit;
            const bool bHit=World->SweepSingleByChannel(Hit,From,To,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Radius));
            TestTrue(TEXT("Closed underneath at ")+At.ToString(),bHit && Hit.ImpactPoint.Equals(At,1.));
            if(Kind) TestTrue(TEXT("Crate reaches the slope at ")+At.ToString(),Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(Kind));
        }
    };
    Stops(P(322,160,280),P(290,160,280),P(312,160,280),nullptr);
    Stops(P(322,170,240),P(290,170,240),P(312,170,240),nullptr);
    Stops(P(660,345,320),P(640,345,320),P(651,345,320),nullptr);
    Stops(P(716,186,0),P(716,210,0),P(716,192,0),TEXT("FortCrate"));
    Stops(P(315,250,206),P(315,270,206),P(315,256,206),TEXT("FortCrate"));
    Stops(P(716,198,260),P(716,198,-60),P(716,198,170),TEXT("FortCrate"));
    Stops(P(315,260,440),P(315,260,150),P(315,260,350),TEXT("FortCrate"));
    // Every filled ramp has an underside, so nothing can fall out of the map
    // there, and its walking surface is still the plain slope.
    struct FRamp{FVector A,B; double Width;};
    const FRamp Ramps[]={
        {{440,941.5,608},{570,941.5,215},123},{{186,618,313},{186,636,220},58},
        {{112.5,335,313},{112.5,319,220},31},{{123.5,176,307},{123.5,193,220},33},
        {{290,190,220},{290,130,440},44},{{308,207.5,220},{408,207.5,-178},115},
        {{820.5,112,510},{820.5,98,594},51},{{672,233,-178},{788,233,215},86},
        {{635,326,510},{635,372,215},32}};
    for(const auto& Ramp:Ramps){
        const FVector D=Ramp.B-Ramp.A;
        const FVector Side=FVector(-D.Y,D.X,0).GetSafeNormal()*Ramp.Width*.4;
        for(double T:{.3,.45,.6,.75})
            for(double S:{-1.,0.,1.}){
                const FVector Q=Ramp.A+D*T+Side*S;
                Stops(P(Q.X,Q.Y,-600),P(Q.X,Q.Y,Q.Z-60),P(Q.X,Q.Y,-430),nullptr);
                FHitResult Hit;
                const bool bHit=World->LineTraceSingleByChannel(Hit,P(Q.X,Q.Y,Q.Z+60),P(Q.X,Q.Y,Q.Z-60),ECC_Pawn);
                TestTrue(TEXT("Ramp surface at ")+Q.ToString(),bHit && FMath::Abs(Hit.ImpactPoint.Z-Q.Z)<1.);
            }
    }
    // The low edges sit a few centimetres off the ground beside them.
    Stops(P(686,186,-185),P(686,200,-185),P(686,190,-185),nullptr);
    return !HasAnyErrors();
}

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

    // 100 cm thick wall tests (CS 1.6 calibrated: pistols/SMGs stop on hit 1;
    // MatMetal density=11.0 blocks 100 cm solid steel while letting thin sheet metal pass):
    TestMat(SaltBallistics::MatBrick, 225, false, TEXT("AWP (225) NEVER penetrates Brick"));
    TestMat(SaltBallistics::MatWood, 165, true, TEXT("Rifle (165) penetrates 100cm Wood (flat 0.60x)"));
    TestMat(SaltBallistics::MatDrywall, 165, true, TEXT("Rifle (165) penetrates 100cm Drywall (flat 0.50x)"));
    TestMat(SaltBallistics::MatMetal, 165, false, TEXT("AK/M4A1S (165) blocked by 100cm solid Steel (11.0x)"));
    TestMat(SaltBallistics::MatMetal, 0, false, TEXT("Pistol (0) blocked by 100cm Sheet Metal"));
    TestMat(SaltBallistics::MatSandstone, 165, true, TEXT("AK/M4A1S (165) penetrates 100cm Sandstone (flat 0.50x)"));
    Wall->SetWorldScale3D(FVector(0.12f, 1.f, 1.f)); // 12 cm thin sheet metal
    TestMat(SaltBallistics::MatMetal, 165, true, TEXT("AK/M4A1S (165) penetrates 12cm thin Sheet Metal (flat 0.20x)"));
    Wall->SetWorldScale3D(FVector(1.f, 1.f, 1.f));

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
        {TEXT("FacingWorlds"), false, FVector(0, -8750, 5230),     FVector(0, 0, 1100),      TEXT("map_154_facingworlds")},
        {TEXT("DustII"),       true,  FVector(3400, 5220, 760),    FVector(4185, 2850, 485),TEXT("map_154_dustii")},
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
