#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// ============================================================================
// Nuke (de_nuke) — Authentic CS 1.6 scale & stacked 2-level layout (6400 x 5000 cm):
// - SINGLE central nuclear reactor core (NO twin CS:GO silos!)
// - Upper Bombsite A (Z=260) stacked directly above Lower Bombsite B (Z=0)
//   with penetrable 12 cm sheet-metal floor grate + Vent drop hatch (A <-> B)!
// - Enclosed Lobby + Radio + Ramp Room + Squeaky barred door + Yellow Hut (10 cm Metal)
// - Perimeter Heaven / Rafters catwalk (Z=440, 12 cm Metal) + walkable metal roof
// - Outside Yard: hollow penetrable Red/Blue containers, Marshmallow, Garage,
//   and Secret stairs vestibule leading down into Lower B Containment
// Note: ESaltMat::Metal density=11.0 => ~15 cm max for rifles (165/11).
//       Every wallbangable sheet-metal wall/grate/door is <= 12 cm thick!
// ============================================================================
void AArenaState::BuildNuke()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Nuke"), 0, 0);

    const FLinearColor Concrete(.88f, .92f, .96f), CanyonWall(.96f, .74f, .58f), Steel(.58f, .66f, .76f);
    const FLinearColor Corrugated(.78f, .84f, .92f), Yellow(1.32f, 1.02f, .24f);
    const FLinearColor RedBox(1.08f, .32f, .24f), BlueBox(.34f, .64f, .96f), WoodCrate(.96f, .68f, .38f);
    const FLinearColor SiteA(.96f, .46f, .14f), SiteB(.20f, .76f, 1.f);

    // Lower deck (B Site + Yard + Lobby/Radio/Ramp + Spawns) & desert canyon rock perimeter
    SaltBox(*this, -3200, -2500, 3200, 2500, -80, 0, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -3200, -2500, -3080, 2500, 0, 740, CanyonWall, 0, ESaltMat::Brick);
    SaltBox(*this, 3080, -2500, 3200, 2500, 0, 740, CanyonWall, 0, ESaltMat::Brick);
    SaltBox(*this, -3080, -2500, 3080, -2380, 0, 740, CanyonWall, 0, ESaltMat::Brick);
    SaltBox(*this, -3080, 2380, 3080, 2500, 0, 740, CanyonWall, 0, ESaltMat::Brick);

    // ------------------------------------------------------------------------
    // Upper Bombsite A Reactor Deck (Z=248..260, 12 cm penetrable Metal grate!)
    // Split into 4 panels around the 200x200 cm Vent drop hatch X[320..520], Y[80..280]
    // ------------------------------------------------------------------------
    SaltBox(*this, -180, -1060, 320, 460, 248, 260, Steel, 1, ESaltMat::Metal);
    SaltBox(*this, 520, -1060, 1780, 460, 248, 260, Steel, 1, ESaltMat::Metal);
    SaltBox(*this, 320, -1060, 520, 80, 248, 260, Steel, 1, ESaltMat::Metal);
    SaltBox(*this, 320, 280, 520, 460, 248, 260, Steel, 1, ESaltMat::Metal);
    // Thin Vent drop chute collar (8 cm Metal, descending toward Lower B)
    SaltBox(*this, 312, 80, 320, 280, 110, 260, Steel, 1, ESaltMat::Metal);
    SaltBox(*this, 520, 80, 528, 280, 110, 260, Steel, 1, ESaltMat::Metal);
    SaltBox(*this, 312, 72, 528, 80, 110, 260, Steel, 1, ESaltMat::Metal);
    SaltBox(*this, 312, 280, 528, 288, 110, 260, Steel, 1, ESaltMat::Metal);

    // Bomb site markers (A stacked above Lower B!)
    Panel({620, -300, 263}, {440, 440, 4}, SiteA, 1.5f, false);
    Panel({620, 120, 3}, {440, 440, 4}, SiteB, 1.5f, false);

    // SINGLE central nuclear reactor core (spans Lower B -> Upper A, NO twin CS:GO silos!)
    SaltBox(*this, 960, -200, 1260, 120, 0, 540, Yellow, 1, ESaltMat::Brick);

    // ------------------------------------------------------------------------
    // Enclosed Lower B Containment directly beneath A (Z=0..248)
    // ------------------------------------------------------------------------
    SaltBox(*this, -190, -1060, -170, 460, 0, 248, Concrete, 0, ESaltMat::Brick);    // West containment wall
    // North containment wall (Ramp Room entry gap X[-60..240])
    SaltBox(*this, -170, -1070, -60, -1050, 0, 248, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, 240, -1070, 1780, -1050, 0, 248, Concrete, 0, ESaltMat::Brick);
    // South containment wall (Secret stairs entry gap X[1200..1460])
    SaltBox(*this, -170, 450, 1200, 470, 0, 248, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, 1460, 450, 1780, 470, 0, 248, Concrete, 0, ESaltMat::Brick);
    // East containment wall (CT/Decon doorway gap Y[-260..60])
    SaltBox(*this, 1770, -1050, 1790, -260, 0, 248, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, 1770, 60, 1790, 450, 0, 248, Concrete, 0, ESaltMat::Brick);
    // Wallbangable 10 cm double-door metal partitions & Decon wall inside Lower B
    SaltBox(*this, 360, -480, 370, -40, 0, 240, Steel, 5, ESaltMat::Metal);         // B Double-door west wing
    SaltBox(*this, 360, 140, 370, 440, 0, 240, Steel, 5, ESaltMat::Metal);          // B Double-door east wing
    SaltBox(*this, 1340, -1040, 1350, -560, 0, 240, Steel, 5, ESaltMat::Metal);     // Decon / Toxic partition
    SaltBox(*this, 1350, -570, 1760, -560, 0, 240, Steel, 5, ESaltMat::Metal);
    SaltBox(*this, 680, -680, 820, -540, 0, 124, WoodCrate, 5, ESaltMat::Wood);     // Lower B cover crate
    SaltLamp(this, {620, 120, 210}, FLinearColor(.74f, .92f, 1.f), 3200.f, 1250.f);
    SaltLamp(this, {140, -340, 210}, FLinearColor(1.f, .86f, .52f), 2600.f, 1050.f);
    SaltLamp(this, {1540, -820, 210}, FLinearColor(.78f, .96f, .78f), 1900.f, 800.f);

    // ------------------------------------------------------------------------
    // Lobby + Radio + Ramp Room + Squeaky Door + Yellow Hut (10 cm Metal!)
    // ------------------------------------------------------------------------
    // Lobby enclosure (West side, entered from T Spawn X=-1480, Y[-560..40])
    SaltBox(*this, -1520, -1380, -1480, -560, 0, 380, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -1520, 40, -1480, 260, 0, 380, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -1520, 220, -580, 260, 0, 380, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -1520, -1400, -1120, -1360, 0, 360, Concrete, 0, ESaltMat::Drywall); // Lobby/Radio drywall (gap X[-1120..-840])
    SaltBox(*this, -840, -1400, -580, -1360, 0, 360, Concrete, 0, ESaltMat::Drywall);
    // Radio Room (North-West, linking Lobby to Ramp Room)
    SaltBox(*this, -1520, -2380, -1480, -1400, 0, 380, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -600, -2380, -560, -1820, 0, 360, Concrete, 0, ESaltMat::Drywall);   // Radio/Ramp drywall (gap Y[-1820..-1460])
    SaltBox(*this, -1180, -2140, -960, -1980, 0, 118, WoodCrate, 5, ESaltMat::Wood);    // Radio console desk
    // Ramp Room connecting Radio/Lobby directly into Lower B Containment
    SaltBox(*this, -560, -1160, -200, -1120, 0, 380, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, 240, -1160, 560, -1120, 0, 380, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -120, -1680, 20, -1520, 0, 126, WoodCrate, 5, ESaltMat::Wood);       // Ramp headshot box
    SaltBox(*this, 360, -1560, 372, -1160, 0, 250, Steel, 5, ESaltMat::Metal);          // Big-door 12 cm metal wing
    SaltLamp(this, {-1040, -580, 310}, FLinearColor(1.f, .90f, .72f), 2400.f, 1100.f);
    SaltLamp(this, {-1040, -1880, 310}, FLinearColor(.88f, .92f, 1.f), 2100.f, 950.f);
    SaltLamp(this, {-140, -1720, 310}, FLinearColor(1.f, .86f, .64f), 2400.f, 1050.f);

    // West Lobby Ramp ascending smoothly (540 run, 260 rise) straight into A-Site Hut!
    SaltRampX(*this, -720, -180, -230, 320, 0, 260, Concrete, 0);
    // Yellow Corrugated Hut ("Cab") on Upper A (all walls & roof 10 cm wallbangable Metal!)
    SaltBox(*this, -180, -420, 260, -408, 260, 456, Yellow, 5, ESaltMat::Metal);    // Hut north sheet metal
    SaltBox(*this, -180, -52, 260, -40, 260, 456, Yellow, 5, ESaltMat::Metal);      // Hut south sheet metal
    SaltBox(*this, 248, -408, 260, -300, 260, 456, Yellow, 5, ESaltMat::Metal);     // Hut east wall (left of doorway)
    SaltBox(*this, 248, -120, 260, -52, 260, 456, Yellow, 5, ESaltMat::Metal);      // Hut east wall (right of doorway)
    SaltBox(*this, -180, -420, 260, -40, 456, 466, Yellow, 5, ESaltMat::Metal);     // Hut walkable roof (10 cm!)

    // Squeaky ramp + Barred Metal Door (10 cm thin Metal panel flanking open rush doorway)
    SaltRampX(*this, -720, -180, -760, 200, 0, 260, Steel, 1);
    SaltBox(*this, -180, -1050, -170, -860, 260, 460, BlueBox, 5, ESaltMat::Metal);
    SaltBox(*this, -180, -680, -170, -420, 260, 460, Corrugated, 5, ESaltMat::Metal);

    // Upper A wood crate stacks (Default & Hut boost — authentic CS 1.6!)
    SaltBox(*this, 420, -560, 560, -420, 260, 386, WoodCrate, 5, ESaltMat::Wood);
    SaltBox(*this, 560, -560, 680, -440, 260, 340, WoodCrate, 5, ESaltMat::Wood);
    SaltBox(*this, 40, 20, 180, 160, 260, 384, WoodCrate, 5, ESaltMat::Wood);       // Hut-side boost crate

    // East CT Ramp ascending from CT Spawn to Upper A
    SaltRampX(*this, 2280, 1780, -260, 320, 0, 260, Concrete, 0);

    // ------------------------------------------------------------------------
    // Heaven / Rafters Perimeter Catwalk (Z=428..440, 12 cm Metal!) + Corrugated siding
    // ------------------------------------------------------------------------
    SaltBox(*this, 1600, -1060, 1780, 460, 428, 440, Steel, 1, ESaltMat::Metal);    // East rafters
    SaltBox(*this, -180, -1060, 1600, -880, 428, 440, Steel, 1, ESaltMat::Metal);   // North rafters
    SaltBox(*this, -180, 280, 1600, 460, 428, 440, Steel, 1, ESaltMat::Metal);      // South rafters
    // Landing + ramp up from CT side to Heaven (clears East CT ramp at Y=-420..-100)
    SaltBox(*this, 1780, -40, 2090, 200, 428, 440, Steel, 1, ESaltMat::Metal);
    SaltRampY(*this, 1980, 820, 200, 220, 0, 440, Steel, 1);
    // Thin corrugated siding around Heaven perimeter (10 cm wallbangable Metal!)
    SaltBox(*this, -180, 450, 1780, 460, 440, 660, Corrugated, 5, ESaltMat::Metal); // South rafters siding (Yard <-> Rafters)
    SaltBox(*this, -180, -1070, 1780, -1060, 440, 660, Corrugated, 5, ESaltMat::Metal);
    // Walkable corrugated sheet-metal roof over Lobby/A (12 cm Metal, skylight gap over A center!)
    SaltBox(*this, -1520, -1060, -180, 260, 460, 472, Corrugated, 5, ESaltMat::Metal);
    SaltBox(*this, -180, -1060, 440, 460, 660, 672, Corrugated, 5, ESaltMat::Metal);
    SaltBox(*this, 1080, -1060, 1780, 460, 660, 672, Corrugated, 5, ESaltMat::Metal);

    // ------------------------------------------------------------------------
    // Outside Yard (South lane): Hollow Red/Blue Containers, Marshmallow, Garage & Secret
    // ------------------------------------------------------------------------
    // Hollow Red Container (7.6m x 2.8m, 10 cm Metal walls + roof — fully wallbangable!)
    SaltBox(*this, -980, 1140, -220, 1150, 0, 192, RedBox, 5, ESaltMat::Metal);
    SaltBox(*this, -980, 1410, -220, 1420, 0, 192, RedBox, 5, ESaltMat::Metal);
    SaltBox(*this, -980, 1150, -970, 1410, 0, 192, RedBox, 5, ESaltMat::Metal);
    SaltBox(*this, -230, 1150, -220, 1410, 0, 192, RedBox, 5, ESaltMat::Metal);
    SaltBox(*this, -980, 1140, -220, 1420, 182, 192, RedBox, 5, ESaltMat::Metal);

    // Hollow Blue Container (7.6m x 2.8m, 10 cm Metal walls + roof — fully wallbangable!)
    SaltBox(*this, 540, 1380, 1300, 1390, 0, 192, BlueBox, 5, ESaltMat::Metal);
    SaltBox(*this, 540, 1650, 1300, 1660, 0, 192, BlueBox, 5, ESaltMat::Metal);
    SaltBox(*this, 540, 1390, 550, 1650, 0, 192, BlueBox, 5, ESaltMat::Metal);
    SaltBox(*this, 1290, 1390, 1300, 1650, 0, 192, BlueBox, 5, ESaltMat::Metal);
    SaltBox(*this, 540, 1380, 1300, 1660, 182, 192, BlueBox, 5, ESaltMat::Metal);

    // Marshmallow / Yard boost crate
    SaltBox(*this, -1480, 980, -1220, 1220, 0, 180, WoodCrate, 5, ESaltMat::Wood);

    // Garage bay (10 cm Metal siding + roof + framed East/North concrete backing)
    SaltBox(*this, 1540, 1120, 2180, 1130, 0, 260, Corrugated, 5, ESaltMat::Metal);
    SaltBox(*this, 1540, 1970, 2180, 1980, 0, 260, Corrugated, 5, ESaltMat::Metal);
    SaltBox(*this, 2160, 1120, 2180, 1980, 0, 260, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, 1540, 1120, 2180, 1980, 250, 262, Corrugated, 5, ESaltMat::Metal);

    // Secret Stairs vestibule connecting Outside Yard to Lower B Containment
    SaltBox(*this, 1160, 470, 1200, 980, 0, 250, Concrete, 0, ESaltMat::Brick);      // Secret west hood wall
    SaltBox(*this, 1460, 470, 1500, 980, 0, 250, Concrete, 0, ESaltMat::Brick);      // Secret east hood wall
    SaltBox(*this, 1160, 470, 1500, 980, 246, 258, Yellow, 1, ESaltMat::Metal);      // Hazard canopy (12 cm)
    SaltLamp(this, {1330, 740, 200}, FLinearColor(1.f, .86f, .44f), 2000.f, 700.f);

    // Iconic SINGLE central yellow cylindrical nuclear containment reactor + industrial backdrop (SkylineArt)
    auto* CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto DecoShape = [this](UStaticMesh* Mesh, FVector At, FVector ScaleCm, FLinearColor Col, float Glow = 0.f) {
        if (!Mesh) return;
        auto* C = NewObject<UStaticMeshComponent>(this);
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(Mesh);
        C->SetWorldLocation(At);
        C->SetWorldScale3D(ScaleCm * 0.01);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(false);
        C->ComponentTags.Add(TEXT("SkylineArt"));
        C->ComponentTags.Add(TEXT("W2Placeholder"));
        if (Alloy) {
            if (auto* M = C->CreateDynamicMaterialInstance(0, Alloy)) {
                M->SetVectorParameterValue(TEXT("Tint"), Col);
                M->SetScalarParameterValue(TEXT("Metal"), 0.25f);
                M->SetScalarParameterValue(TEXT("Rough"), 0.58f);
                M->SetScalarParameterValue(TEXT("Glow"), Glow);
            }
        }
        C->RegisterComponent();
    };
    const FVector ReactorAt(1110., -40., 0.);
    DecoShape(CylMesh, ReactorAt + FVector(0, 0, 340), {360., 360., 680.}, FLinearColor(1.15f, .88f, .14f));
    DecoShape(SphereMesh, ReactorAt + FVector(0, 0, 680), {360., 360., 220.}, FLinearColor(1.05f, .82f, .18f));
    for (double ZRing : {280., 460., 620.})
        DecoShape(CylMesh, ReactorAt + FVector(0, 0, ZRing), {384., 384., 26.}, FLinearColor(.18f, .20f, .24f));
    DecoShape(CylMesh, ReactorAt + FVector(0, 0, 540), {372., 372., 32.}, FLinearColor(.14f, .14f, .16f));
    // Distant cooling towers & canyon ridge backdrop outside 6400x5000 perimeter
    DecoShape(CylMesh, {3950., -1400., 520.}, {720., 720., 1040.}, FLinearColor(.62f, .64f, .66f));
    DecoShape(CylMesh, {4120., -400., 480.}, {660., 660., 960.}, FLinearColor(.58f, .60f, .64f));
    for (int32 I = -3; I <= 3; ++I)
    {
        if (auto* Ridge = Panel({I * 1120., -2980., 560.}, {1200., 520., 1120.}, CanyonWall * 0.85f, 0.f, false))
        { Ridge->ComponentTags.Add(TEXT("SkylineArt")); Ridge->ComponentTags.Add(TEXT("W2Placeholder")); Ridge->SetCastShadow(false); }
    }

    // Bright warehouse & Garage interior fill lamps so Lobby/Ramp/Hut/Garage never crush black
    SaltLamp(this, {-850, -320, 360}, FLinearColor(.94f, .96f, 1.f), 4200.f, 1800.f);
    SaltLamp(this, {-1100, -400, 360}, FLinearColor(.94f, .96f, 1.f), 4600.f, 1800.f);
    SaltLamp(this, {1840, 1540, 210}, FLinearColor(.94f, .96f, 1.f), 3600.f, 1100.f);
    SaltLamp(this, {1840, 1300, 220}, FLinearColor(.94f, .96f, 1.f), 3400.f, 1100.f);
    SaltLamp(this, {-420, 80, 360}, FLinearColor(.94f, .96f, 1.f), 4200.f, 1800.f);
    SaltLamp(this, {260, -240, 420}, FLinearColor(1.f, .94f, .80f), 4200.f, 1800.f);
    SaltLamp(this, {860, 1200, 620}, FLinearColor(.94f, .96f, 1.f), 4200.f, 2400.f);
    SaltLamp(this, {1080, -40, 640}, FLinearColor(1.f, .92f, .72f), 3800.f, 1900.f);
    SaltSky(this, FRotator(-42, -56, 0), FLinearColor(.96f, .98f, 1.f), 6.8f, FLinearColor(.74f, .82f, .90f), 0.010f);
    DressArena();
}
