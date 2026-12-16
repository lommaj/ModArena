#include "ArenaInstance.h"
#if WITH_EDITOR
#include "ArenaMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace ArenaRecoveryProof
{
void Start(UArenaInstance* Instance)
{
    FString Scenario;
    if(!FParse::Value(FCommandLine::Get(),TEXT("RecoveryCase="),Scenario)) return;
    const bool Host=FParse::Param(FCommandLine::Get(),TEXT("RecoveryHost"));
    const TWeakObjectPtr<UArenaInstance> Weak(Instance);
    FTSTicker::GetCoreTicker().AddTicker(TEXT("ModArena.HostRecovery"),0,
        [Weak,Scenario,Host,Stage=0,Age=0.f](float Dt) mutable {
        auto* G=Weak.Get();
        if(!G || IsEngineExitRequested()) return false;
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("RECOVERY failed stage=%d reason=%s"),Stage,Why);
            FPlatformMisc::RequestExit(false);
            return false;
        };
        if((Age+=Dt)>35) return Fail(TEXT("timeout"));
        auto* W=G->GetWorld();
        if(!W || W->bIsTearingDown) return true;
        if(Host && Stage==2){
            if(Age<.3f) return true;
            if(W->NextURL.IsEmpty()) return Fail(TEXT("host had already finished travel"));
            UE_LOG(LogTemp,Display,TEXT("RECOVERY host exited during travel"));
            FPlatformMisc::RequestExit(false);
            return false;
        }
        auto* S=W->GetGameState<AArenaState>();
        auto* PC=W->GetFirstPlayerController();
        auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!S || !S->Ready || !P || !P->Scorecard() || P->bFrontTravel) return true;
        const bool Solo=W->GetNetMode()==NM_Standalone;
        if(Stage==0){
            if(!P->bFrontFocus || !S->bLobbyOpen) return true;
            if(Scenario==TEXT("Travel")){
                if(!Solo) return Fail(TEXT("expected local setup"));
                P->ChoiceMap=1;
                P->RememberLobbySettings();
                P->bFrontTravel=true;
                Stage=3;
                GEngine->BroadcastTravelFailure(W,ETravelFailure::PackageMissing,TEXT("Missing test package"));
                return true;
            }
            if(Solo || P->FrontPage!=4 || S->PlayerArray.Num()!=2) return true;
            if(!Host){
                P->ChoiceMap=1;
                P->RememberLobbySettings();
                P->FrontAction(0,1);
            }else{
                auto* Mode=W->GetAuthGameMode<AArenaMode>();
                if(!Mode || Mode->Players.Num()!=2 || !Mode->Players[1]->Scorecard() ||
                   !Mode->Players[1]->Scorecard()->bLobbyReady) return true;
                if(Scenario==TEXT("Results")) P->FrontAction(0,1);
                if(Scenario==TEXT("DuringTravel")){
                    P->FrontAction(2,1); // Select Spillway.
                    P->FrontAction(3,1); // Apply and notify both clients.
                    if(!P->bFrontTravel || W->NextURL.IsEmpty()) return Fail(TEXT("travel did not start"));
                    // Keep the server in the normal travel window long enough
                    // for the guest to receive its remote travel instruction.
                    W->NextSwitchCountdown=2.f;
                    Stage=2; Age=0;
                    return true;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("RECOVERY in waiting room"));
            Stage=Scenario==TEXT("Results")?1:3;
            Age=0;
            return true;
        }
        if(Stage==1){
            if(Host && S->Warmup<=0 && !S->bLobbyOpen && S->Winner<0)
                W->GetAuthGameMode<AArenaMode>()->Award(P);
            if(!P->bResultsFocus || S->Winner<0) return true;
            UE_LOG(LogTemp,Display,TEXT("RECOVERY saw results"));
            Stage=3; Age=0;
        }
        if(Host){
            if(Stage==3 && Age>.9f){ P->ReturnToLobby(); Stage=4; }
            if(Stage==4 && Solo && S->bLobbyOpen && P->bFrontFocus){
                UE_LOG(LogTemp,Display,TEXT("RECOVERY host closed room"));
                FPlatformMisc::RequestExit(false);
                return false;
            }
            return true;
        }
        if(Stage==3 && Solo && S->bLobbyOpen && P->bFrontFocus && !P->FrontPage){
            if(P->bResultsFocus || G->JoinedListedPort || G->ReturnMenu || P->ChoiceMap!=1 ||
                P->FrontNotice.IsEmpty() || !G->Error.IsEmpty()) return Fail(TEXT("stale setup"));
            UE_LOG(LogTemp,Display,TEXT("RECOVERY setup notice=%s"),*P->FrontNotice);
            Stage=4;
            P->FrontAction(0,1);
            return true;
        }
        if(Stage==4 && Solo && !S->bLobbyOpen && S->Elapsed>.1f){
            if(P->bResultsFocus || P->bFrontFocus || S->Winner>=0 || S->Layout!=TEXT("Spillway") ||
                !P->FrontNotice.IsEmpty() || S->PlayerArray.Num()!=1) return Fail(TEXT("new session invalid"));
            UE_LOG(LogTemp,Display,TEXT("RECOVERY passed case=%s live=Spillway"),*Scenario);
            FPlatformMisc::RequestExit(false);
            return false;
        }
        return true;
    });
}
}
#endif
