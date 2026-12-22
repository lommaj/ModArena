#include "ArenaAssetInventory.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

TArray<FArenaAssetEntry> ArenaAssetInventory::Collect()
{
    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
#if WITH_EDITOR
    // Standalone -game can reach the lobby before the editor's discovery pass ends.
    // Limit the wait to the game's own mount, including local template content.
    Registry.ScanPathsSynchronous({TEXT("/Game")});
#endif
    TArray<FAssetData> Assets;
    Registry.GetAssetsByPath(FName(TEXT("/Game")), Assets, true, true);
    TArray<FArenaAssetEntry> Result;
    Result.Reserve(Assets.Num());
    for (const FAssetData& Asset : Assets)
    {
        if (!Asset.IsValid() || Asset.IsRedirector()) continue;
        FString Folder = Asset.PackagePath.ToString();
        Folder.RemoveFromStart(TEXT("/Game/"));
        if (Folder == TEXT("/Game")) Folder = TEXT("Game");
        Result.Add({Asset.AssetName.ToString(), Asset.GetSoftObjectPath().ToString(),
                    Asset.AssetClassPath.GetAssetName().ToString(), MoveTemp(Folder)});
    }

    // The announcer reads staged, loose WAVs. They have no asset registry rows.
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir());
    TArray<FString> Clips;
    IFileManager::Get().FindFilesRecursive(Clips, *(Root / TEXT("Audio")), TEXT("*.wav"), true, false);
    for (FString& Path : Clips)
    {
        FPaths::NormalizeFilename(Path);
        if (!FPaths::MakePathRelativeTo(Path, *Root) || Path.StartsWith(TEXT("../"))) continue;
        Result.Add({FPaths::GetBaseFilename(Path), Path, TEXT("WAV"), FPaths::GetPath(Path)});
    }

    Result.Sort([](const FArenaAssetEntry& A, const FArenaAssetEntry& B)
    {
        const int32 Order = A.Name.Compare(B.Name, ESearchCase::IgnoreCase);
        return Order == 0 ? A.Path < B.Path : Order < 0;
    });
    return Result;
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAssetInventoryTest, "ModArena.Assets.Inventory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArenaAssetInventoryTest::RunTest(const FString&)
{
    const auto Entries = ArenaAssetInventory::Collect();
    TSet<FString> Objects, Files;
    TMap<FString, int32> Counts;
    for (const auto& Item : Entries)
    {
        TestFalse(TEXT("No duplicate objects"), Objects.Contains(Item.Path));
        Objects.Add(Item.Path);
        ++Counts.FindOrAdd(Item.Type);
        if (Item.Type == TEXT("WAV"))
            Files.Add(Item.Path);
        else
            Files.Add(FSoftObjectPath(Item.Path).GetLongPackageName().RightChop(6) + TEXT(".uasset"));
    }

    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir());
    TArray<FString> OnDisk;
    for (const TCHAR* Ext : {TEXT("*.uasset"), TEXT("*.wav")})
    {
        TArray<FString> Matches;
        IFileManager::Get().FindFilesRecursive(Matches, *Root, Ext, true, false);
        TestTrue(FString::Printf(TEXT("Discovered %s on disk"), Ext), !Matches.IsEmpty());
        OnDisk.Append(MoveTemp(Matches));
    }
    TestEqual(TEXT("Every content file represented"), Files.Num(), OnDisk.Num());
    for (FString& File : OnDisk)
    {
        FPaths::NormalizeFilename(File);
        FPaths::MakePathRelativeTo(File, *Root);
        if (!Files.Contains(File)) AddError(TEXT("Missing browser asset ") + File);
    }
    AddInfo(FString::Printf(TEXT("Browser inventory %d objects across %d files"), Entries.Num(), OnDisk.Num()));
    for (const auto& Pair : Counts)
        AddInfo(FString::Printf(TEXT("Browser class %s %d"), *Pair.Key, Pair.Value));
    return true;
}
#endif
