#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ArenaBindings.h"
#include "ArenaEnhancedInput.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;
class APlayerController;

UENUM()
enum class EArenaInputLayer : uint8
{
    Gameplay = 0,
    Spectator,
    Lobby,
    Shop,
    ClassMenu,
    Pause
};

struct MODARENA_API FArenaGameplayInputSample
{
    float MoveForward = 0.f;
    float MoveRight = 0.f;
    FVector2D GamepadLook = FVector2D::ZeroVector;
    bool bJumpPressed = false;
    bool bJumpHeld = false;
    bool bPrimaryHeld = false;
    bool bSecondaryPressed = false;
    bool bSecondaryHeld = false;
    bool bUtilityPressed = false;
    bool bGrapplePressed = false;
    bool bGrappleHeld = false;
};

/**
 * Unreal Enhanced Input router owned by AArenaPlayerController.
 * Manages priority UInputMappingContexts (Gameplay, Spectator, Lobby, Shop,
 * ClassMenu, Pause), live FArenaBindings synchronization, gamepad support,
 * and modal held-click leak suppression.
 */
UCLASS()
class MODARENA_API UArenaInputRouter : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MoveForward;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MoveBackward;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MoveRight;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MoveLeft;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_GamepadMove;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_GamepadLook;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Jump;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_PrimaryFire;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_SecondaryAim;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Utility;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Grapple;
    UPROPERTY(Transient) TObjectPtr<UInputAction> IA_PauseMenu;

    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Gameplay;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Spectator;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Lobby;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Shop;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_ClassMenu;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Pause;

    void Initialize();
    void BindToInputComponent(UEnhancedInputComponent* InputComp);
    void RebuildBindings(APlayerController* PC, const FArenaBindings& Bindings);
    void SetActiveLayer(APlayerController* PC, EArenaInputLayer NewLayer);

    EArenaInputLayer GetActiveLayer() const { return ActiveLayer; }
    bool IsPrimaryReleasePending() const { return bRequirePrimaryRelease; }

    // Samples the current frame's Enhanced Input actions (keyboard/mouse + gamepad)
    // and enforces held-click leak suppression after modal dismissal.
    FArenaGameplayInputSample SampleGameplay(APlayerController* PC, const FArenaBindings& Bindings);

    static int32 LayerPriority(EArenaInputLayer Layer);
    UInputMappingContext* ContextForLayer(EArenaInputLayer Layer) const;

private:
    bool bInitialized = false;
    EArenaInputLayer ActiveLayer = EArenaInputLayer::Gameplay;
    bool bRequirePrimaryRelease = false;
    bool bPrevJumpHeld = false;
    bool bPrevSecondaryHeld = false;
    bool bPrevUtilityHeld = false;
    bool bPrevGrappleHeld = false;
    uint32 LastBindingsHash = 0;

    // Live EnhancedInput callback state (updated via UEnhancedInputComponent::BindAction).
    bool bActionForward = false;
    bool bActionBackward = false;
    bool bActionRight = false;
    bool bActionLeft = false;
    bool bActionJump = false;
    bool bActionPrimary = false;
    bool bActionSecondary = false;
    bool bActionUtility = false;
    bool bActionGrapple = false;
    FVector2D ActionGamepadMove = FVector2D::ZeroVector;
    FVector2D ActionGamepadLook = FVector2D::ZeroVector;

    static uint32 ComputeBindingsHash(const FArenaBindings& Bindings);
};
