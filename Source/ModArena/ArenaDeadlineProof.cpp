#include "ArenaMode.h"
#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// Run through the normal warmup and the one-second match clock. Set only the
// starting scores and feed the simultaneous scoring transactions on the game thread.
void AArenaMode::CheckDeadline(const FString& Case)
{
    static bool Prepared=false,Done=false;
    if(Done || Match->Warmup>0 || Match->bLobbyOpen) return;
    auto Stop=[&](bool Ok,int32 Score){
        Done=true;
        if(Ok) { UE_LOG(LogTemp,Display,TEXT("DEADLINE passed case=%s winner=%d score=%d"),*Case,Match->Winner,Score); }
        else { UE_LOG(LogTemp,Error,TEXT("DEADLINE failed case=%s winner=%d score=%d elapsed=%.3f"),*Case,Match->Winner,Score,Match->Elapsed); }
        FPlatformMisc::RequestExit(false);
    };
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!P || !P->Scorecard() || Match->Rules.Goal!=10 || Match->TimeLimit!=(Case=="Untimed"?0:1)){
        Stop(false,-1);return;
    }
    auto* C=P->Scorecard();
    auto& BotsScore=Match->BotCards;
    if(!Prepared){
        if(Match->Elapsed!=0 || Match->Overtime || Match->Winner>=0){Stop(false,-2);return;}
        Prepared=true;
        if(Match->TeamGame()){
            Match->TeamScores=FIntPoint(4,4);
        }else{
            if(BotsScore.Num()<2){Stop(false,-3);return;}
            C->Frags=Case=="TimedLead"?5:4;
            BotsScore[0].X=4;
            BotsScore[1].X=2;
        }
        return;
    }
    if(Match->Elapsed<1.f){
        if(Match->Overtime || Match->Winner>=0) Stop(false,-4);
        return;
    }
    const int32 Id=C->GetPlayerId();
    if(Case=="Untimed"){
        Stop(!Match->Overtime && Match->Winner<0,0);return;
    }
    if(Case=="TimedLead"){
        Award(P);
        Stop(!Match->Overtime && Match->Winner==Id && C->Frags==5,C->Frags);return;
    }
    if(!Match->Overtime || Match->Winner>=0){Stop(false,-5);return;}
    ResolveDeadline();
    if(Match->Winner>=0){Stop(false,-6);return;}
    if(Case=="Team" || Case=="Capture"){
        const int32 Team=C->Team;
        if(Team<0 || Team>1){Stop(false,-7);return;}
        if(Case=="Capture"){
            if(Match->Flags.Num()!=2){Stop(false,-8);return;}
            ReturnFlag(Team);
            Match->Flags[1-Team].Carrier=Id;
            P->SetActorLocation(CaptureZones[Team]+FVector(0,0,88));
            UpdateObjectives(0);
        }else Award(P);
        ScoreTeam(P);
        Stop(Match->Winner==Team && Match->TeamScores[1-Team]==4 && Match->TeamScores[Team]==5,Match->TeamScores[Team]);
        return;
    }
    // The trailer scores first but cannot win. A second score breaks the tie.
    P->Health=1;
    BotContact(1,P,500);
    if(Match->Winner>=0 || BotsScore[1].X!=3){Stop(false,-9);return;}
    P->Health=100;
    if(Case=="Human"){
        Award(P);
        BotContact(0,P,500);
        Stop(Match->Winner==Id && C->Frags==5 && BotsScore[0].X==4 && P->Health==100,C->Frags);
    }else{
        BotContact(0,P,500);
        Award(P);
        Stop(Match->Winner==AArenaState::BotId(0) && C->Frags==4 && BotsScore[0].X==5,BotsScore[0].X);
    }
}
#endif
