#include "Core/ArenaLog.h"

DEFINE_LOG_CATEGORY(LogModArena);
DEFINE_LOG_CATEGORY(LogModArenaNet);
DEFINE_LOG_CATEGORY(LogModArenaCombat);
DEFINE_LOG_CATEGORY(LogModArenaMods);
DEFINE_LOG_CATEGORY(LogModArenaAI);
DEFINE_LOG_CATEGORY(LogModArenaVFX);

#if WITH_DEV_AUTOMATION_TESTS
#include "Core/ArenaGameMode.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaHUD.h"
#include "Core/ArenaMovementComponent.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaRunner.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaCoreModularSplitTest,
    "ModArena.Arch.CoreModularSplit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaCoreModularSplitTest::RunTest(const FString&)
{
    const UClass* ExpectedClasses[] = {
        AArenaPlayer::StaticClass(),
        AArenaState::StaticClass(),
        UArenaMovement::StaticClass(),
        AArenaRunner::StaticClass(),
        AArenaHUD::StaticClass(),
        AArenaMode::StaticClass(),
    };
    for (const UClass* Cls : ExpectedClasses)
    {
        TestNotNull(TEXT("Split Core class must exist"), Cls);
        if (Cls)
        {
            TestNotNull(TEXT("Split Core class CDO must exist"), Cls->GetDefaultObject());
            TestEqual(TEXT("Split Core class stays in /Script/ModArena"), Cls->GetOuterUPackage()->GetName(), FString(TEXT("/Script/ModArena")));
        }
    }

    TestEqual(TEXT("LogModArena category name"), LogModArena.GetCategoryName(), FName(TEXT("LogModArena")));
    TestEqual(TEXT("LogModArenaNet category name"), LogModArenaNet.GetCategoryName(), FName(TEXT("LogModArenaNet")));
    TestEqual(TEXT("LogModArenaCombat category name"), LogModArenaCombat.GetCategoryName(), FName(TEXT("LogModArenaCombat")));
    TestEqual(TEXT("LogModArenaMods category name"), LogModArenaMods.GetCategoryName(), FName(TEXT("LogModArenaMods")));
    TestEqual(TEXT("LogModArenaAI category name"), LogModArenaAI.GetCategoryName(), FName(TEXT("LogModArenaAI")));
    TestEqual(TEXT("LogModArenaVFX category name"), LogModArenaVFX.GetCategoryName(), FName(TEXT("LogModArenaVFX")));
    return true;
}
#endif
