#include "CircuitPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCircuitPlayTest,"ModArena.Gear.CircuitPlay",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FCircuitPlayTest::RunTest(const FString& Parameters)
{
    using namespace CircuitPlay;
    static_assert(CircuitPlay::Count==12 && Duet==0 && Crown==8 && ImpactHammer==9 && Minigun==10 && Translocator==11);
    // Independent #292 expectations. Both modes share charges, including
    // a single Crown missile regardless of which trigger spends it.
    struct FExpected
    {
        int32 Capacity,MainMS,AltMS,MainHit,AltHit,MainHead,AltHead;
    };
    constexpr FExpected Expected[]={
        { 0, 240, 125, 22, 20,  0,  0},
        {24, 360, 620, 45, 65, 90,  0},
        {24, 320, 880, 32, 85,  0,  0},
        {45, 110,  65, 22,  7,  0,  0},
        {14, 680, 820, 50, 65,110,130},
        {24, 420, 560, 45, 55,  0,  0},
        {16, 620, 780, 16, 85,  0,  0},
        {16, 480, 820, 95, 65,  0,  0},
        { 1,1600,1600,250,250,  0,  0},
        { 0, 480, 380,110, 35,  0,  0},
        {60,  85,  55, 14, 14,  0,  0},
        { 0, 420, 420,  1,250,  0,  0}
    };
    static_assert(UE_ARRAY_COUNT(Expected)==CircuitPlay::Count);
    const FVector Origin=FVector::ZeroVector,X=FVector::ForwardVector,Y=FVector::RightVector,Z=FVector::UpVector;
    for(uint8 Slot=0;Slot<CircuitPlay::Count;++Slot){
        const FString Label=FString::Printf(TEXT("Circuit slot %d "),int32(Slot)+1);
        const auto Main=Rule(Slot),Alt=Rule(Slot,true);
        const bool bStarter=(Slot==Duet || Slot==ImpactHammer || Slot==Translocator);
        TestTrue(Label+TEXT("one primary left"),bStarter?Main.Cost==0:Main.Cost==1);
        TestTrue(Label+TEXT("one pool for both actions"),Main.MaxCharge==Alt.MaxCharge &&
            (bStarter?Alt.Cost==0 && Alt.MaxCharge==0:Alt.Cost>=1 && Alt.MaxCharge>=Alt.Cost));
        const auto& Spec=Expected[Slot];
        TestEqual(Label+TEXT("pickup capacity"),int32(Main.MaxCharge),Spec.Capacity);
        for(bool Alternate:{false,true}){
            const auto R=Rule(Slot,Alternate);
            const FString Case=Label+(Alternate?TEXT("alternate "):TEXT("primary "));
            TestEqual(Case+TEXT("recovery in ms"),int32(R.DelayMS),Alternate?Spec.AltMS:Spec.MainMS);
            TestEqual(Case+TEXT("direct damage"),int32(R.Value),Alternate?Spec.AltHit:Spec.MainHit);
            TestEqual(Case+TEXT("headshot override"),HeadDamage(Slot,Alternate),Alternate?Spec.AltHead:Spec.MainHead);
            TestTrue(Case+TEXT("valid scoring lanes"),R.Value && R.Count && R.Range &&
                (R.Steps!=0)==(R.Speed!=0) && (R.Area!=0)==(R.Radius!=0));
            uint8 Charge=R.MaxCharge;
            int64 Next=100;
            TestFalse(Case+TEXT("early request fails"),Spend(Slot,Alternate,Charge,99,Next));
            TestTrue(Case+TEXT("early request is free"),Charge==R.MaxCharge && Next==100);
            TestTrue(Case+TEXT("exact boundary works"),Spend(Slot,Alternate,Charge,100,Next));
            TestTrue(Case+TEXT("pay once"),Charge==R.MaxCharge-R.Cost && Next==100+R.DelayMS);
            TestFalse(Case+TEXT("switching action cannot bypass interval"),Spend(Slot,!Alternate,Charge,101,Next));
            if(!bStarter){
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
            }
        }
    }
    uint8 Reserve=5;
    int64 Deadline=0;
    TestTrue(TEXT("Invalid slot is inert"),!Spend(255,false,Reserve,0,Deadline) && Reserve==5 && Deadline==0);
    TestTrue(TEXT("No deadline overflow"),!Spend(Loop,true,Reserve,MAX_int64,Deadline) && Reserve==5 && Deadline==0);
    FFlight A,B;
    TestFalse(TEXT("No phantom lane"),A.Start(Bloom,false,Origin,X,9));
    TestFalse(TEXT("No stationary start"),A.Start(Loop,false,Origin,Origin));
    TestFalse(TEXT("No invalid flight"),A.Start(255,false,Origin,X));
    TestTrue(TEXT("Starter never depletes"),Spend(Duet,false,Reserve) && Spend(Duet,true,Reserve) && Reserve==5);
    TestTrue(TEXT("Duet ranges"),Rule(Duet).Range==5000 && Rule(Duet,true).Range==5000);
    const FVector Rapid=Direction(Duet,true,X,0,43);
    TestTrue(TEXT("Only rapid Duet has a small spread"),Direction(Duet,false,X,0,43)==X &&
        !Rapid.Equals(Direction(Duet,true,X,0,44)) && Rapid.X>=FMath::Cos(FMath::DegreesToRadians(1.26)));
    TestTrue(TEXT("Needle remains precise at the same range on both triggers"),
        Rule(Needle).Range==8000 && Rule(Needle,true).Range==8000 && Direction(Needle,true,X,0,44)==X);
    TestTrue(TEXT("Minigun cone spread"),Direction(Minigun,false,X,0,43)!=Direction(Minigun,false,X,0,44));
    TestTrue(TEXT("Translocator settles beacon on contact"),
        A.Start(Translocator,false,Origin,X) && A.Contact(Z,false) && A.Field && A.StepsLeft==3000);

    // 1. Ripper (Loop): Primary ricochets up to 5x off walls; Alt explodes on first wall hit!
    A.Start(Loop,false,Origin,X);
    A.At=A.Advance(Origin,X);
    TestTrue(TEXT("Ripper primary ricochets off wall 1"),A.Contact(-X,false) && A.Velocity.X<0);
    for(int32 Bounce=0;Bounce<4;++Bounce) TestTrue(TEXT("Ripper ricochets up to 5x"),A.Contact(X,false));
    TestFalse(TEXT("Ripper terminates after 5 ricochets"),A.Contact(-X,false));
    B.Start(Loop,true,Origin,X);
    B.At=B.Advance(Origin,X);
    TestFalse(TEXT("Ripper alt explosive disc detonates on first wall"),B.Contact(-X,false));

    // 2. Bio-Rifle (Vault): Gravity arc + Primary sticks to wall as Field mine + Alt splits into 5 droplets!
    A.Start(Vault,false,Origin,X);
    B=A;
    for(int32 I=0;I<100;++I){
        A.At=A.Advance(Origin,X,2.05);
        B.At=B.Advance(Origin,X,1.025);
    }
    TestTrue(TEXT("Lower gravity raises Bio-Rifle arc"),B.At.Z>A.At.Z && A.Velocity.Z<0);
    TestTrue(TEXT("Primary bio-glob sticks to surface as pulsing mine"),A.Contact(Z,false) && A.Field && A.Velocity.IsZero());
    const int32 BioSteps=A.StepsLeft;
    int32 BioPulses=0;
    for(int32 I=0;I<BioSteps;++I) if(A.Pulse()) ++BioPulses;
    TestTrue(TEXT("Stuck bio-glob pulses and expires cleanly"),BioPulses>0 && A.StepsLeft==0);
    B.Start(Vault,true,Origin,X);
    B.At=B.Advance(Origin,X);
    TestFalse(TEXT("Bio Mega-Glob detonates on contact"),B.Contact(Z,false));
    TestEqual(TEXT("Bio Mega-Glob splits into 5 sticky globs"),B.Children(),5);
    TestTrue(TEXT("Mega-glob splash is 75 in 280 cm"),B.ImpactRule().Area==75 && B.ImpactRule().Radius==280);
    auto Blob=B.Child(0);
    TestTrue(TEXT("Droplet sticks with a smaller blast"),Blob.Contact(Z,false) && Blob.Field &&
        Blob.ImpactRule().Radius==140 && Blob.ImpactRule().Area==28 && !Blob.Children());
    B.At=Z*300.;
    for(int32 I=0;I<B.Children();++I){
        auto Drop=B.Child(I);
        while(Drop.StepsLeft>0 && Drop.At.Z>0.) Drop.At=Drop.Advance(Origin,X);
        TestTrue(TEXT("A wall burst at 3 m produces five live ground contacts"),Drop.Contact(Z,false) && Drop.Field);
    }

    // 3. Flak Cannon (Bloom): Primary fires 9 immediate ricocheting shards; Alt fires arcing Flak Shell -> 6 shards!
    TestEqual(TEXT("Flak Primary fires 9 immediate shards"),int32(Rule(Bloom,false).Count),9);
    A.Start(Bloom,false,Origin,X,3);
    A.At=A.Advance(Origin,X);
    TestTrue(TEXT("Flak shard ricochets off wall"),A.Contact(-X,false));
    B.Start(Bloom,true,Origin,X);
    B.At=B.Advance(Origin,X);
    TestFalse(TEXT("Flak Shell detonates on wall"),B.Contact(-X,false));
    TestEqual(TEXT("Flak Shell splits into 6 shrapnel shards"),B.Children(),6);
    for(int32 I=0;I<B.Children();++I){
        FFlight Sh=B.Child(I);
        TestTrue(TEXT("Flak shrapnel cannot repeat shell blast"),Sh.At==B.At && !Sh.Children() &&
            Sh.Value()==18 && !Sh.ImpactRule().Radius && !Sh.ImpactRule().Area);
    }

    // 4. Eightball (Wisp): Primary straight rocket; Alt 3 bouncing lobbed grenades!
    A.Start(Wisp,false,Origin,X);
    A.At=A.Advance(Origin,X);
    TestFalse(TEXT("Eightball primary rocket explodes on first contact"),A.Contact(-X,false));
    TestEqual(TEXT("Eightball alt launches 3 grenades"),int32(Rule(Wisp,true).Count),3);
    B.Start(Wisp,true,Origin,X,1);
    B.At=B.Advance(Origin,X);
    B.Velocity.Z=-300.;
    TestTrue(TEXT("Eightball alt grenade bounces"),B.Contact(Z,false) && B.Velocity.Z>0);

    // 5. ASMD Shock Rifle (Nexus): generous 64 cm combo radius & huge combo blast!
    TestTrue(TEXT("Nexus combo radius 64cm included"),Intersects(Origin,100.*X,50.*X+64.*Y));
    TestFalse(TEXT("Nexus outside 64cm focus"),Intersects(Origin,100.*X,50.*X+64.1*Y));
    TestFalse(TEXT("Nexus behind barrier"),Intersects(Origin,100.*X,101.*X));
    TestFalse(TEXT("Nexus behind origin"),Intersects(Origin,100.*X,-X));
    TestFalse(TEXT("Nexus zero-length line"),Intersects(X,X,X));
    TestTrue(TEXT("Nexus combo and core damage stay distinct"),Rule(Nexus).Area==150 &&
        Rule(Nexus).Radius==480 && Rule(Nexus,true).Area==50 && Rule(Nexus,true).Speed==950);

    // 6. Redeemer (Crown): Primary straight nuke, Alt guided steering nuke!
    A.Start(Crown,false,Origin,X);
    B.Start(Crown,true,Origin,X);
    TestTrue(TEXT("Crown launch speeds"),A.Velocity.X==1050. && B.Velocity.X==1350.);
    TestTrue(TEXT("Crown splash"),B.ImpactRule().Radius==2000 && B.ImpactRule().Area==200);
    for(bool Alt:{false,true}){
        uint8 Missile=Rule(Crown).MaxCharge;
        TestTrue(TEXT("Only one Crown missile per pickup"),Spend(Crown,Alt,Missile) && !Missile && !Spend(Crown,!Alt,Missile));
    }
    for(int32 I=0;I<10;++I){
        A.At=A.Advance(Origin,Y);
        B.At=B.Advance(Origin,Y);
    }
    TestTrue(TEXT("Redeemer Primary flies straight, Alt steers toward crosshair"),
        FMath::IsNearlyZero(A.Velocity.Y,.01) && B.Velocity.Y>0);
    const FVector Before=B.Velocity;
    B.At=B.Advance(Origin,Origin);
    TestTrue(TEXT("Guided Redeemer coasts with no guide"),B.Velocity==Before);
    B.At=B.Advance(Origin,-Before);
    TestTrue(TEXT("Guided Redeemer turns without stalling"),!B.Velocity.Equals(Before) &&
        FMath::IsNearlyEqual(B.Velocity.Size(),double(Rule(Crown,true).Speed),.001));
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

    uint8 Free=0;
    TestTrue(TEXT("Duet primary fires on press"),
        Trig.Step(Duet,true,false,Free,0,0.f).Event==ETriggerEvent::PrimaryFire);
    TestTrue(TEXT("Holding primary does not repeat after cooldown"),
        Trig.Step(Duet,true,false,Free,240,0.f).Event==ETriggerEvent::None);
    TestTrue(TEXT("Duet alternate repeats while held"),
        Trig.Step(Duet,false,true,Free,250,0.f).Event==ETriggerEvent::SecondaryFire &&
        Trig.Step(Duet,false,true,Free,375,0.f).Event==ETriggerEvent::SecondaryFire);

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
    uint8 VaultCharge = 4;
    Out = Trig.Step(Vault, false, true, VaultCharge, 0, 0.016f);
    TestEqual(TEXT("Alternate-only fires Bio Mega-Glob"), Out.Event, ETriggerEvent::SecondaryFire);
    TestTrue(TEXT("Alternate flag set"), Out.bAlternate);
    TestEqual(TEXT("Alternate spends 3 charges (4 -> 1)"), int32(VaultCharge), 1);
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
