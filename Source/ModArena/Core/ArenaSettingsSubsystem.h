#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ArenaBindings.h"
#include "Core/ArenaGraphics.h"
#include "ArenaSettingsSubsystem.generated.h"

struct FModBrowser;
class AArenaRunner;

struct MODARENA_API FArenaServerListing
{
    int32 Port = 0;
    FString Map, Profile, Mode, Score, Population, Problem, Hash;
    int32 Mask = 0;
};

struct MODARENA_API FArenaViewSettings
{
    bool bFieldCamera = true;
    bool bContrast = false;
    bool bContrastReticle = false;
    bool bReduced = false;
    bool bStableView = false;
    bool bCleanView = false;
    bool bInvertPitch = false;
    bool bCompetitive = false;
    int32 EffectsPreset = 1;
    int32 GorePreset = 2;
    int32 ReticleStyle = 0;
    int32 ReticleColor = 0;
    bool bShowCGaz = false;
    float Volume = 0.8f;
    float LookScale = 1.7f;
    float PlayerFov = 0.f;
};

/**
 * Pawn-independent owner of client settings, rebindable controls, local server
 * listings, and FModBrowser sessions. Survives death, respawn, spectating, and
 * seamless/non-seamless map travel across the GameInstance lifetime.
 */
UCLASS()
class MODARENA_API UArenaSettingsSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    FArenaViewSettings View;
    FArenaBindings Bindings;
    FArenaBindings BindDraft;
    FArenaGraphicsSettings Graphics;
    FArenaGraphicsSettings GraphicsDraft;
    bool bSettingsLoadedFromDisk = false;

    TSharedPtr<FModBrowser> ModBrowser;
    int32 ModIndex = 0;

    TArray<FArenaServerListing> Listings;
    int32 ChosenPort = 0;
    int32 LocalPort = 17866;

    // Last persistent menu page/row for seamless return across travel.
    int32 LastFrontPage = 0;
    int32 LastFrontRow = 0;

    void LoadFromDisk();
    void SaveToDisk() const;
    void SaveBindings(const FArenaBindings& NewBindings);
    void SaveGraphics(const FArenaGraphicsSettings& NewGraphics, UWorld* World);

    TSharedPtr<FModBrowser> EnsureModBrowser();
    void SyncFromRunner(const AArenaRunner& Runner);
    void ApplyToRunner(AArenaRunner& Runner, bool bTestMode);
    void UpdateListings(const TArray<FArenaServerListing>& InListings, int32 InChosenPort);
    void ResetTransientSessionState();
};
