#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"
#include "Components/SkyLightComponent.h"

// -----------------------------------------------------------------------------
// 2. CampingGrounds (Q3DM6 — gothic cathedral 3-tier duel/TDM classic) [#363]
//
// Reference: C:\MA-Work\ModReference\01_BaseArena_Quake3\maps\q3dm6_camping_grounds\
//   - Sunken octagonal Quad Damage pit (Z=-140) w/ glowing inlaid pentagram
//   - Recessed semicircular vertical jump-pad shaft launching up to South
//     curved Red Armor balcony; opposite North Mega Health upper balcony
//   - Authentic 500 cm Bridge-to-Railgun pillar strafe-jump gap (480–540 cm)
//   - Arched gothic stone atrium pillars w/ warm sconces & purple tech trim
//   - Dual lower-to-upper corner shortcut teleporters
// -----------------------------------------------------------------------------
namespace
{
    void AddThinDeck(AArenaState& S, const FVector& Center, const FVector& Size,
        const FLinearColor& DeckCol, const FLinearColor& TrimCol, const FLinearColor& Accent, int32 SurfKind = 1)
    {
        const double Thick = 24.;
        S.Surface(Center - FVector(0, 0, Thick * 0.5), {Size.X, Size.Y, Thick}, DeckCol, SurfKind, true);
        for (double Side : {-1., 1.})
        {
            S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 4.), 0, -10.), {8., Size.Y + 12., 22.}, TrimCol);
            S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 8.), 0, -2.), {3., Size.Y, 4.}, Accent, 3.0f);
            S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 4.), -10.), {Size.X + 12., 8., 22.}, TrimCol);
            S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 8.), -2.), {Size.X, 3., 4.}, Accent, 3.0f);
        }
    }

    // Glowing floor pentagram inlay inside sunken octagonal Quad pit (v03_02m24s_007.jpg)
    void AddPentagramInlay(AArenaState& S, const FVector& Center, double Radius,
        const FLinearColor& RingCol, const FLinearColor& StarCol)
    {
        const double Z = Center.Z + 1.5;
        // Outer segmented circle ring (16 segments)
        for (int32 I = 0; I < 16; ++I)
        {
            const double Deg = I * (360. / 16.);
            const double Rad = FMath::DegreesToRadians(Deg);
            const double Chord = 2. * Radius * FMath::Sin(PI / 16.) + 6.;
            S.BatchStatic({Center.X + FMath::Cos(Rad) * Radius, Center.Y + FMath::Sin(Rad) * Radius, Z},
                {16., Chord, 3.}, RingCol, 5.2f, FRotator(0., Deg, 0.));
        }
        // 5-pointed star chords connecting vertex I -> (I+2) % 5
        const double InnerR = Radius - 8.;
        for (int32 I = 0; I < 5; ++I)
        {
            const double A0 = FMath::DegreesToRadians(I * 72. + 90.);
            const double A1 = FMath::DegreesToRadians(((I + 2) % 5) * 72. + 90.);
            const FVector P0(Center.X + FMath::Cos(A0) * InnerR, Center.Y + FMath::Sin(A0) * InnerR, Z + 0.5);
            const FVector P1(Center.X + FMath::Cos(A1) * InnerR, Center.Y + FMath::Sin(A1) * InnerR, Z + 0.5);
            const FVector D = P1 - P0;
            S.BatchStatic((P0 + P1) * 0.5, {D.Size(), 12., 3.}, StarCol, 6.2f, D.Rotation());
        }
    }

    // Semicircular recessed steel jump-pad shaft wrapping the vertical pad mouth (v03_02m10s_006.jpg)
    // Purely visual curved shell outside pad sweep radius so launches never snag at any gravity.
    void AddRecessedShaft(AArenaState& S, const FVector& PadCenter, double Height, bool bOpenNorth,
        const FLinearColor& SteelCol, const FLinearColor& PurpleTrim, const FLinearColor& WarmGlow)
    {
        for (int32 I = 0; I < 7; ++I)
        {
            const double Deg = (I - 3) * 26. + (bOpenNorth ? -90. : 90.);
            const double Rad = FMath::DegreesToRadians(Deg);
            const double R = 248.;
            const FVector SegPos(PadCenter.X + FMath::Cos(Rad) * R, PadCenter.Y + FMath::Sin(Rad) * R, PadCenter.Z + Height * 0.5);
            S.BatchStatic(SegPos, {28., 106., Height}, SteelCol, 0.f, FRotator(0., Deg, 0.), nullptr, 1);
            S.BatchStatic(SegPos - FVector(FMath::Cos(Rad) * 16., FMath::Sin(Rad) * 16., 0.),
                {6., 10., Height - 40.}, PurpleTrim, 0.6f, FRotator(0., Deg, 0.));
        }
        // Crown rim trim encircling upper balcony mouth
        const double BackY = bOpenNorth ? -258. : 258.;
        S.BatchStatic(PadCenter + FVector(0., BackY, Height - 4.), {340., 28., 22.}, PurpleTrim, 0.5f);
        S.BatchStatic(PadCenter + FVector(0., BackY * 0.92, Height + 122.), {54., 22., 54.}, WarmGlow, 6.5f, FRotator(45., 0., 0.));
    }

    // Gothic overhead stone arch connecting two atrium pillars
    void AddStoneArch(AArenaState& S, const FVector& A, const FVector& B, double BaseZ, double Rise,
        const FLinearColor& StoneCol, const FLinearColor& CrimsonCol)
    {
        const FVector D = B - A;
        const double Span = D.Size2D();
        const FRotator YawRot = D.Rotation();
        for (int32 I = 0; I < 5; ++I)
        {
            const double T = (I + 0.5) / 5.;
            const double ArchZ = BaseZ + FMath::Sin(T * PI) * Rise;
            const double SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(FMath::Cos(T * PI) * Rise * PI, Span));
            FVector Pos = FMath::Lerp(A, B, T);
            Pos.Z = ArchZ;
            S.BatchStatic(Pos, {Span / 5. + 26., 96., 68.}, StoneCol, 0.f, FRotator(SlopeDeg, YawRot.Yaw, 0.), nullptr, 0);
        }
        const FVector Mid = (A + B) * 0.5;
        S.BatchStatic({Mid.X, Mid.Y, BaseZ + Rise - 12.}, {72., 106., 22.}, CrimsonCol, 2.4f, FRotator(0., YawRot.Yaw, 0.));
    }
}

void AArenaState::BuildCampingGrounds()
{
    using namespace ArenaClassicHelpers;

    Spawn = FVector(-1180, -960, 92);
    for (const FVector& Start : {
        FVector(1180, 960, 92), FVector(-1180, 680, 92),
        FVector(1180, -680, 92), FVector(0, -1140, 552)
    }) AddOpponent(Start);

    const FLinearColor Stone(.46f, .47f, .46f), Steel(.26f, .29f, .34f), Dark(.14f, .16f, .19f);
    const FLinearColor Torch(1.f, .62f, .24f), Cyan(.14f, .86f, 1.f);
    const FLinearColor Crimson(.96f, .24f, .16f), TechPurple(0.28f, 0.30f, 0.33f);

    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetLightColor(FLinearColor(.52f, .50f, .58f));
        Sky->SetIntensity(1.5f);
        Sky->SetRealTimeCapture(false);
        Sky->RegisterComponent();
    }

    // -------------------------------------------------------------------------
    // 1. Outer Gothic Cathedral Enclosure (3200 x 2800 x 1060 cm)
    // -------------------------------------------------------------------------
    Surface({0, 0, 1084}, {3248, 2848, 48}, Dark, 1, true);
    for (double S : {-1., 1.})
    {
        Surface({S * 1600., 0., 530.}, {48, 2848, 1060}, Stone, 0, true);
        Surface({0., S * 1400., 530.}, {3248, 48, 1060}, Stone, 0, true);
        // Vaulted stone ceiling ribs framing the cathedral roof
        for (double YRib : {-760., 0., 760.})
            BatchStatic({0., YRib, 1044.}, {3160., 72., 48.}, Dark, 0.f, FRotator::ZeroRotator, nullptr, 0);
        // Warm Gothic amber iron molding strips along upper perimeter walls (no pink neon)
        BatchStatic({S * 1570., 0., 492.}, {10., 2680., 16.}, Torch * 0.55f, 0.9f);
    }

    // -------------------------------------------------------------------------
    // 2. Sunken Octagonal Quad Damage Pit (Z = -140) w/ Glowing Pentagram
    // -------------------------------------------------------------------------
    // Lower perimeter floor slabs surrounding central pit opening (X: -520..520, Y: -520..520)
    Surface({-1060, 0, -24}, {1080, 2800, 48}, Stone, 0, true);  // West floor
    Surface({1060, 0, -24}, {1080, 2800, 48}, Stone, 0, true);   // East floor
    Surface({0, -960, -24}, {1040, 880, 48}, Stone, 0, true);    // South floor
    Surface({0, 960, -24}, {1040, 880, 48}, Stone, 0, true);     // North floor
    // 4 diagonal corner wedges turning the pit opening into a crisp sunken octagon
    for (double SX : {-1., 1.})
    {
        for (double SY : {-1., 1.})
        {
            auto* Wedge = Surface({SX * 500., SY * 500., -24.}, {440, 260, 48}, Stone, 0, true);
            if (Wedge) Wedge->SetWorldRotation(FRotator(0., SX * SY > 0. ? -45. : 45., 0.));
            // Diagonal retaining wall descending from lip (Z=0) to pit floor (Z=-140)
            auto* PitW = Surface({SX * 392., SY * 392., -70.}, {420, 32, 140}, Stone, 0, true);
            if (PitW) PitW->SetWorldRotation(FRotator(0., SX * SY > 0. ? -45. : 45., 0.));
        }
        // North & South cardinal pit retaining walls
        Surface({0., SX * 536., -70.}, {560, 32, 140}, Stone, 0, true);
        // East & West cheek retaining walls flanking the pit escape ramps (Y: +-170)
        for (double SY : {-1., 1.})
            Surface({SX * 536., SY * 170., -70.}, {32, 170, 140}, Stone, 0, true);
        // Crimson-lit glowing pit lip edge trim
        BatchStatic({0., SX * 524., 4.}, {560., 12., 6.}, Crimson, 3.0f);
    }
    // Sunken pit floor (Z = -140) & iconic glowing pentagram Quad inlay (clear inside octagon)
    Surface({0, 0, -164}, {1240, 1240, 48}, Stone, 0, true);
    AddPentagramInlay(*this, {0, 0, -140}, 185., Torch, Crimson);
    AddLamp(*this, {0, 0, 20}, Crimson, 48.f, 920.f);
    // Wide East & West stone pit escape ramps (25.0° climb, Z=-140 -> Z=0)
    AddRamp(*this, {-250, 0, -140}, {-540, 0, 0}, 170, Stone, 0);
    AddRamp(*this, {250, 0, -140}, {540, 0, 0}, 170, Stone, 0);

    // -------------------------------------------------------------------------
    // 3. Mid-Tier Catwalks, Crossing Bridge & Authentic 500 cm B2R Gap (Z = 240)
    // -------------------------------------------------------------------------
    AddThinDeck(*this, {-1240, 0, 240}, {680, 2480, 0}, Steel, Dark, Torch, 1);  // West mid catwalk
    AddThinDeck(*this, {1260, 0, 240}, {640, 2480, 0}, Steel, Dark, Cyan, 1);    // East mid catwalk
    // Central crossing bridge (X: -900..+100, Y: -140..+140, Z = 240)
    AddThinDeck(*this, {-400, 0, 240}, {1000, 280, 0}, Stone, Dark, Torch, 0);
    // Flanking slim bridge piers framing open archway above West pit ramp
    for (double SY : {-1., 1.})
        Surface({-560, SY * 124., 120}, {48, 48, 240}, Stone, 0, true);
    // Railgun pillar island (X: +600..+880, Y: -140..+140)
    // Exact Bridge-to-Railgun strafe-jump gap = 600 - 100 = 500 cm (480–540 cm target!)
    AddThinDeck(*this, {740, 0, 240}, {280, 280, 0}, Steel, Dark, Cyan, 1);
    Surface({740, 0, 120}, {156, 156, 240}, Stone, 0, true);
    AddLamp(*this, {740, 0, 360}, Cyan, 38.f, 540.f);

    // -------------------------------------------------------------------------
    // 4. Upper Red Armor Balcony (South, wraps shaft) & Mega Health Balcony (North)
    // -------------------------------------------------------------------------
    // South Red Armor balcony (Z = 460) split cleanly around recessed shaft mouth (X: -190..190, Y: -960..-580)
    AddThinDeck(*this, {-675, -1060, 460}, {970, 480, 0}, Steel, Dark, Crimson, 1); // West wing (X: -1160..-190)
    AddThinDeck(*this, {675, -1060, 460}, {970, 480, 0}, Steel, Dark, Crimson, 1);  // East wing (X: 190..1160)
    AddThinDeck(*this, {0, -1140, 460}, {380, 320, 0}, Steel, Dark, Crimson, 1);    // Rear curved wrap deck
    AddLamp(*this, {0, -1140, 650}, Crimson, 52.f, 960.f);

    // North Mega Health upper balcony (Z = 460), symmetrically notched around North jump-pad arc
    AddThinDeck(*this, {-675, 1060, 460}, {970, 480, 0}, Steel, Dark, Torch, 1);
    AddThinDeck(*this, {675, 1060, 460}, {970, 480, 0}, Steel, Dark, Torch, 1);
    AddThinDeck(*this, {0, 1140, 460}, {380, 320, 0}, Steel, Dark, Torch, 1);
    AddLamp(*this, {0, 1060, 650}, Torch, 50.f, 960.f);

    // Walkable ramps: Ground -> Mid (Z=0->240, 28.6°), Mid -> Upper (Z=240->460, 27.6°)
    AddRamp(*this, {-760, -620, 0}, {-760, -1060, 240}, 200, Stone, 0);
    AddThinDeck(*this, {-830, -1140, 240}, {160, 200, 0}, Stone, Dark, Torch, 0);
    AddRamp(*this, {760, 620, 0}, {760, 1060, 240}, 200, Stone, 0);
    AddThinDeck(*this, {830, 1140, 240}, {220, 200, 0}, Stone, Dark, Cyan, 0);
    AddRamp(*this, {-1060, -440, 240}, {-1060, -860, 460}, 210, Steel, 1);
    AddRamp(*this, {1060, 440, 240}, {1060, 860, 460}, 210, Steel, 1);

    // -------------------------------------------------------------------------
    // 5. Arched Gothic Stone Atrium Pillars + Golden Skull Sconces
    // -------------------------------------------------------------------------
    for (double SX : {-1., 1.})
    {
        for (double SY : {-1., 1.})
        {
            const FVector P(SX * 580., SY * 580., 530.);
            Surface(P, {124, 124, 1060}, Stone, 0, true);
            // Stepped gothic stone pedestal base & carved capital
            BatchStatic({P.X, P.Y, 36.}, {172, 172, 72}, Stone, 0.f, FRotator::ZeroRotator, nullptr, 0);
            BatchStatic({P.X, P.Y, 720.}, {176, 176, 68}, Stone, 0.f, FRotator::ZeroRotator, nullptr, 0);
            BatchStatic({P.X, P.Y, 260.}, {136, 136, 10}, Torch * 0.55f, 0.9f);
            BatchStatic({P.X, P.Y, 480.}, {136, 136, 10}, Torch * 0.7f, 1.1f);
            AddLamp(*this, {SX * 510., SY * 510., 360.}, Torch, 36.f, 640.f);
        }
        // Overhead gothic stone arches tying North-South pillar pairs (clear high above Shot 02!)
        AddStoneArch(*this, {SX * 580., -580., 0.}, {SX * 580., 580., 0.}, 760., 180., Stone, Crimson);
        // Gothic stone support piers grounding mid/upper walkways (NoCollision, SkylineArt)
        for (double YCol : {-600., 600.})
        {
            auto* Pier = Panel({SX * 920., YCol, 220.}, {48., 48., 440.}, Stone, 0.f, false);
            if (Pier) { Pier->ComponentTags.Add(TEXT("SkylineArt")); Pier->ComponentTags.Add(TEXT("W2Placeholder")); Pier->SetCastShadow(true); }
        }
    }

    // -------------------------------------------------------------------------
    // 6. Recessed Semicircular Jump-Pad Shaft & Launch Pads
    // -------------------------------------------------------------------------
    AddRecessedShaft(*this, {0, -680, 0}, 460., true, Steel, TechPurple, Torch);
    AddPad(*this, {0, -680, 0}, {0, -1080, 460}, 1.22f, Crimson);
    AddPad(*this, {0, 680, 0}, {0, 1080, 460}, 1.22f, Torch);

    // Dual lower-to-upper corner shortcut teleporters (classic ModArena Q3DM6 remix portals)
    AddTeleporter(*this, {-1280, 1080, 0}, {640, -1060, 460}, 180.f, Cyan);
    AddTeleporter(*this, {1280, -1080, 0}, {-640, 1060, 460}, 0.f, Torch);

    AddLamp(*this, {0, 0, 820}, FLinearColor(1.f, .92f, .82f), 118.f, 2800.f);
    AddLamp(*this, {-1240, 0, 560}, Torch, 62.f, 1500.f);
    AddLamp(*this, {1260, 0, 560}, Cyan, 62.f, 1500.f);

    HealthItemPos = FVector(0, 0, -140);
    BuildHealthItem();
}
