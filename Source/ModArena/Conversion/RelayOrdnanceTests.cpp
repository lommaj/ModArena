#include "RelayGrenades.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "RelayMode.h"
#include "../ArenaInstance.h"
#include "../ArenaTeamBots.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayOrdnanceTest,"ModArena.Fortress.Ordnance",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FRelayOrdnanceTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    Context.OwningGameInstance=NewObject<UArenaInstance>(GEngine);
    World->SetGameInstance(Context.OwningGameInstance);
    FURL URL;
    URL.AddOption(TEXT("game=/Script/ModArena.RelayMode"));
    if(!TestTrue(TEXT("Relay authority"),World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode=World->GetAuthGameMode<ARelayMode>();
    auto* State=World->GetGameState<ARelayState>();
    if(!Mode || !State) return false;
    Mode->Match=State;
    State->Playlist=TEXT("CTF");
    State->Winner=-1;
    State->Warmup=0;
    State->Ready=true;
    State->bFromLobby=true;
    State->bLobbyOpen=false;
    const FVector Center(0,0,3200);
    auto Spawn=[&](int32 Team,double X){
        auto* P=World->SpawnActor<ARelayRunner>(Center+FVector(X,0,0),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!P || !Card) return static_cast<ARelayRunner*>(nullptr);
        P->SetPlayerState(Card);
        Card->Team=Team;
        Card->SetPlayerId(101+Team);
        P->Grace=P->Shield=0;
        P->Health=200;
        P->RelayArmor=0;
        Mode->Players.Add(P);
        return P;
    };
    auto* A=Spawn(0,-600.);
    auto* B=Spawn(1,220.);
    if(!A || !B) return false;
    A->RelayRole=Relay::Warden;
    auto* Wall=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Wall);
    Box->InitBoxExtent(FVector(12,180,180));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetRootComponent(Box);
    Box->RegisterComponent();
    Wall->SetActorLocation(Center+FVector(100,0,0));
    auto Blast=[&](ERelayGrenadeKind Kind){
        ARelayGrenade::DetonateEffect(World,A,0,Kind,Center,false);
    };
    auto Place=[&](){return ARelayDetpipe::Launch(World,A,Center,FVector::DownVector);};
    Blast(ERelayGrenadeKind::Conc);
    Blast(ERelayGrenadeKind::Napalm);
    Blast(ERelayGrenadeKind::EMP);
    TestTrue(TEXT("Cover blocks concussion, napalm and EMP"),B->Health==200 && !B->BurningUntil && !B->ConcussedUntil);
    for(int32 I=0;I<9;++I) if(!Place()) return false;
    TestEqual(TEXT("Trap limit"),ARelayDetpipe::CountFor(A),8);
    TestEqual(TEXT("Owner detonates"),ARelayDetpipe::DetonateAllFor(World,A),8);
    TestEqual(TEXT("Wall blocks every trap"),int32(B->Health),200);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto* Trap=Place();
    if(!Trap) return false;
    FHitResult Contact;
    World->LineTraceSingleByChannel(Contact,Center+FVector(0,100,0),Center,ECC_Visibility);
    TestTrue(TEXT("Mine has a shootable target"),Contact.GetActor()==Trap);
    Mode->DamageModeActor(A,Trap,40,Contact,false);
    TestEqual(TEXT("Friendly shot leaves trap intact"),ARelayDetpipe::CountFor(A),1);
    Mode->DamageModeActor(B,Trap,40,Contact,false);
    TestEqual(TEXT("Enemy can disarm without detonation"),ARelayDetpipe::CountFor(A),0);
    TestEqual(TEXT("Disarming causes no splash"),int32(B->Health),200);
    if(!Place()) return false;
    A->ServerDetonatePipes();
    TestTrue(TEXT("Exposed enemy takes trap damage"),B->Health<200);
    const int32 AfterTrap=B->Health;
    B->Grace=1.f;
    Blast(ERelayGrenadeKind::Conc);
    Blast(ERelayGrenadeKind::Napalm);
    TestTrue(TEXT("Spawn protection covers statuses"),B->Health==AfterTrap && !B->BurningUntil && !B->ConcussedUntil);
    B->Grace=0;
    Blast(ERelayGrenadeKind::Napalm);
    const int32 AfterBlast=B->Health;
    const double First=B->NextScorch;
    TestTrue(TEXT("Napalm starts a real burn"),AfterBlast<AfterTrap && First>0 && B->BurningUntil>First);
    RelayBlast::Ignite(*B,*A,First-.1,2.4);
    TestTrue(TEXT("Fire refresh cannot delay damage"),B->NextScorch==First);
    Mode->TickBurn(*B,First+.01);
    TestEqual(TEXT("Exactly one scorch tick"),int32(B->Health),AfterBlast-3);
    A->SetActorLocation(Center);
    B->Scorecard()->Team=0;
    RelayBlast::Airblast(*A,Center,FVector::ForwardVector);
    TestTrue(TEXT("Friendly airblast extinguishes"),!B->BurningUntil && !B->NextScorch);

    // Real fixed-step rocket. The second victim is lateral to the point of
    // contact so the direct target's capsule cannot intercept the splash ray.
    auto* Controller=World->SpawnActor<AArenaTeamController>();
    if(!Controller || !Controller->Prepare(301,0,TEXT("Pyro"))) return false;
    Controller->Possess(A);
    A->SetActorLocation(Center-FVector(600,0,0));
    A->RelayRole=Relay::Pyro;
    A->RelayWeaponSlot=1;
    A->Grace=A->Shield=0;
    B->Scorecard()->Team=1;
    B->Health=200;
    auto* C=Spawn(1,450.);
    if(!C) return false;
    C->Scorecard()->SetPlayerId(303);
    C->SetActorLocation(Center+FVector(108,130,0));
    if(!TestTrue(TEXT("Launch incendiary"),Mode->LaunchRelayProjectile(A,Relay::Pyro,false,
        A->GetActorLocation(),FVector::ForwardVector))) return false;
    Mode->TickCores(.05f);
    TestTrue(TEXT("No premature burn"),!B->BurningUntil && !C->BurningUntil);
    for(int32 I=0;I<14;++I) Mode->TickCores(.05f);
    TestTrue(TEXT("Incendiary contact ignites"),B->Health<200 && B->BurningUntil>0 && B->NextScorch>0);
    TestTrue(TEXT("Incendiary splash ignites"),C->Health<200 && C->Health>B->Health && C->NextScorch>0);
    return !HasAnyErrors();
}
#endif
