#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"

// -----------------------------------------------------------------------------
// 6. Morpheus (UT99 DM-Morpheus — 3 low-grav skyscraper rooftops) [#368]
// -----------------------------------------------------------------------------
void AArenaState::BuildMorpheus()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-1460, -214, 212);
    for (const FVector& Start : {
        FVector(1460, 214, 212), FVector(0, 0, 412),
        FVector(-1460, 214, 212), FVector(1460, -214, 212)
    }) AddOpponent(Start);

    const FLinearColor Roof(.082f, .090f, .106f), Glass(.045f, .062f, .092f), Trim(.022f, .028f, .038f);
    const FLinearColor Cyan(.12f, .86f, 1.f), Gold(1.f, .72f, .16f), Violet(.68f, .24f, 1.f);

    AddSpaceSky(*this);

    // Three towering skyscraper rooftops (West Z=120, Center Z=320, East Z=120)
    const double TowerX[3] = {-1460., 0., 1460.};
    const double TowerZ[3] = {120., 320., 120.};
    const FLinearColor TowerCol[3] = {Cyan, Gold, Violet};
    for (int32 T = 0; T < 3; ++T)
    {
        const double X = TowerX[T], Z = TowerZ[T];
        AddDeck(*this, {X, 0., Z}, {920, 1280, 0}, Roof, Trim, TowerCol[T], 0);
        // Deep skyscraper facade dropping into the night abyss (cosmetic)
        BatchStatic({X, 0., Z - 1100.}, {880, 1240, 2140}, Glass);
        for (int32 F = 1; F <= 6; ++F)
            BatchStatic({X, 0., Z - F * 280.}, {892, 1252, 16}, TowerCol[T], 2.5f);
        // Rooftop penthouse cover boxes
        for (double SY : {-1., 1.})
            Surface({X, SY * 420., Z + 80.}, {320, 120, 160}, Trim, 1, true);
        AddLamp(*this, {X, 0., Z + 420.}, TowerCol[T], 48.f, 1500.f);
    }

    // Targeted rooftop-to-rooftop jump pads arcing cleanly across the skyscraper gaps
    AddPad(*this, {-1130, 0, 120}, {-280, 0, 320}, 1.05f, Cyan);
    AddPad(*this, {1130, 0, 120}, {280, 0, 320}, 1.05f, Violet);
    AddPad(*this, {-340, 360, 320}, {-1240, 280, 120}, 0.95f, Gold);
    AddPad(*this, {340, -360, 320}, {1240, -280, 120}, 0.95f, Gold);
    // Outer high-speed cross-rooftop flank pads
    AddPad(*this, {-1190, -512, 120}, {-278, -510, 320}, 1.15f, Cyan);
    AddPad(*this, {1190, 512, 120}, {278, 510, 320}, 1.15f, Violet);

    HealthItemPos = FVector(0, 0, 320);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -340)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
