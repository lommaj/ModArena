#include "Core/ArenaGraphics.h"
#include "Core/ArenaLog.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "RenderUtils.h"
#include "ShowFlags.h"

namespace
{
constexpr const TCHAR* GraphicsSection = TEXT("ModArena.Graphics");
constexpr int32 FrameCapSteps[] = { 0, 60, 120, 144, 165, 240, 360 };
constexpr int32 RenderScaleSteps[] = { 50, 67, 75, 85, 100, 125, 150 };
constexpr int32 FovSteps[] = { 0, 85, 90, 95, 100, 105, 110, 115, 120 };

void SetCVarInt(const TCHAR* Name, int32 Value)
{
    if (auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
    {
        Var->Set(Value, ECVF_SetByGameSetting);
    }
}

void SetCVarFloat(const TCHAR* Name, float Value)
{
    if (auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
    {
        Var->Set(Value, ECVF_SetByGameSetting);
    }
}

int32 CycleStep(int32 Current, const int32* Table, int32 Count, int32 Direction)
{
    int32 Best = 0;
    int32 BestDist = MAX_int32;
    for (int32 I = 0; I < Count; ++I)
    {
        const int32 Dist = FMath::Abs(Table[I] - Current);
        if (Dist < BestDist)
        {
            BestDist = Dist;
            Best = I;
        }
    }
    return Table[(Best + Count + (Direction < 0 ? -1 : 1)) % Count];
}
}

void FArenaGraphicsSettings::ResetDefaults()
{
    WindowMode = 1; // Borderless Window
    const TArray<FIntPoint> Modes = AvailableResolutions();
    FIntPoint Best(1920, 1080);
    if (GEngine)
    {
        if (const UGameUserSettings* GUS = GEngine->GetGameUserSettings())
        {
            const FIntPoint Desktop = GUS->GetDesktopResolution();
            if (Desktop.X >= 1280 && Desktop.Y >= 720) Best = Desktop;
        }
    }
    if (Best.X < 1280 && !Modes.IsEmpty()) Best = Modes.Last();
    ResX = Best.X;
    ResY = Best.Y;
    bVSync = false;
    FrameRateCap = 0;
    RenderScalePct = 100;
    AntiAliasing = 3; // TSR
    MotionBlur = 0;
    FovDeg = 0;
    RayTracing = 0;
    PathTracing = 0;
    bShowStatsHUD = false;
    AudioMixPreset = 0;
    ApplyPreset(2); // High
}

void FArenaGraphicsSettings::ApplyPreset(int32 PresetLevel)
{
    const int32 P = FMath::Clamp(PresetLevel, 0, 4);
    OverallQuality = P;
    GlobalIllumination = P;
    Reflections = P;
    Shadows = P;
    Textures = FMath::Clamp(P + (P < 3 ? 1 : 0), 0, 4);
    Effects = P;
    PostProcessing = P;
    ViewDistance = P;
    if (P == 0)
    {
        RayTracing = 0;
        PathTracing = 0;
        MotionBlur = 0;
    }
}

void FArenaGraphicsSettings::RefreshOverallFromParts()
{
    if (GlobalIllumination == Reflections &&
        Reflections == Shadows &&
        Shadows == Effects &&
        Effects == PostProcessing &&
        PostProcessing == ViewDistance &&
        Textures == FMath::Clamp(GlobalIllumination + (GlobalIllumination < 3 ? 1 : 0), 0, 4))
    {
        OverallQuality = GlobalIllumination;
    }
    else
    {
        OverallQuality = 5; // Custom
    }
}

void FArenaGraphicsSettings::Sanitize()
{
    WindowMode = FMath::Clamp(WindowMode, 0, 2);
    ResX = FMath::Clamp(ResX, 640, 7680);
    ResY = FMath::Clamp(ResY, 480, 4320);
    FrameRateCap = FMath::Clamp(FrameRateCap, 0, 360);
    RenderScalePct = FMath::Clamp(RenderScalePct, 50, 150);
    AntiAliasing = FMath::Clamp(AntiAliasing, 0, 3);
    MotionBlur = FMath::Clamp(MotionBlur, 0, 3);
    if (FovDeg != 0) FovDeg = FMath::Clamp(FovDeg, 85, 120);
    OverallQuality = FMath::Clamp(OverallQuality, 0, 5);
    RayTracing = FMath::Clamp(RayTracing, 0, 4);
    PathTracing = FMath::Clamp(PathTracing, 0, 4);
    GlobalIllumination = FMath::Clamp(GlobalIllumination, 0, 4);
    Reflections = FMath::Clamp(Reflections, 0, 4);
    Shadows = FMath::Clamp(Shadows, 0, 4);
    Textures = FMath::Clamp(Textures, 0, 4);
    Effects = FMath::Clamp(Effects, 0, 4);
    PostProcessing = FMath::Clamp(PostProcessing, 0, 4);
    ViewDistance = FMath::Clamp(ViewDistance, 0, 4);
    AudioMixPreset = FMath::Clamp(AudioMixPreset, 0, 4);
}

bool FArenaGraphicsSettings::operator==(const FArenaGraphicsSettings& O) const
{
    return WindowMode == O.WindowMode && ResX == O.ResX && ResY == O.ResY &&
        bVSync == O.bVSync && FrameRateCap == O.FrameRateCap &&
        RenderScalePct == O.RenderScalePct && AntiAliasing == O.AntiAliasing &&
        MotionBlur == O.MotionBlur && FovDeg == O.FovDeg &&
        OverallQuality == O.OverallQuality && RayTracing == O.RayTracing &&
        PathTracing == O.PathTracing && GlobalIllumination == O.GlobalIllumination &&
        Reflections == O.Reflections && Shadows == O.Shadows && Textures == O.Textures &&
        Effects == O.Effects && PostProcessing == O.PostProcessing && ViewDistance == O.ViewDistance &&
        bShowStatsHUD == O.bShowStatsHUD && AudioMixPreset == O.AudioMixPreset;
}

void FArenaGraphicsSettings::SyncFromGameUserSettings()
{
    if (!GEngine) return;
    if (const UGameUserSettings* GUS = GEngine->GetGameUserSettings())
    {
        const EWindowMode::Type Mode = GUS->GetFullscreenMode();
        WindowMode = Mode == EWindowMode::Fullscreen ? 0 : Mode == EWindowMode::Windowed ? 2 : 1;
        const FIntPoint Res = GUS->GetScreenResolution();
        if (Res.X >= 640 && Res.Y >= 480)
        {
            ResX = Res.X;
            ResY = Res.Y;
        }
        bVSync = GUS->IsVSyncEnabled();
        FrameRateCap = FMath::RoundToInt(GUS->GetFrameRateLimit());
    }
}

void FArenaGraphicsSettings::LoadFromDisk()
{
    ResetDefaults();
    SyncFromGameUserSettings();
    if (!GConfig) return;

    int32 SavedFlag = 0;
    if (!GConfig->GetInt(GraphicsSection, TEXT("Saved"), SavedFlag, GGameUserSettingsIni) || SavedFlag == 0)
    {
        Sanitize();
        return;
    }
    GConfig->GetInt(GraphicsSection, TEXT("WindowMode"), WindowMode, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("ResX"), ResX, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("ResY"), ResY, GGameUserSettingsIni);
    GConfig->GetBool(GraphicsSection, TEXT("VSync"), bVSync, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("FrameRateCap"), FrameRateCap, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("RenderScalePct"), RenderScalePct, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("AntiAliasing"), AntiAliasing, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("MotionBlur"), MotionBlur, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("FovDeg"), FovDeg, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("OverallQuality"), OverallQuality, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("RayTracing"), RayTracing, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("PathTracing"), PathTracing, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("GlobalIllumination"), GlobalIllumination, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("Reflections"), Reflections, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("Shadows"), Shadows, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("Textures"), Textures, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("Effects"), Effects, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("PostProcessing"), PostProcessing, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("ViewDistance"), ViewDistance, GGameUserSettingsIni);
    GConfig->GetBool(GraphicsSection, TEXT("ShowStatsHUD"), bShowStatsHUD, GGameUserSettingsIni);
    GConfig->GetInt(GraphicsSection, TEXT("AudioMixPreset"), AudioMixPreset, GGameUserSettingsIni);
    Sanitize();
}

void FArenaGraphicsSettings::SaveToDisk() const
{
    if (!GConfig || FParse::Param(FCommandLine::Get(), TEXT("ArenaTest"))) return;
    GConfig->SetInt(GraphicsSection, TEXT("Saved"), 1, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("WindowMode"), WindowMode, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("ResX"), ResX, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("ResY"), ResY, GGameUserSettingsIni);
    GConfig->SetBool(GraphicsSection, TEXT("VSync"), bVSync, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("FrameRateCap"), FrameRateCap, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("RenderScalePct"), RenderScalePct, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("AntiAliasing"), AntiAliasing, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("MotionBlur"), MotionBlur, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("FovDeg"), FovDeg, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("OverallQuality"), OverallQuality, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("RayTracing"), RayTracing, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("PathTracing"), PathTracing, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("GlobalIllumination"), GlobalIllumination, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("Reflections"), Reflections, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("Shadows"), Shadows, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("Textures"), Textures, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("Effects"), Effects, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("PostProcessing"), PostProcessing, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("ViewDistance"), ViewDistance, GGameUserSettingsIni);
    GConfig->SetBool(GraphicsSection, TEXT("ShowStatsHUD"), bShowStatsHUD, GGameUserSettingsIni);
    GConfig->SetInt(GraphicsSection, TEXT("AudioMixPreset"), AudioMixPreset, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

bool FArenaGraphicsSettings::SupportsHardwareRayTracing()
{
#if !UE_SERVER
    if (!FApp::CanEverRender() || IsRunningDedicatedServer() || IsRunningCommandlet() || GUsingNullRHI)
    {
        return false;
    }
    return GRHISupportsRayTracing && IsRayTracingEnabled();
#else
    return false;
#endif
}

bool FArenaGraphicsSettings::SupportsPathTracing()
{
#if !UE_SERVER
    if (!SupportsHardwareRayTracing()) return false;
    if (const auto* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PathTracing")))
    {
        return Var->GetInt() != 0;
    }
    return false;
#else
    return false;
#endif
}

TArray<FIntPoint> FArenaGraphicsSettings::AvailableResolutions()
{
    TArray<FIntPoint> Out;
    auto AddUniqueRes = [&Out](int32 W, int32 H)
    {
        if (W < 1280 || H < 720) return;
        const FIntPoint P(W, H);
        if (!Out.Contains(P)) Out.Add(P);
    };

#if !UE_SERVER
    if (FApp::CanEverRender() && !GUsingNullRHI && GDynamicRHI)
    {
        FScreenResolutionArray RHIModes;
        if (RHIGetAvailableResolutions(RHIModes, true))
        {
            for (const FScreenResolutionRHI& M : RHIModes)
            {
                AddUniqueRes(int32(M.Width), int32(M.Height));
            }
        }
    }
#endif
    // Always ensure standard desktop 16:9 / 21:9 / 4K targets exist if monitor list was empty (e.g., headless).
    if (Out.IsEmpty())
    {
        AddUniqueRes(1280, 720);
        AddUniqueRes(1600, 900);
        AddUniqueRes(1920, 1080);
        AddUniqueRes(2560, 1440);
        AddUniqueRes(3440, 1440);
        AddUniqueRes(3840, 2160);
    }
    Out.Sort([](const FIntPoint& A, const FIntPoint& B)
    {
        return A.X != B.X ? A.X < B.X : A.Y < B.Y;
    });
    return Out;
}

FString FArenaGraphicsSettings::HardwareStatusSummary()
{
#if !UE_SERVER
    const FString Gpu = GRHIAdapterName.IsEmpty() ? FString(TEXT("Software / Headless")) : GRHIAdapterName;
    const FString RtStatus = SupportsPathTracing() ? TEXT("HWRT + Path Tracing Ready")
        : SupportsHardwareRayTracing() ? TEXT("Hardware Ray Tracing Ready")
        : TEXT("Software Lumen (No HWRT)");
    return FString::Printf(TEXT("%s   /   %s"), *Gpu.Left(42), *RtStatus);
#else
    return TEXT("Dedicated Server");
#endif
}

void FArenaGraphicsSettings::ApplyToEngine(UWorld* World, bool bApplyDisplayMode) const
{
#if !UE_SERVER
    if (!FApp::CanEverRender() || IsRunningDedicatedServer() || IsRunningCommandlet() || GUsingNullRHI)
    {
        return;
    }

    // 1. Display mode, resolution, VSync, frame limit, and UE scalability via UGameUserSettings.
    if (GEngine)
    {
        if (UGameUserSettings* GUS = GEngine->GetGameUserSettings())
        {
            const EWindowMode::Type Mode = WindowMode == 0 ? EWindowMode::Fullscreen
                : WindowMode == 2 ? EWindowMode::Windowed
                : EWindowMode::WindowedFullscreen;
            GUS->SetFullscreenMode(Mode);
            GUS->SetScreenResolution(FIntPoint(ResX, ResY));
            GUS->SetVSyncEnabled(bVSync);
            GUS->SetFrameRateLimit(float(FrameRateCap));

            GUS->SetGlobalIlluminationQuality(GlobalIllumination);
            GUS->SetReflectionQuality(Reflections);
            GUS->SetShadowQuality(Shadows);
            GUS->SetTextureQuality(Textures);
            GUS->SetVisualEffectQuality(Effects);
            GUS->SetPostProcessingQuality(PostProcessing);
            GUS->SetViewDistanceQuality(ViewDistance);
            GUS->SetFoliageQuality(ViewDistance);

            const bool bStandaloneGameWindow = World && World->WorldType == EWorldType::Game &&
                !FParse::Param(FCommandLine::Get(), TEXT("ArenaTest"));
            if (bApplyDisplayMode && bStandaloneGameWindow)
            {
                GUS->ApplyResolutionSettings(false);
            }
            GUS->ApplyNonResolutionSettings();
            if (!FParse::Param(FCommandLine::Get(), TEXT("ArenaTest")))
            {
                GUS->SaveSettings();
            }
        }
    }

    // 2. Render scale, Anti-Aliasing, Motion Blur, Frame Cap.
    SetCVarFloat(TEXT("r.ScreenPercentage"), float(RenderScalePct));
    const int32 AAMethod = AntiAliasing == 0 ? 0 : AntiAliasing == 1 ? 1 : AntiAliasing == 2 ? 2 : 4;
    SetCVarInt(TEXT("r.AntiAliasingMethod"), AAMethod);
    const int32 BlurQual = MotionBlur == 0 ? 0 : MotionBlur == 1 ? 1 : MotionBlur == 2 ? 2 : 4;
    SetCVarInt(TEXT("r.MotionBlurQuality"), BlurQual);
    SetCVarFloat(TEXT("t.MaxFPS"), float(FrameRateCap));

    // 3. Lumen GI, Reflections, and Shadow tuning aligned with individual scalability tiers.
    SetCVarInt(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), GlobalIllumination >= 3 ? 16 : GlobalIllumination == 2 ? 24 : 32);
    SetCVarInt(TEXT("r.Lumen.Reflections.DownsampleFactor"), Reflections >= 3 ? 1 : 2);
    SetCVarInt(TEXT("r.Shadow.Virtual.Enable"), Shadows >= 2 ? 1 : 0);

    // 4. Hardware Ray Tracing (Lumen HWRT + RT Shadows + Hit Lighting tiers).
    const bool bCanRT = SupportsHardwareRayTracing();
    const int32 EffectiveRT = bCanRT ? RayTracing : 0;
    SetCVarInt(TEXT("r.Lumen.HardwareRayTracing"), EffectiveRT > 0 ? 1 : 0);
    SetCVarInt(TEXT("r.Lumen.Reflections.HardwareRayTracing"), EffectiveRT >= 2 ? 1 : 0);
    SetCVarInt(TEXT("r.RayTracing.Shadows"), EffectiveRT >= 2 ? 1 : 0);
    // LightingMode: 0 = Surface Cache (fast), 2 = Hit Lighting for Reflections (High), 1 = Full Hit Lighting (Epic).
    const int32 HitLightingMode = EffectiveRT >= 4 ? 1 : EffectiveRT == 3 ? 2 : 0;
    SetCVarInt(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), HitLightingMode);
    if (EffectiveRT >= 2)
    {
        const float MaxRough = EffectiveRT >= 4 ? 0.85f : EffectiveRT == 3 ? 0.60f : 0.40f;
        SetCVarFloat(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"), MaxRough);
    }

    // 5. Path Tracing (Real-time denoised reference path tracer toggle + SPP / Bounces).
    const bool bCanPT = SupportsPathTracing();
    const int32 EffectivePT = bCanPT ? PathTracing : 0;
    if (World)
    {
        if (UGameViewportClient* Viewport = World->GetGameViewport())
        {
            Viewport->EngineShowFlags.SetPathTracing(EffectivePT > 0);
        }
    }
    if (EffectivePT > 0)
    {
        static constexpr int32 SppTable[] = { 16, 16, 32, 64, 128 };
        static constexpr int32 BounceTable[] = { 4, 4, 8, 12, 16 };
        SetCVarInt(TEXT("r.PathTracing.SamplesPerPixel"), SppTable[FMath::Clamp(EffectivePT, 1, 4)]);
        SetCVarInt(TEXT("r.PathTracing.MaxBounces"), BounceTable[FMath::Clamp(EffectivePT, 1, 4)]);
        SetCVarInt(TEXT("r.PathTracing.Denoiser"), 1);
        SetCVarInt(TEXT("r.PathTracing.ProgressDisplay"), 0);
    }

    UE_LOG(LogModArena, Display, TEXT("GRAPHICS applied mode=%d res=%dx%d vsync=%d cap=%d scale=%d%% aa=%d preset=%d rt=%d(hw=%d) pt=%d(hw=%d)"),
        WindowMode, ResX, ResY, int32(bVSync), FrameRateCap, RenderScalePct, AntiAliasing,
        OverallQuality, EffectiveRT, int32(bCanRT), EffectivePT, int32(bCanPT));
#endif
}

void FArenaGraphicsSettings::AutoDetect()
{
    ResetDefaults();
#if !UE_SERVER
    if (GEngine && FApp::CanEverRender() && !GUsingNullRHI)
    {
        if (UGameUserSettings* GUS = GEngine->GetGameUserSettings())
        {
            const FIntPoint Desktop = GUS->GetDesktopResolution();
            if (Desktop.X >= 1280 && Desktop.Y >= 720)
            {
                ResX = Desktop.X;
                ResY = Desktop.Y;
            }
            if (SupportsHardwareRayTracing())
            {
                ApplyPreset(3); // Epic on RT-capable GPU
                RayTracing = 2; // Medium HWRT balanced default
            }
            else
            {
                ApplyPreset(2); // High Software Lumen default
                RayTracing = 0;
            }
            PathTracing = 0;
        }
    }
#endif
    Sanitize();
}

FString FArenaGraphicsSettings::QualityLabel(int32 Tier)
{
    static constexpr const TCHAR* Labels[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic"), TEXT("Custom") };
    return Labels[FMath::Clamp(Tier, 0, 5)];
}

FString FArenaGraphicsSettings::WindowModeLabel(int32 Mode)
{
    return Mode == 0 ? TEXT("Fullscreen") : Mode == 2 ? TEXT("Windowed") : TEXT("Borderless");
}

FString FArenaGraphicsSettings::FrameCapLabel(int32 Cap)
{
    return Cap <= 0 ? FString(TEXT("Unlimited")) : FString::Printf(TEXT("%d FPS"), Cap);
}

FString FArenaGraphicsSettings::AntiAliasingLabel(int32 Mode)
{
    static constexpr const TCHAR* Labels[] = { TEXT("Off"), TEXT("FXAA"), TEXT("TAA"), TEXT("TSR") };
    return Labels[FMath::Clamp(Mode, 0, 3)];
}

FString FArenaGraphicsSettings::MotionBlurLabel(int32 Level)
{
    static constexpr const TCHAR* Labels[] = { TEXT("Off"), TEXT("Low"), TEXT("Medium"), TEXT("High") };
    return Labels[FMath::Clamp(Level, 0, 3)];
}

FString FArenaGraphicsSettings::RayTracingLabel(int32 Level)
{
    if (!SupportsHardwareRayTracing() && Level == 0) return TEXT("Off (No HWRT)");
    static constexpr const TCHAR* Labels[] = { TEXT("Off"), TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
    return Labels[FMath::Clamp(Level, 0, 4)];
}

FString FArenaGraphicsSettings::PathTracingLabel(int32 Level)
{
    if (!SupportsPathTracing() && Level == 0) return TEXT("Off (Unavailable)");
    static constexpr const TCHAR* Labels[] = { TEXT("Off"), TEXT("Low (16 spp)"), TEXT("Medium (32 spp)"), TEXT("High (64 spp)"), TEXT("Ultra (128 spp)") };
    return Labels[FMath::Clamp(Level, 0, 4)];
}

const TCHAR* FArenaGraphicsSettings::OptionName(int32 Index)
{
    static constexpr const TCHAR* Names[OptionCount] = {
        TEXT("Window mode"),
        TEXT("Resolution"),
        TEXT("VSync"),
        TEXT("Frame rate limit"),
        TEXT("Render scale"),
        TEXT("Anti-aliasing"),
        TEXT("Field of view"),
        TEXT("Motion blur"),
        TEXT("Overall preset"),
        TEXT("FPS & ping HUD"),
        TEXT("Ray tracing (HWRT)"),
        TEXT("Path tracing"),
        TEXT("Global illumination"),
        TEXT("Reflections"),
        TEXT("Shadows"),
        TEXT("Texture quality"),
        TEXT("Effects quality"),
        TEXT("Post-processing"),
        TEXT("View distance"),
        TEXT("Music & announcer")
    };
    return Names[FMath::Clamp(Index, 0, OptionCount - 1)];
}

const TCHAR* FArenaGraphicsSettings::OptionDescription(int32 Index)
{
    static constexpr const TCHAR* Desc[OptionCount] = {
        TEXT("Switch between exclusive Fullscreen, Borderless Window, and resizable Windowed mode."),
        TEXT("Display output resolution. Higher resolutions sharpen distant targets at higher GPU cost."),
        TEXT("Synchronize frames to monitor refresh to eliminate tearing (adds slight input latency)."),
        TEXT("Cap maximum frame rate to stabilize frametimes or reduce GPU heat and fan noise."),
        TEXT("Internal 3D rendering resolution percentage. TSR upscales smoothly below 100%."),
        TEXT("Edge smoothing method. TSR delivers sharpest motion stability and sub-native upscaling."),
        TEXT("Horizontal camera field of view (Mode Default uses each ruleset's tuned FOV)."),
        TEXT("Camera motion blur during fast turns. Off is recommended for competitive arena clarity."),
        TEXT("Master scalability preset updating GI, Reflections, Shadows, Textures, Effects, and View Distance."),
        TEXT("Show live FPS, frame time (ms), and network ping in the upper-right HUD corner."),
        TEXT("Hardware Ray Traced Lumen GI, RT Shadows, and Hit-Lighting Reflections (DX12 RT GPU required)."),
        TEXT("Reference Path Tracer with denoiser. Overrides Lumen lighting; heavy GPU load for cinematic visuals."),
        TEXT("Lumen dynamic global illumination bounce resolution and indirect lighting stability."),
        TEXT("Lumen glossy and metallic reflection precision across wet concrete, pipes, and chrome weapons."),
        TEXT("Virtual Shadow Maps and dynamic contact shadow sharpness across arena architecture."),
        TEXT("Surface texture mip streaming budget and anisotropic sharpness."),
        TEXT("Particle density, explosion volumetric quality, and Niagara impact detail."),
        TEXT("Bloom, ambient occlusion, tone-mapping, and exposure fidelity."),
        TEXT("Mesh LOD distance and environmental detail draw range across large arenas."),
        TEXT("Control the 136 BPM industrial combat music loop and PA-radio Arena Voice Announcer.")
    };
    return Desc[FMath::Clamp(Index, 0, OptionCount - 1)];
}

FString FArenaGraphicsSettings::OptionValue(int32 Index) const
{
    switch (Index)
    {
    case 0:  return WindowModeLabel(WindowMode);
    case 1:  return FString::Printf(TEXT("%d x %d"), ResX, ResY);
    case 2:  return bVSync ? TEXT("On") : TEXT("Off");
    case 3:  return FrameCapLabel(FrameRateCap);
    case 4:  return RenderScalePct == 100 ? FString(TEXT("100% Native")) : FString::Printf(TEXT("%d%%"), RenderScalePct);
    case 5:  return AntiAliasingLabel(AntiAliasing);
    case 6:  return FovDeg <= 0 ? FString(TEXT("Mode default")) : FString::Printf(TEXT("%d deg"), FovDeg);
    case 7:  return MotionBlurLabel(MotionBlur);
    case 8:  return QualityLabel(OverallQuality);
    case 9:  return bShowStatsHUD ? TEXT("On") : TEXT("Off");
    case 10: return RayTracingLabel(RayTracing);
    case 11: return PathTracingLabel(PathTracing);
    case 12: return QualityLabel(GlobalIllumination);
    case 13: return QualityLabel(Reflections);
    case 14: return QualityLabel(Shadows);
    case 15: return QualityLabel(Textures);
    case 16: return QualityLabel(Effects);
    case 17: return QualityLabel(PostProcessing);
    case 18: return QualityLabel(ViewDistance);
    case 19: {
        static constexpr const TCHAR* MixLabels[] = { TEXT("Music + Voice"), TEXT("Loud Music"), TEXT("Voice only"), TEXT("Music only"), TEXT("SFX only") };
        return MixLabels[FMath::Clamp(AudioMixPreset, 0, 4)];
    }
    default: return FString();
    }
}

void FArenaGraphicsSettings::CycleOption(int32 Index, int32 Direction)
{
    const int32 Step = Direction < 0 ? -1 : 1;
    switch (Index)
    {
    case 0: WindowMode = (WindowMode + 3 + Step) % 3; break;
    case 1: {
        const TArray<FIntPoint> Modes = AvailableResolutions();
        if (!Modes.IsEmpty())
        {
            int32 Found = Modes.IndexOfByKey(FIntPoint(ResX, ResY));
            if (Found == INDEX_NONE)
            {
                Found = 0;
                int32 BestDist = MAX_int32;
                for (int32 I = 0; I < Modes.Num(); ++I)
                {
                    const int32 D = FMath::Abs(Modes[I].X - ResX) + FMath::Abs(Modes[I].Y - ResY);
                    if (D < BestDist) { BestDist = D; Found = I; }
                }
            }
            const FIntPoint Next = Modes[(Found + Modes.Num() + Step) % Modes.Num()];
            ResX = Next.X;
            ResY = Next.Y;
        }
        break;
    }
    case 2: bVSync = !bVSync; break;
    case 3: FrameRateCap = CycleStep(FrameRateCap, FrameCapSteps, UE_ARRAY_COUNT(FrameCapSteps), Step); break;
    case 4: RenderScalePct = CycleStep(RenderScalePct, RenderScaleSteps, UE_ARRAY_COUNT(RenderScaleSteps), Step); break;
    case 5: AntiAliasing = (AntiAliasing + 4 + Step) % 4; break;
    case 6: FovDeg = CycleStep(FovDeg, FovSteps, UE_ARRAY_COUNT(FovSteps), Step); break;
    case 7: MotionBlur = (MotionBlur + 4 + Step) % 4; break;
    case 8: {
        const int32 NextPreset = OverallQuality >= 5 ? (Step > 0 ? 0 : 4) : (OverallQuality + 5 + Step) % 5;
        ApplyPreset(NextPreset);
        break;
    }
    case 9:  bShowStatsHUD = !bShowStatsHUD; break;
    case 10:
        RayTracing = SupportsHardwareRayTracing() ? (RayTracing + 5 + Step) % 5 : 0;
        break;
    case 11:
        PathTracing = SupportsPathTracing() ? (PathTracing + 5 + Step) % 5 : 0;
        break;
    case 12: GlobalIllumination = (GlobalIllumination + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 13: Reflections = (Reflections + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 14: Shadows = (Shadows + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 15: Textures = (Textures + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 16: Effects = (Effects + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 17: PostProcessing = (PostProcessing + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 18: ViewDistance = (ViewDistance + 5 + Step) % 5; RefreshOverallFromParts(); break;
    case 19: AudioMixPreset = (AudioMixPreset + 5 + Step) % 5; break;
    default: break;
    }
    Sanitize();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGraphicsSettingsTest, "ModArena.Settings.Graphics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaGraphicsSettingsTest::RunTest(const FString&)
{
    FArenaGraphicsSettings G;
    G.ResetDefaults();
    TestEqual(TEXT("Default overall preset is High (2)"), G.OverallQuality, 2);
    TestEqual(TEXT("Default window mode is Borderless (1)"), G.WindowMode, 1);
    TestEqual(TEXT("Default render scale is 100%"), G.RenderScalePct, 100);
    TestEqual(TEXT("Default AA is TSR (3)"), G.AntiAliasing, 3);
    TestEqual(TEXT("Default RT is Off (0)"), G.RayTracing, 0);
    TestEqual(TEXT("Default PT is Off (0)"), G.PathTracing, 0);

    // Master preset updates all scalability sub-tiers cleanly.
    G.ApplyPreset(4);
    TestEqual(TEXT("Cinematic preset updates Shadows"), G.Shadows, 4);
    TestEqual(TEXT("Cinematic preset updates GI"), G.GlobalIllumination, 4);
    TestEqual(TEXT("Cinematic preset updates Reflections"), G.Reflections, 4);
    TestEqual(TEXT("Cinematic preset updates Textures"), G.Textures, 4);

    // Individual override flips OverallQuality to Custom (5).
    G.CycleOption(14, -1); // Shadows -> 3
    TestEqual(TEXT("Shadows stepped down to Epic (3)"), G.Shadows, 3);
    TestEqual(TEXT("Overall preset switches to Custom (5)"), G.OverallQuality, 5);
    TestEqual(TEXT("Custom overall label"), G.OptionValue(8), FString(TEXT("Custom")));

    // Resolution list is non-empty and sorted ascending.
    const TArray<FIntPoint> Modes = FArenaGraphicsSettings::AvailableResolutions();
    TestTrue(TEXT("Available resolutions list is populated"), Modes.Num() >= 1);
    for (int32 I = 1; I < Modes.Num(); ++I)
    {
        TestTrue(TEXT("Resolutions sorted ascending"), Modes[I - 1].X <= Modes[I].X);
    }

    // Window mode, VSync, Frame Cap, Render Scale, AA, FOV cycle cleanly without out-of-range values.
    G.CycleOption(0, 1);
    TestEqual(TEXT("Borderless -> Windowed"), G.WindowMode, 2);
    G.CycleOption(2, 1);
    TestTrue(TEXT("VSync toggled on"), G.bVSync);
    G.CycleOption(3, 1);
    TestEqual(TEXT("Frame cap Unlimited -> 60 FPS"), G.FrameRateCap, 60);
    G.CycleOption(4, -1);
    TestEqual(TEXT("Render scale 100% -> 85%"), G.RenderScalePct, 85);
    G.CycleOption(6, 1);
    TestEqual(TEXT("FOV default -> 85 deg"), G.FovDeg, 85);

    // Every option has non-empty label, value, and description.
    for (int32 I = 0; I < FArenaGraphicsSettings::OptionCount; ++I)
    {
        TestFalse(FString::Printf(TEXT("Option %d name"), I), FString(FArenaGraphicsSettings::OptionName(I)).IsEmpty());
        TestFalse(FString::Printf(TEXT("Option %d value"), I), G.OptionValue(I).IsEmpty());
        TestFalse(FString::Printf(TEXT("Option %d description"), I), FString(FArenaGraphicsSettings::OptionDescription(I)).IsEmpty());
    }

    // ApplyToEngine is safe under headless/nullrhi and never crashes.
    G.ApplyToEngine(nullptr, false);
    return !HasAnyErrors();
}
#endif
