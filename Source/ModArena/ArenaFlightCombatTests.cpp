#include "ArenaMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaTeamBots.h"
#include "ArenaGear.h"
#include "Conversion/CircuitMode.h"
#include "Conversion/CircuitPlay.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

// Exercise the actual traces, substeps, replicated flight descriptions and
// damage dispatch. This fixture intentionally bypasses inventory and input,
// which TestLoadout and the two-client TestGear exercise separately.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFlightCombatTest,"ModArena.Gear.FlightCombat",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaFlightCombatTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>();
    auto* State=World->SpawnActor<AArenaState>();
    auto* Controller=World->SpawnActor<AArenaTeamController>();
    if(!Mode || !State || !Controller) return false;
    Mode->Match=State;
    World->SetGameState(State);
    State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    State->Warmup=0;
    State->Winner=-1;
    State->GameModeClass=AArenaMode::StaticClass();
    const FVector Start(0,0,250),Aim=FVector::ForwardVector;
    auto Runner=[&](int32 Id,FVector At){
        auto* P=World->SpawnActor<AArenaRunner>(At,FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!P || !Card) return static_cast<AArenaRunner*>(nullptr);
        if(Id==1) Controller->Possess(P);
        Card->SetPlayerId(Id);
        Card->Team=Id==1?0:1;
        P->SetPlayerState(Card);
        P->Grace=P->Shield=0;
        P->Health=1000;
        Mode->Players.Add(P);
        return P;
    };
    auto* Shooter=Runner(1,Start);
    auto* Target=Runner(2,Start+Aim*160.);
    auto* Other=Runner(3,Start+Aim*500.);
    if(!Shooter || !Target || !Other) return false;
    auto& Views=State->OrbPositions.Items;
    auto Reset=[&](){
        State->Warmup=1;
        Mode->TickCores(0.f);
        Mode->AppendCoreOrbs();
        TestTrue(TEXT("No stale flights after reset"),Views.IsEmpty());
        State->Warmup=0;
        Shooter->Health=Target->Health=Other->Health=1000;
        Other->SetActorLocation(Start+FVector(0,1800,0));
    };
    auto Fire=[&](uint8 Slot,bool Alt=false){
        TestTrue(TEXT("Catalog attack dispatched"),Mode->PlayCore(Shooter,Slot,Alt,Start,Aim));
        Mode->AppendCoreOrbs();
    };
    auto Check=[&](const TCHAR* Name,uint8 Slot,bool Alt,int32 Damage,int32 Count,bool Head=false){
        Reset();
        Target->SetActorLocation(Start+FVector(160,0,Head?-74:0));
        Fire(Slot,Alt);
        TestEqual(FString(Name)+TEXT(" replicated lanes"),Views.Num(),Count);
        for(const auto& View:Views){
            TestEqual(TEXT("Launch identity"),View.Kind,Slot);
            TestEqual(TEXT("Launch alternate"),int32(View.StyleFlags&1),int32(Alt));
        }
        // Stop on the contact substep before secondary fragments can hit.
        for(int32 I=0;I<24 && Mode->CoreSim && Target->Health==1000;++I)
            Mode->TickCores(1.f/120.f);
        TestEqual(FString(Name)+TEXT(" damage"),1000-Target->Health,Damage);
        Mode->AppendCoreOrbs();
        const int32 Children=Alt && Slot==CircuitPlay::Bloom?6:Alt && Slot==CircuitPlay::Vault?5:0;
        TestEqual(FString(Name)+TEXT(" surviving fragments"),Views.Num(),Children);
        for(const auto& View:Views)
            TestTrue(TEXT("Children retain style and owner attack"),View.Kind==Slot && View.StyleFlags==3);
    };
    Check(TEXT("Comet"),4,false,100,1);
    Check(TEXT("Vortex"),5,false,115,1);
    Check(TEXT("Arc head"),6,false,8,0,true);
    Check(TEXT("Prism head"),7,false,100,0,true);
    Check(TEXT("Eclipse head"),8,false,22,1,true);
    Reset();
    Target->SetActorLocation(Start+Aim*2050.);
    Fire(6);
    TestEqual(TEXT("Arc hard cap"),Target->Health,1000);
    Other->SetActorLocation(Start+Aim*2300.);
    Fire(7);
    TestTrue(TEXT("Prism pierces both runners"),Target->Health==900 && Other->Health==900);

    State->GameModeClass=ACircuitMode::StaticClass();
    using namespace CircuitPlay;
#if WITH_EDITOR
    auto* HammerArt=State->FindComponentByClass<UArenaGearPool>();
    if(!TestNotNull(TEXT("Hammer effects pool"),HammerArt)) return false;
    for(bool Alt:{false,true}){
        Reset();
        HammerArt->ClearTransientFX();
        Target->SetActorLocation(Start+Aim*120.);
        Fire(ImpactHammer,Alt);
        TestTrue(TEXT("Hammer contact damages target"),Target->Health<1000);
        TestEqual(TEXT("Single hammer compression mark"),HammerArt->ActivePulseMarksForTest(),1);
        HammerArt->ClearTransientFX();
        Target->SetActorLocation(Start+Aim*600.);
        Fire(ImpactHammer,Alt);
        TestEqual(TEXT("No floating mark on miss"),HammerArt->ActivePulseMarksForTest(),0);
    }
#endif
    // Strike an incoming guided missile, then look away. A parry transfers
    // damage ownership but cannot leave either player steering the warhead.
    Reset();
    const FVector Defender=Start+Aim*430.;
    Target->SetActorLocation(Defender);
    auto* DefenderPC=World->SpawnActor<AArenaTeamController>();
    if(!DefenderPC) return false;
    auto* DefenderCard=Target->Scorecard();
    DefenderPC->Possess(Target);
    Target->SetPlayerState(DefenderCard);
    DefenderPC->SetControlRotation((-Aim).Rotation());
    Fire(Crown,true);
    const uint32 Missile=Shooter->GuidedMissileId;
    if(!TestTrue(TEXT("Crown entered guided view"),Missile && Views.Num()==1 && Views[0].Id==Missile)) return false;
    Mode->TickCores(.15f);
    Mode->AppendCoreOrbs();
    if(!TestTrue(TEXT("Incoming Crown in parry range"),Views.Num()==1 &&
        FVector::Dist(Views[0].Location,Defender)<260. && Views[0].Velocity.X>0.)) return false;
    const FVector Contact=Views[0].Location;
    // The same attack facing away cannot break the pilot's link.
    Mode->PlayCore(Target,ImpactHammer,true,Defender,Aim);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Crown behind the defender retains guidance"),Shooter->GuidedMissileId==Missile &&
        Views.Num()==1 && Views[0].Id==Missile && Views[0].Velocity.X>0.);
    TestTrue(TEXT("Hammer alternate dispatched"),Mode->PlayCore(Target,ImpactHammer,true,Defender,-Aim));
    Mode->AppendCoreOrbs();
    if(Views.Num()==1) AddInfo(FString::Printf(TEXT("Hammer redirect id=%u initial=%u owner=%d guide=%u speedX=%.2f atX=%.2f contactX=%.2f"),
        Views[0].Id,Missile,Views[0].LaunchPlayer,Shooter->GuidedMissileId,Views[0].Velocity.X,Views[0].Location.X,Contact.X));
    TestTrue(TEXT("Parry releases the original camera"),Shooter->GuidedMissileId==0);
    TestTrue(TEXT("Parry keeps the same missile without a fresh launch"),Views.Num()==1 && Views[0].Id==Missile &&
        Views[0].LaunchPlayer==INDEX_NONE && FVector(Views[0].Location).Equals(Contact,.01) &&
        Views[0].Velocity.X<0. && (Views[0].StyleFlags&1) && !Target->GuidedMissileId);
    DefenderPC->SetControlRotation(FRotator(0,90,0));
    Mode->TickCores(.05f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Parried Crown follows the deflection, not the defender camera"),Views.Num()==1 &&
        Views[0].Id==Missile && Views[0].Location.X<Contact.X-50. && FMath::Abs(Views[0].Location.Y-Contact.Y)<.01);
    const int32 BeforeReturn=Shooter->Health;
    Mode->TickCores(.15f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Reflected Crown reaches the original shooter and retires"),
        Shooter->Health<BeforeReturn && Views.IsEmpty() && !Shooter->GuidedMissileId && !Target->GuidedMissileId);
    DefenderPC->UnPossess();
    // The transient world owns both controllers until teardown.
    Target->SetPlayerState(DefenderCard);

    Check(TEXT("Duet"),Duet,false,22,0);
    Check(TEXT("Duet head"),Duet,false,22,0,true);
    Check(TEXT("Duet alt"),Duet,true,20,0);
    Check(TEXT("Loop"),Loop,false,45,1);
    Check(TEXT("Loop head"),Loop,false,90,1,true);
    Check(TEXT("Loop alt"),Loop,true,65,1);
    Check(TEXT("Vault"),Vault,false,32,1);
    Check(TEXT("Vault alt"),Vault,true,85,1);
    Check(TEXT("Chorus"),Chorus,false,22,1);
    Check(TEXT("Chorus alt"),Chorus,true,7,0);
    Check(TEXT("Needle"),Needle,false,50,0);
    Check(TEXT("Needle head"),Needle,false,110,0,true);
    Check(TEXT("Needle alt"),Needle,true,65,0);
    Check(TEXT("Needle alt head"),Needle,true,130,0,true);
    Check(TEXT("Nexus"),Nexus,false,45,0);
    Check(TEXT("Nexus alt"),Nexus,true,55,1);
    Check(TEXT("Bloom alt"),Bloom,true,85,1);
    Check(TEXT("Wisp"),Wisp,false,95,1);
    Check(TEXT("Crown"),Crown,false,250,1);
    Check(TEXT("Crown guided"),Crown,true,250,1);
    Check(TEXT("Translocator intercepted"),Translocator,false,1,1);
    TestFalse(TEXT("Direct pawn contact retires the beacon"),State->HasDeployedBeacon(1));
    for(uint8 Slot:{uint8(Bloom),uint8(Wisp)}){
        Reset();
        Target->SetActorLocation(Start+Aim*160.);
        Fire(Slot,Slot==Wisp);
        TestEqual(TEXT("Fan lane count"),Views.Num(),Slot==Bloom?9:3);
        Mode->TickCores(.2f);
        TestEqual(TEXT("Every lane scored once"),1000-Target->Health,Slot==Bloom?144:195);
    }

    Reset();
    Target->SetActorLocation(Start+FVector(237.5,128,0));
    Other->SetActorLocation(Start+FVector(237.5,500,0));
    Fire(Nexus,true);
    Mode->TickCores(.25f);
    Fire(Nexus);
    TestTrue(TEXT("Combo removes replicated core"),Views.IsEmpty());
    TestEqual(TEXT("Combo falloff at 128 cm"),1000-Target->Health,120);
    TestEqual(TEXT("Combo stops at 480 cm"),Other->Health,1000);

    Reset();
    auto* Wall=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Wall);
    Box->InitBoxExtent(FVector(5,160,160));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetRootComponent(Box);
    Box->RegisterComponent();
#if WITH_EDITOR
    Wall->SetActorLocation(Start+Aim*145.);
    Target->SetActorLocation(Start+Aim*400.);
    HammerArt->ClearTransientFX();
    Fire(ImpactHammer);
    TestEqual(TEXT("One mark for a wall jump"),HammerArt->ActivePulseMarksForTest(),1);
    HammerArt->ClearTransientFX();
#endif
    Wall->SetActorLocation(Start+Aim*200.);
    Target->SetActorLocation(Start+Aim*270.);
    Fire(Vault);
    for(int32 I=0;I<3;++I) Mode->TickCores(.2f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Covered enemy does not consume the mine"),Views.Num()==1 && Views[0].Field &&
        Views[0].Velocity.IsNearlyZero() && Views[0].Gravity==0.f && Target->Health==1000);
    Target->SetActorLocation(Start+Aim*115.);
    Mode->TickCores(.25f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Exposed enemy triggers and retires mine"),Views.IsEmpty() && Target->Health<1000);

    Reset();
    Target->SetActorLocation(Start+FVector(0,-1800,0));
    Fire(Translocator);
    if(!TestTrue(TEXT("One airborne beacon for the shooter"),Views.Num()==1 &&
        Views[0].BeaconOwner==1 && !Views[0].Field && State->HasDeployedBeacon(1) &&
        !State->HasDeployedBeacon(2) && !State->HasDeployedBeacon(INDEX_NONE))) return false;
    const uint32 FirstId=Views[0].Id;
    Mode->TickCores(.25f);
    Mode->AppendCoreOrbs();
    if(!TestTrue(TEXT("Wall attachment keeps its owner, normal and stationary prediction"),Views.Num()==1 &&
        Views[0].Id==FirstId && Views[0].Field && Views[0].BeaconOwner==1 &&
        Views[0].Velocity.IsNearlyZero() && Views[0].Gravity==0.f &&
        FVector(Views[0].BeaconNormal).Equals(-Aim,.001) && State->HasDeployedBeacon(1))) return false;
    const FVector BeforeTeleport=Shooter->GetActorLocation();
    Box->SetBoxExtent(FVector(90,160,240));
    Fire(Translocator,true);
    TestTrue(TEXT("Blocked teleport retains the same disc"),Views.Num()==1 && Views[0].Id==FirstId &&
        State->HasDeployedBeacon(1) && Shooter->GetActorLocation().Equals(BeforeTeleport));
    Box->SetBoxExtent(FVector(5,160,160));
    Fire(Translocator);
    TestTrue(TEXT("Replacement gets a fresh flight and clears the wall normal"),Views.Num()==1 &&
        Views[0].Id!=FirstId && !Views[0].Field && FVector(Views[0].BeaconNormal).Equals(FVector::UpVector) &&
        State->HasDeployedBeacon(1));
    Mode->TickCores(.25f);
    Fire(Translocator,true);
    TestTrue(TEXT("Teleport consumes the replacement"),Views.IsEmpty() &&
        !State->HasDeployedBeacon(1) && !Shooter->GetActorLocation().Equals(BeforeTeleport));
    Shooter->SetActorLocation(BeforeTeleport);
    Fire(Translocator);
    for(int32 I=0;I<99;++I) Mode->TickCores(.25f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Settled disc stays absent from cradle through 24.75 seconds"),State->HasDeployedBeacon(1));
    Mode->TickCores(.25f);
    Mode->TickCores(.25f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("Expiry returns disc without an action cue"),Views.IsEmpty() && !State->HasDeployedBeacon(1));
    Fire(Translocator);
    UArenaGear::ResetFor(Shooter);
    Mode->TickCores(0.f);
    Mode->AppendCoreOrbs();
    TestTrue(TEXT("New inventory life cannot inherit a beacon"),Views.IsEmpty() && !State->HasDeployedBeacon(1));
    return !HasAnyErrors();
}
#endif
