#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"

// -----------------------------------------------------------------------------
// 1. LongestYard (Q3DM17 — The Longest Yard inspired space void arena) [#363]
// -----------------------------------------------------------------------------
void AArenaState::BuildLongestYard()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-480, -680, 92);
    for (const FVector& Start : {
        FVector(480, -680, 92), FVector(-480, 380, 92),
        FVector(480, 380, 92), FVector(0, 1280, 332)
    }) AddOpponent(Start);

    const FLinearColor Deck(.085f, .095f, .112f), Trim(.032f, .040f, .052f);
    const FLinearColor Amber(1.f, .62f, .12f), Cyan(.10f, .88f, 1.f), Violet(.74f, .24f, 1.f);

    AddSpaceSky(*this);

    // Lower main arena deck (Z = 0)
    AddDeck(*this, {0, -180, 0}, {1320, 1640, 0}, Deck, Trim, Amber, 0);
    AddLamp(*this, {0, -180, 380}, FLinearColor(1.f, .92f, .82f), 58.f, 1900.f);
    // Low cover ribs on main deck
    for (double SX : {-1., 1.})
    {
        Surface({SX * 340., -180., 68.}, {36, 360, 136}, Trim, 1, true);
        BatchStatic({SX * 340., -180., 138.}, {40, 360, 6}, Amber, 4.f);
    }

    // Mid Railgun terrace (Y = +1280, Z = 240)
    AddDeck(*this, {0, 1280, 240}, {960, 760, 0}, Deck, Trim, Cyan, 0);
    AddLamp(*this, {0, 1280, 500}, Cyan, 40.f, 1100.f);
    // Upper Rail overlook balcony (Y = +2140, Z = 440)
    AddDeck(*this, {0, 2140, 440}, {680, 460, 0}, Deck, Trim, Cyan, 0);
    Surface({0, 2350, 520}, {520, 28, 160}, Trim, 1, true);
    AddRamp(*this, {-260, 1640, 240}, {-260, 1910, 440}, 180, Deck, 0);
    AddRamp(*this, {260, 1640, 240}, {260, 1910, 440}, 180, Deck, 0);

    // High floating Quad / BFG bounce-pad island (Y = -1420, Z = 520)
    AddDeck(*this, {0, -1420, 520}, {660, 580, 0}, Deck, Trim, Violet, 0);
    AddLamp(*this, {0, -1420, 700}, Violet, 44.f, 950.f);

    // East & West flank jump islands (X = +-1180, Z = 180)
    for (double SX : {-1., 1.})
    {
        AddDeck(*this, {SX * 1180., -140., 180.}, {560, 920, 0}, Deck, Trim, Amber, 0);
        AddLamp(*this, {SX * 1180., -140., 440.}, FLinearColor(.92f, .86f, .78f), 32.f, 950.f);
        // Walkable sky-bridge from main deck up to flank
        AddRamp(*this, {SX * 660., -140., 0.}, {SX * 900., -140., 180.}, 240, Deck, 0);
        // Main-deck launch pads -> Mid Rail terrace
        AddPad(*this, {SX * 460., 512., 0.}, {SX * 280., 1160., 240.}, 0.95f, Cyan);
        // Flank launch pads -> High Quad/BFG island
        AddPad(*this, {SX * 1120., -460., 180.}, {SX * 160., -1360., 520.}, 1.15f, Violet);
    }
    // Central south launch pad -> High Quad/BFG island & Mid Rail return pad
    AddPad(*this, {0, -775, 0}, {0, -1340, 520}, 1.16f, Violet);
    AddPad(*this, {0, 1020, 240}, {0, 100, 0}, 0.95f, Amber);

    HealthItemPos = FVector(0, -180, 0);
    HazardZones.Add({FBox(FVector(-9000, -9000, -2500), FVector(9000, 9000, -340)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
