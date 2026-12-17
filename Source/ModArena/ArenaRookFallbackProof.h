#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
class USkeletalMesh;
class USkeletalMeshComponent;

namespace ArenaRookFallbackProof
{
    // Override the result of one fixture component's lookup, never the asset cache.
    USkeletalMesh* Candidate(const USkeletalMeshComponent* Body,const TCHAR* Package,USkeletalMesh* Loaded);
}
#endif
