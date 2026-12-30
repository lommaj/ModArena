#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"

// -----------------------------------------------------------------------------
// 3. SpaceCTF (Q3CTF4 — Horseshoe U-Bases, Grating Crow's Nest, T-Wing Mid,
//    Floating Vertical Void Boost Rings, Central Octagon Island — NO Quad!)
//
// Ground-truth architecture (C:\MA-Work\ModReference\01_BaseArena_Quake3\maps\q3ctf4_space_ctf):
//   - Strictly symmetrical Red (-X) and Blue (+X) floating islands suspended
//     above a massive glowing orange-amber Mars-like planet.
//   - ZERO solid North/South flank bridges! Flanks cross open space via
//     floating vertical glowing Red/Blue concentric target-ring boost gates.
//   - Curved/segmented U-shaped (horseshoe) base flanking the recessed flag
//     stand, topped directly overhead by an open perforated steel-grating
//     sniper crow's nest reached via dual rear spine ramps.
//   - Forward T-wing mid-deck with dual golden wing jump pads launching out to
//     the floating flank rings, and a central nose pad launching to mid octagon.
//   - Central isolated floating octagon island: YA/RL/50HP style layout with
//     L-shaped cover wall and NO Quad Damage!
// -----------------------------------------------------------------------------
namespace
{
    void AddOctagonIsland(AArenaState& S, const FVector& Center, double Size, double Chamfer, const FLinearColor& DeckCol, const FLinearColor& TrimCol, const FLinearColor& Accent)
    {
        const double Core = Size - Chamfer * 2.;
        const double Thick = 36.;
        const double Z = Center.Z - Thick * 0.5;
        S.Surface({Center.X, Center.Y, Z}, {Size, Core, Thick}, DeckCol, 0, true);
        S.Surface({Center.X, Center.Y, Z}, {Core, Size, Thick}, DeckCol, 0, true);
        const double Diag = Chamfer * 1.4142;
        const double Off = Size * 0.5 - Chamfer * 0.5;
        for (double SX : {-1., 1.})
        {
            for (double SY : {-1., 1.})
            {
                auto* Corner = S.Surface({Center.X + SX * Off, Center.Y + SY * Off, Z - 0.1},
                    {Diag + 8., Diag, Thick - 0.2}, DeckCol, 0, true);
                if (Corner) Corner->SetWorldRotation(FRotator(0., SX * SY > 0. ? -45. : 45., 0.));
            }
        }
        // Subtle underside rim + glowing accent pips
        S.BatchStatic(Center - FVector(0., 0., Thick + 16.), {Size - 68., Size - 68., 32.}, TrimCol);
        for (double Side : {-1., 1.})
        {
            S.BatchStatic(Center + FVector(Side * (Size * 0.5 + 4.), 0., -4.), {8., Core, 10.}, Accent, 4.2f);
            S.BatchStatic(Center + FVector(0., Side * (Size * 0.5 + 4.), -4.), {Core, 8., 10.}, Accent, 4.2f);
        }
    }

    // Floating vertical concentric glowing target-ring boost gate suspended in
    // open space (visual rings in YZ plane facing along X with zero collision,
    // plus a compact solid cradle deck at Target.Z so players land safely
    // during PadDelay = 0.2s before being launched straight across the void).
    void AddVoidBoostRing(AArenaState& S, const FVector& Pos, const FVector& Target, float FlightSec, const FLinearColor& RingCol, const FLinearColor& TrimCol)
    {
        const FLinearColor DeckCol(0.085f, 0.095f, 0.118f);
        // Compact landing cradle (260x260) sitting flush below the vertical ring aperture
        ArenaClassicHelpers::AddDeck(S, Pos, {260., 260., 0.}, DeckCol, TrimCol, RingCol, 0);

        // Two concentric glowing vertical target rings (purely decorative, no collision)
        const FVector RingCenter = Pos + FVector(0., 0., 175.);
        const double OuterR = 165.;
        const double InnerR = 98.;
        for (int32 I = 0; I < 16; ++I)
        {
            const double Ang = I * (360. / 16.);
            const double Rad = FMath::DegreesToRadians(Ang);
            const FVector OffOuter(0., FMath::Cos(Rad) * OuterR, FMath::Sin(Rad) * OuterR);
            const FVector OffInner(0., FMath::Cos(Rad) * InnerR, FMath::Sin(Rad) * InnerR);
            const FRotator PitchRot(Ang, 0., 0.);
            S.BatchStatic(RingCenter + OffOuter, {20., 16., 70.}, RingCol, 6.8f, PitchRot);
            S.BatchStatic(RingCenter + OffInner, {16., 12., 44.}, RingCol, 9.2f, PitchRot);
        }
        // Subtle dark outer mounting ring frame
        for (int32 I = 0; I < 8; ++I)
        {
            const double Ang = I * (360. / 8.);
            const double Rad = FMath::DegreesToRadians(Ang);
            const FVector OffFrame(0., FMath::Cos(Rad) * (OuterR + 18.), FMath::Sin(Rad) * (OuterR + 18.));
            S.BatchStatic(RingCenter + OffFrame, {28., 20., 145.}, TrimCol, 0.f, FRotator(Ang, 0., 0.));
        }
        // Functional launch pad seated cleanly on top of the cradle deck
        ArenaClassicHelpers::AddPad(S, Pos, Target, FlightSec, RingCol);
        ArenaClassicHelpers::AddLamp(S, RingCenter, RingCol, 52.f, 750.f);
    }

    // Elevated perforated steel-grating sniper crow's nest directly over flag stand.
    // 22 cm solid grating bars spaced 38 cm apart (16 cm open slits) let players walk
    // smoothly with a 34 cm capsule while visually seeing & shooting through the deck.
    void AddSteelGrateCrowsNest(AArenaState& S, const FVector& Center, const FLinearColor& SteelCol, const FLinearColor& Accent)
    {
        const double W = 440.;
        const double L = 440.;
        const double Thick = 24.;
        const double Z = Center.Z - Thick * 0.5;
        const double Rail = 42.;

        // Solid perimeter rim frame
        S.Surface({Center.X, Center.Y + (W * 0.5 - Rail * 0.5), Z}, {L, Rail, Thick}, SteelCol, 1, true);
        S.Surface({Center.X, Center.Y - (W * 0.5 - Rail * 0.5), Z}, {L, Rail, Thick}, SteelCol, 1, true);
        S.Surface({Center.X + (L * 0.5 - Rail * 0.5), Center.Y, Z}, {Rail, W - Rail * 2., Thick}, SteelCol, 1, true);
        S.Surface({Center.X - (L * 0.5 - Rail * 0.5), Center.Y, Z}, {Rail, W - Rail * 2., Thick}, SteelCol, 1, true);

        // Perforated transverse steel-grating bars (16 cm see-through gaps)
        for (double DX = -148.; DX <= 148.; DX += 37.)
        {
            S.Surface({Center.X + DX, Center.Y, Z}, {21., W - Rail * 2., Thick}, SteelCol, 1, true);
        }
        // Thin longitudinal cross-ties for authentic grating look
        for (double SY : {-1., 1.})
        {
            S.BatchStatic({Center.X, Center.Y + SY * 66., Z}, {L - Rail * 2., 10., 16.}, SteelCol);
        }
        // Low chamfered sniper knee-parapet glow trim around perimeter
        for (double Side : {-1., 1.})
        {
            S.BatchStatic({Center.X, Center.Y + Side * (W * 0.5 + 3.), Center.Z + 18.}, {L, 12., 34.}, SteelCol);
            S.BatchStatic({Center.X, Center.Y + Side * (W * 0.5 + 9.), Center.Z + 14.}, {L - 40., 4., 8.}, Accent, 5.f);
        }
    }
}

void AArenaState::BuildSpaceCTF()
{
    using namespace ArenaClassicHelpers;

    const FLinearColor Deck(0.115f, 0.125f, 0.145f);
    const FLinearColor DeckLight(0.165f, 0.175f, 0.195f);
    const FLinearColor Trim(0.036f, 0.042f, 0.054f);
    const FLinearColor RedCol(1.f, 0.16f, 0.09f);
    const FLinearColor BlueCol(0.10f, 0.52f, 1.f);
    const FLinearColor Gold(1.f, 0.78f, 0.16f);
    const FLinearColor MarsOrange(0.86f, 0.36f, 0.10f);

    AddSpaceSky(*this);

    // Massive glowing orange-amber Mars-like planet beneath the floating void
    // (cosmetic sphere sitting far below the kill plane at Z = -360)
    BatchStatic({0., 0., -3850.}, {6400., 6400., 6400.}, MarsOrange, 1.9f, FRotator::ZeroRotator, Sphere);

    // Safe non-overlapping spawns across both U-bases, crow's nests & center island
    Spawn = FVector(-2260, -580, 172); // Red Horseshoe South arm (80 + 92)
    for (const FVector& Start : {
        FVector(2260, 580, 172),       // Blue Horseshoe North arm
        FVector(-2260, 580, 172),      // Red Horseshoe North arm
        FVector(2260, -580, 172),      // Blue Horseshoe South arm
        FVector(-2540, 0, 472),        // Red Crow's Nest overlook (380 + 92)
        FVector(2540, 0, 472),         // Blue Crow's Nest overlook (380 + 92)
        FVector(0, -180, 432)          // Central Octagon Island (340 + 92)
    }) AddOpponent(Start);

    // =========================================================================
    // Symmetrical Red (-X) and Blue (+X) Horseshoe Bases + Crow's Nests +
    // Forward T-Wing Mid-Decks + Floating Vertical Void Boost Rings
    // =========================================================================
    for (int32 Team = 0; Team < 2; ++Team)
    {
        const double Dir = Team == 0 ? -1. : 1.;
        const FLinearColor Accent = Team == 0 ? RedCol : BlueCol;

        // ---------------------------------------------------------------------
        // 1. Curved / Segmented U-Shaped (Horseshoe) Team Flag Base (Z = 80)
        // ---------------------------------------------------------------------
        // Recessed central Flag Stand alcove
        AddDeck(*this, {Dir * 2540., 0., 80.}, {400., 560., 0.}, DeckLight, Trim, Accent, 0);
        // Subtle glowing floor ring marking Flag Stand
        BatchStatic({Dir * 2520., 0., 82.}, {150., 150., 3.}, Accent, 5.2f, FRotator::ZeroRotator, Sphere);
        // Rear curved spine connecting both U-arms behind the Flag Stand
        AddDeck(*this, {Dir * 2860., 0., 80.}, {240., 1480., 0.}, Deck, Trim, Accent, 0);
        // Narrow central runway tongue extending forward from the Flag Stand
        AddDeck(*this, {Dir * 2150., 0., 80.}, {380., 340., 0.}, DeckLight, Trim, Accent, 0);
        // Swept U-arms wrapping forward on North & South flanks (no flat rectangle!)
        for (double SY : {-1., 1.})
        {
            AddDeck(*this, {Dir * 2390., SY * 600., 80.}, {700., 320., 0.}, Deck, Trim, Accent, 0);
            // Diagonal inner corner fillet smoothing the horseshoe U-curve
            auto* Fillet = Surface({Dir * 2680., SY * 365., 62.}, {280., 220., 36.}, Deck, 0, true);
            if (Fillet) Fillet->SetWorldRotation(FRotator(0., Dir * SY * 45., 0.));
            // Curved forward arm nose tip bevel
            auto* Tip = Surface({Dir * 2040., SY * 540., 61.9}, {220., 220., 35.8}, Deck, 0, true);
            if (Tip) Tip->SetWorldRotation(FRotator(0., Dir * SY * -45., 0.));
            // Warm team beacon lights along the swept horseshoe arms
            for (double BX : {2160., 2420., 2680.})
                BatchStatic({Dir * BX, SY * 735., 92.}, {28., 28., 24.}, Accent, 7.5f);
            AddLamp(*this, {Dir * 2420., SY * 600., 220.}, Accent, 34.f, 750.f);
        }
        // Rear protective half-arch trim
        Surface({Dir * 2990., 0., 190.}, {28., 520., 220.}, Trim, 1, true);
        BatchStatic({Dir * 2972., 0., 270.}, {8., 460., 12.}, Accent, 6.2f);
        AddLamp(*this, {Dir * 2520., 0., 280.}, Accent, 48.f, 1100.f);

        // ---------------------------------------------------------------------
        // 2. Elevated Steel-Grating Sniper Crow's Nest (Z = 380; 276 cm headroom)
        // ---------------------------------------------------------------------
        // Solid rear landing behind the flag stand joining dual spine ramps
        AddDeck(*this, {Dir * 2890., 0., 380.}, {300., 440., 0.}, Deck, Trim, Accent, 1);
        // Open perforated steel-grating perch directly above the Flag Stand
        AddSteelGrateCrowsNest(*this, {Dir * 2520., 0., 380.}, Trim, Accent);
        // Dual front-rear support struts framing underside (clear of both ramps & Flag Stand)
        for (double SY : {-1., 1.})
        {
            Surface({Dir * 2760., SY * 195., 230.}, {48., 48., 300.}, Trim, 1, true);
            // Dual walkable rear ramps climbing smoothly up to the Crow's Nest (33 deg)
            AddRamp(*this, {Dir * 2890., SY * 620., 80.}, {Dir * 2890., SY * 170., 380.}, 150., Deck, 1);
        }

        // ---------------------------------------------------------------------
        // 3. Forward T-Wing Mid-Deck (X = Dir * 1400, Z = 80)
        // ---------------------------------------------------------------------
        // Wide T-wing crossbar spanning Y = -880 .. +880 (X = Dir * 1120..1680)
        AddDeck(*this, {Dir * 1400., 0., 80.}, {560., 1760., 0.}, DeckLight, Trim, Accent, 0);
        // Forward curved/chamfered central nose extending toward the mid octagon
        AddDeck(*this, {Dir * 1010., 0., 80.}, {240., 560., 0.}, Deck, Trim, Accent, 0);
        // Subtle central arched bridge bump trim (Ammo/RL landmark without blocking pad)
        BatchStatic({Dir * 1380., 0., 92.}, {110., 280., 24.}, Trim, 0.f);
        BatchStatic({Dir * 1380., 0., 106.}, {96., 24., 6.}, Gold, 4.5f);

        // Accelerator pad: Horseshoe runway tongue -> Forward T-Wing deck (clear of bump & return pads)
        AddPad(*this, {Dir * 2060., 0., 80.}, {Dir * 1500., 0., 80.}, 0.66f, Gold);
        // Dual return pads on inner rear corners of T-Wing -> Horseshoe U-arms centerline
        for (double SY : {-1., 1.})
            AddPad(*this, {Dir * 1580., SY * 260., 80.}, {Dir * 2180., SY * 580., 80.}, 0.68f, Accent);

        // Center Nose Pad -> Central Floating Octagon Island (clears L-wall & rim!)
        AddPad(*this, {Dir * 980., 0., 80.}, {Dir * 260., 0., 340.}, 0.85f, Gold);

        // Dual Golden Wing Jump Pads -> Floating Vertical Target-Ring Void Boost Pads
        for (double SY : {-1., 1.})
        {
            AddPad(*this, {Dir * 1490., SY * 680., 80.}, {Dir * 600., SY * 1160., 220.}, 0.88f, Gold);
            // Floating vertical Red/Blue glowing target-ring boost gate (NO solid flank bridge!)
            // Launches fast across open void directly onto opposing T-Wing outer deck
            // (280 cm clear of opposing wing's own golden pad at -Dir * 1490!)
            AddVoidBoostRing(*this, {Dir * 600., SY * 1160., 220.}, {-Dir * 1210., SY * 680., 80.}, 1.15f, Accent, Trim);
        }
    }

    // =========================================================================
    // Central Floating Octagon Island (X=0, Y=0, Z=340)
    // Authentic YA / RL / 50HP island with L-shaped cover wall — NO Quad Damage!
    // =========================================================================
    AddOctagonIsland(*this, {0., 0., 340.}, 840., 160., DeckLight, Trim, Gold);
    // Decorative YA / RL / 50HP pickup floor rings (non-blocking visual landmarks)
    BatchStatic({0., -200., 342.}, {110., 110., 3.}, Gold, 4.5f, FRotator::ZeroRotator, Sphere);
    BatchStatic({0., 180., 342.}, {110., 110., 3.}, RedCol, 4.0f, FRotator::ZeroRotator, Sphere);
    BatchStatic({-240., 190., 342.}, {82., 82., 3.}, FLinearColor(1.f, 0.56f, 0.14f), 4.0f, FRotator::ZeroRotator, Sphere);
    // L-shaped dark cover wall along North rim (clear of +/-260, 0 pad landings!)
    Surface({0., 325., 440.}, {520., 36., 200.}, Trim, 1, true);
    Surface({260., 220., 440.}, {36., 210., 200.}, Trim, 1, true);
    BatchStatic({0., 306., 495.}, {480., 6., 10.}, Gold, 3.8f);
    AddLamp(*this, {0., 0., 560.}, FLinearColor(1.f, 0.88f, 0.68f), 44.f, 1100.f);

    HealthItemPos = FVector(0, 0, 340);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -360)), TEXT("Void"), 999, 0.2f, true, true});
    BuildHealthItem();
}
