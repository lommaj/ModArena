#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// ============================================================================
// Office (cs_office) — Authentic CS 1.6 2-level hostage-rescue layout (6200 x 4600 cm):
// - Z=0 Exterior Snow Courtyard (CT Spawn, Rescue Zone, APC, crates, impenetrable Brick)
// - Garage (Z=0, partially raised 12 cm roll-up metal shutter) + Garage Ramp (0->192)
// - Front Stairs & Side Stairs ascending from Courtyard to 2nd-floor corporate interior (Z=192)
// - Elevated 2nd-floor corporate interior (Z=192): Main Hall, Long Hall, Paper Room,
//   Projector Room, Conference Room, Kitchen/Back Office (T Spawn + 2 Hostages)
// - Wallbangable Drywall partitions, Wood desks/orange-framed doors, and framed
//   2nd-floor window sightlines overlooking the snowy courtyard!
// ============================================================================
void AArenaState::BuildOffice()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Office"), 0, 0);

    const FLinearColor Snow(1.42f, 1.48f, 1.60f), Carpet(.48f, .56f, .70f), Brick(1.22f, .68f, .52f);
    const FLinearColor Drywall(1.18f, 1.15f, 1.08f), Stripe(1.12f, .82f, .24f), DoorOrange(.96f, .58f, .26f);
    const FLinearColor DeskWood(.96f, .68f, .38f), SofaBlue(.30f, .44f, .72f), MetalVan(.38f, .48f, .60f);
    const FLinearColor Concrete(.78f, .82f, .86f), RescueCol(.18f, .92f, .48f), HostageCol(1.f, .78f, .20f);

    // ------------------------------------------------------------------------
    // Z=0 Lower Level: Exterior Snow Courtyard (West) & Garage Floor (North-West)
    // ------------------------------------------------------------------------
    SaltBox(*this, -3100, -2300, -360, 2300, -80, 0, Snow, 0, ESaltMat::Brick);
    if (auto* P = Panel({-1730, 0, 1}, {2740, 4600, 2}, Snow, 0.f, false)) P->ComponentTags.Add(TEXT("W2Placeholder"));
    SaltBox(*this, -360, -2300, 3100, 2300, -80, 0, Concrete, 0, ESaltMat::Brick);
    // Solid Brick exterior perimeter walls (impenetrable)
    SaltBox(*this, -3100, -2300, -2980, 2300, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2980, -2300, 3100, 2300, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2980, -2300, 2980, -2180, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2980, 2180, 2980, 2300, 0, 560, Brick, 0, ESaltMat::Brick);

    // CT Rescue Zone, SWAT APC, snow crates & planter box
    Panel(SaltMap::RescueZone(TEXT("Office")) + FVector(0, 0, 3), {480, 480, 4}, RescueCol, 1.6f, false);
    // Multi-part SWAT APC in the snow courtyard (collision footprint; visuals replaced by SM_SC_Office)
    SaltBox(*this, -1780, -560, -1240, -260, 28, 152, MetalVan, 5, ESaltMat::Metal);     // Main armored hull
    SaltBox(*this, -1240, -550, -1080, -270, 28, 108, MetalVan, 5, ESaltMat::Metal);     // Front hood/glacis
    auto W2Deco = [this](FVector At, FVector Sz, FLinearColor Col, float Glow = 0.f) {
        if (auto* P = Panel(At, Sz, Col, Glow, false)) P->ComponentTags.Add(TEXT("W2Placeholder"));
    };
    W2Deco({-1232, -410, 128}, {18, 232, 34}, FLinearColor(.10f, .16f, .24f), 0.1f);     // Tinted windshield bar
    for (double WX : {-1660., -1240.}) for (double WY : {-578., -242.})
        W2Deco({WX, WY, 34}, {82, 36, 68}, FLinearColor(.08f, .09f, .10f));              // Chunky rubber tires
    W2Deco({-1540, -410, 166}, {120, 120, 28}, MetalVan * 0.8f);                         // Roof turret hatch
    W2Deco({-1340, -460, 164}, {26, 70, 16}, FLinearColor(.95f, .12f, .10f), 2.2f);      // Red lightbar
    W2Deco({-1340, -360, 164}, {26, 70, 16}, FLinearColor(.10f, .44f, 1.f), 2.2f);       // Blue lightbar
    for (double HY : {-500., -320.})
        W2Deco({-1076, HY, 78}, {8, 36, 18}, FLinearColor(1.f, .96f, .80f), 2.4f);       // Headlights
    SaltBox(*this, -1680, 740, -1460, 960, 0, 118, DeskWood, 5, ESaltMat::Wood);    // Snow courtyard dumpster/crate
    SaltBox(*this, -1260, -1180, -1080, -980, 0, 112, DeskWood, 5, ESaltMat::Wood);
    SaltBox(*this, -1060, 240, -920, 520, 0, 96, Concrete, 0, ESaltMat::Sandstone); // Courtyard planter box

    // ------------------------------------------------------------------------
    // Z=192 Elevated 2nd-Floor Office Slab (cut cleanly around Garage X[-360..520], Y[1120..2180])
    // ------------------------------------------------------------------------
    SaltBox(*this, 520, -2180, 2980, 2180, 172, 192, Carpet, 0, ESaltMat::Brick);
    SaltBox(*this, -360, -2180, 520, 1120, 172, 192, Carpet, 0, ESaltMat::Brick);
    // Garage containment wall separating Garage from lower structural void
    SaltBox(*this, -360, 1090, 520, 1120, 0, 172, Concrete, 0, ESaltMat::Brick);

    // Three ascending routes from Z=0 Snow Courtyard / Garage -> Z=192 2nd Floor + side curbs (+14 cm clear of ramp face)
    SaltRampX(*this, -880, -360, -120, 360, 0, 192, Concrete, 0);                   // Front Stairs -> Main Hall
    for (double SY : {-326., 86.})
        W2Deco({-620., SY, 98.}, {520., 24., 196.}, Concrete * 1.15f);
    SaltRampX(*this, -880, -360, -1580, 340, 0, 192, Concrete, 0);                  // Side Stairs -> Long Hall
    for (double SY : {-1776., -1384.})
        W2Deco({-620., SY, 98.}, {520., 24., 196.}, Concrete * 1.15f);
    SaltRampX(*this, 0, 520, 1480, 400, 0, 192, Concrete, 0);                       // Garage Ramp -> Paper Room

    // ------------------------------------------------------------------------
    // Impenetrable Brick Building Facade (X[-400..-340]) with framed 2nd-floor windows!
    // ------------------------------------------------------------------------
    // South corner pier (Y[-2180..-1750])
    SaltBox(*this, -400, -2180, -340, -1750, 0, 472, Brick, 0, ESaltMat::Brick);
    // Side Stairs doorway header (Y[-1750..-1410], open Z[192..420])
    SaltBox(*this, -400, -1750, -340, -1410, 420, 472, Brick, 0, ESaltMat::Brick);
    // Pier between Side Stairs & Sniper's Nest window
    SaltBox(*this, -400, -1410, -340, -1220, 0, 472, Brick, 0, ESaltMat::Brick);
    // Sniper's Nest framed window (Y[-1220..-560], open Z[258..396] overlooking courtyard!)
    SaltBox(*this, -400, -1220, -340, -560, 0, 258, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -400, -1220, -340, -560, 396, 472, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -384, -900, -356, -880, 258, 396, Drywall, 5, ESaltMat::Wood);   // Window mullion
    W2Deco({-370., -890., 254.}, {88., 676., 18.}, FLinearColor(1.05f, 1.08f, 1.12f));   // Stone sill
    W2Deco({-370., -890., 400.}, {88., 676., 18.}, FLinearColor(1.05f, 1.08f, 1.12f));   // Stone lintel
    W2Deco({-370., -890., 327.}, {8., 648., 130.}, FLinearColor(.52f, .68f, .84f), 0.25f); // Frosted blue pane
    // Pier between Sniper's Nest window & Front Stairs doorway
    SaltBox(*this, -400, -560, -340, -300, 0, 472, Brick, 0, ESaltMat::Brick);
    // Front Stairs doorway header (Y[-300..60], open Z[192..420])
    SaltBox(*this, -400, -300, -340, 60, 420, 472, Brick, 0, ESaltMat::Brick);
    // Pier between Front Stairs & Lounge big window
    SaltBox(*this, -400, 60, -340, 240, 0, 472, Brick, 0, ESaltMat::Brick);
    // Main Hall / Lounge big framed window (Y[240..880], open Z[258..396] overlooking courtyard!)
    SaltBox(*this, -400, 240, -340, 880, 0, 258, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -400, 240, -340, 880, 396, 472, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -384, 440, -356, 460, 258, 396, Drywall, 5, ESaltMat::Wood);     // Left mullion
    SaltBox(*this, -384, 660, -356, 680, 258, 396, Drywall, 5, ESaltMat::Wood);     // Right mullion
    W2Deco({-370., 560., 254.}, {88., 656., 18.}, FLinearColor(1.05f, 1.08f, 1.12f));
    W2Deco({-370., 560., 400.}, {88., 656., 18.}, FLinearColor(1.05f, 1.08f, 1.12f));
    W2Deco({-370., 560., 327.}, {8., 628., 130.}, FLinearColor(.52f, .68f, .84f), 0.25f);
    // Pier separating Lounge window from Garage roll-up shutter
    SaltBox(*this, -400, 880, -340, 1240, 0, 472, Brick, 0, ESaltMat::Brick);
    // Garage partially-raised 12 cm sheet-metal roll-up shutter (open underneath Z[0..192]!)
    SaltBox(*this, -372, 1240, -360, 1760, 192, 310, MetalVan, 5, ESaltMat::Metal);
    SaltBox(*this, -400, 1240, -340, 1760, 310, 472, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -400, 1760, -340, 2180, 0, 472, Brick, 0, ESaltMat::Brick);
    // Garage ceiling slab (supports upper North perimeter)
    SaltBox(*this, -360, 1120, 520, 2180, 452, 472, Concrete, 0, ESaltMat::Brick);
    SaltLamp(this, {-40, 1650, 310}, FLinearColor(.88f, .92f, 1.f), 2200.f, 950.f);

    // ------------------------------------------------------------------------
    // Elevated 2nd-Floor Corporate Interior (Z=192..452) — Wallbangable Drywall & Wood!
    // ------------------------------------------------------------------------
    // Main Hall / Lounge (X[-340..780], Y[-640..980]): dark blue sofas & reception desk
    SaltBox(*this, 180, 480, 420, 590, 192, 268, SofaBlue, 5, ESaltMat::Wood);      // Lounge sofa north
    SaltBox(*this, 180, 740, 420, 850, 192, 268, SofaBlue, 5, ESaltMat::Wood);      // Lounge sofa south
    SaltBox(*this, 480, -340, 620, 60, 192, 298, DeskWood, 5, ESaltMat::Wood);      // Reception counter

    // Long Hall (South lane, X[-340..1460], Y[-2180..-1220]) — yellow-striped Drywall!
    SaltBox(*this, 60, -1240, 1020, -1204, 192, 452, Drywall, 0, ESaltMat::Drywall);
    SaltBox(*this, 60, -1244, 1020, -1200, 292, 310, Stripe, 0, ESaltMat::Drywall); // Classic CS 1.6 yellow mid-stripe
    SaltBox(*this, 1020, -1240, 1460, -1204, 192, 452, Drywall, 0, ESaltMat::Drywall);
    SaltBox(*this, 360, -1860, 540, -1720, 192, 300, DeskWood, 5, ESaltMat::Wood);  // Long Hall desk
    SaltBox(*this, 820, -1580, 960, -1420, 192, 300, DeskWood, 5, ESaltMat::Wood);

    // Paper / Storage Room (X[540..1360], Y[1080..2180], top of Garage ramp)
    SaltBox(*this, 540, 1060, 1140, 1096, 192, 452, Drywall, 0, ESaltMat::Drywall); // South wall (gap X[1140..1380])
    SaltBox(*this, 1380, 1060, 1416, 1780, 192, 452, Drywall, 0, ESaltMat::Drywall);// East wall (gap Y[1780..2040])
    SaltBox(*this, 1380, 1720, 1416, 1780, 192, 420, DoorOrange, 5, ESaltMat::Wood);// Orange door trim
    SaltBox(*this, 760, 1860, 940, 2060, 192, 312, DeskWood, 5, ESaltMat::Wood);    // Paper box pallet
    SaltBox(*this, 1040, 1860, 1220, 2060, 192, 312, DeskWood, 5, ESaltMat::Wood);  // Storage pallet
    SaltBox(*this, 760, 1360, 920, 1520, 192, 324, MetalVan, 5, ESaltMat::Metal);   // Thin metal shelving

    // Conference Room (center X[980..1860], Y[-520..460]) — wallbangable Drywall partitions!
    SaltBox(*this, 960, -540, 1580, -504, 192, 452, Drywall, 0, ESaltMat::Drywall); // South wall (door gap X[1580..1840])
    SaltBox(*this, 960, 444, 1580, 480, 192, 452, Drywall, 0, ESaltMat::Drywall);   // North wall (door gap X[1580..1840])
    SaltBox(*this, 960, -504, 996, -140, 192, 452, Drywall, 0, ESaltMat::Drywall);  // West wall (door gap Y[-140..140])
    SaltBox(*this, 960, 140, 996, 444, 192, 452, Drywall, 0, ESaltMat::Drywall);
    SaltBox(*this, 964, -140, 992, -96, 192, 420, DoorOrange, 5, ESaltMat::Wood);   // Orange-framed door edge
    SaltBox(*this, 1220, -180, 1540, 160, 192, 294, DeskWood, 5, ESaltMat::Wood);   // Conference table

    // Projector Room (South-East X[1480..2360], Y[-2180..-960]) — Hostage 0!
    SaltBox(*this, 1460, -2180, 1496, -1580, 192, 452, Drywall, 0, ESaltMat::Drywall); // West wall (gap Y[-1580..-1280])
    SaltBox(*this, 1460, -1000, 2060, -964, 192, 452, Drywall, 0, ESaltMat::Drywall);  // North wall (gap X[2060..2340])
    SaltBox(*this, 2340, -1920, 2376, -964, 192, 452, Drywall, 0, ESaltMat::Drywall);  // East wall
    SaltBox(*this, 1740, -1980, 1980, -1820, 192, 298, DeskWood, 5, ESaltMat::Wood);   // Projector table

    // Kitchen / Back Office (T Spawn & Hostage 1 X[1960..2940], Y[-860..1460])
    SaltBox(*this, 1960, 620, 1996, 980, 192, 452, Drywall, 0, ESaltMat::Drywall);     // Back Office divider
    SaltBox(*this, 1960, -320, 1996, 260, 192, 452, Drywall, 0, ESaltMat::Drywall);    // T-Spawn center wall
    SaltBox(*this, 2180, 960, 2640, 1100, 192, 298, DeskWood, 5, ESaltMat::Wood);      // Kitchen counter
    SaltBox(*this, 2180, -760, 2520, -620, 192, 298, DeskWood, 5, ESaltMat::Wood);     // Back office desk
    SaltBox(*this, 1620, 1180, 1780, 1340, 192, 300, DeskWood, 5, ESaltMat::Wood);     // Hostage 1 office desk

    // Hostage room beacons (on elevated 2nd floor Z=192!) & warm overhead office lighting
    Panel(SaltMap::HostageStart(TEXT("Office"), 0) - FVector(0, 0, 89), {260, 260, 4}, HostageCol, 1.4f, false);
    Panel(SaltMap::HostageStart(TEXT("Office"), 1) - FVector(0, 0, 89), {260, 260, 4}, HostageCol, 1.4f, false);
    SaltLamp(this, {420, 160, 420}, FLinearColor(1.f, .96f, .88f), 2800.f, 1300.f);
    SaltLamp(this, {1380, -20, 420}, FLinearColor(1.f, .94f, .84f), 2600.f, 1200.f);
    SaltLamp(this, {1880, -1520, 420}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);
    SaltLamp(this, {1920, 1340, 420}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);
    SaltLamp(this, {2540, 180, 420}, FLinearColor(1.f, .94f, .86f), 2400.f, 1100.f);

    // Overcast winter corporate skyline backdrop (NoCollision, SkylineArt; replaced by SM_SC_Office)
    auto Deco = [this](FVector At, FVector Sz, FLinearColor Col, float Glow = 0.f) {
        if (auto* P = Panel(At, Sz, Col, Glow, false)) { P->ComponentTags.Add(TEXT("SkylineArt")); P->ComponentTags.Add(TEXT("W2Placeholder")); P->SetCastShadow(false); }
    };
    const FLinearColor TowerBlue(.32f, .40f, .52f), TowerGrey(.58f, .62f, .68f), SnowCap(1.35f, 1.40f, 1.50f);
    for (int32 I = -3; I <= 3; ++I)
    {
        const double H = 1050. + ((I * 193 + 7) & 3) * 280.;
        Deco({3680., I * 780., H * 0.5}, {580., 680., H}, (I & 1) ? TowerBlue : TowerGrey);
        Deco({3680., I * 780., H + 16.}, {600., 700., 32.}, SnowCap);
    }
    for (int32 I = -3; I <= 3; ++I)
    {
        const double H = 980. + ((I * 149 + 3) & 3) * 240.;
        Deco({I * 920., 2820., H * 0.5}, {760., 560., H}, (I & 1) ? TowerGrey : TowerBlue);
        Deco({I * 920., 2820., H + 16.}, {780., 580., 32.}, SnowCap);
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* OvercastSky = NewObject<USkyLightComponent>(this);
        OvercastSky->SetMobility(EComponentMobility::Movable);
        OvercastSky->SetLightColor(FLinearColor(.76f, .82f, .90f));
        OvercastSky->SetIntensity(2.8f);
        OvercastSky->SetRealTimeCapture(false);
        OvercastSky->RegisterComponent();
    }
    SaltLamp(this, {-640, -560, 340}, FLinearColor(.88f, .92f, 1.f), 3200.f, 1500.f);
    SaltLamp(this, {-640, 480, 340}, FLinearColor(.88f, .92f, 1.f), 3200.f, 1500.f);
    SaltLamp(this, {-640, -1480, 340}, FLinearColor(.88f, .92f, 1.f), 3000.f, 1500.f);
    SaltLamp(this, {-1420, -410, 460}, FLinearColor(.86f, .92f, 1.f), 3800.f, 2200.f);
    SaltLamp(this, {-860, -680, 480}, FLinearColor(.88f, .92f, 1.f), 2800.f, 1600.f);
    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* OppFill = NewObject<UDirectionalLightComponent>(this);
        OppFill->SetMobility(EComponentMobility::Movable);
        OppFill->SetWorldRotation(FRotator(-28.f, 145.f, 0.f));
        OppFill->SetCastShadows(false);
        OppFill->SetAtmosphereSunLight(false);
        OppFill->SetLightColor(FLinearColor(.78f, .84f, .94f));
        OppFill->SetIntensity(2.8f);
        OppFill->RegisterComponent();
    }
    SaltSky(this, FRotator(-34, -36, 0), FLinearColor(.86f, .90f, .96f), 2.4f, FLinearColor(.76f, .81f, .88f), 0.022f);
    if (auto* Fog = FindComponentByClass<UExponentialHeightFogComponent>())
    {
        Fog->SetStartDistance(2400.f);
        Fog->SetFogMaxOpacity(0.88f);
    }
    DressArena();
}
