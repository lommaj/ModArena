#include "SaltClassicMaps.h"
#include "Saltworks.h"
#include "Maps/SaltMapCommon.h"
#include "Maps/BlockPlan.h"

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
        return Side == 0 ? SaltMapCommon::FortPoint(390,930,700)+FVector(Row,Offset,0) : SaltMapCommon::FortPoint(595,185,-86)+FVector(-Row,Offset,0);
    if (Layout == TEXT("Inferno"))
        return Side == 0 ? FVector(-3500.0 + Row, 900.0 + Offset, 92.0) : FVector(3600.0 - Row, -550.0 + Offset, 92.0);
    if (Layout == TEXT("Nuke"))
        return Side == 0 ? FVector(-3900.0 + Row, Offset, 92.0) : FVector(3600.0 - Row, Offset, 92.0);
    if (Layout == TEXT("Office"))
        return Side == 0 ? FVector(-2750.0 + Row, 1250.0 + Offset, 92.0) : FVector(2600.0 - Row, -300.0 + Offset, 284.0);
    return Saltworks::Start(Side, Slot);
}

FVector Site(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Saltworks")) return Saltworks::Site(Index);
    if (Layout == TEXT("DustII"))
        return Index == 0 ? SaltMapCommon::FortPoint(822,189,510) : SaltMapCommon::FortPoint(219,172,220);
    if (Layout == TEXT("Inferno"))
        return Index == 0 ? FVector(2250.0, 1300.0, 0.0) : FVector(1750.0, -1900.0, 48.0);
    if (Layout == TEXT("Nuke"))
        return Index == 0 ? FVector(500.0, -250.0, 0.0) : FVector(500.0, -250.0, -432.0);
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1900.0, -1050.0, 192.0) : FVector(2850.0, 720.0, 192.0);
    return Saltworks::Site(Index);
}

double SiteRadius(const FString& Layout)
{
    if(Layout==TEXT("DustII")) return 212.;
    if(Layout==TEXT("Inferno") || Layout==TEXT("Nuke")) return 340.;
    return Layout == TEXT("Saltworks") ? Saltworks::SiteRadius : 390.0;
}

FVector HostageStart(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1900.0, -1050.0, 284.0) : FVector(2850.0, 720.0, 284.0);
    return Index == 0 ? Site(Layout, 0) + FVector(0, 0, 92.0) : Site(Layout, 1) + FVector(0, 0, 92.0);
}

FVector RescueZone(const FString& Layout)
{
    if (Layout == TEXT("Office")) return FVector(-2750.0, 1250.0, 0.0);
    return Start(Layout, 0, 0) - FVector(0, 0, 92.0);
}

FVector2D RadarBounds(const FString& Layout)
{
    if (Layout == TEXT("Saltworks")) return FVector2D(2100.0, 1650.0);
    if (Layout == TEXT("DustII")) return FVector2D(7344.0, 7344.0);
    if (Layout == TEXT("Inferno")) return FVector2D(4200.0, 4200.0);
    if (Layout == TEXT("Nuke")) return FVector2D(4800.0, 4800.0);
    if (Layout == TEXT("Office")) return FVector2D(3300.0, 3300.0);
    return FVector2D(2200.0, 1700.0);
}
}

// ============================================================================
// Overhead coordinates on the 1024-square CS:GO radar frame. East is +Y,
// north is +X. Heights in centimetres follow the CS:GO floor levels.
const TArray<TArray<FVector>>* SaltMap::Routes(const FString& Layout)
{
    return Layout==TEXT("DustII")?&CisternRoutes():Layout==TEXT("Inferno")?&InfernoRoutes():Layout==TEXT("Nuke")?&NukeRoutes():BlockPlan::Find(Layout)?&BlockPlan::Find(Layout)->Lanes:nullptr;
}

bool SaltMap::Stacked(const FString& Layout) { return Layout==TEXT("Nuke"); }

const SaltMap::FSaltLadder* SaltMap::LadderAt(const FString& Layout,const FVector& Centre,double Feet)
{
    const auto* Plan=BlockPlan::Find(Layout);
    if(!Plan && !Stacked(Layout)) return nullptr;
    for(const auto& L:Plan?Plan->Ladders:NukeLadders()){
        const FVector D=Centre-L.Foot;
        const double Away=D|L.Out, Side=FMath::Abs(D.X*L.Out.Y-D.Y*L.Out.X);
        if(Away>0. && Away<80. && Side<L.Half && Feet>L.Foot.Z-8. && Feet<L.Top+45.) return &L;
    }
    return nullptr;
}

const TArray<FVector>& SaltMap::Detour(const FString& Layout,int32 Taste)
{
    static const TArray<FVector> None;
    // hut and trophy open to all; then squeaky and radio; then the yard, main and secret
    static const TArray<FVector> Lists[]={{},{{-620,-70,0},{-540,-1390,0}},{{-620,-70,0},{-620,360,0},{-340,-1700,0}}};
    return Stacked(Layout)?Lists[((Taste%3)+3)%3]:None;
}

const TArray<TArray<FVector>>& SaltMap::CisternRoutes()
{
    static const TArray<TArray<FVector>> Lanes=[]{
        TArray<TArray<FVector>> Result;
        auto Path=[&](TArray<FVector> Line){
            for(auto& P:Line) P=SaltMapCommon::FortPoint(P.X,P.Y,P.Z);
            Result.Add(MoveTemp(Line));
        };
        // T spawn down the ramp, across the yard, through upper tunnels to B
        Path({{390,930,608},{250,915,608},{122.5,905,608},{122.5,880,608},{122.5,765,220},{186,660,220},
              {186,636,220},{186,618,313},{186,545,313},{186,486.5,313},{112.5,478,313},
              {112.5,335,313},{112.5,319,220},{124,250,220},{205,232,220},{219,172,220}});
        // Tunnel stairs into lower tunnels and out beside the mid doors
        Path({{186,486.5,313},{268,486.5,313},{301,486.5,102},{316,486.5,102},{316,470,102},
              {316,434,-129},{330,411,-129},{437,411,-129},{449,411,-178},{468,411,-178}});
        // T spawn to top mid, mid doors and CT spawn
        Path({{390,930,608},{440,930,608},{570,930,215},{600,900,215},{625,855,215},{625,690,215},
              {600,650,215},{522,650,215},{475,650,215},{475,560,215},{475,438,-178},{468,411,-178},
              {468,368,-178},{468,330,-178},{468,250,-178},{595,250,-178},{595,185,-178}});
        // CT up to the B doors
        Path({{468,250,-178},{408,236,-178},{308,236,220},{261,235.5,220},{205,232,220}});
        // Catwalk stays level, then stairs climb to short and A
        Path({{522,650,215},{522,560,215},{522,440,215},{535,408,215},{605,408,215},{635,398,215},
              {635,372,215},{635,326,510},{645,300,510},{650,240,510},{650,145,510},{740,150,510},
              {820,140,510},{822,189,510}});
        // Outside Long, north through both doors, right onto Long and up the ramp
        Path({{625,690,215},{707.5,695,215},{707.5,668,215},{698,640,215},{696,588,215},{707.5,561,215},
              {707.5,530,215},{750,520,215},{840,510,215},{880,480,215},{880,400,215},{889.5,250,215},
              {889.5,222,215},{889.5,100,594},{889.5,75,594},{820.5,75,594},{820.5,98,594},
              {820.5,112,510},{820,140,510}});
        // Lower level passes under the short bridge at the same XY.
        Path({{595,250,-178},{672,245,-178},{788,245,215},{889.5,250,215}});
        Path({{880,480,215},{885,560,215},{885,664,-353},{885,682,-353}});
        return Result;
    }();
    return Lanes;
}

// Salt classic map builders have been split into Source/ModArena/Maps/Salt*.cpp
// Shared helpers live in Source/ModArena/Maps/SaltMapCommon.h
