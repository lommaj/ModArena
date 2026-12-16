#include "ArenaMode.h"
#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

// One journey per editor process, independent of pawn lifetime and player ID.
// The only fixture is the final hit. Damage, scoring, travel and voting all
// use the game's authority and input paths, with no writes to replicated state.
namespace ArenaPartyProof
{
const TCHAR* const Names[]={TEXT("Cobalt"),TEXT("Juniper"),TEXT("Amber")};
enum class EStage { Enter, Vote, Countdown, Play, Results, Travel, Finish, Done };
struct FParty
{
    TWeakObjectPtr<AArenaState> World;
    EStage Stage=EStage::Enter;
    int32 Room=0,Role=-1;
    FString SyncDir;
    float Age=0,Stable=0;
    bool Attempted=false,Denied=false,Voted=false,Scored=false,Release=false;

    int32 CheckStep=0;
    int32 LastFrame=0;
    void Frame(int32 Index)
    {
        if(Role!=0 || Index<=LastFrame || !FParse::Param(FCommandLine::Get(),TEXT("PartyFilm"))) return;
        LastFrame=Index;
        const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/PartyFilm")/FString::Printf(TEXT("Frame%02d.png"),Index));
        FScreenshotRequest::RequestScreenshot(Path,false,false);
    }

    void Go(EStage Next){Stage=Next; Age=Stable=0;}
    bool Observed(const TCHAR* Phase) const
    {
        // The external runner opens a barrier only after both guest logs
        // confirm that phase. No readiness, score or roster data is injected.
        return FPaths::FileExists(SyncDir/FString::Printf(TEXT("%s-%d.ok"),Phase,Room));
    }

    void Tick(AArenaRunner& Me,AArenaState& S,float Dt)
    {
        if(Stage==EStage::Done) return;
        const bool Host=Me.GetNetMode()==NM_ListenServer;
        auto* PC=Cast<APlayerController>(Me.GetController());
        if(!PC) return;
        auto Fail=[&](const TCHAR* Reason){
            UE_LOG(LogTemp,Error,TEXT("PARTY failed role=%d room=%d stage=%d cause=%s age=%.2f players=%d map=%s mode=%s goal=%d open=%d readyNotice=%s"),
                Role,Room,int32(Stage),Reason,Age,S.PlayerArray.Num(),*S.Layout,*S.Playlist,S.Rules.Goal,S.bLobbyOpen,*S.Notice);
            Stage=EStage::Done;
            FPlatformMisc::RequestExit(false);
        };
        auto Enter=[PC](bool Press){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Enter,
                Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(World.Get()!=&S){
            if(Room && Stage!=EStage::Travel) return Fail(TEXT("unexpected travel"));
            if(!Room && (!FParse::Value(FCommandLine::Get(),TEXT("PartyRole="),Role) ||
                Role<0 || Role>2 || (Role==0)!=Host)) return Fail(TEXT("role"));
            if(!Room && Host && !FParse::Value(FCommandLine::Get(),TEXT("PartySync="),SyncDir))
                return Fail(TEXT("missing observer"));
            ++Room; World=&S;
            Attempted=Denied=Voted=Scored=Release=false;
            Go(EStage::Enter);
        }
        if(Release){ Enter(false); Release=false; }
        if((Age+=Dt)>35.f) return Fail(TEXT("timeout"));
        if(Stage==EStage::Travel) return;
        if(Stage==EStage::Finish){
            // Leave the server alive while both guest logs flush.
            if(Age<(Host?2.f:.25f)) return;
            UE_LOG(LogTemp,Display,TEXT("PARTY passed role=%d rooms=4 games=3 results=2"),Role);
            Stage=EStage::Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        const bool Final=Room==4;
        const bool Matching=FParse::Param(FCommandLine::Get(),TEXT("PartyMatching"));
        const bool Community=(Final && Matching) || FParse::Param(FCommandLine::Get(),TEXT("PartyStartingProfile"));
        const FString Expected=Community?TEXT("COMMUNITY_DRIFT"):
            Final && FParse::Param(FCommandLine::Get(),TEXT("PartyProfiles"))?TEXT("ORBIT"):TEXT("FOUNDRY");
        if(!S.bHumansOnly || !S.BotCards.IsEmpty() || !S.RemoteBots.IsEmpty() || !S.Opponents.IsEmpty())
            return Fail(TEXT("expected humans only"));
        if(S.Layout!=(Final?TEXT("Spillway"):TEXT("PumpHouse")) || S.Playlist!=(Final?TEXT("TDM"):TEXT("DM")) ||
           S.Rules.Title!=Expected || (Community && S.Rules.Speed!=970) || S.Rules.Goal!=1 || S.TimeLimit!=600 || S.FreeRun)
            return Fail(TEXT("options not retained"));
        AArenaPlayer* Cards[3]={};
        for(const auto& Base:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) continue;
            for(int32 I=0;I<3;++I) if(Card->GetPlayerName()==Names[I] && Card->RookStyle==I+1) Cards[I]=Card;
        }
        if(S.PlayerArray.Num()!=3 || !Cards[0] || !Cards[1] || !Cards[2] || Me.Scorecard()!=Cards[Role]){
            if(Stage!=EStage::Enter) return Fail(TEXT("lost roster"));
            return;
        }
        const int32 A=Cards[0]->GetPlayerId(), B=Cards[1]->GetPlayerId(), C=Cards[2]->GetPlayerId();
        if(A==B || B==C || A==C || FMath::Min3(A,B,C)<0) return;
        const int32 Ready=int32(Cards[1]->bLobbyReady)+int32(Cards[2]->bLobbyReady);
        const bool Announced=S.Notice.StartsWith(TEXT("All guests"));
        if(S.bLobbyOpen && (S.Elapsed!=0 || S.Winner>=0 || S.Flow.Serial || S.TeamScores!=FIntPoint::ZeroValue))
            return Fail(TEXT("play advanced in lobby"));
        switch(Stage){
        case EStage::Enter:{
            if(!Me.bFrontFocus || Me.FrontPage!=4) return;
            if(!Cards[0]->bRoomHost || Cards[1]->bRoomHost || Cards[2]->bRoomHost) return;
            if(!S.bLobbyOpen || Me.bResultsFocus || Ready || Cards[0]->bLobbyReady || Me.Health!=100)
                return Fail(TEXT("stale waiting state"));
            int32 Red=0,Blue=0;
            for(const auto* Card:Cards){
                if(Card->Frags || Card->Deaths) return Fail(TEXT("scores carried over"));
                Red+=Card->Team==0; Blue+=Card->Team==1;
            }
            if(Final && (Red+Blue!=3 || !Red || !Blue)) return;
            UE_LOG(LogTemp,Display,TEXT("PARTY room=%d role=%d roster=%d,%d,%d red=%d blue=%d mode=%s map=%s goal=%d clean"),
                Room,Role,A,B,C,Red,Blue,*S.Playlist,*S.Layout,S.Rules.Goal);
            Go(EStage::Vote);
            break;}
        case EStage::Vote:
            if(!S.bLobbyOpen){
                if(Room==3 || (Host?!Denied:!Voted) || Ready!=2 || S.Warmup<2.3f || S.Warmup>3.01f)
                    return Fail(TEXT("early start or skipped countdown"));
                UE_LOG(LogTemp,Display,TEXT("PARTY countdown room=%d role=%d seconds=%.2f"),Room,Role,S.Warmup);
                Go(EStage::Countdown); return;
            }
            if(Host){
                if(Age<.6f || (!Attempted && !Observed(TEXT("roster")))) return;
                if(Room==1 && Ready==0) Frame(1);
                if(Room==1 && Ready==2) Frame(2);
                if(Room==4 && Ready==2) Frame(7);
                if(!Attempted || (!Denied && Ready==1)){
                    if(Ready!=int32(Attempted)) return Fail(TEXT("vote order"));
                    Me.FrontAction(0,1);
                    if(!S.bLobbyOpen || !S.Notice.StartsWith(TEXT("All guests"))) return Fail(TEXT("bypassed readiness"));
                    UE_LOG(LogTemp,Display,TEXT("PARTY refused room=%d ready=%d"),Room,Ready);
                    Denied=Attempted; Attempted=true; Stable=0;
                }else if(Denied && Room==3){
                    if(Ready!=1) return Fail(TEXT("expected one pending vote"));
                    if((Stable+=Dt)<.9f || !Observed(TEXT("change"))) return;
                    if(FParse::Param(FCommandLine::Get(),TEXT("PartyProfiles")) && CheckStep<2){
                        if(!CheckStep){
                            Me.FrontAction(6,1);
                            Me.FrontAction(4,-1);
                            if(Me.ChoiceCommunity!="Drift") return Fail(TEXT("fixture missing from rules menu"));
                            Me.FrontAction(5,1);
                            Me.FrontAction(3,1);
                            if(!Me.RoomCheck.IsValid()) return Fail(TEXT("no content check"));
                            ++CheckStep;
                            return;
                        }
                        if(Me.RoomCheck.IsValid()) return;
                        if(!S.Notice.StartsWith(TEXT("Rules check failed")) || Me.bFrontTravel ||
                            Me.PendingRoomChanges() || Ready!=1 || !S.bLobbyOpen) return Fail(TEXT("content mismatch lost party"));
                        UE_LOG(LogTemp,Display,TEXT("PARTY content mismatch recovered in room"));
                        Me.FrontAction(6,1);
                        Me.FrontAction(4,1);
                        if(!Me.ChoiceCommunity.IsEmpty() || Me.ChoiceRules!=1) return Fail(TEXT("fallback unavailable"));
                        Me.FrontAction(5,1);
                        ++CheckStep;
                    }
                    if(LastFrame<6){
                        if(Matching){
                            Me.FrontAction(6,1);
                            Me.FrontAction(4,-1);
                            if(Me.ChoiceCommunity!="Drift") return Fail(TEXT("missing shared selection"));
                            Me.FrontAction(5,1);
                        }
                        Me.FrontAction(1,1); Me.FrontAction(2,1);
                    }
                    if(Me.ChoiceMode!=1 || Me.ChoiceMap!=1 || Me.GoalChoice!=1)
                        return Fail(TEXT("TDM Spillway selection"));
                    if(FParse::Param(FCommandLine::Get(),TEXT("PartyFilm")) && LastFrame<6){
                        Me.FrontRow=3;
                        Frame(6);
                        return;
                    }
                    Me.FrontAction(3,1);
                    UE_LOG(LogTemp,Display,TEXT("PARTY apply TDM Spillway with one pending vote"));
                    Go(EStage::Travel);
                }else if(Denied && Ready==2 && (Stable+=Dt)>.5f){
                    Me.FrontAction(0,1);
                    if(S.bLobbyOpen || S.Warmup<=0) return Fail(TEXT("no countdown"));
                }
            }else if(Room==3 && Cards[1]->bLobbyReady && !Cards[2]->bLobbyReady && Announced){
                UE_LOG(LogTemp,Display,TEXT("PARTY pending change role=%d"),Role);
                Go(EStage::Travel);
            }else if(!Voted && Announced && ((Role==1 && Ready==0) ||
                    (Role==2 && Room!=3 && Cards[1]->bLobbyReady && Ready==1)) && (Stable+=Dt)>.35f){
                Me.FrontAction(0,1);
                Voted=true;
                UE_LOG(LogTemp,Display,TEXT("PARTY voted room=%d role=%d"),Room,Role);
            }
            break;
        case EStage::Countdown:
            if(Room==1 && S.Warmup<1.9f) Frame(3);
            if(S.bLobbyOpen || S.Winner>=0) return Fail(TEXT("countdown canceled"));
            if(S.Warmup>0 || S.Elapsed<.2f) return;
            if(Age<2.35f || Me.bFrontFocus || Me.bResultsFocus) return Fail(TEXT("early live"));
            UE_LOG(LogTemp,Display,TEXT("PARTY live room=%d role=%d mode=%s map=%s"),Room,Role,*S.Playlist,*S.Layout);
            if(Room==1) Frame(4);
            if(Final) Frame(8);
            Go(Final?EStage::Finish:EStage::Play);
            break;
        case EStage::Play:{
            // Let a guest win first, then the host. The same trio observes
            // the full scorecard after each server-side damage transaction.
            const int32 Winner=Room==1?1:0,Loser=Room==1?2:1;
            if(Host && !Scored && S.Elapsed>1.6f){
                auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
                auto* Source=Cast<AArenaRunner>(Cards[Winner]->GetPawn());
                auto* Victim=Cast<AArenaRunner>(Cards[Loser]->GetPawn());
                if(!Mode || !Source || !Victim || Victim->Health!=100 || Victim->Grace>0) return Fail(TEXT("fixture"));
                Mode->HurtPlayer(Victim,100,Source);
                Scored=true;
            }
            if(S.Winner<0 || !Me.bResultsFocus) return;
            if(S.Winner!=Cards[Winner]->GetPlayerId() || Me.ResultsRow!=0) return Fail(TEXT("wrong result"));
            for(int32 I=0;I<3;++I)
                if(Cards[I]->Frags!=int32(I==Winner) || Cards[I]->Deaths!=int32(I==Loser)) return;
            UE_LOG(LogTemp,Display,TEXT("PARTY result room=%d role=%d winner=%s id=%d victim=%d"),Room,Role,Names[Winner],
                S.Winner,Cards[Loser]->GetPlayerId());
            if(Room==1) Frame(5);
            Go(EStage::Results);
            break;}
        case EStage::Results:
            if(!Host){Go(EStage::Travel); return;}
            if(Age<1.f || !Observed(TEXT("results"))) return;
            if(!Me.bResultsFocus || Me.ResultsRow!=0) return Fail(TEXT("lost results"));
            Enter(true); Release=true;
            UE_LOG(LogTemp,Display,TEXT("PARTY rematch input room=%d"),Room);
            Go(EStage::Travel);
            break;
        default: break;
        }
    }
};
}

void AArenaRunner::CheckPartyClient(float Dt,AArenaState* S)
{
    if(!S || !S->Ready || !Scorecard() || !IsLocallyControlled() || GetNetMode()==NM_Standalone) return;
    static ArenaPartyProof::FParty Party;
    Party.Tick(*this,*S,Dt);
}
#endif
