#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"

// -----------------------------------------------------------------------------
// 3. SpaceCTF (Q3CTF4 — Twin floating space islands + mid Quad) [#363]
// -----------------------------------------------------------------------------
void AArenaState::BuildSpaceCTF()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-1950, -340, 172);
    for (const FVector& Start : {
        FVector(1950, 340, 172), FVector(-1950, 340, 172),
        FVector(1950, -340, 172), FVector(0, 0, 452)
    }) AddOpponent(Start);

    const FLinearColor Deck(.072f, .088f, .112f), Trim(.028f, .036f, .048f);
    const FLinearColor RedCol(1.f, .18f, .10f), BlueCol(.10f, .54f, 1.f), Gold(1.f, .78f, .18f);

    AddSpaceSky(*this);

    // Symmetrical Red (-X) and Blue (+X) space fortresses
    for (int32 Team = 0; Team < 2; ++Team)
    {
        const double Dir = Team == 0 ? -1. : 1.;
        const FLinearColor Accent = Team == 0 ? RedCol : BlueCol;
        // Main base deck (X = +-1950, Z = 80)
        AddDeck(*this, {Dir * 1950., 0., 80.}, {1080, 1480, 0}, Deck, Trim, Accent, 0);
        // Elevated Flag Sanctuary behind base (X = +-2620, Z = 280)
        AddDeck(*this, {Dir * 2620., 0., 280.}, {560, 760, 0}, Deck, Trim, Accent, 0);
        Surface({Dir * 2890., 0., 400.}, {32, 620, 240}, Trim, 1, true);
        BatchStatic({Dir * 2870., 0., 480.}, {8, 560, 14}, Accent, 6.f);
        // Dual ramps up to Flag Sanctuary
        for (double SY : {-1., 1.})
            AddRamp(*this, {Dir * 2040., SY * 220., 80.}, {Dir * 2340., SY * 220., 280.}, 180, Deck, 0);
        // Forward defensive cover walls
        for (double SY : {-1., 1.})
            Surface({Dir * 1540., SY * 333., 160.}, {32, 268, 160}, Trim, 1, true);
        // Twin void-crossing jump pads -> Central Quad Island & Flank Bridges
        AddPad(*this, {Dir * 1520., 0., 80.}, {Dir * 220., 0., 360.}, 1.15f, Gold);
        for (double SY : {-1., 1.})
            AddPad(*this, {Dir * 1560., SY * 620., 80.}, {Dir * 640., SY * 820., 120.}, 0.90f, Accent);
        AddLamp(*this, {Dir * 2050., 0., 480.}, Accent, 52.f, 1600.f);
    }

    // Central floating Quad Damage nexus (X = 0, Y = 0, Z = 360)
    AddDeck(*this, {0, 0, 360}, {680, 680, 0}, Deck, Trim, Gold, 0);
    AddLamp(*this, {0, 0, 560}, Gold, 46.f, 1100.f);

    // North & South narrow flank space bridges connecting Red <-> Blue (Y = +-820, Z = 120)
    for (double SY : {-1., 1.})
    {
        AddDeck(*this, {0., SY * 820., 120.}, {1720, 280, 0}, Deck, Trim, Gold, 0);
        AddPad(*this, {0., SY * 820., 120.}, {0., SY * 180., 360.}, 0.85f, Gold);
    }

    HealthItemPos = FVector(0, 0, 360);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -320)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
