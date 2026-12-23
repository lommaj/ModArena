#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SaltRun.h"
#include "../Saltworks.h"
#include "Engine/Engine.h"
#include "../ArenaInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltSeriesTest,"ModArena.Salt.Series",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FSaltSeriesTest::RunTest(const FString&)
{
    // Each digit names the side that should win one round. Attackers have
    // to hold a site. Defenders have to keep both sites clear until timeout.
    // No score, balance, goal or lifecycle snapshot is written by the proof.
    auto Series=[&](const TCHAR* Option,int32 Regulation,const FString& Wins,bool LoseRoster=false){
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        if(!TestNotNull(TEXT("Transient series world"),World)) return false;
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
        if(*Option) URL.AddOption(Option);
        if(!TestTrue(TEXT("Salt authority"),World->SetGameMode(URL))) return false;
        World->InitializeActorsForPlay(URL);
        auto* Mode=World->GetAuthGameMode<ASaltRunMode>();
        auto* Board=World->GetGameState<ASaltRunState>();
        if(!TestTrue(TEXT("Local server fixture"),Mode && Board && !World->GetNetDriver())) return false;
        Mode->Match=Board;
        Mode->ConfigureMatch();
        Board->bFromLobby=Board->bHumansOnly=Board->Ready=true;
        Board->BotSlots=0;
        Mode->StartLifecycle();

        const auto& Flow=Board->Flow;
        auto Check=[&](const TCHAR* Label,bool Pass){
            if(!Pass) AddError(FString::Printf(
                TEXT("Salt %s path=%s round=%d phase=%s serial=%d score=%d-%d goal=%d winner=%d failed %s"),
                *Option?Option:TEXT("default"),*Wins,Board->Round,*Flow.Phase.ToString(),Flow.Serial,
                Board->TeamScores.X,Board->TeamScores.Y,Board->Rules.Goal,Board->Winner,Label));
            return Pass;
        };
        auto Now=[&]{return Board->GetServerWorldTimeSeconds();};
        auto Phase=[&](FName Name,FName Cause,int32 Seconds,int32 Serial){
            return Flow.Phase==Name && Flow.Cause==Cause && Flow.Serial==Serial && Flow.Seconds==Seconds &&
                Flow.Deadline==(Seconds?Now()+Seconds:0.) && Board->PhaseSecondsLeft()==Seconds;
        };
        auto BeforeDeadline=[&]{
            const int32 Serial=Flow.Serial;
            World->TimeSeconds+=Flow.Deadline-Now()-.125;
            Mode->AdvanceLifecycle(Now());
            return Flow.Serial==Serial && Board->PhaseSecondsLeft()==1 && !Flow.Expired(Now());
        };
        auto AtDeadline=[&]{
            World->TimeSeconds+=.125;
            return Flow.Deadline==Now() && Flow.Expired(Now()) && Board->PhaseSecondsLeft()==0;
        };
        int32 NextId=400;
        auto Join=[&](int32 Team)->ASaltRunner*{
            auto* PC=World->SpawnActor<ASaltSeatController>();
            auto* Card=PC?PC->GetPlayerState<AArenaPlayer>():nullptr;
            if(!Card) return nullptr;
            Card->SetPlayerId(NextId++);
            Card->PreferredTeam=Team;
            Mode->AddRunner(PC);
            return Card->Team==Team?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        };
        if(!Check(TEXT("configured lobby"),Phase("Lobby","Start",0,1) && Board->Rules.Goal==Regulation &&
            !Board->Overtime && Board->Winner<0 && Board->Playlist=="SALTRUN")) return false;
        ASaltRunner* P[2]={Join(0),Join(1)};
        if(!Check(TEXT("two opposing seats"),P[0] && P[1] && Mode->Players.Num()==2 &&
            Phase("Buy","StartGame",20,2))) return false;
        if(!*Option){
            // Exercise the same row handlers as setup. A normal DM target of
            // three must not select overtime when Salt is activated.
            auto& Menu=*P[0];
            Menu.FrontPage=0;
            Menu.ChoiceMode=6;
            Menu.GoalChoice=2;
            if(!Check(TEXT("short default despite DM score limit"),
                Menu.LobbyOptions(false,false).Contains(TEXT("?Target=2?")))) return false;
            Menu.FrontAction(2,1);
            const FString Solo=Menu.LobbyOptions(false,false),Host=Menu.LobbyOptions(true,false);
            if(!Check(TEXT("extended bot and local room URLs"),Menu.bSaltSeries &&
                Solo.Contains(TEXT("?Mode=SALTRUN?")) && Solo.Contains(TEXT("?Target=3?")) &&
                Solo.EndsWith(TEXT("?Front=Match")) && Host.Contains(TEXT("?Target=3?")) &&
                Host.Contains(TEXT("?Front=Room?listen?")))) return false;
            Menu.RememberLobbySettings();
            Menu.bSaltSeries=false;
            Menu.RestoreLobbySettings();
            if(!Check(TEXT("series survives lobby restoration"),Menu.bSaltSeries)) return false;
            Menu.FrontAction(2,-1);
            if(!Check(TEXT("short series is selectable"),!Menu.bSaltSeries &&
                Menu.LobbyOptions(true,false).Contains(TEXT("?Target=2?")))) return false;
            Menu.FrontAction(2,1);
            // Unified Game mode cycles away and back on Play without losing the series preference,
            // while Manage mods (row 4) opens page 6 without clearing the active series until Restore base game.
            TGuardValue<bool> Setup(Board->bLobbyOpen,true);
            Menu.FrontAction(1,1);
            if(!Check(TEXT("unified mode cycles to Surge"),Menu.FrontPage==0 && Menu.ChoiceMode==7)) return false;
            Menu.FrontAction(1,-1);
            if(!Check(TEXT("unified mode returns to Salt with series intact"),Menu.FrontPage==0 && Menu.ChoiceMode==6 &&
                Menu.bSaltSeries && Menu.LobbyOptions(false,false).Contains(TEXT("?Target=3?")))) return false;
            Menu.FrontAction(5,1);
            if(!Check(TEXT("manage mods retains Salt setup"),Menu.FrontPage==6 && Menu.ChoiceMode==6 &&
                Menu.ModIndex==3 && Menu.LobbyOptions(false,false).Contains(TEXT("?Target=3?")))) return false;
            Menu.FrontAction(2,1);
            if(!Check(TEXT("switch back to base uses base target"),Menu.ChoiceMode==0 &&
                Menu.LobbyOptions(false,false).Contains(TEXT("?Target=0?")))) return false;
        }
        // The default series includes two winners on one side. Its team can
        // only score once, yet both members must receive the full payout.
        auto* Extra=!*Option?Join(0):nullptr;
        if(!Check(TEXT("additional active seat"),*Option || Extra)) return false;
        int32 ExtraCredits=SaltShop::StartingCash;
        int32 Credits[]={SaltShop::StartingCash,SaltShop::StartingCash},Armor[]={0,0};
        int32 Streak[]={0,0};
        FIntPoint Score(0,0);
        int32 Goal=Regulation;
        for(int32 I=0;I<Wins.Len();++I){
            const int32 Winner=Wins[I]-TEXT('0');
            const int32 Attack=I%2;
            const int32 Serial=2+3*I;
            const bool Final=I+1==Wins.Len() && !LoseRoster;
            auto Aligned=[&]{
                return Board->Round==I+1 && Board->Attacking==Attack && Board->TeamScores==Score &&
                    Board->Rules.Goal==Goal && !Board->Overtime && Board->Winner<0 &&
                    P[0]->Scorecard()->Team==0 && P[1]->Scorecard()->Team==1 &&
                    P[Attack]->GetActorLocation().Equals(Saltworks::Start(0,0),.1) &&
                    P[1-Attack]->GetActorLocation().Equals(Saltworks::Start(1,0),.1);
            };
            if(!Check(TEXT("side swap, score and fresh Buy"),Aligned() &&
                Phase("Buy",I?FName("Timeout"):FName("StartGame"),20,Serial) &&
                !Mode->AllowContact(P[0]) && Board->Site==-1 && !Board->Progress)) return false;
            for(int32 Side=0;Side<2;++Side){
                auto* Buyer=P[Side];
                if(!Check(TEXT("survivor inventory at Buy"),Buyer->Health==100 && !Buyer->bPlayedRound &&
                    Buyer->Kit==(I?Side+1:0) && Buyer->bCarriedKit==(I!=0) && !Buyer->bUtilitySpent &&
                    Buyer->Credits==Credits[Side] && Buyer->Armor==Armor[Side])) return false;
                if(!I){
                    Buyer->Credits=6000;
                    Credits[Side]=6000;
                    Buyer->ServerOrder(Side+1,false,Serial);
                    Credits[Side]-=SaltShop::DollarCost(Side+1);
                }else{
                    Buyer->ServerOrder(0,false,Serial); // Carried gear has no refund.
                    Buyer->ServerOrder(3,false,Serial-3); // Previous Buy cannot spend a new balance.
                }
                if(I==Side){
                    Buyer->ServerOrder(INDEX_NONE,true,Serial);
                    Credits[Side]-=SaltShop::ArmorCost;
                    Armor[Side]=SaltShop::ArmorCapacity;
                }
            }
            if(!Check(TEXT("Buy deadline"),BeforeDeadline() && AtDeadline())) return false;
            P[0]->ServerOrder(0,false,Serial);
            Mode->AdvanceLifecycle(Now());
            if(!Check(TEXT("exactly one Live transition"),Phase("Live","Timeout",80,Serial+1) &&
                Aligned() && Mode->AllowContact(P[0]) && (!Extra || Extra->bPlayedRound))) return false;
            P[0]->ServerOrder(0,false,Serial+1);
            for(int32 Side=0;Side<2;++Side)
                if(!Check(TEXT("accepted orders survive reset, late orders rejected"),P[Side]->bPlayedRound &&
                    P[Side]->Kit==Side+1 && P[Side]->Credits==Credits[Side] && P[Side]->Armor==Armor[Side])) return false;
            if(I==0){
                Mode->HurtPlayer(P[0],10,P[1]);
                Armor[0]=95;
                if(!Check(TEXT("partial armor pool"),P[0]->Health==95 && P[0]->Armor==95)) return false;
            }
            auto* Late=Final && Extra?Join(1):nullptr;
            if(Final && Extra && !Check(TEXT("late guest watches"),Late && !Late->Health &&
                !Late->bPlayedRound && Late->Credits==SaltShop::StartingCash)) return false;
            const bool Elimination=Final && Extra;
            if(Elimination){
                Mode->HurtPlayer(P[1],200,P[0]);
                Credits[0]=FMath::Min(SaltShop::MaxCash,Credits[0]+SaltShop::KillReward(P[0]->Kit));
                if(!Check(TEXT("eliminated participant retains payout eligibility"),!P[1]->Health &&
                    !P[1]->Kit && !P[1]->Armor && !P[1]->bCarriedKit && P[1]->bPlayedRound)) return false;
                Mode->AdvanceMode(.01f);
            }else if(Winner==Attack){
                P[Attack]->SetActorLocation(Saltworks::Site(I%2)+FVector(0,0,88));
                World->TimeSeconds+=4.75;
                Mode->AdvanceMode(4.75f);
                if(!Check(TEXT("site short of completion"),Board->Progress==95 && Flow.Phase=="Live" &&
                    Board->TeamScores==Score)) return false;
                World->TimeSeconds+=.25;
                Mode->AdvanceMode(.25f);
            }else{
                if(!Check(TEXT("Live deadline"),BeforeDeadline() && Mode->AllowContact(P[0]) &&
                    AtDeadline() && !Mode->AllowContact(P[0]))) return false;
                Mode->FinishSide(Attack); // Late objective cannot beat the clock.
                if(!Check(TEXT("no score before authoritative timeout"),Board->TeamScores==Score && Flow.Phase=="Live")) return false;
                Mode->AdvanceLifecycle(Now());
            }
            ++Score[Winner];
            if(Goal==3 && Score==FIntPoint(2,2)) Goal=4;
            const FName Cause=Elimination || Winner==Attack?FName("RoundWon"):FName("Timeout");
            if(!Check(TEXT("round outcome and series target"),Phase("RoundEnd",Cause,4,Serial+2) &&
                Board->TeamScores==Score && Board->Rules.Goal==Goal && !Board->Overtime &&
                Board->Winner==(Final?Winner:-1) && (Score[Winner]==Goal)==Final &&
                Board->Attacking==Attack && Board->Round==I+1 && Board->Site==-1 &&
                !Board->Progress && Board->Drops.IsEmpty() && !Mode->AllowContact(P[0]))) return false;
            Mode->FinishSide(Winner);
            Mode->AdvanceLifecycle(Now());
            Mode->AdvanceMode(.25f);
            const int32 Loser=1-Winner;
            const int32 WinPay=SaltShop::RoundWinBonus;
            const int32 LossPay=SaltShop::LossBonus(Streak[Loser]);
            Streak[Winner]=0;
            Streak[Loser]=FMath::Min(SaltShop::MaxLossStreak,Streak[Loser]+1);
            for(int32 Side=0;Side<2;++Side) Credits[Side]=FMath::Min(SaltShop::MaxCash,Credits[Side]+(Winner==Side?WinPay:LossPay));
            ExtraCredits=FMath::Min(SaltShop::MaxCash,ExtraCredits+(Winner==0?WinPay:LossPay));
            auto PaidOnce=[&]{
                return Board->TeamScores==Score && !P[0]->bPlayedRound && !P[1]->bPlayedRound &&
                    P[0]->Credits==Credits[0] && P[1]->Credits==Credits[1] &&
                    (!Extra || (!Extra->bPlayedRound && Extra->Credits==ExtraCredits)) &&
                    (!Late || (!Late->bPlayedRound && Late->Credits==SaltShop::StartingCash));
            };
            if(!Check(TEXT("exactly one payout per participant"),PaidOnce())) return false;
            if(Final){
                Mode->Tick(0);
                if(!Check(TEXT("single MatchWon to Results"),Phase("Results","MatchWon",0,Serial+3))) return false;
                World->TimeSeconds+=85.;
                Mode->Tick(0);
                if(!Check(TEXT("terminal results"),Phase("Results","MatchWon",0,Serial+3) && PaidOnce() &&
                    Board->Winner==Winner && !Mode->SignalPhase("StartGame"))) return false;
            }else{
                if(!Check(TEXT("RoundEnd deadline"),BeforeDeadline() && PaidOnce() && AtDeadline())) return false;
                Mode->AdvanceLifecycle(Now());
                if(!Check(TEXT("next Buy once"),Phase("Buy","Timeout",20,Serial+3) && PaidOnce())) return false;
            }
        }
        if(LoseRoster){
            if(!Check(TEXT("extended Buy before roster loss"),Score==FIntPoint(2,2) && Board->Rules.Goal==4 &&
                P[0]->Armor==95 && P[0]->bCarriedKit)) return false;
            const int32 Serial=Flow.Serial;
            Mode->Logout(P[1]->GetController());
            if(!Check(TEXT("roster loss clears extended series"),Phase("Lobby","RosterLost",0,Serial+1) &&
                Mode->Players.Num()==1 && Board->Round==1 && Board->Attacking==0 && Board->Rules.Goal==3 &&
                !Board->Overtime && Board->Winner<0 && Board->TeamScores==FIntPoint::ZeroValue && P[0]->Credits==SaltShop::StartingCash &&
                P[0]->Health==100 && !P[0]->Kit && !P[0]->Armor && !P[0]->bPlayedRound && !P[0]->bCarriedKit)) return false;
            auto* Replacement=Join(1);
            if(!Check(TEXT("new opponent starts fresh regulation"),Replacement && Replacement->Credits==SaltShop::StartingCash &&
                !Replacement->Kit && !Replacement->Armor && Phase("Buy","StartGame",20,Serial+2) &&
                Board->Round==1 && Board->Rules.Goal==3 && Board->TeamScores==FIntPoint::ZeroValue)) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("SALT series passed target=%d path=%s score=%d-%d goal=%d reset=%d"),
            Regulation,*Wins,Score.X,Score.Y,Goal,int32(LoseRoster));
        return true;
    };
    return Series(TEXT(""),2,TEXT("00")) && Series(TEXT("Target=2"),2,TEXT("101")) &&
        Series(TEXT("Target=03"),2,TEXT("11")) && Series(TEXT("Target=3"),3,TEXT("111")) &&
        Series(TEXT("Target=3"),3,TEXT("0100")) && Series(TEXT("Target=3"),3,TEXT("011000")) &&
        Series(TEXT("Target=3"),3,TEXT("0110010")) && Series(TEXT("Target=3"),3,TEXT("0101"),true);
}
#endif
