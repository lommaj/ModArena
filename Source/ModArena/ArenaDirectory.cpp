#include "ArenaMode.h"
#include "ArenaInstance.h"
#include "GameFramework/PlayerController.h"
#include "ModManifest.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/EngineVersion.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"

const AArenaRunner::FListing* AArenaRunner::SelectedListing() const
{
    return Listings.FindByPredicate([this](const FListing& Item){return Item.Port==ChosenPort;});
}

void AArenaRunner::RefreshListings()
{
    if(!SupportsLocalSession()) return;
    auto& Files=IFileManager::Get();
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Directory");
    TArray<FString> Names;
    Files.FindFiles(Names,*Dir,TEXT("json"));
    Names.Sort();
    Listings.Reset();
    const auto Now=FDateTime::UtcNow();
    auto Token=[](const FString& Value){
        if(Value.IsEmpty() || Value.Len()>40) return false;
        for(TCHAR C:Value) if(!FChar::IsAlnum(C) && C!='-' && C!='_') return false;
        return true;
    };
    for(const auto& Name:Names){
        if(Listings.Num()>=128) break;
        const FString File=Dir/Name;
        const double Age=(Now-Files.GetTimeStamp(*File)).GetTotalSeconds();
        if(Age<0 || Age>8 || Files.FileSize(*File)>2048) continue;
        FString Json,Build;
        TSharedPtr<FJsonObject> Obj;
        if(!FFileHelper::LoadFileToString(Json,*File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Obj) || !Obj) continue;
        FListing L;
        bool Listed=false;
        int32 Version=0,Count=0,Max=0,A=0,B=0;
        if(!Obj->TryGetNumberField(TEXT("version"),Version) || Version!=1 || !Obj->TryGetBoolField(TEXT("listed"),Listed) || !Listed ||
           !Obj->TryGetNumberField(TEXT("port"),L.Port) || L.Port<1024 || L.Port>65535 || FString::FromInt(L.Port)+TEXT(".json")!=Name ||
           !Obj->TryGetNumberField(TEXT("switches"),L.Mask) || L.Mask<0 || L.Mask>15 ||
           !Obj->TryGetStringField(TEXT("map"),L.Map) || !Token(L.Map) ||
           !Obj->TryGetStringField(TEXT("profile"),L.Profile) || !Token(L.Profile) ||
           !Obj->TryGetStringField(TEXT("playlist"),L.Mode) || !Token(L.Mode) ||
           !Obj->TryGetStringField(TEXT("build"),Build) || !Obj->TryGetStringField(TEXT("rulesHash"),L.Hash) ||
           !Obj->TryGetNumberField(TEXT("players"),Count) || Count<0 || !Obj->TryGetNumberField(TEXT("capacity"),Max) || Max<0 ||
           !Obj->TryGetNumberField(TEXT("scoreA"),A) || A<0 || !Obj->TryGetNumberField(TEXT("scoreB"),B) || B<0) continue;
        L.Score=FString::Printf(TEXT("%d - %d"),A,B);
        L.Population=Max?FString::Printf(TEXT("%d / %d"),Count,Max):FString::FromInt(Count);
        FString Ini,Summary,Error;
        if(Build!=FEngineVersion::Current().ToString(EVersionComponent::Changelist)) L.Problem=TEXT("Different engine build");
        else if(Max && Count>=Max) L.Problem=TEXT("Arena full");
        else if(!FModManifest::Resolve(L.Profile,Ini,Summary,Error) || !L.Hash.Equals(FMD5::HashAnsiString(*Ini),ESearchCase::IgnoreCase))
            L.Problem=TEXT("Profile mismatch");
        else L.Hash=FMD5::HashAnsiString(*Ini);
        Listings.Add(MoveTemp(L));
    }
    if(!SelectedListing()) ChosenPort=Listings.IsEmpty()?0:Listings[0].Port;
    if(auto* GI=GetGameInstance()){
        if(auto* Settings=GI->GetSubsystem<UArenaSettingsSubsystem>()){
            Settings->UpdateListings(Listings,ChosenPort);
        }
    }
    NextRefresh=GetWorld()->GetTimeSeconds()+1;
}

bool AArenaRunner::WatchListing(APlayerController* LocalPC)
{
    auto* Instance=GetGameInstance<UArenaInstance>();
    if(!Instance || !Instance->JoinedListedPort) return false;
    const int32 Joined=Instance->JoinedListedPort;
    if(GetWorld()->GetTimeSeconds()>=NextRefresh){
        RefreshListings();
        const bool Missing=!Listings.ContainsByPredicate([Joined](const FListing& Item){return Item.Port==Joined;});
        if(Missing!=bListingMissing){
            bListingMissing=Missing;
            if(!Missing) bListingRestored=true;
            UE_LOG(LogTemp,Display,TEXT("LOCAL listing %s port=%d"),Missing?TEXT("expired"):TEXT("restored"),Joined);
        }
    }
    if(!bListingMissing) return false;
    const bool TestExit=bListingRestored && FParse::Param(FCommandLine::Get(),TEXT("TestLeaveExpired"));
    if(!TestExit && !LocalPC->WasInputKeyJustPressed(EKeys::L)) return false;
    UE_LOG(LogTemp,Display,TEXT("LOCAL leaving expired listing"));
    LocalAction(4,1);
    return true;
}
