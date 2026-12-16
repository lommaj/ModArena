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

// Use linear Rec.709 luminance in 0..255 units. A change of jacket hue
// alone must never count as a new glyph.
static int32 Luminance(FColor Pixel)
{
    const FLinearColor C=FLinearColor::FromSRGBColor(Pixel);
    return FMath::RoundToInt(255.f*(.2126f*C.R+.7152f*C.G+.0722f*C.B));
}

static bool CheckCrests(UArenaPortraitCache* Cache,int32 Team,TArray<FColor>& Normal,TArray<uint8>& Red)
{
    TArray<FColor> Hidden,Backing,Sleeves;
    if(!Cache || !Cache->ReadCrestPasses(Team,Hidden,Backing,Sleeves,Normal)){
        UE_LOG(LogTemp,Error,TEXT("PROFILE crest capture failed team=%d"),Team);
        return false;
    }
    TArray<uint8> Marks;
    Marks.SetNumZeroed(Normal.Num());
    int32 Changed=0,Contrast=0,Back=0,Shoulder=0;
    for(int32 I=0;I<Normal.Num();++I){
        const int32 On=Luminance(Normal[I]),Side=Luminance(Sleeves[I]);
        const int32 Delta=FMath::Abs(On-Luminance(Hidden[I]));
        if(Delta>=12){ ++Changed; Contrast+=Delta; }
        // Isolate pale strokes from the underlying dark patch, including
        // when the garment's original markings happen to be just as bright.
        if(On-Side>=24){ Marks[I]|=1; ++Back; }
        if(Side-Luminance(Backing[I])>=24){ Marks[I]|=2; ++Shoulder; }
    }
    const double Mean=double(Contrast)/FMath::Max(Changed,1);
    UE_LOG(LogTemp,Display,TEXT("PROFILE crest team=%d yaw=135 close=1 changed=%d meanDelta=%.2f back=%d sleeve=%d"),
        Team,Changed,Mean,Back,Shoulder);
    if(Changed<1200 || Changed>Normal.Num()/3 || Mean<24. || Back<200 || Shoulder<40) return false;
    if(Team==0){ Red=MoveTemp(Marks); return true; }
    if(Team!=1 || Red.Num()!=Marks.Num()) return false;
    bool Passed=true;
    for(int32 Bit:{1,2}){
        int32 Both=0,RedOnly=0,BlueOnly=0;
        for(int32 I=0;I<Marks.Num();++I){
            const bool A=(Red[I]&Bit)!=0,B=(Marks[I]&Bit)!=0;
            if(A && B) ++Both;
            else if(A) ++RedOnly;
            else if(B) ++BlueOnly;
        }
        const int32 Union=Both+RedOnly+BlueOnly;
        const double Difference=double(RedOnly+BlueOnly)/FMath::Max(Union,1);
        UE_LOG(LogTemp,Display,TEXT("PROFILE crest shape=%s union=%d redOnly=%d blueOnly=%d difference=%.3f"),
            Bit==1?TEXT("back"):TEXT("sleeve"),Union,RedOnly,BlueOnly,Difference);
        if(Difference<.18 || RedOnly*20<Union || BlueOnly*20<Union) Passed=false;
    }
    Red.Empty();
    return Passed;
}

void Check(AArenaState& S,float Dt)
{
    static int32 Step=0;
    static float Age=0,Wait=0;
    static FKey Held;
    static TSet<uint32> Views;
    static TArray<uint8> RedCrest;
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
        if(Shot==6 || Shot==7){
            if(!D.CloseUp || D.PreviewSide!=Shot-6 ||
               !CheckCrests(PC->GetHUD()->FindComponentByClass<UArenaPortraitCache>(),D.PreviewSide,Pixels,RedCrest))
                return false;
        }else if(!Texture->GameThread_GetRenderTargetResource()->ReadPixels(Pixels) || Pixels.Num()!=512*768) return false;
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
