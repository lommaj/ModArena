#include "GoreLab.h"
#include "UI/ArenaUIStyle.h"
#include "UI/ArenaBuildLabel.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

void AGoreLab::SetLabView(bool SlowMotion,bool CloseUp,FVector Direction)
{
    auto* Camera=Cast<ACameraActor>(PC->GetViewTarget());
    if(!Camera) return;
    Zoom=CloseUp;
    Slow=SlowMotion;
    UGameplayStatics::SetGlobalTimeDilation(this,Slow?.2f:1.f);
    Camera->SetActorRotation(Zoom?Direction.Rotation():FRotator(-5,0,0));
    Camera->GetCameraComponent()->SetFieldOfView(Zoom?23.f:60.f);
}

void ALabHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Lab=GetWorld()->GetAuthGameMode<AGoreLab>();
    if(!Canvas || !Lab || !Lab->Rig) return;
    auto* Rig=Lab->Rig.Get();
    const float S=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const FLinearColor Accent(.16f,.82f,.76f), Dark(.008f,.015f,.03f,.88f), Hot(1,.32f,.13f);
    if(!Lab->IsCapturingPreview()){
        DrawRect(Dark,0,0,W,60*S);
        DrawRect(Accent,22*S,18*S,4*S,24*S);
        DrawText(TEXT("MODARENA    /    DAMAGE LAB"),FLinearColor::White,40*S,18*S,FArenaUIStyle::CanvasFont(),1.45f*S);
        DrawText(Rig->Status,Accent,W-340*S,20*S,FArenaUIStyle::CanvasFont(),1.25f*S);
        DrawRect(Dark,W-215*S,89*S,192*S,184*S);
        DrawText(FString::Printf(TEXT("GLASS CUTS   %02d"),Rig->GlassCuts),Accent,W-198*S,203*S,FArenaUIStyle::CanvasFont(),1.06f*S);
        DrawText(Rig->WaveSize==1?TEXT("1  SMALL WAVE"):Rig->WaveSize==2?TEXT("2  MEDIUM WAVE"):TEXT("3  LARGE WAVE"),
            Hot,W-198*S,236*S,FArenaUIStyle::CanvasFont(),1.06f*S);
        const auto Stats=FString::Printf(TEXT("%s    /    %03d HP"),Rig->Model==2?TEXT("COURIER"):Rig->Model?TEXT("QUINN"):TEXT("MANNY"),Rig->Health);
        DrawText(Stats,FLinearColor::White,W-198*S,104*S,FArenaUIStyle::CanvasFont(),1.12f*S);
        DrawRect({.14f,.2f,.27f},W-198*S,133*S,156*S,6*S);
        DrawRect(Rig->Health>40?Accent:Hot,W-198*S,133*S,1.56f*Rig->Health*S,6*S);
        DrawText(FString::Printf(TEXT("LOOSE      %02d"),Rig->LooseCount()),Accent,W-198*S,151*S,FArenaUIStyle::CanvasFont(),1.06f*S);
        DrawText(FString::Printf(TEXT("SHARDS    %02d"),Rig->Embedded),Accent,W-198*S,177*S,FArenaUIStyle::CanvasFont(),1.06f*S);
        DrawRect(Dark,W-215*S,285*S,192*S,174*S);
        DrawText(Lab->Slow?TEXT("T    0.2x SPEED"):TEXT("T    1.0x SPEED"),Lab->Slow?Hot:Accent,W-198*S,295*S,FArenaUIStyle::CanvasFont(),1.04f*S);
        DrawText(Lab->Zoom?TEXT("Z    RESET VIEW"):TEXT("Z    ZOOM HERE"),Accent,W-198*S,322*S,FArenaUIStyle::CanvasFont(),1.04f*S);
        DrawText(Rig->bRelay?TEXT("J    RELAY-01"):TEXT("J    BASE RIG"),Accent,W-198*S,349*S,FArenaUIStyle::CanvasFont(),1.04f*S);
        DrawText(TEXT("M   NEXT MOTION"),Accent,W-198*S,376*S,FArenaUIStyle::CanvasFont(),1.04f*S);
        DrawText(TEXT("GORE   ALWAYS ON"),Hot,W-198*S,403*S,FArenaUIStyle::CanvasFont(),1.04f*S);
        DrawText(TEXT("CTRL+LMB  FALL"),Accent,W-198*S,430*S,FArenaUIStyle::CanvasFont(),1.04f*S);
        DrawRect(Dark,0,H-54*S,W,54*S);
        DrawText(TEXT("LMB Hit   SHIFT+LMB Light hit   RMB Break   G Glass   V Pane   C Cases   H Timber   1-3 Size   B Wave   SHIFT+B At cursor   TAB Swap   R Reset   F1 Arena"),FLinearColor::White,28*S,H-38*S,FArenaUIStyle::CanvasFont(),1.18f*S);
    }
    if(bShowHUD){
        // Normal play uses the space between the title and status. During a
        // review the rest of the header is hidden, so keep just a corner tag.
        const bool Review=Lab->IsCapturingPreview();
        const FString& Label=ArenaBuildLabel::Full();
        auto* Font=FArenaUIStyle::CanvasFont();
        float TW,TH;
        GetTextSize(Label,TW,TH,Font,1);
        const float Fit=S*FMath::Min(26.f/FMath::Max(TH,1.f),306.f/FMath::Max(TW,1.f));
        const float X=Review?32*S:(W-TW*Fit)*.5f;
        if(Review) DrawRect(Dark,20*S,10*S,TW*Fit+24*S,40*S);
        DrawText(Label,Accent,X,30*S-TH*Fit*.5f,Font,Fit);
    }
    FVector2D Center;
    auto* Controller=GetOwningPlayerController();
    if(!Controller) return;
    if(!Lab->IsCapturingPreview() && Rig->MarkerTime>0 && Controller->ProjectWorldLocationToScreen(Rig->Contact,Center)){
        for(float X:{-1.f,1.f}) for(float Y:{-1.f,1.f})
            DrawLine(Center.X+X*6*S,Center.Y+Y*6*S,Center.X+X*12*S,Center.Y+Y*12*S,Hot,2*S);
    }
    if(Rig->RingTime>0 && Controller->ProjectWorldLocationToScreen(Rig->BlastCenter,Center)){
        const float Time=1-Rig->RingTime/.55f;
        const float Radius=(.035f+(.23f+.13f*Rig->ActiveSize)*Time)*H*(Lab->Zoom?2.4f:1.f);
        DrawRect({1,.55f,.18f,FMath::Max(.0f,.27f-Time)},0,0,W,H);
        for(int i=0;i<2;i++){
            const float R=Radius*(1-i*.15f);
            for(int k=0;k<72;++k){
                const float A=k*UE_TWO_PI/72.f, B=(k+1)*UE_TWO_PI/72.f;
                DrawLine(Center.X+R*FMath::Cos(A),Center.Y+R*FMath::Sin(A),Center.X+R*FMath::Cos(B),Center.Y+R*FMath::Sin(B),
                    FLinearColor(1,.72f,.44f,.37f*(1-Time)),(3-i*2)*S);
            }
        }
    }
}
