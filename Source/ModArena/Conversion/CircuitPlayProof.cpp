#include "CircuitPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCircuitPlayTest,"ModArena.Gear.CircuitPlay",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FCircuitPlayTest::RunTest(const FString& Parameters)
{
    using namespace CircuitPlay;
    static_assert(CircuitPlay::Count==9 && Duet==0 && Crown==8);
    const FVector Origin=FVector::ZeroVector,X=FVector::ForwardVector,Y=FVector::RightVector,Z=FVector::UpVector;
    for(uint8 Slot=0;Slot<CircuitPlay::Count;++Slot){
        const FString Label=FString::Printf(TEXT("Circuit slot %d "),int32(Slot)+1);
        const auto Main=Rule(Slot),Alt=Rule(Slot,true);
        TestTrue(Label+TEXT("one primary left"),Slot==Duet?Main.Cost==0:Main.Cost==1);
        TestTrue(Label+TEXT("one pool for both actions"),Main.MaxCharge==Alt.MaxCharge &&
            (Slot==Duet?Alt.Cost==0 && Alt.MaxCharge==0:Alt.Cost>=1 && Alt.MaxCharge>=Alt.Cost));
        TestTrue(Label+TEXT("distinct cadence"),Main.DelayMS>0 && Alt.DelayMS>Main.DelayMS);
        for(bool Alternate:{false,true}){
            const auto R=Rule(Slot,Alternate);
            const FString Case=Label+(Alternate?TEXT("alternate "):TEXT("primary "));
            TestTrue(Case+TEXT("valid scoring lanes"),R.Value && R.Count && R.Range &&
                (R.Steps!=0)==(R.Speed!=0) && (R.Area!=0)==(R.Radius!=0));
            uint8 Charge=R.MaxCharge;
            int64 Next=100;
            TestFalse(Case+TEXT("early request fails"),Spend(Slot,Alternate,Charge,99,Next));
            TestTrue(Case+TEXT("early request is free"),Charge==R.MaxCharge && Next==100);
            TestTrue(Case+TEXT("exact boundary works"),Spend(Slot,Alternate,Charge,100,Next));
            TestTrue(Case+TEXT("pay once"),Charge==R.MaxCharge-R.Cost && Next==100+R.DelayMS);
            TestFalse(Case+TEXT("switching action cannot bypass interval"),Spend(Slot,!Alternate,Charge,101,Next));
            if(Slot!=Duet){
                Charge=R.Cost-1;
                const int64 Ready=Next;
                TestFalse(Case+TEXT("no overdraft"),Spend(Slot,Alternate,Charge,Ready,Next));
                TestTrue(Case+TEXT("failed spend leaves state unchanged"),Charge==R.Cost-1 && Next==Ready);
                Charge=1;
                TestTrue(Case+TEXT("final charge buys a primary"),Spend(Slot,false,Charge,Ready,Next) && !Charge);
                TestFalse(Case+TEXT("depleted"),Spend(Slot,false,Charge));
            }
            for(int32 Lane=0;Lane<R.Count;++Lane){
                TestTrue(Case+TEXT("normalized overhead lane"),Direction(Slot,Alternate,Z,Lane).IsNormalized());
                FFlight Flight;
                const bool Started=Flight.Start(Slot,Alternate,Origin,X,Lane);
                TestTrue(Case+TEXT("correct line or flight path"),Started==(R.Steps!=0));
                if(!Started) continue;
                TestTrue(Case+TEXT("direct points"),Flight.Value()==R.Value);
                for(int32 I=0;I<R.Steps && Flight.StepsLeft>0;++I)
                    Flight.At=Flight.Advance(Origin,X);
                TestTrue(Case+TEXT("bounded finite flight"),Flight.StepsLeft==0 && !Flight.At.ContainsNaN());
                TestTrue(Case+TEXT("expiry is final"),!Flight.Contact(Z,false) && Flight.Advance(Origin,X)==Flight.At);
                if(Slot==Loop) TestTrue(Case+TEXT("returns to owner"),Flight.Returning && Flight.At==Origin);
            }
        }
    }
    uint8 Reserve=5;
    int64 Deadline=0;
    TestTrue(TEXT("Invalid slot is inert"),!Spend(255,false,Reserve,0,Deadline) && Reserve==5 && Deadline==0);
    TestTrue(TEXT("No deadline overflow"),!Spend(Loop,true,Reserve,MAX_int64,Deadline) && Reserve==5 && Deadline==0);
    FFlight A,B;
    TestFalse(TEXT("No phantom lane"),A.Start(Duet,false,Origin,X,2));
    TestFalse(TEXT("No stationary start"),A.Start(Duet,false,Origin,Origin));
    TestFalse(TEXT("No invalid flight"),A.Start(255,false,Origin,X));
    TestTrue(TEXT("Starter never depletes"),Spend(Duet,false,Reserve) && Spend(Duet,true,Reserve) && Reserve==5);

    for(bool Alt:{false,true}){
        A.Start(Duet,Alt,Origin,X,0);
        B.Start(Duet,Alt,Origin,X,1);
        for(int32 I=0;I<8;++I){
            A.At=A.Advance(Origin,X);
            B.At=B.Advance(Origin,X);
        }
        const FVector Center=X*(Rule(Duet,Alt).Speed*CircuitPlay::Step*8.);
        TestTrue(TEXT("Pair stays centered"),((A.At+B.At)*.5).Equals(Center,.001));
        TestTrue(TEXT("Orbit widens and reverses"),FMath::IsNearlyEqual((A.At-Center).Size(),Alt?42.:20.,.001) &&
            (Alt?A.At.Z<0:A.At.Z>0));

        A.Start(Loop,Alt,Origin,X);
        A.At=A.Advance(Origin,X);
        TestTrue(TEXT("First barrier sends ring home"),A.Contact(-X,false));
        TestFalse(TEXT("Return blocked once"),A.Contact(X,false));
        B.Start(Loop,Alt,Origin,X);
        TestFalse(TEXT("Player contact resolves"),B.Contact(-X,true));

        A.Start(Vault,Alt,Origin,X);
        B=A;
        for(int32 I=0;I<100;++I){
            A.At=A.Advance(Origin,X,2.05);
            B.At=B.Advance(Origin,X,1.025);
        }
        TestTrue(TEXT("Lower gravity raises the arc"),B.At.Z>A.At.Z && A.Velocity.Z<0);
        TestTrue(TEXT("Only the second sun rebounds"),A.Contact(Z,false)==Alt);
        if(Alt) TestTrue(TEXT("Single rebound"),A.Velocity.Z>0 && !A.Contact(Z,false));

        const FVector Left=Direction(Chorus,Alt,X,0),Right=Direction(Chorus,Alt,X,2);
        TestTrue(TEXT("Triad direction and spacing"),Direction(Chorus,Alt,X,1).Equals(X) &&
            (Left+Right).GetSafeNormal().Equals(X) && (Alt?Right.Z>.08:Right.Y>.12));
        TestTrue(TEXT("Separate lens paths"),Alt?Direction(Needle,true,X,0).Y<0 && Direction(Needle,true,X,1).Y>0:
            Direction(Needle,false,X,0)==X && Direction(Needle,false,X,1)==Origin);

        A.Start(Bloom,Alt,Origin,X);
        A.At=A.Advance(Origin,X);
        TestFalse(TEXT("Crystal releases at a wall"),A.Contact(-X,false));
        TestEqual(TEXT("Shard count"),A.Children(),Alt?5:3);
        FVector Sum=Origin;
        for(int32 I=0;I<A.Children();++I){
            B=A.Child(I);
            TestTrue(TEXT("Shard leaves surface, no recursion"),B.At==A.At && B.Velocity.X<0 && !B.Children() &&
                B.Value()>0 && B.Value()<A.Value() && !B.Child(0).StepsLeft);
            Sum+=B.Velocity;
            for(int32 N=0;N<48;++N) B.At=B.Advance(Origin,X);
            TestTrue(TEXT("Shard expires"),!B.StepsLeft);
        }
        TestTrue(TEXT("Balanced split and bounded indices"),Sum.GetSafeNormal().Equals(-X,.001) &&
            !A.Child(-1).StepsLeft && !A.Child(A.Children()).StepsLeft);

        A.Start(Crown,Alt,X,Y);
        TestFalse(TEXT("No early pulse"),A.Pulse());
        A.OpenField();
        const int32 Duration=A.StepsLeft;
        int32 Events=0;
        for(int32 I=0;I<Duration;++I){
            if(A.Pulse()) ++Events;
        }
        A.OpenField();
        TestTrue(TEXT("Stationary halo expires without restarting"),A.Field && A.At==X && A.Velocity.IsZero() &&
            !A.Pulse() && A.StepsLeft==0 && Events==(Alt?4:6));
    }

    TestTrue(TEXT("Nexus tangency included"),Intersects(Origin,100.*X,50.*X+48.*Y));
    TestFalse(TEXT("Nexus outside focus"),Intersects(Origin,100.*X,50.*X+48.01*Y));
    TestFalse(TEXT("Nexus behind barrier"),Intersects(Origin,100.*X,101.*X));
    TestFalse(TEXT("Nexus behind origin"),Intersects(Origin,100.*X,-X));
    TestFalse(TEXT("Nexus zero-length line"),Intersects(X,X,X));
    TestTrue(TEXT("Nexus combo distinct from ordinary orb"),Rule(Nexus).Area>Rule(Nexus,true).Area &&
        Rule(Nexus).Radius>Rule(Nexus,true).Radius);
    A.Start(Wisp,false,Origin,X);
    B.Start(Wisp,true,Origin,X);
    for(int32 I=0;I<10;++I){
        A.At=A.Advance(Origin,Y);
        B.At=B.Advance(Origin,Y);
    }
    TestTrue(TEXT("Alternate follows its guide more tightly"),A.Velocity.Y>0 &&
        B.Velocity.GetSafeNormal().Y>A.Velocity.GetSafeNormal().Y);
    const FVector Before=A.Velocity;
    A.At=A.Advance(Origin,Origin);
    TestTrue(TEXT("Coasts with no guide"),A.Velocity==Before);
    A.At=A.Advance(Origin,-Before);
    TestTrue(TEXT("Deterministic about-face without stalling"),!A.Velocity.Equals(Before) &&
        FMath::IsNearlyEqual(A.Velocity.Size(),double(Rule(Wisp).Speed),.001));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCircuitSecondaryTriggersTest,
    "ModArena.Circuit.SecondaryTriggers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FCircuitSecondaryTriggersTest::RunTest(const FString&)
{
    using namespace CircuitPlay;
    FTriggerState Trig;

    // 1. Wisp Rocket Launcher: tap fires 1, hold loads 3, release fires 3, simultaneous secondary produces tight volley!
    Trig.Reset(Wisp);
    uint8 Charge = 12;
    auto Out = Trig.Step(Wisp, true, false, Charge, 0, 0.016f);
    TestEqual(TEXT("Initial press loads 1 rocket"), Trig.LoadedCount, 1);
    TestEqual(TEXT("Charge not spent while loading"), int32(Charge), 12);
    // Tap release -> fires 1 rocket
    Out = Trig.Step(Wisp, false, false, Charge, 50, 0.05f);
    TestEqual(TEXT("Tap release emits ChargeVolleyRelease"), Out.Event, ETriggerEvent::ChargeVolleyRelease);
    TestEqual(TEXT("Tap fires 1 rocket"), Out.ProjectileCount, 1);
    TestFalse(TEXT("Tap volley is spread (not tight)"), Out.bTightVolley);
    TestEqual(TEXT("1 charge consumed"), int32(Charge), 11);

    // Hold + simultaneous secondary loads 3 tight rockets and releases cleanly
    const int64 AfterCooldown = Trig.NextReadyMS;
    Trig.Step(Wisp, true, false, Charge, AfterCooldown, 0.016f);
    Trig.Step(Wisp, true, true, Charge, AfterCooldown + 460, 0.46f);
    Trig.Step(Wisp, true, false, Charge, AfterCooldown + 920, 0.46f);
    TestEqual(TEXT("Loaded 3 rockets during hold"), Trig.LoadedCount, 3);
    Out = Trig.Step(Wisp, false, false, Charge, AfterCooldown + 950, 0.03f);
    TestEqual(TEXT("Release fires 3-rocket tight volley"), Out.ProjectileCount, 3);
    TestTrue(TEXT("Simultaneous secondary latched tight volley"), Out.bTightVolley);
    TestEqual(TEXT("3 charges spent (11 -> 8)"), int32(Charge), 8);

    // 2. Cap at MaxRocketLoad (6) even with 8 ammo
    const int64 T2 = Trig.NextReadyMS;
    Trig.Step(Wisp, true, false, Charge, T2, 0.016f);
    Out = Trig.Step(Wisp, true, false, Charge, T2 + 3000, 3.0f);
    TestEqual(TEXT("Auto-releases at max 6 rockets"), Out.Event, ETriggerEvent::ChargeVolleyRelease);
    TestEqual(TEXT("Max volley count is 6"), Out.ProjectileCount, 6);
    TestEqual(TEXT("6 charges spent (8 -> 2)"), int32(Charge), 2);

    // 3. Switch weapon mid-charge cancels cleanly with 0 ammo spent!
    const int64 T3 = Trig.NextReadyMS;
    Trig.Step(Wisp, true, false, Charge, T3, 0.016f);
    TestEqual(TEXT("Loaded 1 rocket before swap"), Trig.LoadedCount, 1);
    Out = Trig.Step(Nexus, true, false, Charge, T3 + 100, 0.1f);
    TestEqual(TEXT("Switching mid-charge cancels cleanly"), Out.Event, ETriggerEvent::Cancelled);
    TestEqual(TEXT("Cancel spends 0 ammo"), int32(Charge), 2);
    TestEqual(TEXT("LoadedCount cleared"), Trig.LoadedCount, 0);

    // 4. Sniper (Needle) zero-ammo toggle scope + scoped primary shot + swap/respawn clears scope.
    Trig.Reset(Needle);
    uint8 SniperCharge = 5;
    Out = Trig.Step(Needle, false, true, SniperCharge, 0, 0.016f, true);
    TestEqual(TEXT("Needle secondary toggles scope ON"), Out.Event, ETriggerEvent::ScopeToggle);
    TestTrue(TEXT("Scope active"), Out.bScoped && Trig.bScoped);
    TestEqual(TEXT("Scope spends 0 ammo"), int32(SniperCharge), 5);
    Out = Trig.Step(Needle, true, false, SniperCharge, 100, 0.1f, true);
    TestEqual(TEXT("Scoped primary fires 1 shot"), Out.Event, ETriggerEvent::PrimaryFire);
    TestTrue(TEXT("Scoped flag preserved on shot"), Out.bScoped);
    TestEqual(TEXT("Primary spends 1 charge (5 -> 4)"), int32(SniperCharge), 4);
    Trig.Reset(Duet); // Respawn
    TestFalse(TEXT("Respawn resets scope"), Trig.bScoped);

    // 5. Alternate-only input + final-charge fallback + depleted ammo refusal.
    Trig.Reset(Vault);
    uint8 VaultCharge = 3;
    Out = Trig.Step(Vault, false, true, VaultCharge, 0, 0.016f);
    TestEqual(TEXT("Alternate-only fires bouncing Vault grenade"), Out.Event, ETriggerEvent::SecondaryFire);
    TestTrue(TEXT("Alternate flag set"), Out.bAlternate);
    TestEqual(TEXT("Alternate spends 2 charges (3 -> 1)"), int32(VaultCharge), 1);
    // Final 1 charge with simultaneous buttons falls back to primary cleanly!
    Out = Trig.Step(Vault, true, true, VaultCharge, Trig.NextReadyMS, 0.016f);
    TestEqual(TEXT("Final 1 charge falls back to primary"), Out.Event, ETriggerEvent::PrimaryFire);
    TestFalse(TEXT("Fallback is primary (not alternate)"), Out.bAlternate);
    TestEqual(TEXT("Depleted to 0 charges"), int32(VaultCharge), 0);
    // Depleted ammo refuses further shots
    Out = Trig.Step(Vault, true, false, VaultCharge, Trig.NextReadyMS, 0.016f);
    TestEqual(TEXT("Depleted weapon emits None"), Out.Event, ETriggerEvent::None);
    TestEqual(TEXT("Zero projectiles spawned when empty"), Out.ProjectileCount, 0);

    return !HasAnyErrors();
}
#endif
