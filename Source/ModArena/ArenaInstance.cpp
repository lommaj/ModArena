#include "ArenaInstance.h"
#include "ArenaReflex.h"
#include "ArenaMode.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "RHI.h"
#include "ModManifest.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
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

void UArenaInstance::Init()
{
    Super::Init();
    ArenaReflex::Initialize();
    RefreshScale();
    if(Loopback() || FParse::Param(FCommandLine::Get(),TEXT("PrivateClient"))) FailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&UArenaInstance::NetworkFailure);
}

void UArenaInstance::Shutdown()
{
    if(FailureHandle.IsValid()) GEngine->OnNetworkFailure().Remove(FailureHandle);
    ReleaseScale();
    Super::Shutdown();
}

void UArenaInstance::NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Reason)
{
    if((World && World!=GetWorld()) || ReturnMenu || IsDedicatedServerInstance() ||
        (World && World->GetNetMode()==NM_ListenServer)) return;
    UE_LOG(LogTemp,Display,TEXT("LOCAL disconnect type=%d"),int32(Type));
    JoinedListedPort=0;
    Error=Reason.IsEmpty()?TEXT("Connection lost. Check the host and local port."):Reason.Left(95);
    ReturnMenu=true;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this,&UArenaInstance::Recover),.45f);
}

bool UArenaInstance::Recover(float Dt)
{
    if(!GetWorld()) return true;
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,bDesktopLobby?
        TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup"):TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse"));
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
        if(!FModManifest::Resolve(Profile,Ini,Summary,Error)){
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
