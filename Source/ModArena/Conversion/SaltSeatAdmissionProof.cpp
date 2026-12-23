#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SaltRun.h"
#include "SaltContinuity.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltSeatAdmissionTest,"ModArena.Salt.SeatAdmission",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSaltSeatAdmissionTest::RunTest(const FString&)
{
    // Supply the connection challenge locally. The real controller RPC
    // implementation, server admission, reservation and restore run unchanged.
    // This transient world has no local players, viewport, sockets or saved keys.
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Disposable world"),World)) return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    Context.OwningGameInstance=NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(Context.OwningGameInstance);
    FURL URL;
    URL.AddOption(TEXT("game=/Script/ModArena.SaltRunMode"));
    if(!TestTrue(TEXT("Salt authority"),World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode=World->GetAuthGameMode<ASaltRunMode>();
    auto* State=World->GetGameState<ASaltRunState>();
    if(!TestTrue(TEXT("Local controller fixture"),Mode && State && !World->GetNetDriver())) return false;
    Mode->Match=State;
    Mode->ConfigureMatch();
    State->bFromLobby=State->bHumansOnly=State->bLobbyOpen=State->Ready=true;
    State->BotSlots=0;
    FGuid& Room=Mode->RoomId;
    FGuid OtherRoom;
    SaltContinuity::FKeyPair Owner,Guard,Stranger,OtherSeries;
    if(!TestTrue(TEXT("Independent room and client identities"),
        SaltContinuity::NewChallenge(Room) && SaltContinuity::NewChallenge(OtherRoom) && Room!=OtherRoom &&
        Owner.Generate(Room) && Guard.Generate(Room) && Stranger.Generate(Room) && OtherSeries.Generate(OtherRoom))) return false;

    struct FAttempt {
        ASaltSeatController* PC=nullptr;
        TArray<uint8> Key,Proof;
        void Submit() const { PC->ServerProof_Implementation(Key,Proof); }
    };
    int32 NextId=256;
    auto Prepare=[&](FAttempt& Request,const SaltContinuity::FKeyPair& Client,const FGuid& Series){
        auto* PC=World->SpawnActor<ASaltSeatController>();
        auto* Card=PC?PC->GetPlayerState<AArenaPlayer>():nullptr;
        if(!TestTrue(TEXT("New controller and player state"),Card && !PC->GetPawn() && !PC->IsLocalController())) return false;
        Card->SetPlayerId(NextId++);
        Card->SetPlayerName(TEXT("Same guest"));
        Request.PC=PC;
        PC->ChallengeUntil=State->GetServerWorldTimeSeconds()+12.;
        return TestTrue(TEXT("Fresh proof is valid in its original series"),
            SaltContinuity::NewChallenge(PC->Challenge) && Client.GetPublicKey(Request.Key) &&
            Client.Sign(Series,PC->Challenge,Request.Proof) &&
            SaltContinuity::Verify(Series,PC->Challenge,Request.Key,Request.Proof));
    };
    auto Refuse=[&](const TCHAR* Label,const FAttempt& Request){
        const int32 Count=Mode->Players.Num();
        const auto* Seat=Mode->ReservedSeat.Get();
        const double Until=State->ReconnectUntil;
        Request.Submit();
        return TestTrue(Label,!IsValid(Request.PC) && !Request.PC->Challenge.IsValid() &&
            Request.PC->Enrolled.IsEmpty() && Mode->Players.Num()==Count &&
            Mode->ReservedSeat.Get()==Seat && State->ReconnectUntil==Until);
    };

    FAttempt Expired,Idle,WrongRoom,First,Duplicate,Second;
    if(!Prepare(Expired,Owner,Room)) return false;
    World->TimeSeconds+=12.;
    if(!Refuse(TEXT("Valid proof at the exact challenge deadline is too late"),Expired)) return false;
    if(!Prepare(Idle,Owner,Room)) return false;
    World->TimeSeconds+=12.25;
    Mode->Tick(0.f);
    if(!TestTrue(TEXT("Unanswered challenge expires without a response"),!IsValid(Idle.PC) &&
        !Idle.PC->Challenge.IsValid() && Mode->Players.IsEmpty())) return false;
    if(!Prepare(WrongRoom,OtherSeries,OtherRoom) ||
       !Refuse(TEXT("Valid proof bound to another series cannot enroll"),WrongRoom)) return false;

    if(!Prepare(First,Owner,Room)) return false;
    First.Submit();
    auto* P=Cast<ASaltRunner>(First.PC->GetPawn());
    if(!TestTrue(TEXT("Admission consumes the challenge"),IsValid(First.PC) && P && P->Scorecard() &&
        First.PC->Enrolled==First.Key && !First.PC->Challenge.IsValid() && Mode->Players.Num()==1)) return false;
    First.Submit();
    if(!TestTrue(TEXT("Same response on the same controller has no second effect"),
        IsValid(First.PC) && First.PC->GetPawn()==P && First.PC->Enrolled==First.Key &&
        Mode->Players.Num()==1 && !First.PC->Challenge.IsValid())) return false;
    if(!Prepare(Duplicate,Owner,Room) ||
       !Refuse(TEXT("A different live connection cannot share the enrolled key"),Duplicate)) return false;
    if(!Prepare(Second,Guard,Room)) return false;
    Second.Submit();
    if(!TestTrue(TEXT("Independent second seat"),IsValid(Second.PC) && Second.PC->GetPawn() &&
        Second.PC->Enrolled==Second.Key && Mode->Players.Num()==2)) return false;

    State->bLobbyOpen=false;
    Mode->StartLifecycle();
    if(!TestTrue(TEXT("Reach Buy"),Mode->SignalPhase("StartGame") && State->Flow.Phase=="Buy")) return false;
    const int32 Serial=State->Flow.Serial;
    P->Credits=6000;
    P->ServerOrder(1,false,Serial);  // Wave ($2700)
    P->ServerOrder(3,false,Serial);  // exchange for Skip ($1250)
    P->ServerOrder(INDEX_NONE,true,Serial); // Kevlar ($650)
    if(!TestTrue(TEXT("Normal exchange then armor"),P->Kit==3 && P->Credits==4100 && P->Armor==100 && P->bCarriedKit))
        return false;
    P->Scorecard()->Frags=3;
    P->Scorecard()->Deaths=2;
    const int32 Team=P->Scorecard()->Team;
    World->TimeSeconds+=3.125;
    const double Left=State->Flow.Deadline-State->GetServerWorldTimeSeconds();
    auto Depart=[&](ASaltSeatController* PC){
        PC->Destroy();
        if(!TestTrue(TEXT("Disconnected player has a reservation"),Mode->SuspendRound() &&
            State->ReconnectUntil==State->GetServerWorldTimeSeconds()+25.)) return false;
        Mode->Tick(0.f); // normal removal of a disconnected pawn
        return TestTrue(TEXT("Only the waiting controller remains"),Mode->Players.Num()==1 &&
            Mode->Players[0].Get()==Second.PC->GetPawn());
    };
    if(!Depart(First.PC)) return false;
    FAttempt Impostor,Replay,Stale,Returning;
    if(!Prepare(Impostor,Stranger,Room) ||
       !Refuse(TEXT("Fresh valid proof with identical alias cannot claim the reserved seat"),Impostor)) return false;
    if(!Prepare(Replay,Owner,Room)) return false;
    Replay.Proof=First.Proof;
    if(!Refuse(TEXT("Old signature under the correct enrolled key cannot answer a new challenge"),Replay)) return false;
    if(!Prepare(Stale,Owner,Room)) return false;
    World->TimeSeconds+=12.;
    if(!Refuse(TEXT("Expired challenge cannot consume a still-current reservation"),Stale)) return false;
    if(!Prepare(Returning,Owner,Room)) return false;
    World->TimeSeconds+=.875;
    Returning.Submit();
    auto* Restored=Cast<ASaltRunner>(Returning.PC->GetPawn());
    if(!TestTrue(TEXT("Only the fresh owner proof restores the same team and scores"),
        IsValid(Returning.PC) && !Returning.PC->Challenge.IsValid() && Restored && Restored->Scorecard() &&
        Restored->Scorecard()->Team==Team && Restored->Scorecard()->Frags==3 && Restored->Scorecard()->Deaths==2 &&
        !Mode->SuspendRound() && State->ReconnectUntil==0 && Mode->Players.Num()==2)) return false;
    if(!TestTrue(TEXT("No phase restart, lost time, duplicated kit or extra award"),
        State->Flow.Phase=="Buy" && State->Flow.Serial==Serial &&
        State->Flow.Deadline-State->GetServerWorldTimeSeconds()==Left && State->Drops.IsEmpty() &&
        Restored->Kit==3 && Restored->Armor==100 && Restored->bCarriedKit)) return false;
    Restored->Credits=6000;
    Restored->PrimaryPaidThisRound=SaltShop::DollarCost(3);
    Restored->ServerOrder(1,false,Serial);
    if(!TestTrue(TEXT("The exchanged item retains its same-Buy trade value"),
        Restored->Kit==1 && Restored->Credits==6000-(SaltShop::DollarCost(1)-SaltShop::DollarCost(3)) && Restored->Armor==100)) return false;
    if(!Depart(Returning.PC)) return false;
    World->TimeSeconds+=25.;
    FAttempt Late;
    return Prepare(Late,Owner,Room) &&
        Refuse(TEXT("Unexpired proof cannot claim a seat at its reservation deadline"),Late);
}
#endif
