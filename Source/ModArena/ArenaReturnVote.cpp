#include "ArenaMode.h"
#include "UI/ArenaUIStyle.h"
#include "ArenaLiveLayout.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ArenaPointer.h"

FString FArenaReturnVote::Caption(double Now,int32 PlayerId) const
{
    if(!Active()) return Now<Deadline?Message:FString();
    return FString::Printf(TEXT("Return to room?    %d / %d    %ds    %s"),Yes.Num(),Required,Seconds(Now),
        Yes.Contains(PlayerId)?TEXT("Voted yes    N  Cancel"):TEXT("Y  Yes    N  No"));
}

void AArenaRunner::ServerReturnVote_Implementation(int32 Serial,bool bStart,bool bYes)
{
    if(GetNetMode()!=NM_ListenServer || !Cast<APlayerController>(GetController())) return;
    if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>())
        Mode->UpdateReturnVote(this,Serial,bStart,bYes);
}

void AArenaMode::UpdateReturnVote(AArenaRunner* Voter,int32 Serial,bool bStart,bool bYes)
{
    if(GetNetMode()!=NM_ListenServer || !Match) return;
    auto& Vote=Match->ReturnVote;
    const double Now=Match->GetServerWorldTimeSeconds();
    auto Close=[&](const TCHAR* Result){
        UE_LOG(LogTemp,Display,TEXT("RETURN closed serial=%d votes=%d/%d result=%s"),Vote.Serial,Vote.Yes.Num(),Vote.Required,Result);
        Vote.Message=Result;
        Vote.Deadline=Now+5.;
        Vote.Required=0;
        Vote.Yes.Reset();
        ReturnRoster.Reset();
        Match->ForceNetUpdate();
    };
    if(!Match->bFromLobby || Match->bLobbyOpen || Match->Warmup>0 || Match->Winner>=0){
        if(Vote.Active()) Close(TEXT("Match ended."));
        return;
    }
    if(Vote.Active() && Now>=Vote.Deadline){
        Close(TEXT("Return vote expired. Play continues."));
        return;
    }
    int32 Humans=0;
    AArenaRunner* Host=nullptr;
    bool Same=true,Eligible=false;
    for(AArenaRunner* P:Players){
        if(!IsValid(P) || !Cast<APlayerController>(P->GetController())) continue;
        const auto* Card=P->Scorecard();
        if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) continue;
        if(P->IsLocallyControlled() && Card->bRoomHost) Host=P;
        if(P==Voter) Eligible=true;
        ++Humans;
        if(Vote.Active() && !ReturnRoster.Contains(P)) Same=false;
    }
    if(Vote.Active() && (!Host || Host->bFrontTravel || Humans!=Vote.Required || !Same)){
        Close(TEXT("Party changed. Return vote canceled."));
        return;
    }
    if(!Eligible || !Host || Host->bFrontTravel || Humans<2 || Serial!=Vote.Serial) return;
    if(bStart){
        if(Vote.Active() || Now<Vote.Deadline || !bYes || Voter==Host) return;
        for(AArenaRunner* P:Players){
            if(IsValid(P) && Cast<APlayerController>(P->GetController()) && P->Scorecard() &&
                !P->Scorecard()->IsABot() && !P->Scorecard()->IsOnlyASpectator()) ReturnRoster.Add(P);
        }
        ++Vote.Serial;
        Vote.Required=Humans;
        Vote.Deadline=Now+15.;
        Vote.Message.Reset();
        UE_LOG(LogTemp,Display,TEXT("RETURN opened serial=%d humans=%d seconds=15"),Vote.Serial,Humans);
    }
    if(!Vote.Active()) return;
    if(!bYes){
        Close(TEXT("Return vote declined. Play continues."));
        return;
    }
    const int32 Id=Voter->Scorecard()->GetPlayerId();
    if(Vote.Yes.Contains(Id)) return;
    Vote.Yes.Add(Id);
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("RETURN yes serial=%d id=%d count=%d"),Vote.Serial,Id,Vote.Yes.Num());
    if(Vote.Yes.Num()==Vote.Required){
        Host->ReopenHostedRoom();
        Close(Host->bFrontTravel?TEXT("Everyone agreed. Returning to room."):TEXT("Could not reopen room. Play continues."));
    }
}

void AArenaHUD::DrawReturnVote(const AArenaRunner* Hero,const AArenaState* State)
{
    const auto& Vote=State->ReturnVote;
    if(!Vote.Serial) return;
    const FString T=Vote.Caption(State->GetServerWorldTimeSeconds(),Hero->Scorecard()->GetPlayerId());
    if(T.IsEmpty()) return;
    const float K=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    auto* Font=FArenaUIStyle::CanvasFont();
    float W=0,H=0;
    GetTextSize(T,W,H,Font,1);
    const float Scale=K*FMath::Min(23.f/FMath::Max(1.f,H),630.f/FMath::Max(1.f,W));
    if(K<=0) return;
    const bool Standings=ArenaPointer::Standings(PlayerOwner,Hero->Bindings.Key(EKeys::Tab));
    const float Half=Standings?17:22;
    const float X=Canvas->SizeX*.5f,Y=ArenaLiveLayout::VoteCenter(Canvas->SizeY/K,Standings)*K;
    DrawRect(Hero->bContrast?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.96f),X-332*K,Y-Half*K,664*K,2*Half*K);
    DrawRect(Hero->bContrast?FLinearColor::Yellow:FLinearColor(.18f,.95f,.72f),X-332*K,Y-Half*K,4*K,2*Half*K);
    DrawText(T,FLinearColor::White,X-W*Scale*.5f,Y-H*Scale*.5f,Font,Scale);
}
