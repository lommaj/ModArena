#include "ArenaMode.h"
#include "Fortress.h"

// Evaluate the deadline once. After a tie, only a new scoring event may end
// overtime. Resolve here so a second event in this frame sees a final score.
void AArenaMode::ResolveDeadline(int32 Scorer)
{
    if(Match->Winner>=0 || Match->FreeRun || Match->TimeLimit<=0 ||
       Match->Elapsed<Match->TimeLimit || Match->Warmup>0 || Match->bLobbyOpen) return;
    if(!Match->bFromLobby && Match->Flags.IsEmpty()) return;
    if(Match->AttackDefendGame() && Fortress && !Match->ControlPoints.IsEmpty()){
        // The defenders win when the clock runs out before the last point falls.
        Match->Winner=Fortress->AttackerTeam==1?0:1;
        Match->ForceNetUpdate();
        Record(TEXT("round.win"),nullptr,Match->Winner?Match->TeamScores.Y:Match->TeamScores.X,Match->Winner);
        OnRoundComplete();
        return;
    }
    if(Match->Overtime && Scorer<0) return;
    int32 Best=MIN_int32,Top=-1,Count=0;
    auto Include=[&](int32 Id,int32 Score){
        if(Score>Best){Best=Score; Top=Id; Count=1;}
        else if(Score==Best) ++Count;
    };
    if(Match->TeamGame()){
        Include(0,Match->TeamScores.X); Include(1,Match->TeamScores.Y);
    }else{
        for(AArenaRunner* P:Players) if(auto* C=P->Scorecard()) Include(C->GetPlayerId(),C->Frags);
        for(int32 I=0;I<Match->BotCards.Num();++I) Include(AArenaState::BotId(I),Match->BotCards[I].X);
    }
    if(Count==1 && Top>=0){
        if(Match->Overtime && Top!=Scorer) return;
        Match->Winner=Top;
        Match->ForceNetUpdate();
        Record(TEXT("round.win"),nullptr,Best,Top);
        OnRoundComplete();
    }else if(Count>1 && !Match->Overtime){
        Match->Overtime=true;
        Record(TEXT("round.overtime"));
        Match->ForceNetUpdate();
    }
}
