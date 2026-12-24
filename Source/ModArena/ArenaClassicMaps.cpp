#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Math/RandomStream.h"

namespace ArenaClassicHelpers
{
static void AddLamp(AArenaState& S, const FVector& At, const FLinearColor& Col, float Candela, float Radius)
{
    if (S.GetNetMode() == NM_DedicatedServer) return;
    auto* L = NewObject<UPointLightComponent>(&S);
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    L->SetLightColor(Col);
    L->SetIntensityUnits(ELightUnits::Candelas);
    L->SetIntensity(Candela);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(false);
    L->RegisterComponent();
}

static void AddSpaceSky(AArenaState& S, int32 Seed, const FLinearColor& PlanetCol, const FLinearColor& AccentA, const FLinearColor& AccentB)
{
    if (S.GetNetMode() == NM_DedicatedServer) return;
    auto* Sun = NewObject<UDirectionalLightComponent>(&S);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-34.f, 48.f, 0.f));
    Sun->SetLightColor(FLinearColor(.80f, .90f, 1.f));
    Sun->SetIntensity(3.4f);
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();

    auto* Sky = NewObject<USkyLightComponent>(&S);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetLightColor(FLinearColor(.22f, .34f, .58f));
    Sky->SetIntensity(0.95f);
    Sky->SetRealTimeCapture(false);
    Sky->RegisterComponent();

    if (S.Sphere)
    {
        auto* Planet = S.Panel({5400, 6100, 1900}, {2600, 2600, 2600}, PlanetCol, 1.8f, false);
        Planet->SetStaticMesh(S.Sphere);
        Planet->SetWorldScale3D(FVector(26., 26., 26.));
        auto* Moon = S.Panel({-5100, 5300, 2900}, {760, 760, 760}, AccentB, 2.2f, false);
        Moon->SetStaticMesh(S.Sphere);
        Moon->SetWorldScale3D(FVector(7.6, 7.6, 7.6));
    }

    FRandomStream Rand(Seed);
    for (int32 I = 0; I < 280; ++I)
    {
        const float Az = Rand.FRandRange(0.f, UE_TWO_PI);
        const float El = Rand.FRandRange(-0.4f, 1.35f);
        const double Dist = Rand.FRandRange(7600.f, 13000.f);
        const FVector Pos(FMath::Cos(El) * FMath::Cos(Az) * Dist, FMath::Cos(El) * FMath::Sin(Az) * Dist, FMath::Sin(El) * Dist + 500.0);
        const float Sz = Rand.FRandRange(22.f, 64.f);
        const FLinearColor Col = (I % 5 == 0) ? AccentA : (I % 7 == 0) ? AccentB : FLinearColor(.90f, .94f, 1.f);
        S.BatchStatic(Pos, {Sz, Sz, Sz}, Col, Rand.FRandRange(5.f, 12.f));
    }
}

static void AddDeck(AArenaState& S, const FVector& Center, const FVector& Size, const FLinearColor& DeckCol, const FLinearColor& TrimCol, const FLinearColor& Accent, int32 SurfKind = 0)
{
    const double Thick = 36.;
    S.Surface(Center - FVector(0, 0, Thick * 0.5), {Size.X, Size.Y, Thick}, DeckCol, SurfKind, true);
    S.BatchStatic(Center - FVector(0, 0, Thick + 16.), {FMath::Max(40., Size.X - 32.), FMath::Max(40., Size.Y - 32.), 32.}, TrimCol);
    for (double Side : {-1., 1.})
    {
        S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 4.), 0, -4.), {8., Size.Y + 12., 14.}, TrimCol);
        S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 8.), 0, -2.), {3., Size.Y, 4.}, Accent, 4.5f);
        S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 4.), -4.), {Size.X + 12., 8., 14.}, TrimCol);
        S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 8.), -2.), {Size.X, 3., 4.}, Accent, 4.5f);
    }
}

static void AddPad(AArenaState& S, const FVector& Pos, const FVector& Target, float FlightSec, const FLinearColor& Accent)
{
    S.Pads.Add(Pos);
    const double G = 980.0 * 2.05; // Foundry default gravity
    FVector Launch = (Target + FVector(0, 0, 110.) - (Pos + FVector(0, 0, 88.))) / FMath::Max(0.45f, FlightSec);
    Launch.Z += 0.5 * G * FlightSec;
    S.PadLaunches.Add({Pos, Launch, 132.f});

    const FLinearColor BaseIron(.025f, .032f, .042f);
    S.BatchStatic(Pos + FVector(0, 0, 2.), {200, 200, 4}, BaseIron);
    for (double D : {-1., 1.})
    {
        S.BatchStatic(Pos + FVector(D * 96., 0, 4.5), {6, 196, 3}, Accent, 5.f);
        S.BatchStatic(Pos + FVector(0, D * 96., 4.5), {196, 6, 3}, Accent, 5.f);
        S.BatchStatic(Pos + FVector(D * 34., 0, 5.5), {64, 12, 3}, Accent, 6.5f, FRotator(0, -D * 22., 0));
    }
    AddLamp(S, Pos + FVector(0, 0, 50.), Accent, 26.f, 340.f);
}

static void AddTeleporter(AArenaState& S, const FVector& Entry, const FVector& Exit, float ExitYaw, const FLinearColor& Accent)
{
    S.Teleporters.Add({Entry, Exit, ExitYaw, 96.f});
    const FLinearColor FrameCol(.045f, .055f, .070f);
    // Archway frame + shimmering portal core at Entry
    for (double Side : {-1., 1.})
        S.BatchStatic(Entry + FVector(0, Side * 86., 110.), {34, 24, 220}, FrameCol);
    S.BatchStatic(Entry + FVector(0, 0, 224.), {42, 196, 26}, FrameCol);
    S.BatchStatic(Entry + FVector(0, 0, 110.), {10, 148, 204}, Accent, 7.5f);
    S.BatchStatic(Entry + FVector(0, 0, 3.), {170, 170, 6}, Accent, 5.f);
    // Exit receiver ring
    S.BatchStatic(Exit + FVector(0, 0, 3.), {150, 150, 6}, FrameCol);
    S.BatchStatic(Exit + FVector(0, 0, 6.), {130, 130, 4}, Accent, 3.8f);
    AddLamp(S, Entry + FVector(0, 0, 115.), Accent, 36.f, 420.f);
    AddLamp(S, Exit + FVector(0, 0, 60.), Accent, 18.f, 260.f);
}

static void AddRamp(AArenaState& S, const FVector& Start, const FVector& End, float Width, const FLinearColor& Col, int32 SurfKind = 0)
{
    const FVector Delta = End - Start;
    const double Length = Delta.Size();
    if (Length < 10.) return;
    const FVector Mid = (Start + End) * 0.5 - FVector(0, 0, 12.);
    auto* Slab = S.Surface(Mid, {Length, Width, 24.}, Col, SurfKind, true);
    if (Slab) Slab->SetWorldRotation(Delta.Rotation());
}
} // namespace ArenaClassicHelpers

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

    AddSpaceSky(*this, 17171, FLinearColor(.42f, .18f, .14f), Amber, Cyan);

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
    // Upper Rail overlook balcony (Y = +1960, Z = 440)
    AddDeck(*this, {0, 1960, 440}, {680, 460, 0}, Deck, Trim, Cyan, 0);
    Surface({0, 2170, 520}, {520, 28, 160}, Trim, 1, true);
    AddRamp(*this, {-260, 1640, 240}, {-260, 1740, 440}, 180, Deck, 0);
    AddRamp(*this, {260, 1640, 240}, {260, 1740, 440}, 180, Deck, 0);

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
        AddPad(*this, {SX * 460., 520., 0.}, {SX * 280., 1160., 240.}, 0.95f, Cyan);
        // Flank launch pads -> High Quad/BFG island
        AddPad(*this, {SX * 1120., -460., 180.}, {SX * 160., -1360., 520.}, 1.15f, Violet);
    }
    // Central south launch pad -> High Quad/BFG island & Mid Rail return pad
    AddPad(*this, {0, -860, 0}, {0, -1340, 520}, 1.05f, Violet);
    AddPad(*this, {0, 1020, 240}, {0, 100, 0}, 0.95f, Amber);

    HealthItemPos = FVector(0, -180, 0);
    HazardZones.Add({FBox(FVector(-9000, -9000, -2500), FVector(9000, 9000, -340)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}

// -----------------------------------------------------------------------------
// 2. CampingGrounds (Q3DM6 — 3-tier competitive duel/TDM classic) [#363]
// -----------------------------------------------------------------------------
void AArenaState::BuildCampingGrounds()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-1180, -920, 92);
    for (const FVector& Start : {
        FVector(1180, 920, 92), FVector(-1180, 920, 92),
        FVector(1180, -920, 92), FVector(0, -980, 552)
    }) AddOpponent(Start);

    const FLinearColor Stone(.155f, .148f, .135f), Steel(.095f, .110f, .130f), Dark(.035f, .042f, .052f);
    const FLinearColor Torch(1.f, .58f, .18f), Cyan(.14f, .84f, 1.f), Crimson(.95f, .22f, .14f);

    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetLightColor(FLinearColor(.42f, .46f, .54f));
        Sky->SetIntensity(0.75f);
        Sky->SetRealTimeCapture(false);
        Sky->RegisterComponent();
    }

    // Outer vaulted enclosure (3000 x 2600 x 920 cm)
    Surface({0, 0, -24}, {3040, 2640, 48}, Stone, 0, true);
    Surface({0, 0, 940}, {3040, 2640, 48}, Dark, 1, true);
    for (double S : {-1., 1.})
    {
        Surface({S * 1500., 0., 460.}, {48, 2640, 920}, Stone, 0, true);
        Surface({0., S * 1300., 460.}, {3040, 48, 920}, Stone, 0, true);
    }

    // Mid-tier perimeter catwalks (Z = 240) + iconic central bridge & Railgun pillar jump!
    AddDeck(*this, {-1120, 0, 240}, {720, 2400, 0}, Steel, Dark, Torch, 1);
    AddDeck(*this, {1120, 0, 240}, {720, 2400, 0}, Steel, Dark, Cyan, 1);
    // Central crossing bridge (X = -760..+240, Y = 0, Z = 240)
    AddDeck(*this, {-260, 0, 240}, {1000, 320, 0}, Stone, Dark, Torch, 0);
    // Iconic Q3DM6 Railgun pillar island (gap of 200 cm from bridge for the classic strafe-jump!)
    AddDeck(*this, {560, 0, 240}, {240, 240, 0}, Steel, Dark, Cyan, 1);
    Surface({560, 0, 120}, {160, 160, 240}, Stone, 0, true);
    AddLamp(*this, {560, 0, 360}, Cyan, 34.f, 520.f);

    // Upper Red Armor balcony on South wall (Y = -1020, Z = 460) & North Mega overlook (Y = +1020, Z = 460)
    AddDeck(*this, {0, -1020, 460}, {1760, 480, 0}, Steel, Dark, Crimson, 1);
    AddDeck(*this, {0, 1020, 460}, {1760, 480, 0}, Steel, Dark, Torch, 1);
    AddLamp(*this, {0, -1020, 620}, Crimson, 42.f, 900.f);
    AddLamp(*this, {0, 1020, 620}, Torch, 42.f, 900.f);

    // Walkable ramps: Ground -> Mid (North/South ends), Mid -> Upper (West/East stairs)
    AddRamp(*this, {-620, -680, 0}, {-840, -680, 240}, 220, Stone, 0);
    AddRamp(*this, {620, 680, 0}, {840, 680, 240}, 220, Stone, 0);
    AddRamp(*this, {-1120, -480, 240}, {-1120, -780, 460}, 220, Steel, 1);
    AddRamp(*this, {1120, 480, 240}, {1120, 780, 460}, 220, Steel, 1);

    // Structural atrium pillars for duel audio-play & sightline breaks
    for (double SX : {-1., 1.}) for (double SY : {-1., 1.})
    {
        Surface({SX * 520., SY * 540., 460.}, {120, 120, 920}, Stone, 0, true);
        BatchStatic({SX * 520., SY * 540., 260.}, {130, 130, 12}, Torch, 4.f);
    }

    // Two classic Q3DM6 portal teleporters (Lower corners -> Upper balconies!)
    AddTeleporter(*this, {-1240, 1040, 0}, {620, -1020, 460}, 180.f, Cyan);
    AddTeleporter(*this, {1240, -1040, 0}, {-620, 1020, 460}, 0.f, Torch);

    // Jump pads in lower atrium flanking the bridge
    AddPad(*this, {0, -560, 0}, {0, -960, 460}, 0.90f, Crimson);
    AddPad(*this, {0, 560, 0}, {0, 960, 460}, 0.90f, Torch);

    AddLamp(*this, {0, 0, 680}, FLinearColor(1.f, .90f, .78f), 70.f, 2200.f);
    AddLamp(*this, {-1120, 0, 520}, Torch, 38.f, 1200.f);
    AddLamp(*this, {1120, 0, 520}, Cyan, 38.f, 1200.f);

    HealthItemPos = FVector(0, 0, 0);
    BuildHealthItem();
}

// -----------------------------------------------------------------------------
// 3. SpaceCTF (Q3CTF4 — Twin floating space islands + mid Quad) [#363]
// -----------------------------------------------------------------------------
void AArenaState::BuildSpaceCTF()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-1950, -340, 172);
    for (const FVector& Start : {
        FVector(1950, 340, 172), FVector(-1950, 340, 172),
        FVector(1950, -340, 172), FVector(0, 0, 452)
    }) AddOpponent(Start);

    const FLinearColor Deck(.072f, .088f, .112f), Trim(.028f, .036f, .048f);
    const FLinearColor RedCol(1.f, .18f, .10f), BlueCol(.10f, .54f, 1.f), Gold(1.f, .78f, .18f);

    AddSpaceSky(*this, 34343, FLinearColor(.10f, .22f, .54f), BlueCol, RedCol);

    // Symmetrical Red (-X) and Blue (+X) space fortresses
    for (int32 Team = 0; Team < 2; ++Team)
    {
        const double Dir = Team == 0 ? -1. : 1.;
        const FLinearColor Accent = Team == 0 ? RedCol : BlueCol;
        // Main base deck (X = +-1950, Z = 80)
        AddDeck(*this, {Dir * 1950., 0., 80.}, {1080, 1480, 0}, Deck, Trim, Accent, 0);
        // Elevated Flag Sanctuary behind base (X = +-2620, Z = 280)
        AddDeck(*this, {Dir * 2620., 0., 280.}, {560, 760, 0}, Deck, Trim, Accent, 0);
        Surface({Dir * 2890., 0., 400.}, {32, 620, 240}, Trim, 1, true);
        BatchStatic({Dir * 2870., 0., 480.}, {8, 560, 14}, Accent, 6.f);
        // Dual ramps up to Flag Sanctuary
        for (double SY : {-1., 1.})
            AddRamp(*this, {Dir * 2240., SY * 220., 80.}, {Dir * 2380., SY * 220., 280.}, 180, Deck, 0);
        // Forward defensive cover walls
        for (double SY : {-1., 1.})
            Surface({Dir * 1540., SY * 380., 160.}, {32, 340, 160}, Trim, 1, true);
        // Twin void-crossing jump pads -> Central Quad Island & Flank Bridges
        AddPad(*this, {Dir * 1520., 0., 80.}, {Dir * 220., 0., 360.}, 1.15f, Gold);
        for (double SY : {-1., 1.})
            AddPad(*this, {Dir * 1560., SY * 620., 80.}, {Dir * 640., SY * 820., 120.}, 0.90f, Accent);
        AddLamp(*this, {Dir * 2050., 0., 480.}, Accent, 52.f, 1600.f);
    }

    // Central floating Quad Damage nexus (X = 0, Y = 0, Z = 360)
    AddDeck(*this, {0, 0, 360}, {680, 680, 0}, Deck, Trim, Gold, 0);
    AddLamp(*this, {0, 0, 560}, Gold, 46.f, 1100.f);

    // North & South narrow flank space bridges connecting Red <-> Blue (Y = +-820, Z = 120)
    for (double SY : {-1., 1.})
    {
        AddDeck(*this, {0., SY * 820., 120.}, {1720, 280, 0}, Deck, Trim, Gold, 0);
        AddPad(*this, {0., SY * 820., 120.}, {0., SY * 180., 360.}, 0.85f, Gold);
    }

    HealthItemPos = FVector(0, 0, 360);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -320)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}

// -----------------------------------------------------------------------------
// 4. Deck16 (UT99 DM-Deck16][ — multi-tier industrial acid-pit temple) [#368]
// -----------------------------------------------------------------------------
void AArenaState::BuildDeck16()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-1280, -960, 92);
    for (const FVector& Start : {
        FVector(1280, 960, 92), FVector(-1280, 960, 92),
        FVector(1280, -960, 92), FVector(0, 1080, 352)
    }) AddOpponent(Start);

    const FLinearColor Iron(.095f, .105f, .118f), Rust(.18f, .11f, .075f), Dark(.028f, .034f, .042f);
    const FLinearColor AcidGreen(.16f, .96f, .18f), Amber(1.f, .64f, .12f), Cyan(.14f, .86f, 1.f);

    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetLightColor(FLinearColor(.26f, .38f, .30f));
        Sky->SetIntensity(0.85f);
        Sky->SetRealTimeCapture(false);
        Sky->RegisterComponent();
    }

    // Outer industrial warehouse walls (3400 x 3000 x 1060)
    Surface({0, 0, 1060}, {3440, 3040, 48}, Dark, 1, true);
    for (double S : {-1., 1.})
    {
        Surface({S * 1700., 0., 530.}, {48, 3040, 1060}, Iron, 1, true);
        Surface({0., S * 1500., 530.}, {3440, 48, 1060}, Iron, 1, true);
    }

    // Sunken Acid Vat floor (Z = -140, 1200 x 1100 center pit) + glowing acid surface
    Surface({0, 0, -164}, {1260, 1160, 48}, Dark, 0, true);
    BatchStatic({0, 0, -110}, {1220, 1120, 12}, AcidGreen, 6.2f);
    AddLamp(*this, {0, 0, 40}, AcidGreen, 56.f, 1400.f);
    HazardZones.Add({FBox(FVector(-610, -560, -165), FVector(610, 560, -72)), TEXT("Acid"), 28, 0.45f, false, true});

    // Main perimeter walkways framing the acid vat (Z = 0)
    Surface({-1150, 0, -24}, {1100, 3000, 48}, Iron, 0, true);
    Surface({1150, 0, -24}, {1100, 3000, 48}, Iron, 0, true);
    Surface({0, -1025, -24}, {1200, 950, 48}, Iron, 0, true);
    Surface({0, 1025, -24}, {1200, 950, 48}, Iron, 0, true);
    // Narrow cross-bridge spanning the acid pit (Z = 0)
    AddDeck(*this, {0, 0, 0}, {1240, 220, 0}, Rust, Dark, Amber, 1);

    // Mid-tier Flak / Shock catwalks (Z = 260)
    AddDeck(*this, {-1240, 0, 260}, {840, 2400, 0}, Iron, Dark, Amber, 1);
    AddDeck(*this, {1240, 0, 260}, {840, 2400, 0}, Iron, Dark, Cyan, 1);
    AddDeck(*this, {0, 1120, 260}, {1680, 620, 0}, Iron, Dark, Amber, 1);

    // Upper Sniper / Bio gantry (Z = 520) + Hidden Redeemer alcove (Y = -1240, Z = 440)
    AddDeck(*this, {-1320, 0, 520}, {520, 1800, 0}, Rust, Dark, Amber, 1);
    AddDeck(*this, {0, -1240, 440}, {820, 440, 0}, Rust, Dark, AcidGreen, 1);
    AddLamp(*this, {0, -1240, 620}, Amber, 36.f, 700.f);

    // Walkable ramps & lifts
    AddRamp(*this, {-780, 680, 0}, {-960, 680, 260}, 220, Iron, 1);
    AddRamp(*this, {780, -680, 0}, {960, -680, 260}, 220, Iron, 1);
    AddRamp(*this, {-1240, 420, 260}, {-1240, 820, 520}, 220, Rust, 1);
    AddPad(*this, {960, 820, 0}, {960, 1120, 260}, 0.78f, Cyan);
    AddPad(*this, {-780, -1060, 0}, {-280, -1240, 440}, 0.95f, Amber);

    // Acid-pit escape teleporter + flank teleporter
    AddTeleporter(*this, {0, 440, -140}, {1240, 0, 260}, 180.f, AcidGreen);
    AddTeleporter(*this, {1360, -1180, 0}, {-1320, -480, 520}, 0.f, Cyan);

    AddLamp(*this, {0, 0, 760}, FLinearColor(.92f, .96f, .88f), 68.f, 2400.f);
    HealthItemPos = FVector(0, 1040, 0);
    BuildHealthItem();
}

// -----------------------------------------------------------------------------
// 5. FacingWorlds (UT99 CTF-Face — iconic twin asteroid spires) [#368]
// -----------------------------------------------------------------------------
void AArenaState::BuildFacingWorlds()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-2260, -240, 92);
    for (const FVector& Start : {
        FVector(2260, 240, 92), FVector(-2260, 240, 92),
        FVector(2260, -240, 92), FVector(0, 0, 152)
    }) AddOpponent(Start);

    const FLinearColor Rock(.125f, .120f, .135f), Tower(.068f, .076f, .095f), Trim(.024f, .030f, .042f);
    const FLinearColor RedCol(1.f, .16f, .10f), BlueCol(.10f, .52f, 1.f), Cyan(.14f, .88f, 1.f);

    AddSpaceSky(*this, 99199, FLinearColor(.14f, .34f, .72f), Cyan, BlueCol);

    // Central arched asteroid land-bridge spanning Red (-2400) <-> Blue (+2400)
    AddDeck(*this, {0, 0, 60}, {1100, 440, 0}, Rock, Trim, Cyan, 0);
    AddRamp(*this, {-1480, 0, 0}, {-540, 0, 60}, 420, Rock, 0);
    AddRamp(*this, {1480, 0, 0}, {540, 0, 60}, 420, Rock, 0);
    // Iconic central rock cover formations
    for (double SX : {-1., 1.})
    {
        Surface({SX * 460., SX * 120., 120.}, {120, 110, 140}, Rock, 0, true);
        Surface({SX * 1020., -SX * 140., 80.}, {140, 120, 130}, Rock, 0, true);
    }

    // Twin 3-story Sniper Towers (Red at -2350, Blue at +2350)
    for (int32 Team = 0; Team < 2; ++Team)
    {
        const double Dir = Team == 0 ? -1. : 1.;
        const FLinearColor Accent = Team == 0 ? RedCol : BlueCol;
        // Ground base courtyard & Flag Hall (Z = 0)
        AddDeck(*this, {Dir * 2220., 0., 0.}, {1560, 1240, 0}, Rock, Trim, Accent, 0);
        // Side tower fortress walls framing the flag sanctum
        for (double SY : {-1., 1.})
        {
            Surface({Dir * 2420., SY * 440., 460.}, {560, 44, 920}, Tower, 1, true);
            BatchStatic({Dir * 2420., SY * 415., 760.}, {480, 8, 18}, Accent, 6.f);
        }
        Surface({Dir * 2720., 0., 460.}, {44, 920, 920}, Tower, 1, true);
        // Tier 2 Mid Sniper Balcony (Z = 340) & Tier 3 Crow's Nest (Z = 660)
        AddDeck(*this, {Dir * 2240., 0., 340.}, {520, 820, 0}, Tower, Trim, Accent, 1);
        AddDeck(*this, {Dir * 2340., 0., 660.}, {420, 680, 0}, Tower, Trim, Accent, 1);
        // Parapet cover on sniper ledges
        Surface({Dir * 1990., 0., 392.}, {24, 520, 104}, Tower, 1, true);
        Surface({Dir * 2140., 0., 712.}, {24, 460, 104}, Tower, 1, true);
        // Internal tower teleporters: Base -> Tier 2, Tier 2 -> Tier 3
        AddTeleporter(*this, {Dir * 2480., -310., 0.}, {Dir * 2360., 0., 340.}, Dir < 0 ? 0.f : 180.f, Accent);
        AddTeleporter(*this, {Dir * 2480., 310., 0.}, {Dir * 2440., 0., 660.}, Dir < 0 ? 0.f : 180.f, Cyan);
        AddLamp(*this, {Dir * 2240., 0., 520.}, Accent, 54.f, 1600.f);
    }

    HealthItemPos = FVector(0, 0, 60);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -320)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}

// -----------------------------------------------------------------------------
// 6. Morpheus (UT99 DM-Morpheus — 3 low-grav skyscraper rooftops) [#368]
// -----------------------------------------------------------------------------
void AArenaState::BuildMorpheus()
{
    using namespace ArenaClassicHelpers;
    Spawn = FVector(-1460, -340, 212);
    for (const FVector& Start : {
        FVector(1460, 340, 212), FVector(0, 0, 412),
        FVector(-1460, 340, 212), FVector(1460, -340, 212)
    }) AddOpponent(Start);

    const FLinearColor Roof(.082f, .090f, .106f), Glass(.045f, .062f, .092f), Trim(.022f, .028f, .038f);
    const FLinearColor Cyan(.12f, .86f, 1.f), Gold(1.f, .72f, .16f), Violet(.68f, .24f, 1.f);

    AddSpaceSky(*this, 64264, FLinearColor(.16f, .18f, .32f), Cyan, Gold);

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
    AddPad(*this, {-1080, 0, 120}, {-280, 0, 320}, 1.05f, Cyan);
    AddPad(*this, {1080, 0, 120}, {280, 0, 320}, 1.05f, Violet);
    AddPad(*this, {-340, 360, 320}, {-1240, 280, 120}, 0.95f, Gold);
    AddPad(*this, {340, -360, 320}, {1240, -280, 120}, 0.95f, Gold);
    // Outer high-speed cross-rooftop flank pads
    AddPad(*this, {-1460, -520, 120}, {0, -520, 320}, 1.15f, Cyan);
    AddPad(*this, {1460, 520, 120}, {0, 520, 320}, 1.15f, Violet);

    HealthItemPos = FVector(0, 0, 320);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -340)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
