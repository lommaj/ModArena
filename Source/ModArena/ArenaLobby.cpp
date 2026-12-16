#include "ArenaMode.h"
#include "ArenaInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

void AArenaRunner::RememberLobbySettings()
{
    if(auto* G=GetGameInstance<UArenaInstance>()){
        G->bDesktopLobby=true;
        G->LobbyMap=ChoiceMap; G->LobbyRules=ChoiceRules; G->LobbyMode=ChoiceMode;
        G->LobbyBits=ChoiceBits; G->LobbyGoal=GoalChoice; G->LobbyTime=TimeChoice;
    }
}

void AArenaRunner::RestoreLobbySettings()
{
    if(auto* G=GetGameInstance<UArenaInstance>()){
        G->bDesktopLobby=true;
        ChoiceMap=G->LobbyMap; ChoiceRules=G->LobbyRules; ChoiceMode=G->LobbyMode;
        ChoiceBits=G->LobbyBits; GoalChoice=G->LobbyGoal; TimeChoice=G->LobbyTime;
        if(!G->Error.IsEmpty()){ FrontNotice=G->Error; G->Error.Reset(); }
    }
}

FString AArenaRunner::LobbyOptions(bool Host,bool Free) const
{
    const auto* G=GetGameInstance<UArenaInstance>();
    const TCHAR* Arenas[]={TEXT("PumpHouse"),TEXT("Spillway"),TEXT("Foundry"),TEXT("Sunlock"),TEXT("Cableworks")};
    const int Scores[]={0,1,3,5,10,20,30}, Minutes[]={1,5,10,15,20,0};
    int Mode=Free?0:ChoiceMode;
    FString Map=Mode==6?TEXT("Saltworks"):Mode==7?TEXT("Conduit"):Arenas[FMath::Clamp(ChoiceMap,0,4)];
    FString Profile=ChoiceRules==1?TEXT("Orbit"):TEXT("Foundry");
    if(Mode==7) Profile=TEXT("Surge");
    else if(Mode<3 && G && !G->LobbyProfile.IsEmpty()) Profile=TEXT("Community_")+G->LobbyProfile;
    const TCHAR* Type=Mode==6?TEXT("SaltRunMode"):Mode==7?TEXT("SurgeMode"):Mode==8?TEXT("RelayMode"):TEXT("ArenaMode");
    const FString Playlist=Mode==8?TEXT("CTF"):Mode==7 || Free?TEXT("DM"):MenuPlaylist();
    return FString::Printf(TEXT("game=/Script/ModArena.%s?Arena=%s?Profile=%s?Mode=%s?Practice=%d?Switches=%d?Target=%d?TimeLimit=%d?Front=%s"),
        Type,*Map,*Profile,*Playlist,int(Free),ChoiceBits|(Mode==7?2:0),Scores[FMath::Clamp(GoalChoice,0,6)],
        Minutes[FMath::Clamp(TimeChoice,0,5)]*60,Host?TEXT("Room?listen"):TEXT("Match"));
}

void AArenaRunner::LaunchMatch(bool Host,bool Free)
{
    if(bFrontTravel || GetNetMode()!=NM_Standalone || (Host && !SupportsLocalSession())) return;
    RememberLobbySettings();
    bFrontTravel=true;
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,LobbyOptions(Host,Free));
}

void AArenaRunner::Rematch()
{
    if(bFrontTravel || GetNetMode()==NM_Client) return;
    RestoreLobbySettings();
    if(GetNetMode()==NM_ListenServer){
        bFrontTravel=GetWorld()->ServerTravel(TEXT("/Engine/Maps/Entry?")+LobbyOptions(true,false),true);
        if(!bFrontTravel) FrontNotice=TEXT("Unable to restart this room.");
    }else LaunchMatch(false);
}

void AArenaRunner::ReturnToLobby()
{
    if(bFrontTravel) return;
    if(auto* G=GetGameInstance<UArenaInstance>()){
        G->JoinedListedPort=0;
        G->ReturnMenu=false;
    }
    bFrontTravel=true;
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup"));
}

void AArenaRunner::ServerLobbyAction_Implementation()
{
    auto* S=GetWorld()->GetGameState<AArenaState>();
    if(!S || !S->bLobbyOpen || !Scorecard()) return;
    if(GetNetMode()==NM_DedicatedServer){
        if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()) Mode->ToggleDedicatedReady(this);
        return;
    }
    if(GetNetMode()!=NM_ListenServer) return;
    if(IsLocallyControlled()){
        if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()) Mode->TryBeginHostedGame(this);
    }else{
        Scorecard()->bLobbyReady=!Scorecard()->bLobbyReady;
        Scorecard()->ForceNetUpdate();
        S->Notice.Reset();
    }
}

void AArenaMode::TryBeginHostedGame(AArenaRunner* Host)
{
    if(!Match || !Match->bLobbyOpen || !Host || !Host->IsLocallyControlled() || !Players.Contains(Host)) return;
    if(Players.Num()<2){Match->Notice=TEXT("Waiting for another player to join."); return;}
    for(AArenaRunner* P:Players){
        if(P!=Host && (!P->Scorecard() || !P->Scorecard()->bLobbyReady)){
            Match->Notice=TEXT("All guests must ready up before starting."); return;
        }
    }
    Match->bLobbyOpen=false;
    Match->Notice.Reset();
    Match->Warmup=3;
    for(AArenaRunner* P:Players) ResetRunner(P);
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ROOM countdown players=%d"),Players.Num());
}

void AArenaMode::BeginLobbyGame()
{
    if(!Lifecycle.IsEmpty() && Match->Flow.Serial==0){
        StartLifecycle();
        NotifyRosterChange(true);
    }
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("FRONT live %s players=%d opponents=%d"),*Match->Playlist,Players.Num(),Match->Opponents.Num());
}
