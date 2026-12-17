#include "ArenaMode.h"
#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Separate editor process per case. Only the launch actions, spawn protection,
// player positions and one scoring transaction are scripted. The normal Tick
// advances warmup, elapsed time, objectives, overtime and the result.
namespace ArenaClockProof
{
enum class EStage { Setup, Travel, Warmup, Live, Result, Done };
constexpr double Step=1./16.;

struct FJourney
{
    EStage Stage=EStage::Setup;
    FString Name,Map,Playlist,Type;
    int32 Minutes=-1,Limit=0,Goal=5,FinalSecondSamples=0,Score=0;
    bool Practice=false,Locked=false,Capture=false,Tie=false;
    bool Took=false,Submitted=false,SawBuy=false,SawBuyLast=false;
    double WarmAt=0,LiveAt=0,ResultAt=0;
    float Age=0;
    TWeakObjectPtr<AArenaState> Lobby;

    bool Launch(AArenaRunner& P)
    {
        if(!FParse::Value(FCommandLine::Get(),TEXT("ClockCase="),Name) ||
           !FParse::Value(FCommandLine::Get(),TEXT("ClockMinutes="),Minutes) ||
           (Minutes!=0 && Minutes!=1 && Minutes!=10)) return false;
        const TArray<FString> Choices={TEXT("DM"),TEXT("TDM"),TEXT("CTF"),TEXT("INSTAGIB"),TEXT("FREEZE"),
            TEXT("INSTAFREEZE"),TEXT("SALTRUN"),TEXT("SURGE"),TEXT("RELAY"),TEXT("CIRCUIT")};
        Practice=Name=="FREE";
        const int32 Choice=Practice?0:Choices.IndexOfByKey(Name);
        if(Choice<0 || P.FrontPage!=0 || P.ChoiceMode!=0 || P.GoalChoice!=0) return false;
        Locked=Choice>=4 && Choice<=6;
        Capture=Choice==2 || Choice==8;
        Playlist=Capture?TEXT("CTF"):Choice==7 || Choice==9?TEXT("DM"):*Choices[Choice];
        Type=Choice==6?TEXT("SaltRunMode"):Choice==7?TEXT("SurgeMode"):Choice==8?TEXT("RelayMode"):
            Choice==9?TEXT("CircuitMode"):TEXT("ArenaMode");
        Map=Choice==6?TEXT("Saltworks"):Choice==7?TEXT("Conduit"):Capture?TEXT("Sunlock"):TEXT("PumpHouse");
        Goal=Choice==6?2:5;
        Limit=Locked || Practice?0:Minutes*60;
        Tie=Limit==600;

        // Set a real base-game time before enabling fixed-rule modes so a
        // leaked time choice is distinguishable from a deliberately reset one.
        if(Locked) for(int32 I=0;I<2;++I) P.FrontAction(5,-1);
        if(Choice>=3){
            P.OpenFrontPage(6);
            for(int32 I=3;I<Choice;++I) P.FrontAction(0,1);
            P.FrontAction(1,1);
        }else for(int32 I=0;I<Choice;++I) P.FrontAction(1,1);
        if(P.ChoiceMode!=Choice || P.FrontPage!=0) return false;
        if(Choice==4 || Choice==5){
            P.FrontAction(3,1);
            P.FrontAction(3,1);
            if(P.GoalChoice!=2) return false;
        }else if(!Locked){
            const int32 Row=Choice<3?4:Choice==7?2:3;
            const int32 Desired=Minutes==0?5:Minutes==1?0:2;
            for(int32 I=0;I<3;++I) P.FrontAction(Row,1);
            for(int32 I=0;I<6 && P.TimeChoice!=Desired;++I) P.FrontAction(Row+1,1);
            if(P.GoalChoice!=3 || P.TimeChoice!=Desired) return false;
        }
        if(Practice) P.LaunchMatch(false,true);
        else P.FrontAction(0,1);
        return P.bFrontTravel;
    }

    void Tick(AArenaMode& Mode,AArenaState& S,float Dt)
    {
        if(Stage==EStage::Done) return;
        const double Now=S.GetWorld()->GetTimeSeconds();
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("MATCHCLOCK failed case=%s minutes=%d stage=%d reason=%s dt=%.5f warmup=%.4f elapsed=%.4f world=%.4f limit=%d left=%d goal=%d winner=%d overtime=%d"),
                *Name,Minutes,int32(Stage),Why,Dt,S.Warmup,S.Elapsed,Now-LiveAt,S.TimeLimit,S.SecondsLeft(),S.Rules.Goal,S.Winner,S.Overtime);
            Stage=EStage::Done; FPlatformMisc::RequestExit(false);
        };
        auto Pass=[&](){
            UE_LOG(LogTemp,Display,TEXT("MATCHCLOCK passed case=%s minutes=%d limit=%d goal=%d finalSamples=%d winner=%d score=%d overtime=%d elapsed=%.4f"),
                *Name,Minutes,Limit,S.Rules.Goal,FinalSecondSamples,S.Winner,Score,S.Overtime,S.Elapsed);
            Stage=EStage::Done; FPlatformMisc::RequestExit(false);
        };
        if((Age+=Dt)>Limit+90.f) return Fail(TEXT("timeout"));
        auto* PC=S.GetWorld()->GetFirstPlayerController();
        auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!P || !P->Scorecard() || P->bFrontTravel) return;
        if(Stage==EStage::Setup){
            if(!P->bFrontFocus || Age<.5f) return;
            if(!S.bLobbyOpen || S.Elapsed!=0 || S.Winner>=0 || !Launch(*P)) return Fail(TEXT("lobby selection"));
            Lobby=&S; Stage=EStage::Travel;
            return;
        }
        if(Stage==EStage::Travel){
            if(Lobby.Get()==&S) return;
            if(S.bLobbyOpen || !S.bFromLobby || S.Warmup!=(Practice?0.f:3.f) || S.Elapsed!=0 ||
               S.FreeRun!=Practice || S.Playlist!=Playlist || S.Layout!=Map || Mode.GetClass()->GetName()!=Type ||
               S.Flags.Num()!=(Capture?2:0) || S.Winner>=0 || S.Overtime) return Fail(TEXT("fresh world"));
            WarmAt=Now; Stage=EStage::Warmup;
        }
        if(FMath::Abs(Dt-Step)>.00001 || S.TimeLimit!=Limit || (!Practice && S.Rules.Goal!=Goal))
            return Fail(TEXT("step or effective limits"));
        auto* Card=P->Scorecard();
        const int32 Side=Card->Team;
        if(S.TeamGame() && (Side<0 || Side>1)) return Fail(TEXT("invalid team"));
        const int32 ExpectedWinner=S.TeamGame()?Side:Card->GetPlayerId();
        const int32 Total=S.TeamGame()?S.TeamScores[Side]:Card->Frags;
        if(Stage==EStage::Warmup){
            if(S.Elapsed!=0 || S.Overtime || S.Winner>=0 || Total || Card->Deaths ||
               FMath::Abs(Now-WarmAt+S.Warmup-(Practice?0.:3.))>.001) return Fail(TEXT("warmup clock"));
            if(S.Warmup>0) return;
            LiveAt=Now; Stage=EStage::Live;
            // Solo team opponents are disabled by -NoTeamBots. Keep the DM
            // scorecards for ties but prevent the passive player being targeted.
            if(!S.TeamGame() && !Practice){
                if(S.BotCards.IsEmpty()) return Fail(TEXT("missing rivals"));
                P->Grace=Limit+100.f;
            }
            UE_LOG(LogTemp,Display,TEXT("MATCHCLOCK live case=%s warmup=%.3f map=%s limit=%d"),*Name,LiveAt-WarmAt,*S.Layout,Limit);
        }
        const double SinceLive=Now-LiveAt;
        if(Stage==EStage::Result){
            if(S.Winner!=ExpectedWinner || Total!=Score || S.Elapsed!=ResultAt || S.SecondsLeft()!=0)
                return Fail(TEXT("result changed"));
            if(SinceLive-ResultAt>=.5){
                if(!P->bResultsFocus) return Fail(TEXT("results focus"));
                Pass();
            }
            return;
        }
        if(FMath::Abs(S.Elapsed-SinceLive)>.001) return Fail(TEXT("clock drift since live"));
        const int32 Left=FMath::Max(0,int32(FMath::CeilToInt(Limit-SinceLive)));
        if(S.SecondsLeft()!=Left) return Fail(TEXT("display clock"));
        if(!Limit){
            if(S.Winner>=0 || S.Overtime || Total) return Fail(TEXT("clockless match finished"));
            if(Name=="SALTRUN"){
                if(S.Flow.Phase=="Buy"){
                    SawBuy|=S.PhaseSecondsLeft()==20;
                    SawBuyLast|=S.PhaseSecondsLeft()==1;
                }else if(S.Flow.Phase=="Live"){
                    if(!SawBuy || !SawBuyLast || S.PhaseSecondsLeft()!=80 || SinceLive<20. || SinceLive>21.)
                        return Fail(TEXT("separate round clocks"));
                    Pass();
                }
                return;
            }
            if(SinceLive>=61.) Pass();
            return;
        }
        if(Left==1) ++FinalSecondSamples;
        if(Left>0){
            if(S.Overtime || S.Winner>=0) return Fail(TEXT("premature finish"));
        }else{
            if(FinalSecondSamples!=16 || S.Overtime!=Tie) return Fail(TEXT("deadline state"));
            if(S.Winner>=0){
                if(S.Winner!=ExpectedWinner || Total!=Score || Score<1 || Score>=Goal ||
                   (!Tie && SinceLive!=Limit) || (Tie && SinceLive<Limit+.5)) return Fail(TEXT("winner or finish time"));
                ResultAt=S.Elapsed; Stage=EStage::Result;
                return;
            }
            if(!Tie || SinceLive>Limit+1.) return Fail(TEXT("missed deadline or overtime score"));
        }
        // Short preset establishes a lead in the final second. The long
        // preset waits half a second into tied overtime before scoring.
        const double At=Tie?Limit+.5:Limit-.25;
        if(Submitted) return;
        auto Place=[&](FVector Surface){
            P->GetCharacterMovement()->StopMovementImmediately();
            P->SetActorLocation(Surface+FVector(0,0,88),false,nullptr,ETeleportType::TeleportPhysics);
        };
        if(Capture && !Took && SinceLive>=At-Step){
            Place(Mode.HomeFlags[1-Side]); Took=true;
            return;
        }
        if(SinceLive<At) return;
        Submitted=true;
        if(Capture){
            if(!Took || S.Flags[1-Side].Carrier!=Card->GetPlayerId()) return Fail(TEXT("flag acquisition"));
            Place(Mode.CaptureZones[Side]); Score=1;
        }else{
            if(Name=="SURGE") Place(FVector::ZeroVector);
            Mode.Award(P);
            Score=Name=="SURGE"?3:1;
            if(Card->Frags!=Score || (S.TeamGame() && S.TeamScores[Side]!=Score)) return Fail(TEXT("score unit"));
            if(Tie && S.Winner!=ExpectedWinner) return Fail(TEXT("overtime winner not immediate"));
            if(Tie){ResultAt=S.Elapsed; Stage=EStage::Result;}
        }
    }
};
}

void AArenaMode::CheckMatchClock(float Dt)
{
    if(GetNetMode()!=NM_Standalone || !Match || !Match->Ready) return;
    static ArenaClockProof::FJourney Test;
    Test.Tick(*this,*Match,Dt);
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaLimits.h"
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaLimitsTest,"ModArena.Lobby.Limits",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaLimitsTest::RunTest(const FString& Parameters)
{
    auto Check=[&](const TCHAR* Options,int Goal,int Seconds,bool Bad){
        bool Invalid=false;
        TestEqual(Options,ArenaLimits::Read(Options,TEXT("Target"),0,30,Invalid),Goal);
        TestEqual(Options,ArenaLimits::Read(Options,TEXT("TimeLimit"),600,86400,Invalid),Seconds);
        TestEqual(Options,Invalid,Bad);
    };
    Check(TEXT("?Mode=DM"),0,600,false);
    Check(TEXT("?TimeLimit=0?Target=30"),30,0,false);
    Check(TEXT("?TimeLimit=86400?Target=0"),0,86400,false);
    Check(TEXT("?TimeLimit=60?Target=31"),0,60,true);
    Check(TEXT("?TimeLimit=86401?Target=5"),5,600,true);
    Check(TEXT("?TimeLimit=garbage?Target=1x"),0,600,true);
    Check(TEXT("?TimeLimit=-1?Target=-2"),0,600,true);
    Check(TEXT("?TimeLimit=?Target=999999999999"),0,600,true);
    return true;
}
#endif
