#include "Core/ArenaPlayerController.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAssetBrowser.h"
#include "ArenaAssetPreview.h"
#include "Styling/SlateBrush.h"
#include "Core/ArenaRunner.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

namespace ArenaAssetBrowserProof
{
static const TCHAR* const Paths[]={
    TEXT("/Game/Rigs/Roster/SK_Q3_Ranger.SK_Q3_Ranger"),
    TEXT("/Game/Pickups/Salt/SM_Wave.SM_Wave"),
    TEXT("/Game/Projectiles/SM_Proj_Rocket.SM_Proj_Rocket"),
    TEXT("/Game/Pickups/Roster/SM_Pickup_Armor.SM_Pickup_Armor"),
    TEXT("/Game/Rigs/Roster/SK_CS_CT.SK_CS_CT")
};

// Opt-in exercise of the actual renderer. One selection at a time keeps the
// working set bounded and catches stale resources when switching asset types.
class FSweep final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TArray<FArenaAssetEntry> Entries;
    FArenaAssetPreview Preview;
    int32 Index=0, Visual=0, Audio=0, Metadata=0;
public:
    FSweep(FAutomationTestBase& Owner,UWorld* World)
        : Test(Owner),Entries(ArenaAssetInventory::Collect()),Preview(World) {}

    bool Update() override
    {
        if(Index>=Entries.Num()){
            Test.TestTrue(TEXT("Found assets"),Visual>0 && Audio>0);
            Test.AddInfo(FString::Printf(TEXT("Asset sweep total=%d visual=%d audio=%d metadata=%d"),
                Index,Visual,Audio,Metadata));
            return true;
        }
        const auto& Item=Entries[Index++];
        Preview.Select(Item);
        if(Preview.CanOrbit()){
            Preview.Orbit(18.f,6.f);
            Preview.Zoom(1.2f);
            Preview.Reset();
        }
        Preview.Tick(1.f/30.f);
        const auto* Brush=Preview.Brush();
        const bool HasImage=Brush && Brush->GetResourceObject();
        const bool IsSound=Item.Type==TEXT("WAV") || Item.Type.StartsWith(TEXT("Sound"));
        if(IsSound && Preview.CanPlay()) ++Audio;
        else if(HasImage) ++Visual;
        else {
            ++Metadata;
            Test.AddInfo(FString::Printf(TEXT("Metadata only %s %s %s"),*Item.Type,*Item.Path,*Preview.Status()));
        }
        if((HasImage || IsSound) && Preview.LoadedPath()!=Item.Path)
            Test.AddError(TEXT("Stale selection for ")+Item.Path);
        if((IsSound && !Preview.CanPlay()) || (!HasImage && (Item.Type==TEXT("StaticMesh") ||
            Item.Type==TEXT("SkeletalMesh") || Item.Type==TEXT("AnimSequence") || Item.Type==TEXT("Texture2D"))))
            Test.AddError(TEXT("Missing preview for ")+Item.Path);
        return false;
    }
};

class FReview final : public IAutomationLatentCommand
{
    static constexpr int32 Intro=35, Hold=55, CloseAt=Intro+Hold*UE_ARRAY_COUNT(Paths), Total=CloseAt+20;
    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> Scene;
    FString Folder;
    int32 Frame=-20;
    FString File(int32 Index) const { return Folder/FString::Printf(TEXT("Frame%04d.png"),Index); }

public:
    FReview(FAutomationTestBase& Owner,UWorld* World):Test(Owner),Scene(World)
    {
        if(FParse::Value(FCommandLine::Get(),TEXT("AssetBrowserDir="),Folder) && !Folder.IsEmpty())
            IFileManager::Get().MakeDirectory(*Folder,true);
    }

    bool Update() override
    {
        auto* World=Scene.Get();
        auto* PC=World?Cast<AArenaPlayerController>(World->GetFirstPlayerController()):nullptr;
        auto* Runner=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        auto* State=World?World->GetGameState<AArenaState>():nullptr;
        auto* Client=World?World->GetGameViewport():nullptr;
        auto Fail=[&](const FString& Why){
            if(PC && PC->IsAssetBrowserOpen()) PC->CloseAssetBrowser();
            Test.AddError(FString::Printf(TEXT("Asset browser frame %d: %s"),Frame,*Why));
            return true;
        };
        if(Frame<0){++Frame; return false;}
        if(!Runner || !Client || !State || !State->bLobbyOpen || !Runner->bFrontFocus || Runner->FrontPage!=0)
            return Fail(TEXT("expected standalone Play menu"));
        if(Frame<Intro && PC->IsAssetBrowserOpen()) return Fail(TEXT("browser already open"));

        // Feed F8 through the controller so the real Play menu action opens the overlay.
        if(Frame==Intro-1 || Frame==Intro){
            const bool Press=Frame==Intro-1;
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::F8,
                Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(Frame>=Intro && Frame<CloseAt){
            auto Widget=PC->GetAssetBrowserForReview();
            if(!Widget) return Fail(TEXT("F8 did not open the browser or it closed early"));
            const auto Browser=Widget.ToSharedRef();
            const int32 Age=(Frame-Intro)%Hold;
            const FString Path=Paths[(Frame-Intro)/Hold];
            if(!Age && !ArenaAssetBrowser::SelectForReview(Browser,Path,true))
                return Fail(TEXT("could not select ")+Path);
            if(Age>=3){
                if(ArenaAssetBrowser::SelectedPath(Browser)!=Path || !ArenaAssetBrowser::IsSpinning(Browser))
                    return Fail(TEXT("expected rotating preview of ")+Path);
                if(Age==3) Test.AddInfo(TEXT("Verified rotating preview ")+Path);
            }
        }
        if(Frame==CloseAt){
            // Route Escape through Slate, including the browser's focus path and close delegate.
            const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
            FSlateApplication::Get().ProcessKeyDownEvent(Escape);
            FSlateApplication::Get().ProcessKeyUpEvent(Escape);
        }
        if(Frame>CloseAt){
            auto Viewport=Client->GetGameViewportWidget();
            if(PC->IsAssetBrowserOpen() || !PC->bUiMenuFocused || !PC->bShowMouseCursor ||
               !Viewport || !Viewport->HasKeyboardFocus()) return Fail(TEXT("Escape did not restore Play menu focus"));
        }
        if(Frame==Total){
            if(!Folder.IsEmpty()) for(int32 I=0;I<Total;++I)
                if(IFileManager::Get().FileSize(*File(I))<=0) return Fail(TEXT("missing capture ")+File(I));
            Test.AddInfo(TEXT("F8, five previews, Escape and game viewport focus verified"));
            return true;
        }
        if(!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(File(Frame),true,false);
        ++Frame;
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAssetSweep,"ModArena.QA.AssetSweep",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaAssetSweep::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("AssetSweep"))) return true;
    for(const auto& Context:GEngine->GetWorldContexts()){
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone){
            ADD_LATENT_AUTOMATION_COMMAND(ArenaAssetBrowserProof::FSweep(*this,Context.World()));
            return true;
        }
    }
    AddError(TEXT("Asset sweep requires a rendered standalone game"));
    return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAssetBrowserReview,"ModArena.QA.AssetBrowserReview",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaAssetBrowserReview::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("AssetBrowserReview"))){
        AddInfo(TEXT("Run standalone Play setup with -AssetBrowserReview and a rendered viewport"));
        return true;
    }
    for(const auto& Context:GEngine->GetWorldContexts()){
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone){
            ADD_LATENT_AUTOMATION_COMMAND(ArenaAssetBrowserProof::FReview(*this,Context.World()));
            return true;
        }
    }
    AddError(TEXT("Requires standalone Play setup"));
    return false;
}
#endif
