#pragma once
#include "CoreMinimal.h"

namespace SaltMap
{
bool IsSaltLayout(const FString& Layout);
bool IsHostageMap(const FString& Layout);
FVector Start(const FString& Layout, int32 Side, int32 Slot);
const TArray<TArray<FVector>>& CisternRoutes();
FVector Site(const FString& Layout, int32 Index);
double SiteRadius(const FString& Layout);
FVector HostageStart(const FString& Layout, int32 Index);
FVector RescueZone(const FString& Layout);
FVector2D RadarBounds(const FString& Layout);
}
