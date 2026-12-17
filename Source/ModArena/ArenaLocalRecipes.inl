// Only names discovered under these two roots reach the file reader.
// A local recipe is copied into the same managed store as pasted JSON.
namespace CommunityProfiles
{
static FString LocalFolder(bool Example)
{
    if(Example){
#if WITH_EDITOR
        return FPaths::ProjectDir()/TEXT("Mods/Fixtures");
#else
        return FPaths::RootDir()/TEXT("Examples");
#endif
    }
#if WITH_DEV_AUTOMATION_TESTS
    if(!TestFolder.IsEmpty()) return TestFolder/TEXT("ModInbox");
#endif
    return FPaths::ProjectSavedDir()/TEXT("ModInbox");
}

static bool ReadLocalRecipe(const FLocalRecipeFile& Entry,FString& Text)
{
    if(!SafeId(Entry.Id) || (!Entry.Name.Equals(Entry.Id+Suffix,ESearchCase::CaseSensitive) &&
        !Entry.Name.Equals(Entry.Id+TEXT(".json"),ESearchCase::CaseSensitive))) return false;
    const FString Root=LocalFolder(Entry.Example);
    return !IFileManager::Get().IsSymlink(*Root) && LoadBounded(Root/Entry.Name,Text,MaxBytes);
}

static void ListLocalFiles(TArray<FLocalRecipeFile>& RecipeFiles,bool Example)
{
    const FString Root=LocalFolder(Example);
    auto& Manager=IFileManager::Get();
    if(Manager.IsSymlink(*Root)) return;
    TArray<FString> Names;
#if WITH_EDITOR
    if(Example){
        // The project fixtures directory also contains invalid and diagnostic cases.
        for(const TCHAR* Id:{TEXT("CadenceDuel"),TEXT("CrestDuel"),TEXT("GlyphDuel"),TEXT("TempoDuel")}){
            FString Name=FString(Id)+Suffix;
            if(Manager.FileExists(*(Root/Name))) Names.Add(Name);
        }
    }else
#endif
    Manager.FindFiles(Names,*(Root/TEXT("*.json")),true,false);
    Names.Sort();
    for(const FString& Name:Names){
        FString Id=Name;
        if(!Id.RemoveFromEnd(Suffix,ESearchCase::CaseSensitive) &&
           !Id.RemoveFromEnd(TEXT(".json"),ESearchCase::CaseSensitive)) continue;
        if(!SafeId(Id) || Manager.IsSymlink(*(Root/Name))) continue;
        RecipeFiles.Add(FLocalRecipeFile{Name,Id,Example});
    }
}
}

void FModBrowser::BrowseFiles()
{
    if(Busy) return;
    Cancel();
    BrowsingFiles=true;
    RecipeFiles.Reset();
    FileIndex=0;
    CommunityProfiles::ListLocalFiles(RecipeFiles,true);
    CommunityProfiles::ListLocalFiles(RecipeFiles,false);
    InspectFile();
    if(RecipeFiles.IsEmpty()) Message=TEXT("No JSON files found. Add a recipe to ModInbox and rescan.");
}

// Only parse when the selection changes. Never trust preview data for install.
void FModBrowser::InspectFile()
{
    using namespace CommunityProfiles;
    FileIcons.Reset();
    FileFeature.Reset();
    FileByline.Reset();
    if(!BrowsingFiles || !SelectedFile()) return;
    FRecipe Candidate;
    FString Data,Reason;
    if(!ReadLocalRecipe(*SelectedFile(),Data) || !Candidate.Parse(Data,Reason) ||
       !Candidate.Id.Equals(SelectedFile()->Id,ESearchCase::CaseSensitive)){
        FileFeature=TEXT("Unavailable. Review file for details.");
        return;
    }
    FileByline=TEXT("v")+Candidate.Pin+TEXT("   /   ")+Candidate.Author.Left(42);
    FileFeature=!Candidate.CatalogIntervals.IsEmpty()?TEXT("Custom timing, supplies and HUD artwork"):
        !Candidate.CatalogResources.IsEmpty()?TEXT("Custom supplies and HUD artwork"):
        !Candidate.CatalogArt.IsEmpty()?TEXT("Custom item names and HUD artwork"):
        Candidate.CatalogMask?TEXT("Selected loadout with standard artwork"):TEXT("Custom gameplay settings");
    ArenaSlotArt::FCatalog Sheet;
    if(!Candidate.CatalogArt.IsEmpty() && ArenaSlotArt::Parse(Candidate.CatalogArt,Candidate.CatalogMask,Sheet))
        for(const auto& Icon:Sheet.Slots) if(Icon.Icon) FileIcons.Add(Icon);
}

void FModBrowser::ReviewFile()
{
    using namespace CommunityProfiles;
    if(Busy || !BrowsingFiles || !SelectedFile()) return;
    const FLocalRecipeFile Entry=*SelectedFile();
    Cancel();
    FString Text;
    if(!ReadLocalRecipe(Entry,Text)){
        Message=TEXT("Cannot read this file. Use UTF-8 JSON up to 64 KiB and rescan.");
        return;
    }
    Stage(Text,TEXT("local"));
    if(PendingId.IsEmpty()) return;
    if(!PendingId.Equals(Entry.Id,ESearchCase::CaseSensitive)){
        Cancel();
        Message=TEXT("Use the profile ID as the file name, including capitalization.");
        return;
    }
    PendingFile=Entry;
    ReadAllPages=true;
    ReviewReady=false;
    Details.Add(Entry.Example?TEXT("Local file   /   Examples"):TEXT("Local file   /   ModInbox"));
    Details.Add(Entry.Name);
}
