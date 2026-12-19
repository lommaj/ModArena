#include "Core/ArenaPlayerController.h"
#include "Core/ArenaLog.h"
#include "Core/ArenaRunner.h"
#include "Core/ArenaSettingsSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AArenaPlayerController::AArenaPlayerController()
{
    bAutoManageActiveCameraTarget = true;
}

void AArenaPlayerController::ApplyUiInputMode(bool bShowUi, bool bFlushPressedKeys)
{
    bUiMenuFocused = bShowUi;
    bShowMouseCursor = bShowUi;
    if (bFlushPressedKeys)
    {
        FlushPressedKeys();
    }
    if (bShowUi)
    {
        SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    }
    else
    {
        SetInputMode(FInputModeGameOnly());
    }
}

UArenaSettingsSubsystem* AArenaPlayerController::GetSettingsSubsystem() const
{
    if (const UWorld* World = GetWorld())
    {
        if (const UGameInstance* GI = World->GetGameInstance())
        {
            return GI->GetSubsystem<UArenaSettingsSubsystem>();
        }
    }
    return nullptr;
}

TSharedPtr<FModBrowser> AArenaPlayerController::GetOrCreateModBrowser() const
{
    if (UArenaSettingsSubsystem* Settings = GetSettingsSubsystem())
    {
        return Settings->EnsureModBrowser();
    }
    return nullptr;
}

void AArenaPlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (IsLocalController())
    {
        HydrateRunnerFromSubsystem(InPawn);
    }
}

void AArenaPlayerController::OnUnPossess()
{
    if (IsLocalController())
    {
        PersistRunnerToSubsystem(GetPawn());
    }
    Super::OnUnPossess();
}

void AArenaPlayerController::AcknowledgePossession(APawn* P)
{
    Super::AcknowledgePossession(P);
    if (IsLocalController())
    {
        HydrateRunnerFromSubsystem(P);
    }
}

void AArenaPlayerController::HydrateRunnerFromSubsystem(APawn* InPawn)
{
    AArenaRunner* Runner = Cast<AArenaRunner>(InPawn);
    UArenaSettingsSubsystem* Settings = GetSettingsSubsystem();
    if (!Runner || !Settings) return;
    if (Settings->ModBrowser && !Runner->ModBrowser)
    {
        Runner->ModBrowser = Settings->ModBrowser;
        Runner->ModIndex = Settings->ModIndex;
    }
    if (!Settings->Listings.IsEmpty() && Runner->Listings.IsEmpty())
    {
        Runner->Listings = Settings->Listings;
        Runner->ChosenPort = Settings->ChosenPort;
    }
    Runner->LocalPort = Settings->LocalPort;
}

void AArenaPlayerController::PersistRunnerToSubsystem(APawn* InPawn)
{
    const AArenaRunner* Runner = Cast<AArenaRunner>(InPawn);
    UArenaSettingsSubsystem* Settings = GetSettingsSubsystem();
    if (!Runner || !Settings) return;
    if (Runner->bSettingsLoaded)
    {
        Settings->SyncFromRunner(*Runner);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Core/ArenaGameMode.h"
#include "Core/ArenaPlaylistRules.h"
#include "ArenaModBrowser.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaControllerAndSubsystemsTest,
    "ModArena.Arch.ControllerAndSubsystems",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaControllerAndSubsystemsTest::RunTest(const FString&)
{
    // 1. AArenaMode registers AArenaPlayerController as its PlayerControllerClass.
    const AArenaMode* ModeCDO = GetDefault<AArenaMode>();
    TestNotNull(TEXT("AArenaMode CDO exists"), ModeCDO);
    if (ModeCDO)
    {
        TestEqual(TEXT("PlayerControllerClass is AArenaPlayerController"),
            ModeCDO->PlayerControllerClass.Get(), AArenaPlayerController::StaticClass());
    }

    // 2. Typed playlist rule descriptors cover all 7 playlists without string drift.
    const auto& DM = FArenaPlaylistDescriptor::FromName(TEXT("DM"));
    TestEqual(TEXT("DM kind"), DM.Kind, EArenaPlaylistKind::Deathmatch);
    TestFalse(TEXT("DM not team"), DM.IsTeamPlaylist());
    TestTrue(TEXT("DM standard arena"), DM.bStandardArena);
    TestTrue(TEXT("DM allows frag cam"), DM.bAllowsFragCam);

    const auto& TDM = FArenaPlaylistDescriptor::FromName(TEXT("TDM"));
    TestTrue(TEXT("TDM team"), TDM.IsTeamPlaylist());
    TestFalse(TEXT("TDM no flags"), TDM.IsCapturePlaylist());

    const auto& CTF = FArenaPlaylistDescriptor::FromName(TEXT("CTF"));
    TestTrue(TEXT("CTF team"), CTF.IsTeamPlaylist());
    TestTrue(TEXT("CTF flags"), CTF.IsCapturePlaylist());
    TestEqual(TEXT("CTF singular unit"), FString(CTF.ScoreUnit(1)), FString(TEXT("CAPTURE")));
    TestEqual(TEXT("CTF plural unit"), FString(CTF.ScoreUnit(3)), FString(TEXT("CAPTURES")));

    const auto& Instagib = FArenaPlaylistDescriptor::FromName(TEXT("INSTAGIB"));
    TestTrue(TEXT("Instagib beam"), Instagib.IsBeamPlaylist());
    TestFalse(TEXT("Instagib not freeze"), Instagib.IsFreezePlaylist());

    const auto& Freeze = FArenaPlaylistDescriptor::FromName(TEXT("FREEZE"));
    TestTrue(TEXT("Freeze team"), Freeze.IsTeamPlaylist());
    TestTrue(TEXT("Freeze flag"), Freeze.IsFreezePlaylist());

    const auto& InstaFreeze = FArenaPlaylistDescriptor::FromName(TEXT("INSTAFREEZE"));
    TestTrue(TEXT("InstaFreeze beam"), InstaFreeze.IsBeamPlaylist());
    TestTrue(TEXT("InstaFreeze freeze"), InstaFreeze.IsFreezePlaylist());

    const auto& Salt = FArenaPlaylistDescriptor::FromName(TEXT("SALTRUN"));
    TestTrue(TEXT("SaltRun tactical"), Salt.IsTacticalPlaylist());
    TestTrue(TEXT("SaltRun team"), Salt.IsTeamPlaylist());
    TestEqual(TEXT("SaltRun catalog key"), FString(Salt.CatalogKey), FString(TEXT("salt")));

    // 3. UArenaSettingsSubsystem preserves ModBrowser, listings, and bindings independent of pawn lifetime.
    UArenaSettingsSubsystem* Sub = NewObject<UArenaSettingsSubsystem>(GetTransientPackage());
    TestNotNull(TEXT("Settings subsystem constructed"), Sub);
    if (Sub)
    {
        TSharedPtr<FModBrowser> FirstBrowser = Sub->EnsureModBrowser();
        TestTrue(TEXT("EnsureModBrowser returns valid instance"), FirstBrowser.IsValid());
        TestEqual(TEXT("Repeated EnsureModBrowser preserves identity"), Sub->EnsureModBrowser().Get(), FirstBrowser.Get());

        FArenaServerListing L;
        L.Port = 17866;
        L.Map = TEXT("Foundry");
        L.Mode = TEXT("CTF");
        Sub->UpdateListings({ L }, 17866);
        TestEqual(TEXT("Listings persisted"), Sub->Listings.Num(), 1);
        TestEqual(TEXT("ChosenPort persisted"), Sub->ChosenPort, 17866);

        Sub->ResetTransientSessionState();
        TestEqual(TEXT("Transient listings cleared on mode switch"), Sub->Listings.Num(), 0);
        TestEqual(TEXT("Transient ChosenPort cleared on mode switch"), Sub->ChosenPort, 0);
        TestEqual(TEXT("ModBrowser still survives transient reset"), Sub->EnsureModBrowser().Get(), FirstBrowser.Get());
    }
    return true;
}
#endif
