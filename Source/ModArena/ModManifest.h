#pragma once

#include "CoreMinimal.h"

// Read only local numeric profiles. Outputs are empty on any resolution error.
struct MODARENA_API FModManifest
{
    static bool Resolve(const FString& Profile, FString& OutIni, FString& OutSummary, FString& OutError,FString* OutCommunityPin=nullptr);
};
