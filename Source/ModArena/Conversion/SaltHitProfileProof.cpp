#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SaltRun.h"
#include "SaltBallistics.h"
#include "../ArenaInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

// Exercise the live trace and the actual recipient's health, including when a
// dedicated server resolves only the capsule. Expected values are independent
// of the catalog. Reset recoil between shots to keep the test aim exact.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltHitProfileTest,"ModArena.Salt.HitProfiles",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FSaltHitProfileTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    Context.OwningGameInstance=NewObject<UArenaInstance>(GEngine);
    World->SetGameInstance(Context.OwningGameInstance);
    FURL URL;
    URL.AddOption(TEXT("game=/Script/ModArena.SaltRunMode"));
    if(!TestTrue(TEXT("Salt authority"),World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode=World->GetAuthGameMode<ASaltRunMode>();
    auto* Board=World->GetGameState<ASaltRunState>();
    if(!TestTrue(TEXT("Salt match"),Mode && Board)) return false;
    Mode->Match=Board;
    Mode->ConfigureMatch();
    Board->Playlist=TEXT("SALTRUN");
    Board->bLobbyOpen=false;
    Board->Flow.Phase=TEXT("Live");
    Board->Flow.Serial=13;
    Board->Warmup=0;
    Board->Winner=-1;
    const FVector Start(0,0,2000);
    for(int32 I=0;I<2;++I){
        auto* Player=World->SpawnActor<ASaltRunner>(Start+FVector(150*I,0,0),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!TestTrue(TEXT("Participants"),Player && Card)) return false;
        Player->SetPlayerState(Card);
        Card->Team=I;
        Card->SetPlayerId(500+I);
        Player->bPlayedRound=true;
        Player->Grace=0;
        Mode->Players.Add(Player);
    }
    auto* Shooter=CastChecked<ASaltRunner>(Mode->Players[0].Get());
    auto* Target=CastChecked<ASaltRunner>(Mode->Players[1].Get());
    auto Fire=[&](int32 Kit,double Height,int32 Armor=0,double Range=150.){
        Target->Health=200;
        Target->Armor=Armor;
        Target->SetActorLocation(Start+FVector(Range,0,-Height),false,nullptr,ETeleportType::TeleportPhysics);
        Shooter->Kit=Kit;
        Shooter->Ammo.Equip(Kit);
        Shooter->Spray=FSaltRecoil{};
        Mode->PlayConversionAction(Shooter,false,Start,FVector::ForwardVector);
        return 200-Target->Health;
    };
    constexpr int32 Spark=0, Wave=1, SaltPrism=2;
    const int32 Body[]={28,36,115,22,53,144,32,55,34,33,53};
    const int32 Head[]={60,108,115,48,95,0,32,55,85,98,140};
    Target->SetActorRotation(FRotator(0,180,0));
    for(int32 Kit=0;Kit<ArenaCatalog::SaltSize;++Kit){
        TestEqual(FString::Printf(TEXT("Kit %d body"),Kit),Fire(Kit,0),Body[Kit]);
        // Spread makes an edge-of-capsule shotgun shot a partial hit.
        if(Kit!=SaltShop::Fold)
            TestEqual(FString::Printf(TEXT("Kit %d high contact"),Kit),Fire(Kit,74),Head[Kit]);
    }
    Target->SetActorRotation(FRotator::ZeroRotator);
    TestEqual(TEXT("Knot rear strike"),Fire(SaltShop::Knot,0),110);
    TestEqual(TEXT("Knot cannot hit at range"),Fire(SaltShop::Knot,0,0,300),0);
    TestEqual(TEXT("Knot impact pose"),SaltShop::BladeThrust(.07),1.f);
    TestEqual(TEXT("Knot recovered before repeat"),SaltShop::BladeThrust(.24),0.f);
    Target->bHasHelmet=false;
    TestEqual(TEXT("Wave unhelmeted armor bypassed on headshot"),Fire(Wave,74,25),108);
    TestEqual(TEXT("SaltPrism unhelmeted armor bypassed on headshot"),Fire(SaltPrism,74,25),115);
    TestEqual(TEXT("Wave vest absorbs body shot"),Fire(Wave,0,25),18);
    Target->bHasHelmet=true;
    TestEqual(TEXT("Wave armor+helmet absorbs critical"),Fire(Wave,74,25),83);
    TestEqual(TEXT("SaltPrism armor+helmet absorbs critical"),Fire(SaltPrism,74,25),90);
    Target->bHasHelmet=false;
    Target->Scorecard()->Team=0;
    TestEqual(TEXT("No damage to teammate"),Fire(Wave,74),0);
    Target->Scorecard()->Team=1;
    auto* Screen=Board->Panel(Start+FVector(200,0,0),FVector(100,400,400),FLinearColor::Gray,0,true);
    if(!TestNotNull(TEXT("Cover"),Screen)) return false;
    Screen->ComponentTags.Add(SaltBallistics::CoverTag);
    Board->Rules.Switches=0;
    TestEqual(TEXT("Disabled penetration"),Fire(Wave,74,0,400),0);
    Board->Rules.Switches=FArenaRules::Penetration;
    TestEqual(TEXT("Starter cannot penetrate"),Fire(Spark,74,0,400),0);
    TestEqual(TEXT("Wave through 100 cm"),Fire(Wave,74,0,400),59);
    TestEqual(TEXT("Reach through 100 cm"),Fire(SaltShop::Reach,74,0,400),56);
    TestEqual(TEXT("SaltPrism through 100 cm"),Fire(SaltPrism,74,0,400),72);
    Screen->ComponentTags.Add(SaltBallistics::MatWood);
    Screen->ComponentTags.Add(SaltBallistics::CrateShell);
    TestEqual(TEXT("Starter blocked by hollow crate (CS 1.6 iPen=1)"),Fire(Spark,74,0,400),0);
    TestEqual(TEXT("Wave through hollow crate (CS 1.6 wood 0.60x)"),Fire(Wave,74,0,400),65);
    Board->Rules.Switches=0;
    TestEqual(TEXT("Host can disable timber penetration"),Fire(Spark,74,0,400),0);
    Board->Rules.Switches=FArenaRules::Penetration;
    // Same target as the successful rear strike, with a thin penetrable panel
    // between the two players and penetration still enabled.
    auto* Barrier=Board->Panel(Start+FVector(80,0,0),FVector(8,200,200),FLinearColor::Gray,0,true);
    if(!TestNotNull(TEXT("Melee cover"),Barrier)) return false;
    Barrier->ComponentTags.Add(SaltBallistics::CoverTag);
    TestEqual(TEXT("Knot cannot hit through cover"),Fire(SaltShop::Knot,0),0);
    return true;
}
#endif
