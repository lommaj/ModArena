#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/ArenaEnhancedInput.h"
#include "ArenaPlayerController.generated.h"

class UArenaSettingsSubsystem;
class SArenaFrontOverlay;
struct FModBrowser;

/**
 * Dedicated PlayerController for ModArena.
 * Owns UI input focus transitions, spectator view state, and automatic hydration
 * of pawn-facing mirrors from UArenaSettingsSubsystem across death, respawn,
 * spectating, and map travel.
 */
UCLASS()
class MODARENA_API AArenaPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    AArenaPlayerController();

    UPROPERTY(Transient, BlueprintReadOnly, Category="UI")
    bool bUiMenuFocused = false;

    UPROPERTY(Transient)
    TObjectPtr<UArenaInputRouter> InputRouter;

    void ApplyUiInputMode(bool bShowUi, bool bFlushPressedKeys = false);
    void SetInputLayer(EArenaInputLayer Layer);
    void SyncEnhancedBindings(const FArenaBindings& Bindings);
    FArenaGameplayInputSample SampleGameplayInput(const FArenaBindings& Bindings);

    UArenaSettingsSubsystem* GetSettingsSubsystem() const;
    TSharedPtr<FModBrowser> GetOrCreateModBrowser() const;

protected:
    virtual void SetupInputComponent() override;
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    virtual void AcknowledgePossession(APawn* P) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void HydrateRunnerFromSubsystem(APawn* InPawn);
    void PersistRunnerToSubsystem(APawn* InPawn);
    void EnsureSlateOverlay(APawn* InPawn);
    void TeardownSlateOverlay();

    TSharedPtr<SArenaFrontOverlay> SlateFrontOverlay;
    TSharedPtr<class SWidget> SlateOverlayContainer;
};
