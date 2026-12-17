#pragma once

#include "CoreMinimal.h"
#include "ArenaCommunityPlan.h"
#include "ArenaSlotArt.h"

// Owned by the front end. Downloading prepares a recipe for review. Only a
// separate Install call can publish it to this user's community directory.
struct MODARENA_API FModBrowser : public TSharedFromThis<FModBrowser>
{
    TArray<FString> Installed,Inactive;
    TMap<FString,FString> InactiveReasons;
    TSet<FString> Reviewable;
    bool Recovering=false;
    void ReviewInactive(const FString& Id);
    FString Message;
    FString PendingId;
    bool Busy=false,ReviewReady=true;
    TMap<FString,FString> Versions,Previous;
    TArray<FString> Details;
    TMap<int32,ArenaSlotArt::FRow> ArtReview;
    int32 Page=0;
    bool Updating=false,RollingBack=false;
    void ReviewPrevious(const FString& Id);
    void Cancel();
    void Refresh();
    void Fetch(const FString& Url);
    void Install();
    void Remove(const FString& Id);
#if WITH_EDITOR
    void StageTestRecipe(const FString& Text){ Stage(Text,TEXT("https://github.com/example/rules")); }
    bool ReplayCatalogUpdate();
    void ReplayDownload(const TArray<uint8>& Bytes);
    int32 LastResponse=0;
#endif
    // Use the unprefixed community ID. Resolve returns the optional peer pin
    // from the same verified revision as the rules, or clears it on failure.
    static bool Resolve(const FString& Id,FString& Ini,FString& Summary,FString& Error,FString* OutPin=nullptr,FArenaCommunityPlan* OutPlan=nullptr);
    static FString NetworkPin(const FString& Id,FArenaCommunityPlan* OutPlan=nullptr);

private:
    FString PendingRecipe,Source,Plan,Expected;
    void Receive(TArray<uint8>&& Bytes,bool Overflow,bool TransportOk,int32 Status,const FString& Origin);
    void Stage(const FString& Recipe,const FString& Origin=TEXT("local"),bool Rollback=false,bool Recover=false);
#if WITH_DEV_AUTOMATION_TESTS
    friend class FModBrowserTest;
#endif
};
