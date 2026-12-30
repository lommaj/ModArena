#pragma once
#include "CoreMinimal.h"

namespace SaltMap
{
bool IsSaltLayout(const FString& Layout);
bool IsHostageMap(const FString& Layout);
FVector Start(const FString& Layout, int32 Side, int32 Slot);
const TArray<TArray<FVector>>& CisternRoutes();
const TArray<TArray<FVector>>& InfernoRoutes();
const TArray<TArray<FVector>>& NukeRoutes();
// A ladder on a wall. Foot lies on the wall's face, Out points away from the wall, Top is the height of the ledge above.
struct FSaltLadder { FVector Foot, Out; double Half, Top; };
const TArray<FSaltLadder>& NukeLadders();
const FSaltLadder* LadderAt(const FString& Layout, const FVector& Centre, double Feet);   // null: not on a ladder
bool Stacked(const FString& Layout);                                                       // two playable levels, one above the other
constexpr double LevelSplit = -200.0;                                                      // height between Nuke's levels
const TArray<FVector>& Detour(const FString& Layout, int32 Taste);                          // doors a bot stays away from, so a team spreads out
const TArray<TArray<FVector>>* Routes(const FString& Layout);   // null: the map has no list of its own
FVector Site(const FString& Layout, int32 Index);
double SiteRadius(const FString& Layout);
FVector HostageStart(const FString& Layout, int32 Index);
FVector RescueZone(const FString& Layout);
FVector2D RadarBounds(const FString& Layout);
}
