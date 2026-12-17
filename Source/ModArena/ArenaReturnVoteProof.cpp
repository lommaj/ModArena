#include "ArenaMode.h"
#if WITH_EDITOR
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

void AArenaRunner::CheckReturnVote(float Dt,AArenaState* S)
{
    if(!S || !S->Ready || !Scorecard() || !IsLocallyControlled() || GetNetMode()==NM_Standalone) return;
    static TWeakObjectPtr<AArenaState> World;
    static int32 Room=0,Step=0,Last=0;
    static float Age=0;
    static FKey Held;
    static bool Done=false;
    if(Done) return;
    const bool Host=GetNetMode()==NM_ListenServer;
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC) return;
    auto Input=[&](FKey Key,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        Held=Press?Key:FKey();
    };
    auto Go=[&](int To){Age=0;Step=To;};
    static int32 Shot=0;
    const bool Film=Host && FParse::Param(FCommandLine::Get(),TEXT("ReturnVoteFilm"));
    auto Frame=[&](int32 Number){
        if(!Film || Shot>=Number) return;
        Shot=Number;
        const FString File=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/ReturnVoteFilm")/
            FString::Printf(TEXT("Frame%02d.png"),Number));
        FScreenshotRequest::RequestScreenshot(File,false,false);
    };
    const auto& Vote=S->ReturnVote;
    auto Stop=[&](const TCHAR* Error){
        if(Error){
            UE_LOG(LogTemp,Error,TEXT("BALLOT failed host=%d room=%d step=%d age=%.2f serial=%d msg=%s page=%d error=%s"),
                Host,Room,Step,Age,Vote.Serial,*Vote.Message,FrontPage,Error);
        }else{
            UE_LOG(LogTemp,Display,TEXT("BALLOT passed host=%d rooms=2 starts=2"),Host);
        }
        Done=true;
        FPlatformMisc::RequestExit(false);
    };
    if(World.Get()!=S){
        if(Room && (Room!=1 || Step!=9)) return Stop(TEXT("unexpected travel"));
        ++Room;World=S;Go(0);
    }
    if(Held.IsValid()) Input(Held,false);
    if((Age+=Dt)>30 || S->Winner>=0) return Stop(TEXT("timeout or match ended"));
    if(Step==9) return;
    if(Step==10){ if(Age>(Host?2.f:.2f)) Stop(nullptr); return; }
    if(Step==0){
        if(!S->bLobbyOpen || S->PlayerArray.Num()!=2 || !bFrontFocus || FrontPage!=4 || Age<.45f) return;
        if(!S->bRunnerDeathmatch || S->BotSlots!=1 || !S->BotCards.IsEmpty() || !S->RemoteBots.IsEmpty() ||
           !S->Snapshot.IsEmpty() || S->Elapsed!=0 || Vote.Serial || Vote.Active() ||
           Scorecard()->bLobbyReady || Scorecard()->Frags || Scorecard()->Deaths)
            return Stop(TEXT("unclean room"));
        for(const auto& Entry:S->PlayerArray){
            const auto* Card=Cast<AArenaPlayer>(Entry.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator() || Card->Frags || Card->Deaths)
                return Stop(TEXT("unclean player roster"));
        }
        Frame(Room==1?1:7);
        ServerReturnVote(0,true,true);
        UE_LOG(LogTemp,Display,TEXT("BALLOT room=%d host=%d cleared"),Room,Host);
        Go(1);return;
    }
    if(Step==1){
        if(!S->bLobbyOpen || Vote.Active()) return Stop(TEXT("premature"));
        if(Host){
            bool Ready=false;
            for(const auto& Entry:S->PlayerArray){
                const auto* Card=Cast<AArenaPlayer>(Entry.Get());
                if(Card && !Card->bRoomHost && Card->bLobbyReady) Ready=true;
            }
            if(!Ready) return;
        }else if(Age<.65f) return;
        FrontAction(0,1);
        Go(2);return;
    }
    if(Step==2){
        if(S->bLobbyOpen || S->Warmup>0 || S->Elapsed<.5f) return;
        if(Vote.Active() || Vote.Serial || !S->bRunnerDeathmatch || S->BotSlots!=1 ||
           !S->BotCards.IsEmpty() || !S->RemoteBots.IsEmpty() || !S->Snapshot.IsEmpty()) return Stop(TEXT("start"));
        // Pawn, controller identity and public scorecard may arrive separately.
        // Keep the guest's vote pending until the runner roster has replicated.
        int32 Humans=0,Bots=0;
        for(const auto& Entry:S->PlayerArray){
            const auto* Card=Cast<AArenaPlayer>(Entry.Get());
            const auto* Pawn=Card?Cast<AArenaRunner>(Card->GetPawn()):nullptr;
            if(!Pawn || Pawn->Scorecard()!=Card || Card->IsOnlyASpectator()) return;
            if(!Card->IsABot()){++Humans;continue;}
            if(Card->GetPlayerId()!=10001 || Card->bRoomHost || Card->bLobbyReady || Card->Team!=-1)
                return Stop(TEXT("bot voting authority"));
            ++Bots;
        }
        if(Humans!=2 || Bots!=1) return;
        UE_LOG(LogTemp,Display,TEXT("BALLOT live room=%d host=%d humans=%d bots=%d"),Room,Host,Humans,Bots);
        Frame(Room==1?2:8);
        if(Room==2){Go(10);return;}
        if(!Host) Input(EKeys::Escape,true);
        Go(3);return;
    }
    const double Now=S->GetServerWorldTimeSeconds();
    if(Step==3){
        if(!Host){
            if(!bMenu || FrontPage!=3 || Age<.3f || Now<Vote.Deadline+.4) return;
            FrontAction(2,1);
        }
        Go(4);return;
    }
    if(Step==4){
        if(!Vote.Active() || Vote.Serial!=Last+1) return;
        ++Last;
        if(Vote.Yes.Num()!=1 || Vote.Required!=2 || Vote.Yes.Contains(Scorecard()->GetPlayerId())==Host ||
            Vote.Seconds(Now)<12 || Vote.Seconds(Now)>15 ||
            !Vote.Caption(Now,Scorecard()->GetPlayerId()).Contains(TEXT("1 / 2"))) return Stop(TEXT("bad ballot"));
        if(Host) ServerReturnVote(Last-1,false,true);
        else ServerReturnVote(Last,false,true);
        UE_LOG(LogTemp,Display,TEXT("BALLOT active host=%d serial=%d time=%d"),Host,Last,Vote.Seconds(Now));
        Go(5);return;
    }
    if(Step==5){
        if(!Vote.Active() || Vote.Yes.Num()!=1) return Stop(TEXT("stale or duplicate action counted"));
        if(Age<1.f) return;
        if(Last==3){
            if(Host) Input(EKeys::Y,true);
            Go(9);return;
        }
        if(Last==2 && Host) Input(EKeys::N,true);
        Go(6);return;
    }
    if(Step==6){
        if(Film && Last==1){
            if(Age>1.5f) Frame(3);
            if(Age>6 && Age<8 && !bMenu && Shot==3) Input(EKeys::Escape,true);
            if(Age>6.5f && bMenu) Frame(4);
            if(Age>9 && bMenu && Shot==4) Input(EKeys::Escape,true);
        }

        if(Vote.Active()) return;
        if(Vote.Serial!=Last || !Vote.Yes.IsEmpty() || !Vote.Message.Contains(Last==1?TEXT("expired"):TEXT("declined")) ||
           S->bLobbyOpen || (Last==1 && Age<11.f)) return Stop(TEXT("wrong resolution"));
        UE_LOG(LogTemp,Display,TEXT("BALLOT continued host=%d serial=%d msg=%s"),Host,Last,*Vote.Message);
        Frame(Last==1?5:6);
        if(!Host) ServerReturnVote(Last,true,true);
        Go(3);
    }
}
#endif
