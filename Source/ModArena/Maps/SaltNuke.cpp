#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"
#include "Components/TextRenderComponent.h"

// Nuke, two levels cut out of one solid block by the plan, so no wall, floor or ceiling can leave a gap.
// Upper level (floor 0): attackers' start, lobby, hut, squeaky, A, heaven, yard, defenders' start.
// Lower level (floor -432): B straight under A, the ramp's foot, control, decon, tunnels.
// Upper walls are warm and lower walls are blue, so a player always knows the level. Thin yellow metal lets bullets through.
namespace NukePlan
{
enum class EPart : uint8 { House, Street, Low, LowFloor, Crate, Dark, Load, Tin, Plaster };
struct FBlock { double X0, Y0, X1, Y1, Z0, Z1; EPart Part; };
struct FSlope { bool bEast; double From, To, Across, Width, FromZ, ToZ, Base; };
using SaltMap::FSaltLadder;
#include "Maps/NukePlan.inl"
}

const TArray<TArray<FVector>>& SaltMap::NukeRoutes() { return NukePlan::Lanes; }
const TArray<SaltMap::FSaltLadder>& SaltMap::NukeLadders() { return NukePlan::Ladders; }

void AArenaState::BuildNuke()
{
    using namespace SaltMapCommon;
    using namespace NukePlan;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Nuke"), 0, 0);

    struct FLook { FLinearColor Tint; int32 Kind; ESaltMat Mat; };
    auto Look = [](EPart Part) -> FLook
    {
        switch (Part)
        {
        case EPart::House: return {{1.16f, .92f, .70f}, 0, ESaltMat::Brick};
        case EPart::Street: return {{.80f, .74f, .66f}, 0, ESaltMat::Brick};
        case EPart::Low: return {{.50f, .74f, .98f}, 0, ESaltMat::Brick};
        case EPart::LowFloor: return {{.52f, .60f, .68f}, 0, ESaltMat::Brick};
        case EPart::Crate: return {{1.02f, .74f, .42f}, 5, ESaltMat::Wood};
        case EPart::Dark: return {{.76f, .52f, .28f}, 5, ESaltMat::Wood};
        case EPart::Load: return {{.46f, .50f, .46f}, 0, ESaltMat::Brick};
        case EPart::Tin: return {{1.30f, 1.02f, .20f}, 1, ESaltMat::Metal};
        default: return {{1.24f, 1.08f, .86f}, 0, ESaltMat::Drywall};
        }
    };
    for (const FBlock& B : Blocks)
    {
        const FLook L = Look(B.Part);
        SaltBox(*this, B.X0, B.Y0, B.X1, B.Y1, B.Z0, B.Z1, L.Tint, L.Kind, L.Mat);
    }
    // The engine can miss a face within a hair of its edge, so a shot along a joint could slip in. This core lies 3 cm
    // inside the visible blocks and is split elsewhere. It is never seen.
    for (const FBlock& B : Core)
        if (auto* C = SaltBox(*this, B.X0, B.Y0, B.X1, B.Y1, B.Z0, B.Z1, FLinearColor::White, 0, ESaltMat::Brick))
        {
            C->SetVisibility(false);
            C->SetCastShadow(false);
            C->SetAffectDistanceFieldLighting(false);
            C->ComponentTags.Add(TEXT("NukeCore"));
        }
    for (const FSlope& R : Slopes)
    {
        const FLook L = Look(EPart::Street);
        const FVector A = R.bEast ? FVector(R.From, R.Across, R.FromZ) : FVector(R.Across, R.From, R.FromZ);
        const FVector D = R.bEast ? FVector(R.To - R.From, 0, R.ToZ - R.FromZ) : FVector(0, R.To - R.From, R.ToZ - R.FromZ);
        const FRotator Tilt = D.Rotation();
        if (auto* Deck = Surface(A + D * .5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), R.Width, 40}, L.Tint, L.Kind, true))
        {
            Deck->SetWorldRotation(Tilt);
            TagSaltSurface(Deck, ESaltMat::Brick);
        }
        for (int32 I = 0; I < 10; ++I)       // filling under the slope
        {
            const double Top = FMath::Min(FMath::Lerp(R.FromZ, R.ToZ, I / 10.), FMath::Lerp(R.FromZ, R.ToZ, (I + 1) / 10.)) - 6.;
            if (Top < R.Base + 4.) continue;
            const double U = FMath::Lerp(R.From, R.To, I / 10.), V = FMath::Lerp(R.From, R.To, (I + 1) / 10.), H = R.Width * .5 - 3.;
            if (R.bEast) SaltBox(*this, FMath::Min(U, V), R.Across - H, FMath::Max(U, V), R.Across + H, R.Base, Top, L.Tint, L.Kind, L.Mat);
            else SaltBox(*this, R.Across - H, FMath::Min(U, V), R.Across + H, FMath::Max(U, V), R.Base, Top, L.Tint, L.Kind, L.Mat);
        }
    }
    for (int32 I = 0; I < UE_ARRAY_COUNT(Turned); ++I)
    {
        const FBlock& B = Turned[I];
        const FLook L = Look(B.Part);
        if (auto* Silo = SaltBox(*this, B.X0, B.Y0, B.X1, B.Y1, B.Z0, B.Z1, L.Tint, L.Kind, L.Mat); Silo && I % 2) Silo->SetWorldRotation(FRotator(0, 45, 0));
    }

    const FLinearColor Orange(1.f, .42f, .08f), Blue(.10f, .52f, 1.f);
    const FVector A = SaltMap::Site(TEXT("Nuke"), 0), B = SaltMap::Site(TEXT("Nuke"), 1);
    Panel(A + FVector(0, 0, 2), {460, 460, 3}, Orange, .12f, false);
    Panel(B + FVector(0, 0, 2), {460, 460, 3}, Blue, .12f, false);

    // Ladders: rails and rungs to look at. The climbing itself belongs to the movement code.
    for (const FSaltLadder& L : Ladders)
    {
        const FVector Side(-L.Out.Y, L.Out.X, 0), Mid = L.Foot + L.Out * 7.;
        const double H = L.Top - L.Foot.Z;
        auto Bar = [&](const FVector& At, double Wide, double High)
        {
            if (auto* P = Panel(At, FVector(FMath::Abs(Side.X) * Wide + FMath::Abs(L.Out.X) * 6., FMath::Abs(Side.Y) * Wide + FMath::Abs(L.Out.Y) * 6., High), FLinearColor(1.f, .22f, .06f), .25f, false))
                P->SetCastShadow(false);
        };
        for (double K : {-1., 1.}) Bar(Mid + Side * K * 32. + FVector(0, 0, H * .5), 6., H);
        for (double Z = 26.; Z < H - 6.; Z += 32.) Bar(Mid + FVector(0, 0, Z), 58., 5.);
    }

    if (GetNetMode() != NM_DedicatedServer)
    {
        struct FSign { FVector At; double Yaw; const TCHAR* Words; bool bUpper; };
        static const FSign Signs[] = {
            {{-1702, -120, 290}, 180, TEXT("LOBBY  -  A"), true}, {{-1702, 500, 290}, 180, TEXT("YARD  >"), true},
            {{-562, -70, 265}, 180, TEXT("A  HUT"), true}, {{-562, 360, 265}, 180, TEXT("SQUEAKY  -  A"), true},
            {{-1410, -898, 265}, 90, TEXT("RADIO  -  B  DOWN"), true}, {{-770, -898, 265}, 90, TEXT("TROPHY  -  B  DOWN"), true},
            {{-562, -1850, 265}, 180, TEXT("RAMP  -  B  DOWN"), true}, {{-602, -1390, 265}, 180, TEXT("RAMP  -  B  DOWN"), true},
            {{1298, -1700, 60}, 180, TEXT("B  >"), false}, {{1000, 1002, 340}, 90, TEXT("MAIN  -  A"), true},
            {{2200, 1002, 265}, 90, TEXT("MINI  -  A"), true}, {{1620, 2362, 250}, 90, TEXT("SECRET  -  B  DOWN"), true},
            {{500, -898, 470}, 90, TEXT("A   UPPER LEVEL"), true}, {{500, 498, 470}, -90, TEXT("A   UPPER LEVEL"), true},
            {{-518, -70, 470}, 0, TEXT("A   UPPER LEVEL"), true}, {{1498, 150, 265}, 180, TEXT("DEFENDERS"), true}, {{1498, -630, 265}, 180, TEXT("DEFENDERS"), true},
            {{1542, -630, 265}, 0, TEXT("A"), true}, {{1542, 150, 265}, 0, TEXT("A"), true}, {{2200, 498, 265}, -90, TEXT("HEAVEN  -  YARD"), true},
            {{1850, -898, 265}, 90, TEXT("CONTROL  -  B  DOWN"), true}, {{2442, -520, 290}, 0, TEXT("A"), true}, {{2442, 260, 290}, 0, TEXT("A"), true},
            {{2442, -1150, 290}, 0, TEXT("CONTROL  -  B"), true}, {{3000, 898, 290}, -90, TEXT("GARAGE  -  YARD"), true}, {{1542, -1230, 265}, 0, TEXT("RAMP"), true},
            {{770, 260, 170}, -90, TEXT("VENT"), true}, {{1178, 225, 345}, 180, TEXT("HEAVEN  UP  >"), true}, {{1458, 1900, 200}, 180, TEXT("SECRET  -  B  DOWN  >"), true}, {{1782, 1900, 200}, 0, TEXT("<  SECRET  -  B  DOWN"), true},
            {{500, -898, -120}, 90, TEXT("B   LOWER LEVEL"), false}, {{220, 498, -120}, -90, TEXT("TUNNELS  -  SECRET  UP"), false},
            {{-518, -100, -120}, 0, TEXT("B   LOWER LEVEL"), false}, {{1498, -230, -120}, 180, TEXT("DECON"), false}, {{1050, -898, -120}, 90, TEXT("RAMP  UP"), false},
            {{1050, -1402, -160}, -90, TEXT("B"), false}, {{1298, -1870, -160}, 180, TEXT("CONTROL"), false}, {{1542, -230, -175}, 0, TEXT("B"), false},
            {{1620, 1062, -175}, 90, TEXT("B  -  DECON"), false}, {{1738, 1180, -270}, 180, TEXT("SECRET  UP  >"), false}, {{220, 1062, -175}, 90, TEXT("B"), false},
            {{1342, -1870, -175}, 0, TEXT("RAMP"), false}, {{1700, -1502, -175}, -90, TEXT("B"), false}, {{2050, -2558, -240}, 90, TEXT("B   LOWER LEVEL"), false}};
        for (const FSign& G : Signs)
        {
            const FVector Out = FRotator(0, G.Yaw, 0).Vector(), Side(-Out.Y, Out.X, 0);
            const double Wide = 34. + FCString::Strlen(G.Words) * 21., High = 46.;
            Panel(G.At + Out * 2., {FMath::Abs(Side.X) * Wide + FMath::Abs(Out.X) * 4., FMath::Abs(Side.Y) * Wide + FMath::Abs(Out.Y) * 4., High}, G.bUpper ? Orange : Blue, .35f, false);
            auto* T = NewObject<UTextRenderComponent>(this);
            T->SetWorldLocationAndRotation(G.At + Out * 5., FRotator(0, G.Yaw, 0));
            T->SetHorizontalAlignment(EHTA_Center);
            T->SetVerticalAlignment(EVRTA_TextCenter);
            T->SetWorldSize(36);
            T->SetText(FText::FromString(G.Words));
            T->SetTextRenderColor(FColor::Black);
            T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            T->SetCastShadow(false);
            T->RegisterComponent();
        }
    }

    const FLinearColor Warm(1.f, .84f, .60f), Cold(.62f, .84f, 1.f);
    for (const FVector& P : {FVector(-1350, -500, 270), FVector(-850, 150, 270), FVector(-1330, -1400, 270), FVector(-1100, -1850, 270), FVector(-770, -1400, 270), FVector(-340, -1500, 270),
             FVector(500, -1250, 270), FVector(100, -300, 500), FVector(900, -300, 500), FVector(1000, 750, 270), FVector(1950, -500, 270), FVector(1950, 200, 270), FVector(1950, -1150, 270), FVector(2200, 650, 400), FVector(1340, 620, 520), FVector(3000, 1400, 270), FVector(-300, -70, 200)})
        SaltLamp(this, P, Warm, 3200.f, 1300.f);
    for (const FVector& P : {FVector(-150, -400, -70), FVector(500, 100, -70), FVector(1150, -400, -70), FVector(1050, -1200, -215), FVector(1000, -1700, 60), FVector(1600, -2200, -215), FVector(1620, -1700, -215), FVector(2080, -2300, -215), FVector(1700, -1100, -215),
             FVector(1770, -300, -215), FVector(1640, 700, -215), FVector(1620, 1300, -215), FVector(900, 1180, -215), FVector(220, 900, -215), FVector(1620, 1800, -40)})
        SaltLamp(this, P, Cold, 3200.f, 1200.f);

    SaltSky(this, FRotator(-42, -56, 0), FLinearColor(1.f, .90f, .76f), 7.f, FLinearColor(.90f, .78f, .62f), 0.010f);
    DressArena();
}
