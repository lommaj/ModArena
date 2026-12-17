#include "SaltRun.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace SaltSeriesNet
{
// Each process observes its own replicated state. The runner releases a
// round only after both clients and the server have reported the same Live.
// No test writes to votes, clocks, score, balances or travel options.
static constexpr int32 Winners[]={0,1,1,0,0,1,0};

struct FObserver
{
    TWeakObjectPtr<ASaltRunState> Board;
    FString Sync;
    int32 Role=-1,Room=0,Votes=-1,Seen=1,Scored=0;
    bool Voted=false,Ordered=false,Done=false;
    float Age=0;

    void Observe(ASaltRunMode* Mode,ASaltRunState& S,float Dt)
    {
        if(Done || !S.Ready || S.GetWorld()->bIsTearingDown) return;
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("SALT_SERIES failed role=%d room=%d serial=%d seen=%d round=%d score=%d-%d goal=%d reason=%s"),
                Role,Room,S.Flow.Serial,Seen,S.Round,S.TeamScores.X,S.TeamScores.Y,S.Rules.Goal,Why);
            Done=true;
        };
        if(Board.Get()!=&S){
            if(!Room){
                const TCHAR* Cmd=FCommandLine::Get();
                FString Address;
                int32 Max=0;
                if(!FParse::Value(Cmd,TEXT("SeriesRole="),Role) || Role<0 || Role>2 ||
                    !FParse::Value(Cmd,TEXT("SeriesSync="),Sync) || !FPaths::DirectoryExists(Sync) ||
                    !FParse::Value(Cmd,TEXT("MULTIHOME="),Address) || Address!="127.0.0.1" ||
                    !FParse::Param(Cmd,TEXT("NoMessaging")) || (Role==0)!=(Mode!=nullptr) ||
                    (Mode && (!FParse::Param(Cmd,TEXT("HumansOnly")) ||
                        !FParse::Value(Cmd,TEXT("ArenaMaxPlayers="),Max) || Max!=2))) return Fail(TEXT("fixture options"));
            }else if(Room!=1 || Seen!=23 || (Mode && Age<14.5f)) return Fail(TEXT("unexpected travel"));
            if(S.GetNetMode()!=(Mode?NM_DedicatedServer:NM_Client)) return Fail(TEXT("net mode"));
            ++Room;
            Board=&S;
            Votes=-1;
            Seen=1;
            Voted=false;
            Age=0;
        }
        Age+=Dt;
        if(Age>55.f) return Fail(TEXT("stalled"));
        if(Seen==23) return; // Results. Wait for the server's normal 15-second reload.
        if(!S.bFromLobby || !S.bHumansOnly || S.FreeRun || S.BotSlots || S.Overtime || S.TimeLimit ||
            S.ReconnectUntil || S.Layout!="Saltworks" || S.Playlist!="SALTRUN" || !S.BotCards.IsEmpty())
            return Fail(TEXT("room settings or disconnected seat"));
        auto* PC=Mode?nullptr:S.GetWorld()->GetFirstPlayerController();
        auto* Me=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        ASaltRunner* P[2]={};
        for(const auto& Base:S.PlayerArray){
            auto* C=Cast<AArenaPlayer>(Base.Get());
            if(!C || C->IsABot() || C->IsOnlyASpectator()) return Fail(TEXT("unexpected participant"));
            auto* Player=Cast<ASaltRunner>(C->GetPawn());
            if(Player && Player->Scorecard()==C && (C->Team==0 || C->Team==1)) P[C->Team]=Player;
        }
        if(!P[0] || !P[1] || S.PlayerArray.Num()!=2 || P[0]->Scorecard()->GetPlayerId()==P[1]->Scorecard()->GetPlayerId() ||
           (Mode?!Mode->Players.Contains(P[0]) || !Mode->Players.Contains(P[1]):Me!=P[0] && Me!=P[1])) return;
        auto Clean=[&]{
            for(auto* Player:P){
                const auto* C=Player->Scorecard();
                if(C->Frags || C->Deaths || Player->Health!=100 || Player->Kit || Player->Credits!=4 ||
                   Player->Armor || Player->bCarriedKit || Player->bUtilitySpent) return false;
            }
            return S.Rules.Goal==3 && S.TeamScores==FIntPoint::ZeroValue && S.Round==1 && S.Attacking==0 &&
                S.Winner<0 && S.Site==-1 && !S.Progress && S.Drops.IsEmpty();
        };
        if(S.bLobbyOpen){
            if(Seen!=1 || S.Flow.Serial || S.Elapsed!=0 || !Clean()) return Fail(TEXT("dirty lobby"));
            if(Me && (!Me->bFrontFocus || Me->FrontPage!=4 || Me->bResultsFocus)) return;
            const int32 Count=int32(P[0]->Scorecard()->bLobbyReady)+int32(P[1]->Scorecard()->bLobbyReady);
            if(Count==2 || !S.Notice.StartsWith(FString::Printf(TEXT("Ready players %d / 2"),Count))) return;
            if(Votes!=Count){
                if(Count!=Votes+1) return Fail(TEXT("stale votes"));
                Votes=Count;
                Age=0;
                UE_LOG(LogTemp,Display,TEXT("SALT_SERIES room=%d votes=%d goal=3 clean role=%d"),Room,Votes,Role);
            }
            if(Me && !Voted && Role==(Count?3-Room:Room) &&
                FPaths::FileExists(Sync/FString::Printf(TEXT("vote%d-%d.ok"),Room,Count))){
                Me->FrontAction(0,1);
                Voted=true;
            }
            return;
        }
        if(S.Warmup>0 || S.Flow.Serial<2) return;
        if(Votes!=1 || (Me && !Voted)) return Fail(TEXT("start without fresh votes"));
        if(Room==2){
            if(S.Flow.Serial!=2 || S.Flow.Phase!="Buy" || S.Flow.Seconds!=20 || !Clean())
                return Fail(TEXT("fresh series failed"));
            UE_LOG(LogTemp,Display,TEXT("SALT_SERIES passed room=2 phase=Buy goal=3 score=0-0 role=%d"),Role);
            Done=true;
            return;
        }
        // On the winning tick RoundEnd can be coalesced into Results by replication.
        const int32 Serial=S.Flow.Serial;
        if(Serial==22) return;
        const bool Results=Serial==23;
        if(Serial>23 || (Serial!=Seen && Serial!=Seen+(Results?2:1))) return Fail(TEXT("skipped phase"));
        const int32 Round=Results?7:(Serial-2)/3+1;
        const bool Buy=!Results && Serial%3==2,Live=Serial%3==0;
        const bool End=!Buy && !Live;
        const FName Phase=Results?FName("Results"):Buy?FName("Buy"):Live?FName("Live"):FName("RoundEnd");
        const int32 Played=Round-int32(!End);
        FIntPoint Score(0,0);
        for(int32 I=0;I<Played;++I) ++Score[Winners[I]];
        if(S.Flow.Phase!=Phase || S.Flow.Seconds!=(Results?0:Buy?20:Live?80:4) || S.Round!=Round ||
            S.Attacking!=(Round-1)%2 || S.TeamScores!=Score || S.Rules.Goal!=(Played>=4?4:3) ||
            S.Winner!=(Results?0:-1)) return Fail(TEXT("replicated series state"));
        if(Serial==Seen){
            if(Mode && Live && Scored!=Round && !P[0]->ProtectedNow() && !P[1]->ProtectedNow() &&
               FPaths::FileExists(Sync/FString::Printf(TEXT("live%d.ok"),Round))){
                const int32 Winner=Winners[Round-1];
                Mode->HurtPlayer(P[1-Winner],150,P[Winner]);
                if(P[1-Winner]->Health!=0) return Fail(TEXT("elimination refused"));
                Scored=Round;
            }
            return;
        }
        if(Me && Round==1 && Buy && !Ordered){
            Me->BuyArmor();
            Ordered=true;
        }
        // Player actors and scorecards can arrive after the game state.
        // Wait for the accepted purchase, damage and participant payouts.
        for(int32 Side=0;Side<2;++Side){
            const auto* C=P[Side]->Scorecard();
            const int32 Losses=Score[1-Side];
            if(C->Frags!=Score[Side] || C->Deaths!=Losses || P[Side]->Health!=(End && Winners[Round-1]!=Side?0:100)) return;
            const bool Owner=Mode || P[Side]==Me;
            if(P[Side]->Credits!=(Owner?FMath::Min(10,2+2*(Played+Score[Side])):4) ||
               P[Side]->Armor!=(Owner && !Losses?25:0)) return;
        }
        Seen=Serial;
        Age=0;
        UE_LOG(LogTemp,Display,TEXT("SALT_SERIES round=%d phase=%s score=%d-%d goal=%d role=%d serial=%d attack=%d ids=%d,%d"),
            Round,*Phase.ToString(),Score.X,Score.Y,S.Rules.Goal,Role,Serial,S.Attacking,
            P[0]->Scorecard()->GetPlayerId(),P[1]->Scorecard()->GetPlayerId());
    }
};

void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt)
{
    static FObserver Run;
    Run.Observe(Mode,State,Dt);
}
}
#endif
