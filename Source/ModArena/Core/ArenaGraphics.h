#pragma once

#include "CoreMinimal.h"

class UWorld;

/**
 * Full-featured, persistent display, scalability, hardware ray tracing, and
 * path tracing settings for ModArena.
 */
struct MODARENA_API FArenaGraphicsSettings
{
    // Display
    int32 WindowMode = 1;       // 0 = Fullscreen, 1 = Borderless Window, 2 = Windowed
    int32 ResX = 1920;
    int32 ResY = 1080;
    bool bVSync = false;
    int32 FrameRateCap = 0;     // 0 = Unlimited, else 60 / 120 / 144 / 165 / 240 / 360
    int32 RenderScalePct = 100; // 50, 67, 75, 85, 100, 125, 150
    int32 AntiAliasing = 3;     // 0 = Off, 1 = FXAA, 2 = TAA, 3 = TSR
    int32 MotionBlur = 0;       // 0 = Off, 1 = Low, 2 = Medium, 3 = High
    int32 FovDeg = 0;           // 0 = Mode Default, else 85..120 in steps of 5

    // Overall Preset (0=Low, 1=Medium, 2=High, 3=Epic, 4=Cinematic, 5=Custom)
    int32 OverallQuality = 2;

    // Ray Tracing & Path Tracing (0=Off, 1=Low, 2=Medium, 3=High, 4=Epic/Ultra)
    int32 RayTracing = 0;
    int32 PathTracing = 0;

    // Individual Scalability Tiers (0=Low, 1=Medium, 2=High, 3=Epic, 4=Cinematic)
    int32 GlobalIllumination = 2;
    int32 Reflections = 2;
    int32 Shadows = 2;
    int32 Textures = 3;
    int32 Effects = 2;
    int32 PostProcessing = 2;
    int32 ViewDistance = 2;

    // Telemetry & Combat Audio Mix
    bool bShowStatsHUD = false; // Live FPS / Frametime / Ping corner overlay
    int32 AudioMixPreset = 0;   // 0=Music+Voice, 1=Loud Music+Voice, 2=Voice only, 3=Music only, 4=SFX only

    float MusicVolumeScale() const { return AudioMixPreset == 0 ? 0.35f : AudioMixPreset == 1 ? 0.65f : AudioMixPreset == 3 ? 0.45f : 0.f; }
    bool AnnouncerEnabled() const { return AudioMixPreset == 0 || AudioMixPreset == 1 || AudioMixPreset == 2; }

    void ResetDefaults();
    void ApplyPreset(int32 PresetLevel);
    void RefreshOverallFromParts();
    void Sanitize();

    void LoadFromDisk();
    void SaveToDisk() const;
    void SyncFromGameUserSettings();
    void ApplyToEngine(UWorld* World, bool bApplyDisplayMode = true) const;
    void AutoDetect();

    bool operator==(const FArenaGraphicsSettings& Other) const;
    bool operator!=(const FArenaGraphicsSettings& Other) const { return !(*this == Other); }

    // Hardware capability queries (safe on dedicated servers and -nullrhi).
    static bool SupportsHardwareRayTracing();
    static bool SupportsPathTracing();
    static TArray<FIntPoint> AvailableResolutions();
    static FString HardwareStatusSummary();

    // Formatting helpers for UI rows.
    static FString QualityLabel(int32 Tier);
    static FString WindowModeLabel(int32 Mode);
    static FString FrameCapLabel(int32 Cap);
    static FString AntiAliasingLabel(int32 Mode);
    static FString MotionBlurLabel(int32 Level);
    static FString RayTracingLabel(int32 Level);
    static FString PathTracingLabel(int32 Level);

    // Cycle helpers (Direction = -1 or +1) for UI controls.
    void CycleOption(int32 OptionIndex, int32 Direction);
    FString OptionValue(int32 OptionIndex) const;
    static const TCHAR* OptionName(int32 OptionIndex);
    static const TCHAR* OptionDescription(int32 OptionIndex);
    static constexpr int32 OptionCount = 20;
    static constexpr int32 LeftColumnCount = 10;
};
