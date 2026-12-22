#pragma once

#include "CoreMinimal.h"

// Keep only metadata here. The preview owns any loaded object for the selected row.
struct FArenaAssetEntry
{
    FString Name;
    FString Path;  // Soft object path, or a content-relative path for loose audio
    FString Type;
    FString Folder;
};

namespace ArenaAssetInventory
{
    TArray<FArenaAssetEntry> Collect();
}
