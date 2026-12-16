#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaPortrait.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ArenaProfileProof
{
bool Click(AArenaRunner& Player,float U,float V);

void Check(AArenaState& S,float Dt)
{
    static int32 Step=0;
    static float Age=0,Wait=0;
    static FKey Held;
    static TSet<uint32> Views;
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("ProfileFilm"));
    const bool Restart=FParse::Param(FCommandLine::Get(),TEXT("ProfileRestart"));
    auto Stop=[&](const TCHAR* Error){
        if(Error){
            UE_LOG(LogTemp,Error,TEXT("PROFILE failed step=%d cause=%s"),Step,Error);
        }else{
            UE_LOG(LogTemp,Display,TEXT("PROFILE passed restart=%d views=%d"),Restart,Views.Num());
        }
        Step=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Step<0) return;
    if((Age+=Dt)>45) return Stop(TEXT("timeout"));
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!P || !P->bFrontFocus || !S.bLobbyOpen || !PC->GetHUD() || Age<.7f) return;
    auto Input=[&](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        Held=Down?K:FKey();
    };
    if(Held.IsValid()) Input(Held,false);
    if((Wait-=Dt)>0) return;
    auto& D=P->ProfileDraft;
    auto Select=[&](int32 Row,bool Left=false){return Click(*P,Left?104.f:650.f,204.f+Row*52.f);};
    auto Saved=[](){return ArenaIdentity::Style()==2 && ArenaIdentity::Team()==1 && ArenaIdentity::Name()=="Juniper";};
    auto View=[&](int32 Shot){
        if(!Film) return true;
        auto* Texture=Cast<UTextureRenderTarget2D>(ArenaPortrait::Get(PC->GetHUD(),D.Outfit,D.PreviewSide,D.Angle,D.CloseUp));
        if(!Texture || !Texture->GameThread_GetRenderTargetResource()) return false;
        TArray<FColor> Pixels;
        if(!Texture->GameThread_GetRenderTargetResource()->ReadPixels(Pixels) || Pixels.Num()!=512*768) return false;
        // Reject a missing, uniform or unlit model, even when the surrounding menu is valid.
        int32 Visible=0,Max=0;
        for(const FColor& C:Pixels){
            const int32 High=FMath::Max3(C.R,C.G,C.B);
            Max=FMath::Max(Max,High);
            if(High>70) ++Visible;
        }
        const uint32 CRC=FCrc::MemCrc32(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
        UE_LOG(LogTemp,Display,TEXT("PROFILE view=%d visible=%d peak=%d crc=%u"),Shot,Visible,Max,CRC);
        if(Views.Contains(CRC) || Visible<3500 || Max<90) return false;
        Views.Add(CRC);
        const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/ProfileFilm")/
            FString::Printf(TEXT("Frame%02d.png"),Shot));
        FScreenshotRequest::RequestScreenshot(Path,false,false);
        return true;
    };
    Wait=.3f;
    switch(Step++){
    case 0:
        if(!FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()).Contains(TEXT("/ProfileReview/"))) return Stop(TEXT("requires isolated settings"));
        if(Restart){
            if(!Saved()) return Stop(TEXT("lost on restart"));
            GConfig->SetString(TEXT("ModArena.Identity"),TEXT("Avatar"),TEXT("rook0_retired"),GGameUserSettingsIni);
            if(ArenaIdentity::Style()!=0) return Stop(TEXT("unknown kit"));
            return Stop(nullptr);
        }
        if(ArenaIdentity::Style()!=0 || ArenaIdentity::Team()!=-1) return Stop(TEXT("unexpected defaults"));
        P->OpenFrontPage(1);
        P->FrontAction(0,1);
        break;
    case 1:
        if(P->FrontPage!=7 || D.Outfit || D.CloseUp || D.Angle) return Stop(TEXT("page"));
        Input(EKeys::Right,true); break;
    case 2:
        if(D.Outfit!=1 || ArenaIdentity::Style()!=0) return Stop(TEXT("keyboard or draft"));
        if(!Select(1,true) || D.Angle!=345) return Stop(TEXT("rotate backwards"));
        Input(EKeys::Escape,true); break;
    case 3:
        if(P->FrontPage!=1 || ArenaIdentity::Style()!=0) return Stop(TEXT("cancel"));
        P->OpenFrontPage(7); break;
    case 4:
        if(D.Outfit || D.Angle || !View(1)) return Stop(TEXT("full body"));
        for(int I=0;I<6;++I) Select(1);
        break;
    case 5:
        if(D.Angle!=90 || !View(2)) return Stop(TEXT("side"));
        for(int I=0;I<6;++I) Select(1);
        break;
    case 6:
        if(D.Angle!=180 || !View(3)) return Stop(TEXT("back"));
        Select(7); Select(2); break;
    case 7:
        if(!D.CloseUp || D.Angle || !View(4)) return Stop(TEXT("portrait"));
        Select(0); break;
    case 8:
        if(D.Outfit!=1 || !View(5)) return Stop(TEXT("second kit"));
        Select(0); Select(3);
        for(int I=0;I<9;++I) Select(1);
        break;
    case 9:
        if(D.Outfit!=2 || D.PreviewSide!=0 || D.Angle!=135 || !View(6)) return Stop(TEXT("red"));
        Select(3); break;
    case 10:
        if(D.PreviewSide!=1 || D.Angle!=135 || !View(7)) return Stop(TEXT("blue"));
        Select(7); Select(0,true); Select(1); break;
    case 11:
        if(D.Outfit!=3 || D.PreviewSide!=-1 || !View(8)) return Stop(TEXT("last kit"));
        break;
    case 12:
        Select(0,true); Select(4,true);
        if(!D.SetDisplay(TEXT("Juniper")) || D.SetDisplay(TEXT("invalid?")) || D.TeamPreference!=1 ||
           D.Outfit!=2 || !Select(6) || !Saved()) return Stop(TEXT("apply"));
        break;
    case 13:
        if(P->FrontPage!=1 || PC->GetHUD()->FindComponentByClass<UArenaPortraitCache>()) return Stop(TEXT("cleanup"));
        P->OpenFrontPage(7); Select(7);
        if(D.Outfit!=0 || !Saved() || !Select(8) || !Saved()) return Stop(TEXT("reset canceled"));
        break;
    case 14:
        if(P->FrontPage!=1 || !Saved()) return Stop(TEXT("lost selection"));
        Stop(nullptr);break;
    default: return Stop(TEXT("unexpected stage"));
    }
}
}
#endif
