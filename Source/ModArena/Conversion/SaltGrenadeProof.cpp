#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SaltRun.h"
#include "SaltGrenades.h"
#include "../ArenaInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltGrenadeAuthorityTest,"ModArena.Salt.GrenadeAuthority",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FSaltGrenadeAuthorityTest::RunTest(const FString&)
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
    Board->bLobbyOpen=false;
    Board->Flow.Phase=TEXT("Buy");
    Board->Flow.Serial=12;
    ASaltRunner* Team[4]={};
    for(int32 I=0;I<4;++I)
    {
        auto* Player=World->SpawnActor<ASaltRunner>(FVector(0,I*400,2000),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!TestTrue(TEXT("Arena participants"),Player && Card)) return false;
        Player->SetPlayerState(Card);
        Card->Team=I<2 ? 0 : 1;
        Card->SetPlayerId(500+I);
        Player->bPlayedRound=true;
        Player->Health=100;
        Player->Grace=0;
        Mode->Players.Add(Player);
        Team[I]=Player;
    }
    auto* Shooter=Team[0];
    Shooter->ServerThrowGrenade(0,12);
    TestEqual(TEXT("No throw during buy"),int32(Shooter->GrenadeMask),7);
    Board->Flow.Phase=TEXT("Live");
    ++Board->Flow.Serial;
    Shooter->ServerThrowGrenade(0,12);
    Shooter->ServerThrowGrenade(255,13);
    TestEqual(TEXT("Stale and invalid throws rejected"),int32(Shooter->GrenadeMask),7);
    Shooter->Ammo.ReloadEnd=2.;
    Shooter->ServerThrowGrenade(0,13);
    TestEqual(TEXT("Reload blocks throw"),int32(Shooter->GrenadeMask),7);
    Shooter->Ammo.Cancel();
    Shooter->ServerThrowGrenade(0,13);
    Shooter->ServerThrowGrenade(1,13);
    TestEqual(TEXT("One HE and lockout"),int32(Shooter->GrenadeMask),6);
    World->TimeSeconds+=.6;
    Shooter->ServerThrowGrenade(0,13);
    ASaltGrenade* Projectile=nullptr;
    int32 Active=0;
    for(TActorIterator<ASaltGrenade> It(World);It;++It){Projectile=*It;++Active;}
    if(!TestEqual(TEXT("No HE replay"),Active,1)) return false;
    Projectile->Tick(1.44f);
    const FVector Near=Projectile->GetActorLocation();
    Team[1]->SetActorLocation(Near+FVector(-125,0,0));
    Team[2]->SetActorLocation(Near+FVector(0,125,0));
    Team[3]->SetActorLocation(Near-FVector(0,125,0));
    Team[2]->Armor=25;
    Board->Panel(Near-FVector(0,75,0),FVector(220,10,220),FLinearColor::Gray,0,true);
    Projectile->Tick(.03f);
    TestEqual(TEXT("Friendly protected"),Team[1]->Health,100);
    TestTrue(TEXT("Visible opponent loses armor then health"),Team[2]->Health<100 && Team[2]->Armor==0);
    TestEqual(TEXT("Solid wall protects opponent"),Team[3]->Health,100);
    const int32 Remaining=Team[2]->Health;
    Projectile->Tick(.2f);
    TestEqual(TEXT("Payload once"),Team[2]->Health,Remaining);
    return true;
}
#endif
