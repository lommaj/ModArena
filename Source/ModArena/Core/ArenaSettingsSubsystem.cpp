#include "Core/ArenaSettingsSubsystem.h"
#include "Core/ArenaLog.h"
#include "Core/ArenaRunner.h"
#include "ArenaModBrowser.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace
{
constexpr const TCHAR* SettingsIniSection = TEXT("ModArena.View");
}

void UArenaSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    bSettingsLoadedFromDisk = false;
    UE_LOG(LogModArena, Verbose, TEXT("UArenaSettingsSubsystem initialized"));
}

void UArenaSettingsSubsystem::Deinitialize()
{
    ModBrowser.Reset();
    Listings.Reset();
    Super::Deinitialize();
}

void UArenaSettingsSubsystem::LoadFromDisk()
{
    Bindings.Load();
    BindDraft = Bindings;
    Graphics.LoadFromDisk();
    GraphicsDraft = Graphics;

    GConfig->GetBool(SettingsIniSection, TEXT("Competitive"), View.bCompetitive, GGameUserSettingsIni);
    GConfig->GetBool(SettingsIniSection, TEXT("Contrast"), View.bContrast, GGameUserSettingsIni);
    GConfig->GetBool(SettingsIniSection, TEXT("ContrastReticle"), View.bContrastReticle, GGameUserSettingsIni);
    GConfig->GetBool(SettingsIniSection, TEXT("StableView"), View.bStableView, GGameUserSettingsIni);
    GConfig->GetInt(SettingsIniSection, TEXT("Effects"), View.EffectsPreset, GGameUserSettingsIni);
    GConfig->GetInt(SettingsIniSection, TEXT("GorePreset"), View.GorePreset, GGameUserSettingsIni);
    GConfig->GetInt(SettingsIniSection, TEXT("ReticleStyle"), View.ReticleStyle, GGameUserSettingsIni);
    GConfig->GetInt(SettingsIniSection, TEXT("ReticleColor"), View.ReticleColor, GGameUserSettingsIni);
    GConfig->GetBool(SettingsIniSection, TEXT("ShowCGaz"), View.bShowCGaz, GGameUserSettingsIni);
    GConfig->GetFloat(SettingsIniSection, TEXT("Volume"), View.Volume, GGameUserSettingsIni);
    GConfig->GetBool(SettingsIniSection, TEXT("Field"), View.bFieldCamera, GGameUserSettingsIni);
    GConfig->GetBool(SettingsIniSection, TEXT("InvertPitch"), View.bInvertPitch, GGameUserSettingsIni);
    GConfig->GetFloat(SettingsIniSection, TEXT("Sensitivity"), View.LookScale, GGameUserSettingsIni);
    GConfig->GetFloat(SettingsIniSection, TEXT("Fov"), View.PlayerFov, GGameUserSettingsIni);

    View.EffectsPreset = FMath::Clamp(View.EffectsPreset, 0, 3);
    View.GorePreset = FMath::Clamp(View.GorePreset, 0, 3);
    View.ReticleStyle = FMath::Clamp(View.ReticleStyle, 0, 4);
    View.ReticleColor = FMath::Clamp(View.ReticleColor, 0, 4);
    View.bReduced = (View.EffectsPreset == 0);
    View.Volume = FMath::IsFinite(View.Volume) ? FMath::Clamp(View.Volume, 0.f, 1.f) : 0.8f;
    if (!FMath::IsFinite(View.LookScale)) View.LookScale = 1.7f;
    View.LookScale = FMath::Clamp(View.LookScale, 0.1f, 5.f);
    if (!FMath::IsFinite(View.PlayerFov) || View.PlayerFov < 80.f || View.PlayerFov > 125.f) View.PlayerFov = 0.f;

    bSettingsLoadedFromDisk = true;
}

void UArenaSettingsSubsystem::SaveToDisk() const
{
    if (FParse::Param(FCommandLine::Get(), TEXT("ArenaTest"))) return;
    GConfig->SetBool(SettingsIniSection, TEXT("Field"), View.bFieldCamera, GGameUserSettingsIni);
    GConfig->SetBool(SettingsIniSection, TEXT("Contrast"), View.bContrast, GGameUserSettingsIni);
    GConfig->SetBool(SettingsIniSection, TEXT("ContrastReticle"), View.bContrastReticle, GGameUserSettingsIni);
    GConfig->SetBool(SettingsIniSection, TEXT("StableView"), View.bStableView, GGameUserSettingsIni);
    GConfig->SetInt(SettingsIniSection, TEXT("Effects"), View.EffectsPreset, GGameUserSettingsIni);
    GConfig->SetInt(SettingsIniSection, TEXT("GorePreset"), View.GorePreset, GGameUserSettingsIni);
    GConfig->SetInt(SettingsIniSection, TEXT("ReticleStyle"), View.ReticleStyle, GGameUserSettingsIni);
    GConfig->SetInt(SettingsIniSection, TEXT("ReticleColor"), View.ReticleColor, GGameUserSettingsIni);
    GConfig->SetBool(SettingsIniSection, TEXT("ShowCGaz"), View.bShowCGaz, GGameUserSettingsIni);
    GConfig->SetFloat(SettingsIniSection, TEXT("Volume"), View.Volume, GGameUserSettingsIni);
    GConfig->SetBool(SettingsIniSection, TEXT("Competitive"), View.bCompetitive, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void UArenaSettingsSubsystem::SaveBindings(const FArenaBindings& NewBindings)
{
    Bindings = NewBindings;
    BindDraft = NewBindings;
    Bindings.Save();
}

void UArenaSettingsSubsystem::SaveGraphics(const FArenaGraphicsSettings& NewGraphics, UWorld* World)
{
    Graphics = NewGraphics;
    Graphics.Sanitize();
    GraphicsDraft = Graphics;
    Graphics.SaveToDisk();
    Graphics.ApplyToEngine(World, true);
}

TSharedPtr<FModBrowser> UArenaSettingsSubsystem::EnsureModBrowser()
{
    if (!ModBrowser)
    {
        ModBrowser = MakeShared<FModBrowser>();
    }
    return ModBrowser;
}

void UArenaSettingsSubsystem::SyncFromRunner(const AArenaRunner& Runner)
{
    View.bFieldCamera = Runner.bFieldCamera;
    View.bContrast = Runner.bContrast;
    View.bContrastReticle = Runner.bContrastReticle;
    View.bReduced = Runner.bReduced;
    View.bStableView = Runner.bStableView;
    View.bCleanView = Runner.bCleanView;
    View.bInvertPitch = Runner.bInvertPitch;
    View.bCompetitive = Runner.bCompetitive;
    View.EffectsPreset = Runner.EffectsPreset;
    View.GorePreset = Runner.GorePreset;
    View.ReticleStyle = Runner.ReticleStyle;
    View.ReticleColor = Runner.ReticleColor;
    View.bShowCGaz = Runner.bShowCGaz;
    View.Volume = Runner.Volume;
    View.LookScale = Runner.LookScale;
    View.PlayerFov = Runner.PlayerFov;
    Bindings = Runner.Bindings;
    BindDraft = Runner.BindDraft;
    Graphics = Runner.Graphics;
    GraphicsDraft = Runner.GraphicsDraft;
    if (Runner.ModBrowser)
    {
        ModBrowser = Runner.ModBrowser;
    }
    ModIndex = Runner.ModIndex;
    Listings = Runner.Listings;
    ChosenPort = Runner.ChosenPort;
    LocalPort = Runner.LocalPort;
}

void UArenaSettingsSubsystem::ApplyToRunner(AArenaRunner& Runner, bool bTestMode)
{
    if (!bTestMode)
    {
        LoadFromDisk();
        Runner.Bindings = Bindings;
        Runner.BindDraft = BindDraft;
        Runner.Graphics = Graphics;
        Runner.GraphicsDraft = GraphicsDraft;
        Runner.bCompetitive = View.bCompetitive;
        Runner.bContrast = View.bContrast;
        Runner.bContrastReticle = View.bContrastReticle;
        Runner.bStableView = View.bStableView;
        Runner.EffectsPreset = View.EffectsPreset;
        Runner.GorePreset = View.GorePreset;
        Runner.ReticleStyle = View.ReticleStyle;
        Runner.ReticleColor = View.ReticleColor;
        Runner.bShowCGaz = View.bShowCGaz;
        Runner.bReduced = View.bReduced;
        Runner.Volume = View.Volume;
        Runner.bInvertPitch = View.bInvertPitch;
        Runner.LookScale = View.LookScale;
        Runner.PlayerFov = View.PlayerFov;
        Runner.bFieldCamera = View.bFieldCamera;
    }
    if (ModBrowser)
    {
        Runner.ModBrowser = ModBrowser;
        Runner.ModIndex = ModIndex;
    }
    if (!Listings.IsEmpty())
    {
        Runner.Listings = Listings;
        Runner.ChosenPort = ChosenPort;
    }
    Runner.LocalPort = LocalPort;
}

void UArenaSettingsSubsystem::UpdateListings(const TArray<FArenaServerListing>& InListings, int32 InChosenPort)
{
    Listings = InListings;
    ChosenPort = InChosenPort;
}

void UArenaSettingsSubsystem::ResetTransientSessionState()
{
    Listings.Reset();
    ChosenPort = 0;
    LastFrontPage = 0;
    LastFrontRow = 0;
}
