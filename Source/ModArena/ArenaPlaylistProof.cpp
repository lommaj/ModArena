#include "ArenaMode.h"

#if WITH_EDITOR
#include "Conversion/SaltRun.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

// A single editor process spans five travel steps. Drive the actual lobby and
// results key handlers. No game state, score or bot input is written here.
namespace ArenaPlaylistProof
{
enum class EStage { Boot, Select, Travel, Play, Results, Return, Clear, Done };

struct FJourney
{
    EStage Stage=EStage::Boot;
    FString Label,Map,Playlist,ClassName;
    int32 Mode=INDEX_NONE,MapIndex=INDEX_NONE,GoalChoice=0,Round=0,Cursor=0;
    float Age=0,Delay=0,Limit=0;
    TArray<FKey> Keys;
    FKey Held;
    bool SawRoster=false;
    TWeakObjectPtr<AArenaState> LastWorld;

    bool Plan()
    {
        FString Name;
        if(!FParse::Value(FCommandLine::Get(),TEXT("PlaylistCase="),Label) ||
           !Label.Split(TEXT("-"),&Name,&Map)) return false;
        const TArray<FString> Modes={TEXT("DM"),TEXT("TDM"),TEXT("CTF"),TEXT("INSTAGIB"),TEXT("FREEZE"),
            TEXT("INSTAFREEZE"),TEXT("SALTRUN"),TEXT("SURGE"),TEXT("RELAY"),TEXT("CIRCUIT")};
        const TArray<FString> PlaylistMaps={TEXT("PumpHouse"),TEXT("Spillway"),TEXT("Foundry"),TEXT("2Fort"),TEXT("Well"),TEXT("SpaceCTF")};
        Mode=Modes.IndexOfByKey(Name);
        if(Mode==INDEX_NONE) return false;
        Playlist=Mode==8?FString(TEXT("CTF")):Mode==7 || Mode==9?FString(TEXT("DM")):Name;
        ClassName=Mode==6?TEXT("SaltRunMode"):Mode==7?TEXT("SurgeMode"):Mode==8?TEXT("RelayMode"):
            Mode==9?TEXT("CircuitMode"):TEXT("ArenaMode");
        const bool Fortress=Playlist=="CTF", Fixed=Mode==6 || Mode==7;
        if(Fixed && Map!=(Mode==6?TEXT("Saltworks"):TEXT("Conduit"))) return false;
        MapIndex=Fixed?0:PlaylistMaps.IndexOfByKey(Map);
        if(MapIndex==INDEX_NONE || Fortress!=(MapIndex>=3) || (MapIndex==4 && Mode!=8) || (MapIndex==5 && Mode!=2)) return false;
        // A contested Relay return can take several minutes.
        // This watchdog only bounds the harness. The match still needs a real win.
        Limit=Mode==8?610.f:Mode==6?320.f:Mode==4 || Mode==5?180.f:Fortress?135.f:75.f;
        auto Repeat=[this](FKey Key,int32 Count){for(int32 I=0;I<Count;++I) Keys.Add(Key);};
        if(Mode>=3){
            Keys.Add(EKeys::M);
            Repeat(EKeys::Right,Mode-3);
            Keys.Add(EKeys::Down);
            Keys.Add(EKeys::Enter);
        }else if(Mode>0){
            Keys.Add(EKeys::Down);
            Repeat(EKeys::Right,Mode);
            Keys.Add(EKeys::Up);
        }
        if(!Fixed){
            Repeat(EKeys::Down,2);
            Repeat(EKeys::Right,Fortress?(MapIndex==3?0:1):MapIndex); // 2Fort is first; Well follows in Squad Fortress, Space CTF in CTF
            Repeat(EKeys::Up,2);
        }
        if(Mode!=4 && Mode!=5 && Mode!=6){
            GoalChoice=1;
            const int32 Row=Mode<3?4:Fixed?2:3;
            Repeat(EKeys::Down,Row);
            Keys.Add(EKeys::Right);
            Repeat(EKeys::Up,Row);
        }
        return true;
    }

    bool Selected(const AArenaRunner& P) const
    {
        return P.bFrontFocus && P.FrontPage==0 && P.FrontRow==0 && P.ChoiceMode==Mode &&
            P.ChoiceMap==(MapIndex==3?12:MapIndex==4?13:MapIndex==5?8:MapIndex) && P.GoalChoice==GoalChoice && P.ChoiceBits==0 && P.ChoiceRules==0;
    }

    bool Fresh(const AArenaRunner& P,const AArenaState& S) const
    {
        if(!S.bFromLobby || S.FreeRun || S.bLobbyOpen || S.Warmup<=0 || S.Elapsed!=0 || S.Overtime ||
           S.Winner!=-1 || S.Flow.Serial || S.RoundNumber!=1 || S.TeamScores!=FIntPoint::ZeroValue ||
           S.PaneBroken || !S.PickupAvailable || P.Frozen || P.Health!=100 || P.bResultsFocus ||
           P.Scorecard()->Frags || P.Scorecard()->Deaths || S.PlayerArray.Num()!=1) return false;
        if(S.Playlist!=Playlist || S.Layout!=Map || S.Rules.Goal!=(Mode==6?2:S.FreezeGame()?3:1) ||
           S.Rules.Title!=(Mode==7?TEXT("SURGE"):TEXT("FOUNDRY")) || S.Rules.Switches!=(Mode==7?2:0)) return false;
        if(S.Flags.Num()!=(Playlist=="CTF"?2:0)) return false;
        for(const FArenaFlag& Flag:S.Flags) if(!Flag.Home()) return false;
        if((S.TeamGame() || Mode==0)!=S.BotCards.IsEmpty()) return false;
        for(const FIntPoint& Card:S.BotCards) if(Card!=FIntPoint::ZeroValue) return false;
        if(Mode==6){
            const auto* Salt=Cast<ASaltRunState>(&S);
            const auto* Hero=Cast<ASaltRunner>(&P);
            if(!Salt || !Hero || Salt->Round!=1 || Salt->Attacking!=0 || Salt->Progress || Salt->Site!=-1 ||
               Hero->Kit!=0 || Hero->Credits!=SaltShop::StartingCash) return false;
        }
        return true;
    }

    void Tick(AArenaState& S,float Dt)
    {
        if(Stage==EStage::Done) return;
        auto* PC=S.GetWorld()->GetFirstPlayerController();
        auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        auto Fail=[&](const TCHAR* Reason){
            UE_LOG(LogTemp,Error,TEXT("PLAYLIST failed case=%s step=%d round=%d reason=%s age=%.2f key=%d page=%d row=%d choice=%d map=%d goal=%d match=%s:%s clock=%.2f"),
                *Label,int32(Stage),Round,Reason,Age,Cursor,P?P->FrontPage:-1,P?P->FrontRow:-1,P?P->ChoiceMode:-1,
                P?P->ChoiceMap:-1,P?P->GoalChoice:-1,*S.Playlist,*S.Layout,S.Elapsed);
            Stage=EStage::Done;
            FPlatformMisc::RequestExit(false);
        };
        Age+=Dt;
        if(Age>(Stage==EStage::Play?Limit:12.f)) return Fail(TEXT("timeout"));
        if(!P || !P->Scorecard() || P->bFrontTravel) return;
        auto Input=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid()){Input(Held,false); Held=FKey();}
        if((Delay-=Dt)>0) return;
        auto Press=[&](FKey K){Input(K,true);Held=K;Delay=.12f;};
        auto Go=[this](EStage Next){Stage=Next;Age=0;};
        switch(Stage){
        case EStage::Boot:
            if(!P->bFrontFocus || Age<.5f) return;
            if(!S.bLobbyOpen || P->FrontPage || P->FrontRow || S.Elapsed || !Plan()) return Fail(TEXT("setup or invalid case"));
            Go(EStage::Select); break;
        case EStage::Select:
            if(Keys.IsValidIndex(Cursor)){Press(Keys[Cursor++]);return;}
            if(!Selected(*P) || S.Elapsed || !S.Opponents.IsEmpty()) return Fail(TEXT("selection"));
            UE_LOG(LogTemp,Display,TEXT("PLAYLIST selected case=%s inputs=%d"),*Label,Cursor);
            LastWorld=&S; Press(EKeys::Enter); Go(EStage::Travel); break;
        case EStage::Travel:
            if(LastWorld.Get()==&S) return;
            if(!Fresh(*P,S) || !S.GetWorld()->GetAuthGameMode() ||
                S.GetWorld()->GetAuthGameMode()->GetClass()->GetName()!=ClassName) return Fail(TEXT("fresh state"));
            ++Round;
            SawRoster=false;
            UE_LOG(LogTemp,Display,TEXT("PLAYLIST reset case=%s round=%d warmup=%.2f"),*Label,Round,S.Warmup);
            Go(EStage::Play); break;
        case EStage::Play:
            if(S.Warmup>0) return;
            if(!SawRoster && S.Elapsed>.05f){
                if(S.TeamGame()){
                    int32 Teams[2]={0,0};
                    for(const auto& Base:S.PlayerArray){
                        const auto* Card=Cast<AArenaPlayer>(Base.Get());
                        if(!Card || Card->Team<0 || Card->Team>1) return Fail(TEXT("invalid team"));
                        ++Teams[Card->Team];
                    }
                    if(Teams[0]!=2 || Teams[1]!=2) return Fail(TEXT("unbalanced"));
                }else if(Mode==0){
                    if(!S.BotCards.IsEmpty() || !S.Snapshot.IsEmpty() || S.PlayerArray.Num()!=5)
                        return Fail(TEXT("missing DM runners"));
                    TSet<int32> Seen;
                    for(const auto& Base:S.PlayerArray){
                        auto* Card=Cast<AArenaPlayer>(Base.Get());
                        if(!Card || Card->Team!=-1 || Card->IsOnlyASpectator() || !Cast<AArenaRunner>(Card->GetPawn()) ||
                           Card->IsABot()!=(Card!=P->Scorecard()) || Seen.Contains(Card->GetPlayerId()) ||
                           (Card->IsABot() && (Card->GetPlayerId()<10001 || Card->GetPlayerId()>10004)))
                            return Fail(TEXT("invalid DM roster"));
                        Seen.Add(Card->GetPlayerId());
                    }
                }else if(S.BotCards.Num()!=S.Opponents.Num() || S.BotCards.IsEmpty()) return Fail(TEXT("missing opponents"));
                SawRoster=true;
            }
            if(S.Winner<0) return;
            if(!SawRoster || S.Elapsed<=0 || S.Winner==P->Scorecard()->GetPlayerId()) return Fail(TEXT("unexpected winner"));
            if(S.TeamGame() && (S.Winner>1 || S.TeamScores[S.Winner]<S.Rules.Goal)) return Fail(TEXT("invalid score"));
            Go(EStage::Results); break;
        case EStage::Results:
            if(!P->bResultsFocus || (Mode==6 && S.Flow.Phase!="Results") || Age<.35f) return;
            if(S.Winner<0 || P->ResultsRow!=0) return Fail(TEXT("results"));
            UE_LOG(LogTemp,Display,TEXT("PLAYLIST result case=%s round=%d winner=%d seconds=%.3f"),*Label,Round,S.Winner,S.Elapsed);
            LastWorld=&S;
            Press(Round==1?EKeys::Enter:EKeys::Escape);
            Go(Round==1?EStage::Travel:EStage::Return); break;
        case EStage::Return:
            if(LastWorld.Get()==&S || !P->bFrontFocus) return;
            if(!Selected(*P) || !S.bLobbyOpen || S.Elapsed || P->bResultsFocus || S.Winner!=-1 ||
               S.Flow.Serial || S.TeamScores!=FIntPoint::ZeroValue || !S.Flags.IsEmpty() ||
               !S.BotCards.IsEmpty() || !S.Opponents.IsEmpty() || S.PlayerArray.Num()!=1 ||
               P->Scorecard()->Frags || P->Scorecard()->Deaths) return Fail(TEXT("lobby return"));
            // Select Restore base game on the Mods page and check the pending options.
            Keys={EKeys::M,EKeys::Down,EKeys::Down,EKeys::Enter}; Cursor=0;
            Go(EStage::Clear); break;
        case EStage::Clear:
            if(Keys.IsValidIndex(Cursor)){Press(Keys[Cursor++]);return;}
            if(P->FrontPage || P->ChoiceMode || P->ChoiceRules || P->ChoiceBits || P->GoalChoice ||
               P->ChoiceMap>=3 || S.Playlist!="DM" || S.Rules.Title!="FOUNDRY") return Fail(TEXT("base restore"));
            UE_LOG(LogTemp,Display,TEXT("PLAYLIST complete case=%s rounds=%d"),*Label,Round);
            Go(EStage::Done);
            FPlatformMisc::RequestExit(false); break;
        default: break;
        }
    }
};

void Check(AArenaState& S,float Dt)
{
    static FJourney Journey;
    Journey.Tick(S,Dt);
}
}
#endif
