#include "ArenaMode.h"
#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ArenaProfileProof { bool Click(AArenaRunner& Player,float U,float V); }
namespace ArenaControlsProof
{
void Check(AArenaState& S,float Dt)
{
    static int Step=0,Views=0;
    static float Age=0,Wait=0;
    static FKey Held;
    static FVector Start;
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("ControlsFilm"));
    const bool Restart=FParse::Param(FCommandLine::Get(),TEXT("ControlsRestart"));
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto Stop=[&](const TCHAR* Error){
        if(Error){
            UE_LOG(LogTemp,Error,TEXT("CONTROLS failed step=%d page=%d row=%d cause=%s"),Step,P?P->FrontPage:-1,P?P->FrontRow:-1,Error);
        }else{
            UE_LOG(LogTemp,Display,TEXT("CONTROLS passed restart=%d views=%d"),Restart,Views);
        }
        Step=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Step<0) return;
    if((Age+=Dt)>45) return Stop(TEXT("timeout"));
    if(!P || P->bFrontTravel || Age<.7f || (Wait-=Dt)>0) return;
    auto Input=[&](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        Held=Down?K:FKey();
    };
    if(Held.IsValid()) Input(Held,false);
    auto Press=[&](FKey K){Input(K,true);};
    auto Click=[&](float U,float V){return ArenaProfileProof::Click(*P,U,V);};
    auto Shot=[&](){
        if(!Film) return;
        const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/ControlsFilm")/
            FString::Printf(TEXT("Frame%02d.png"),++Views));
        FScreenshotRequest::RequestScreenshot(Path,false,false);
    };
    auto Saved=[&](){return P->Bindings.Key(EKeys::W)==EKeys::F && P->Bindings.Key(EKeys::SpaceBar)==EKeys::ThumbMouseButton &&
        P->SlotHint(1)=="3" && P->SlotHint(2)=="2";};
    Wait=.19f;
    switch(Step++){
    case 0:
        if(!FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()).Contains(TEXT("/ControlsReview/"))) return Stop(TEXT("requires isolated settings"));
        if(!P->bFrontFocus || !S.bLobbyOpen || Restart!=P->bStableView || Restart!=Saved()) return Stop(TEXT("unexpected layout"));
        P->OpenFrontPage(1);
        Press(EKeys::Up);
        break;
    case 1: Press(EKeys::Up); if(!Restart) Step=41; break;
    case 41: Press(EKeys::Up); break;
    case 42: Press(EKeys::Right); break;
    case 43:
        if(!P->bStableView || P->FrontPage!=1) return Stop(TEXT("stable motion"));
        Press(EKeys::Down); Step=2; break;
    case 2: Shot(); break;
    case 3: Press(EKeys::Enter); break;
    case 4:
        if(P->FrontPage!=10 || P->FrontRow!=0) return Stop(TEXT("navigation"));
        if(Restart){Step=25;break;}
        Shot(); break;
    case 5: Press(EKeys::Enter); break;
    case 6: if(P->AwaitBinding!=EKeys::W) return Stop(TEXT("capture")); Shot(); break;
    case 7: Press(EKeys::R); break;
    case 8:
        if(P->AwaitBinding!=EKeys::W || P->FrontNotice.IsEmpty()) return Stop(TEXT("reserved"));
        Press(EKeys::F); break;
    case 9:
        if(P->BindDraft.Key(EKeys::W)!=EKeys::F || Saved() || P->AwaitBinding.IsValid()) return Stop(TEXT("forward"));
        Shot(); break;
    case 10: Press(EKeys::Right); break;
    case 11: Press(EKeys::Enter); break;
    case 12:
        if(P->AwaitBinding!=EKeys::Two) return Stop(TEXT("second column"));
        Press(EKeys::Three); break;
    case 13:
        if(P->BindDraft.Key(EKeys::Three)!=EKeys::Two || P->BindDraft.Key(EKeys::Two)!=EKeys::Three) return Stop(TEXT("swap"));
        Shot(); break;
    case 14: if(!Click(150,362)) return Stop(TEXT("pointer")); break;
    case 15: Press(EKeys::MouseScrollUp); break;
    case 16: if(P->AwaitBinding!=EKeys::SpaceBar || P->FrontNotice.IsEmpty()) return Stop(TEXT("wheel")); Shot(); break;
    case 17: Press(EKeys::ThumbMouseButton); break;
    case 18:
        if(P->BindDraft.Key(EKeys::SpaceBar)!=EKeys::ThumbMouseButton || P->Bindings.Key(EKeys::W)!=EKeys::W)
            return Stop(TEXT("mouse"));
        Shot(); break;
    case 19: if(!Click(230,670)) return Stop(TEXT("apply")); break;
    case 20:
        if(P->FrontPage!=1 || !Saved()) return Stop(TEXT("applied"));
        Shot(); break;
    case 21: return Stop(nullptr);
    case 25: if(!Click(640,670) || P->BindDraft.Key(EKeys::W)!=EKeys::W) return Stop(TEXT("reset")); break;
    case 26: Press(EKeys::Escape); break;
    case 27: if(P->FrontPage!=1 || !Saved()) return Stop(TEXT("discard")); Press(EKeys::Enter); break;
    case 28: Press(EKeys::Enter); break;
    case 29: if(!P->AwaitBinding.IsValid()) return Stop(TEXT("recapture")); Press(EKeys::Escape); break;
    case 30: if(P->FrontPage!=10 || P->AwaitBinding.IsValid()) return Stop(TEXT("cancel")); Press(EKeys::Escape); break;
    case 31: Press(EKeys::Escape); break;
    case 32:
        if(P->FrontPage!=0) return Stop(TEXT("return"));
        Press(EKeys::Enter); break;
    case 33:
        if(S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.1f){--Step;break;}
        if(!Saved() || !P->bStableView) return Stop(TEXT("travel"));
        Start=P->GetActorLocation(); Press(EKeys::W); break;
    case 34:
        if(FVector::Dist2D(Start,P->GetActorLocation())>2) return Stop(TEXT("old key moved"));
        Press(EKeys::F); break;
    case 35:
        if(FVector::Dist2D(Start,P->GetActorLocation())<12) return Stop(TEXT("new key inactive"));
        Press(EKeys::ThumbMouseButton); Wait=.12f; break;
    case 36:
        if(P->GetVelocity().Z<=0) return Stop(TEXT("new jump inactive"));
        Press(EKeys::Escape); break;
    case 37:
        if(!P->bMenu || P->FrontPage!=3) return Stop(TEXT("live menu"));
        P->OpenFrontPage(1);
        Press(EKeys::Up); break;
    case 38: Press(EKeys::Up); Step=44; break;
    case 44: Press(EKeys::Up); break;
    case 45: Press(EKeys::Left); break;
    case 46:
        if(P->bStableView || !P->bMenu) return Stop(TEXT("restore motion in match"));
        UE_LOG(LogTemp,Display,TEXT("CONTROLS motion stable across restart and travel, restored dynamic in play"));
        Press(EKeys::Down); Step=39; break;
    case 39: Press(EKeys::Enter); break;
    case 40:
        if(P->FrontPage!=10 || !Click(620,670) || !Click(180,670) || P->Bindings.Key(EKeys::W)!=EKeys::W)
            return Stop(TEXT("live reset"));
        return Stop(nullptr);
    default: return Stop(TEXT("unexpected step"));
    }
}
}
#endif
