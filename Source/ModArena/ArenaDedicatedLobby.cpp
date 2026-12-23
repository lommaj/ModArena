#include "ArenaMode.h"
#include "ArenaTeamBots.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#if WITH_EDITOR && !UE_SERVER
#include "ArenaListenMotionProof.inl"
#endif

void AArenaMode::ToggleDedicatedReady(AArenaRunner* Player)
{
    if(GetNetMode()!=NM_DedicatedServer || !Match || !Match->bLobbyOpen || Match->Winner>=0 ||
        !IsValid(Player) || !Players.Contains(Player) || !Cast<APlayerController>(Player->GetController())) return;
    auto* Card=Player->Scorecard();
    if(!Card || Card->IsABot()) return;
    Card->bLobbyReady=!Card->bLobbyReady;
    Card->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ROOM dedicated ready id=%d value=%d"),Card->GetPlayerId(),Card->bLobbyReady);
}

bool AArenaMode::ReloadDedicatedRoom()
{
    if(GetNetMode()!=NM_DedicatedServer || !Match || !Match->bFromLobby) return false;
    FString Next=TEXT("/Engine/Maps/Entry?game=")+GetClass()->GetPathName()+TEXT("?Front=Room");
    for(const TCHAR* Key:{TEXT("Arena"),TEXT("Mode"),TEXT("Profile"),TEXT("Target"),TEXT("TimeLimit"),TEXT("Switches"),TEXT("BotSlots"),TEXT("Defusal"),TEXT("RelayCrew")}){
        const auto Value=UGameplayStatics::ParseOption(OptionsString,Key);
        if(!Value.IsEmpty()) Next+=FString::Printf(TEXT("?%s=%s"),Key,*Value);
    }
    return GetWorld()->ServerTravel(Next,true);
}

void AArenaMode::TickDedicatedLobby(float Dt)
{
    if(!Match || GetNetMode()!=NM_DedicatedServer || !Match->bFromLobby || bNetProof || Match->FreeRun) return;
    if(Match->Winner>=0){
        // Server travel gives every ruleset a fresh lifecycle and clears
        // objective, inventory, score and physics state on both sides.
        if(ResultsDelay<0 || (ResultsDelay+=Dt)<15.f) return;
        if(ReloadDedicatedRoom()){
            ResultsDelay=-1;
            UE_LOG(LogTemp,Display,TEXT("ROOM dedicated rematch players=%d"),Players.Num());
        }else{
            ResultsDelay=0;
            UE_LOG(LogTemp,Error,TEXT("ROOM dedicated rematch travel failed"));
        }
        return;
    }
    if(!Match->bLobbyOpen && (Match->Warmup<=0 ||
        UGameplayStatics::ParseOption(OptionsString,TEXT("Front"))!="Room")) return;
    int32 Present=0,Ready=0;
    for(AArenaRunner* Player:Players){
        if(!IsValid(Player) || !Cast<APlayerController>(Player->GetController())) continue;
        auto* Card=Player->Scorecard();
        if(!Card || Card->IsABot()) continue;
        ++Present;
        if(Card->bLobbyReady) ++Ready;
    }
    // Allow 1 human to ready up immediately when bot backfill is enabled (BOT_SLOTS > 0).
    // Pure PvP dedicated rooms (-HumansOnly) require at least 2 ready humans.
    const bool bModeSupportsBots=!Match->bHumansOnly && Match->BotSlots>0 && (ArenaTeams::Hosted(*this) || ArenaTeams::HostedDeathmatch(*this));
    const int32 MinHumans=bModeSupportsBots?1:2;
    const bool Enough=Present>=MinHumans && Ready==Present;
    if(!Match->bLobbyOpen){
        if(Enough) return;
        // Losing a ready player or gaining a late voter cancels the countdown.
        Match->bLobbyOpen=true;
        Match->Warmup=3;
        for(AArenaRunner* Player:Players) if(IsValid(Player)){
            Player->GetCharacterMovement()->DisableMovement();
            if(auto* Card=Player->Scorecard()){Card->bLobbyReady=false; Card->ForceNetUpdate();}
        }
        Ready=0;
        Match->ForceNetUpdate();
        UE_LOG(LogTemp,Display,TEXT("ROOM dedicated countdown canceled players=%d ready=%d"),Present,Ready);
    }
    if(!Enough){
        const FString Notice=MinHumans<=1
            ? FString::Printf(TEXT("Ready players %d / %d. Press Ready Up to start with %d bots."),Ready,Present,Match->BotSlots)
            : FString::Printf(TEXT("Ready players %d / %d. At least two players required."),Ready,Present);
        if(Match->Notice!=Notice){ Match->Notice=Notice; Match->ForceNetUpdate(); }
        return;
    }
    Match->bLobbyOpen=false;
    Match->Notice.Reset();
    Match->Warmup=3;
    for(AArenaRunner* Player:Players) ResetRunner(Player);
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ROOM dedicated countdown players=%d ready=%d automatic=%d humansOnly=%d"),
        Present,Ready,0,Match->bHumansOnly);
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
// -RoomProof is separate from -NetProof. Exercise the actual Ready / Start row
// on two independent clients. No test code changes the authoritative roster.
void AArenaRunner::CheckRoomClient(float Dt,AArenaState* S)
{
    if(!S || !S->Ready || !Scorecard() || !IsLocallyControlled() || GetNetMode()==NM_Standalone) return;
    const bool Host=GetNetMode()==NM_ListenServer;
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("ROOMPROOF failed %s step=%d open=%d count=%d"),Reason,ProofPresses,S->bLobbyOpen,S->PlayerArray.Num());
        FPlatformMisc::RequestExit(false);
    };
    if((JumpTestTime+=Dt)>55) return Fail(TEXT("timeout"));
    if(S->bHumansOnly && (!S->BotCards.IsEmpty() || !S->RemoteBots.IsEmpty())) return Fail(TEXT("unexpected bots"));
    if(S->bLobbyOpen){
        if(S->Elapsed>0 || S->Winner>=0 || S->Flow.Serial) return Fail(TEXT("advanced inside waiting room"));
        if(Host && ProofPresses==3 && FParse::Param(FCommandLine::Get(),TEXT("ReplaceDuringCountdown"))){
            if(S->Warmup!=3 || Scorecard()->bLobbyReady) return Fail(TEXT("dirty canceled countdown"));
            UE_LOG(LogTemp,Display,TEXT("ROOMPROOF first countdown canceled cleanly"));
            ProofPresses=0;
        }
        if(!bFrontFocus || FrontPage!=4 || S->PlayerArray.Num()!=2) return;
        AArenaPlayer* Other=nullptr;
        for(const auto& PS:S->PlayerArray) if(PS.Get()!=Scorecard()) Other=Cast<AArenaPlayer>(PS.Get());
        if(!Other || Other->GetPlayerId()==Scorecard()->GetPlayerId()) return;
        if(Host){
            if(ProofPresses==0){
                FrontAction(0,1);
                if(!S->bLobbyOpen || !S->Notice.StartsWith(TEXT("All guests"))) return Fail(TEXT("host bypassed readiness"));
                UE_LOG(LogTemp,Display,TEXT("ROOMPROOF host refused early start"));
                ProofPresses=1;
            }else if(ProofPresses==1 && Other->bLobbyReady){
                ProofPresses=2;
                FrontAction(0,1);
            }
        }else if(ProofPresses<2){
            const bool Dedicated=S->Notice.StartsWith(TEXT("Ready players "));
            if(Dedicated && Scorecard()->GetPlayerId()>Other->GetPlayerId()){
                if(!Other->bLobbyReady || !S->Notice.StartsWith(TEXT("Ready players 1 / 2"))) return;
                if(!ProofPresses){
                    UE_LOG(LogTemp,Display,TEXT("ROOMPROOF second client observed one ready"));
                    ProofPresses=1;
                    JumpTestTime=0;
                }
                if(JumpTestTime<.65f) return;
            }else if(!Dedicated && !S->Notice.StartsWith(TEXT("All guests"))) return;
            FrontAction(0,1);
            ProofPresses=2;
            UE_LOG(LogTemp,Display,TEXT("ROOMPROOF ready id=%d dedicated=%d"),Scorecard()->GetPlayerId(),Dedicated);
        }
        return;
    }
    if(ProofPresses==2 && S->Warmup>0 && S->Warmup<=3.01f){
        UE_LOG(LogTemp,Display,TEXT("ROOMPROOF countdown seconds=%.2f"),S->Warmup);
        if(!Host && FParse::Param(FCommandLine::Get(),TEXT("ReplaceDuringCountdown"))){
            UE_LOG(LogTemp,Display,TEXT("ROOMPROOF leaving after voting"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        ProofPresses=3;
        JumpTestTime=0;
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ListenMotionProof"))){
        if(S->Warmup>0 || S->Elapsed<=0 || ProofPresses==4) return;
        if(!ArenaListenMotion::Observe(*this,*S,Host)) return;
    }
#endif
    if(S->Warmup>0 || S->Elapsed<(Host?1.6f:.55f)) return;
    if(ProofPresses!=3 || JumpTestTime<2.4f || (!Host && !Scorecard()->bLobbyReady)) return Fail(TEXT("skipped readiness or countdown"));
    UE_LOG(LogTemp,Display,TEXT("ROOMPROOF live id=%d host=%d humansOnly=%d"),Scorecard()->GetPlayerId(),Host,S->bHumansOnly);
    ProofPresses=4;
    FPlatformMisc::RequestExit(false);
}
#endif
