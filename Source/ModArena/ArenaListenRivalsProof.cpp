#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaGear.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Each test process has a single local controller. No roster, damage or
// movement overrides. The driver replaces one real guest during play.
void AArenaRunner::CheckListenRivals(float Dt,AArenaState* S)
{
    if(!IsLocallyControlled() || !S || !Scorecard()) return;
    static int32 SeatIndex=[](){int32 I=-1;FParse::Value(FCommandLine::Get(),TEXT("RivalSeat="),I);return I;}();
    static bool Voted=false,Joined=false,Lost=false,Replaced=false,Finished=false;
    static float Wait=0,Sample=0,Paired=0;
    static int32 InitialId=-1,Reports=0;
    if(Finished || SeatIndex<0 || SeatIndex>2 || GetNetMode()==NM_Standalone) return;
    const bool Host=GetNetMode()==NM_ListenServer;
    auto Fail=[&](const TCHAR* Msg){
        UE_LOG(LogTemp,Error,TEXT("HOSTRIVAL seat=%d error=%s roster=%d clock=%.2f goal=%d"),
            SeatIndex,Msg,S->PlayerArray.Num(),S->Elapsed,S->Rules.Goal);
        Finished=true;
        FPlatformMisc::RequestExit(false);
    };
    if((Wait+=Dt)>110 || Host!=(SeatIndex==0)) return Fail(TEXT("timeout or wrong process"));
    if(!S->bRunnerDeathmatch || !S->Ready || S->Playlist!="DM") return;
    if(S->Snapshot.Num() || S->RemoteBots.Num() || S->BotCards.Num()) return Fail(TEXT("duplicate rivals"));
    int32 Humans=0,Other=-1,Seen=0,Score[4]={},Slots[4]={},Healths[4]={},Deaths[4]={};
    bool GuestReady=false;
    for(const auto& Base:S->PlayerArray){
        auto* Card=Cast<AArenaPlayer>(Base.Get());
        if(!Card || Card->IsInactive() || Card->IsOnlyASpectator()) continue;
        const int32 Id=Card->GetPlayerId();
        if(!Card->IsABot()){
            ++Humans;
            if(!Card->bRoomHost){GuestReady=Card->bLobbyReady;Other=Id;}
            continue;
        }
        auto* R=Cast<AArenaRunner>(Card->GetPawn());
        if(!IsValid(R) || Id<0) return;
        auto* Gear=R->FindComponentByClass<UArenaGear>();
        if(!Gear) return;
        const int32 I=Id-10001;
        if(I<0 || I>=4 || (Seen&(1<<I)) || Card->Team!=-1 || Card->bRoomHost || Card->bLobbyReady)
            return Fail(TEXT("rival identity or authority"));
        Seen|=1<<I;
        Score[I]=Card->Frags;
        Deaths[I]=Card->Deaths;
        Healths[I]=R->Health;
        Slots[I]=Gear->ConfirmedSlot();
        if(!S->Rules.AllowsSlot(Slots[I])) return Fail(TEXT("out-of-catalog slot"));
    }
    if(S->bLobbyOpen){
        if(SeatIndex==2 || Seen) return Fail(TEXT("unexpected room or early rival"));
        if(Voted || !bFrontFocus || Humans!=2 || (Host && !GuestReady)) return;
        FrontAction(0,1);
        Voted=true;
        UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL vote seat=%d"),SeatIndex);
        return;
    }
    if(S->Winner>=0) return Fail(TEXT("match ended before replacement"));
    if(S->Warmup>0 || S->Elapsed<.2f || Seen!=15) return;
    if(S->BotSlots!=4 || S->Rules.CatalogMask!=7) return Fail(TEXT("room settings"));
    if(Host && Replaced && Humans==1){
        if(Reports<20) return Fail(TEXT("replacement vanished too early"));
        Finished=true;
        UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL pass seat=0 samples=%d"),Reports);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(Host && Joined && Humans==1){
        if(!Lost){UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL departed id=%d"),InitialId);}
        Lost=true;
        Paired=0;
        return;
    }
    if(Humans!=2 || Other<0) return;
    if(!Joined){
        InitialId=Other;
        Joined=true;
        UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL connected seat=%d guest=%d local=%d"),SeatIndex,Other,Scorecard()->GetPlayerId());
    }
    if(Host && Lost && !Replaced){
        if(Other==InitialId) return Fail(TEXT("stale replacement identity"));
        Replaced=true;
        Reports=0;
        UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL replaced id=%d"),Other);
    }
    Paired+=Dt;
    if((Sample-=Dt)<=0){
        Sample=.12f;
        ++Reports;
        for(int32 I=0;I<4;++I){
            UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL sample guest=%d id=%d score=%d deaths=%d slot=%d health=%d"),
                Other,10001+I,Score[I],Deaths[I],Slots[I],Healths[I]);
        }
    }
    if((!Host && Paired>=5 && Reports>=20) || (Host && Replaced && Paired>=12 && Reports>=20)){
        Finished=true;
        UE_LOG(LogTemp,Display,TEXT("HOSTRIVAL pass seat=%d samples=%d"),SeatIndex,Reports);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
