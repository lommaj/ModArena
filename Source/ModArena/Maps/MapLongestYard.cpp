#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"

// -----------------------------------------------------------------------------
// 1. LongestYard (Q3DM17 — The Longest Yard void space arena) [#363]
//
// Reference: C:\MA-Work\ModReference\01_BaseArena_Quake3\maps\q3dm17_longest_yard\
//   - Clean brushed non-checkerboard metallic deck/trim surfaces (M_Alloy)
//   - Warm crimson-amber ringed nebula directional rim lighting
//   - Lower main deck w/ central beveled 3-pad kiosk + ornate golden teleporter arch
//   - Suspended East steel catwalk T-spur w/ twin glowing white strip-light guards
//   - Upper overhang deck w/ sweeping curved concrete canopy, 3 angled spotlight
//     cones & crimson-lit stone back wall
//   - 100% void-isolated Railgun island (ZERO walkable bridges/ramps to it!)
//     reached via golden accelerator pad flanked by diamond-top torch pillars
//   - Compact floating Quad Damage island w/ twin tilted side bounce fins
//   - Authentic vanilla Q3DM17 arsenal framing (Quad Damage only on high island)
// -----------------------------------------------------------------------------
namespace
{
    // Clean brushed metallic deck using M_Alloy (eliminates checkerboard tiling from MI_concrete)
    void AddAlloyDeck(AArenaState& S, const FVector& Center, const FVector& Size,
        const FLinearColor& DeckCol, const FLinearColor& TrimCol, const FLinearColor& Accent)
    {
        const double Thick = 36.;
        S.Panel(Center - FVector(0, 0, Thick * 0.5), {Size.X, Size.Y, Thick}, DeckCol, 0.f, true);
        S.BatchStatic(Center - FVector(0, 0, Thick + 14.), {FMath::Max(40., Size.X - 36.), FMath::Max(40., Size.Y - 36.), 28.}, TrimCol);
        for (double Side : {-1., 1.})
        {
            S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 4.), 0, -4.), {10., Size.Y + 14., 16.}, TrimCol);
            S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 9.), 0, -1.), {3., Size.Y, 4.}, Accent, 4.0f);
            S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 4.), -4.), {Size.X + 14., 10., 16.}, TrimCol);
            S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 9.), -1.), {Size.X, 3., 4.}, Accent, 4.0f);
        }
    }

    // Ornate twin-bladed golden teleporter arch (v01_01m03s_007.jpg)
    void AddGoldenTeleporter(AArenaState& S, const FVector& Entry, const FVector& Exit, float ExitYaw,
        const FLinearColor& GoldCol, const FLinearColor& ObsidianCol, const FLinearColor& CoreCol)
    {
        S.Teleporters.Add({Entry, Exit, ExitYaw, 96.f});
        // Base collar & glowing floor ring
        S.BatchStatic(Entry + FVector(0, 0, 4.), {184., 184., 8.}, ObsidianCol);
        S.BatchStatic(Entry + FVector(0, 0, 8.), {148., 148., 4.}, GoldCol, 1.8f);
        // Twin curved inward-leaning golden blade fins framing the portal energy sheet
        for (double Side : {-1., 1.})
        {
            S.BatchStatic(Entry + FVector(0, Side * 92., 118.), {34., 28., 224.}, ObsidianCol, 0.f, FRotator(0., 0., Side * -12.));
            S.BatchStatic(Entry + FVector(0, Side * 82., 122.), {40., 16., 212.}, GoldCol, 1.6f, FRotator(0., 0., Side * -12.));
            S.BatchStatic(Entry + FVector(0, Side * 54., 228.), {38., 66., 24.}, GoldCol, 1.4f, FRotator(0., 0., Side * 28.));
        }
        S.BatchStatic(Entry + FVector(0, 0, 120.), {10., 126., 208.}, CoreCol, 3.6f);
        // Exit receiver ring
        S.BatchStatic(Exit + FVector(0, 0, 3.), {156., 156., 6.}, ObsidianCol);
        S.BatchStatic(Exit + FVector(0, 0, 6.), {128., 128., 4.}, GoldCol, 2.0f);
        ArenaClassicHelpers::AddLamp(S, Entry + FVector(0, 0, 125.), GoldCol, 52.f, 480.f);
        ArenaClassicHelpers::AddLamp(S, Exit + FVector(0, 0, 64.), CoreCol, 24.f, 320.f);
    }

    // Glowing diamond-top stone torch pillar flanking the Railgun accelerator pad (v02_03m11s_022.jpg)
    void AddTorchPillar(AArenaState& S, const FVector& Base, const FLinearColor& StoneCol, const FLinearColor& GlowCol)
    {
        S.BatchStatic(Base + FVector(0, 0, 68.), {34., 34., 136.}, StoneCol);
        S.BatchStatic(Base + FVector(0, 0, 118.), {44., 44., 12.}, GlowCol, 2.6f);
        S.BatchStatic(Base + FVector(0, 0, 152.), {32., 32., 32.}, GlowCol, 7.5f, FRotator(45., 45., 0.));
        ArenaClassicHelpers::AddLamp(S, Base + FVector(0, 0, 170.), GlowCol, 28.f, 420.f);
    }
}

void AArenaState::BuildLongestYard()
{
    using namespace ArenaClassicHelpers;

    Spawn = FVector(-340, -680, 92);
    for (const FVector& Start : {
        FVector(340, -680, 92), FVector(-240, 220, 92),
        FVector(340, 260, 92), FVector(180, 1520, 332)
    }) AddOpponent(Start);

    // Clean metallic space-arena palette (non-checkerboard brushed M_Alloy)
    const FLinearColor DeckMetal(.115f, .122f, .138f);
    const FLinearColor CatwalkMetal(.145f, .152f, .165f);
    const FLinearColor TrimSteel(.042f, .048f, .060f);
    const FLinearColor StoneWall(.175f, .162f, .158f);
    const FLinearColor Gold(.98f, .72f, .18f);
    const FLinearColor Cyan(.14f, .86f, 1.f);
    const FLinearColor Violet(.74f, .28f, 1.f);
    const FLinearColor CrimsonWall(.88f, .16f, .12f);
    const FLinearColor WarmWhite(1.f, .95f, .86f);
    const FLinearColor SlugGreen(.16f, .95f, .28f);

    // Warm crimson-amber ringed nebula sky lighting matching Q3DM17 palette
    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Sun = NewObject<UDirectionalLightComponent>(this);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetWorldRotation(FRotator(-32.f, 52.f, 0.f));
        Sun->SetLightColor(FLinearColor(1.f, .84f, .68f));
        Sun->SetIntensity(3.4f);
        ArenaLighting::GroundContacts(*Sun);
        Sun->RegisterComponent();

        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetLightColor(FLinearColor(.42f, .26f, .24f));
        Sky->SetIntensity(1.05f);
        Sky->SetRealTimeCapture(false);
        Sky->RegisterComponent();
    }

    // -------------------------------------------------------------------------
    // 1. Lower Main Arena Deck (Z = 0, X: -680..680, Y: -1020..660)
    // -------------------------------------------------------------------------
    AddAlloyDeck(*this, {0, -180, 0}, {1360, 1680, 0}, DeckMetal, TrimSteel, Gold);
    // Flush structural deck seam inlay strips (clean non-checkerboard metallic finish)
    for (double SX : {-1., 1.})
    {
        BatchStatic({SX * 320., -180., 1.}, {16., 1620., 2.}, TrimSteel);
        BatchStatic({SX * 520., -180., 1.}, {10., 1580., 2.}, TrimSteel);
    }
    BatchStatic({0., -180., 1.}, {1300., 18., 2.}, TrimSteel);
    AddLamp(*this, {0, -180, 440}, WarmWhite, 68.f, 2100.f);
    AddLamp(*this, {0, -340, 110}, WarmWhite, 34.f, 760.f);

    // Iconic Central Beveled 3-Pad Trapezoidal Kiosk (decorative landmark framing main deck)
    {
        const FVector Kiosk(0., -180., 0.);
        BatchStatic(Kiosk + FVector(0., 0., 26.), {220., 260., 52.}, TrimSteel);
        BatchStatic(Kiosk + FVector(0., 0., 54.), {140., 170., 10.}, Gold, 1.6f);
        // 3 angled visual golden chevron faces pointing West (-X), East (+X), and North (+Y)
        BatchStatic(Kiosk + FVector(-118., 0., 34.), {62., 128., 12.}, Gold, 1.9f, FRotator(36., 0., 0.));
        BatchStatic(Kiosk + FVector(118., 0., 34.), {62., 128., 12.}, Gold, 1.9f, FRotator(-36., 0., 0.));
        BatchStatic(Kiosk + FVector(0., 138., 34.), {128., 62., 12.}, Gold, 1.9f, FRotator(0., 0., -36.));
    }

    // Iconic Golden Teleporter Arch on Lower Main Deck -> High Overhang Canopy Deck
    AddGoldenTeleporter(*this, {-460, 220, 0}, {-220, -1380, 520}, 0.f, Gold, TrimSteel, Cyan);

    // Slanted Golden Accelerator aesthetic on North lip facing isolated Railgun island (v02_03m11s_022.jpg)
    BatchStatic({0., 595., 22.}, {220., 130., 14.}, Gold, 1.8f, FRotator(0., 0., -22.));
    AddTorchPillar(*this, {-240., 580., 0.}, StoneWall, Gold);
    AddTorchPillar(*this, {240., 580., 0.}, StoneWall, Gold);
    // Green slug ammo crate visual props flanking accelerator approach
    for (double SX : {-1., 1.})
    {
        BatchStatic({SX * 165., 430., 18.}, {36., 36., 36.}, TrimSteel);
        BatchStatic({SX * 165., 430., 18.}, {38., 22., 22.}, SlugGreen, 4.0f);
    }

    // -------------------------------------------------------------------------
    // 2. Suspended East Steel Catwalk & T-Spur (Z = 0, twin white strip guards)
    // -------------------------------------------------------------------------
    AddAlloyDeck(*this, {960, -90, 0}, {220, 1260, 0}, CatwalkMetal, TrimSteel, Gold);
    AddAlloyDeck(*this, {765, -180, 0}, {170, 220, 0}, CatwalkMetal, TrimSteel, Gold);
    // Two raised glowing white strip-light guard panels (v02_01m33s_011.jpg)
    for (double YPos : {-440., 120.})
    {
        BatchStatic({1066., YPos, 44.}, {16., 220., 88.}, TrimSteel);
        BatchStatic({1056., YPos, 54.}, {6., 188., 38.}, WarmWhite, 3.4f);
    }

    // -------------------------------------------------------------------------
    // 3. Upper Overhang / Rocket & Armor Deck (Y=-1520, Z=520)
    //    Sweeping curved concrete wing-awning + 3 spotlights + crimson back wall
    // -------------------------------------------------------------------------
    AddAlloyDeck(*this, {0, -1520, 520}, {980, 620, 0}, DeckMetal, TrimSteel, Violet);
    // Crimson-lit stone back wall (Y = -1830, Z: 520..940)
    Surface({0, -1830, 730}, {880, 44, 420}, StoneWall, 0, true);
    AddLamp(*this, {0, -1720, 720}, CrimsonWall, 74.f, 920.f);
    AddLamp(*this, {-260, -1720, 680}, CrimsonWall, 42.f, 680.f);
    AddLamp(*this, {260, -1720, 680}, CrimsonWall, 42.f, 680.f);

    // Sweeping curved concrete wing-awning / canopy overhanging Y: -1840..-1440 (Z=860..1080)
    // Clears landing zone (Y=-1340) in open sky!
    for (int32 I = -3; I <= 3; ++I)
    {
        const double X = I * 136.;
        const double Curve = (I * I) * 14.;
        BatchStatic({X, -1620. + Curve * 0.4, 935. + Curve * 0.55}, {148., 420., 36.}, StoneWall, 0.f, FRotator(I * 5.5, 0., -14.), nullptr, 0);
        BatchStatic({X, -1425. + Curve * 0.4, 985. + Curve * 0.55}, {148., 22., 48.}, TrimSteel, 0.f, FRotator(I * 5.5, 0., 0.));
    }
    // 3 angled spotlights under the curved awning illuminating the armor pedestal
    for (double XSpot : {-220., 0., 220.})
    {
        BatchStatic({XSpot, -1480., 910.}, {36., 36., 24.}, TrimSteel, 0.f, FRotator(0., 0., 32.));
        BatchStatic({XSpot, -1505., 888.}, {28., 28., 6.}, WarmWhite, 3.0f, FRotator(0., 0., 32.));
        AddLamp(*this, {XSpot, -1580., 810.}, WarmWhite, 42.f, 680.f);
    }
    // Armor pedestal centered beneath awning
    BatchStatic({0, -1680, 534}, {112., 112., 28.}, TrimSteel);
    BatchStatic({0, -1680, 549}, {88., 88., 4.}, Gold, 2.0f);
    AddLamp(*this, {0, -1420, 740}, Violet, 44.f, 1000.f);

    // -------------------------------------------------------------------------
    // 4. Void-Isolated Rear Railgun Island (Y=+1480, Z=240)
    //    480 cm open void gap from main deck (Y=+660..+1140) — ZERO walkable bridges!
    // -------------------------------------------------------------------------
    AddAlloyDeck(*this, {0, 1480, 240}, {760, 680, 0}, DeckMetal, TrimSteel, Cyan);
    AddLamp(*this, {0, 1480, 520}, Cyan, 44.f, 1050.f);
    // Low framing crown rail at rear of island
    BatchStatic({0, 1806, 290}, {420., 22., 96.}, TrimSteel);
    BatchStatic({0, 1806, 340}, {428., 26., 6.}, Cyan, 2.2f);

    // -------------------------------------------------------------------------
    // 5. Compact Floating Mid-Air Quad Damage Island (X=-1080, Y=-340, Z=260)
    //    Featuring iconic twin tilted side bounce fins (v02_01m33s_011.jpg)
    // -------------------------------------------------------------------------
    AddAlloyDeck(*this, {-1080, -340, 260}, {420, 480, 0}, DeckMetal, TrimSteel, Violet);
    for (double SX : {-1., 1.})
    {
        BatchStatic({-1080. + SX * 238., -340., 286.}, {88., 164., 16.}, TrimSteel, 0.f, FRotator(SX * 28., 0., 0.));
        BatchStatic({-1080. + SX * 238., -340., 296.}, {64., 132., 4.}, Gold, 2.2f, FRotator(SX * 28., 0., 0.));
    }
    AddLamp(*this, {-1080, -340, 490}, Violet, 40.f, 900.f);

    // -------------------------------------------------------------------------
    // 6. Authentic Jump-Pad Trajectories (all verified clear in both gravities)
    // -------------------------------------------------------------------------
    // Main deck -> Void-isolated Railgun island (center accelerator + twin flank arcs)
    AddPad(*this, {0, 500, 0}, {0, 1280, 240}, 0.90f, Gold);
    AddPad(*this, {-460, 460, 0}, {-220, 1340, 240}, 0.95f, Cyan);
    AddPad(*this, {460, 460, 0}, {220, 1340, 240}, 0.95f, Cyan);
    // Mid Railgun island -> Lower Main deck return pad
    AddPad(*this, {0, 1660, 240}, {0, 260, 0}, 1.12f, Gold);
    // Lower Main deck south -> High overhang canopy deck (framed by Shot 00!)
    AddPad(*this, {0, -775, 0}, {0, -1340, 520}, 1.16f, Violet);
    // East catwalk flank -> High overhang canopy deck
    AddPad(*this, {960, -560, 0}, {260, -1320, 520}, 1.18f, Violet);
    // Lower Main deck west -> Compact floating Quad island -> High overhang canopy deck
    AddPad(*this, {-460, -480, 0}, {-1080, -240, 260}, 0.95f, Gold);
    AddPad(*this, {-1080, -420, 260}, {-260, -1320, 520}, 1.08f, Violet);

    HealthItemPos = FVector(0, 120, 0);
    HazardZones.Add({FBox(FVector(-9000, -9000, -2500), FVector(9000, 9000, -340)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
