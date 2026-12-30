#include "ArenaMode.h"
#include "ArenaLimits.h"
#include "ArenaTeamBots.h"
#include "ArenaInstance.h"
#include "ModManifest.h"
#include "Misc/SecureHash.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace ArenaRoom
{
static FString RuleDigest(const FString& Profile)
{
    FString Ini,Info,Error,Pin;
    if(Profile.Len()>80 || !(Profile=="Foundry" || Profile=="Orbit" || Profile.StartsWith(TEXT("Community_"))) ||
       !FModManifest::Resolve(Profile,Ini,Info,Error,&Pin)) return FString();
    return Profile.StartsWith(TEXT("Community_"))?Pin:FMD5::HashAnsiString(*Ini);
}

constexpr int Scores[]={0,1,3,5,10,20,30};
constexpr int Minutes[]={1,5,10,15,20,0};
// Same positions as the map names in ArenaLobbyUI.cpp; 3 is the retired Sunlock.
constexpr const TCHAR* Arenas[]={TEXT("PumpHouse"),TEXT("Spillway"),TEXT("Foundry"),TEXT("2Fort"),TEXT("2Fort"),TEXT("Orbital"),
    TEXT("LongestYard"),TEXT("CampingGrounds"),TEXT("SpaceCTF"),TEXT("Deck16"),TEXT("FacingWorlds"),TEXT("Morpheus"),
    TEXT("2Fort"),TEXT("Well"),TEXT("Badlands"),TEXT("Dustbowl")};
constexpr const TCHAR* Modes[]={TEXT("DM"),TEXT("TDM"),TEXT("CTF"),TEXT("INSTAGIB"),TEXT("FREEZE"),TEXT("INSTAFREEZE"),TEXT("SALTRUN")};
}

void AArenaMode::ReadHostedSettings()
{
    // A room may have been launched by a direct URL. Initialize from the
    // server's actual selection instead of a client's previous solo game.
    auto* G=GetGameInstance<UArenaInstance>();
    if(!G) return;
    G->LobbyMap=0;
    G->LobbyMode=0;
    for(int I=0;I<UE_ARRAY_COUNT(ArenaRoom::Arenas);++I)
        if(Match->Layout==ArenaRoom::Arenas[I]) G->LobbyMap=I;
    for(int I=0;I<UE_ARRAY_COUNT(ArenaRoom::Modes);++I)
        if(Match->Playlist==ArenaRoom::Modes[I]) G->LobbyMode=I;
    if(Match->Playlist=="INSTAFREEZECTF") G->LobbyMode=10;
    if(Match->Playlist=="DUEL") G->LobbyMode=11;
    if(Match->Playlist=="CLANARENA") G->LobbyMode=12;
    if(GetClass()->GetName()=="RelayMode") G->LobbyMode=8;
    if(GetClass()->GetName()=="SurgeMode") G->LobbyMode=7;
    if(GetClass()->GetName()=="CircuitMode") G->LobbyMode=Match->CaptureGame()?13:Match->DominationGame()?14:9;
    G->LobbyBits=Match->Rules.Switches;
    G->LobbyRules=Match->Rules.Title=="ORBIT"?1:0;
    G->bRelayCrew=UGameplayStatics::ParseOption(OptionsString,TEXT("RelayCrew"))==TEXT("1");
    const FString Profile=UGameplayStatics::ParseOption(OptionsString,TEXT("Profile"));
    G->LobbyProfile=Profile.StartsWith(TEXT("Community_"))?Profile.Mid(10):FString();
    bool Invalid=false;
    const int Target=ArenaLimits::Read(OptionsString,TEXT("Target"),0,30,Invalid);
    const int Seconds=ArenaLimits::Read(OptionsString,TEXT("TimeLimit"),600,86400,Invalid);
    if(Match->FreezeGame() && !Match->CaptureGame()){
        G->LobbyGoal=Match->Rules.Goal-3;
        G->LobbyTime=5;
        return;
    }
    // A Salt series target is separate from the ordinary score limit.
    if(G->LobbyMode==6){
        G->bSaltSeries=UGameplayStatics::ParseOption(OptionsString,TEXT("Target"))==TEXT("3");
        G->bSaltDefusal=UGameplayStatics::ParseOption(OptionsString,TEXT("Defusal"))==TEXT("1");
        return;
    }
    G->LobbyGoal=0; G->LobbyTime=2;
    for(int I=0;I<UE_ARRAY_COUNT(ArenaRoom::Scores);++I)
        if(ArenaRoom::Scores[I]==Target) G->LobbyGoal=I;
    for(int I=0;I<UE_ARRAY_COUNT(ArenaRoom::Minutes);++I)
        if(ArenaRoom::Minutes[I]*60==Seconds) G->LobbyTime=I;
}

void AArenaRunner::RememberLobbySettings()
{
    if(auto* G=GetGameInstance<UArenaInstance>()){
        G->bDesktopLobby=true;
        G->LobbyMap=ChoiceMap; G->LobbyRules=ChoiceRules; G->LobbyMode=ChoiceMode;
        G->bRelayCrew=bRelayCrew;
        G->bSaltSeries=bSaltSeries;
        G->bSaltDefusal=bSaltDefusal;
        G->LobbyBits=ChoiceBits; G->LobbyGoal=GoalChoice; G->LobbyTime=TimeChoice;
    }
}

void AArenaRunner::RestoreLobbySettings()
{
    if(auto* G=GetGameInstance<UArenaInstance>()){
        G->bDesktopLobby=true;
        ChoiceMap=G->LobbyMap; ChoiceRules=G->LobbyRules; ChoiceMode=G->LobbyMode;
        ChoiceCommunity=G->LobbyProfile;
        bRelayCrew=G->bRelayCrew;
        bSaltSeries=G->bSaltSeries;
        bSaltDefusal=G->bSaltDefusal;
        ChoiceBits=G->LobbyBits; GoalChoice=G->LobbyGoal; TimeChoice=G->LobbyTime;
        if(GetNetMode()==NM_ListenServer)
            if(const auto* S=GetWorld()->GetGameState<AArenaState>()) ChoiceBots=S->BotSlots;
        if(!G->Error.IsEmpty()){
            FrontNotice=G->Error;
            G->Error.Reset();
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("CatalogAdmissionProof")))
                UE_LOG(LogTemp,Display,TEXT("CATALOG_NOTICE %s"),*FrontNotice);
#endif
        }
    }
}

int32 AArenaRunner::LobbySwitches() const
{
    if(ChoiceMode!=6 || SaltMapChoice!=2) return ChoiceBits;
    return bCisternPenetration ? ChoiceBits|FArenaRules::Penetration : ChoiceBits&~FArenaRules::Penetration;
}

FString AArenaRunner::LobbyOptions(bool Host,bool Free) const
{
    const auto* G=GetGameInstance<UArenaInstance>();
    using namespace ArenaRoom;
    const bool bCircuitMode=(ChoiceMode==9 || ChoiceMode==13 || ChoiceMode==14);
    int Mode=Free && !bCircuitMode?0:ChoiceMode;
    static const TCHAR* SaltMaps[]={TEXT("Saltworks"),TEXT("Saltworks"),TEXT("DustII"),TEXT("Inferno"),TEXT("Nuke"),TEXT("Office")};
    const int32 SaltPick=FMath::Clamp(SaltMapChoice,0,5);
    FString Map=Mode==6?FString(SaltMaps[SaltPick]):Mode==7?TEXT("Conduit"):Arenas[FMath::Clamp(ChoiceMap,0,int32(UE_ARRAY_COUNT(Arenas))-1)];
    FString Profile=ChoiceRules==1 && !bCircuitMode?TEXT("Orbit"):TEXT("Foundry");
    if(Mode==7) Profile=TEXT("Surge");
    else if(Mode<3 && G){
        const FString& Local=GetNetMode()==NM_ListenServer?ChoiceCommunity:G->LobbyProfile;
        if(!Local.IsEmpty()) Profile=TEXT("Community_")+Local;
    }
    const TCHAR* Type=Mode==6?TEXT("SaltRunMode"):Mode==7?TEXT("SurgeMode"):
        Mode==8?TEXT("RelayMode"):(Mode==9 || Mode==13 || Mode==14)?TEXT("CircuitMode"):TEXT("ArenaMode");
    const FString Playlist=Free?FString(TEXT("DM")):MenuPlaylist();
    const bool Ice=Mode==4 || Mode==5;
    const int Target=Ice?FMath::Clamp(GoalChoice+3,3,30):Mode==6?(bSaltSeries?3:2):Scores[FMath::Clamp(GoalChoice,0,6)];
    return FString::Printf(TEXT("game=/Script/ModArena.%s?Arena=%s?Profile=%s?Mode=%s?Practice=%d?Switches=%d?Target=%d?TimeLimit=%d?Front=%s"),
        Type,*Map,*Profile,*Playlist,int(Free),(Free?ChoiceBits:LobbySwitches())|(Mode==7?2:0),Target,
        Ice?0:Minutes[FMath::Clamp(TimeChoice,0,5)]*60,Host?TEXT("Room?listen"):TEXT("Match"))+
        (Host?FString::Printf(TEXT("?BotSlots=%d"),Mode==11?FMath::Clamp(ChoiceBots,0,1):FMath::Clamp(ChoiceBots,0,4)):
            (Mode==0 || Mode==11) && !Free && G?FString::Printf(TEXT("?BotSlots=%d"),Mode==11?1:FMath::Clamp(G->SoloRivals,0,ArenaTeams::MaxBots)):
            Mode==8 && !Free && bRelayCrew?FString(TEXT("?RelayCrew=1")):FString())+
        (Mode==6 && !Free && (bSaltDefusal || (SaltPick>=1 && SaltPick<=4))?FString(TEXT("?Defusal=1")):
         Mode==6 && !Free && SaltPick==5?FString(TEXT("?Objective=Hostage")):FString());
}

void AArenaRunner::LaunchMatch(bool Host,bool Free)
{
    if(bFrontTravel || GetNetMode()!=NM_Standalone || (Host && !SupportsLocalSession())) return;
    if(!Host && !Free && ChoiceMode==0){
        auto* G=GetGameInstance<UArenaInstance>();
        const auto* S=GetWorld()->GetGameState<AArenaState>();
        if(G && S && S->bLobbyOpen) G->SoloStartRound=0;
    }
    RememberLobbySettings();
    bFrontTravel=true;
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,LobbyOptions(Host,Free));
}

bool AArenaRunner::PendingRoomChanges() const
{
    const auto* G=GetGameInstance<UArenaInstance>();
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    return G && GetNetMode()==NM_ListenServer && IsLocallyControlled() &&
        (G->LobbyMode!=ChoiceMode || G->LobbyMap!=ChoiceMap || G->LobbyGoal!=GoalChoice || G->LobbyTime!=TimeChoice ||
        G->LobbyBits!=ChoiceBits || G->LobbyRules!=ChoiceRules || G->LobbyProfile!=ChoiceCommunity ||
        (S && !S->bHumansOnly && ChoiceBots!=S->BotSlots));
}

void AArenaRunner::ApplyRoomChanges()
{
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(bFrontTravel || RoomCheck.IsValid() || !S || !S->bLobbyOpen || !PendingRoomChanges()) return;
    const auto* G=GetGameInstance<UArenaInstance>();
    if(!G || (G->LobbyMode>=3 && ChoiceMode!=G->LobbyMode) || (G->LobbyMode<3 && ChoiceMode>=3)) return;
    if(ChoiceMode==1 || ChoiceMode==2 || (ChoiceMode==0 && !S->bHumansOnly)){
        int32 Humans=0;
        for(const auto& Card:S->PlayerArray) if(Card && !Card->IsABot() && !Card->IsOnlyASpectator()) ++Humans;
        if(Humans>ArenaTeams::HumanSlots(ChoiceBots)){
            FrontNotice=TEXT("Arenas fit eight players. Reduce bot slots to keep everyone together.");
            return;
        }
    }
    if(ChoiceMode<3 && (!ChoiceCommunity.IsEmpty() || G->LobbyProfile!=ChoiceCommunity || G->LobbyRules!=ChoiceRules)){
        auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        if(!Mode || !Mode->Players.Contains(this)) return;
        ProposedRoom=LobbyOptions(true,false);
        const FString Profile=UGameplayStatics::ParseOption(TEXT("?")+ProposedRoom,TEXT("Profile"));
        ProposedDigest=ArenaRoom::RuleDigest(Profile);
        if(ProposedDigest.IsEmpty()){
            RestoreLobbySettings();
            FrontNotice=TEXT("Rules unavailable on this host. Pick a different profile.");
            return;
        }
        RoomCheck=FGuid::NewGuid();
        FrontNotice=TEXT("Checking the rules profile with everyone in the room...");
        for(AArenaRunner* Guest:Mode->Players){
            if(Guest && Guest!=this && Cast<APlayerController>(Guest->GetController())) RoomGuests.Add(Guest);
        }
        AwaitingProfiles=RoomGuests;
        if(AwaitingProfiles.IsEmpty()){ FinishRoomCheck(true); return; }
        GetWorldTimerManager().SetTimer(RoomCheckExpiry,FTimerDelegate::CreateWeakLambda(this,[this](){
            FinishRoomCheck(false);
        }),8.f,false);
        for(const auto& Guest:RoomGuests) Guest->ClientCheckRoomProfile(RoomCheck,Profile,ProposedDigest);
        return;
    }
    // Travel only on explicit Apply. The new room creates fresh cards, so a
    // delayed ready request for an old pawn cannot confirm a new ruleset.
    bFrontTravel=GetWorld()->ServerTravel(TEXT("/Engine/Maps/Entry?")+LobbyOptions(true,false),true);
    if(!bFrontTravel) FrontNotice=TEXT("Could not change the room. Your current match is still available.");
}

void AArenaRunner::ClientCheckRoomProfile_Implementation(FGuid Request,const FString& Profile,const FString& Digest)
{
    if(GetNetMode()!=NM_Client || !IsLocallyControlled() || !Request.IsValid()) return;
    const bool Available=!Digest.IsEmpty() && Digest==ArenaRoom::RuleDigest(Profile);
    if(Available && Profile.StartsWith(TEXT("Community_"))){
        if(auto* G=GetGameInstance<UArenaInstance>()) G->CheckedCommunity=Profile.Mid(10);
    }
    UE_LOG(LogTemp,Display,TEXT("ROOM content check available=%d"),Available);
    ServerRoomProfileReply(Request,Available);
}

void AArenaRunner::ServerRoomProfileReply_Implementation(FGuid Request,bool bAvailable)
{
    if(GetNetMode()!=NM_ListenServer || IsLocallyControlled() || !Request.IsValid()) return;
    auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    if(!Mode || !Mode->Players.Contains(this)) return;
    for(AArenaRunner* Host:Mode->Players){
        if(!Host || !Host->IsLocallyControlled() || Host->RoomCheck!=Request || !Host->AwaitingProfiles.Remove(this)) continue;
        if(!bAvailable || Host->AwaitingProfiles.IsEmpty()) Host->FinishRoomCheck(bAvailable);
        return;
    }
}

void AArenaRunner::FinishRoomCheck(bool bAccepted)
{
    if(!RoomCheck.IsValid()) return;
    RoomCheck.Invalidate();
    GetWorldTimerManager().ClearTimer(RoomCheckExpiry);
    const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    auto* S=GetWorld()->GetGameState<AArenaState>();
    int32 Humans=0;
    if(Mode) for(AArenaRunner* P:Mode->Players) if(P && Cast<APlayerController>(P->GetController())) ++Humans;
    const bool SameRoster=Mode && Humans==RoomGuests.Num()+1 && Mode->Players.Contains(this) &&
        !RoomGuests.ContainsByPredicate([&](const auto& P){
            return !P.IsValid() || !Cast<APlayerController>(P->GetController()) || !Mode->Players.Contains(P.Get());
        });
    RoomGuests.Reset();
    AwaitingProfiles.Reset();
    FrontNotice.Reset();
    if(!S || !S->bLobbyOpen || bFrontTravel) return;
    const FString Profile=UGameplayStatics::ParseOption(TEXT("?")+ProposedRoom,TEXT("Profile"));
    if(!bAccepted || !SameRoster || ProposedRoom!=LobbyOptions(true,false) ||
       ProposedDigest.IsEmpty() || ProposedDigest!=ArenaRoom::RuleDigest(Profile)){
        RestoreLobbySettings();
        S->Notice=TEXT("Rules check failed. A guest lacks matching rules or the party changed. Kept current settings.");
        S->ForceNetUpdate();
        UE_LOG(LogTemp,Display,TEXT("ROOM content refused before travel"));
        return;
    }
    bFrontTravel=GetWorld()->ServerTravel(TEXT("/Engine/Maps/Entry?")+ProposedRoom,true);
    if(!bFrontTravel) FrontNotice=TEXT("Could not change the room. Your current match is still available.");
}

void AArenaRunner::ReopenHostedRoom()
{
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(GetNetMode()!=NM_ListenServer || !IsLocallyControlled() || !S || S->bLobbyOpen ||
       !S->bFromLobby || bFrontTravel || !Scorecard() || !Scorecard()->bRoomHost) return;
    RestoreLobbySettings();
    bFrontTravel=GetWorld()->ServerTravel(TEXT("/Engine/Maps/Entry?")+LobbyOptions(true,false),true);
    if(!bFrontTravel) FrontNotice=TEXT("Unable to reopen this room.");
}

void AArenaRunner::Rematch()
{
    if(bFrontTravel || !IsLocallyControlled() || GetNetMode()==NM_Client) return;
    if(GetNetMode()==NM_ListenServer){
        const auto* S=GetWorld()->GetGameState<AArenaState>();
        if(!S || S->Winner<0) return;
        ReopenHostedRoom();
    }else{
        RestoreLobbySettings();
        if(auto* G=GetGameInstance<UArenaInstance>(); G && ChoiceMode==0 && G->SoloRivals>1)
            G->SoloStartRound=G->SoloStartRound==MAX_int32?0:G->SoloStartRound+1;
        LaunchMatch(false);
    }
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
    if(!Match || !Match->bLobbyOpen || !Host || !Host->IsLocallyControlled() || !Players.Contains(Host) ||
        Host->bFrontTravel || Host->PendingRoomChanges()) return;
    if(Players.Num()<2){Match->Notice=TEXT("Waiting for another player to join."); return;}
    for(AArenaRunner* P:Players){
        if(P!=Host && (!P->Scorecard() || !P->Scorecard()->bLobbyReady)){
            Match->Notice=TEXT("All guests must ready up before starting."); return;
        }
    }
    Match->bLobbyOpen=false;
    HostedCountdownCount=Players.Num();
    Match->Notice.Reset();
    Match->Warmup=3;
    for(AArenaRunner* P:Players) ResetRunner(P);
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ROOM countdown players=%d"),Players.Num());
}

void AArenaMode::CheckHostedCountdown()
{
    if(!HostedCountdownCount) return;
    if(Players.Num()==HostedCountdownCount && !Players.ContainsByPredicate([](const auto& P){
        return !P->IsLocallyControlled() && (!P->Scorecard() || !P->Scorecard()->bLobbyReady);
    })) return;
    HostedCountdownCount=0;
    Match->bLobbyOpen=true;
    Match->Warmup=3;
    Match->Notice=TEXT("The roster changed. Guests must ready up again.");
    for(AArenaRunner* P : Players){
        P->GetCharacterMovement()->DisableMovement();
        if(auto* Card=P->Scorecard()){Card->bLobbyReady=false;Card->ForceNetUpdate();}
    }
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ROOM host countdown canceled players=%d"),Players.Num());
}

void AArenaMode::BeginLobbyGame()
{
    // The initial ready vote is settled. Clear the countdown guard once live.
    HostedCountdownCount=0;
    if(Lifecycle.IsEmpty()) Match->Announce("Live");
    if(!Lifecycle.IsEmpty() && Match->Flow.Serial==0){
        StartLifecycle();
        NotifyRosterChange(true);
    }
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("FRONT live %s players=%d opponents=%d"),*Match->Playlist,Players.Num(),Match->Opponents.Num());
}
