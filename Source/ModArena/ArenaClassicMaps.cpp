#include "ArenaMode.h"
#include "FacingWorlds.h"
#include "ProceduralMeshComponent.h"
#include "Skyline.h"
#include "ArenaLighting.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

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

static void AddSpaceSky(AArenaState& S)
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
    S.PadLaunches.Add({Pos,Target,FlightSec,100.f});
    Skyline::LaunchPad(S,Pos,Target,100.f,Accent);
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
    const FVector Mid = (Start + End) * 0.5 - Delta.Rotation().RotateVector(FVector(0, 0, 12.));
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

    AddSpaceSky(*this);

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
    // Upper Rail overlook balcony (Y = +2140, Z = 440)
    AddDeck(*this, {0, 2140, 440}, {680, 460, 0}, Deck, Trim, Cyan, 0);
    Surface({0, 2350, 520}, {520, 28, 160}, Trim, 1, true);
    AddRamp(*this, {-260, 1640, 240}, {-260, 1910, 440}, 180, Deck, 0);
    AddRamp(*this, {260, 1640, 240}, {260, 1910, 440}, 180, Deck, 0);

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
        AddPad(*this, {SX * 460., 512., 0.}, {SX * 280., 1160., 240.}, 0.95f, Cyan);
        // Flank launch pads -> High Quad/BFG island
        AddPad(*this, {SX * 1120., -460., 180.}, {SX * 160., -1360., 520.}, 1.15f, Violet);
    }
    // Central south launch pad -> High Quad/BFG island & Mid Rail return pad
    AddPad(*this, {0, -775, 0}, {0, -1340, 520}, 1.16f, Violet);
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
    AddDeck(*this, {0, -1020, 460}, {2040, 480, 0}, Steel, Dark, Crimson, 1);
    AddDeck(*this, {0, 1020, 460}, {2040, 480, 0}, Steel, Dark, Torch, 1);
    AddLamp(*this, {0, -1020, 620}, Crimson, 42.f, 900.f);
    AddLamp(*this, {0, 1020, 620}, Torch, 42.f, 900.f);

    // Walkable ramps: Ground -> Mid (North/South ends), Mid -> Upper (West/East stairs)
    AddRamp(*this, {-420, -748, 0}, {-760, -748, 240}, 220, Stone, 0);
    AddRamp(*this, {420, 748, 0}, {760, 748, 240}, 220, Stone, 0);
    AddRamp(*this, {-900, -480, 240}, {-900, -780, 460}, 220, Steel, 1);
    AddRamp(*this, {900, 480, 240}, {900, 780, 460}, 220, Steel, 1);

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
    AddPad(*this, {0, -430, 0}, {0, -935, 460}, 1.06f, Crimson);
    AddPad(*this, {0, 430, 0}, {0, 935, 460}, 1.06f, Torch);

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

    AddSpaceSky(*this);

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
            AddRamp(*this, {Dir * 2040., SY * 220., 80.}, {Dir * 2340., SY * 220., 280.}, 180, Deck, 0);
        // Forward defensive cover walls
        for (double SY : {-1., 1.})
            Surface({Dir * 1540., SY * 333., 160.}, {32, 268, 160}, Trim, 1, true);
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
    AddDeck(*this, {-1240, 80, 260}, {840, 2560, 0}, Iron, Dark, Amber, 1);
    AddDeck(*this, {1240, 0, 260}, {840, 2400, 0}, Iron, Dark, Cyan, 1);
    AddDeck(*this, {0, 1120, 260}, {1680, 620, 0}, Iron, Dark, Amber, 1);

    // Upper Sniper / Bio gantry (Z = 520) + Hidden Redeemer alcove (Y = -1240, Z = 440)
    AddDeck(*this, {-1320, 0, 520}, {520, 1800, 0}, Rust, Dark, Amber, 1);
    AddDeck(*this, {0, -1240, 440}, {820, 440, 0}, Rust, Dark, AcidGreen, 1);
    AddLamp(*this, {0, -1240, 620}, Amber, 36.f, 700.f);

    // Walkable ramps & lifts
    AddRamp(*this, {-460, 693, 0}, {-820, 693, 260}, 200, Iron, 1);
    AddRamp(*this, {460, -693, 0}, {820, -693, 260}, 200, Iron, 1);
    AddRamp(*this, {-1240, 1240, 260}, {-1240, 900, 520}, 220, Rust, 1);
    AddPad(*this, {705, 450, 0}, {520, 1040, 260}, 0.92f, Cyan);
    AddPad(*this, {-692, -1060, 0}, {-245, -1240, 440}, 1.08f, Amber);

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
    using namespace FacingWorlds;
    Spawn=Start(-1.,0)+FVector(0,0,92);
    for(int J=1;J<12;++J) AddOpponent(Start(J%2?1.:-1.,J/2));
    AddSpaceSky(*this);
    const FLinearColor Stone(.46f,.39f,.32f);
    auto Pylon=[&](double X,double Y,double Z,double W,double D,double H){
        Surface({X,Y,Z},{W,D,H},Stone,1,true);
    };
    // One stable movement base for all seven convex slabs. Keep collision on
    // servers and clients even if the optional Nanite shell is unavailable.
    auto* Ground=NewObject<UProceduralMeshComponent>(this,TEXT("FaceCauseway"));
    Ground->SetNetAddressable();
    Ground->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Ground->bUseComplexAsSimpleCollision=false;
    TArray<TArray<FVector>> Hulls;
    TArray<FVector> Points;
    TArray<int32> Indices;
    Ribbons([&](const TArray<FVector>& Ring){
        TArray<FVector> Hull=Ring;
        const int32 N=Ring.Num(),Base=Points.Num();
        for(const auto& V:Ring) Hull.Add(V-FVector(0,0,160));
        Points.Append(Hull);
        Hulls.Add(MoveTemp(Hull));
        const bool Flip=FVector::CrossProduct(Ring[1]-Ring[0],Ring[2]-Ring[0]).Z>0;
        auto Tri=[&](int A,int B,int C){
            Indices.Append({Base+A,Base+(Flip?C:B),Base+(Flip?B:C)});
        };
        for(int I=2;I<N;++I){ Tri(0,I-1,I); Tri(N,N+I,N+I-1); }
        for(int I=0;I<N;++I){
            const int J=(I+1)%N;
            Tri(I,N+I,J); Tri(J,N+I,N+J);
        }
    });
    Ground->CreateMeshSection(0,Points,Indices,{},{},{},{},true);
    Ground->SetCollisionConvexMeshes(Hulls);
    Ground->RegisterComponent();
    for(double S:{-1.,1.}){
        const auto Team=S<0?FLinearColor(1,.12f,.04f):FLinearColor(.08f,.41f,1);
        for(double K:{-1.,1.}){
            // Each portal is recessed to the outside of the two flag routes.
            Pylon(S*4800,K*1090,620,2000,180,1240);
            Pylon(S*3720,K*780,594,520,640,1188);
            // Keep the flared buttress and the low outer ribs solid at eye height.
            Pylon(S*3335,K*780,594,250,640,1188);
            Pylon(S*4570,K*1230,595,2070,218,1190);
            Pylon(S*4070,K*780,1460,1260,562,440);
            Pylon(S*3402,K*420,1481,117,135,365);
            Pylon(S*4890,K*705,2310,1350,200,1300);
            Pylon(S*3880,K*694,2310,670,220,1300);
            Pylon(S*3740,K*680,3040,520,180,100);
            const double Z=K<0?Mid:Roof;
            AddTeleporter(*this,{S*5050,K*851,0},{S*4350,0,Z},S<0?0.f:180.f,
                K<0?Team:FLinearColor(.23f,.91f,1.f));
        }
        // Walk around the central monolith to reach the rear flag chamber.
        Pylon(S*4730,0,500,360,570,1000);
        Pylon(S*5720,0,605,160,2000,1210);
        Pylon(S*4600,0,1214,2400,2170,52);
        Pylon(S*5200,0,1460,1060,1780,440);
        Pylon(S*3440,0,1287,80,1020,94);
        Pylon(S*4520,0,1720,2160,1850,80);
        Pylon(S*4920,0,2355,1220,1210,1190);
        Pylon(S*3750,0,2355,500,1168,1190);
        Pylon(S*4520,0,2970,2040,1570,40);
        // The low middle sill permits downward fire. Keep full cover at the sides.
        Pylon(S*3520,0,3007,40,460,34);
        for(double K:{-1.,1.}) Pylon(S*3520,K*412.5,3038,40,365,96);
        for(int I=0;I<4;++I) Pylon(S*5090,0,3065+150*I,832-118*I,1230-166*I,150);
        AddLamp(*this,{S*4120,0,670},FLinearColor(1,.78f,.59f),235,1160);
        AddLamp(*this,{S*5340,0,443},Team,144,903);
    }
    if(Skyline::CladArena(*this)){
        Ground->SetHiddenInGame(true);
        Ground->SetCastShadow(false);
    }
    HealthItemPos=FVector(0,DominationGame()?360:0,Crest);
    HazardZones.Add({FBox(FVector(-9500,-9500,-2500),FVector(9500,9500,-320)),TEXT("Void"),999,.2f,true,true});
    BuildHealthItem();
}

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
