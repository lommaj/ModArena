#include "ArenaMode.h"
#if WITH_EDITOR
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

// One observer per process, surviving real non-seamless server travel.
// TestDedicatedReplay opens a barrier only when all three logs agree.
// No test writes a vote, score, timer, winner or travel URL.
namespace ArenaDedicatedReplay
{
enum class EStage { Waiting, Countdown, Playing, Travel, Done };

struct FObserver
{
    TWeakObjectPtr<AArenaState> World;
    FString Sync;
    EStage Stage=EStage::Waiting;
    int32 Role=-1,Room=0,Observed=-1;
    float Age=0,Hold=0;
    bool Voted=false,Live=false,Scored=false;

    bool Released(const TCHAR* Event) const
    {
        return FPaths::FileExists(Sync/FString::Printf(TEXT("%s-%d.ok"),Event,Room));
    }

    void Tick(float Dt,AArenaState& S,AArenaMode* Server,AArenaRunner* Me)
    {
        if(Stage==EStage::Done) return;
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("REPLAY failed room=%d role=%d stage=%d age=%.2f open=%d players=%d notice=%s reason=%s"),
                Room,Role,int32(Stage),Age,S.bLobbyOpen,S.PlayerArray.Num(),*S.Notice,Why);
            Stage=EStage::Done;
            FPlatformMisc::RequestExit(false);
        };
        if(World.Get()!=&S){
            if(!Room){
                if(!FParse::Value(FCommandLine::Get(),TEXT("ReplayRole="),Role) || Role<0 || Role>2 ||
                   (Role==0)!=(Server!=nullptr) || !FParse::Value(FCommandLine::Get(),TEXT("ReplaySync="),Sync) ||
                   !FPaths::DirectoryExists(Sync)) return Fail(TEXT("missing observer settings"));
            }else if(Room!=1 || Stage!=EStage::Travel || (Server && Hold<14.8f)){
                return Fail(TEXT("unexpected or premature travel"));
            }
            ++Room; World=&S; Stage=EStage::Waiting; Observed=-1;
            Voted=Live=Scored=false; Age=Hold=0;
        }
        if((Age+=Dt)>60.f) return Fail(TEXT("phase timeout"));
        if(Stage==EStage::Travel){
            if(Server) Hold+=Dt;
            return;
        }
        if(Room==2 && Live && Released(TEXT("live"))){
            // Give the clients time to finish before the server closes.
            if(Server && (Hold+=Dt)<1.f) return;
            UE_LOG(LogTemp,Display,TEXT("REPLAY passed role=%d rooms=2 starts=2 results=1"),Role);
            Stage=EStage::Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(!S.bFromLobby || !S.bHumansOnly || S.FreeRun || S.BotSlots || S.Layout!="Spillway" ||
           S.Playlist!="DM" || S.Rules.Title!="FOUNDRY" || S.Rules.Goal!=1 || S.Rules.Switches!=2 ||
           S.TimeLimit!=300 || !S.BotCards.IsEmpty() || !S.RemoteBots.IsEmpty() || !S.Opponents.IsEmpty())
            return Fail(TEXT("options changed or bots present"));

        AArenaPlayer* Cards[2]={};
        for(const auto& Base:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->IsABot() || Card->bRoomHost || Card->IsOnlyASpectator()) return Fail(TEXT("unexpected participant"));
            if(Card->GetPlayerName()=="Cobalt") Cards[0]=Card;
            if(Card->GetPlayerName()=="Juniper") Cards[1]=Card;
        }
        if(S.PlayerArray.Num()!=2 || !Cards[0] || !Cards[1] || Cards[0]->GetPlayerId()==Cards[1]->GetPlayerId() ||
           (Me && Me->Scorecard()!=Cards[Role-1])){
            if(Observed>=0 || !S.bLobbyOpen) return Fail(TEXT("lost roster"));
            return;
        }
        const int32 Ready=int32(Cards[0]->bLobbyReady)+int32(Cards[1]->bLobbyReady);
        const bool Clean=!Cards[0]->Frags && !Cards[0]->Deaths && !Cards[1]->Frags && !Cards[1]->Deaths &&
            S.TeamScores==FIntPoint::ZeroValue && !S.Overtime && (!Me || (Me->Health==100 && !Me->bResultsFocus));
        if(Stage==EStage::Waiting){
            if(!Clean || S.Elapsed!=0 || S.Winner>=0 || S.Flow.Serial) return Fail(TEXT("dirty room"));
            if(!S.bLobbyOpen){
                if(Observed!=1 || !Released(TEXT("one")) || (Me && !Voted) ||
                   (Server && Ready!=2) || S.Warmup<2.f || S.Warmup>3.01f) return Fail(TEXT("early start"));
                UE_LOG(LogTemp,Display,TEXT("REPLAY countdown room=%d role=%d seconds=%.2f"),Room,Role,S.Warmup);
                Age=Hold=0; Stage=EStage::Countdown;
                return;
            }
            if(S.Warmup!=3.f || Ready<Observed || Ready>Observed+1) return Fail(TEXT("vote sequence"));
            if(Me && (!Me->bFrontFocus || Me->FrontPage!=4)) return;
            if(Ready==2) return; // Wait for the replicated phase to catch up.
            if(!S.Notice.StartsWith(FString::Printf(TEXT("Ready players %d / 2"),Ready))) return;
            // Reverse the voting order in the rematch. Hold each incomplete
            // count for longer than the entire three-second countdown.
            if(Ready==1 && !Cards[Room-1]->bLobbyReady) return Fail(TEXT("wrong first voter"));
            const TCHAR* Gate=Ready?TEXT("one"):TEXT("zero");
            if(Observed!=Ready){
                if((Hold+=Dt)<3.25f) return;
                Hold=0; Observed=Ready;
                UE_LOG(LogTemp,Display,TEXT("REPLAY %s room=%d role=%d ids=%d,%d clean"),Gate,Room,Role,
                    Cards[0]->GetPlayerId(),Cards[1]->GetPlayerId());
            }
            if(Me && !Voted && Role==(Ready?3-Room:Room) && Released(Gate)){
                Me->FrontAction(0,1);
                Voted=true;
                UE_LOG(LogTemp,Display,TEXT("REPLAY vote room=%d role=%d prior=%d"),Room,Role,Ready);
            }
            return;
        }
        if(S.bLobbyOpen) return Fail(TEXT("unexpected lobby return"));
        if(Stage==EStage::Countdown){
            if(!Clean || S.Winner>=0) return Fail(TEXT("dirty countdown"));
            if(S.Warmup>0 || S.Elapsed<.25f) return;
            if(Age<2.f || Ready!=2 || (Me && Me->bFrontFocus)) return Fail(TEXT("skipped countdown or lost votes"));
            UE_LOG(LogTemp,Display,TEXT("REPLAY live room=%d role=%d ready=2 map=%s goal=%d clean"),
                Room,Role,*S.Layout,S.Rules.Goal);
            Live=true; Stage=EStage::Playing; Age=Hold=0;
            return;
        }
        if(Room==2){
            if(!Clean || S.Winner>=0) return Fail(TEXT("stale scores in rematch"));
            return;
        }
        if(Server && !Scored && S.Elapsed>1.6f && Released(TEXT("live"))){
            auto* Source=Cast<AArenaRunner>(Cards[0]->GetPawn());
            auto* Victim=Cast<AArenaRunner>(Cards[1]->GetPawn());
            if(!Source || !Victim || Victim->Grace>0 || Victim->Health!=100) return Fail(TEXT("invalid fixture"));
            Server->HurtPlayer(Victim,100,Source);
            Scored=true;
        }
        if(S.Winner<0 || (Me && !Me->bResultsFocus)) return;
        if(S.Winner!=Cards[0]->GetPlayerId() || (Server && !Scored)) return Fail(TEXT("incorrect winner"));
        if(Cards[0]->Frags!=1 || Cards[0]->Deaths || Cards[1]->Frags || Cards[1]->Deaths!=1) return;
        UE_LOG(LogTemp,Display,TEXT("REPLAY result room=1 role=%d winner=%d victim=%d frags=1,0 deaths=0,1"),
            Role,S.Winner,Cards[1]->GetPlayerId());
        Stage=EStage::Travel; Age=Hold=0;
    }
};
}

namespace ArenaLateClock
{
// Clients boot to separate setup screens, then travel only when the external
// observer confirms the expected phase. The game clock never waits for IO.
struct FProof
{
    FString Sync;
    TWeakObjectPtr<AArenaState> Staging;
    int32 Role=-1,Serial=0;
    bool Sent=false,Joined=false,Live=false,Over=false,Ready=false,Scored=false,Result=false,Done=false;
    float Age=0,Hold=0;

    void Tick(float Dt,AArenaState& S,AArenaMode* Server,AArenaRunner* Me)
    {
        if(Done) return;
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("LATECLOCK failed role=%d elapsed=%.3f players=%d reason=%s"),Role,S.Elapsed,S.PlayerArray.Num(),Why);
            Done=true; FPlatformMisc::RequestExit(false);
        };
        if(Role<0){
            if(!FParse::Value(FCommandLine::Get(),TEXT("ReplayRole="),Role) || Role<0 || Role>3 ||
               (Role==0)!=(Server!=nullptr) || !FParse::Value(FCommandLine::Get(),TEXT("ReplaySync="),Sync) ||
               !FPaths::DirectoryExists(Sync)) return Fail(TEXT("configuration"));
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK waiting role=%d"),Role);
        }
        if((Age+=Dt)>120) return Fail(TEXT("timeout"));
        // PendingNetDriver can switch the old setup world to NM_Client
        // before the server has welcomed us or replicated its own state.
        if(Me && !Sent && Me->GetNetMode()==NM_Standalone) Staging=&S;
        if(Me && Staging.Get()==&S){
            if(!Sent && S.bLobbyOpen && Me->bFrontFocus && FPaths::FileExists(Sync/FString::Printf(TEXT("join%d.ok"),Role))){
                auto* PC=Cast<APlayerController>(Me->GetController());
                if(!PC) return Fail(TEXT("controller"));
                Sent=true;
                PC->ClientTravel(TEXT("127.0.0.1:17908"),TRAVEL_Absolute);
            }
            return;
        }
        if(Result && FPaths::FileExists(Sync/TEXT("finish.ok"))){
            if(Server && (Hold+=Dt)<1.f) return;
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK passed role=%d"),Role);
            Done=true; FPlatformMisc::RequestExit(false);
            return;
        }
        if(!S.bHumansOnly || !S.bFromLobby || S.bLobbyOpen || S.FreeRun || S.Layout!="PumpHouse" ||
           S.Playlist!="DM" || S.TimeLimit!=8 || S.Rules.Goal!=5 || !S.BotCards.IsEmpty() || !S.Opponents.IsEmpty() ||
           S.SecondsLeft()!=FMath::Max(0,8-FMath::FloorToInt(S.Elapsed))) return Fail(TEXT("settings or clock"));
        if(!Joined){
            if((Role<=1 && (S.Warmup<=0 || S.Elapsed!=0)) ||
               (Role==2 && (S.Warmup>0 || S.Elapsed<=0 || S.Elapsed>=8)) ||
               (Role==3 && !S.Overtime)) return Fail(TEXT("join phase"));
            Joined=true;
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK joined role=%d warmup=%.3f elapsed=%.3f left=%d goal=5 limit=8"),
                Role,S.Warmup,S.Elapsed,S.SecondsLeft());
        }
        if(!Live && S.Elapsed>.25f && !S.Overtime){
            Live=true;
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK live role=%d left=%d"),Role,S.SecondsLeft());
        }
        if(!S.Overtime){
            if(S.Winner>=0 || S.Elapsed>=8 || Over) return Fail(TEXT("missed tied deadline"));
            return;
        }
        if(S.SecondsLeft()!=0 || S.Elapsed<8 || (Role<3 && !Live)) return Fail(TEXT("overtime boundary"));
        const FArenaAnnouncement* OT=nullptr;
        const FArenaAnnouncement* Frag=nullptr;
        for(const auto& Event:S.Announcements){
            if(Event.Kind=="round.overtime"){
                if(OT || (Serial && Serial!=Event.Serial)) return Fail(TEXT("duplicate overtime"));
                OT=&Event;
            }
            if(Event.Kind=="frag"){
                if(Frag) return Fail(TEXT("duplicate frag"));
                Frag=&Event;
            }
        }
        if(!Over){
            if(!OT) return;
            if(OT->At<8.f || OT->At>8.5f || OT->Serial<=0 || OT->Opacity(S.Elapsed)<=0) return Fail(TEXT("overtime announcement"));
            Over=true; Serial=OT->Serial;
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK overtime role=%d serial=%d at=%.3f"),Role,Serial,OT->At);
        }
        if(S.PlayerArray.Num()!=3) return;
        AArenaPlayer* Cards[3]={};
        const TCHAR* Names[]={TEXT("Cobalt"),TEXT("Juniper"),TEXT("Amber")};
        for(const auto& Base:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) return Fail(TEXT("unexpected participant"));
            for(int I=0;I<3;++I) if(Card->GetPlayerName()==Names[I]) Cards[I]=Card;
        }
        if(!Cards[0] || !Cards[1] || !Cards[2] || (Me && Me->Scorecard()!=Cards[Role-1])) return;
        const int32 A=Cards[0]->GetPlayerId(),B=Cards[1]->GetPlayerId(),C=Cards[2]->GetPlayerId();
        if(A==B || A==C || B==C || FMath::Min3(A,B,C)<0) return;
        if(!Ready){
            for(const auto* Card:Cards) if(Card->Frags || Card->Deaths) return Fail(TEXT("unclean scoreboard"));
            if(S.Winner>=0 || Frag) return Fail(TEXT("premature result"));
            Ready=true;
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK ready role=%d ids=%d,%d,%d scores=0,0,0 serial=%d"),Role,A,B,C,Serial);
        }
        if(Server && !Scored && FPaths::FileExists(Sync/TEXT("score.ok"))){
            auto* Player=Cast<AArenaRunner>(Cards[2]->GetPawn());
            if(!Player) return;
            Scored=true; Server->Award(Player);
            if(S.Winner!=C) return Fail(TEXT("winner not immediate"));
            return; // Award may reallocate the announcements array.
        }
        if(S.Winner<0 || !Frag || (Me && !Me->bResultsFocus) || Cards[2]->Frags!=1) return;
        if(S.Winner!=C || Cards[0]->Frags || Cards[1]->Frags || Cards[0]->Deaths || Cards[1]->Deaths ||
           Cards[2]->Deaths || Frag->PlayerId!=C || Frag->Serial<=Serial) return Fail(TEXT("incorrect final result"));
        if(!Result){
            Result=true;
            UE_LOG(LogTemp,Display,TEXT("LATECLOCK result role=%d winner=%d scores=0,0,1 serial=%d"),Role,C,Frag->Serial);
        }
    }
};
}

namespace ArenaFreezeGearProof { void Check(float Dt,AArenaState& State,AArenaMode* Mode,AArenaRunner* Me); }

void AArenaMode::CheckDedicatedReplay(float Dt)
{
    if(!Match || !Match->Ready || GetNetMode()!=NM_DedicatedServer) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("FreezeGearProof"))) return ArenaFreezeGearProof::Check(Dt,*Match,this,nullptr);
    if(FParse::Param(FCommandLine::Get(),TEXT("LateClock"))){
        static ArenaLateClock::FProof Late;
        Late.Tick(Dt,*Match,this,nullptr);
        return;
    }
    static ArenaDedicatedReplay::FObserver Observer;
    Observer.Tick(Dt,*Match,this,nullptr);
}

void AArenaRunner::CheckDedicatedReplay(float Dt,AArenaState* S)
{
    if(!S || !S->Ready || !Scorecard() || !IsLocallyControlled()) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("LateClock"))){
        static ArenaLateClock::FProof Late;
        Late.Tick(Dt,*S,nullptr,this);
        return;
    }
    if(GetNetMode()!=NM_Client) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("FreezeGearProof"))) return ArenaFreezeGearProof::Check(Dt,*S,nullptr,this);
    static ArenaDedicatedReplay::FObserver Observer;
    Observer.Tick(Dt,*S,nullptr,this);
}
#endif
