#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"
#include "Components/SkyLightComponent.h"

// -----------------------------------------------------------------------------
// 4. Deck16 (UT99 DM-Deck16][ — vaulted acid-vat industrial temple) [#368]
//
// Reference: C:\MA-Work\ModReference\02_UnrealShooter_UT99\maps\dm_deck16\
//   - 45° vaulted industrial ceiling with chamfered steel ribs & strip lights
//   - Deep sunken glowing emerald acid vat with narrow central T-beam + pillar
//   - Twin parallel diagonal steel ramps soaring above the acid chasm
//   - Raised North Sniper/Deck overlook balcony with central stairs & banner
//   - Flak crate room (West), red-lit Rocket corridor & lift shaft (East),
//     hidden high Redeemer alcove (South), recessed ribbed cyan escape portal
//   - ZERO bounce/jump pads (authentic ramps + lift shaft columns only)
// -----------------------------------------------------------------------------
namespace
{
    // Structural steel deck with girder belly (34 cm slab + recessed flange)
    void AddSteelDeck(AArenaState& S, const FVector& Center, const FVector& Size,
        const FLinearColor& DeckCol, const FLinearColor& TrimCol, const FLinearColor& Accent, int32 SurfKind = 1)
    {
        const double Thick = 34.;
        S.Surface(Center - FVector(0, 0, Thick * 0.5), {Size.X, Size.Y, Thick}, DeckCol, SurfKind, true);
        S.BatchStatic(Center - FVector(0, 0, Thick + 14.), {FMath::Max(40., Size.X - 44.), FMath::Max(40., Size.Y - 44.), 28.}, TrimCol);
        for (double Side : {-1., 1.})
        {
            S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 5.), 0, -14.), {10., Size.Y + 14., 32.}, TrimCol);
            S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 10.), 0, -2.), {3., Size.Y, 4.}, Accent, 2.2f);
            S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 5.), -14.), {Size.X + 14., 10., 32.}, TrimCol);
            S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 10.), -2.), {Size.X, 3., 4.}, Accent, 2.2f);
        }
    }

    // Industrial storage crate with steel corner framing (matches v2_duel_02m15s_009.jpg)
    void AddCrate(AArenaState& S, const FVector& BaseCenter, const FVector& Size, const FLinearColor& BodyCol, const FLinearColor& FrameCol)
    {
        const FVector Mid = BaseCenter + FVector(0, 0, Size.Z * 0.5);
        S.Surface(Mid, Size, BodyCol, 5, true);
        S.BatchStatic(Mid + FVector(0, 0, Size.Z * 0.5 + 1.5), {Size.X + 6., Size.Y + 6., 4.}, FrameCol);
        S.BatchStatic(Mid - FVector(0, 0, Size.Z * 0.5 - 2.), {Size.X + 6., Size.Y + 6., 4.}, FrameCol);
    }

    // Classic static lift column frame & guide rails (zero bounce-pad launch)
    void AddLiftColumn(AArenaState& S, const FVector& Base, double Height, const FLinearColor& SteelCol, const FLinearColor& Accent)
    {
        for (double SX : {-1., 1.})
            S.BatchStatic(Base + FVector(SX * 74., 0., Height * 0.5), {14., 14., Height}, SteelCol);
        S.BatchStatic(Base + FVector(0., 0., 10.), {140., 140., 20.}, SteelCol);
        S.BatchStatic(Base + FVector(0., 0., 21.), {118., 118., 3.}, Accent, 2.8f);
        S.BatchStatic(Base + FVector(0., 0., Height - 8.), {156., 156., 16.}, SteelCol);
        S.BatchStatic(Base + FVector(0., -68., Height * 0.5), {6., 6., Height - 24.}, Accent, 2.4f);
    }

    // Recessed ribbed cyan-green cylindrical teleporter booth (v2_duel_05m51s_026.jpg)
    void AddRibbedTeleporter(AArenaState& S, const FVector& Entry, const FVector& Exit, float ExitYaw,
        const FLinearColor& WallCol, const FLinearColor& GlowCol, bool bOpenNorth)
    {
        S.Teleporters.Add({Entry, Exit, ExitYaw, 96.f});
        const double BackDir = bOpenNorth ? -1. : 1.;
        // Ribbed 3-sided alcove behind Entry (visual framing only so capsules never snag inside)
        for (int32 I = 0; I < 7; ++I)
        {
            const double AngleDeg = (I - 3) * 26. + (bOpenNorth ? -90. : 90.);
            const double Rad = FMath::DegreesToRadians(AngleDeg);
            const FVector RibPos = Entry + FVector(FMath::Cos(Rad) * 108., FMath::Sin(Rad) * 108., 115.);
            S.BatchStatic(RibPos, {26., 18., 230.}, WallCol, 0.f, FRotator(0., AngleDeg, 0.), nullptr, 1);
            S.BatchStatic(RibPos - FVector(FMath::Cos(Rad) * 14., FMath::Sin(Rad) * 14., 0.),
                {6., 12., 205.}, GlowCol, 6.0f, FRotator(0., AngleDeg, 0.));
        }
        // Circular carved floor pad + glowing portal core
        S.BatchStatic(Entry + FVector(0, 0, 3.), {172., 172., 6.}, WallCol);
        S.BatchStatic(Entry + FVector(0, 0, 6.), {138., 138., 4.}, GlowCol, 6.5f);
        S.BatchStatic(Entry + FVector(0, BackDir * 22., 112.), {12., 118., 196.}, GlowCol, 4.2f);
        S.BatchStatic(Entry + FVector(0, BackDir * 12., 232.), {196., 160., 18.}, WallCol, 0.f, FRotator::ZeroRotator, nullptr, 1);
        // Exit receiver pad
        S.BatchStatic(Exit + FVector(0, 0, 3.), {154., 154., 6.}, WallCol);
        S.BatchStatic(Exit + FVector(0, 0, 6.), {128., 128., 4.}, GlowCol, 4.2f);
        ArenaClassicHelpers::AddLamp(S, Entry + FVector(0, 0, 118.), GlowCol, 52.f, 520.f);
        ArenaClassicHelpers::AddLamp(S, Exit + FVector(0, 0, 64.), GlowCol, 22.f, 300.f);
    }
}

void AArenaState::BuildDeck16()
{
    using namespace ArenaClassicHelpers;

    // All spawns on open-headroom Z=260 catwalks/overlook (clear of crates, ramps, DOM BRAVO)
    Spawn = FVector(-1240, -1040, 352);
    for (const FVector& Start : {
        FVector(1240, 1040, 352), FVector(-960, 1040, 352),
        FVector(1240, -1040, 352), FVector(0, 1340, 352)
    }) AddOpponent(Start);

    const FLinearColor Concrete(.38f, .40f, .39f), Iron(.28f, .30f, .33f), Rust(.42f, .27f, .18f);
    const FLinearColor Dark(.13f, .15f, .18f), CrateCol(.44f, .38f, .30f);
    const FLinearColor AcidGreen(.025f, .46f, .065f), AcidDeep(.012f, .11f, .025f), PortalCyan(.12f, .86f, .74f);
    const FLinearColor Amber(1.f, .66f, .16f), ShaftRed(.95f, .18f, .12f);
    const FLinearColor CeilLight(.95f, .94f, .88f);

    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetLightColor(FLinearColor(.42f, .54f, .48f));
        Sky->SetIntensity(1.65f);
        Sky->SetRealTimeCapture(false);
        Sky->RegisterComponent();
    }

    // -------------------------------------------------------------------------
    // 1. Vaulted 45° Industrial Hangar Envelope (3800 x 3400 x 1500 cm)
    // -------------------------------------------------------------------------
    // Flat crown ceiling slab (X: -1280..+1280, Z = 1500)
    Surface({0, 0, 1524}, {2580, 3448, 48}, Dark, 1, true);
    // Lower vertical side walls (Z: -240..860) + North/South end walls (Z: -240..1500)
    for (double S : {-1., 1.})
    {
        Surface({S * 1900., 0., 310.}, {48, 3448, 1100}, Concrete, 0, true);
        Surface({0., S * 1700., 630.}, {3848, 48, 1740}, Concrete, 0, true);

        // 45° vaulted industrial upper shoulder haunches (X=+-1900,Z=860 -> X=+-1260,Z=1500)
        // Pitch (Y-axis rotation) slopes X-Z plane inward cleanly toward crown
        const FVector HaunchMid(S * 1580., 0., 1180.);
        auto* Haunch = Surface(HaunchMid, {940, 3448, 48}, Iron, 1, true);
        if (Haunch) Haunch->SetWorldRotation(FRotator(S * -45., 0., 0.));

        // Continuous glowing industrial strip lighting recessed along both 45° shoulders
        for (int32 I = -2; I <= 2; ++I)
        {
            const double Y = I * 620.;
            BatchStatic({S * 1555., Y, 1155.}, {340., 22., 10.}, CeilLight, 5.2f, FRotator(S * -45., 0., 0.));
        }
    }
    // Thick chamfered steel vault ribs wrapping the walls, 45° slopes, and crown ceiling
    for (int32 I = -2; I <= 2; ++I)
    {
        const double Y = I * 620.;
        BatchStatic({0., Y, 1482.}, {2540., 64., 36.}, Dark, 0.f, FRotator::ZeroRotator, nullptr, 1);
        BatchStatic({0., Y, 1468.}, {420., 40., 10.}, CeilLight, 5.0f);
        for (double S : {-1., 1.})
        {
            BatchStatic({S * 1860., Y, 430.}, {56., 68., 860.}, Dark, 0.f, FRotator::ZeroRotator, nullptr, 1);
            BatchStatic({S * 1565., Y, 1165.}, {920., 68., 44.}, Dark, 0.f, FRotator(S * -45., 0., 0.), nullptr, 1);
        }
    }

    // -------------------------------------------------------------------------
    // 2. Sunken Glowing Green Acid Vat (X: -660..660, Y: -560..560, floor Z=-240)
    // -------------------------------------------------------------------------
    Surface({0, 0, -264}, {1380, 1180, 48}, Dark, 0, true);
    // Basin concrete retaining walls (Z: -240..0)
    for (double S : {-1., 1.})
    {
        Surface({S * 684., 0., -120.}, {48, 1160, 240}, Concrete, 0, true);
        Surface({0., S * 584., -120.}, {1368, 48, 240}, Concrete, 0, true);
        // Perimeter concrete acid lip hazard curb
        BatchStatic({S * 666., 0., 5.}, {18., 1140., 10.}, Dark);
        BatchStatic({0., S * 566., 5.}, {1340., 18., 10.}, Dark);
        BatchStatic({S * 666., 0., 11.}, {8., 1130., 3.}, AcidGreen, 2.2f);
        BatchStatic({0., S * 566., 11.}, {1330., 8., 3.}, AcidGreen, 2.2f);
    }
    // Deep saturated toxic emerald slime vat (no pastel blowout, no diagonal stripes)
    BatchStatic({0, 0, -214}, {1320, 1120, 16}, AcidDeep, 0.25f);
    BatchStatic({0, 0, -195}, {1320, 1120, 12}, AcidGreen, 0.88f);
    // Steel support columns & girders tagged SkylineArt (NoCollision, visual structural grounding)
    auto SupportCol = [this, &Dark, &Iron](FVector At, FVector Sz) {
        auto* C = Panel(At, Sz, Dark, 0.f, false);
        if (C) { C->ComponentTags.Add(TEXT("SkylineArt")); C->ComponentTags.Add(TEXT("W2Placeholder")); C->SetCastShadow(true); }
    };
    for (double SX : {-1., 1.})
    {
        for (double YCol : {-900., 0., 900.})
            SupportCol({SX * 840., YCol, 120.}, {36., 36., 240.});
        SupportCol({SX * 380., -1140., 230.}, {42., 42., 460.}); // South Redeemer balcony anchor
        SupportCol({SX * 640., 1000., 120.}, {40., 40., 240.});  // North Sniper balcony anchor
        // Mid-span steel piers under twin diagonal ramps descending to vat floor
        SupportCol({SX * -80., SX * 380., -55.}, {44., 120., 360.});
    }
    // Grounded structural columns under upper-left 2nd-tier gantry (X=-1320, Z=520 -> Z=260 catwalk)
    SupportCol({-1070., -760., 390.}, {36., 36., 260.});
    SupportCol({-1070., 0., 390.}, {36., 36., 260.});
    SupportCol({-1070., 680., 390.}, {36., 36., 260.});
    // Deep steel truss web under the central T-beam
    SupportCol({0., 0., -54.}, {1320., 42., 52.});
    AddLamp(*this, {0, 0, -80}, AcidGreen, 52.f, 1650.f);
    AddLamp(*this, {-420, -240, -60}, AcidGreen, 28.f, 880.f);
    AddLamp(*this, {420, 240, -60}, AcidGreen, 28.f, 880.f);
    HazardZones.Add({FBox(FVector(-660, -560, -250), FVector(660, 560, -142)), TEXT("Acid"), 28, 0.45f, false, true});

    // Iconic narrow T-beam + central square concrete pillar over the acid vat (Shield Belt beam)
    Surface({0, 0, -134}, {132, 132, 212}, Concrete, 0, true);
    Surface({0, 0, -14}, {1320, 82, 28}, Iron, 1, true);   // Main E-W beam (top Z = 0)
    Surface({0, -110, -14}, {82, 220, 28}, Iron, 1, true);  // Cross T-spur South (clear of ramps)
    Surface({0, 110, -14}, {82, 220, 28}, Iron, 1, true);   // Cross T-spur North (clear of ramps)
    BatchStatic({0, 0, -2.}, {1320, 88, 6}, Amber, 1.1f);

    // -------------------------------------------------------------------------
    // 3. Main Perimeter Walkways (Z = 0)
    // -------------------------------------------------------------------------
    Surface({-1280, 0, -24}, {1240, 3400, 48}, Concrete, 0, true); // West floor
    Surface({1280, 0, -24}, {1240, 3400, 48}, Concrete, 0, true);  // East floor
    Surface({0, -1130, -24}, {1320, 1140, 48}, Concrete, 0, true); // South floor
    Surface({0, 1130, -24}, {1320, 1140, 48}, Concrete, 0, true);  // North floor

    // -------------------------------------------------------------------------
    // 4. Mid-Tier Flak/Shock Catwalks & Raised North Balcony (Z = 260, Thick=24)
    // -------------------------------------------------------------------------
    AddSteelDeck(*this, {-1240, 0, 260}, {840, 2760, 0}, Iron, Dark, Amber, 1);   // West Flak catwalk (DOM ALPHA)
    AddSteelDeck(*this, {1240, 0, 260}, {840, 2760, 0}, Iron, Dark, PortalCyan, 1); // East Shock catwalk (DOM CHARLIE)
    AddSteelDeck(*this, {0, 1280, 260}, {1680, 600, 0}, Concrete, Dark, Amber, 0);  // North Sniper balcony (DOM BRAVO)

    // Raised North Sniper balcony framed alcove + symbol banner (v2_duel_04m03s_018.jpg)
    Surface({0, 1600, 560}, {1080, 48, 600}, Concrete, 0, true);
    BatchStatic({0, 1568, 660}, {176, 12, 180}, Dark);
    BatchStatic({0, 1562, 660}, {132, 6, 136}, Amber, 2.2f);
    for (double SX : {-1., 1.})
        Surface({SX * 520., 1440., 460.}, {48, 300, 400}, Concrete, 0, true);

    // Side enclosed industrial alcove bulkheads:
    // West Flak crate room divider & doorway framing
    Surface({-1660, -180, 460}, {36, 480, 400}, Concrete, 0, true);
    Surface({-1660, 520, 460}, {36, 420, 400}, Concrete, 0, true);
    AddLamp(*this, {-1720, 160, 420}, AcidGreen, 28.f, 700.f);

    // East Red-Lit Rocket Corridor & Vertical Lift Shaft (v1_tour_02m11s_011.jpg / v2_duel_01m15s_006.jpg)
    Surface({1660, -700, 460}, {36, 620, 400}, Iron, 1, true);
    Surface({1660, -1260, 460}, {36, 360, 400}, Iron, 1, true);
    BatchStatic({1870, -700, 320}, {14, 580, 260}, ShaftRed, 3.2f);
    AddLamp(*this, {1580, -700, 460}, ShaftRed, 64.f, 920.f);
    AddLamp(*this, {1620, -1100, 140}, ShaftRed, 48.f, 760.f);

    // -------------------------------------------------------------------------
    // 5. Twin Iconic Parallel Diagonal Steel Ramps Spanning Above Acid Vat
    //    (Clear of central T-beam & cross-spurs at Y=-220..+220!)
    // -------------------------------------------------------------------------
    AddRamp(*this, {-820, 380, 260}, {660, 380, 0}, 168, Iron, 1);   // West-high -> East-low (9.9°)
    AddRamp(*this, {820, -380, 260}, {-660, -380, 0}, 168, Iron, 1); // East-high -> West-low (9.9°)
    for (double SY : {-1., 1.})
        BatchStatic({SY * -80., SY * 380., 126.}, {1502., 176., 6.}, Amber, 2.2f, FRotator(SY * -9.95, 0., 0.));

    // Central North balcony wide stair-ramp (Z=260 -> Z=0, 33.7° walkable)
    AddRamp(*this, {0, 980, 260}, {0, 590, 0}, 320, Concrete, 0);

    // Inner-vat perimeter ground-to-mid ramps (flush between vat lip X=±660 & catwalks X=±820)
    AddRamp(*this, {-740, 560, 0}, {-740, 1020, 260}, 156, Iron, 1);
    AddRamp(*this, {740, -560, 0}, {740, -1020, 260}, 156, Iron, 1);
    AddSteelDeck(*this, {740, -1120, 260}, {180, 200, 0}, Iron, Dark, PortalCyan, 1);

    // -------------------------------------------------------------------------
    // 6. Upper Sniper / Bio Gantry (Z=520) & Hidden Redeemer Alcove (South Z=480)
    //    Accessed strictly via walkable ramps & static lift shaft columns (ZERO pads!)
    // -------------------------------------------------------------------------
    AddSteelDeck(*this, {-1320, -80, 520}, {540, 1780, 0}, Rust, Dark, Amber, 1);
    AddRamp(*this, {-1240, 1260, 260}, {-1240, 810, 520}, 200, Rust, 1); // 30° climb
    AddLiftColumn(*this, {-1560, 1040, 260}, 260., Dark, Amber);
    AddLiftColumn(*this, {1540, -860, 0}, 260., Dark, ShaftRed);

    // Hidden Redeemer Alcove high on South wall (overlooking acid vat & twin ramps)
    AddSteelDeck(*this, {0, -1380, 480}, {860, 520, 0}, Rust, Dark, AcidGreen, 1);
    // Low alcove doorway framing overlooking atrium
    for (double SX : {-1., 1.})
        Surface({SX * 340., -1135., 610.}, {180, 36, 260}, Concrete, 0, true);
    Surface({0., -1135., 760.}, {860, 36, 60}, Dark, 1, true);
    AddLamp(*this, {0, -1380, 660}, Amber, 46.f, 760.f);
    // Hidden high ramp ascending East Catwalk -> Redeemer Alcove (15.2°)
    AddRamp(*this, {820, -1380, 260}, {430, -1380, 480}, 180, Rust, 1);

    // -------------------------------------------------------------------------
    // 7. Stacked Diamond-Embossed Industrial Cover Crates (clear of spawns/ramps)
    // -------------------------------------------------------------------------
    AddCrate(*this, {-1440, -680, 260}, {132, 132, 118}, CrateCol, Dark);
    AddCrate(*this, {-1460, -520, 260}, {116, 116, 98}, CrateCol, Dark);
    AddCrate(*this, {1440, 680, 260}, {132, 132, 118}, CrateCol, Dark);
    AddCrate(*this, {1460, 840, 260}, {116, 116, 98}, CrateCol, Dark);
    AddCrate(*this, {-660, 1440, 260}, {128, 128, 112}, CrateCol, Dark);
    AddCrate(*this, {660, 1440, 260}, {128, 128, 112}, CrateCol, Dark);
    AddCrate(*this, {-1420, -1420, 0}, {136, 136, 122}, CrateCol, Dark);
    AddCrate(*this, {-1250, -1460, 0}, {112, 112, 96}, CrateCol, Dark);

    // -------------------------------------------------------------------------
    // 8. Recessed Ribbed Acid-Pit Escape Teleporter & Flank Portal
    // -------------------------------------------------------------------------
    // Escape portal backed against South pit wall (Y=-560), opening North toward acid vat & T-beam
    AddRibbedTeleporter(*this, {0, -455, -240}, {1240, 260, 260}, 180.f, Iron, PortalCyan, true);
    // Flank portal on open South-East walkway (outside catwalk overhang, open headroom)
    AddRibbedTeleporter(*this, {1420, -1500, 0}, {-1320, -480, 520}, 0.f, Iron, Amber, true);

    // Overhead atrium & vaulted-ceiling illumination so both 45° steel rib slopes read clearly
    AddLamp(*this, {0, 0, 1180}, CeilLight, 95.f, 3400.f);
    AddLamp(*this, {-900, 0, 1120}, CeilLight, 120.f, 2600.f);
    AddLamp(*this, {900, 0, 1120}, CeilLight, 120.f, 2600.f);
    AddLamp(*this, {-1100, 0, 980}, CeilLight, 110.f, 2200.f);
    AddLamp(*this, {1100, 0, 980}, CeilLight, 110.f, 2200.f);
    AddLamp(*this, {680, 620, 1180}, CeilLight, 135.f, 2600.f);
    AddLamp(*this, {680, -420, 1180}, CeilLight, 135.f, 2600.f);
    AddLamp(*this, {-1040, 0, 820}, CeilLight, 72.f, 1850.f);
    AddLamp(*this, {1040, 0, 820}, CeilLight, 72.f, 1850.f);
    AddLamp(*this, {0, 1120, 620}, Amber, 58.f, 1350.f);

    HealthItemPos = FVector(0, -820, 0);
    BuildHealthItem();
}
