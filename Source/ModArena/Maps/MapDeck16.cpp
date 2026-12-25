#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"
#include "Components/SkyLightComponent.h"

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
