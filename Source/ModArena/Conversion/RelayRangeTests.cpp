#include "RelayMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayRangeTest,"ModArena.Relay.LongRange",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FRelayRangeTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Relay world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<ARelayMode>();
    auto* State=World->SpawnActor<ARelayState>();
    if(!Mode || !State) return false;
    Mode->Match=State;
    World->SetGameState(State);
    State->GameModeClass=ARelayMode::StaticClass();
    State->Playlist=TEXT("CTF");
    State->Warmup=0;
    State->Winner=-1;
    State->bFromLobby=true;
    State->bLobbyOpen=false;

    const FVector Start(0,0,92);
    auto Runner=[&](int32 Team){
        auto* P=World->SpawnActor<ARelayRunner>(Start+FVector(Team*7900,0,0),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!P || !Card) return static_cast<ARelayRunner*>(nullptr);
        Card->SetPlayerId(1+Team);
        Card->Team=Team;
        P->SetPlayerState(Card);
        P->Volume=0;
        P->Grace=P->Shield=0;
        // Exercise the deterministic unresolved capsule fallback, including
        // eye-height contacts on a distant target.
        P->GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mode->Players.Add(P);
        return P;
    };
    auto* A=Runner(0);
    auto* B=Runner(1);
    if(!A || !B) return false;
    auto Shot=[&](uint8 Role,int32 Range,bool Alt=false,int32 Height=0){
        A->RelayRole=Role;
        A->RotaryStep=0;
        B->SetActorLocation(Start+FVector(Range,0,0));
        B->Health=200;
        TestTrue(TEXT("Relay resolves trace"),Mode->PlayConversionAction(A,Alt,Start+FVector(0,0,Height),FVector::ForwardVector));
        return 200-B->Health;
    };
    TestEqual(TEXT("Kite body at 79 m"),Shot(Relay::Kite,7900),62);
    TestEqual(TEXT("Kite head at 79 m"),Shot(Relay::Kite,7900,false,70),115);
    TestTrue(TEXT("Distant headshot confirmation"),A->HitMarkerTier==1 && A->Confirm>0);
    TestEqual(TEXT("Kite outside 80 m"),Shot(Relay::Kite,8100),0);
    TestTrue(TEXT("Open-sky miss clears prior hit"),A->Cue==8 && A->Confirm==0 && A->HitMarkerTime==0);
    TestEqual(TEXT("Weaver first round at 44 m"),Shot(Relay::Weaver,4400),16);
    TestEqual(TEXT("Weaver outside 45 m"),Shot(Relay::Weaver,4600),0);
    TestEqual(TEXT("Kite alternate at 79 m"),Shot(Relay::Kite,7900,true),75);
    B->Scorecard()->Team=0;
    TestEqual(TEXT("Friendly hit does no damage"),Shot(Relay::Kite,7900),0);
    TestTrue(TEXT("Immune ally cannot confirm a hit"),A->Cue==8 && A->Confirm==0 && A->HitMarkerTime==0);
    B->Scorecard()->Team=1;

    auto* Wall=World->SpawnActor<AActor>();
    if(!Wall) return false;
    auto* Box=NewObject<UBoxComponent>(Wall);
    Box->InitBoxExtent(FVector(20,200,200));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetRootComponent(Box);
    Box->RegisterComponent();
    Wall->SetActorLocation(Start+FVector(4000,0,0));
    TestEqual(TEXT("Cover stops Kite"),Shot(Relay::Kite,7900),0);
    TestEqual(TEXT("Armor piercing respects cover"),Shot(Relay::Kite,7900,true),0);
    TestEqual(TEXT("Cover stops Weaver"),Shot(Relay::Weaver,4400),0);
    return !HasAnyErrors();
}
#endif
