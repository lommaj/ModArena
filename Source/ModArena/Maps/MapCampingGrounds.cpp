#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"
#include "Components/SkyLightComponent.h"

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
