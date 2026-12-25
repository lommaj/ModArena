#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// ============================================================================
// Inferno (de_inferno) — Authentic Italian village specification:
// - Mid + Second Mid / Apartments (elevated plaster balcony, wallbangable drywall!)
// - Banana corridor (solid Brick outer walls, Sandstone Half-Wall, Wood Car/Logs) -> B Site Fountain
// - Arch & Boiler connectors -> Bombsite A courtyard + Pit + Graveyard
// ============================================================================
void AArenaState::BuildInferno()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Inferno"), 0, 0);

    const FLinearColor Cobble(.46f, .41f, .36f), Plaster(.78f, .64f, .46f), Brick(.54f, .25f, .17f);
    const FLinearColor WoodCrate(.48f, .30f, .14f), Roof(.60f, .24f, .15f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Cobblestone ground & solid brick village perimeter walls (impenetrable)
    SaltBox(*this, -2700, -2000, 2700, 2000, -80, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, -2700, -2000, -2580, 2000, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2580, -2000, 2700, 2000, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2580, -2000, 2580, -1880, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2580, 1880, 2580, 2000, 0, 540, Brick, 0, ESaltMat::Brick);

    // T-Spawn bridge/ramp divider splitting Mid vs Alt-Mid (solid brick villa spine)
    SaltBox(*this, -1580, -760, -1440, -120, 0, 380, Brick, 0, ESaltMat::Brick);
    // Banana corridor (North-West -> North-East to B Site)
    SaltBox(*this, -1280, 420, 320, 560, 0, 400, Brick, 0, ESaltMat::Brick);       // South Banana brick wall
    SaltBox(*this, -1280, 1480, 320, 1600, 0, 400, Brick, 0, ESaltMat::Brick);     // North Banana brick wall
    SaltBox(*this, -560, 920, -440, 1260, 0, 112, Plaster, 0, ESaltMat::Sandstone);// Banana Half-Wall (wallbangable!)
    SaltBox(*this, -160, 680, -20, 880, 0, 115, WoodCrate, 5, ESaltMat::Wood);     // Banana Car/Logs cover
    SaltBox(*this, 180, 1120, 280, 1340, 0, 110, WoodCrate, 5, ESaltMat::Wood);    // Sandbags corner

    // Bombsite B (North-East): Central stone Fountain (Brick base) + Oranges/Newbox/Coffins (Wood)
    Panel({1260, 1280, 3}, {480, 480, 4}, SiteB, 1.4f, false);
    SaltBox(*this, 1160, 1180, 1360, 1380, 0, 88, Brick, 0, ESaltMat::Brick);      // Stone Fountain (impenetrable!)
    SaltBox(*this, 880, 940, 1010, 1080, 0, 125, WoodCrate, 5, ESaltMat::Wood);    // First Oranges
    SaltBox(*this, 880, 1100, 1010, 1220, 0, 125, WoodCrate, 5, ESaltMat::Wood);   // Second Oranges
    SaltBox(*this, 1520, 1440, 1660, 1580, 0, 165, WoodCrate, 5, ESaltMat::Wood);  // Newbox
    SaltBox(*this, 1680, 980, 1820, 1180, 0, 130, WoodCrate, 5, ESaltMat::Wood);   // Coffins / Construction cover
    // CT-to-B Church Archway divider (brick piers)
    SaltBox(*this, 680, 420, 800, 860, 0, 400, Brick, 0, ESaltMat::Brick);

    // Mid -> Arch & Boiler buildings (plaster drywall interiors — wallbangable!)
    SaltBox(*this, -640, -680, 460, -580, 0, 380, Plaster, 0, ESaltMat::Drywall);  // Boiler north plaster wall
    SaltBox(*this, 420, -680, 520, -140, 0, 380, Plaster, 0, ESaltMat::Drywall);   // Short/Arch corner plaster wall
    // Elevated Apartments Balcony overlooking Bombsite A (Z=160, drywall partitions — wallbangable!)
    SaltBox(*this, -960, -1880, 620, -1360, 0, 160, Plaster, 0, ESaltMat::Brick);
    SaltRampX(*this, -1380, -960, -1620, 320, 0, 160, Cobble, 0);                  // T Apartments Stairs
    SaltRampX(*this, 620, 1020, -1620, 320, 160, 0, Cobble, 0);                    // Balcony drop ramp to A Pit
    SaltBox(*this, -420, -1390, 540, -1350, 160, 260, Plaster, 0, ESaltMat::Drywall); // Wallbangable Apartments wall!
    SaltBox(*this, 120, -1860, 180, -1580, 160, 380, Plaster, 0, ESaltMat::Drywall);  // Interior Apartments divider
    SaltLamp(this, {-180, -1620, 340}, FLinearColor(1.f, .82f, .55f), 2400.f, 950.f);

    // Bombsite A Courtyard + Default Crates + Pit & Graveyard cover
    Panel({1360, -1180, 3}, {480, 480, 4}, SiteA, 1.4f, false);
    SaltBox(*this, 1240, -1240, 1370, -1110, 0, 130, WoodCrate, 5, ESaltMat::Wood); // Default A crate
    SaltBox(*this, 1380, -1100, 1500, -980, 0, 185, WoodCrate, 5, ESaltMat::Wood);  // Quad stack
    SaltBox(*this, 1840, -1560, 1980, -1360, 0, 120, Roof, 5, ESaltMat::Wood);      // Pit / Graveyard wood cover
    SaltBox(*this, 960, -860, 1100, -740, 0, 115, WoodCrate, 5, ESaltMat::Wood);    // Truck / Porch cover

    SaltSky(this, FRotator(-34, 42, 0), FLinearColor(1.f, .84f, .64f), 6.0f, FLinearColor(.90f, .68f, .48f), 0.015f);
    DressArena();
}
