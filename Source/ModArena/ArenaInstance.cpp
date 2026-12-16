#include "ArenaInstance.h"
#include "ArenaCatalog.h"
#include "ArenaReflex.h"
#include "ArenaMode.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "RHI.h"
#include "ModManifest.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace {
bool Loopback()
{
    FString Host;
    return FParse::Value(FCommandLine::Get(),TEXT("MULTIHOME="),Host) && Host==TEXT("127.0.0.1") &&
        FParse::Param(FCommandLine::Get(),TEXT("LocalSession"));
}
}

namespace
{
constexpr auto ScaleSection=TEXT("ModArena.View");
constexpr auto ScaleKey=TEXT("RenderScaleMode");
const FName ScaleTag(TEXT("ModArena.TSR"));

IConsoleVariable* ScalableScreen()
{
#if PLATFORM_WINDOWS && !UE_SERVER
    if(!FApp::CanEverRender() || IsRunningDedicatedServer() || IsRunningCommandlet() ||
        GUsingNullRHI || GMaxRHIFeatureLevel<ERHIFeatureLevel::SM5) return nullptr;
    auto& Vars=IConsoleManager::Get();
    auto* AA=Vars.FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
    auto* Dynamic=Vars.FindConsoleVariable(TEXT("r.DynamicRes.OperationMode"));
    auto* Scale=Vars.FindConsoleVariable(TEXT("r.ScreenPercentage"));
    if(AA && AA->GetInt()==4 && Dynamic && !Dynamic->GetInt() && Scale &&
        (Scale->GetFlags()&ECVF_SetByMask)<=ECVF_SetByGameOverride) return Scale;
#endif
    return nullptr;
}
}

FString UArenaInstance::ScaleLabel() const
{
    const auto* Scale=ScalableScreen();
    if(!Scale) return TEXT("Unavailable");
    if(ScaleMode==1 && FMath::IsNearlyEqual(Scale->GetFloat(),50.f)) return TEXT("TSR 50%");
    if(ScaleMode==2 && FMath::IsNearlyEqual(Scale->GetFloat(),100.f)) return TEXT("Native 100%");
    return ScaleMode?TEXT("Unavailable"):TEXT("Auto");
}

void UArenaInstance::ReleaseScale()
{
    if(!ScaleMode) return;
    if(auto* Scale=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))){
        Scale->Unset(ECVF_SetByGameOverride,ScaleTag);
        // Zero selects UE's automatic curve. Preserve that choice and any
        // existing custom percentage without taking over a console setting.
        if((Scale->GetFlags()&ECVF_SetByMask)==ECVF_SetByGameOverride &&
            !FMath::IsNearlyEqual(Scale->GetFloat(),PriorScale)){
            Scale->Set(PriorScale,ECVF_SetByGameOverride,ScaleTag);
        }
    }
    ScaleMode=0;
}

void UArenaInstance::RefreshScale()
{
    auto* Scale=ScalableScreen();
    if(!Scale){ReleaseScale();return;}
    int32 Wanted=0;
    GConfig->GetInt(ScaleSection,ScaleKey,Wanted,GGameUserSettingsIni);
    if(Wanted<1 || Wanted>2){ReleaseScale();return;}
    if(!ScaleMode) PriorScale=Scale->GetFloat();
    if(ScaleMode!=Wanted){
        Scale->Set(Wanted==1?50.f:100.f,ECVF_SetByGameOverride,ScaleTag);
        ScaleMode=Wanted;
    }
}

void UArenaInstance::ChangeScale(int32 Step)
{
    if(!ScalableScreen()) return;
    GConfig->SetInt(ScaleSection,ScaleKey,(ScaleMode+Step+3)%3,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    RefreshScale();
}

#if WITH_EDITOR
namespace ArenaRecoveryProof { void Start(UArenaInstance* Instance); }
#endif

void UArenaInstance::Init()
{
    Super::Init();
    ArenaReflex::Initialize();
    RefreshScale();
    if(GEngine && !IsRunningCommandlet() && !IsDedicatedServerInstance()){
        FailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&UArenaInstance::NetworkFailure);
        TravelFailureHandle=GEngine->OnTravelFailure().AddUObject(this,&UArenaInstance::TravelFailure);
#if WITH_EDITOR
        // Direct-start tests seed the same selection held by the Mods menu.
        FParse::Value(FCommandLine::Get(),TEXT("CommunityJoinProof="),LobbyProfile);
        if(FParse::Param(FCommandLine::Get(),TEXT("HostRecoveryProof"))) ArenaRecoveryProof::Start(this);
#endif
    }
}

void UArenaInstance::Shutdown()
{
    FTSTicker::RemoveTicker(RecoveryHandle);
    if(GEngine){
        GEngine->OnNetworkFailure().Remove(FailureHandle);
        GEngine->OnTravelFailure().Remove(TravelFailureHandle);
    }
    ReleaseScale();
    Super::Shutdown();
}

namespace ArenaRecovery
{
FString NetworkMessage(ENetworkFailure::Type Type,const FString& Reason)
{
    // Only show known admission messages. Engine diagnostics can include
    // machine names, paths, URLs and arbitrary text supplied by a peer.
    if(ArenaCatalog::IsMismatch(Reason) || FArenaCommunityPlan::IsMismatch(Reason)) return Reason;
    if(Reason==UArenaInstance::CommunityMismatch || Reason==UArenaInstance::CommunityUnavailable) return Reason;
    for(const TCHAR* Known:{
        TEXT("Arena full. Choose another host or wait for a free slot."),
        TEXT("Arena full. All human slots in this Deathmatch room are taken."),
        TEXT("This Deathmatch room requires a player slot."),
        TEXT("Profile mismatch. Install the host's rules version and reconnect."),
        TEXT("Equipment versions do not match. Install the same ModArena build as the host."),
        TEXT("The server equipment catalog is invalid.")}){
        if(Reason==Known) return Known;
    }
    switch(Type){
    case ENetworkFailure::ConnectionTimeout:
        return TEXT("The host stopped responding. Check the address and try again.");
    case ENetworkFailure::ConnectionLost:
        return TEXT("Connection to the host lost. Rejoin or start a new match.");
    case ENetworkFailure::FailureReceived:
        return TEXT("The host closed the connection. Rejoin or start a new match.");
    case ENetworkFailure::OutdatedClient:
    case ENetworkFailure::OutdatedServer:
    case ENetworkFailure::NetGuidMismatch:
    case ENetworkFailure::NetChecksumMismatch:
        return TEXT("Game versions differ. Use the same build as the host.");
    default:
        return TEXT("Could not join the server. Check the host address and port.");
    }
}

FString TravelMessage(ETravelFailure::Type Type)
{
    switch(Type){
    case ETravelFailure::NoLevel:
    case ETravelFailure::LoadMapFailure:
    case ETravelFailure::PackageMissing:
    case ETravelFailure::PackageVersion:
    case ETravelFailure::NoDownload:
        return TEXT("Arena unavailable. Check the map and mod versions or choose another arena.");
    case ETravelFailure::InvalidURL:
    case ETravelFailure::PendingNetGameCreateFailure:
        return TEXT("Could not open the session. Check the server address and port.");
    default:
        return TEXT("The next match could not load. Check your game files or choose another arena.");
    }
}
}

void UArenaInstance::NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Reason)
{
    if((World && World!=GetWorld()) || (World && World->GetNetMode()==NM_ListenServer)) return;
    if(Driver && Driver->NetDriverName!=NAME_GameNetDriver && Driver->NetDriverName!=NAME_PendingNetDriver) return;
    // A refused login has no world yet. Do not disconnect another PIE client.
    if(!World && (!Driver || GEngine->GetWorldContextFromPendingNetGameNetDriver(Driver)!=GetWorldContext())) return;
    UE_LOG(LogTemp,Display,TEXT("LOCAL disconnect type=%d"),int32(Type));
    QueueRecovery(ArenaRecovery::NetworkMessage(Type,Reason));
}

void UArenaInstance::TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString&)
{
    if((World && World!=GetWorld()) || (!World && (!GetWorldContext() || GetWorldContext()->WorldType!=EWorldType::Game))) return;
    UE_LOG(LogTemp,Display,TEXT("ROOM travel failed %s"),ETravelFailure::ToString(Type));
    QueueRecovery(ArenaRecovery::TravelMessage(Type));
}

void UArenaInstance::ReturnToMainMenu()
{
    // An orderly host shutdown can send a return RPC without a socket failure.
    if(GetWorld() && GetWorld()->GetNetMode()==NM_Client)
        QueueRecovery(TEXT("The host ended the session. Rejoin or start a new match."));
    Super::ReturnToMainMenu();
}

void UArenaInstance::QueueRecovery(const FString& Message)
{
    if(RecoveryHandle.IsValid() || ReturnMenu || IsDedicatedServerInstance() || IsEngineExitRequested()) return;
    JoinedListedPort=0;
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    bDesktopLobby=bDesktopLobby || !Loopback() || (State && State->bFromLobby);
    RecoveryMessage=Message;
    RecoveryDeadline=FPlatformTime::Seconds()+20.;
    // UE may report FailureReceived followed by ConnectionLost and schedule
    // ?closed in one frame. Keep the original reason and travel once, after
    // the pending driver has finished teardown.
    RecoveryHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this,&UArenaInstance::Recover));
}

bool UArenaInstance::Recover(float)
{
    if(IsEngineExitRequested()) return false;
    if(FPlatformTime::Seconds()>RecoveryDeadline){
        UE_LOG(LogTemp,Error,TEXT("ROOM recovery timed out"));
        RecoveryMessage.Reset();
        ReturnMenu=false;
        return false;
    }
    UWorld* World=GetWorld();
    if(!World || World->bIsTearingDown) return true;
    if(!RecoveryMessage.IsEmpty()){
        // A timed-out pending driver can outlive the first failure by a
        // frame. Leaving it attached would treat setup as a remote world
        // and replace it with the default map on the next pending tick.
        GEngine->CancelPending(World);
        Error=MoveTemp(RecoveryMessage);
        RecoveryMessage.Reset();
        // Desktop RestoreLobbySettings owns the notice. The older local
        // menu consumes it in AddRunner instead.
        ReturnMenu=!bDesktopLobby;
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,bDesktopLobby?
            TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup"):TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse"));
        return true;
    }
    if(World->GetNetMode()!=NM_Standalone || ReturnMenu) return true;
    const auto* State=World->GetGameState<AArenaState>();
    if(!State || !State->Ready || (bDesktopLobby && !State->bLobbyOpen)) return true;
    UE_LOG(LogTemp,Display,TEXT("ROOM recovered destination=%s"),bDesktopLobby?TEXT("Setup"):TEXT("LocalMenu"));
    return false;
}

bool AArenaRunner::SupportsLocalSession() const
{
    return Loopback();
}

void AArenaRunner::LocalAction(int32 Row,int32 Step)
{
    if(!Loopback()) return;
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC) return;
    if(Row==0){bSessionMenu=false; MenuRow=0;return;}
    if(Row==1){LocalPort=FMath::Clamp(LocalPort+Step,1024,65535);return;}
    if(Row==5){
        if(Listings.IsEmpty()){RefreshListings(); return;}
        const int32 Current=Listings.IndexOfByPredicate([&](const FListing& I){return I.Port==ChosenPort;});
        ChosenPort=Listings[(Current+Step+Listings.Num())%Listings.Num()].Port;
        return;
    }
    if(Row==6 && GetNetMode()==NM_Standalone){
        const int32 Intended=ChosenPort;
        RefreshListings();
        const auto* Host=SelectedListing();
        if(!Host || Intended!=Host->Port || !Host->Problem.IsEmpty()){
            GetWorld()->GetGameState<AArenaState>()->Notice=(!Host || Intended!=Host->Port)?TEXT("Listing expired. Select another match."):Host->Problem;
            return;
        }
        if(auto* Instance=GetGameInstance<UArenaInstance>()) Instance->JoinedListedPort=Host->Port;
        PC->ClientTravel(FString::Printf(TEXT("127.0.0.1:%d?ArenaRulesHash=%s"),Host->Port,*Host->Hash),TRAVEL_Absolute);
        return;
    }
    if(Row==4){
        if(auto* Instance=GetGameInstance<UArenaInstance>()){Instance->JoinedListedPort=0;Instance->ReturnMenu=true;}
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse"));
        return;
    }
    if(GetNetMode()!=NM_Standalone) return;
    const FString Map=ChoiceMode==6 && ChoiceRules!=2?TEXT("Saltworks"):ChoiceMap==0?TEXT("PumpHouse"):ChoiceMap==1?TEXT("Spillway"):ChoiceMap==3?TEXT("Sunlock"):ChoiceMap==4?TEXT("Cableworks"):TEXT("Foundry");
    const FString Profile=ChoiceRules==0?TEXT("Foundry"):ChoiceRules==1?TEXT("Orbit"):TEXT("Surge");
    if(Row==2){
        const FString Options=FString::Printf(TEXT("game=/Script/ModArena.%s?Arena=%s?Profile=%s?Mode=%s?Switches=%d?listen"),
            ChoiceRules==2?TEXT("SurgeMode"):ChoiceMode==6?TEXT("SaltRunMode"):TEXT("ArenaMode"),*Map,*Profile,*MenuPlaylist(),ChoiceBits);
        // A local map URL keeps travel in this process. Use the process's listen port.
        int32 Port=17866;
        FParse::Value(FCommandLine::Get(),TEXT("port="),Port);
        if(Port!=LocalPort){
            GetWorld()->GetGameState<AArenaState>()->Notice=FString::Printf(TEXT("Host uses port %d. Port selection applies to Join."),Port);
            ToggleMenu();
            return;
        }
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,Options);
    }else if(Row==3){
        FString Ini,Summary,Error;
        const auto* Instance=GetGameInstance<UArenaInstance>();
        const FString Selected=Instance && !Instance->LobbyProfile.IsEmpty()?TEXT("Community_")+Instance->LobbyProfile:Profile;
        if(!FModManifest::Resolve(Selected,Ini,Summary,Error)){
            GetWorld()->GetGameState<AArenaState>()->Notice=Error.Left(80);
            ToggleMenu(); return;
        }
        PC->ClientTravel(FString::Printf(TEXT("127.0.0.1:%d?ArenaRulesHash=%s"),LocalPort,*FMD5::HashAnsiString(*Ini)),TRAVEL_Absolute);
    }
}

void AArenaRunner::CheckLocalSession(float Dt)
{
    static float Total=0,Connected=0;
    static bool Started=false;
    Total+=Dt;
    if(Total>65){
        UE_LOG(LogTemp,Error,TEXT("LOCAL timeout"));
        FPlatformMisc::RequestExit(false);return;
    }
    const bool Host=FParse::Param(FCommandLine::Get(),TEXT("ListenProof"));
    if(!Started && Total>.7f){
        Started=true;
        ToggleMenu();
        bSessionMenu=true;
        if(FParse::Param(FCommandLine::Get(),TEXT("LocalMismatch"))) ChoiceRules=1;
        int32 TestPort=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("JoinListing="),TestPort)){
            RefreshListings();
            ChosenPort=TestPort;
            const auto* Listing=SelectedListing();
            if(!Listing || !Listing->Problem.IsEmpty()) UE_LOG(LogTemp,Error,TEXT("LOCAL listing not joinable"));
            SelectMenu(6);
        }else SelectMenu(Host?2:3);
    }
    if(Host && GetNetMode()==NM_ListenServer){
        auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        if(Mode && Mode->Players.Num()==2 && (Connected+=Dt)>3.f){
            UE_LOG(LogTemp,Display,TEXT("LOCAL listen match verified"));
            FPlatformMisc::RequestExit(false);
        }
    }
    if(!Host && Started && bMenu && !bSessionMenu && GetNetMode()==NM_Standalone && Total>1){
        UE_LOG(LogTemp,Display,TEXT("LOCAL recovery verified"));
        FPlatformMisc::RequestExit(false);
    }
}
