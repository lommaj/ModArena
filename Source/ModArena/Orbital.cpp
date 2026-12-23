#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Math/RandomStream.h"

// Orbital — Q3DM17 "The Longest Yard"-inspired space-void jump-pad arena.
// Multi-tier floating steel decks over a deep starfield & ringed planet void,
// sweeping sky-bridges, high-altitude grapple anchor beacons, and a central Quad Spire.
void AArenaState::BuildOrbital()
{
    Spawn = FVector(-500, -520, 92);
    for (const FVector& Start : {
        FVector(500, 520, 92),
        FVector(-500, 520, 92),
        FVector(500, -520, 92),
        FVector(0, 1450, 292)
    })
    {
        AddOpponent(Start);
    }

    const FLinearColor DeckMetal(.075f, .092f, .118f);
    const FLinearColor TrimSteel(.035f, .046f, .062f);
    const FLinearColor TrussIron(.020f, .026f, .034f);
    const FLinearColor CyanNeon(.08f, .92f, 1.00f);
    const FLinearColor VioletNeon(.72f, .18f, 1.00f);
    const FLinearColor GoldNeon(1.00f, .74f, .16f);
    const FLinearColor VoidBlack(.003f, .005f, .012f);

    // 1. Deep Cosmic Void Skybox Enclosure + Starfield + Distant Ringed Planet (NoCollision)
    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Sun = NewObject<UDirectionalLightComponent>(this);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetWorldRotation(FRotator(-38.f, 42.f, 0.f));
        Sun->SetLightColor(FLinearColor(.78f, .88f, 1.f));
        Sun->SetIntensity(3.6f);
        ArenaLighting::GroundContacts(*Sun);
        Sun->RegisterComponent();

        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetLightColor(FLinearColor(.24f, .38f, .62f));
        Sky->SetIntensity(0.95f);
        Sky->SetRealTimeCapture(false);
        Sky->RegisterComponent();

        // Distant glowing ringed gas giant & warm cosmic companion moon in the seamless open void
        if (Sphere)
        {
            auto* Planet = Panel({5200, 6200, 2200}, {2400, 2400, 2400}, FLinearColor(.12f, .24f, .58f), 1.8f, false);
            Planet->SetStaticMesh(Sphere);
            Planet->SetWorldScale3D(FVector(24., 24., 24.));
            auto* Moon = Panel({-4800, 5600, 3100}, {720, 720, 720}, FLinearColor(.62f, .28f, .88f), 2.4f, false);
            Moon->SetStaticMesh(Sphere);
            Moon->SetWorldScale3D(FVector(7.2, 7.2, 7.2));
        }
        if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
        {
            auto* Ring = Panel({5200, 6200, 2200}, {4800, 4800, 40}, FLinearColor(.42f, .22f, .85f), 3.2f, false);
            Ring->SetStaticMesh(Cyl);
            Ring->SetWorldRotation(FRotator(18.f, -24.f, 22.f));
            Ring->SetWorldScale3D(FVector(48., 48., 0.16));
        }

        // Procedural starfield (320 glowing stars across the seamless infinite space void)
        FRandomStream StarRand(31717);
        for (int32 I = 0; I < 320; ++I)
        {
            const float Az = StarRand.FRandRange(0.f, UE_TWO_PI);
            const float El = StarRand.FRandRange(-0.45f, 1.35f);
            const double Dist = StarRand.FRandRange(7200.f, 12500.f);
            const FVector StarPos(
                FMath::Cos(El) * FMath::Cos(Az) * Dist,
                FMath::Cos(El) * FMath::Sin(Az) * Dist,
                FMath::Sin(El) * Dist + 600.0);
            const float Sz = StarRand.FRandRange(24.f, 68.f);
            const FLinearColor StarCol = (I % 5 == 0) ? CyanNeon : (I % 7 == 0) ? VioletNeon : (I % 9 == 0) ? GoldNeon : FLinearColor(.88f, .93f, 1.f);
            BatchStatic(StarPos, {Sz, Sz, Sz}, StarCol, StarRand.FRandRange(5.f, 14.f));
        }
    }

    auto AddDeckLight = [&](const FVector& At, const FLinearColor& Col, float Candela, float Radius)
    {
        if (GetNetMode() == NM_DedicatedServer) return;
        auto* L = NewObject<UPointLightComponent>(this);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(At);
        L->SetLightColor(Col);
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetIntensity(Candela);
        L->SetAttenuationRadius(Radius);
        L->SetCastShadows(false);
        L->RegisterComponent();
    };

    auto BuildDeck = [&](const FVector& Center, const FVector& Size, const FLinearColor& Accent)
    {
        // Solid main walking slab (top surface sits at Center.Z)
        const double Thick = 36.;
        Surface(Center - FVector(0, 0, Thick * 0.5), {Size.X, Size.Y, Thick}, DeckMetal, 0, true);
        // Industrial structural under-frame
        BatchStatic(Center - FVector(0, 0, Thick + 18.), {Size.X - 36., Size.Y - 36., 36.}, TrussIron);
        // Glowing neon perimeter edge trim
        for (double S : {-1., 1.})
        {
            BatchStatic(Center + FVector(S * (Size.X * 0.5 + 4.), 0, -4.), {8., Size.Y + 12., 14.}, TrimSteel);
            BatchStatic(Center + FVector(S * (Size.X * 0.5 + 8.), 0, -2.), {3., Size.Y, 4.}, Accent, 4.5f);
            BatchStatic(Center + FVector(0, S * (Size.Y * 0.5 + 4.), -4.), {Size.X + 12., 8., 14.}, TrimSteel);
            BatchStatic(Center + FVector(0, S * (Size.Y * 0.5 + 8.), -2.), {Size.X, 3., 4.}, Accent, 4.5f);
        }
    };

    auto AddJumpPad = [&](const FVector& PadPos, const FLinearColor& Accent)
    {
        Pads.Add(PadPos);
        BatchStatic(PadPos + FVector(0, 0, 2.), {210, 210, 4}, TrussIron);
        for (double D : {-1., 1.})
        {
            BatchStatic(PadPos + FVector(D * 102., 0, 4.5), {6, 206, 3}, Accent, 5.f);
            BatchStatic(PadPos + FVector(0, D * 102., 4.5), {206, 6, 3}, Accent, 5.f);
            for (int j = -1; j <= 1; ++j)
            {
                BatchStatic(PadPos + FVector(D * 38., j * 50., 5.), {82, 12, 3}, Accent, 6.5f, FRotator(0, -D * 24., 0));
            }
        }
        AddDeckLight(PadPos + FVector(0, 0, 48), Accent, 28.f, 360.f);
    };

    // 2. Central Main Deck (Z = 0, 1400 x 1600 cm)
    BuildDeck({0, 0, 0}, {1400, 1600, 0}, CyanNeon);
    AddDeckLight({0, 0, 360}, FLinearColor(.75f, .92f, 1.f), 55.f, 1800.f);

    // 3. Elevated Central Quad Damage Spire (Z = 520, 560 x 560 cm)
    BuildDeck({0, 0, 520}, {560, 560, 0}, VioletNeon);
    AddDeckLight({0, 0, 680}, VioletNeon, 42.f, 900.f);
    // Four angled grapple-friendly orbital truss pylons rising beside the Quad Spire
    for (double SX : {-1., 1.}) for (double SY : {-1., 1.})
    {
        const FVector Base(SX * 340., SY * 340., 260.);
        Surface(Base, {34, 34, 520}, TrimSteel, 1, true);
        BatchStatic({SX * 340., SY * 340., 520.}, {44, 44, 16}, VioletNeon, 5.f);
    }

    // 4. North & South Jump-Pad Decks (Z = 200, at Y = +-1450)
    for (double SY : {-1., 1.})
    {
        BuildDeck({0, SY * 1450., 200.}, {760, 640, 0}, CyanNeon);
        AddDeckLight({0, SY * 1450., 460.}, FLinearColor(.55f, .88f, 1.f), 36.f, 1100.f);
        // Low-cover barrier walls on outer edge so snipers have tactical peeks
        Surface({0, SY * 1720., 270.}, {460, 26, 140}, TrimSteel, 1, true);
        BatchStatic({0, SY * 1705., 336.}, {440, 6, 6}, CyanNeon, 4.5f);
        // Main deck jump pads launching out to North/South decks
        AddJumpPad({0, SY * 650., 0.}, CyanNeon);
        // Outer deck jump pads launching inward & skyward to the Quad Spire
        AddJumpPad({0, SY * 1240., 200.}, VioletNeon);
    }

    // 5. East & West Flank Islands (Z = 200, at X = +-1150) — Haste (West) & Mega Health (East)
    for (double SX : {-1., 1.})
    {
        const FLinearColor SideCol = SX < 0 ? GoldNeon : CyanNeon;
        BuildDeck({SX * 1150., 0., 200.}, {620, 860, 0}, SideCol);
        AddDeckLight({SX * 1150., 0., 440.}, SideCol, 34.f, 1000.f);
        // Gentle walkable sky-ramps bridging Central Deck (X = +-700, Z = 0) up to Flank Islands (X = +-860, Z = 200)
        auto* Ramp = Surface({SX * 760., 0., 92.}, {380, 280, 22}, DeckMetal, 0, true);
        Ramp->SetWorldRotation(FRotator(SX * 28.f, 0.f, 0.f));
        // Jump pad on each flank launching high toward the Quad Spire
        AddJumpPad({SX * 980., 260. * SX, 200.}, SideCol);
    }

    // 6. Four High-Altitude Grapple Anchor Beacons around the perimeter (Z = 780)
    for (double SX : {-1., 1.}) for (double SY : {-1., 1.})
    {
        const FVector Beacon(SX * 1050., SY * 1050., 780.);
        Surface(Beacon, {96, 96, 140}, TrimSteel, 1, true);
        BatchStatic(Beacon + FVector(0, 0, -76), {116, 116, 12}, CyanNeon, 6.f);
        BatchStatic(Beacon + FVector(0, 0, 76), {116, 116, 12}, CyanNeon, 6.f);
        AddDeckLight(Beacon, CyanNeon, 26.f, 650.f);
    }

    BuildHealthItem();
}
