#pragma once

#include "CoreMinimal.h"

// Owned by the front end. Downloading prepares a recipe for review. Only a
// separate Install call can publish it to this user's community directory.
struct MODARENA_API FModBrowser : public TSharedFromThis<FModBrowser>
{
    TArray<FString> Installed;
    FString Message;
    FString PendingId;
    bool Busy=false;
    void Refresh();
    void Fetch(const FString& Url);
    void Install();
    void Remove(const FString& Id);
    static bool Resolve(const FString& Id,FString& Ini,FString& Summary,FString& Error);

private:
    FString PendingRecipe;
    void Stage(const FString& Recipe);
#if WITH_DEV_AUTOMATION_TESTS
    friend class FModBrowserTest;
#endif
};
