#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"

// -----------------------------------------------------------------------------
// 6. Morpheus (UT99 DM-Morpheus — 3 staggered triangular low-grav skyscrapers)
//
// Ground-truth architecture (D:\MA\ModReference\02_UnrealShooter_UT99\maps\dm_morpheus):
//   - Three asymmetric, multi-tier skyscrapers arranged in a tight triangle at
//     3 distinct heights (Shortest Helipad < Mid Lobby/Billboard < Tallest Canopy).
//   - Global low gravity (CustomMapGravityScale = 0.35f; ~1/3 normal gravity) so
//     players leap effortlessly across every skyscraper gap.
//   - ZERO rooftop bounce pads. Exactly one lifeline recovery jump pad sits far
//     below on the broken abyss street deck (above ArenaMode's Z=-600 fall kill).
//   - Hollow walkable upper interiors with >= 230 cm headroom beneath every slab
//     (accounting for AddDeck's 36 cm deck + 32 cm sub-trim = 68 cm total depth).
//   - Yellow/black hazard striping, concrete corner piers, warm-white window-grid
//     curtain walls, vertical segmented white ladder-lights, [H] Helipad with 4
//     red corner beacons, curved skylit lobby with Tournament billboards, angled
//     canopy ramp, red penthouse + antenna spire, and orbital Earth horizon glow.
// -----------------------------------------------------------------------------
namespace
{
    void AddHazardEdge(AArenaState& S, const FVector& Start, const FVector& End, double Z, double Height = 16., double Thickness = 12.)
    {
        const FVector Delta(End.X - Start.X, End.Y - Start.Y, 0.);
        const double Len = Delta.Size();
        if (Len < 20.) return;
        const FRotator Rot = Delta.Rotation();
        const int32 Stripes = FMath::Max(4, FMath::RoundToInt(Len / 30.));
        const double Step = Len / Stripes;
        const FLinearColor HazardYellow(0.90f, 0.68f, 0.08f);
        const FLinearColor HazardBlack(0.055f, 0.060f, 0.070f);
        const FLinearColor TrimSteel(0.14f, 0.155f, 0.18f);
        const FVector Mid((Start.X + End.X) * 0.5, (Start.Y + End.Y) * 0.5, Z);
        // Subtle steel parapet trim rail framing the hazard band cleanly
        S.BatchStatic(Mid + FVector(0., 0., Height * 0.5 + 2.5), {Len + 4., Thickness + 4., 5.}, TrimSteel, 0.f, Rot);
        S.BatchStatic(Mid - FVector(0., 0., Height * 0.5 + 2.5), {Len + 4., Thickness + 4., 5.}, TrimSteel, 0.f, Rot);
        for (int32 I = 0; I < Stripes; ++I)
        {
            const double T = (I + 0.5) / Stripes;
            const FVector Pos = FMath::Lerp(FVector(Start.X, Start.Y, Z), FVector(End.X, End.Y, Z), T);
            const bool bYellow = (I % 2) == 0;
            S.BatchStatic(Pos, {Step + 0.5, Thickness, Height}, bYellow ? HazardYellow : HazardBlack, bYellow ? 0.30f : 0.f, Rot);
        }
    }

    // Exterior concrete ramp with structural steel side stringers, decorative
    // waist-height safety guardrails + stanchions, and seated end abutments.
    // All rails/stringers are BatchStatic (no collision) so jumps/pad arcs never snag.
    void AddFramedRamp(AArenaState& S, const FVector& Start, const FVector& End, float Width, const FLinearColor& DeckCol, const FLinearColor& SteelCol)
    {
        ArenaClassicHelpers::AddRamp(S, Start, End, Width, DeckCol, 0);
        const FVector Delta = End - Start;
        const double Len = Delta.Size();
        if (Len < 20.) return;
        const FRotator Rot = Delta.Rotation();
        const FVector Dir = Delta / Len;
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal2D();
        const FVector Mid = (Start + End) * 0.5;
        const double HalfW = Width * 0.5;
        const FLinearColor RailAccent(0.72f, 0.56f, 0.14f);
        // Steel side stringer girders beneath ramp edges
        for (double Side : {-1., 1.})
        {
            const FVector Off = Right * (Side * (HalfW + 8.));
            S.BatchStatic(Mid + Off - FVector(0., 0., 16.), {Len + 10., 16., 38.}, SteelCol, 0.f, Rot);
            // Continuous mid & top safety handrail bars
            S.BatchStatic(Mid + Off + FVector(0., 0., 46.), {Len, 8., 8.}, RailAccent, 0.15f, Rot);
            S.BatchStatic(Mid + Off + FVector(0., 0., 84.), {Len, 10., 10.}, SteelCol, 0.f, Rot);
            // Vertical stanchion posts spaced cleanly along the ramp
            const int32 Posts = FMath::Max(3, FMath::RoundToInt(Len / 180.) + 1);
            for (int32 P = 0; P < Posts; ++P)
            {
                const double T = double(P) / double(Posts - 1);
                const FVector Base = FMath::Lerp(Start, End, T) + Off;
                S.BatchStatic(Base + FVector(0., 0., 36.), {12., 12., 96.}, SteelCol);
            }
        }
        // Seated concrete/steel abutment block under upper ramp lip
        const FVector Upper = End.Z >= Start.Z ? End : Start;
        S.BatchStatic(Upper - FVector(0., 0., 56.), {Width + 18., Width + 18., 96.}, SteelCol);
    }

    void AddHazardRect(AArenaState& S, const FVector& Center, double SizeX, double SizeY, double TopZ)
    {
        const double HX = SizeX * 0.5 + 4.;
        const double HY = SizeY * 0.5 + 4.;
        const double Z = TopZ - 9.;
        AddHazardEdge(S, Center + FVector(-HX, -HY, 0), Center + FVector(HX, -HY, 0), Z);
        AddHazardEdge(S, Center + FVector(HX, -HY, 0), Center + FVector(HX, HY, 0), Z);
        AddHazardEdge(S, Center + FVector(HX, HY, 0), Center + FVector(-HX, HY, 0), Z);
        AddHazardEdge(S, Center + FVector(-HX, HY, 0), Center + FVector(-HX, -HY, 0), Z);
    }

    // Thick concrete corner piers, dark recessed curtain wall, glowing white
    // window-grid mullions, and vertical segmented white ladder-lights dropping
    // deep into the orbital abyss (purely decorative, no collision).
    void AddSkyscraperShaft(AArenaState& S, const FVector& Center, double SizeX, double SizeY, double TopZ, double Depth)
    {
        const FLinearColor PierCol(0.34f, 0.35f, 0.38f);
        const FLinearColor GlassCol(0.16f, 0.20f, 0.26f);
        const FLinearColor WarmWin(0.88f, 0.72f, 0.44f);
        const FLinearColor CoolWin(0.48f, 0.68f, 0.85f);
        const FLinearColor StripWhite(0.58f, 0.74f, 0.92f);
        const FLinearColor TrimSteel(0.19f, 0.21f, 0.25f);

        const double MidZ = TopZ - Depth * 0.5;
        const double HX = SizeX * 0.5;
        const double HY = SizeY * 0.5;

        // Lit architectural blue-steel curtain core (no crushed #000000)
        S.BatchStatic({Center.X, Center.Y, MidZ}, {SizeX - 56., SizeY - 56., Depth}, GlassCol);

        // Thick corner concrete piers
        for (double SX : {-1., 1.})
        {
            for (double SY : {-1., 1.})
            {
                const FVector PierAt(Center.X + SX * (HX - 44.), Center.Y + SY * (HY - 44.), MidZ);
                S.BatchStatic(PierAt, {96., 96., Depth}, PierCol, 0.f, FRotator::ZeroRotator, nullptr, 0);
            }
        }

        // Vertical steel mullion ribs along every facade for directional light relief
        for (double Side : {-1., 1.})
        {
            for (int32 M = -2; M <= 2; ++M)
            {
                S.BatchStatic({Center.X + Side * (HX - 22.), Center.Y + M * (SizeY * 0.18), MidZ}, {14., 18., Depth}, TrimSteel);
                S.BatchStatic({Center.X + M * (SizeX * 0.18), Center.Y + Side * (HY - 22.), MidZ}, {18., 14., Depth}, TrimSteel);
            }
        }

        // Illuminated multi-story framed office windows with mullions (no white stickers!)
        const int32 Floors = FMath::Max(4, FMath::RoundToInt(Depth / 220.));
        const double FloorStep = Depth / Floors;
        for (int32 F = 1; F < Floors; ++F)
        {
            const double FZ = TopZ - F * FloorStep;
            // Subtle floor slab band
            S.BatchStatic({Center.X, Center.Y, FZ}, {SizeX - 24., SizeY - 24., 22.}, TrimSteel);
            if ((F % 3) != 0)
            {
                for (double Side : {-1., 1.})
                {
                    for (int32 W = -2; W <= 2; ++W)
                    {
                        if (((F + W) & 1) == 0) continue;
                        const bool bWarm = ((F * 3 + W) % 3) != 0;
                        const FLinearColor WinCol = bWarm ? WarmWin : CoolWin;
                        const float WinEm = bWarm ? 1.25f : 1.05f;
                        const double WinW = SizeY * 0.10;
                        const double WinWX = SizeX * 0.10;
                        // X-facing framed window + center vertical/horizontal mullion cross
                        const double WX = Center.X + Side * (HX - 24.);
                        const double WY = Center.Y + W * (SizeY * 0.14);
                        S.BatchStatic({WX, WY, FZ + 76.}, {10., WinW + 12., 78.}, TrimSteel);
                        S.BatchStatic({WX + Side * 2., WY, FZ + 76.}, {6., WinW, 66.}, WinCol, WinEm);
                        S.BatchStatic({WX + Side * 4.5, WY, FZ + 76.}, {5., 5., 68.}, TrimSteel);
                        S.BatchStatic({WX + Side * 4.5, WY, FZ + 76.}, {5., WinW + 4., 5.}, TrimSteel);
                        // Y-facing framed window + center vertical/horizontal mullion cross
                        const double YX = Center.X + W * (SizeX * 0.14);
                        const double YY = Center.Y + Side * (HY - 24.);
                        S.BatchStatic({YX, YY, FZ + 76.}, {WinWX + 12., 10., 78.}, TrimSteel);
                        S.BatchStatic({YX, YY + Side * 2., FZ + 76.}, {WinWX, 6., 66.}, WinCol, WinEm);
                        S.BatchStatic({YX, YY + Side * 4.5, FZ + 76.}, {5., 5., 68.}, TrimSteel);
                        S.BatchStatic({YX, YY + Side * 4.5, FZ + 76.}, {WinWX + 4., 5., 5.}, TrimSteel);
                    }
                }
            }
            // Framed recessed architectural corner sconces (no flat blown #FFFFFF stickers)
            for (double Side : {-1., 1.})
            {
                for (double Corner : {-1., 1.})
                {
                    S.BatchStatic({Center.X + Side * (HX - 8.), Center.Y + Corner * (HY - 128.), FZ + 55.},
                        {10., 54., 42.}, TrimSteel);
                    S.BatchStatic({Center.X + Side * (HX - 6.), Center.Y + Corner * (HY - 128.), FZ + 55.},
                        {8., 44., 32.}, StripWhite, 1.10f);
                    S.BatchStatic({Center.X + Corner * (HX - 128.), Center.Y + Side * (HY - 8.), FZ + 55.},
                        {54., 10., 42.}, TrimSteel);
                    S.BatchStatic({Center.X + Corner * (HX - 128.), Center.Y + Side * (HY - 6.), FZ + 55.},
                        {44., 8., 32.}, StripWhite, 1.10f);
                }
            }
        }
    }

    // Minimalist octagonal deck (square core + 4 diagonal corner triangles/slabs)
    void AddChamferedDeck(AArenaState& S, const FVector& Center, double Width, double Chamfer, const FLinearColor& DeckCol, const FLinearColor& TrimCol)
    {
        // Central cross slabs form an octagon without overlapping top Z-fighting
        const double Core = Width - Chamfer * 2.;
        const double Thick = 36.;
        const double Z = Center.Z - Thick * 0.5;
        S.Surface({Center.X, Center.Y, Z}, {Width, Core, Thick}, DeckCol, 0, true);
        S.Surface({Center.X, Center.Y, Z}, {Core, Width, Thick}, DeckCol, 0, true);
        // 4 diagonal chamfer blocks bridging the octagon corners
        const double DiagLen = Chamfer * 1.4142;
        const double Off = Width * 0.5 - Chamfer * 0.5;
        for (double SX : {-1., 1.})
        {
            for (double SY : {-1., 1.})
            {
                auto* Corner = S.Surface({Center.X + SX * Off, Center.Y + SY * Off, Z - 0.1},
                    {DiagLen + 8., DiagLen, Thick - 0.2}, DeckCol, 0, true);
                if (Corner) Corner->SetWorldRotation(FRotator(0., SX * SY > 0. ? -45. : 45., 0.));
            }
        }
        // Dark structural sub-skirt beneath octagon
        S.BatchStatic(Center - FVector(0., 0., Thick + 16.), {Width - 64., Width - 64., 32.}, TrimCol);
    }
}

void AArenaState::BuildMorpheus()
{
    using namespace ArenaClassicHelpers;

    // Authentic UT99 DM-Morpheus low gravity (~1/3 Earth; ~-310 uu/s^2 feel)
    CustomMapGravityScale = 0.35f;

    // Concrete / industrial skyscraper palette (replaces old cyan/violet neon boxes)
    const FLinearColor ConcreteLight(0.36f, 0.37f, 0.39f);
    const FLinearColor ConcreteMid(0.30f, 0.31f, 0.33f);
    const FLinearColor ConcreteDark(0.22f, 0.23f, 0.25f);
    const FLinearColor SteelDark(0.13f, 0.145f, 0.17f);
    const FLinearColor MaroonSteel(0.28f, 0.085f, 0.075f);
    const FLinearColor RedSpire(0.58f, 0.075f, 0.065f);
    const FLinearColor CorrugatedTan(0.36f, 0.30f, 0.20f);
    const FLinearColor BeaconRed(1.f, 0.12f, 0.08f);
    const FLinearColor PaintedWhite(0.88f, 0.90f, 0.92f);
    const FLinearColor SkylightWhite(0.92f, 0.96f, 1.f);
    const FLinearColor BillboardBlue(0.16f, 0.56f, 0.98f);
    const FLinearColor MatchYellow(1.f, 0.80f, 0.14f);
    const FLinearColor EarthHorizon(0.08f, 0.20f, 0.46f);

    AddSpaceSky(*this);

    // Distant orbital Earth atmosphere horizon rim & pale moon (cosmetic only)
    BatchStatic({0., 0., -6400.}, {18000., 18000., 1200.}, EarthHorizon, 1.1f, FRotator::ZeroRotator, Sphere);
    BatchStatic({-5200., 6400., 2800.}, {1100., 1100., 1100.}, FLinearColor(0.76f, 0.74f, 0.68f), 1.4f, FRotator::ZeroRotator, Sphere);

    // Broad cool nebula facade fill lights so shaded exterior walls & under-deck beams read cleanly
    const FLinearColor NebulaFill(0.58f, 0.70f, 0.92f);
    AddLamp(*this, {-220., -1100., 320.}, NebulaFill, 95.f, 2600.f);
    AddLamp(*this, {420., -1180., 180.}, NebulaFill, 95.f, 2600.f);
    AddLamp(*this, {-140., 260., 560.}, NebulaFill, 95.f, 2600.f);
    AddLamp(*this, {-1180., -980., 360.}, NebulaFill, 140.f, 2400.f);
    AddLamp(*this, {-420., -360., 360.}, NebulaFill, 120.f, 2200.f);

    // -------------------------------------------------------------------------
    // Safe non-overlapping spawns across all 3 triangular skyscrapers
    // -------------------------------------------------------------------------
    Spawn = FVector(800, -640, 392); // Tower 1 [H] Helipad roof (300 + 92)
    for (const FVector& Start : {
        FVector(-880, -480, 312),    // Tower 2 Lobby interior (220 + 92)
        FVector(-980, -480, 632),    // Tower 2 Upper roof deck (540 + 92)
        FVector(40, 740, 512),       // Tower 3 Mid open alcove bay (420 + 92)
        FVector(-120, 880, 832),     // Tower 3 Upper canopy overlook (740 + 92)
        FVector(800, -900, 92)       // Tower 1 Lower open bay (0 + 92, clear of legs)
    }) AddOpponent(Start);

    // =========================================================================
    // TOWER 1 — HELIPAD TOWER (Shortest Peak: Bay Z=0, Helipad Z=300)
    // Center: (860, -700) — Northeast corner of the skyscraper triangle
    // =========================================================================
    {
        const FVector T1Base(860., -700., 0.);
        // Deep curtain-wall skyscraper shaft dropping into the abyss
        AddSkyscraperShaft(*this, T1Base, 1080., 1040., -36., 2200.);
        // Lower open walkable concrete bay floor (extended East for exterior ramp)
        AddDeck(*this, {960., -700., 0.}, {1240., 1040., 0.}, ConcreteMid, SteelDark, ConcreteDark, 0);
        AddHazardRect(*this, {960., -700., 0.}, 1240., 1040., 0.);
        // Back wall enclosing the North-East elevator/mechanical core
        Surface({1240., -980., 150.}, {240., 360., 300.}, MaroonSteel, 5, true);
        AddLamp(*this, {820., -720., 190.}, SkylightWhite, 34.f, 950.f);

        // Cantilevered chamfered [H] Helipad deck on 4 heavy steel legs
        // Headroom underneath: 300 - 68 = 232 cm (>= 200 cm)
        const FVector HeliPos(800., -640., 300.);
        AddChamferedDeck(*this, HeliPos, 860., 150., ConcreteLight, SteelDark);
        AddHazardRect(*this, HeliPos, 760., 760., 300.);
        // 4 heavy steel support legs seated cleanly on lower bay floor (Z=0..264)
        for (double SX : {-1., 1.})
        {
            for (double SY : {-1., 1.})
            {
                const FVector LegAt(HeliPos.X + SX * 270., HeliPos.Y + SY * 270., 132.);
                Surface(LegAt, {68., 68., 264.}, SteelDark, 1, true);
            }
        }
        // Painted [H] marking & outer ring on the Helipad concrete deck
        const double HZ = 301.5;
        BatchStatic(HeliPos + FVector(-115., 0., 1.5), {38., 270., 2.5}, PaintedWhite, 0.35f);
        BatchStatic(HeliPos + FVector(115., 0., 1.5), {38., 270., 2.5}, PaintedWhite, 0.35f);
        BatchStatic(HeliPos + FVector(0., 0., 1.5), {230., 38., 2.5}, PaintedWhite, 0.35f);
        // Segmented outer circle ring around [H]
        for (int32 I = 0; I < 16; ++I)
        {
            const double Ang = I * (360. / 16.);
            const double Rad = FMath::DegreesToRadians(Ang);
            BatchStatic({HeliPos.X + FMath::Cos(Rad) * 285., HeliPos.Y + FMath::Sin(Rad) * 285., HZ},
                {30., 106., 2.5}, PaintedWhite, 0.35f, FRotator(0., Ang, 0.));
        }
        // 4 glowing red corner strobe beacons (signature UT99 silhouette)
        for (double SX : {-1., 1.})
        {
            for (double SY : {-1., 1.})
            {
                const FVector BeaconAt(HeliPos.X + SX * 345., HeliPos.Y + SY * 345., 318.);
                BatchStatic(BeaconAt, {36., 36., 36.}, BeaconRed, 9.5f, FRotator::ZeroRotator, Sphere);
                AddLamp(*this, BeaconAt + FVector(0., 0., 22.), BeaconRed, 42.f, 520.f);
            }
        }
        // Twin Sniper-ammo pedestal props flanking [H] center (visual parity)
        for (double SY : {-1., 1.})
            BatchStatic(HeliPos + FVector(0., SY * 195., 26.), {32., 48., 52.}, SteelDark, 0.f);

        // Exterior framed concrete ramp climbing East side (Z=0 -> Z=300, girders + rails + abutment)
        AddFramedRamp(*this, {1460., -1120., 0.}, {1460., -360., 300.}, 190., ConcreteMid, SteelDark);
        // Landing bridge linking top of ramp smoothly onto Helipad East edge
        AddDeck(*this, {1340., -280., 300.}, {320., 220., 0.}, ConcreteLight, SteelDark, ConcreteDark, 0);
        AddHazardEdge(*this, {1500., -390., 0.}, {1500., -170., 0.}, 291.);
    }

    // =========================================================================
    // TOWER 2 — LOBBY / BILLBOARD TOWER (Mid Height: Lobby Z=220, Roof Z=540)
    // Center: (-880, -480) — South-West corner of the skyscraper triangle
    // =========================================================================
    {
        const FVector T2Base(-880., -480., 220.);
        AddSkyscraperShaft(*this, T2Base, 1140., 1180., 184., 2400.);
        // Wide lower lobby floor (extended South for exterior ramp)
        AddDeck(*this, {-880., -550., 220.}, {1160., 1240., 0.}, ConcreteMid, SteelDark, ConcreteDark, 0);
        AddHazardRect(*this, {-880., -550., 220.}, 1160., 1240., 220.);

        // Upper cantilevered wrap-around roof deck above the back/west lobby
        // Headroom inside lobby: 540 - 68 - 220 = 252 cm (>= 200 cm)
        const FVector T2Roof(-980., -480., 540.);
        AddDeck(*this, T2Roof, {920., 940., 0.}, ConcreteLight, SteelDark, ConcreteDark, 0);
        AddHazardRect(*this, T2Roof, 920., 940., 540.);

        // Hollow curved/angled interior lobby walls leaving wide open front balconies
        // facing BOTH Tower 1 (+X) and Tower 3 (+Y)
        Surface({-1410., -480., 380.}, {48., 880., 320.}, ConcreteMid, 0, true); // West back wall
        // Curved/angled interior rotunda alcove along West-North corner
        auto* CurveA = Surface({-1280., -110., 380.}, {320., 44., 320.}, ConcreteLight, 0, true);
        if (CurveA) CurveA->SetWorldRotation(FRotator(0., 32., 0.));
        auto* CurveB = Surface({-1280., -850., 380.}, {320., 44., 320.}, ConcreteLight, 0, true);
        if (CurveB) CurveB->SetWorldRotation(FRotator(0., -32., 0.));
        // Interior hazard baseboard inside lobby
        AddHazardEdge(*this, {-1382., -820., 0.}, {-1382., -140., 0.}, 240., 36., 6.);
        // Front balcony structural columns (open sightlines across triangle!)
        for (double SY : {-1., 1.})
            Surface({-560., -480. + SY * 420., 380.}, {64., 64., 320.}, SteelDark, 1, true);
        // Interior oil drum cover props (classic UT99 Morpheus lobby cover)
        for (const FVector& DrumPos : {FVector(-760., -240., 262.), FVector(-820., -700., 262.)})
            Surface(DrumPos, {58., 58., 84.}, MaroonSteel, 5, true);

        // Recessed glowing overhead skylight strips inside the curved lobby ceiling
        for (int32 I = -2; I <= 2; ++I)
            BatchStatic({-1060. + I * 95., -480., 471.}, {64., 260., 6.}, SkylightWhite, 6.2f);
        AddLamp(*this, {-980., -480., 440.}, SkylightWhite, 55.f, 1100.f);

        // Signature UT99 Tournament Billboards inside lobby ("YOU GOT THE GUTS?", "THE MATCH")
        // Main backlit blue billboard panel on West interior wall
        BatchStatic({-1378., -480., 382.}, {10., 320., 164.}, SteelDark);
        BatchStatic({-1372., -480., 382.}, {4., 296., 140.}, BillboardBlue, 4.8f);
        // Yellow "THE MATCH" neon ticker strip along upper lintel beam
        BatchStatic({-520., -480., 505.}, {16., 520., 28.}, MatchYellow, 5.2f);
        AddLamp(*this, {-1280., -480., 385.}, BillboardBlue, 38.f, 700.f);
        // Secondary "CHALLENGE XAN" poster panel on angled corner wall
        BatchStatic({-1255., -140., 365.}, {160., 6., 128.}, FLinearColor(0.28f, 0.72f, 0.34f), 3.6f, FRotator(0., 32., 0.));

        // Exterior framed concrete ramp climbing South edge up to Tower 2 upper roof
        AddFramedRamp(*this, {-1340., -1060., 220.}, {-580., -1060., 540.}, 190., ConcreteMid, SteelDark);
        AddDeck(*this, {-580., -920., 540.}, {240., 260., 0.}, ConcreteLight, SteelDark, ConcreteDark, 0);

        // Rooftop cover box & utility vent on Tower 2 upper deck
        Surface({-1180., -240., 610.}, {180., 120., 140.}, CorrugatedTan, 5, true);
        AddLamp(*this, {-960., -480., 840.}, SkylightWhite, 42.f, 1200.f);
    }

    // =========================================================================
    // TOWER 3 — TALLEST STEPPED CANOPY TOWER (Mid Z=420, Upper Z=740, Canopy Z=1040)
    // Center: (40, 920) — North apex dominating downward sightlines over T1 & T2
    // =========================================================================
    {
        const FVector T3Base(40., 920., 420.);
        AddSkyscraperShaft(*this, T3Base, 1260., 1060., 384., 2600.);
        // Mid-level walkable deck (widened West for angled concrete ramp)
        AddDeck(*this, {-10., 920., 420.}, {1360., 1060., 0.}, ConcreteMid, SteelDark, ConcreteDark, 0);
        AddHazardRect(*this, {-10., 920., 420.}, 1360., 1060., 420.);

        // Corrugated tan/ochre side housing block (iconic v1_goty_05m27s_024.jpg silhouette)
        Surface({520., 800., 555.}, {210., 340., 270.}, CorrugatedTan, 5, true);

        // Upper stepped roof deck offset North so South mid-alcove opens toward gap
        // Headroom inside mid bay: 740 - 68 - 420 = 252 cm (>= 200 cm)
        const FVector T3Upper(40., 1020., 740.);
        AddDeck(*this, T3Upper, {960., 820., 0.}, ConcreteLight, SteelDark, ConcreteDark, 0);
        AddHazardRect(*this, T3Upper, 960., 820., 740.);

        // Open-walled mid-level alcove framing (supports upper deck, open south view!)
        Surface({40., 1390., 580.}, {880., 48., 320.}, ConcreteMid, 0, true); // North rear wall
        Surface({480., 1020., 580.}, {48., 740., 320.}, ConcreteMid, 0, true); // East wall
        for (double SX : {-1., 1.})
            Surface({40. + SX * 420., 660., 580.}, {64., 64., 320.}, SteelDark, 1, true);
        AddHazardEdge(*this, {-410., 615., 0.}, {490., 615., 0.}, 438., 28., 6.);
        AddLamp(*this, {40., 960., 640.}, SkylightWhite, 48.f, 1050.f);

        // Iconic framed angled concrete ramp climbing West side up to upper penthouse deck
        AddFramedRamp(*this, {-560., 460., 420.}, {-560., 1180., 740.}, 200., ConcreteMid, SteelDark);
        AddDeck(*this, {-490., 1240., 740.}, {260., 240., 0.}, ConcreteLight, SteelDark, ConcreteDark, 0);

        // Overhanging steel-columned canopy deck (Z = 1040; headroom 232 cm >= 200 cm)
        const FVector CanopyPos(80., 1080., 1040.);
        AddDeck(*this, CanopyPos, {780., 620., 0.}, ConcreteLight, SteelDark, ConcreteDark, 0);
        AddHazardRect(*this, CanopyPos, 780., 620., 1040.);
        for (double SX : {-1., 1.})
        {
            for (double SY : {-1., 1.})
            {
                const FVector ColAt(CanopyPos.X + SX * 320., CanopyPos.Y + SY * 250., 890.);
                Surface(ColAt, {54., 54., 300.}, MaroonSteel, 1, true);
            }
        }
        // Signature red boxy mechanical penthouse + vertical red antenna spire
        BatchStatic(CanopyPos + FVector(90., 50., 130.), {210., 190., 260.}, RedSpire, 0.f, FRotator::ZeroRotator, nullptr, 5);
        BatchStatic(CanopyPos + FVector(-95., 75., 95.), {130., 120., 190.}, MaroonSteel, 0.f, FRotator::ZeroRotator, nullptr, 5);
        BatchStatic(CanopyPos + FVector(90., 50., 540.), {28., 28., 640.}, RedSpire, 0.4f);
        BatchStatic(CanopyPos + FVector(90., 50., 875.), {34., 34., 34.}, BeaconRed, 11.f, FRotator::ZeroRotator, Sphere);
        AddLamp(*this, CanopyPos + FVector(90., 50., 890.), BeaconRed, 48.f, 900.f);
        AddLamp(*this, CanopyPos + FVector(0., 0., -90.), SkylightWhite, 42.f, 950.f);
    }

    // =========================================================================
    // LOWER ABYSS / BROKEN STREET — SINGLE LIFELINE RECOVERY PAD
    // Placed at Z = -480 (safely above ArenaMode.cpp:996 auto-fall kill Z = -600!)
    // Parabolic rescue arc clears Tower 1's Helipad rim cleanly from empty void.
    // =========================================================================
    {
        const FVector StreetPos(-120., 80., -480.);
        AddDeck(*this, StreetPos, {540., 460., 0.}, ConcreteDark, SteelDark, BeaconRed, 0);
        AddHazardRect(*this, StreetPos, 540., 460., -480.);
        // Broken girder stubs extending out into the void
        BatchStatic(StreetPos + FVector(-340., 90., -24.), {240., 44., 24.}, SteelDark, 0.f, FRotator(0., -14., -8.));
        BatchStatic(StreetPos + FVector(310., -110., -36.), {260., 44., 24.}, SteelDark, 0.f, FRotator(0., 18., -12.));
        // Map's ONLY jump pad: red lifeline returning fallen players up to Tower 1 [H] Helipad
        AddPad(*this, StreetPos, {760., -620., 300.}, 1.95f, BeaconRed);
    }

    // High-vantage pickup reward under Tower 3's steel canopy overlook
    HealthItemPos = FVector(40., 960., 740.);
    // Kill void sits safely below the -480 lifeline street deck
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -560)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
