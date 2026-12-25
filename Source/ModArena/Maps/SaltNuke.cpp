#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// ============================================================================
// Nuke (de_nuke) — Authentic vertical stacked power-plant specification:
// - Upper Bombsite A (Z=260) directly stacked above Lower Bombsite B (Z=0)!
// - Lobby -> Squeaky Door & Hut (wallbangable Sheet Metal!) -> A Site
// - Twin Reactor Silos (impenetrable Brick/Heavy Steel core) + Heaven catwalk (Z=420)
// - Outside Yard with Red Container / Garage (wallbangable Sheet Metal) + Secret stairs to B
// - Ramp Room connecting Lobby/A directly down to Lower B Containment
// ============================================================================
void AArenaState::BuildNuke()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Nuke"), 0, 0);

    const FLinearColor Concrete(.30f, .33f, .37f), BrickWall(.24f, .26f, .30f), Steel(.18f, .23f, .30f);
    const FLinearColor Yellow(.90f, .68f, .12f), RedBox(.72f, .18f, .14f), BlueBox(.16f, .38f, .58f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Lower deck (B Site + Yard + Spawns) & heavy masonry perimeter (impenetrable Brick)
    SaltBox(*this, -2600, -1900, 2600, 1900, -80, 0, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -2600, -1900, -2480, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, 2480, -1900, 2600, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, -2480, -1900, 2480, -1780, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, -2480, 1780, 2480, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);

    // Upper Bombsite A Reactor Deck (Z=260) directly stacked above Lower Bombsite B (Z=0)!
    // Sheet-metal floor grate center allows vertical A-to-B wallbangs!
    SaltBox(*this, 60, -960, 1480, 560, 232, 260, Steel, 1, ESaltMat::Metal);
    Panel({760, -240, 263}, {440, 440, 4}, SiteA, 1.5f, false);
    Panel({760, 240, 3}, {440, 440, 4}, SiteB, 1.5f, false);

    // Iconic Twin Nuclear Reactor Silos (heavy impenetrable core on A and B)
    SaltBox(*this, 640, -340, 880, -120, 260, 470, Yellow, 1, ESaltMat::Brick);
    SaltBox(*this, 640, 120, 880, 360, 0, 232, Yellow, 1, ESaltMat::Brick);

    // A-Site Hut & Squeaky Sheet-Metal Enclosure (iconic CS wallbangable sheet metal!)
    SaltBox(*this, 60, -480, 340, -445, 260, 470, Steel, 5, ESaltMat::Metal);      // Hut north sheet metal
    SaltBox(*this, 310, -445, 340, -180, 260, 470, Steel, 5, ESaltMat::Metal);     // Hut east wall (wallbangable!)
    SaltBox(*this, 60, -880, 90, -680, 260, 460, BlueBox, 5, ESaltMat::Metal);     // Squeaky metal door

    // Heaven Catwalk overlooking Bombsite A (Z=420) + Ramp from CT side
    SaltBox(*this, 1280, -960, 1620, 220, 396, 420, Steel, 1, ESaltMat::Metal);
    SaltRampY(*this, 1450, 220, 620, 260, 420, 260, Steel, 1);

    // West Lobby Ramp (ground -> Upper A) & East CT Ramp (ground -> Upper A)
    SaltRampX(*this, -540, 60, -260, 340, 0, 260, Concrete, 0);
    SaltRampX(*this, 2080, 1480, -260, 340, 0, 260, Concrete, 0);

    // North Ramp Room connecting Lobby directly to Lower B Containment (Z=0)
    SaltBox(*this, -180, -1780, -60, -960, 0, 420, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, 320, -1380, 460, -1180, 0, 130, BlueBox, 5, ESaltMat::Metal);   // Ramp headshot box

    // Lower Bombsite B Interior Lighting & Wallbangable Toxic / Control Metal Partitions
    SaltLamp(this, {760, 240, 195}, FLinearColor(.75f, .92f, 1.f), 3200.f, 1250.f);
    SaltLamp(this, {260, 120, 195}, FLinearColor(1.f, .86f, .52f), 2600.f, 1050.f);
    SaltBox(*this, 220, -80, 252, 340, 0, 230, Steel, 5, ESaltMat::Metal);         // B Double-door metal partition
    SaltBox(*this, 1180, -60, 1212, 320, 0, 230, Steel, 5, ESaltMat::Metal);       // Control room metal wall

    // Outside Yard (South lane): Red Container, Garage, & Silo boxes (wallbangable Sheet Metal!)
    SaltBox(*this, -420, 1040, 20, 1220, 0, 165, RedBox, 5, ESaltMat::Metal);      // Iconic Red Container
    SaltBox(*this, 560, 1120, 960, 1300, 0, 165, BlueBox, 5, ESaltMat::Metal);     // Blue Container
    SaltBox(*this, -960, 740, -760, 960, 0, 175, Yellow, 5, ESaltMat::Metal);      // Marshmallow Silo crate
    SaltBox(*this, 1440, 920, 1760, 1120, 0, 165, Steel, 5, ESaltMat::Metal);      // Garage cover

    SaltSky(this, FRotator(-46, 68, 0), FLinearColor(.92f, .96f, 1.f), 5.4f, FLinearColor(.68f, .76f, .84f), 0.012f);
    DressArena();
}
