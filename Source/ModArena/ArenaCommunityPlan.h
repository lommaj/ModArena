#pragma once
#include "CoreMinimal.h"

// Frozen alongside the resolved numeric rules. Network fingerprints exclude
// local origin and history. Receipt digests never appear in login options.
struct MODARENA_API FArenaCommunityPlan
{
    struct FPackage
    {
        FString Identity,Peer,Receipt;
    };
    TArray<FPackage> Packages;

    FString ParentPins() const;
    FString Mismatch(const FString& OfferedParents) const;
    static bool IsMismatch(const FString& Message);
    static bool HostRequested(const TCHAR* Args);
    bool MatchesHost(const TCHAR* Args) const;
};
