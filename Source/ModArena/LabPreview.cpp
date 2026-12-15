#include "GoreLab.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

// Opt-in offscreen capture. Run 60 fixed ticks per simulated second and
// present every captured frame at 24 fps for an uninterrupted slow-motion view.
void AGoreLab::CapturePreview()
{
    constexpr int Warmup=72, ResetFrames=28, Cut=84, Total=156;
    const int TickIndex=Step++-Warmup;
    const int Frame=TickIndex<Cut?TickIndex:TickIndex-ResetFrames;
    auto SetCamera=[&](FVector Eye,FVector Focus,float Fov){
        auto* Camera=CastChecked<ACameraActor>(PC->GetViewTarget());
        Camera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        Camera->GetCameraComponent()->SetFieldOfView(Fov);
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    };
    if(TickIndex==-Warmup) SetCamera({-410,0,121},{-42,-46,94},57);
    if(TickIndex==9) Rig->BreakPane(Rig->PaneCenter+FVector(0,0,12),false,false,true);
    if(TickIndex==26) Rig->BreakPane(Rig->PaneCenter+FVector(0,0,12),false);
    if(TickIndex==40) Rig->Shatter();
    if(TickIndex==44) SetCamera({-320,61,126},{0,-6,109},29);
    if(TickIndex==Cut){
        UE_LOG(LogTemp,Display,TEXT("PREVIEW glass released=%d cuts=%d embedded=%d anchors=%d"),
            Rig->Released,Rig->GlassCuts,Rig->Embedded,Rig->Anchors.Num());
        if(Rig->Released==0 || Rig->Embedded==0) UE_LOG(LogTemp,Error,TEXT("PREVIEW missing contacts"));
        Rig->Rebuild();
        SetCamera({-433,32,117},{-30,-23,92},62);
    }
    if(TickIndex<0 || (TickIndex>=Cut && TickIndex<Cut+ResetFrames)) return;
    if(Frame==97) Rig->Blast();
    if(Frame<Total){
        const FString Name=FString::Printf(TEXT("PreviewFrames/Frame%04d.png"),Frame);
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,false,false);
    }else if(Frame==Total+2){
        if(Rig->Removed.IsEmpty()) UE_LOG(LogTemp,Error,TEXT("PREVIEW wave failed"));
        UE_LOG(LogTemp,Display,TEXT("PREVIEW complete frames=%d"),Total);
        FPlatformMisc::RequestExit(false);
    }
}
