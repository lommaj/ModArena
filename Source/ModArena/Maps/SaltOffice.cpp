#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// ============================================================================
// Office (cs_office) — Authentic winter hostage-rescue specification:
// - Exterior snow courtyard (CT Spawn + Rescue Zone) + impenetrable Brick facade
// - Garage, Main Front Hall, and Long Hall entrances into corporate interior
// - Paper Room, Projector Room, Conference Room, Cubicle Farm (wallbangable Drywall & Wood!)
// - Two Hostages in East Interior Offices (Projector & Paper/Back Office)
// ============================================================================
void AArenaState::BuildOffice()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Office"), 0, 0);

    const FLinearColor Snow(.82f, .86f, .92f), Carpet(.24f, .29f, .36f), Brick(.48f, .24f, .20f);
    const FLinearColor Drywall(.80f, .78f, .72f), DeskWood(.46f, .30f, .16f), MetalVan(.24f, .32f, .40f);
    const FLinearColor RescueCol(.14f, 1.f, .46f), HostageCol(1.f, .76f, .14f);

    // Exterior snow courtyard (West) + interior corporate carpet (East)
    SaltBox(*this, -2500, -1800, -160, 1800, -80, 0, Snow, 2, ESaltMat::Brick);
    SaltBox(*this, -160, -1800, 2500, 1800, -80, 0, Carpet, 0, ESaltMat::Brick);
    // Solid Brick exterior perimeter walls (impenetrable!)
    SaltBox(*this, -2500, -1800, -2380, 1800, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2380, -1800, 2500, 1800, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2380, -1800, 2380, -1680, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2380, 1680, 2380, 1800, 0, 520, Brick, 0, ESaltMat::Brick);

    // CT Rescue Zone in West snow courtyard + parked van & crates
    Panel(SaltMap::RescueZone(TEXT("Office")) + FVector(0, 0, 3), {480, 480, 4}, RescueCol, 1.6f, false);
    SaltBox(*this, -1380, -680, -1040, -480, 0, 145, MetalVan, 5, ESaltMat::Metal); // Parked swat van
    SaltBox(*this, -1240, 560, -1060, 740, 0, 115, DeskWood, 5, ESaltMat::Wood);    // Snow courtyard crates
    SaltBox(*this, -760, -120, -640, 120, 0, 115, DeskWood, 5, ESaltMat::Wood);     // Fountain/planter box

    // Solid Brick building facade separating snow courtyard from office interior
    // Three wide entrances: North Garage (Y=1020..1460), Center Lobby (Y=-220..220), South Long Hall (Y=-1460..-1020)
    SaltBox(*this, -240, -1680, -120, -1460, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, -1020, -120, -220, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, 220, -120, 1020, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, 1460, -120, 1680, 0, 400, Brick, 0, ESaltMat::Brick);

    // Interior Office Drywall Partitions (ALL wallbangable Drywall — iconic cs_office gunplay!)
    // Main Corridor walls dividing North (Paper / Garage), Center (Cubicles / Conference), South (Projector / Long Hall)
    SaltBox(*this, 180, -560, 960, -515, 0, 360, Drywall, 0, ESaltMat::Drywall);    // South corridor drywall
    SaltBox(*this, 180, 515, 960, 560, 0, 360, Drywall, 0, ESaltMat::Drywall);      // North corridor drywall
    SaltBox(*this, 960, -1260, 1005, -860, 0, 360, Drywall, 0, ESaltMat::Drywall);  // Projector room wall (wallbangable!)
    SaltBox(*this, 960, 860, 1005, 1260, 0, 360, Drywall, 0, ESaltMat::Drywall);    // Paper room wall (wallbangable!)
    SaltBox(*this, 1540, -320, 1585, 320, 0, 360, Drywall, 0, ESaltMat::Drywall);   // T-Spawn center divider

    // Cubicle Farm, Paper Pallets & Conference Desks (wallbangable Wood & Drywall!)
    for (double X : {260.0, 680.0, 1180.0})
    {
        SaltBox(*this, X - 65, -180, X + 65, -60, 0, 108, DeskWood, 5, ESaltMat::Wood);
        SaltBox(*this, X - 65, 60, X + 65, 180, 0, 108, DeskWood, 5, ESaltMat::Wood);
    }
    SaltBox(*this, 420, -1160, 560, -980, 0, 112, DeskWood, 5, ESaltMat::Wood);     // Long Hall desks
    SaltBox(*this, 420, 980, 560, 1160, 0, 118, DeskWood, 5, ESaltMat::Wood);       // Paper pallets
    SaltBox(*this, 1560, -1020, 1700, -860, 0, 112, DeskWood, 5, ESaltMat::Wood);   // Projector table
    SaltBox(*this, 1620, 840, 1780, 1020, 0, 112, DeskWood, 5, ESaltMat::Wood);     // Back office desk

    // Hostage room beacons & warm overhead office lights
    Panel({1280, -760, 3}, {260, 260, 4}, HostageCol, 1.4f, false);
    Panel({1380, 720, 3}, {260, 260, 4}, HostageCol, 1.4f, false);
    SaltLamp(this, {580, 0, 320}, FLinearColor(1.f, .95f, .86f), 2800.f, 1300.f);
    SaltLamp(this, {1320, -760, 320}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);
    SaltLamp(this, {1380, 720, 320}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);

    SaltSky(this, FRotator(-32, 35, 0), FLinearColor(.88f, .93f, 1.f), 5.2f, FLinearColor(.78f, .84f, .92f), 0.016f);
    DressArena();
}
