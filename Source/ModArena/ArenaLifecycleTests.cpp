#include "ArenaLifecycle.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaLifecycleTest,"ModArena.Lifecycle.Conversion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaLifecycleTest::RunTest(const FString& Parameters)
{
    // A different conversion waits for a vote, runs a sprint and optionally starts another.
    const TArray<FArenaPhase> Sprint={
        {"Vote",0,{{"Selected","Race"}}},
        {"Race",15,{{"Timeout","Podium"},{"Finish","Podium"},{"Abort","Vote"}}},
        {"Podium",0,{{"Rematch","Vote"}}}
    };
    FArenaLifecycle Flow;
    FString Error;
    TestFalse(TEXT("Unstarted"),Flow.Signal("Selected",1));
    TestTrue(TEXT("Start"),Flow.Start(Sprint,1,Error));
    TestFalse(TEXT("No second start"),Flow.Start(Sprint,2,Error));
    TestFalse(TEXT("No timer in Vote"),Flow.Advance(100));
    TestFalse(TEXT("Wrong phase"),Flow.Signal("Finish",100));
    TestTrue(TEXT("Custom event"),Flow.Signal("Selected",101));
    TestEqual(TEXT("Server deadline"),Flow.Current().Deadline,116.);
    TestFalse(TEXT("No forged timeout"),Flow.Signal("Timeout",102));
    TestFalse(TEXT("Duplicate"),Flow.Signal("Selected",102));
    TestFalse(TEXT("Just before boundary"),Flow.Advance(115.999));
    TestFalse(TEXT("Expiry has priority over late events"),Flow.Signal("Abort",116));
    TestTrue(TEXT("Exact deadline"),Flow.Advance(116));
    TestEqual(TEXT("Exactly one transition"),Flow.Current().Serial,3);
    TestEqual(TEXT("Previous phase"),Flow.Current().Previous,FName("Race"));
    TestEqual(TEXT("Current phase"),Flow.Current().Phase,FName("Podium"));
    TestEqual(TEXT("Cause"),Flow.Current().Cause,FName("Timeout"));
    TestFalse(TEXT("No double dispatch"),Flow.Advance(116));
    TestTrue(TEXT("Loop"),Flow.Signal("Rematch",117) && Flow.Signal("Selected",118));
    TestTrue(TEXT("Early completion"),Flow.Signal("Finish",119));
    TestFalse(TEXT("Old deadline cleared"),Flow.Advance(133));
    TestTrue(TEXT("Valid cancellation"),Flow.Signal("Rematch",134) &&
        Flow.Signal("Selected",135) && Flow.Signal("Abort",136));
    TestEqual(TEXT("Back to vote"),Flow.Current().Phase,FName("Vote"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaLifecycleValidationTest,"ModArena.Lifecycle.Validation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaLifecycleValidationTest::RunTest(const FString& Parameters)
{
    FArenaLifecycle Flow;
    FString Error;
    auto Reject=[&](const TCHAR* Label,const TArray<FArenaPhase>& Phases){
        TestTrue(Label,!Flow.Start(Phases,0,Error) && !Error.IsEmpty() && !Flow.Current().Serial);
    };
    Reject(TEXT("Empty"),{});
    Reject(TEXT("Unnamed"),{{NAME_None,0,{}}});
    Reject(TEXT("Duplicate"),{{"Ready",0,{}},{"ready",0,{}}});
    Reject(TEXT("Missing target"),{{"Ready",0,{{"Go","Missing"}}}});
    Reject(TEXT("Missing event"),{{"Ready",0,{{NAME_None,"Ready"}}}});
    Reject(TEXT("Reserved"),{{"Ready",0,{{"Start","Ready"}}}});
    Reject(TEXT("Negative"),{{"Ready",-1,{}}});
    Reject(TEXT("No timeout"),{{"Ready",5,{}}});
    Reject(TEXT("Zero timeout"),{{"Ready",0,{{"Timeout","Ready"}}}});
    TestTrue(TEXT("Valid after failures"),Flow.Start({{"Repeat",5,{{"Timeout","Repeat"}}}},0,Error));
    TestTrue(TEXT("One rollover after a stall"),Flow.Advance(500) && !Flow.Advance(500) &&
        Flow.Current().Serial==2 && Flow.Current().Deadline==505.);
    return true;
}
#endif
