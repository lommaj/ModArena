#include "SaltRun.h"
#include "../ArenaCatalog.h"

#if WITH_EDITOR
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace SaltRejoinProof
{
// Process roles: server, returning attacker, resident defender, unrelated
// claimant, and a new voter after expiry. Only the first process coordinates
// steps. Each client acknowledges its own replicated view, never a timer.
enum EStep : int32 { Buy,Armor,Spend,Save,Depart,Restore,Retry,Leave,Expiry,Fresh,Done };
static constexpr const TCHAR* Names[]={TEXT("buy"),TEXT("armor"),TEXT("spend"),TEXT("save"),
    TEXT("depart"),TEXT("restore"),TEXT("retry"),TEXT("leave"),TEXT("expiry"),TEXT("fresh"),TEXT("done")};
static const FVector Away(-3750,-460,92);

static bool Clean(ASaltRunner* P)
{
    return P->Health==100 && !P->Kit && !P->Armor && !P->bUtilitySpent && !P->bCarriedKit &&
        P->Credits==4 && !P->Scorecard()->Frags && !P->Scorecard()->Deaths;
}

static bool Inventory(ASaltRunner* P,bool Attack,bool Remote,int32 Step)
{
    if(P->Kit!=(Attack?8:3) || P->bCarriedKit!=bool(!Remote && Attack && Step>=Save) || P->Health!=(Attack && Step>=Save?72:100)) return false;
    if(Attack && Step>=Save && FVector::Dist(P->GetActorLocation(),Away)>6.) return false;
    if(Remote) return P->Credits==4 && !P->Armor && !P->bUtilitySpent;
    const int32 CostLeft=(Attack?0:1)+(Step==Buy?2:0);
    return P->Credits==CostLeft && P->Armor==(Step==Buy?0:Attack && Step>=Save?18:25) &&
        P->bUtilitySpent==(Attack && Step>=Spend);
}

// Leave the old world first. A plain loopback ClientTravel from the setup
// world must recover the seat using the real in-memory identity. No token
// is read, copied into a URL or written to a log by this proof.
static void ToSetup(ASaltRunner* Me,const FString& Sync,int32 Port,bool Return)
{
    const TWeakObjectPtr<UGameInstance> Instance=Me->GetWorld()->GetGameInstance();
    UGameplayStatics::OpenLevel(Me,TEXT("/Engine/Maps/Entry"),true,
        TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup"));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Instance,Sync,Port,Return](float){
        if(!Instance.IsValid()) return false;
        UWorld* W=Instance->GetWorld();
        if(!W || W->bIsTearingDown || W->GetNetMode()!=NM_Standalone) return true;
        auto* S=W->GetGameState<AArenaState>();
        auto* PC=W->GetFirstPlayerController();
        if(!S || !S->Ready || !S->bLobbyOpen || !PC || !PC->GetPawn()) return true;
        if(Return){
            if(!FPaths::FileExists(Sync/TEXT("return.ok"))) return true;
            UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN reconnect from setup"));
            PC->ClientTravel(FString::Printf(TEXT("127.0.0.1:%d"),Port),TRAVEL_Absolute);
        }else UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN abandoned to setup"));
        return false;
    }),.1f);
}

struct FRun
{
    // The process survives travel. A different game state is permitted only
    // on a real reconnect or on timeout. Room-specific gates are reset below.
    TWeakObjectPtr<ASaltRunState> Room;
    TWeakObjectPtr<UGameInstance> Instance;
    FString Sync;
    int32 Role=-1,Port=0,Step=Buy,Observed=-1,OldId=-1,GuardId=-1,NewId=-1,Serial=-1;
    bool First=false,FreshRoom=false,Voted=false,Active=false,Gap=false,Released=false;
    double Until=0,Remaining=0,Deadline=0;
    float InputAge=0;
    FKey Held;

    void Tick(ASaltRunMode* Mode,ASaltRunState& S,float Dt)
    {
        if(Step==Done || !S.Ready) return;
        UWorld* W=S.GetWorld();
        auto* PC=Mode?nullptr:W->GetFirstPlayerController();
        auto* Me=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("SALT_REJOIN failed role=%d step=%s reason=%s phase=%s players=%d notice=%s"),
                Role,Names[Step],Why,*S.Flow.Phase.ToString(),S.PlayerArray.Num(),*S.Notice);
            Step=Done;
        };
        if(Role<0){
            const TCHAR* Cmd=FCommandLine::Get();
            int32 Limit=0;
            if(!FParse::Value(Cmd,TEXT("SaltRejoinRole="),Role) || Role<0 || Role>4 || (Role==0)!=(Mode!=nullptr) ||
               !FParse::Value(Cmd,TEXT("SaltRejoinPort="),Port) || Port<1024 || Port>65535 ||
               !FParse::Value(Cmd,TEXT("SaltRejoinSync="),Sync) || !FPaths::DirectoryExists(Sync) ||
               (Mode && (!FParse::Param(Cmd,TEXT("HumansOnly")) ||
                  !FParse::Value(Cmd,TEXT("ArenaMaxPlayers="),Limit) || Limit!=2))) return Fail(TEXT("options"));
            Instance=W->GetGameInstance();
            Room=&S;
            if(Role==4){FreshRoom=true; Step=Fresh;}
        }
        if(Instance.Get()!=W->GetGameInstance()) return Fail(TEXT("changed game instance"));
        if(Room.Get()!=&S){
            if(Role==1 && Step==Restore && !Gap){
                Gap=true;
            }else if((Mode || Role==2) && Step==Expiry && Gap && !FreshRoom){
                if(Mode && Remaining>.5) return Fail(TEXT("early timeout"));
                FreshRoom=true; Step=Fresh; Observed=-1; Voted=Active=Released=false;
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN new room role=%d"),Role);
            }else return Fail(TEXT("unexpected travel"));
            Room=&S;
        }
        if(!S.bFromLobby || !S.bHumansOnly || S.Playlist!="SALTRUN" || S.Layout!="Saltworks" ||
           S.BotSlots || S.FreeRun || S.Winner>=0 || S.Round!=1 || S.Attacking!=0 ||
           S.TeamScores!=FIntPoint::ZeroValue || !S.Drops.IsEmpty()) return Fail(TEXT("unexpected match state"));
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid() && PC){Key(Held,false);Held=FKey();}
        ASaltRunner* A=nullptr;
        ASaltRunner* B=nullptr;
        for(auto& Base:S.PlayerArray){
            auto* C=Cast<AArenaPlayer>(Base.Get());
            if(!C || C->IsABot() || C->IsOnlyASpectator() || C->Team<0 || C->Team>1) continue;
            auto* P=Cast<ASaltRunner>(C->GetPawn());
            if(!IsValid(P) || P->Scorecard()!=C || (Mode && !Mode->Players.Contains(P))) continue;
            (C->Team==0?A:B)=P;
        }
        if(Role==3){
            if(Me && Me->Scorecard() && Me->Health>0 && Me->Kit) return Fail(TEXT("unrelated claimant admitted"));
            return;
        }
        if(Active && (Step<=Save || Step==Restore || Step==Retry) && (InputAge+=Dt)>8.f){
            UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN timeout role=%d attackAck=%d guardAck=%d owner=%d reply=%s"),
                Role,A?int32(A->bProofAck):-1,B?int32(B->bProofAck):-1,Me?Me->Kit:-1,Me?*Me->ShopNotice:TEXT("-"));
            return Fail(TEXT("input or replication timeout"));
        }
        if(!Mode && (!Me || !Me->Scorecard() || (Me!=A && Me!=B))) return;
        const bool Pair=A && B && S.PlayerArray.Num()==2 &&
            A->Scorecard()->GetPlayerId()!=B->Scorecard()->GetPlayerId();
        if(S.bLobbyOpen){
            if((Step!=Buy && Step!=Fresh) || S.ReconnectUntil!=0 || S.Flow.Serial || S.Elapsed!=0)
                return Fail(TEXT("unexpected lobby"));
            if(Mode && !First && !FreshRoom && A && !B && S.PlayerArray.Num()==1){
                First=true;
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN first connected"));
            }
            if(FreshRoom && Role!=4 && !Released && S.PlayerArray.Num()==1 && (A || B)){
                auto* P=A?A:B;
                if(!Clean(P) || P->Scorecard()->bLobbyReady) return Fail(TEXT("stale survivor"));
                if(!S.Notice.StartsWith(TEXT("Ready players 0 / 1"))) return;
                Released=true;
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN clean survivor role=%d"),Role);
            }
            if(!Pair || (Me && (!Me->bFrontFocus || Me->FrontPage!=4))) return;
            if(!Clean(A) || !Clean(B)) return Fail(TEXT("stale lobby"));
            const int32 Votes=int32(A->Scorecard()->bLobbyReady)+int32(B->Scorecard()->bLobbyReady);
            if(Votes==2 || !S.Notice.StartsWith(FString::Printf(TEXT("Ready players %d / 2"),Votes))) return;
            const int32 Number=FreshRoom?2:1;
            if(Observed!=Votes){
                if(Votes!=Observed+1) return Fail(TEXT("stale vote"));
                Observed=Votes;
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN room=%d votes=%d role=%d"),Number,Votes,Role);
            }
            const int32 Voter=FreshRoom?(Votes?4:2):(Votes?2:1);
            if(Me && Role==Voter && !Voted && !Me->Scorecard()->bLobbyReady &&
               FPaths::FileExists(Sync/FString::Printf(TEXT("room%d-%d.ok"),Number,Votes))){
                Me->FrontAction(0,1);
                Voted=true;
            }
            return;
        }
        if(!S.Flow.Serial || S.Warmup>0) return;
        if(Observed!=1 || (Me && !Voted)) return Fail(TEXT("missing fresh votes"));
        if(Step==Fresh){
            if(S.Flow.Phase=="Lobby") return;
            if(S.Flow.Phase!="Buy" || !Pair || !Clean(A) || !Clean(B) || S.ReconnectUntil!=0)
                return Fail(TEXT("dirty new Buy"));
            UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN passed role=%d fresh Buy"),Role);
            Step=Done;
            return;
        }
        if(Step==Leave || Step==Expiry || Step==Depart){
            if(Mode && Step!=Expiry && !Active){
                S.Notice=Names[Step]; S.ForceNetUpdate(); Active=true;
            }
            if(Role==1 && S.Notice==Names[Step]){
                const bool Return=Step==Depart;
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN leaving return=%d"),int32(Return));
                ToSetup(Me,Sync,Port,Return);
                Step=Return?Restore:Done;
                Active=false;
                return;
            }
            if(Step==Depart && Role==2){Step=Restore;return;}
            if(S.Flow.Phase!="Live" || S.Flow.Serial!=Serial) return Fail(TEXT("round changed on departure"));
            if(Step==Expiry){
                Remaining=Until-S.GetServerWorldTimeSeconds();
                if(Mode && Remaining>.25 && (S.ReconnectUntil!=Until || !B || !Inventory(B,false,false,Save)))
                    return Fail(TEXT("seat lost or extended"));
                return;
            }
            if(!B || A || S.PlayerArray.Num()!=1 || S.ReconnectUntil<=0) return;
            Remaining=S.ReconnectUntil-S.GetServerWorldTimeSeconds();
            if(!Inventory(B,false,false,Save) || B->Scorecard()->GetPlayerId()!=GuardId ||
               (Mode && (Remaining<24. || Remaining>25.1))) return Fail(TEXT("wrong reservation"));
            Until=S.ReconnectUntil;
            if(Mode){
                FString Reason;
                Mode->PreLogin(FString(TEXT("?SpectatorOnly=1?"))+ArenaCatalog::Login(),TEXT("127.0.0.1"),FUniqueNetIdRepl(),Reason);
                if(Reason!=TEXT("Salt Run requires a player seat.") || Mode->Players.Num()!=1 || S.ReconnectUntil!=Until)
                    return Fail(TEXT("spectator reservation"));
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN spectator refused during reservation"));
            }
            Gap=true;
            UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN gap role=%d return=%d seconds=%.2f"),Role,int32(Step==Depart),Remaining);
            Step=Step==Depart?Restore:Expiry;
            Active=false;
            return;
        }
        if(!Pair || S.ReconnectUntil!=0) return;
        const int32 Id=A->Scorecard()->GetPlayerId(),Other=B->Scorecard()->GetPlayerId();
        if(Step==Buy){OldId=Id; GuardId=Other;}
        if((Role==1 && Me!=A) || (Role==2 && Me!=B) || Other!=GuardId) return Fail(TEXT("changed team or survivor"));
        if(Step==Restore){
            if(Id==OldId || (Role==1 && !Gap)) return;
            NewId=Id;
        }else if(Id!=(Step==Retry?NewId:OldId)) return Fail(TEXT("unexpected identity"));
        if(Step==Buy && S.Flow.Phase=="Lobby") return;
        if(Step==Spend && S.Flow.Phase=="Buy") return;
        if(S.Flow.Phase!=(Step<Spend?FName("Buy"):FName("Live"))) return Fail(TEXT("wrong phase"));
        if(Step==Spend) Serial=S.Flow.Serial;
        if(Step>=Save && S.Flow.Serial!=Serial) return Fail(TEXT("new phase after reconnect"));
        if(Mode && !Active){
            if(Step==Save){
                // Deliberately non-default health, armor and pose. Kit, wallet
                // and utility always come from ordinary input in the live room.
                A->Health=72;
                if(A->AbsorbArmor(7)) return Fail(TEXT("armor setup"));
                A->GetCharacterMovement()->StopMovementImmediately();
                A->SetActorLocation(Away,false,nullptr,ETeleportType::TeleportPhysics);
                // Reclaim the spent kit via the authoritative transfer path.
                A->ServerTransfer(0,S.Flow.Serial);
                if(S.Drops.Num()!=1 || A->Kit!=0) return Fail(TEXT("drop setup"));
                A->ServerTransfer(S.Drops[0].Id,S.Flow.Serial);
                if(S.Drops.Num()!=0 || A->Kit!=8 || !A->bCarriedKit) return Fail(TEXT("take setup"));
                A->ForceNetUpdate();
            }
            if(Step==Restore){
                const double Paused=S.Flow.Deadline-Deadline;
                if(Paused<1. || FMath::Abs(Paused-(S.GetServerWorldTimeSeconds()-(Until-25.)))>.5)
                    return Fail(TEXT("phase clock did not resume"));
                UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN resumed seconds=%.3f"),Paused);
            }
            if(Step==Retry && W->GetTimeSeconds()<A->LastAccepted+.05f) return;
            A->bProofAck=B->bProofAck=false;
            S.Notice=Names[Step]; S.ForceNetUpdate(); Active=true;
            return;
        }
        if(S.Notice!=Names[Step]) return;
        if(Step==Save) Deadline=S.Flow.Deadline;
        if(Step==Restore && S.Flow.Deadline<Deadline+1.) return;
        if(Me && !Active){
            if(!PC->PlayerInput || PC->AcknowledgedPawn!=Me || !Me->IsLocallyControlled() ||
               Me->bFrontFocus || Me->bMenu || ((Step==Spend || Step==Retry) && Me->NextPulse>0)) return;
            if(Step==Buy) Held=Me==A?EKeys::Zero:EKeys::Five;
            if(Step==Armor) Held=EKeys::Four;
            if(Me==A && (Step==Spend || Step==Retry)) Held=EKeys::RightMouseButton;
            if(Held.IsValid()) Key(Held,true);
            Active=true;
            return;
        }
        if(Mode && (!A->bProofAck || !B->bProofAck)) return;
        if(!Inventory(A,true,Me==B,Step) || !Inventory(B,false,Me==A,Step)){
            if(Mode) return Fail(TEXT("authority inventory"));
            return;
        }
        if(Me==A && ((Step==Spend && A->ShopNotice!="Returned to spawn") ||
                     (Step==Retry && A->ShopNotice!="Utility spent until next round"))) return;
        if(Mode && Step>=Spend && (!A->bPlayedRound || !B->bPlayedRound)) return Fail(TEXT("not a participant"));
        if(Me) Me->ServerProofAck();
        UE_LOG(LogTemp,Display,TEXT("SALT_REJOIN step=%s role=%d attacker=%d guard=%d hp=%d kit=%d armor=%d wallet=%d spent=%d"),
            Names[Step],Role,Id,Other,A->Health,A->Kit,A->Armor,A->Credits,int32(A->bUtilitySpent));
        ++Step;
        Active=false;
        InputAge=0;
        if(Step==Leave) Gap=false;
    }
};

void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt)
{
    if(State.GetNetMode()!=(Mode?NM_DedicatedServer:NM_Client)) return;
    static FRun Run;
    Run.Tick(Mode,State,Dt);
}
}
#endif
