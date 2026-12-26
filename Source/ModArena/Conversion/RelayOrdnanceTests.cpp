#include "RelayGrenades.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "RelayMode.h"
#include "../ArenaInstance.h"
#include "../ArenaTeamBots.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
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
    // A team-mate owns the oldest mine in the world. Only A's queue may turn over.
    auto* Ally=Spawn(0,-1400.);
    if(!Ally) return false;
    Ally->Scorecard()->SetPlayerId(304);
    Ally->RelayRole=Relay::Warden;
    auto* Other=ARelayDetpipe::Launch(World,Ally,Center-FVector(1000,0,0),FVector::DownVector);
    if(!Other) return false;

    // Seat the oldest two on B's side of the wall. A mistaken burst on eviction
    // would hurt B, unlike the eight behind cover detonated explicitly below.
    TArray<TWeakObjectPtr<ARelayDetpipe>> Queue;
    for(int32 I=0;I<10;++I){
        World->TimeSeconds+=.75;
        auto* Mine=I<2 ? ARelayDetpipe::Launch(World,A,Center+FVector(180,I?60.:-60.,0),-FVector::ForwardVector) : Place();
        if(!Mine) return false;
        Queue.Emplace(Mine);
        if(I<2){
            Mine->Tick(.1f);
            if(!TestTrue(TEXT("Oldest mine seats on wall"),IsValid(Mine) && Mine->bStuck)) return false;
        }
        TestEqual(TEXT("Trap limit"),ARelayDetpipe::CountFor(A),FMath::Min(I+1,8));
        for(int32 J=0;J<=I;++J)
            TestEqual(FString::Printf(TEXT("Launch %d FIFO survivor %d"),I+1,J+1),Queue[J].IsValid(),J>I-8);
    }
    TestEqual(TEXT("Eviction never explodes"),int32(B->Health),200);
    TestEqual(TEXT("Owner detonates"),ARelayDetpipe::DetonateAllFor(World,A),8);
    TestEqual(TEXT("Owner queue empty"),ARelayDetpipe::CountFor(A),0);
    if(!TestTrue(TEXT("Ally survives cap and remote"),IsValid(Other) && ARelayDetpipe::CountFor(Ally)==1)) return false;
    Ally->RelayRole=Relay::Pyro;
    Other->Tick(.01f);
    TestEqual(TEXT("Changing role removes ally trap"),ARelayDetpipe::CountFor(Ally),0);
    TestEqual(TEXT("Wall blocks every trap"),int32(B->Health),200);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto* Trap=Place();
    if(!Trap) return false;
    FHitResult Contact;
    World->LineTraceSingleByChannel(Contact,Center+FVector(0,100,0),Center,ECC_Visibility);
    TestTrue(TEXT("Mine has a shootable target"),Contact.GetActor()==Trap);
    Mode->DamageModeActor(A,Trap,40,Contact,false);
    TestEqual(TEXT("Friendly shot leaves trap intact"),ARelayDetpipe::CountFor(A),1);
    if(!IsValid(Trap)) return false;
    Mode->DamageModeActor(B,Trap,17,Contact,false);
    if(!TestTrue(TEXT("Enemy hit leaves one durability"),IsValid(Trap) && Trap->Durability==1)) return false;
    Mode->DamageModeActor(Ally,Trap,1,Contact,false);
    if(!TestTrue(TEXT("Team-mate cannot finish trap"),IsValid(Trap) && Trap->Durability==1)) return false;
    Mode->DamageModeActor(B,Trap,1,Contact,false);
    TestFalse(TEXT("Disarmed trap destroyed"),IsValid(Trap));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayDetpackTest,"ModArena.Fortress.Detpack",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FRelayDetpackTest::RunTest(const FString&)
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
    auto Spawn=[&](uint8 Role,int32 Team,int32 Id,FVector Offset){
        auto* P=World->SpawnActor<ARelayRunner>(Center+Offset,FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!P || !Card) return static_cast<ARelayRunner*>(nullptr);
        P->SetPlayerState(Card);
        Card->Team=Team;
        Card->SetPlayerId(Id);
        P->RelayRole=Role;
        P->Grace=P->Shield=0;
        P->Health=200;
        P->RelayArmor=0;
        Mode->Players.Add(P);
        return P;
    };

    auto* Demo=Spawn(Relay::Warden,0,501,FVector(-300,0,0));
    auto* AllyScout=Spawn(Relay::Courier,0,502,FVector(40,0,0));
    auto* EnemyScout=Spawn(Relay::Courier,1,503,FVector(160,0,0));
    auto* EnemyHeavy=Spawn(Relay::Weaver,1,504,FVector(50,0,0));
    if(!Demo || !AllyScout || !EnemyScout || !EnemyHeavy) return false;

    // (c) Demoman Detpack plant -> enemy Scout disarm.
    TestEqual(TEXT("Fuse sanitize 5s"),ARelayDetpack::SanitizeFuse(5.f),5.f);
    TestEqual(TEXT("Fuse sanitize 20s"),ARelayDetpack::SanitizeFuse(20.f),20.f);
    TestEqual(TEXT("Fuse sanitize 50s"),ARelayDetpack::SanitizeFuse(50.f),50.f);
    TestNull(TEXT("Non-Warden cannot plant Detpack"),ARelayDetpack::PlantDetpack(World,EnemyScout,Center,5.f));

    auto* Pack=ARelayDetpack::PlantDetpack(World,Demo,Center,20.f);
    if(!TestNotNull(TEXT("Warden plants Detpack"),Pack)) return false;
    TestTrue(TEXT("Detpack armed with 20s fuse"),Pack->bArmed && Pack->Team==0 &&
        Pack->OwnerPlayerId==501 && FMath::IsNearlyEqual(Pack->FuseRemaining,20.f));
    TestNull(TEXT("Second Detpack rejected while one is active"),ARelayDetpack::PlantDetpack(World,Demo,Center,5.f));

    // Ally Scout, enemy Heavy, and out-of-range enemy Scout cannot disarm.
    Pack->Tick(0.1f);
    TestEqual(TEXT("Still armed with ally Scout, enemy Heavy, and far Scout"),ARelayDetpack::CountFor(Demo),1);
    TestFalse(TEXT("TryDisarm rejects ally Scout"),Pack->TryDisarmBy(AllyScout));
    TestFalse(TEXT("TryDisarm rejects enemy non-Scout"),Pack->TryDisarmBy(EnemyHeavy));

    // Move enemy Scout inside 120 cm disarm radius.
    EnemyScout->SetActorLocation(Center+FVector(80,0,0));
    Pack->Tick(0.1f);
    TestEqual(TEXT("Enemy Scout disarms and destroys Detpack"),ARelayDetpack::CountFor(Demo),0);
    TestEqual(TEXT("Disarm deals zero damage to Scout"),int32(EnemyScout->Health),200);

    // (d) Demoman Detpack blast breaching a FortressGrate.
    auto* GrateActor=World->SpawnActor<AActor>(Center,FRotator::ZeroRotator);
    auto* Root=NewObject<USceneComponent>(GrateActor);
    GrateActor->SetRootComponent(Root);
    Root->RegisterComponent();

    auto MakeGrate=[&](FVector Offset,FName Tag){
        auto* G=NewObject<UStaticMeshComponent>(GrateActor);
        G->SetStaticMesh(State->Block);
        G->SetWorldLocation(Center+Offset);
        G->SetWorldScale3D(FVector(0.36f,2.9f,1.9f));
        G->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        G->SetHiddenInGame(false);
        G->ComponentTags.Add(TEXT("FortressGrate"));
        G->ComponentTags.Add(Tag);
        G->RegisterComponent();
        return G;
    };
    auto* NearGrate=MakeGrate(FVector(220,0,0),TEXT("test_grate_near"));
    auto* FarGrate=MakeGrate(FVector(620,0,0),TEXT("test_grate_far"));
    EnemyScout->SetActorLocation(Center+FVector(700,0,0)); // Keep Scout out of disarm radius.
    EnemyHeavy->SetActorLocation(Center+FVector(180,0,0)); // Inside blast radius (<= 380 cm).
    EnemyHeavy->Health=200;

    auto* BreachPack=ARelayDetpack::PlantDetpack(World,Demo,Center,5.f);
    if(!TestNotNull(TEXT("Re-plant Detpack for grate breach"),BreachPack)) return false;
    BreachPack->Tick(2.5f);
    TestEqual(TEXT("Detpack still ticking at 2.5s"),ARelayDetpack::CountFor(Demo),1);
    TestTrue(TEXT("Near grate intact before detonation"),
        NearGrate->GetCollisionEnabled()!=ECollisionEnabled::NoCollision && !NearGrate->bHiddenInGame);

    BreachPack->Tick(2.6f);
    TestEqual(TEXT("Detpack consumed on detonation"),ARelayDetpack::CountFor(Demo),0);
    TestTrue(TEXT("Near grate breached (collision disabled + hidden)"),
        NearGrate->GetCollisionEnabled()==ECollisionEnabled::NoCollision && NearGrate->bHiddenInGame);
    TestTrue(TEXT("Far grate untouched (> 380 cm)"),
        FarGrate->GetCollisionEnabled()!=ECollisionEnabled::NoCollision && !FarGrate->bHiddenInGame);
    TestTrue(TEXT("Enemy inside blast radius takes heavy damage"),EnemyHeavy->Health<100);
    return !HasAnyErrors();
}
#endif
