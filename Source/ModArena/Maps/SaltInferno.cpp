#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// ============================================================================
// Inferno (de_inferno) — Authentic CS 1.6 scale & layout (6800 x 5200 cm):
// - NO CS:GO stone Fountain in B! NO burnt Car in Banana!
// - Banana (masonry outer walls, Sandstone half-wall, wood crates/hay/spools)
//   -> gentle uphill ramp -> Bombsite B (wood double doors, Oranges, Newbox,
//   Spools, Dark, Church/Ruins) -> CT Construction
// - Mid + Second Mid + Boiler (wallbangable Drywall) + Arch + Library + CT wire fence
// - Elevated hollow penetrable WOOD Apartments floor (Z=148..168) + Drywall walls
//   + louvered wood shutters -> open wood-plank Balcony overhanging sunken A Pit
// - Bombsite A (Default/Quad wood stacks, Porch/Truck wood cart, Graveyard)
// ============================================================================
void AArenaState::BuildInferno()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Inferno"), 0, 0);

    const FLinearColor Cobble(.98f, .90f, .80f), Plaster(1.24f, 1.08f, .86f), Brick(.96f, .54f, .40f);
    const FLinearColor Sandstone(1.18f, 1.00f, .78f), WoodCrate(1.02f, .74f, .42f), WoodDark(.76f, .52f, .28f);
    const FLinearColor Roof(.98f, .46f, .30f), Carpet(.88f, .24f, .20f), Iron(.42f, .45f, .50f);
    const FLinearColor SiteA(.86f, .52f, .22f), SiteB(.88f, .64f, .28f);

    // ------------------------------------------------------------------------
    // Ground slabs tiled around sunken A Pit (X[1320..2440], Y[-2480..-1720], Z=-64)
    // ------------------------------------------------------------------------
    SaltBox(*this, -3400, -2600, 1320, 2600, -120, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, 1320, -1720, 3400, 2600, -120, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, 2440, -2600, 3400, -1720, -120, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, 1320, -2600, 2440, -2480, -120, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, 1320, -2480, 2440, -1720, -120, -64, Cobble * 0.86f, 0, ESaltMat::Brick); // Sunken Pit floor
    // Smooth step up from Pit to A Site (32 cm half-step, within default MaxStepHeight)
    SaltBox(*this, 1320, -1810, 1860, -1720, -64, -32, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, 2350, -2480, 2440, -1720, -64, -32, Cobble, 0, ESaltMat::Brick);

    // Solid impenetrable outer village masonry walls
    SaltBox(*this, -3400, -2600, -3280, 2600, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 3280, -2600, 3400, 2600, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -3280, -2600, 3280, -2480, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -3280, 2480, 3280, 2600, 0, 560, Brick, 0, ESaltMat::Brick);

    // ------------------------------------------------------------------------
    // T-Spawn divider & double wood doors toward Banana / Mid / Alt-Mid
    // ------------------------------------------------------------------------
    SaltBox(*this, -2540, -1040, -2400, -480, 0, 400, Brick, 0, ESaltMat::Brick);   // Mid / Alt-Mid villa pier
    SaltBox(*this, -2540, 360, -2400, 620, 0, 400, Brick, 0, ESaltMat::Brick);      // Mid / Banana pier
    // T-Spawn wood double doors framing Banana exit (gap Y[760..1120])
    SaltBox(*this, -2480, 620, -2420, 760, 0, 260, WoodDark, 5, ESaltMat::Wood);
    SaltBox(*this, -2480, 1120, -2420, 1280, 0, 260, WoodDark, 5, ESaltMat::Wood);
    SaltBox(*this, -2540, 1280, -2400, 2480, 0, 400, Brick, 0, ESaltMat::Brick);

    // ------------------------------------------------------------------------
    // Banana Corridor (North lane -> gentle uphill incline Z=0..48 -> B Site)
    // Authentic CS 1.6: masonry outer walls, Sandstone half-wall, wood crates/hay/spools
    // ------------------------------------------------------------------------
    SaltBox(*this, -2200, 580, 460, 720, 0, 420, Brick, 0, ESaltMat::Brick);        // South Banana masonry wall
    SaltBox(*this, 460, 580, 600, 720, 0, 420, Sandstone, 0, ESaltMat::Sandstone);  // Wallbangable Banana/Mid corner edge
    SaltBox(*this, -2200, 1860, 460, 2000, 0, 420, Brick, 0, ESaltMat::Brick);      // North Banana masonry wall
    SaltBox(*this, -2200, 2000, -2060, 2480, 0, 420, Brick, 0, ESaltMat::Brick);

    // Gentle uphill slope along Banana toward B Site (Z=0 -> Z=48)
    SaltRampX(*this, -1920, -1320, 1290, 1140, 0, 48, Cobble, 0);
    // Upper Banana + Bombsite B elevated cobblestone deck (Z=48)
    SaltBox(*this, -1320, 720, 600, 1860, 0, 48, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, 600, 760, 2480, 2480, 0, 48, Cobble, 0, ESaltMat::Brick);

    // Banana Half-Wall (iconic CS 1.6 wallbangable Sandstone planter wall — NO Car!)
    SaltBox(*this, -1180, 1120, -1080, 1620, 48, 160, Sandstone, 0, ESaltMat::Sandstone);
    // Banana wood logs / crates, hay bales, and cable spools (NO burnt car!)
    SaltBox(*this, -720, 740, -440, 940, 48, 156, WoodCrate, 5, ESaltMat::Wood);    // Stacked wood crates / logs
    SaltBox(*this, -180, 1480, 60, 1720, 48, 144, WoodCrate, 5, ESaltMat::Wood);    // Hay bale stack
    SaltBox(*this, 240, 980, 420, 1160, 48, 166, WoodDark, 5, ESaltMat::Wood);      // Cable spool lower/upper stack
    SaltBox(*this, 270, 1010, 390, 1130, 166, 232, WoodCrate, 5, ESaltMat::Wood);   // Spool top rim

    // ------------------------------------------------------------------------
    // Bombsite B (North-East, Z=48) — Wood double doors & crates, NO Fountain!
    // ------------------------------------------------------------------------
    // Subtle matte bomb-site border decal in B (NO cyan water/fountain basin!)
    Panel({1440, 1460, 50}, {460, 460, 3}, SiteB, 0.12f, false);
    // B Entrance wood double-door frame (wide gap Y[1140..1580])
    SaltBox(*this, 560, 720, 640, 980, 48, 420, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 560, 1580, 640, 1860, 48, 420, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 590, 980, 630, 1140, 48, 290, WoodDark, 5, ESaltMat::Wood);      // Left wood door leaf
    SaltBox(*this, 590, 1420, 630, 1580, 48, 290, WoodDark, 5, ESaltMat::Wood);     // Right wood door leaf
    // B Site crate stacks: Oranges, Default/Spools, Newbox, Dark
    SaltBox(*this, 960, 920, 1120, 1080, 48, 176, WoodCrate, 5, ESaltMat::Wood);    // First Oranges
    SaltBox(*this, 960, 1120, 1120, 1280, 48, 176, WoodCrate, 5, ESaltMat::Wood);   // Second Oranges
    SaltBox(*this, 1340, 1560, 1540, 1720, 48, 168, WoodCrate, 5, ESaltMat::Wood);  // Default B wood crate
    SaltBox(*this, 1420, 1300, 1560, 1440, 48, 124, WoodDark, 5, ESaltMat::Wood);   // Low spool cover
    SaltBox(*this, 1760, 1680, 1940, 1860, 48, 212, WoodCrate, 5, ESaltMat::Wood);  // Newbox stack
    // Dark alcove (North-East corner)
    SaltBox(*this, 1980, 2120, 2480, 2240, 48, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2260, 1880, 2420, 2040, 48, 158, WoodCrate, 5, ESaltMat::Wood);  // Dark crate cover
    // Church / Ruins separating B Site from CT Construction lane (wide gap Y[1300..1520] + Y[1680..2120])
    SaltBox(*this, 1980, 760, 2120, 1140, 48, 420, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 1980, 1520, 2120, 1680, 48, 420, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 1920, 1140, 2000, 1300, 48, 160, WoodDark, 5, ESaltMat::Wood);   // Ruins coffin/crate stack
    SaltLamp(this, {1440, 1460, 320}, FLinearColor(1.f, .86f, .64f), 2600.f, 1150.f);
    // Ramps descending from B Site deck (Z=48) to CT Construction / Arch (Z=0)
    SaltRampX(*this, 2480, 2780, 1560, 1520, 48, 0, Cobble, 0);                     // B Construction -> CT Spawn
    SaltRampY(*this, 1440, 760, 460, 600, 48, 0, Cobble, 0);                        // B Arch -> CT Mid

    // ------------------------------------------------------------------------
    // Mid + Boiler + Arch + Library + CT wire fence
    // ------------------------------------------------------------------------
    // Boiler building (South edge of Mid, wallbangable Drywall interior walls!)
    SaltBox(*this, -740, -560, 640, -520, 0, 380, Plaster, 0, ESaltMat::Drywall);   // Boiler north wall
    SaltBox(*this, -740, -980, -700, -560, 0, 380, Plaster, 0, ESaltMat::Drywall);  // Boiler west wall
    SaltBox(*this, -700, -980, -180, -940, 0, 380, Plaster, 0, ESaltMat::Drywall);  // Boiler south wall (left of stair)
    SaltBox(*this, 220, -980, 640, -940, 0, 380, Plaster, 0, ESaltMat::Drywall);    // Boiler south wall (right of stair)
    SaltBox(*this, 600, -940, 640, -740, 0, 380, Plaster, 0, ESaltMat::Drywall);    // Boiler east corner (Short gap Y[-740..-560])
    SaltLamp(this, {-140, -760, 310}, FLinearColor(1.f, .78f, .48f), 1900.f, 750.f);

    // Mid -> Arch piers & overhead lintel (Sandstone corners for authentic Mid/Arch wallbangs!)
    SaltBox(*this, 640, 60, 780, 220, 0, 420, Sandstone, 0, ESaltMat::Sandstone);   // Arch south pier
    SaltBox(*this, 640, 520, 780, 680, 0, 420, Brick, 0, ESaltMat::Brick);          // Arch north pier
    SaltBox(*this, 640, 220, 780, 520, 268, 420, Plaster, 0, ESaltMat::Brick);      // Archway overhead lintel
    // Library room (east of Arch linking Mid/Arch to CT Spawn & B Construction)
    SaltBox(*this, 1380, 180, 1420, 520, 0, 380, Plaster, 0, ESaltMat::Drywall);    // Library west drywall
    SaltBox(*this, 1420, 180, 2120, 220, 0, 380, Plaster, 0, ESaltMat::Drywall);    // Library south drywall
    SaltBox(*this, 2120, 180, 2160, 640, 0, 380, Plaster, 0, ESaltMat::Drywall);    // Library east wall (gap to CT/B)
    SaltBox(*this, 1620, 340, 1820, 460, 0, 148, WoodDark, 5, ESaltMat::Wood);      // Library bookshelf crate

    // Iconic CS 1.6 CT wire fence / gate overlooking Mid from CT Spawn (open firing gaps!)
    SaltBox(*this, 2340, -280, 2380, 120, 0, 48, Sandstone, 0, ESaltMat::Sandstone);
    SaltBox(*this, 2354, -270, 2366, -258, 48, 220, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 2354, -86, 2366, -74, 48, 220, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 2354, 98, 2366, 110, 48, 220, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 2356, -260, 2364, 100, 130, 140, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 2356, -260, 2364, 100, 206, 216, Iron, 1, ESaltMat::Metal);

    // ------------------------------------------------------------------------
    // Second Mid (Alt-Mid) -> Elevated Hollow WOOD Apartments + Drywall + Shutters
    // ------------------------------------------------------------------------
    SaltBox(*this, -2200, -1060, -1020, -960, 0, 380, Plaster, 0, ESaltMat::Drywall); // Alt-Mid north facade (wallbangable!)
    SaltRampX(*this, -1460, -960, -2000, 480, 0, 168, Cobble, 0);                     // T Ramp / Alt-Mid stairs up to Apps

    // Hollow elevated penetrable WOOD Apartments floor slab (Z=148..168 — open underpass below!)
    SaltBox(*this, -960, -2480, 760, -1520, 148, 168, WoodCrate, 5, ESaltMat::Wood);
    // Support brick corners (open walkway underneath along Y[-2360..-1640])
    SaltBox(*this, -960, -2480, -860, -2380, 0, 148, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 660, -2480, 760, -2380, 0, 148, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -960, -1620, -860, -1520, 0, 148, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 660, -1620, 760, -1520, 0, 148, Brick, 0, ESaltMat::Brick);
    // Red-carpet hallway strip inside Apartments (non-colliding visual cue)
    Panel({-100, -1960, 170}, {1620, 180, 2}, Carpet, 0.f, false);

    // Boiler stair ramp ascending from Boiler room (Y=-980, Z=0) straight into Apartments (Y=-1520, Z=168)
    SaltRampY(*this, 20, -980, -1520, 340, 0, 168, Cobble, 0);

    // Wallbangable Apartments Drywall facade overlooking Mid/Alt-Mid with window & louvered wood shutters
    // Open doorway X[-150..190] connects directly to the top of the Boiler stair ramp!
    SaltBox(*this, -960, -1556, -740, -1520, 168, 412, Plaster, 0, ESaltMat::Drywall);
    SaltBox(*this, -740, -1556, -360, -1520, 168, 252, Plaster, 0, ESaltMat::Drywall); // Window 1 sill (wallbang below shutter!)
    SaltBox(*this, -740, -1556, -360, -1520, 368, 412, Plaster, 0, ESaltMat::Drywall); // Window 1 header
    SaltBox(*this, -360, -1556, -150, -1520, 168, 412, Plaster, 0, ESaltMat::Drywall);
    SaltBox(*this, 190, -1556, 360, -1520, 168, 412, Plaster, 0, ESaltMat::Drywall);
    SaltBox(*this, 360, -1556, 720, -1520, 168, 252, Plaster, 0, ESaltMat::Drywall);  // Window 2 sill
    SaltBox(*this, 360, -1556, 720, -1520, 368, 412, Plaster, 0, ESaltMat::Drywall);  // Window 2 header
    SaltBox(*this, 720, -1556, 760, -1520, 168, 412, Plaster, 0, ESaltMat::Drywall);
    // Louvered wood window shutters (penetrable Wood, open middle firing gap)
    SaltBox(*this, -740, -1546, -660, -1530, 252, 368, WoodDark, 5, ESaltMat::Wood);
    SaltBox(*this, -440, -1546, -360, -1530, 252, 368, WoodDark, 5, ESaltMat::Wood);
    SaltBox(*this, 360, -1546, 440, -1530, 252, 368, WoodDark, 5, ESaltMat::Wood);
    SaltBox(*this, 640, -1546, 720, -1530, 252, 368, WoodDark, 5, ESaltMat::Wood);

    // Interior wallbangable Drywall room dividers inside Apartments (wide doorways Y[-2160..-1900])
    SaltBox(*this, -340, -2480, -304, -2160, 168, 404, Plaster, 0, ESaltMat::Drywall);
    SaltBox(*this, -340, -1900, -304, -1556, 168, 404, Plaster, 0, ESaltMat::Drywall);
    SaltBox(*this, 260, -2480, 296, -2160, 168, 404, Plaster, 0, ESaltMat::Drywall);
    SaltBox(*this, 260, -1900, 296, -1556, 168, 404, Plaster, 0, ESaltMat::Drywall);
    // Thin wood ceiling overhang over Apartments interior
    SaltBox(*this, -960, -2480, 760, -1520, 404, 424, Roof, 5, ESaltMat::Wood);
    SaltLamp(this, {-40, -2000, 355}, FLinearColor(1.f, .82f, .54f), 2600.f, 1050.f);

    // Open wood-plank Balcony deck overhanging A Pit (vertical floorbang Balcony <-> Pit!)
    SaltBox(*this, 760, -2480, 1380, -1680, 152, 168, WoodCrate, 5, ESaltMat::Wood);
    // Two slim posts + open iron railing along North/East balcony edge
    SaltBox(*this, 760, -1700, 780, -1680, 0, 264, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 1356, -1700, 1380, -1680, -64, 264, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 780, -1694, 1356, -1686, 252, 262, Iron, 1, ESaltMat::Metal);
    SaltBox(*this, 780, -1694, 1356, -1686, 206, 214, Iron, 1, ESaltMat::Metal);
    // Balcony drop ramp landing cleanly on Graveyard / East Pit rim (Z=0)
    SaltRampX(*this, 1380, 1920, -2220, 380, 168, 0, Cobble, 0);

    // ------------------------------------------------------------------------
    // Bombsite A Courtyard, Porch/Truck & Graveyard (Z=0)
    // ------------------------------------------------------------------------
    Panel({1620, -1120, 2}, {460, 460, 3}, SiteA, 0.12f, false);
    SaltBox(*this, 1480, -1180, 1620, -1040, 0, 132, WoodCrate, 5, ESaltMat::Wood); // Default A crate
    SaltBox(*this, 1640, -1020, 1790, -880, 0, 192, WoodCrate, 5, ESaltMat::Wood);  // Quad stack
    SaltBox(*this, 1020, -740, 1240, -560, 0, 122, WoodDark, 5, ESaltMat::Wood);    // Porch / Truck wood cart
    SaltBox(*this, 1960, -1640, 2120, -1480, 0, 124, WoodCrate, 5, ESaltMat::Wood); // Pit/A rim crate
    // Graveyard corner cover (East wall overlooking A)
    SaltBox(*this, 2660, -2040, 2800, -1620, 0, 118, Sandstone, 0, ESaltMat::Sandstone);
    SaltBox(*this, 2820, -1380, 2960, -1220, 0, 136, WoodDark, 5, ESaltMat::Wood);
    SaltLamp(this, {1620, -1120, 320}, FLinearColor(1.f, .88f, .68f), 2600.f, 1200.f);

    // Terracotta parapet roof caps along Banana/Perimeter walls for village silhouette
    SaltBox(*this, -2220, 560, 620, 740, 420, 444, Roof, 0, ESaltMat::Brick);
    SaltBox(*this, -2220, 1840, 480, 2020, 420, 444, Roof, 0, ESaltMat::Brick);
    // Warm interior fill lights inside covered Apartments & Banana (prevent black shadow crush)
    SaltLamp(this, {-360, -1980, 340}, FLinearColor(1.f, .90f, .70f), 3800.f, 1400.f);
    SaltLamp(this, {340, -1980, 340}, FLinearColor(1.f, .90f, .70f), 3800.f, 1400.f);
    SaltLamp(this, {-500, 1300, 360}, FLinearColor(1.f, .92f, .76f), 2800.f, 1400.f);
    SaltLamp(this, {-1250, 1150, 320}, FLinearColor(1.f, .90f, .72f), 3200.f, 1400.f);
    SaltLamp(this, {-560, 920, 340}, FLinearColor(1.f, .90f, .72f), 3000.f, 1400.f);
    SaltLamp(this, {-1120, -400, 360}, FLinearColor(1.f, .90f, .74f), 3200.f, 1500.f);
    SaltLamp(this, {-900, 1280, 480}, FLinearColor(1.f, .92f, .78f), 3200.f, 1800.f);
    SaltLamp(this, {400, -120, 520}, FLinearColor(1.f, .92f, .78f), 3400.f, 1900.f);

    // Decorative non-colliding Mediterranean village backdrop silhouettes outside perimeter (SkylineArt)
    auto Backdrop = [this](FVector At, FVector Sz, FLinearColor Col) {
        if (auto* P = Panel(At, Sz, Col, 0.f, false)) { P->ComponentTags.Add(TEXT("SkylineArt")); P->ComponentTags.Add(TEXT("W2Placeholder")); P->SetCastShadow(false); }
    };
    const FLinearColor Cream(1.18f, 1.06f, .86f), Ochre(1.14f, .88f, .54f), VillaRed(.94f, .44f, .30f);
    const FLinearColor Cypress(.18f, .34f, .16f), Shutter(.22f, .34f, .24f);
    for (int32 I = -3; I <= 3; ++I)
    {
        const double H = 680. + ((I * 197) & 3) * 145.;
        const double X = 3760.;
        const double Y = I * 860.;
        Backdrop({X, Y, H * 0.5}, {460., 760., H}, (I & 1) ? Cream : Ochre);
        Backdrop({X, Y, H + 38.}, {520., 810., 76.}, Roof);
        Backdrop({X - 236., Y - 140., H * 0.65}, {12., 92., 128.}, Shutter);
        Backdrop({X - 236., Y + 140., H * 0.65}, {12., 92., 128.}, Shutter);
    }
    for (int32 I = -4; I <= 4; ++I)
    {
        const double H = 660. + ((I * 131 + 17) & 3) * 135.;
        const double X = I * 880.;
        const double Y = -2980.;
        Backdrop({X, Y, H * 0.5}, {780., 460., H}, (I & 1) ? VillaRed : Cream);
        Backdrop({X, Y, H + 38.}, {830., 520., 76.}, Roof);
        if (I % 2 == 0) Backdrop({X + 410., Y + 250., 340.}, {90., 90., 680.}, Cypress);
    }
    for (int32 I = -3; I <= 3; ++I)
    {
        const double H = 720. + ((I * 89 + 5) & 3) * 120.;
        const double X = I * 1020.;
        const double Y = 2980.;
        Backdrop({X, Y, H * 0.5}, {840., 460., H}, (I & 1) ? Ochre : Cream);
        Backdrop({X, Y, H + 38.}, {890., 520., 76.}, Roof);
    }

    SaltSky(this, FRotator(-42, -48, 0), FLinearColor(1.f, .88f, .72f), 7.2f, FLinearColor(.94f, .76f, .58f), 0.012f);
    DressArena();
}
