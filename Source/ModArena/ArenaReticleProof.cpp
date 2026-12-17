#include "ArenaReticle.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReticleTest,"ModArena.Lobby.Reticle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaReticleTest::RunTest(const FString&)
{
    for(FIntPoint Size:{FIntPoint(960,540),FIntPoint(1024,768),FIntPoint(1280,720),FIntPoint(1441,811),
                        FIntPoint(1920,1080),FIntPoint(3440,1440),FIntPoint(3840,2160)}){
        const float X=Size.X*.5f,Y=Size.Y*.5f,S=FMath::Min(Size.X/1440.f,Size.Y/810.f);
        for(bool High:{false,true}) for(bool Bold:{false,true}) for(bool Hit:{false,true}) for(float Flash:{0.f,.085f}){
            int32 Center=0,Arms=0,Borders=0,Hits=0,Shadow=0;
            bool Valid=true;
            auto Close=[](float A,float B){return FMath::Abs(A-B)<.005f;};
            auto Box=[&](FLinearColor Color,float Left,float Top,float W,float H){
                const float U=(Left+.5f*W-X)/S,V=(Top+.5f*H-Y)/S;
                if(Close(U,0) && Close(V,0)){
                    ++Center;
                    const float Span=Center==1 && (High || Bold)?10.f:Center==2?6.f:2.f;
                    Valid&=Close(W/S,Span) && Close(H/S,Span) &&
                        Color==(Span==10?FLinearColor::Black:High || Bold?FLinearColor::Yellow:FLinearColor(.08f,.85f,1));
                    return;
                }
                const bool Edge=Color==FLinearColor::Black;
                if(Edge) ++Borders; else ++Arms;
                Valid&=Bold && (Edge || Color==FLinearColor::Yellow) && (Close(U,0)!=Close(V,0)) &&
                    Close(FMath::Abs(U)+FMath::Abs(V),13.f+Flash*90) &&
                    Close(FMath::Max(W,H)/S,Edge?14.f:10.f) && Close(FMath::Min(W,H)/S,Edge?8.f:4.f);
            };
            auto Line=[&](float A,float B,float C,float D,FLinearColor Color,float Width){
                if(A==C || B==D){
                    if(Color==FLinearColor::White) ++Arms; else ++Borders;
                    Valid&=!Bold && (A==X || B==Y) &&
                        Close((FMath::Abs(C-A)+FMath::Abs(D-B))/S,Width>3*S?9.f:7.f);
                }else{
                    const bool Edge=Color==FLinearColor::Black;
                    if(Edge) ++Shadow; else ++Hits;
                    Valid&=Hit && Close(FMath::Abs(A-X)/S,Edge?9.f:10.f) &&
                        Close(FMath::Abs(D-Y)/S,Edge?19.f:18.f) && Close(Width/S,Edge?7.f:Bold?4.f:3.f);
                }
            };
            ArenaReticle::Paint(X,Y,S,High,Bold,Flash,Hit,Box,Line);
            if(!Valid || Center!=(Bold?2:High?3:1) || Arms!=4 || Borders!=4 || Hits!=(Hit?4:0) || Shadow!=(Hit && Bold?4:0)){
                AddError(FString::Printf(TEXT("Reticle geometry %dx%d high=%d bold=%d hit=%d flash=%.3f"),
                    Size.X,Size.Y,High,Bold,Hit,Flash));
                return false;
            }
        }
    }
    return true;
}
#endif

#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ArenaProfileProof { bool Click(AArenaRunner& Player,float U,float V); }
namespace ArenaReticleProof
{
void Check(AArenaState& S,float Dt)
{
    static int32 Step=0,Frames=0;
    static float Age=0,Wait=0;
    static FKey Held;
    static FRotator View;
    const bool Restart=FParse::Param(FCommandLine::Get(),TEXT("ReticleRestart"));
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("ReticleFilm"));
    const bool Clean=Film && FParse::Param(FCommandLine::Get(),TEXT("ReticleClean"));
    const auto Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/Reticle"));
    const auto Output=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto Stop=[&](const TCHAR* Error){
        if(Error){
            UE_LOG(LogTemp,Error,TEXT("RETICLE failed step=%d page=%d row=%d reason=%s"),Step,
                P?P->FrontPage:-1,P?P->FrontRow:-1,Error);
        }else{
            UE_LOG(LogTemp,Display,TEXT("RETICLE passed restart=%d frames=%d"),Restart,Frames);
        }
        Step=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Step<0) return;
    if((Age+=Dt)>30) return Stop(TEXT("timeout"));
    if(!P || !P->Scorecard() || P->bFrontTravel || Age<.7f || (Wait-=Dt)>0 || FScreenshotRequest::IsScreenshotRequested()) return;
    auto Input=[&](FKey Key,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        Held=Down?Key:FKey();
    };
    if(Held.IsValid()) Input(Held,false);
    auto Press=[&](FKey Key){Input(Key,true);};
    auto Shot=[&](int32 Frame){
        if(!Film) return;
        ++Frames;
        FScreenshotRequest::RequestScreenshot(Output/FString::Printf(TEXT("Frame%02d.png"),Frame),false,false);
    };
    Wait=.12f;
    switch(Step++){
    case 0:
        if(S.GetNetMode()!=NM_Standalone || !S.bFromLobby || !S.bLobbyOpen || !P->bFrontFocus || P->FrontPage ||
           !FPaths::IsUnderDirectory(Output,Root) ||
           !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::GeneratedConfigDir()),Output))
            return Stop(TEXT("isolated setup required"));
        if(P->bContrastReticle!=Restart || P->bContrast || P->bStableView) return Stop(TEXT("cold start"));
        if(Restart) Step=16;
        Press(EKeys::Up);break;
    case 1: Press(EKeys::Up);break;
    case 2: Press(EKeys::Enter);break;
    case 3:
        if(P->FrontPage!=1 || P->FrontRow!=0) return Stop(TEXT("setup settings"));
        Press(EKeys::Up);break;
    case 4: case 5: case 6: Press(EKeys::Up);break;
    case 7: Shot(1);break;
    case 8: Press(EKeys::Right);break;
    case 9:
        if(!P->bContrastReticle || P->bContrast || P->bStableView) return Stop(TEXT("keyboard reticle"));
        Shot(2);break;
    case 10:
        if(!ArenaProfileProof::Click(*P,640,342) || !P->bContrast || !P->bContrastReticle)
            return Stop(TEXT("independent HUD"));
        Press(EKeys::Left);break;
    case 11:
        if(P->bContrast || !P->bContrastReticle) return Stop(TEXT("restore HUD"));
        return Stop(nullptr);
    // Second process uses the same isolated profile, then travels to practice.
    case 16: case 17: case 18: Press(EKeys::Up);break;
    case 19: Press(EKeys::Enter);break;
    case 20:
        if(S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.6f || P->bFrontFocus){--Step;break;}
        if(!S.FreeRun || P->bMenu || !P->bContrastReticle || P->bContrast) return Stop(TEXT("travel"));
        View=PC->GetControlRotation();
        Shot(3);break;
    case 21: Press(EKeys::F7);break;
    case 22:
        if(!P->bCleanView || !P->bContrastReticle) return Stop(TEXT("clean view"));
        if(Clean){Shot(5);Step=30;break;}
        Press(EKeys::F7);break;
    case 30: Press(EKeys::F7);Step=23;break;
    case 23:
        if(P->bCleanView) return Stop(TEXT("clean view restoration"));
        if(Clean){Shot(6);Step=31;break;}
        Press(EKeys::Escape);break;
    case 31:
        Step=24;
        Press(EKeys::Escape);break;
    case 24:
        if(!P->bMenu || P->FrontPage!=3) return Stop(TEXT("match menu"));
        Press(EKeys::Down);break;
    case 25: Press(EKeys::Enter);break;
    case 26:
        // Free practice has no Player profile or Bot difficulty in settings.
        if(P->FrontPage!=1 || !ArenaProfileProof::Click(*P,640,460) || P->bContrastReticle ||
           P->bContrast || P->bStableView) return Stop(TEXT("match pointer"));
        Press(EKeys::Escape);break;
    case 27: Press(EKeys::Escape);break;
    case 28:
        if(P->bMenu || P->bFrontFocus || P->bContrastReticle || !PC->GetControlRotation().Equals(View,.01f))
            return Stop(TEXT("resume and aim"));
        Shot(4);break;
    case 29: return Stop(nullptr);
    default: return Stop(TEXT("sequence"));
    }
}
}
#endif
