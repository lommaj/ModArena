#pragma once

#include "CoreMinimal.h"

namespace Saltworks
{
inline constexpr float SiteRadius=180.f;
inline constexpr int32 Slots=8;

// The same clearance-tested objective lanes used by the map survey.
void VisitRoutes(TFunctionRef<void(const TArray<FVector>&)> Connect);

// Team-local slot. The spawn includes capsule elevation, the site is at grade.
inline FVector Start(int32 Team,int32 Slot)
{
    constexpr double Offset[Slots]={0,130,-130,260,-260,390,-390,520};
    return (Team==0?FVector(-3730,430,92):FVector(3650,-610,92))
        +FVector(0,Offset[FMath::Max(0,Slot)%Slots],0);
}

inline FVector Site(int32 Index)
{
    return Index==0?FVector(2030,-1790,0):FVector(830,1820,0);
}
}
