#pragma once

#include "CoreMinimal.h"
#include "ArenaAssetInventory.h"

class SWidget;
class UWorld;

namespace ArenaAssetBrowser
{
    TSharedRef<SWidget> Create(UWorld* World, TArray<FArenaAssetEntry> Entries,
        FSimpleDelegate OnClose, const FString& InitialPath = FString());
}

#if !UE_BUILD_SHIPPING
// Review hooks accept only the root widget returned by Create.
namespace ArenaAssetBrowser
{
    bool SelectForReview(const TSharedRef<SWidget>& Browser, const FString& Path, bool bSpin);
    FString SelectedPath(const TSharedRef<SWidget>& Browser);
    bool IsSpinning(const TSharedRef<SWidget>& Browser);
}
#endif
