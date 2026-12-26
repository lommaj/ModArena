#include "Core/ArenaEnhancedInput.h"
#include "Core/ArenaLog.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"

namespace
{
UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
    UInputAction* Action = NewObject<UInputAction>(Outer, Name);
    Action->ValueType = Type;
    Action->bConsumeInput = false;
    return Action;
}
}

void UArenaInputRouter::Initialize()
{
    if (bInitialized) return;
    bInitialized = true;

    IA_MoveForward  = MakeAction(this, TEXT("IA_ModArena_MoveForward"),  EInputActionValueType::Boolean);
    IA_MoveBackward = MakeAction(this, TEXT("IA_ModArena_MoveBackward"), EInputActionValueType::Boolean);
    IA_MoveRight    = MakeAction(this, TEXT("IA_ModArena_MoveRight"),    EInputActionValueType::Boolean);
    IA_MoveLeft     = MakeAction(this, TEXT("IA_ModArena_MoveLeft"),     EInputActionValueType::Boolean);
    IA_GamepadMove  = MakeAction(this, TEXT("IA_ModArena_GamepadMove"),  EInputActionValueType::Axis2D);
    IA_GamepadLook  = MakeAction(this, TEXT("IA_ModArena_GamepadLook"),  EInputActionValueType::Axis2D);
    IA_Jump         = MakeAction(this, TEXT("IA_ModArena_Jump"),         EInputActionValueType::Boolean);
    IA_PrimaryFire  = MakeAction(this, TEXT("IA_ModArena_PrimaryFire"),  EInputActionValueType::Boolean);
    IA_SecondaryAim = MakeAction(this, TEXT("IA_ModArena_SecondaryAim"), EInputActionValueType::Boolean);
    IA_Utility      = MakeAction(this, TEXT("IA_ModArena_Utility"),      EInputActionValueType::Boolean);
    IA_Grapple      = MakeAction(this, TEXT("IA_ModArena_Grapple"),      EInputActionValueType::Boolean);
    IA_PauseMenu    = MakeAction(this, TEXT("IA_ModArena_PauseMenu"),    EInputActionValueType::Boolean);

    IMC_Gameplay  = NewObject<UInputMappingContext>(this, TEXT("IMC_ModArena_Gameplay"));
    IMC_Spectator = NewObject<UInputMappingContext>(this, TEXT("IMC_ModArena_Spectator"));
    IMC_Lobby     = NewObject<UInputMappingContext>(this, TEXT("IMC_ModArena_Lobby"));
    IMC_Shop      = NewObject<UInputMappingContext>(this, TEXT("IMC_ModArena_Shop"));
    IMC_ClassMenu = NewObject<UInputMappingContext>(this, TEXT("IMC_ModArena_ClassMenu"));
    IMC_Pause     = NewObject<UInputMappingContext>(this, TEXT("IMC_ModArena_Pause"));

    // Modal contexts bind Escape/F10 cleanly at higher priorities.
    IMC_Lobby->MapKey(IA_PauseMenu, EKeys::Escape);
    IMC_Pause->MapKey(IA_PauseMenu, EKeys::Escape);
    IMC_Pause->MapKey(IA_PauseMenu, EKeys::F10);
    IMC_Shop->MapKey(IA_PauseMenu, EKeys::Escape);
    IMC_ClassMenu->MapKey(IA_PauseMenu, EKeys::Escape);
    IMC_Spectator->MapKey(IA_PauseMenu, EKeys::Escape);

    // Populate default gameplay bindings immediately.
    RebuildBindings(nullptr, FArenaBindings());
}

void UArenaInputRouter::BindToInputComponent(UEnhancedInputComponent* InputComp)
{
    if (!InputComp) return;
    Initialize();

    auto BindBool = [InputComp](UInputAction* Action, bool& Flag)
    {
        if (!Action) return;
        InputComp->BindActionValueLambda(Action, ETriggerEvent::Started,   [&Flag](const FInputActionValue&) { Flag = true; });
        InputComp->BindActionValueLambda(Action, ETriggerEvent::Triggered, [&Flag](const FInputActionValue&) { Flag = true; });
        InputComp->BindActionValueLambda(Action, ETriggerEvent::Completed, [&Flag](const FInputActionValue&) { Flag = false; });
        InputComp->BindActionValueLambda(Action, ETriggerEvent::Canceled,  [&Flag](const FInputActionValue&) { Flag = false; });
    };

    BindBool(IA_MoveForward,  bActionForward);
    BindBool(IA_MoveBackward, bActionBackward);
    BindBool(IA_MoveRight,    bActionRight);
    BindBool(IA_MoveLeft,     bActionLeft);
    BindBool(IA_Jump,         bActionJump);
    BindBool(IA_PrimaryFire,  bActionPrimary);
    BindBool(IA_SecondaryAim, bActionSecondary);
    BindBool(IA_Utility,      bActionUtility);
    BindBool(IA_Grapple,      bActionGrapple);

    if (IA_GamepadMove)
    {
        InputComp->BindActionValueLambda(IA_GamepadMove, ETriggerEvent::Triggered, [this](const FInputActionValue& V) { ActionGamepadMove = V.Get<FVector2D>(); });
        InputComp->BindActionValueLambda(IA_GamepadMove, ETriggerEvent::Completed, [this](const FInputActionValue&) { ActionGamepadMove = FVector2D::ZeroVector; });
    }
    if (IA_GamepadLook)
    {
        InputComp->BindActionValueLambda(IA_GamepadLook, ETriggerEvent::Triggered, [this](const FInputActionValue& V) { ActionGamepadLook = V.Get<FVector2D>(); });
        InputComp->BindActionValueLambda(IA_GamepadLook, ETriggerEvent::Completed, [this](const FInputActionValue&) { ActionGamepadLook = FVector2D::ZeroVector; });
    }
}

uint32 UArenaInputRouter::ComputeBindingsHash(const FArenaBindings& Bindings)
{
    uint32 Hash = 2166136261u;
    const FKey Tracked[] = {
        EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::SpaceBar,
        EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::E, EKeys::G, EKeys::Tab
    };
    for (const FKey& K : Tracked)
    {
        Hash = HashCombineFast(Hash, GetTypeHash(Bindings.Key(K)));
    }
    bool bThumbUsed = false;
    for (const FKey& Act : FArenaBindings::Actions())
    {
        if (Bindings.Key(Act) == EKeys::ThumbMouseButton) { bThumbUsed = true; break; }
    }
    Hash = HashCombineFast(Hash, bThumbUsed ? 1u : 0u);
    return Hash;
}

void UArenaInputRouter::RebuildBindings(APlayerController* PC, const FArenaBindings& Bindings)
{
    Initialize();
    if (!IMC_Gameplay) return;

    const uint32 NewHash = ComputeBindingsHash(Bindings);
    if (NewHash == LastBindingsHash && IMC_Gameplay->GetMappings().Num() > 0)
    {
        return;
    }
    LastBindingsHash = NewHash;

    IMC_Gameplay->UnmapAll();

    // User-rebindable keyboard & mouse actions synced directly from FArenaBindings.
    IMC_Gameplay->MapKey(IA_MoveForward,  Bindings.Key(EKeys::W));
    IMC_Gameplay->MapKey(IA_MoveBackward, Bindings.Key(EKeys::S));
    IMC_Gameplay->MapKey(IA_MoveRight,    Bindings.Key(EKeys::D));
    IMC_Gameplay->MapKey(IA_MoveLeft,     Bindings.Key(EKeys::A));
    IMC_Gameplay->MapKey(IA_Jump,         Bindings.Key(EKeys::SpaceBar));
    IMC_Gameplay->MapKey(IA_PrimaryFire,  Bindings.Key(EKeys::LeftMouseButton));
    IMC_Gameplay->MapKey(IA_SecondaryAim, Bindings.Key(EKeys::RightMouseButton));
    IMC_Gameplay->MapKey(IA_Utility,      EKeys::V);
    IMC_Gameplay->MapKey(IA_Grapple,      EKeys::Q);
    {
        bool bThumbUsed = false;
        for (const FKey& Act : FArenaBindings::Actions())
        {
            if (Bindings.Key(Act) == EKeys::ThumbMouseButton) { bThumbUsed = true; break; }
        }
        if (!bThumbUsed)
        {
            IMC_Gameplay->MapKey(IA_Grapple, EKeys::ThumbMouseButton);
        }
    }
    IMC_Gameplay->MapKey(IA_PauseMenu,    EKeys::Escape);
    IMC_Gameplay->MapKey(IA_PauseMenu,    EKeys::F10);

    // Built-in Gamepad support across every mode.
    IMC_Gameplay->MapKey(IA_GamepadMove,  EKeys::Gamepad_Left2D);
    IMC_Gameplay->MapKey(IA_GamepadLook,  EKeys::Gamepad_Right2D);
    IMC_Gameplay->MapKey(IA_Jump,         EKeys::Gamepad_FaceButton_Bottom);
    IMC_Gameplay->MapKey(IA_PrimaryFire,  EKeys::Gamepad_RightTrigger);
    IMC_Gameplay->MapKey(IA_SecondaryAim, EKeys::Gamepad_LeftTrigger);
    IMC_Gameplay->MapKey(IA_Utility,      EKeys::Gamepad_RightShoulder);
    IMC_Gameplay->MapKey(IA_Grapple,      EKeys::Gamepad_LeftShoulder);
    IMC_Gameplay->MapKey(IA_PauseMenu,    EKeys::Gamepad_Special_Right);

    if (PC)
    {
        if (ULocalPlayer* LP = PC->GetLocalPlayer())
        {
            if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                if (!Sub->HasMappingContext(IMC_Gameplay) && ActiveLayer == EArenaInputLayer::Gameplay)
                {
                    Sub->AddMappingContext(IMC_Gameplay, LayerPriority(EArenaInputLayer::Gameplay));
                }
                Sub->RequestRebuildControlMappings();
            }
        }
    }
}

int32 UArenaInputRouter::LayerPriority(EArenaInputLayer Layer)
{
    switch (Layer)
    {
    case EArenaInputLayer::Gameplay:  return 0;
    case EArenaInputLayer::Spectator: return 10;
    case EArenaInputLayer::Lobby:     return 20;
    case EArenaInputLayer::Shop:      return 30;
    case EArenaInputLayer::ClassMenu: return 30;
    case EArenaInputLayer::Pause:     return 40;
    default:                          return 0;
    }
}

UInputMappingContext* UArenaInputRouter::ContextForLayer(EArenaInputLayer Layer) const
{
    switch (Layer)
    {
    case EArenaInputLayer::Gameplay:  return IMC_Gameplay;
    case EArenaInputLayer::Spectator: return IMC_Spectator;
    case EArenaInputLayer::Lobby:     return IMC_Lobby;
    case EArenaInputLayer::Shop:      return IMC_Shop;
    case EArenaInputLayer::ClassMenu: return IMC_ClassMenu;
    case EArenaInputLayer::Pause:     return IMC_Pause;
    default:                          return IMC_Gameplay;
    }
}

void UArenaInputRouter::SetActiveLayer(APlayerController* PC, EArenaInputLayer NewLayer)
{
    Initialize();
    const EArenaInputLayer PrevLayer = ActiveLayer;
    if (PrevLayer == NewLayer && (!PC || !PC->GetLocalPlayer()))
    {
        return;
    }

    // Leaving any modal layer (Lobby, Pause, Shop, ClassMenu) arms the held-click release guard
    // so dismissing a menu/shop/chooser with a click never leaks an accidental weapon discharge.
    const bool bLeavingModal = (PrevLayer != EArenaInputLayer::Gameplay && PrevLayer != EArenaInputLayer::Spectator)
        && (NewLayer == EArenaInputLayer::Gameplay);
    if (bLeavingModal)
    {
        bRequirePrimaryRelease = true;
    }

    ActiveLayer = NewLayer;

    if (NewLayer != EArenaInputLayer::Gameplay)
    {
        bActionForward = bActionBackward = bActionRight = bActionLeft = false;
        bActionJump = bActionPrimary = bActionSecondary = bActionUtility = bActionGrapple = false;
        ActionGamepadMove = FVector2D::ZeroVector;
        ActionGamepadLook = FVector2D::ZeroVector;
    }

    if (PC)
    {
        if (ULocalPlayer* LP = PC->GetLocalPlayer())
        {
            if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                const EArenaInputLayer AllLayers[] = {
                    EArenaInputLayer::Gameplay, EArenaInputLayer::Spectator, EArenaInputLayer::Lobby,
                    EArenaInputLayer::Shop, EArenaInputLayer::ClassMenu, EArenaInputLayer::Pause
                };
                for (EArenaInputLayer L : AllLayers)
                {
                    if (UInputMappingContext* Ctx = ContextForLayer(L))
                    {
                        if (L == NewLayer)
                        {
                            if (!Sub->HasMappingContext(Ctx))
                            {
                                Sub->AddMappingContext(Ctx, LayerPriority(L));
                            }
                        }
                        else if (Sub->HasMappingContext(Ctx))
                        {
                            Sub->RemoveMappingContext(Ctx);
                        }
                    }
                }
            }
        }
    }
}

FArenaGameplayInputSample UArenaInputRouter::SampleGameplay(APlayerController* PC, const FArenaBindings& Bindings)
{
    FArenaGameplayInputSample Sample;
    if (!PC) return Sample;

    Initialize();
    RebuildBindings(PC, Bindings);
    if (ActiveLayer != EArenaInputLayer::Gameplay)
    {
        SetActiveLayer(PC, EArenaInputLayer::Gameplay);
    }

    const UEnhancedPlayerInput* EPI = Cast<UEnhancedPlayerInput>(PC->PlayerInput);
    auto ReadBoolAction = [&](const UInputAction* Action, bool bCallbackState, FKey MappedKey, FKey GamepadKey) -> bool
    {
        if (bCallbackState) return true;
        if (EPI && Action && EPI->GetActionValue(Action).Get<bool>()) return true;
        // Ensures synthetic PlayerController::InputKey proofs are reflected on the exact same tick.
        if (MappedKey.IsValid() && PC->IsInputKeyDown(MappedKey)) return true;
        if (GamepadKey.IsValid() && PC->IsInputKeyDown(GamepadKey)) return true;
        return false;
    };

    const bool bForward   = ReadBoolAction(IA_MoveForward,  bActionForward,   Bindings.Key(EKeys::W), EKeys::Invalid);
    const bool bBackward  = ReadBoolAction(IA_MoveBackward, bActionBackward,  Bindings.Key(EKeys::S), EKeys::Invalid);
    const bool bRight     = ReadBoolAction(IA_MoveRight,    bActionRight,     Bindings.Key(EKeys::D), EKeys::Invalid);
    const bool bLeft      = ReadBoolAction(IA_MoveLeft,     bActionLeft,      Bindings.Key(EKeys::A), EKeys::Invalid);
    const bool bJumpDown  = ReadBoolAction(IA_Jump,         bActionJump,      Bindings.Key(EKeys::SpaceBar), EKeys::Gamepad_FaceButton_Bottom);
    const bool bPrimDown  = ReadBoolAction(IA_PrimaryFire,  bActionPrimary,   Bindings.Key(EKeys::LeftMouseButton), EKeys::Gamepad_RightTrigger);
    const bool bSecDown   = ReadBoolAction(IA_SecondaryAim, bActionSecondary, Bindings.Key(EKeys::RightMouseButton), EKeys::Gamepad_LeftTrigger);
    const bool bUtilDown  = ReadBoolAction(IA_Utility,      bActionUtility,   EKeys::V, EKeys::Gamepad_RightShoulder);
    bool bThumbFree = true;
    for (const FKey& Act : FArenaBindings::Actions())
    {
        if (Bindings.Key(Act) == EKeys::ThumbMouseButton) { bThumbFree = false; break; }
    }
    const bool bGrappleDown = ReadBoolAction(IA_Grapple, bActionGrapple, EKeys::Q, EKeys::Gamepad_LeftShoulder)
        || (bThumbFree && PC->IsInputKeyDown(EKeys::ThumbMouseButton));

    FVector2D StickMove = ActionGamepadMove;
    FVector2D StickLook = ActionGamepadLook;
    if (EPI)
    {
        if (StickMove.IsNearlyZero() && IA_GamepadMove) StickMove = EPI->GetActionValue(IA_GamepadMove).Get<FVector2D>();
        if (StickLook.IsNearlyZero() && IA_GamepadLook) StickLook = EPI->GetActionValue(IA_GamepadLook).Get<FVector2D>();
    }

    Sample.MoveForward = FMath::Clamp(float(bForward) - float(bBackward) + StickMove.Y, -1.f, 1.f);
    Sample.MoveRight   = FMath::Clamp(float(bRight)   - float(bLeft)     + StickMove.X, -1.f, 1.f);
    Sample.GamepadLook = StickLook;

    Sample.bJumpHeld        = bJumpDown;
    Sample.bJumpPressed     = (bJumpDown && !bPrevJumpHeld) || PC->WasInputKeyJustPressed(Bindings.Key(EKeys::SpaceBar)) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
    Sample.bSecondaryHeld   = bSecDown;
    Sample.bSecondaryPressed = (bSecDown && !bPrevSecondaryHeld) || PC->WasInputKeyJustPressed(Bindings.Key(EKeys::RightMouseButton)) || PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftTrigger);
    Sample.bUtilityPressed  = (bUtilDown && !bPrevUtilityHeld) || PC->WasInputKeyJustPressed(EKeys::V) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder);
    Sample.bGrappleHeld     = bGrappleDown;
    // A key held since a chat or menu frame is not a new hook request.
    // Keep the held state for release and sample physical edges for launch.
    Sample.bGrapplePressed  = PC->WasInputKeyJustPressed(EKeys::Q)
        || (bThumbFree && PC->WasInputKeyJustPressed(EKeys::ThumbMouseButton))
        || PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder);

    // Held-click leak suppression after dismissing modal UI.
    if (bRequirePrimaryRelease)
    {
        if (!bPrimDown)
        {
            bRequirePrimaryRelease = false;
        }
        Sample.bPrimaryHeld = false;
    }
    else
    {
        Sample.bPrimaryHeld = bPrimDown;
    }

    bPrevJumpHeld      = bJumpDown;
    bPrevSecondaryHeld = bSecDown;
    bPrevUtilityHeld   = bUtilDown;
    return Sample;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaEnhancedInputTest,
    "ModArena.Arch.EnhancedInput",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaEnhancedInputTest::RunTest(const FString&)
{
    UArenaInputRouter* Router = NewObject<UArenaInputRouter>(GetTransientPackage());
    TestNotNull(TEXT("UArenaInputRouter constructed"), Router);
    if (!Router) return false;

    Router->Initialize();

    // 1. All 6 priority UInputMappingContexts exist with strictly ordered priorities.
    TestNotNull(TEXT("IMC_Gameplay exists"),  Router->ContextForLayer(EArenaInputLayer::Gameplay));
    TestNotNull(TEXT("IMC_Spectator exists"), Router->ContextForLayer(EArenaInputLayer::Spectator));
    TestNotNull(TEXT("IMC_Lobby exists"),     Router->ContextForLayer(EArenaInputLayer::Lobby));
    TestNotNull(TEXT("IMC_Shop exists"),      Router->ContextForLayer(EArenaInputLayer::Shop));
    TestNotNull(TEXT("IMC_ClassMenu exists"), Router->ContextForLayer(EArenaInputLayer::ClassMenu));
    TestNotNull(TEXT("IMC_Pause exists"),     Router->ContextForLayer(EArenaInputLayer::Pause));

    TestTrue(TEXT("Pause priority > Shop/ClassMenu > Lobby > Spectator > Gameplay"),
        UArenaInputRouter::LayerPriority(EArenaInputLayer::Pause) > UArenaInputRouter::LayerPriority(EArenaInputLayer::Shop)
        && UArenaInputRouter::LayerPriority(EArenaInputLayer::Shop) > UArenaInputRouter::LayerPriority(EArenaInputLayer::Lobby)
        && UArenaInputRouter::LayerPriority(EArenaInputLayer::Lobby) > UArenaInputRouter::LayerPriority(EArenaInputLayer::Spectator)
        && UArenaInputRouter::LayerPriority(EArenaInputLayer::Spectator) > UArenaInputRouter::LayerPriority(EArenaInputLayer::Gameplay));

    // 2. Rebinding FArenaBindings updates IMC_Gameplay mappings + retains gamepad bindings.
    FArenaBindings Custom;
    FString Notice;
    TestTrue(TEXT("Rebind Jump to F"), Custom.Assign(EKeys::SpaceBar, EKeys::F, Notice));
    TestTrue(TEXT("Rebind Primary to MiddleMouseButton"), Custom.Assign(EKeys::LeftMouseButton, EKeys::MiddleMouseButton, Notice));
    Router->RebuildBindings(nullptr, Custom);

    bool bFoundCustomJump = false;
    bool bFoundCustomPrimary = false;
    bool bFoundGamepadJump = false;
    for (const FEnhancedActionKeyMapping& M : Router->IMC_Gameplay->GetMappings())
    {
        if (M.Action == Router->IA_Jump && M.Key == EKeys::F) bFoundCustomJump = true;
        if (M.Action == Router->IA_PrimaryFire && M.Key == EKeys::MiddleMouseButton) bFoundCustomPrimary = true;
        if (M.Action == Router->IA_Jump && M.Key == EKeys::Gamepad_FaceButton_Bottom) bFoundGamepadJump = true;
    }
    TestTrue(TEXT("Custom Jump key synced into IMC_Gameplay"), bFoundCustomJump);
    TestTrue(TEXT("Custom Primary key synced into IMC_Gameplay"), bFoundCustomPrimary);
    TestTrue(TEXT("Gamepad Jump preserved in IMC_Gameplay"), bFoundGamepadJump);

    // 3. Modal transitions arm held-click leak suppression on return to Gameplay.
    Router->SetActiveLayer(nullptr, EArenaInputLayer::Shop);
    TestEqual(TEXT("Active layer is Shop"), Router->GetActiveLayer(), EArenaInputLayer::Shop);
    Router->SetActiveLayer(nullptr, EArenaInputLayer::Gameplay);
    TestEqual(TEXT("Returned to Gameplay"), Router->GetActiveLayer(), EArenaInputLayer::Gameplay);
    TestTrue(TEXT("Held-click release guard armed after Shop dismissal"), Router->IsPrimaryReleasePending());

    return true;
}
#endif
