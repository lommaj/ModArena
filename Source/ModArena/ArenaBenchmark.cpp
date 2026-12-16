#include "ArenaMode.h"
#include "ContentStreaming.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "RenderTimer.h"
#include "RHICommandList.h"
#include "RenderingThread.h"

#if !UE_BUILD_SHIPPING
namespace ArenaBenchmark
{
struct FSample
{
    double Time=0, Frame=0, Game=0, Render=0, GPU=0;
    FVector Camera=FVector::ZeroVector;
    FRotator Look=FRotator::ZeroRotator;
    int64 Resident=0, Pool=0, Required=0;
};

TArray<FSample> Frames;
TWeakObjectPtr<UWorld> PlayWorld;
double Start=0, Last=0;
FDelegateHandle Hook;
bool PaceOffscreen=false;
// Access these only in render commands. Offscreen tests don't get swap-chain backpressure.
FGPUFenceRHIRef InFlight[2];

// Use real intervals between completed frames, never simulation delta. Keep
// allocation and file writes outside the timed run. GPU samples can lag CPU.
void Record()
{
    UWorld* World=PlayWorld.Get();
    if(!World || Frames.Num()>=65536) return;
    auto* PC=World->GetFirstPlayerController();
    if(!PC) return;
    const double Now=FPlatformTime::Seconds();
    const int32 Index=Frames.Num();
    if(PaceOffscreen){
        ENQUEUE_RENDER_COMMAND(ModArenaBenchmarkFrame)([Slot=Index%2](FRHICommandListImmediate& Cmd){
            auto& Fence=InFlight[Slot];
            if(Fence.IsValid()) Fence->Wait(Cmd,FRHIGPUMask::GPU0());
            Fence=RHICreateGPUFence(TEXT("ModArenaBenchmark"));
            Cmd.WriteGPUFence(Fence);
        });
    }
    FSample& Frame=Frames.AddDefaulted_GetRef();
    Frame.Time=Now-Start;
    Frame.Frame=(Now-Last)*1000.;
    Last=Now;
    Frame.Game=FPlatformTime::ToMilliseconds(GGameThreadTime);
    Frame.Render=FPlatformTime::ToMilliseconds(GRenderThreadTime);
    Frame.GPU=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
    PC->GetPlayerViewPoint(Frame.Camera,Frame.Look);
    if(Index%60==0){
        Frame.Resident=FPlatformMemory::GetStats().UsedPhysical;
        auto& Textures=IStreamingManager::Get().GetTextureStreamingManager();
        Frame.Pool=Textures.GetPoolSize();
        Frame.Required=Textures.GetRequiredPoolSize();
    }
}

void Finish()
{
    FCoreDelegates::OnEndFrame.Remove(Hook);
    if(PaceOffscreen){
        ENQUEUE_RENDER_COMMAND(ModArenaBenchmarkFinish)([](FRHICommandListImmediate&){
            for(auto& Fence:InFlight) Fence.SafeRelease();
        });
        FlushRenderingCommands();
    }
    FString Csv=TEXT("seconds,frame_ms,game_ms,render_ms,gpu_ms,x,y,z,pitch,yaw,resident_bytes,pool_bytes,required_bytes\n");
    for(const FSample& F:Frames){
        Csv+=FString::Printf(TEXT("%.6f,%.4f,%.4f,%.4f,%.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%lld,%lld,%lld\n"),
            F.Time,F.Frame,F.Game,F.Render,F.GPU,F.Camera.X,F.Camera.Y,F.Camera.Z,F.Look.Pitch,F.Look.Yaw,
            F.Resident,F.Pool,F.Required);
    }
    const FString Path=FPaths::ProjectSavedDir()/TEXT("ArenaBenchmark.csv");
    if(FFileHelper::SaveStringToFile(Csv,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
        UE_LOG(LogTemp,Display,TEXT("BENCH samples=%d"),Frames.Num());
    }
}

void Begin(UWorld* World)
{
    const TCHAR* Cmd=FCommandLine::Get();
    if(!World || Hook.IsValid() || !FParse::Param(Cmd,TEXT("ArenaBenchmark"))) return;
    const bool Competitive=FParse::Param(Cmd,TEXT("CompetitiveProfile"));
    if(FParse::Param(Cmd,TEXT("LabTest"))) AArenaRunner::ApplyGraphics(Competitive);
    FMath::RandInit(7919);
    auto Value=[](const TCHAR* Name){
        auto* C=IConsoleManager::Get().FindConsoleVariable(Name);
        return C?C->GetInt():-1;
    };
    UE_LOG(LogTemp,Display,TEXT("BENCH competitive=%d seed=7919 gi=%d reflections=%d shadows=%d screen=%d"),
        Competitive,Value(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor")),
        Value(TEXT("r.Lumen.Reflections.DownsampleFactor")),Value(TEXT("r.ShadowQuality")),Value(TEXT("r.ScreenPercentage")));
    PaceOffscreen=FParse::Param(Cmd,TEXT("RenderOffscreen")) && FParse::Param(Cmd,TEXT("BenchmarkQueue")) && GDynamicRHI;
    if(PaceOffscreen) UE_LOG(LogTemp,Display,TEXT("BENCH offscreen GPU queue depth 2"));
    PlayWorld=World;
    Frames.Reserve(65536);
    FCoreDelegates::OnPreExit.AddStatic(&Finish);
    Hook=FCoreDelegates::OnEndFrame.AddStatic(&Record);
    Start=Last=FPlatformTime::Seconds();
}

FAutoConsoleCommandWithWorld Command(TEXT("ModArena.Benchmark"),TEXT("Record the current automated run with -ArenaBenchmark."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&Begin));
}
#endif
