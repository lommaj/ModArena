#include "ArenaMode.h"
#if WITH_EDITOR
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

namespace ArenaHostToolsProof
{
enum class EStage { Lobby, Edit, Vote, Warmup, Live, Pause, Confirm, Travel, Finish, Done };

struct FJourney
{
    EStage Step=EStage::Lobby;
    TWeakObjectPtr<AArenaState> World;
    TWeakObjectPtr<UProceduralMeshComponent> LastAttachment;
    FString SyncDir;
    float Age=0;
    int32 Room=0;
    bool Release=false,Requested=false;

    void Go(EStage Next){Step=Next; Age=0; Requested=false;}
    bool GuestSaw(const TCHAR* Phase) const
    {
        return FPaths::FileExists(SyncDir/FString::Printf(TEXT("%s-%d.ok"),Phase,Room));
    }

    // Check the actual actor and hand attachment as well as replicated rows.
    // The glass pane is also an impact rig. It is never an opponent.
    const TCHAR* Missing=TEXT("none");
    bool CheckBots(AArenaState& S,int32 Count,bool Live)
    {
        auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
        const auto& Rigs=Mode?Mode->Bots:S.RemoteBots;
        auto Blocked=[this](const TCHAR* Reason){Missing=Reason;return false;};
        if(S.BotSlots!=Count) return Blocked(TEXT("BotSlots"));
        if(S.Opponents.Num()!=Count) return Blocked(TEXT("Opponents"));
        if(S.BotCards.Num()!=Count) return Blocked(TEXT("BotCards"));
        if(Rigs.Num()!=Count) return Blocked(TEXT("Rig count"));
        if(S.Snapshot.Num()!=(Live?Count:0)) return Blocked(TEXT("Snapshot count"));
        if((!Mode && S.Lives.Num()!=Count)) return Blocked(TEXT("Lives"));
        int32 Actors=0,Attachments=0;
        for(TActorIterator<AImpactRig> It(S.GetWorld());It;++It){
            auto* Rig=*It;
            if(Rig==S.Window.Get()) continue;
            ++Actors;
            if(!Rigs.Contains(Rig)) return Blocked(TEXT("extra rig"));
            if(!Rig->Body) return Blocked(TEXT("body"));
            if(!Rig->Body->GetSkeletalMeshAsset()) return Blocked(TEXT("mesh"));
            if(Rig->Body->GetSkeletalMeshAsset()->GetName()!="SK_Rook") return Blocked(TEXT("SK_Rook"));
            TInlineComponentArray<UProceduralMeshComponent*> Parts(Rig);
            for(auto* Part:Parts){
                // Rook has a hand socket. The permanent forearm guard on
                // lowerarm_r also uses a procedural mesh in the waiting room.
                if(Part->GetAttachParent()!=Rig->Body.Get() || Part->GetAttachSocketName()!="hand_r") continue;
                if(!Live) return Blocked(TEXT("item in room"));
                if(!Part->IsVisible()) return Blocked(TEXT("item hidden"));
                if(!Part->IsRegistered()) return Blocked(TEXT("item inactive"));
                if(Part->GetNumSections()<=0) return Blocked(TEXT("empty item"));
                LastAttachment=Part;
                ++Attachments;
            }
        }
        if(Actors!=Count) return Blocked(TEXT("actor count"));
        if(Attachments!=(Live?Count:0)) return Blocked(TEXT("attachment count"));
        if(!Live || !Count){
            if(LastAttachment.IsValid() && LastAttachment->IsRegistered()) return Blocked(TEXT("old attachment"));
            if(S.OrbPositions.Num()) return Blocked(TEXT("orb positions"));
            if(S.RemoteOrbs.Num()) return Blocked(TEXT("remote orbs"));
        }
        if(!Live && Count && S.BotCards[0]!=FIntPoint::ZeroValue) return Blocked(TEXT("bot score"));
        if(Live && Count){
            if(!S.Snapshot[0].Life) return Blocked(TEXT("snapshot life"));
            if(S.Snapshot[0].Down) return Blocked(TEXT("snapshot down"));
            if(!Mode && S.Lives[0]!=S.Snapshot[0].Life) return Blocked(TEXT("remote life"));
        }
        Missing=TEXT("none");
        return true;
    }

    void Tick(AArenaRunner& Me,AArenaState& S,float Dt)
    {
        if(Step==EStage::Done) return;
        const bool Host=Me.GetNetMode()==NM_ListenServer;
        auto* PC=Cast<APlayerController>(Me.GetController());
        if(!PC) return;
        auto Fail=[&](const TCHAR* Cause){
            UE_LOG(LogTemp,Error,TEXT("HOSTTOOLS failed cause=%s room=%d step=%d age=%.2f host=%d page=%d open=%d slots=%d cards=%d origins=%d remote=%d snapshots=%d"),
                Cause,Room,int32(Step),Age,Host,Me.FrontPage,S.bLobbyOpen,S.BotSlots,S.BotCards.Num(),
                S.Opponents.Num(),S.RemoteBots.Num(),S.Snapshot.Num());
            UE_LOG(LogTemp,Error,TEXT("HOSTTOOLS missing=%s players=%d focus=%d menu=%d warmup=%.2f elapsed=%.2f"),
                Missing,S.PlayerArray.Num(),Me.bFrontFocus,Me.bMenu,S.Warmup,S.Elapsed);
            for(const auto& Other:S.PlayerArray) if(auto* C=Cast<AArenaPlayer>(Other.Get()))
                UE_LOG(LogTemp,Error,TEXT("HOSTTOOLS player=%s id=%d host=%d ready=%d style=%d self=%d"),
                    *C->GetPlayerName(),C->GetPlayerId(),C->bRoomHost,C->bLobbyReady,C->RookStyle,C==Me.Scorecard());
            Step=EStage::Done;
            FPlatformMisc::RequestExit(false);
        };
        auto Escape=[PC](bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Escape,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(World.Get()!=&S){
            if(Room && Step!=EStage::Travel) return Fail(TEXT("unexpected travel"));
            if(!Room && Host && !FParse::Value(FCommandLine::Get(),TEXT("HostToolsSync="),SyncDir))
                return Fail(TEXT("missing observer"));
            ++Room; World=&S; Release=false;
            Go(EStage::Lobby);
        }
        if(Release){Escape(false); Release=false;}
        if((Age+=Dt)>35) return Fail(TEXT("timeout"));
        if(Step==EStage::Travel) return;
        if(Step==EStage::Finish){
            if(Age<(Host?1.5f:.5f)) return;
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS passed host=%d rooms=4 games=2"),Host);
            Step=EStage::Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        const int32 Count=Room==2 || Room==3 ? 1 : 0;
        if(S.Layout!="PumpHouse" || S.Playlist!="DM" || S.Rules.Title!="FOUNDRY" ||
           S.Rules.Goal!=10 || S.TimeLimit!=600 || S.FreeRun || S.Winner>=0) return Fail(TEXT("room settings"));
        AArenaPlayer* Owner=nullptr;
        AArenaPlayer* Guest=nullptr;
        for(const auto& Other:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Other.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) continue;
            if(Card->bRoomHost && Card->GetPlayerName()=="Cobalt" && Card->RookStyle==1) Owner=Card;
            if(!Card->bRoomHost && Card->GetPlayerName()=="Juniper" && Card->RookStyle==2) Guest=Card;
        }
        if(S.PlayerArray.Num()!=2 || !Owner || !Guest || Owner->GetPlayerId()==Guest->GetPlayerId() ||
           Me.Scorecard()!=(Host?Owner:Guest)){
            if(Step==EStage::Lobby) return;
            return Fail(TEXT("lost player"));
        }
        if(S.bLobbyOpen && (S.Elapsed!=0 || S.Flow.Serial || Owner->Frags || Owner->Deaths || Guest->Frags || Guest->Deaths))
            return Fail(TEXT("stale match"));
        switch(Step){
        case EStage::Lobby:
            if(!S.bLobbyOpen || Guest->bLobbyReady || Owner->bLobbyReady) return Fail(TEXT("stale votes"));
            if(!Me.bFrontFocus || Me.FrontPage!=4 || !CheckBots(S,Count,false)) return;
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS room=%d host=%d owner=%d guest=%d bots=%d clean"),
                Room,Host,Owner->GetPlayerId(),Guest->GetPlayerId(),Count);
            Go(Room==1 || Room==3?EStage::Edit:EStage::Vote);
            break;
        case EStage::Edit:
            if(!Host){Go(EStage::Travel);return;}
            if(!GuestSaw(TEXT("room")) || Age<.3f) return;
            Me.FrontAction(6,Room==1?1:-1);
            if(!Me.PendingRoomChanges() || !S.bLobbyOpen || !CheckBots(S,Count,false))
                return Fail(TEXT("slot edit was not pending"));
            Me.FrontAction(3,1);
            if(!Me.bFrontTravel) return Fail(TEXT("apply"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS applied room=%d from=%d to=%d"),Room,Count,1-Count);
            Go(EStage::Travel);
            break;
        case EStage::Vote:
            if(!S.bLobbyOpen){
                if(!Requested || !Guest->bLobbyReady || S.Warmup<2.3f || S.Warmup>3.01f)
                    return Fail(TEXT("readiness bypass"));
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS countdown room=%d host=%d seconds=%.2f"),Room,Host,S.Warmup);
                Go(EStage::Warmup);
                return;
            }
            if(!Host && !Requested && Age>.3f){
                Me.FrontAction(0,1);
                Requested=true;
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS vote room=%d"),Room);
            }else if(Host && !Requested && Guest->bLobbyReady && GuestSaw(TEXT("room"))){
                Me.FrontAction(0,1);
                if(S.bLobbyOpen) return Fail(TEXT("start blocked"));
                Requested=true;
            }
            break;
        case EStage::Warmup:
            if(S.bLobbyOpen) return Fail(TEXT("countdown aborted"));
            if(S.Warmup>0 || S.Elapsed<.65f || !CheckBots(S,Count,true)) return;
            if(Age<2.35f || Me.bFrontFocus || Me.bMenu) return Fail(TEXT("play input"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS live room=%d host=%d bots=%d cards=%d snapshots=%d hands=%d"),
                Room,Host,Count,S.BotCards.Num(),S.Snapshot.Num(),Count);
            Go(Host?EStage::Live:(Room==2?EStage::Travel:EStage::Finish));
            break;
        case EStage::Live:
            if(!GuestSaw(TEXT("live"))) return;
            if(Room==4){Go(EStage::Finish);return;}
            Escape(true); Release=true; Go(EStage::Pause);
            break;
        case EStage::Pause:
            if(!Me.bMenu || Me.FrontPage!=3 || Age<.2f) return;
            Me.FrontAction(2,1);
            if(Me.FrontPage!=8 || Me.bFrontTravel) return Fail(TEXT("missing confirmation"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS confirmation kept party live"));
            Go(EStage::Confirm);
            break;
        case EStage::Confirm:
            if(Age<.35f) return;
            if(!Me.bMenu || Me.FrontPage!=8 || S.bLobbyOpen) return Fail(TEXT("confirmation lost"));
            Me.FrontAction(1,1);
            if(!Me.bFrontTravel) return Fail(TEXT("return refused"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS confirmed return"));
            Go(EStage::Travel);
            break;
        default: break;
        }
    }
};
}

void AArenaRunner::CheckHostTools(float Dt,AArenaState* S)
{
    if(!S || !S->Ready || !Scorecard() || !IsLocallyControlled() || GetNetMode()==NM_Standalone) return;
    static ArenaHostToolsProof::FJourney Journey;
    Journey.Tick(*this,*S,Dt);
}
#endif
