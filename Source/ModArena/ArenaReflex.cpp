#include "ArenaReflex.h"
#include "ArenaMode.h"
#include "Engine/Engine.h"
#include "Features/IModularFeatures.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Modules/ModuleManager.h"
#if MODARENA_REFLEX
#include "ReflexBlueprint.h"
#endif
#include "Performance/MaxTickRateHandlerModule.h"
#include "RHI.h"

namespace ArenaReflex
{
static const TCHAR* Section=TEXT("ModArena.View");

static bool Available()
{
#if MODARENA_REFLEX
    if(IsRunningDedicatedServer() || IsRunningCommandlet() || !FApp::CanEverRender() ||
        !FModuleManager::Get().IsModuleLoaded(TEXT("Reflex"))) return false;
    // The bundled library would set all handlers. Reject ambiguous ownership.
    if(IModularFeatures::Get().GetModularFeatureImplementationCount(
        IMaxTickRateHandlerModule::GetModularFeatureName())!=1) return false;
    return UReflexBlueprintLibrary::GetReflexAvailable();
#else
    return false;
#endif
}

static bool Enabled()
{
#if MODARENA_REFLEX
    return Available() && UReflexBlueprintLibrary::GetReflexMode()!=EReflexMode::Disabled;
#else
    return false;
#endif
}

static void SetMode(bool On)
{
#if MODARENA_REFLEX
    UReflexBlueprintLibrary::SetReflexMode(On?EReflexMode::Enabled:EReflexMode::Disabled);
#endif
}

void Initialize()
{
    bool Wanted=false;
    GConfig->GetBool(Section,TEXT("Reflex"),Wanted,GGameUserSettingsIni);
    if(Available()) SetMode(Wanted);
    UE_LOG(LogTemp,Display,TEXT("REFLEX available=%d saved=%d active=%d"),Available(),Wanted,Enabled());
}

FString Label()
{
    if(!Available()) return TEXT("Unavailable");
    return Enabled()?TEXT("On"):TEXT("Off");
}

void Toggle()
{
    if(Available()){
        const bool On=!Enabled();
        SetMode(On);
        GConfig->SetBool(Section,TEXT("Reflex"),On,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
void Check(AArenaRunner* Runner)
{
    static FString Test;
    static const bool Run=FParse::Value(FCommandLine::Get(),TEXT("ReflexProbe="),Test) &&
        FParse::Param(FCommandLine::Get(),TEXT("ArenaLatencyTest")) &&
        FParse::Param(FCommandLine::Get(),TEXT("unattended")) &&
        FParse::Param(FCommandLine::Get(),TEXT("NoSplash"));
    if(!Run) return;
    static int32 Frame=0;
    static TArray<float> Latency,Gpu,Wall;
    static double Last=0.;
    const double Now=FPlatformTime::Seconds();
    const bool Unsupported=Test==TEXT("Unavailable");
    const bool Target=Test==TEXT("Enable") || Test==TEXT("Restore");
    if(Frame==0){
        FString UserDir;
        FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);
        FPaths::NormalizeDirectoryName(UserDir);
        FString Actual=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        FPaths::NormalizeDirectoryName(Actual);
        if(UserDir.IsEmpty() || !Actual.Equals(UserDir/TEXT("Saved"),ESearchCase::IgnoreCase)){
            UE_LOG(LogTemp,Error,TEXT("REFLEX isolated settings required %s vs %s"),*FPaths::ProjectSavedDir(),*UserDir);
            FPlatformMisc::RequestExit(false);
            return;
        }
        const bool Before=Enabled();
        if(Unsupported || Test=="Enable" || Test=="Disable"){
            Runner->ToggleMenu();
            Runner->SelectMenu(MenuIndex);
            Runner->ToggleMenu();
        }
        UE_LOG(LogTemp,Display,TEXT("REFLEX probe=%s before=%d after=%d status=%s"),*Test,Before,Enabled(),*Label());
    }
    if(Frame==12 || Frame==560){
        const auto* Cap=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
        const auto* Sync=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
        const float Limit=Cap?Cap->GetFloat():-1.f;
        int32 Width=0,Height=0;
        CastChecked<APlayerController>(Runner->GetController())->GetViewportSize(Width,Height);
        UE_LOG(LogTemp,Display,TEXT("REFLEX live=%d available=%d cap=%.2f vsync=%d size=%dx%d"),
            Enabled(),Available(),Limit,Sync?Sync->GetInt():-1,Width,Height);
        if(Unsupported==Available() || Enabled()!=Target || (!Unsupported && (Limit!=0 || !Sync || Sync->GetInt()!=0))){
            UE_LOG(LogTemp,Error,TEXT("REFLEX mode or timing mismatch"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(Unsupported){
            UE_LOG(LogTemp,Display,TEXT("REFLEX fallback complete"));
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    if(Frame>=200 && Frame<560){
        float Ms=0;
#if MODARENA_REFLEX
        Ms=UReflexBlueprintLibrary::GetGameToRenderLatencyInMs();
#endif
        if(Ms>0 && Ms<1000) Latency.Add(Ms);
        Gpu.Add(float(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())));
        Wall.Add(float((Now-Last)*1000.));
    }
    Last=Now;
    Runner->GetController()->SetControlRotation(FRotator(-4,32*FMath::Sin((Frame-200)*UE_PI/90.),0));
    if(Frame++==560){
        Latency.Sort();
        Gpu.Sort();
        Wall.Sort();
        UE_LOG(LogTemp,Display,TEXT("REFLEX samples=%d latency_ms=%.3f p95_ms=%.3f gpu_ms=%.3f frame_ms=%.3f"),
            Latency.Num(),Latency.IsEmpty()?0.f:Latency[Latency.Num()/2],
            Latency.IsEmpty()?0.f:Latency[(Latency.Num()*95-1)/100],Gpu[180],Wall[180]);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
}
