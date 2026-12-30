#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

// Inferno, 8400 x 5700 cm. Banana leaves the attackers' left for B in the north,
// mid runs east to short and the arch, second mid climbs to the flats and balcony over A.
// Every street is cut out of one block by the plan, so buildings cannot leave a gap.
namespace InfernoPlan
{
enum class EPart : uint8 { House, Street, Deck, Lintel, Crate, Dark, Stone, Tin, Plaster };
struct FBlock { double X0, Y0, X1, Y1, Z0, Z1; EPart Part; };
struct FSlope { bool bEast; double From, To, Across, Width, FromZ, ToZ; };
struct FCorner { double X, Y, Long, Deep; };
#include "Maps/InfernoPlan.inl"
}

const TArray<TArray<FVector>>& SaltMap::InfernoRoutes() { return InfernoPlan::Lanes; }

void AArenaState::BuildInferno()
{
    using namespace SaltMapCommon;
    using namespace InfernoPlan;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Inferno"), 0, 0);

    struct FLook { FLinearColor Tint; int32 Kind; ESaltMat Mat; };
    auto Look = [](EPart Part) -> FLook
    {
        switch (Part)
        {
        case EPart::House: return {{1.16f, .98f, .76f}, 0, ESaltMat::Brick};
        case EPart::Street: return {{.90f, .74f, .56f}, 0, ESaltMat::Brick};
        case EPart::Deck: return {{.80f, .62f, .46f}, 0, ESaltMat::Brick};
        case EPart::Lintel: return {{1.02f, .84f, .64f}, 0, ESaltMat::Brick};
        case EPart::Crate: return {{1.02f, .74f, .42f}, 5, ESaltMat::Wood};
        case EPart::Dark: return {{.76f, .52f, .28f}, 5, ESaltMat::Wood};
        case EPart::Stone: return {{1.18f, 1.f, .78f}, 0, ESaltMat::Sandstone};
        case EPart::Tin: return {{.42f, .45f, .50f}, 1, ESaltMat::Metal};
        default: return {{1.24f, 1.08f, .86f}, 0, ESaltMat::Drywall};
        }
    };
    for (const FBlock& B : Blocks)
    {
        const FLook L = Look(B.Part);
        SaltBox(*this, B.X0, B.Y0, B.X1, B.Y1, B.Z0, B.Z1, L.Tint, L.Kind, L.Mat);
    }
    const FLook Street = Look(EPart::Street), House = Look(EPart::House);
    for (const FSlope& R : Slopes)
    {
        if (R.bEast) SaltRampX(*this, R.From, R.To, R.Across, R.Width, R.FromZ, R.ToZ, Street.Tint, 0);
        else SaltRampY(*this, R.Across, R.From, R.To, R.Width, R.FromZ, R.ToZ, Street.Tint, 0);
    }
    for (const FCorner& C : Corners)
        if (auto* Turn = Surface({C.X, C.Y, 290.}, {C.Long, C.Deep, 820.}, House.Tint, 0, true))
        {
            Turn->SetWorldRotation(FRotator(0, 45, 0));
            TagSaltSurface(Turn, ESaltMat::Brick);
        }

    const FVector A = SaltMap::Site(TEXT("Inferno"), 0), B = SaltMap::Site(TEXT("Inferno"), 1);
    Panel(A + FVector(0, 0, 2), {460, 460, 3}, {.86f, .52f, .22f}, .12f, false);
    Panel(B + FVector(0, 0, 2), {460, 460, 3}, {.88f, .64f, .28f}, .12f, false);

    const FLinearColor Warm(1.f, .84f, .60f);
    SaltLamp(this, {-125, 1065, 330}, Warm, 2400.f, 900.f);    // boiler
    SaltLamp(this, {200, 1950, 360}, Warm, 2800.f, 1000.f);    // flats, hall
    SaltLamp(this, {1000, 2025, 360}, Warm, 2800.f, 1000.f);   // flats, back room
    SaltLamp(this, {1600, -835, 300}, Warm, 2800.f, 1000.f);   // library
    SaltLamp(this, {-1000, 1190, 250}, Warm, 2000.f, 900.f);   // cut from mid to second mid

    SaltSky(this, FRotator(-42, -48, 0), FLinearColor(1.f, .88f, .72f), 7.2f, FLinearColor(.94f, .76f, .58f), 0.012f);
    DressArena();
}
