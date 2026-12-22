#include "ArenaMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFeedbackOrderTest,"ModArena.Combat.FeedbackOrder",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaFeedbackOrderTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Feedback world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* P=World->SpawnActor<AArenaRunner>();
    if(!TestNotNull(TEXT("Listener"),P)) return false;
    P->Volume=0;
    P->bReduced=true;
    P->EffectsPreset=0;
    // No tick between packets. Visual confirmation must not depend on a
    // sound device, a rendered frame, or the previous reticle's expiry.
    auto Marker=[&](uint8 Tier,float Life){
        return P->HitMarkerTier==Tier && P->HitMarkerTime==Life && P->Confirm==.22f;
    };
    P->Feedback(4);
    TestTrue(TEXT("Launch alone never confirms"),P->Confirm==0 && P->HitMarkerTime==0);
    P->Feedback(9);
    TestTrue(TEXT("Headshot"),Marker(1,.30f));
    P->Feedback(1);
    TestTrue(TEXT("Body hit replaces headshot"),Marker(0,.22f));
    P->Feedback(2);
    P->Feedback(7);
    P->Feedback(3);
    TestTrue(TEXT("Lethal contact gets its own tier"),Marker(2,.34f));
    P->Feedback(8);
    TestTrue(TEXT("Miss clears both marker timers and tier"),
        P->Cue==8 && P->CueTime==.55f && P->Confirm==0 && P->HitMarkerTime==0 && P->HitMarkerTier==0);
    P->Feedback(9);
    TestTrue(TEXT("Headshot after miss cannot inherit frag"),Marker(1,.30f));
    P->Feedback(3);
    P->Feedback(1);
    TestTrue(TEXT("New body hit cannot inherit frag"),Marker(0,.22f));
    TestTrue(TEXT("Independent muted status cues survive rapid fire"),
        P->DamageCue==.55f && P->Hurt==.32f && P->SupplyCue==.8f && P->FragCue==.85f);
    return !HasAnyErrors();
}
#endif
