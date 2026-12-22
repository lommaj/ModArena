#include "ArenaMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBaseCombatTest,"ModArena.Gear.BaseCombat",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaBaseCombatTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Combat world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>();
    auto* State=World->SpawnActor<AArenaState>();
    if(!Mode || !State) return false;
    Mode->Match=State;
    State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Warmup=0;
    State->Winner=-1;
    auto Runner=[World](int32 Id,int32 Team,FVector At){
        auto* P=World->SpawnActor<AArenaRunner>(At,FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!P || !Card) return static_cast<AArenaRunner*>(nullptr);
        Card->SetPlayerId(Id);
        Card->Team=Team;
        P->SetPlayerState(Card);
        P->Grace=0.f;
        return P;
    };
    auto* Shooter=Runner(1,0,FVector(0,0,90));
    auto* Target=Runner(2,1,FVector(250,0,156));
    if(!TestNotNull(TEXT("Shooter"),Shooter) || !TestNotNull(TEXT("Target"),Target)) return false;
    Mode->Players={Shooter,Target};
    const FVector Eye=Shooter->Eyes->GetComponentLocation();
    const FVector Aim=FVector::ForwardVector;
    auto Place=[&](FVector At){
        Target->Health=200;
        Target->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    };
    const int32 Delays[]={100,950,75,360};
    for(int32 Slot=0;Slot<UE_ARRAY_COUNT(Delays);++Slot)
        TestEqual(TEXT("Stock interval in ms"),int32(ArenaCatalog::Base[Slot].DelayMS),Delays[Slot]);

    // Go through the game-mode dispatch. Calling PlayCore directly here
    // would miss a regression where slot zero bypasses the catalog.
    for(const TCHAR* Playlist:{TEXT("DM"),TEXT("TDM"),TEXT("CTF")}){
        State->Playlist=Playlist;
        for(bool Bot:{false,true}){
            Shooter->Scorecard()->SetIsABot(Bot);
            Target->Scorecard()->SetIsABot(!Bot);
            Place(Eye+250.*Aim);
            Mode->Pulse(Shooter,false);
            TestEqual(FString::Printf(TEXT("%s Pulse body, bot shooter %d"),Playlist,int32(Bot)),200-Target->Health,10);
            Place(Eye+250.*Aim-FVector(0,0,74));
            Mode->Pulse(Shooter,false);
            TestEqual(FString::Printf(TEXT("%s Pulse head, bot shooter %d"),Playlist,int32(Bot)),200-Target->Health,15);
        }
    }
    auto Fire=[&](uint8 Slot,FVector At,bool Heavy=false){
        Place(At);
        TestTrue(TEXT("Attack dispatched"),Mode->PlayCore(Shooter,Slot,Heavy,Eye,Aim));
        return 200-Target->Health;
    };
    TestEqual(TEXT("Tide eleven body hits"),Fire(1,Eye+180.*Aim),110);
    TestEqual(TEXT("Tide head pellets capped at ten each"),Fire(1,Eye+135.*Aim-FVector(0,0,72)),110);
    TestEqual(TEXT("Nova body"),Fire(2,Eye+250.*Aim),12);
    TestEqual(TEXT("Nova head"),Fire(2,Eye+250.*Aim-FVector(0,0,74)),18);
    const FVector Center=Shooter->GetActorLocation();
    TestEqual(TEXT("Flux at reach"),Fire(3,Center+220.*Aim),55);
    TestEqual(TEXT("Flux heavy"),Fire(3,Center+160.*Aim,true),80);
    TestEqual(TEXT("Flux beyond reach"),Fire(3,Center+221.*Aim),0);
    TestEqual(TEXT("Flux behind"),Fire(3,Center-160.*Aim),0);
    Target->Grace=1.f;
    TestEqual(TEXT("Grace prevents starter damage"),Fire(0,Eye+250.*Aim),0);
    Target->Grace=0.f;
    Target->Scorecard()->Team=0;
    TestEqual(TEXT("CTF teammate protected"),Fire(0,Eye+250.*Aim),0);
    return true;
}
#endif
