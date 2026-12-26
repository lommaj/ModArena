#include "RelayBuildables.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "RelayMode.h"
#include "../ArenaTeamBots.h"
#include "../Fortress.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"

// Run only in a disposable -WorkshopCheck -NoTeamBots Relay match.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorkshopCheck,"ModArena.Fortress.Workshop",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FWorkshopCheck::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("WorkshopCheck"))){
        AddInfo(TEXT("Requires Tools/TestWorkshop.ps1 with a live Relay world"));
        return true;
    }
    ARelayMode* Mode=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(auto* W=Context.World(); W && W->GetNetMode()==NM_Standalone && W->IsGameWorld())
            Mode=W->GetAuthGameMode<ARelayMode>();
    if(!Mode || !Mode->Match || !Mode->Fortress || Mode->Players.Num()!=1){
        AddError(TEXT("Expected one-player Relay world"));
        return false;
    }
    UWorld* World=Mode->GetWorld();
    auto* S=Mode->Match.Get();
    auto* Builder=CastChecked<ARelayRunner>(Mode->Players[0]);
    const int32 Side=Builder->Scorecard()->Team;
    S->Warmup=0;
    TArray<FVector> ActiveSpawns;
    const FVector StartAt=(Mode->GetActiveStageSpawns(Side,ActiveSpawns) && !ActiveSpawns.IsEmpty())
        ? ActiveSpawns[0] : Mode->Fortress->Spawns[Side][0];
    Builder->SetActorLocation(StartAt);
    Builder->SelectRole(Relay::Engineer);
    if(!TestEqual(TEXT("Human selects Engineer at spawn"),int32(Builder->RelayRole),int32(Relay::Engineer))) return false;
    if(S->AttackDefendGame()){
        TestTrue(TEXT("No flags in staged assault"),S->Flags.IsEmpty());
        Builder->Metal=0;
        Mode->AdvanceMode(1.f);
        TestTrue(TEXT("Spawn supplies in staged assault"),Builder->Metal>=12);
        Builder->ServerBuild(0);
        TestEqual(TEXT("Insufficient metal"),Builder->Metal,12);
        return true;
    }
    if(S->Layout!="2Fort") return false;
    using Kind=ERelayBuildKind;
    auto Place=[&](Kind Type,FVector Ground)->ARelayBuildable*{
        Builder->SetActorLocation(Ground+FVector(-115,0,90));
        Builder->GetController()->SetControlRotation(FRotator::ZeroRotator);
        Builder->ServerBuild(uint8(Type));
        for(TActorIterator<ARelayBuildable> It(World);It;++It)
            if(It->Kind==Type && It->Builder.Get()==Builder) return *It;
        return nullptr;
    };
    Builder->Metal=200;
    auto* Gun=Place(Kind::Sentry,{4900,-810,0});
    if(!TestNotNull(TEXT("Deployed gun"),Gun)) return false;
    TestEqual(TEXT("Build spends exact cost"),Builder->Metal,70);
    TestFalse(TEXT("Construction is offline"),Gun->Online(*S));
    TestFalse(TEXT("Construction cannot accept wrench"),Gun->ApplyWrench(Builder));
    Builder->Metal=200;
    TestTrue(TEXT("Unsupported replacement preserves gun"),Place(Kind::Sentry,{0,900,800})==Gun);
    TestEqual(TEXT("Rejected replacement is free"),Builder->Metal,200);
    TestTrue(TEXT("Immersed site rejected"),Place(Kind::Sentry,{0,900,0})==Gun);
    Gun->ReadyAt=0;
    Gun->ApplyDamage(20,nullptr);
    TestTrue(TEXT("Repair before upgrade"),Gun->ApplyWrench(Builder) && Gun->Health==150 && !Gun->UpgradeProgress && Builder->Metal==185);
    for(int32 Rank=2;Rank<=3;Rank++){
        Builder->Metal=200;
        for(int32 Swing=0;Swing<8;Swing++) TestTrue(TEXT("Accepted swing"),Gun->ApplyWrench(Builder));
        TestTrue(TEXT("Full upgrade"),Gun->Level==Rank && Gun->MaxHealth==(Rank==2?180:216) && Builder->Metal==0 && !Gun->UpgradeProgress);
    }
    Gun->Ammo=0;
    Gun->Rockets=0;
    Builder->Metal=200;
    TestTrue(TEXT("Reload both ammo types"),Gun->ApplyWrench(Builder) && Gun->Ammo==40 && Gun->Rockets==4 && Builder->Metal==190);
    auto* Supply=Place(Kind::Dispenser,{5150,-810,0});
    if(!TestNotNull(TEXT("Dispenser"),Supply)) return false;
    Supply->ReadyAt=0;
    Builder->Health=80;
    Supply->Tick(.016f);
    TestTrue(TEXT("Supply pulse"),Builder->Health==90 && Builder->Metal==115);
    Supply->Tick(.25f);
    TestTrue(TEXT("Station respects the one-second service interval"),Builder->Health==90 && Builder->Metal==115);
    const FVector ServedAt=Builder->GetActorLocation();
    auto* Partition=NewObject<UBoxComponent>(S);
    Partition->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Partition->SetCollisionResponseToAllChannels(ECR_Block);
    Partition->SetBoxExtent(FVector(6,36,65));
    Partition->SetWorldLocation((Supply->GetActorLocation()+ServedAt)*.5);
    Partition->RegisterComponent();
    Supply->Tick(.76f);
    TestTrue(TEXT("Station cannot supply through a map partition"),Builder->Health==90 && Builder->Metal==115);
    Partition->DestroyComponent();
    Builder->SetActorLocation(Supply->GetActorLocation()+FVector(0.,261.,0.));
    Supply->Tick(1.01f);
    TestTrue(TEXT("Station excludes out-of-range recipients"),Builder->Health==90 && Builder->Metal==115);
    Builder->SetActorLocation(ServedAt);
    Supply->Tick(1.01f);
    TestTrue(TEXT("Station resumes after a clear service interval"),Builder->Metal==140);
    Builder->Metal=200;
    auto* In=Place(Kind::TeleEntrance,{4800,580,0});
    Builder->Metal=200;
    auto* Out=Place(Kind::TeleExit,{5100,790,0});
    if(!In || !Out){AddError(TEXT("Pad placement"));return false;}
    In->ReadyAt=0;
    In->Tick(.016f);
    TestFalse(TEXT("An assembling exit is not paired"),In->Linked(*S));
    Out->ReadyAt=0;
    const int32 OwnerId=Out->OwnerPlayerId;
    Out->OwnerPlayerId=OwnerId+1;
    In->Tick(.016f);
    TestFalse(TEXT("Another engineer's exit cannot pair"),In->Linked(*S));
    Out->OwnerPlayerId=OwnerId;
    const FVector Entry=In->GetActorLocation()+FVector(0,0,80);
    Builder->SetActorLocation(Entry);
    auto* Wall=NewObject<UBoxComponent>(S);
    Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Wall->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetBoxExtent(FVector(48,48,90));
    Wall->SetWorldLocation(Out->GetActorLocation()+FVector(0,0,96));
    Wall->RegisterComponent();
    // A wall on the same actor that owns the map cannot be ignored as a unit.
    Wall->SetBoxExtent(FVector(12,48,90));
    Wall->SetWorldLocation(Gun->GetActorLocation()+FVector(-80,0,0));
    const FVector Blast=Gun->GetActorLocation()-FVector(150,0,0);
    Mode->DamageModeActorsInRadius(Blast,210,48,nullptr,S);
    TestEqual(TEXT("Wall shields building"),Gun->Health,216);
    Wall->SetWorldLocation(Out->GetActorLocation()+FVector(0,0,96));
    Mode->DamageModeActorsInRadius(Blast,210,48,nullptr,Gun);
    TestEqual(TEXT("Direct strike excluded from splash"),Gun->Health,216);
    Mode->DamageModeActorsInRadius(Blast,210,48,nullptr,nullptr);
    TestTrue(TEXT("Exposed building receives splash"),Gun->Health<216);
    In->Tick(.016f);
    TestTrue(TEXT("Obstructed exit preserves cooldown and position"),In->TeleCooldown==0 && Builder->GetActorLocation().Equals(Entry));
    TestTrue(TEXT("Blocked transfer never starts a cooldown"),In->Linked(*S) && Out->Linked(*S) &&
        In->PadReadyAt==0. && Out->PadReadyAt==0.);
    Wall->DestroyComponent();
    In->Tick(.016f);
    TestTrue(TEXT("Paired transfer"),In->TeleCooldown>0 && FVector::Dist2D(Builder->GetActorLocation(),Out->GetActorLocation())<2);
    const double Until=In->PadReadyAt;
    TestTrue(TEXT("Both ends share a five-second recharge"),!In->PadAvailable(*S) && !Out->PadAvailable(*S) &&
        Until==Out->PadReadyAt && FMath::IsNearlyEqual(Until-S->GetServerWorldTimeSeconds(),5.,.01));
    const FVector Destination=Builder->GetActorLocation();
    Builder->SetActorLocation(Entry);
    In->Tick(.2f);
    TestTrue(TEXT("Recharge prevents an immediate repeat"),Builder->GetActorLocation().Equals(Entry) &&
        In->PadReadyAt==Until && In->TeleCooldown>4.f);
    Builder->SetActorLocation(Destination);
    auto Spawn=[&](int32 Id,FVector At){
        auto* Controller=World->SpawnActor<AArenaTeamController>();
        if(!Controller->Prepare(Id,1-Side,TEXT("Target"))) return (ARelayRunner*)nullptr;
        auto* Pawn=World->SpawnActor<ARelayRunner>(At,FRotator::ZeroRotator);
        if(Pawn){
            Controller->Possess(Pawn);
            Mode->Players.Add(Pawn);
            Pawn->Health=100;
            Pawn->Grace=0;
        }
        return Pawn;
    };
    auto* Target=Spawn(10901,{4900,-190,90});
    auto* Nearby=Spawn(10902,{5020,-240,90});
    if(!Target || !Nearby) return false;
    Target->DisguiseTeam=Nearby->DisguiseTeam=Side;
    Gun->TurretYaw=90;
    Gun->Tick(.05f);
    TestEqual(TEXT("Disguised targets ignored"),Gun->Ammo,40);
    Target->DisguiseTeam=-1;
    Gun->Ammo=0;
    Gun->Tick(.06f);
    TestEqual(TEXT("Real rocket consumed"),Gun->Rockets,3);
    TestEqual(TEXT("Empty gun does no instant damage"),Target->Health,100);
    Mode->TickCores(.06f);
    TestEqual(TEXT("Rocket still flying"),Target->Health,100);
    Gun->ApplyDamage(500,nullptr);
    for(int32 I=0;I<10;++I) Mode->TickCores(.06f);
    TestEqual(TEXT("Direct impact after gun loss"),Target->Health,35);
    TestTrue(TEXT("Separate radial falloff"),Nearby->Health<100 && Nearby->Health>52);
    return true;
}
#endif
