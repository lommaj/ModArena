#include "SaltClassicMaps.h"
#include "Saltworks.h"
#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Conversion/SaltBallistics.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"

namespace SaltMap
{
bool IsSaltLayout(const FString& Layout)
{
    return Layout == TEXT("Saltworks") || Layout == TEXT("DustII") ||
           Layout == TEXT("Inferno") || Layout == TEXT("Nuke") || Layout == TEXT("Office");
}

bool IsHostageMap(const FString& Layout)
{
    return Layout == TEXT("Office");
}

FVector Start(const FString& Layout, int32 Side, int32 Slot)
{
    if (Layout == TEXT("Saltworks")) return Saltworks::Start(Side, Slot);
    const int32 S = FMath::Clamp(Slot, 0, 5);
    const double Offset = ((S % 3) - 1) * 145.0;
    const double Row = (S / 3) * 140.0;
    if (Layout == TEXT("DustII"))
        return Side == 0 ? FVector(-2320.0 + Row, Offset, 152.0) : FVector(2160.0 - Row, 140.0 + Offset, 92.0);
    if (Layout == TEXT("Inferno"))
        return Side == 0 ? FVector(-2250.0 + Row, -240.0 + Offset, 92.0) : FVector(2160.0 - Row, 180.0 + Offset, 92.0);
    if (Layout == TEXT("Nuke"))
        return Side == 0 ? FVector(-2200.0 + Row, -180.0 + Offset, 92.0) : FVector(2120.0 - Row, -120.0 + Offset, 92.0);
    if (Layout == TEXT("Office"))
        return Side == 0 ? FVector(-2050.0 + Row, Offset, 92.0) : FVector(1860.0 - Row, Offset, 92.0);
    return Saltworks::Start(Side, Slot);
}

FVector Site(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Saltworks")) return Saltworks::Site(Index);
    if (Layout == TEXT("DustII"))
        return Index == 0 ? FVector(1480.0, -1320.0, 140.0) : FVector(1580.0, 1340.0, 0.0);
    if (Layout == TEXT("Inferno"))
        return Index == 0 ? FVector(1360.0, -1180.0, 0.0) : FVector(1260.0, 1280.0, 0.0);
    if (Layout == TEXT("Nuke"))
        return Index == 0 ? FVector(760.0, -240.0, 260.0) : FVector(760.0, 240.0, 0.0);
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1280.0, -760.0, 0.0) : FVector(1380.0, 720.0, 0.0);
    return Saltworks::Site(Index);
}

double SiteRadius(const FString& Layout)
{
    return Layout == TEXT("Saltworks") ? Saltworks::SiteRadius : 390.0;
}

FVector HostageStart(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1280.0, -760.0, 92.0) : FVector(1380.0, 720.0, 92.0);
    return Index == 0 ? Site(Layout, 0) + FVector(0, 0, 92.0) : Site(Layout, 1) + FVector(0, 0, 92.0);
}

FVector RescueZone(const FString& Layout)
{
    if (Layout == TEXT("Office")) return FVector(-2020.0, 0.0, 0.0);
    return Start(Layout, 0, 0) - FVector(0, 0, 92.0);
}

FVector2D RadarBounds(const FString& Layout)
{
    if (Layout == TEXT("Saltworks")) return FVector2D(2100.0, 1650.0);
    if (Layout == TEXT("DustII")) return FVector2D(2800.0, 2100.0);
    if (Layout == TEXT("Inferno")) return FVector2D(2700.0, 2000.0);
    if (Layout == TEXT("Nuke")) return FVector2D(2600.0, 1900.0);
    if (Layout == TEXT("Office")) return FVector2D(2500.0, 1800.0);
    return FVector2D(2200.0, 1700.0);
}
}

namespace
{
enum class ESaltMat : uint8 { Brick, Sandstone, Drywall, Metal, Wood };

static void TagSaltSurface(UStaticMeshComponent* Comp, ESaltMat Mat)
{
    if (!Comp) return;
    switch (Mat)
    {
    case ESaltMat::Brick:
        // Solid brick & load-bearing masonry: NEVER penetrable.
        Comp->ComponentTags.AddUnique(SaltBallistics::MatBrick);
        break;
    case ESaltMat::Sandstone:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatSandstone);
        break;
    case ESaltMat::Drywall:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatDrywall);
        break;
    case ESaltMat::Metal:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatMetal);
        break;
    case ESaltMat::Wood:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatWood);
        break;
    }
}

// Authoring helper using exact Counter-Strike style edge coordinates [X0..X1, Y0..Y1, Z0..Z1].
static UStaticMeshComponent* SaltBox(AArenaState& S, double X0, double Y0, double X1, double Y1,
    double Z0, double Z1, FLinearColor Tint, int32 SurfaceKind, ESaltMat Mat)
{
    const FVector At((X0 + X1) * 0.5, (Y0 + Y1) * 0.5, (Z0 + Z1) * 0.5);
    const FVector Size(FMath::Abs(X1 - X0), FMath::Abs(Y1 - Y0), FMath::Abs(Z1 - Z0));
    UStaticMeshComponent* Comp = S.Surface(At, Size, Tint, SurfaceKind, true);
    TagSaltSurface(Comp, Mat);
    return Comp;
}

static void SaltRampX(AArenaState& S, double FromX, double ToX, double Y, double Width,
    double FromZ, double ToZ, FLinearColor Tint, int32 SurfaceKind)
{
    const FVector A(FromX, Y, FromZ), D(ToX - FromX, 0.0, ToZ - FromZ);
    const FRotator Tilt = D.Rotation();
    if (auto* Deck = S.Surface(A + D * 0.5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), Width, 40}, Tint, SurfaceKind, true))
    {
        Deck->SetWorldRotation(Tilt);
        TagSaltSurface(Deck, ESaltMat::Brick);
    }
    const int32 Steps = 10;
    for (int32 I = 1; I < Steps; ++I)
    {
        const double T = (I + 0.5) / double(Steps);
        const double H = FMath::Lerp(FromZ, ToZ, T) - 10.0;
        if (H > 2.0)
            SaltBox(S, FMath::Lerp(FromX, ToX, double(I) / Steps), Y - Width * 0.49,
                FMath::Lerp(FromX, ToX, double(I + 1) / Steps), Y + Width * 0.49, 0.0, H, Tint, SurfaceKind, ESaltMat::Brick);
    }
}

static void SaltRampY(AArenaState& S, double X, double FromY, double ToY, double Width,
    double FromZ, double ToZ, FLinearColor Tint, int32 SurfaceKind)
{
    const FVector A(X, FromY, FromZ), D(0.0, ToY - FromY, ToZ - FromZ);
    const FRotator Tilt = D.Rotation();
    if (auto* Deck = S.Surface(A + D * 0.5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), Width, 40}, Tint, SurfaceKind, true))
    {
        Deck->SetWorldRotation(Tilt);
        TagSaltSurface(Deck, ESaltMat::Brick);
    }
    const int32 Steps = 10;
    for (int32 I = 1; I < Steps; ++I)
    {
        const double T = (I + 0.5) / double(Steps);
        const double H = FMath::Lerp(FromZ, ToZ, T) - 10.0;
        if (H > 2.0)
            SaltBox(S, X - Width * 0.49, FMath::Lerp(FromY, ToY, double(I) / Steps),
                X + Width * 0.49, FMath::Lerp(FromY, ToY, double(I + 1) / Steps), 0.0, H, Tint, SurfaceKind, ESaltMat::Brick);
    }
}

static void SaltSky(AArenaState* Arena, FRotator SunRot, FLinearColor SunCol, float SunPower,
    FLinearColor FogCol, float FogDensity)
{
    if (Arena->GetNetMode() == NM_DedicatedServer) return;
    auto* Sky = NewObject<USkyAtmosphereComponent>(Arena);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetSkyLuminanceFactor({1.35f, 1.45f, 1.55f});
    Sky->RegisterComponent();

    auto* Sun = NewObject<UDirectionalLightComponent>(Arena);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(SunRot);
    Sun->SetAtmosphereSunLight(true);
    Sun->SetDynamicShadowDistanceMovableLight(16000);
    Sun->SetLightSourceAngle(1.4f);
    Sun->SetLightColor(SunCol);
    Sun->SetIntensity(SunPower);
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();

    auto* Fill = NewObject<USkyLightComponent>(Arena);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(1.35f);
    Fill->SetRealTimeCapture(false);
    Fill->RegisterComponent();

    auto* Fog = NewObject<UExponentialHeightFogComponent>(Arena);
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(FogDensity);
    Fog->SetStartDistance(1400);
    Fog->SetFogInscatteringColor(FogCol);
    Fog->SetFogMaxOpacity(0.38f);
    Fog->RegisterComponent();
}

static void SaltLamp(AArenaState* Arena, FVector At, FLinearColor Col, float Intensity, float Radius)
{
    if (Arena->GetNetMode() == NM_DedicatedServer) return;
    auto* L = NewObject<UPointLightComponent>(Arena);
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    L->SetLightColor(Col);
    L->SetIntensity(Intensity);
    L->SetAttenuationRadius(Radius);
    L->SetSourceRadius(36.f);
    L->SetCastShadows(false);
    L->RegisterComponent();
}
}

// ============================================================================
// Dust II (de_dust2) — Authentic Counter-Strike specification:
// - Elevated T-Spawn plateau -> Suicide -> Mid -> Double Doors -> CT Spawn
// - Long A House (wallbangable wood Double Doors) -> Pit -> A Ramp -> Elevated A Site + Goose
// - Short A / Catwalk (reachable via Xbox crate or stairs) -> A Site
// - Upper & Lower B Tunnels -> B Site courtyard + B Doors & B Window
// - Solid Brick/Masonry perimeters (impenetrable) vs Sandstone corners, Wood doors/crates, Metal shutters
// ============================================================================
void AArenaState::BuildDustII()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("DustII"), 0, 0);

    const FLinearColor Sand(.76f, .64f, .44f), Sandstone(.66f, .54f, .36f), Brick(.48f, .34f, .24f);
    const FLinearColor WoodCrate(.50f, .32f, .15f), WoodDoor(.25f, .32f, .26f), Metal(.24f, .28f, .31f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Ground slab & solid brick outer perimeter containment walls (impenetrable)
    SaltBox(*this, -2800, -2100, 2800, 2100, -80, 0, Sand, 2, ESaltMat::Brick);
    SaltBox(*this, -2800, -2100, -2680, 2100, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2680, -2100, 2800, 2100, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2680, -2100, 2680, -1980, 0, 560, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2680, 1980, 2680, 2100, 0, 560, Brick, 0, ESaltMat::Brick);

    // Elevated T-Spawn plateau (Z=60) + Suicide center ramp & Long/B side ramps
    SaltBox(*this, -2680, -960, -1940, 960, 0, 60, Sandstone, 0, ESaltMat::Brick);
    SaltRampX(*this, -1940, -1660, 0, 420, 60, 0, Sand, 2);
    SaltRampY(*this, -2220, -960, -1240, 420, 60, 0, Sand, 2);
    SaltRampY(*this, -2220, 960, 1240, 420, 60, 0, Sand, 2);

    // Long A House (South-West choke) with iconic wallbangable Wooden Double Doors
    SaltBox(*this, -1620, -1980, -1480, -1280, 0, 380, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -1620, -980, -1480, -560, 0, 380, Sandstone, 0, ESaltMat::Sandstone);
    // Long A Wood Double Doors (wallbangable!) with passable center doorway
    SaltBox(*this, -1565, -1280, -1535, -1185, 0, 280, WoodDoor, 5, ESaltMat::Wood);
    SaltBox(*this, -1565, -1075, -1535, -980, 0, 280, WoodDoor, 5, ESaltMat::Wood);

    // Long A corridor divider separating Long A from Mid (Sandstone walls: penetrable corners!)
    SaltBox(*this, -1480, -680, 320, -580, 0, 380, Sandstone, 0, ESaltMat::Sandstone);
    // Pit cover & Long A Car/Blue corner crates (wallbangable Wood + Metal)
    SaltBox(*this, -960, -1720, -820, -1420, 0, 115, Metal, 5, ESaltMat::Metal);
    SaltBox(*this, -180, -1760, -60, -1620, 0, 115, WoodCrate, 5, ESaltMat::Wood);
    SaltBox(*this, 560, -1860, 720, -1660, 0, 120, Metal, 5, ESaltMat::Metal); // A-Long Car

    // Iconic Mid Double Doors wall (brick outer piers + wallbangable wood double doors + narrow sniper gap!)
    SaltBox(*this, 440, -620, 560, -210, 0, 380, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 440, 210, 560, 640, 0, 380, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 485, -210, 515, -62, 0, 290, WoodDoor, 5, ESaltMat::Wood);
    SaltBox(*this, 485, 62, 515, 210, 0, 290, WoodDoor, 5, ESaltMat::Wood);
    // Mid Xbox crate (wallbangable Wood, lets players jump onto Catwalk)
    SaltBox(*this, -260, -120, -120, 40, 0, 112, WoodCrate, 5, ESaltMat::Wood);

    // Short A / Catwalk elevated lane (Z=140) + Stairs from Mid
    SaltBox(*this, 320, -960, 1120, -620, 0, 140, Sandstone, 0, ESaltMat::Brick);
    SaltRampX(*this, -120, 320, -790, 280, 0, 140, Sand, 2);
    // Catwalk parapet (thin sandstone — wallbangable!)
    SaltBox(*this, 320, -640, 1080, -600, 140, 235, Sandstone, 0, ESaltMat::Sandstone);

    // Elevated Bombsite A Platform (Z=140), A Ramp from Long, CT Spawn ramp & Goose alcove
    SaltBox(*this, 1120, -1760, 2240, -760, 0, 140, Sandstone, 0, ESaltMat::Brick);
    SaltRampX(*this, 640, 1120, -1320, 420, 0, 140, Sand, 2);       // A Long Ramp
    SaltRampY(*this, 1680, -340, -760, 380, 0, 140, Sand, 2);       // CT Spawn to A Ramp
    SaltBox(*this, 2160, -1760, 2260, -1380, 140, 380, Brick, 0, ESaltMat::Brick); // Goose wall
    Panel({1480, -1320, 143}, {440, 440, 4}, SiteA, 1.4f, false);
    // Default A-Site wooden boxes (wallbangable!)
    SaltBox(*this, 1340, -1380, 1460, -1260, 140, 255, WoodCrate, 5, ESaltMat::Wood);
    SaltBox(*this, 1460, -1380, 1580, -1260, 140, 310, WoodCrate, 5, ESaltMat::Wood);
    SaltBox(*this, 1840, -1120, 1960, -980, 140, 255, WoodCrate, 5, ESaltMat::Wood);

    // Upper & Lower B Tunnels (North lane separating Mid from B)
    SaltBox(*this, -1480, 580, 260, 680, 0, 380, Sandstone, 0, ESaltMat::Sandstone); // South wall of Upper Tunnels (open Lower Tunnels gap at X=260..560!)
    SaltBox(*this, -1480, 1340, 420, 1460, 0, 380, Brick, 0, ESaltMat::Brick);
    // Roof over Upper B Tunnels
    SaltBox(*this, -1480, 640, 260, 1420, 380, 420, Brick, 0, ESaltMat::Brick);
    SaltLamp(this, {-620, 1020, 330}, FLinearColor(1.f, .86f, .62f), 2600.f, 1100.f);

    // B Site divider wall with wallbangable B Doors + jumpable B Window
    SaltBox(*this, 720, 640, 820, 1020, 0, 380, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 720, 1020, 820, 1220, 0, 108, Sandstone, 0, ESaltMat::Sandstone); // B Window sill
    SaltBox(*this, 720, 1220, 820, 1380, 0, 380, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 755, 1380, 785, 1485, 0, 280, WoodDoor, 5, ESaltMat::Wood);      // B Door left
    SaltBox(*this, 755, 1625, 785, 1730, 0, 280, WoodDoor, 5, ESaltMat::Wood);      // B Door right
    SaltBox(*this, 720, 1730, 820, 1980, 0, 380, Brick, 0, ESaltMat::Brick);

    // Bombsite B Courtyard + Double Stack / Big Box / Car wooden cover (wallbangable!)
    Panel({1580, 1340, 3}, {480, 480, 4}, SiteB, 1.4f, false);
    SaltBox(*this, 1420, 1240, 1560, 1380, 0, 135, WoodCrate, 5, ESaltMat::Wood);   // Big Box
    SaltBox(*this, 1560, 1380, 1680, 1500, 0, 195, WoodCrate, 5, ESaltMat::Wood);   // Double stack
    SaltBox(*this, 1140, 1620, 1280, 1760, 0, 115, WoodCrate, 5, ESaltMat::Wood);   // B Tunnel exit box
    SaltBox(*this, 1960, 1560, 2240, 1920, 0, 90, Sandstone, 0, ESaltMat::Brick);   // B Back-plat
    SaltRampX(*this, 1720, 1960, 1740, 260, 0, 90, Sand, 2);

    SaltSky(this, FRotator(-40, 52, 0), FLinearColor(1.f, .90f, .74f), 6.2f, FLinearColor(.92f, .76f, .52f), 0.014f);
    DressArena();
}

// ============================================================================
// Inferno (de_inferno) — Authentic Italian village specification:
// - Mid + Second Mid / Apartments (elevated plaster balcony, wallbangable drywall!)
// - Banana corridor (solid Brick outer walls, Sandstone Half-Wall, Wood Car/Logs) -> B Site Fountain
// - Arch & Boiler connectors -> Bombsite A courtyard + Pit + Graveyard
// ============================================================================
void AArenaState::BuildInferno()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Inferno"), 0, 0);

    const FLinearColor Cobble(.46f, .41f, .36f), Plaster(.78f, .64f, .46f), Brick(.54f, .25f, .17f);
    const FLinearColor WoodCrate(.48f, .30f, .14f), Roof(.60f, .24f, .15f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Cobblestone ground & solid brick village perimeter walls (impenetrable)
    SaltBox(*this, -2700, -2000, 2700, 2000, -80, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, -2700, -2000, -2580, 2000, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2580, -2000, 2700, 2000, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2580, -2000, 2580, -1880, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2580, 1880, 2580, 2000, 0, 540, Brick, 0, ESaltMat::Brick);

    // T-Spawn bridge/ramp divider splitting Mid vs Alt-Mid (solid brick villa spine)
    SaltBox(*this, -1580, -760, -1440, -120, 0, 380, Brick, 0, ESaltMat::Brick);
    // Banana corridor (North-West -> North-East to B Site)
    SaltBox(*this, -1280, 420, 320, 560, 0, 400, Brick, 0, ESaltMat::Brick);       // South Banana brick wall
    SaltBox(*this, -1280, 1480, 320, 1600, 0, 400, Brick, 0, ESaltMat::Brick);     // North Banana brick wall
    SaltBox(*this, -560, 920, -440, 1260, 0, 112, Plaster, 0, ESaltMat::Sandstone);// Banana Half-Wall (wallbangable!)
    SaltBox(*this, -160, 680, -20, 880, 0, 115, WoodCrate, 5, ESaltMat::Wood);     // Banana Car/Logs cover
    SaltBox(*this, 180, 1120, 280, 1340, 0, 110, WoodCrate, 5, ESaltMat::Wood);    // Sandbags corner

    // Bombsite B (North-East): Central stone Fountain (Brick base) + Oranges/Newbox/Coffins (Wood)
    Panel({1260, 1280, 3}, {480, 480, 4}, SiteB, 1.4f, false);
    SaltBox(*this, 1160, 1180, 1360, 1380, 0, 88, Brick, 0, ESaltMat::Brick);      // Stone Fountain (impenetrable!)
    SaltBox(*this, 880, 940, 1010, 1080, 0, 125, WoodCrate, 5, ESaltMat::Wood);    // First Oranges
    SaltBox(*this, 880, 1100, 1010, 1220, 0, 125, WoodCrate, 5, ESaltMat::Wood);   // Second Oranges
    SaltBox(*this, 1520, 1440, 1660, 1580, 0, 165, WoodCrate, 5, ESaltMat::Wood);  // Newbox
    SaltBox(*this, 1680, 980, 1820, 1180, 0, 130, WoodCrate, 5, ESaltMat::Wood);   // Coffins / Construction cover
    // CT-to-B Church Archway divider (brick piers)
    SaltBox(*this, 680, 420, 800, 860, 0, 400, Brick, 0, ESaltMat::Brick);

    // Mid -> Arch & Boiler buildings (plaster drywall interiors — wallbangable!)
    SaltBox(*this, -640, -680, 460, -580, 0, 380, Plaster, 0, ESaltMat::Drywall);  // Boiler north plaster wall
    SaltBox(*this, 420, -680, 520, -140, 0, 380, Plaster, 0, ESaltMat::Drywall);   // Short/Arch corner plaster wall
    // Elevated Apartments Balcony overlooking Bombsite A (Z=160, drywall partitions — wallbangable!)
    SaltBox(*this, -960, -1880, 620, -1360, 0, 160, Plaster, 0, ESaltMat::Brick);
    SaltRampX(*this, -1380, -960, -1620, 320, 0, 160, Cobble, 0);                  // T Apartments Stairs
    SaltRampX(*this, 620, 1020, -1620, 320, 160, 0, Cobble, 0);                    // Balcony drop ramp to A Pit
    SaltBox(*this, -420, -1390, 540, -1350, 160, 260, Plaster, 0, ESaltMat::Drywall); // Wallbangable Apartments wall!
    SaltBox(*this, 120, -1860, 180, -1580, 160, 380, Plaster, 0, ESaltMat::Drywall);  // Interior Apartments divider
    SaltLamp(this, {-180, -1620, 340}, FLinearColor(1.f, .82f, .55f), 2400.f, 950.f);

    // Bombsite A Courtyard + Default Crates + Pit & Graveyard cover
    Panel({1360, -1180, 3}, {480, 480, 4}, SiteA, 1.4f, false);
    SaltBox(*this, 1240, -1240, 1370, -1110, 0, 130, WoodCrate, 5, ESaltMat::Wood); // Default A crate
    SaltBox(*this, 1380, -1100, 1500, -980, 0, 185, WoodCrate, 5, ESaltMat::Wood);  // Quad stack
    SaltBox(*this, 1840, -1560, 1980, -1360, 0, 120, Roof, 5, ESaltMat::Wood);      // Pit / Graveyard wood cover
    SaltBox(*this, 960, -860, 1100, -740, 0, 115, WoodCrate, 5, ESaltMat::Wood);    // Truck / Porch cover

    SaltSky(this, FRotator(-34, 42, 0), FLinearColor(1.f, .84f, .64f), 6.0f, FLinearColor(.90f, .68f, .48f), 0.015f);
    DressArena();
}

// ============================================================================
// Nuke (de_nuke) — Authentic vertical stacked power-plant specification:
// - Upper Bombsite A (Z=260) directly stacked above Lower Bombsite B (Z=0)!
// - Lobby -> Squeaky Door & Hut (wallbangable Sheet Metal!) -> A Site
// - Twin Reactor Silos (impenetrable Brick/Heavy Steel core) + Heaven catwalk (Z=420)
// - Outside Yard with Red Container / Garage (wallbangable Sheet Metal) + Secret stairs to B
// - Ramp Room connecting Lobby/A directly down to Lower B Containment
// ============================================================================
void AArenaState::BuildNuke()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Nuke"), 0, 0);

    const FLinearColor Concrete(.30f, .33f, .37f), BrickWall(.24f, .26f, .30f), Steel(.18f, .23f, .30f);
    const FLinearColor Yellow(.90f, .68f, .12f), RedBox(.72f, .18f, .14f), BlueBox(.16f, .38f, .58f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Lower deck (B Site + Yard + Spawns) & heavy masonry perimeter (impenetrable Brick)
    SaltBox(*this, -2600, -1900, 2600, 1900, -80, 0, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -2600, -1900, -2480, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, 2480, -1900, 2600, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, -2480, -1900, 2480, -1780, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, -2480, 1780, 2480, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);

    // Upper Bombsite A Reactor Deck (Z=260) directly stacked above Lower Bombsite B (Z=0)!
    // Sheet-metal floor grate center allows vertical A-to-B wallbangs!
    SaltBox(*this, 60, -960, 1480, 560, 232, 260, Steel, 1, ESaltMat::Metal);
    Panel({760, -240, 263}, {440, 440, 4}, SiteA, 1.5f, false);
    Panel({760, 240, 3}, {440, 440, 4}, SiteB, 1.5f, false);

    // Iconic Twin Nuclear Reactor Silos (heavy impenetrable core on A and B)
    SaltBox(*this, 640, -340, 880, -120, 260, 470, Yellow, 1, ESaltMat::Brick);
    SaltBox(*this, 640, 120, 880, 360, 0, 232, Yellow, 1, ESaltMat::Brick);

    // A-Site Hut & Squeaky Sheet-Metal Enclosure (iconic CS wallbangable sheet metal!)
    SaltBox(*this, 60, -480, 340, -445, 260, 470, Steel, 5, ESaltMat::Metal);      // Hut north sheet metal
    SaltBox(*this, 310, -445, 340, -180, 260, 470, Steel, 5, ESaltMat::Metal);     // Hut east wall (wallbangable!)
    SaltBox(*this, 60, -880, 90, -680, 260, 460, BlueBox, 5, ESaltMat::Metal);     // Squeaky metal door

    // Heaven Catwalk overlooking Bombsite A (Z=420) + Ramp from CT side
    SaltBox(*this, 1280, -960, 1620, 220, 396, 420, Steel, 1, ESaltMat::Metal);
    SaltRampY(*this, 1450, 220, 620, 260, 420, 260, Steel, 1);

    // West Lobby Ramp (ground -> Upper A) & East CT Ramp (ground -> Upper A)
    SaltRampX(*this, -540, 60, -260, 340, 0, 260, Concrete, 0);
    SaltRampX(*this, 2080, 1480, -260, 340, 0, 260, Concrete, 0);

    // North Ramp Room connecting Lobby directly to Lower B Containment (Z=0)
    SaltBox(*this, -180, -1780, -60, -960, 0, 420, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, 320, -1380, 460, -1180, 0, 130, BlueBox, 5, ESaltMat::Metal);   // Ramp headshot box

    // Lower Bombsite B Interior Lighting & Wallbangable Toxic / Control Metal Partitions
    SaltLamp(this, {760, 240, 195}, FLinearColor(.75f, .92f, 1.f), 3200.f, 1250.f);
    SaltLamp(this, {260, 120, 195}, FLinearColor(1.f, .86f, .52f), 2600.f, 1050.f);
    SaltBox(*this, 220, -80, 252, 340, 0, 230, Steel, 5, ESaltMat::Metal);         // B Double-door metal partition
    SaltBox(*this, 1180, -60, 1212, 320, 0, 230, Steel, 5, ESaltMat::Metal);       // Control room metal wall

    // Outside Yard (South lane): Red Container, Garage, & Silo boxes (wallbangable Sheet Metal!)
    SaltBox(*this, -420, 1040, 20, 1220, 0, 165, RedBox, 5, ESaltMat::Metal);      // Iconic Red Container
    SaltBox(*this, 560, 1120, 960, 1300, 0, 165, BlueBox, 5, ESaltMat::Metal);     // Blue Container
    SaltBox(*this, -960, 740, -760, 960, 0, 175, Yellow, 5, ESaltMat::Metal);      // Marshmallow Silo crate
    SaltBox(*this, 1440, 920, 1760, 1120, 0, 165, Steel, 5, ESaltMat::Metal);      // Garage cover

    SaltSky(this, FRotator(-46, 68, 0), FLinearColor(.92f, .96f, 1.f), 5.4f, FLinearColor(.68f, .76f, .84f), 0.012f);
    DressArena();
}

// ============================================================================
// Office (cs_office) — Authentic winter hostage-rescue specification:
// - Exterior snow courtyard (CT Spawn + Rescue Zone) + impenetrable Brick facade
// - Garage, Main Front Hall, and Long Hall entrances into corporate interior
// - Paper Room, Projector Room, Conference Room, Cubicle Farm (wallbangable Drywall & Wood!)
// - Two Hostages in East Interior Offices (Projector & Paper/Back Office)
// ============================================================================
void AArenaState::BuildOffice()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Office"), 0, 0);

    const FLinearColor Snow(.82f, .86f, .92f), Carpet(.24f, .29f, .36f), Brick(.48f, .24f, .20f);
    const FLinearColor Drywall(.80f, .78f, .72f), DeskWood(.46f, .30f, .16f), MetalVan(.24f, .32f, .40f);
    const FLinearColor RescueCol(.14f, 1.f, .46f), HostageCol(1.f, .76f, .14f);

    // Exterior snow courtyard (West) + interior corporate carpet (East)
    SaltBox(*this, -2500, -1800, -160, 1800, -80, 0, Snow, 2, ESaltMat::Brick);
    SaltBox(*this, -160, -1800, 2500, 1800, -80, 0, Carpet, 0, ESaltMat::Brick);
    // Solid Brick exterior perimeter walls (impenetrable!)
    SaltBox(*this, -2500, -1800, -2380, 1800, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2380, -1800, 2500, 1800, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2380, -1800, 2380, -1680, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2380, 1680, 2380, 1800, 0, 520, Brick, 0, ESaltMat::Brick);

    // CT Rescue Zone in West snow courtyard + parked van & crates
    Panel(SaltMap::RescueZone(TEXT("Office")) + FVector(0, 0, 3), {480, 480, 4}, RescueCol, 1.6f, false);
    SaltBox(*this, -1380, -680, -1040, -480, 0, 145, MetalVan, 5, ESaltMat::Metal); // Parked swat van
    SaltBox(*this, -1240, 560, -1060, 740, 0, 115, DeskWood, 5, ESaltMat::Wood);    // Snow courtyard crates
    SaltBox(*this, -760, -120, -640, 120, 0, 115, DeskWood, 5, ESaltMat::Wood);     // Fountain/planter box

    // Solid Brick building facade separating snow courtyard from office interior
    // Three wide entrances: North Garage (Y=1020..1460), Center Lobby (Y=-220..220), South Long Hall (Y=-1460..-1020)
    SaltBox(*this, -240, -1680, -120, -1460, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, -1020, -120, -220, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, 220, -120, 1020, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, 1460, -120, 1680, 0, 400, Brick, 0, ESaltMat::Brick);

    // Interior Office Drywall Partitions (ALL wallbangable Drywall — iconic cs_office gunplay!)
    // Main Corridor walls dividing North (Paper / Garage), Center (Cubicles / Conference), South (Projector / Long Hall)
    SaltBox(*this, 180, -560, 960, -515, 0, 360, Drywall, 0, ESaltMat::Drywall);    // South corridor drywall
    SaltBox(*this, 180, 515, 960, 560, 0, 360, Drywall, 0, ESaltMat::Drywall);      // North corridor drywall
    SaltBox(*this, 960, -1260, 1005, -860, 0, 360, Drywall, 0, ESaltMat::Drywall);  // Projector room wall (wallbangable!)
    SaltBox(*this, 960, 860, 1005, 1260, 0, 360, Drywall, 0, ESaltMat::Drywall);    // Paper room wall (wallbangable!)
    SaltBox(*this, 1540, -320, 1585, 320, 0, 360, Drywall, 0, ESaltMat::Drywall);   // T-Spawn center divider

    // Cubicle Farm, Paper Pallets & Conference Desks (wallbangable Wood & Drywall!)
    for (double X : {260.0, 680.0, 1180.0})
    {
        SaltBox(*this, X - 65, -180, X + 65, -60, 0, 108, DeskWood, 5, ESaltMat::Wood);
        SaltBox(*this, X - 65, 60, X + 65, 180, 0, 108, DeskWood, 5, ESaltMat::Wood);
    }
    SaltBox(*this, 420, -1160, 560, -980, 0, 112, DeskWood, 5, ESaltMat::Wood);     // Long Hall desks
    SaltBox(*this, 420, 980, 560, 1160, 0, 118, DeskWood, 5, ESaltMat::Wood);       // Paper pallets
    SaltBox(*this, 1560, -1020, 1700, -860, 0, 112, DeskWood, 5, ESaltMat::Wood);   // Projector table
    SaltBox(*this, 1620, 840, 1780, 1020, 0, 112, DeskWood, 5, ESaltMat::Wood);     // Back office desk

    // Hostage room beacons & warm overhead office lights
    Panel({1280, -760, 3}, {260, 260, 4}, HostageCol, 1.4f, false);
    Panel({1380, 720, 3}, {260, 260, 4}, HostageCol, 1.4f, false);
    SaltLamp(this, {580, 0, 320}, FLinearColor(1.f, .95f, .86f), 2800.f, 1300.f);
    SaltLamp(this, {1320, -760, 320}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);
    SaltLamp(this, {1380, 720, 320}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);

    SaltSky(this, FRotator(-32, 35, 0), FLinearColor(.88f, .93f, 1.f), 5.2f, FLinearColor(.78f, .84f, .92f), 0.016f);
    DressArena();
}
