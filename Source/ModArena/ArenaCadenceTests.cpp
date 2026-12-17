#include "ArenaCadence.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCadenceTest,"ModArena.Gear.Cadence",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaCadenceTest::RunTest(const FString&)
{
    using namespace ArenaCadence;
    FHold Hold;
    TestFalse(TEXT("first press"),Hold.Sample(0,0,0,false));
    TestTrue(TEXT("continuous"),Hold.Sample(1,0,0,false));
    TestFalse(TEXT("release"),Hold.Sample(4,0,0,false));
    TestFalse(TEXT("slot change"),Hold.Sample(5,0,1,false));
    TestFalse(TEXT("alternate"),Hold.Sample(6,0,1,true));
    TestFalse(TEXT("new life"),Hold.Sample(7,1,1,true));
    TestEqual(TEXT("hitch"),Restart(.08f,-.21f,.25f,true),.08f);
    TestEqual(TEXT("idle"),Restart(.08f,-.025f,.03f,false),.08f);
    TestEqual(TEXT("old credit"),Restart(.08f,-1.f,.03f,true),.08f);
    TestTrue(TEXT("between frames"),FMath::IsNearlyEqual(Restart(.08f,-.018f,.03f,true),.062f));
    TestTrue(TEXT("server idle reset"),FMath::IsNearlyEqual(Deadline(5.f,1.f,.08f),5.07f,1.e-6f));
    for(const float Period:{.080f,.095f,.150f,.305f,.670f,1.65f}){
        // Request on the first permitted server tick, including the grace
        // interval. The grace must not compound or permit a duplicate.
        float Earliest=-1.f;
        for(int32 I=0;I<100;++I){
            const float Now=FMath::Max(0.f,Earliest);
            Earliest=Deadline(Now,Earliest,Period);
            if(Earliest<=Now || Earliest<(I+1)*Period-ServerTolerance-.001f){
                AddError(TEXT("a series of early inputs shortened the authoritative period"));
                return false;
            }
        }
    }
    return true;
}
#endif
