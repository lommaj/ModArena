#include "SaltClassicMaps.h"
#include "Saltworks.h"
#include "Maps/SaltMapCommon.h"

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
        return Side == 0 ? SaltMapCommon::FortPoint(505,949,527)+FVector(Row,Offset,0) : SaltMapCommon::FortPoint(550,260,42)+FVector(-Row,Offset,0);
    if (Layout == TEXT("Inferno"))
        return Side == 0 ? FVector(-3020.0 + Row, -260.0 + Offset, 92.0) : FVector(2940.0 - Row, 120.0 + Offset, 92.0);
    if (Layout == TEXT("Nuke"))
        return Side == 0 ? FVector(-2780.0 + Row, -260.0 + Offset, 92.0) : FVector(2780.0 - Row, -40.0 + Offset, 92.0);
    if (Layout == TEXT("Office"))
        return Side == 0 ? FVector(-2580.0 + Row, -80.0 + Offset, 92.0) : FVector(2580.0 - Row, 180.0 + Offset, 284.0);
    return Saltworks::Start(Side, Slot);
}

FVector Site(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Saltworks")) return Saltworks::Site(Index);
    if (Layout == TEXT("DustII"))
        return Index == 0 ? SaltMapCommon::FortPoint(818,206,495) : SaltMapCommon::FortPoint(205,156,220);
    if (Layout == TEXT("Inferno"))
        return Index == 0 ? FVector(1620.0, -1120.0, 0.0) : FVector(1440.0, 1460.0, 48.0);
    if (Layout == TEXT("Nuke"))
        return Index == 0 ? FVector(620.0, -300.0, 260.0) : FVector(620.0, 120.0, 0.0);
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1880.0, -1520.0, 192.0) : FVector(1920.0, 1340.0, 192.0);
    return Saltworks::Site(Index);
}

double SiteRadius(const FString& Layout)
{
    if(Layout==TEXT("DustII")) return 212.;
    return Layout == TEXT("Saltworks") ? Saltworks::SiteRadius : 390.0;
}

FVector HostageStart(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1880.0, -1520.0, 284.0) : FVector(1920.0, 1340.0, 284.0);
    return Index == 0 ? Site(Layout, 0) + FVector(0, 0, 92.0) : Site(Layout, 1) + FVector(0, 0, 92.0);
}

FVector RescueZone(const FString& Layout)
{
    if (Layout == TEXT("Office")) return FVector(-2520.0, -80.0, 0.0);
    return Start(Layout, 0, 0) - FVector(0, 0, 92.0);
}

FVector2D RadarBounds(const FString& Layout)
{
    if (Layout == TEXT("Saltworks")) return FVector2D(2100.0, 1650.0);
    if (Layout == TEXT("DustII")) return FVector2D(7344.0, 7344.0);
    if (Layout == TEXT("Inferno")) return FVector2D(3400.0, 2600.0);
    if (Layout == TEXT("Nuke")) return FVector2D(3200.0, 2500.0);
    if (Layout == TEXT("Office")) return FVector2D(3100.0, 2300.0);
    return FVector2D(2200.0, 1700.0);
}
}

// ============================================================================
// Survey coordinates on the supplied 1024-square overhead. East is +Y,
// north is +X. Heights in centimetres are estimates from the ground views.
const TArray<TArray<FVector>>& SaltMap::CisternRoutes()
{
    static const TArray<TArray<FVector>> Lanes=[]{
        TArray<TArray<FVector>> Result;
        auto Path=[&](TArray<FVector> Line){
            for(auto& P:Line) P=SaltMapCommon::FortPoint(P.X,P.Y,P.Z);
            Result.Add(MoveTemp(Line));
        };
        // Spawn, outer terrace, upper tunnel and B
        Path({{505,949,435},{420,949,435},{338,949,220},{228,949,220},{180,877,220},
              {180,755,220},{178,655,220},{178,510,220},{126,510,220},{126,397,220},
              {175,392,220},{214,348,220},{201,267,220},{205,156,220}});
        // Stair landing from upper tunnels down to lower mid
        Path({{178,510,220},{275,510,220},{305,510,220},{305,481,85},{305,452,-50},
              {328,440,-50},{408,440,-50},{461,440,-50}});
        // Suicide, middle doors, B cross and defender start
        Path({{505,949,435},{456,878,435},{456,713,435},{461,632,345},
              {461,596,345},{461,440,-50},{461,344,-50},{455,260,-50},{550,260,-50}});
        Path({{455,260,-50},{407,260,-50},{267,260,220},{201,267,220}});
        // Top mid into short, rising steps and the high side of A
        Path({{505,949,435},{624,889,435},{624,695,435},{616,685,435},{520,657,345},
              {513,652,345},{513,604,345},{525,549,345},{525,438,345},{641,438,345},
              {641,402,345},{641,340,495},{641,260,495},{641,186,495},{737,185,495},{818,206,495}});
        Path({{461,596,345},{513,604,345}});
        // Outer and inner long doors, corner, long road and A ramp
        Path({{624,695,435},{640,695,435},{708,695,215},{720,677,215},{720,619,215},{694,613,215},{684,538,215},{718,538,215},
              {778,538,215},{814,526,215},{878,526,215},{878,449,215},{878,329,215},{878,255,215},
              {878,232,215},{878,136,495},{878,104,495},{808,104,495},{818,206,495}});
        // Lower level passes under the short bridge at the same XY.
        Path({{550,260,-50},{641,260,-50},{700,260,-50},{846,260,215},{878,255,215}});
        Path({{878,526,215},{890,566,215},{890,640,-32},{890,677,-32}});
        return Result;
    }();
    return Lanes;
}

// Salt classic map builders have been split into Source/ModArena/Maps/Salt*.cpp
// Shared helpers live in Source/ModArena/Maps/SaltMapCommon.h
