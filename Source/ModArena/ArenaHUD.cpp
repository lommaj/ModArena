#include "ArenaMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void AArenaHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    auto* Hero=Cast<AArenaRunner>(GetOwningPawn());
    if(!State || !Hero || Hero->bCleanView || !Canvas || FParse::Param(FCommandLine::Get(),TEXT("Survey"))) return;
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    const FLinearColor Ice(.08f,.85f,1), Red(1,.12f,.035f), White(1,1,1), Ink(.004f,.009f,.018f,.8f);
    auto Label=[&](FString T,float X,float Y,float Size,FLinearColor Color,bool Center=false){
        float Width,Height;
        GetTextSize(T,Width,Height,GEngine->GetMediumFont(),Size*S);
        DrawText(T,Color,X-(Center?Width*.5f:0),Y,GEngine->GetMediumFont(),Size*S);
    };
    float X=W*.5f,Y=H*.5f;
    if(Hero->Hurt>0) DrawRect({1,0,0,Hero->Hurt*.48f},0,0,W,H);
    DrawRect(Ink,24*S,24*S,334*S,49*S);
    DrawRect(Ice,24*S,24*S,4*S,49*S);
    FString Place=State->Layout==TEXT("PumpHouse")?TEXT("PUMP HOUSE"):State->Layout.ToUpper();
    Label(Place,43*S,37*S,1.38f,White);
    Label(State->Rules.Title==TEXT("ORBIT")?TEXT("LOW GRAVITY"):TEXT("STANDARD"),229*S,41*S,1.02f,Ice);
    DrawRect(Ink,W-302*S,24*S,278*S,49*S);
    if(State->FreeRun) Label(TEXT("FREE RUN"),W-163*S,39*S,1.2f,Ice,true);
    else Label(FString::Printf(TEXT("%02d / %02d    FRAGS     %02d  DOWN"),State->Frags,State->Rules.Goal,State->Deaths),W-163*S,39*S,1.2f,White,true);
    DrawRect(Ink,24*S,H-108*S,268*S,84*S);
    Label(FString::FromInt(Hero->Health),42*S,H-105*S,3.25f,White);
    Label(TEXT("VITALS"),170*S,H-84*S,1.1f,Ice);
    for(int i=0;i<10;i++) DrawRect(i*10<Hero->Health?(Hero->Health>30?Ice:Red):FLinearColor(.12f,.15f,.18f), (43+23*i)*S,H-47*S,20*S,8*S);
    Label(FString::Printf(TEXT("%.1f  m/s"),Hero->GetVelocity().Size2D()/100.),X,H-71*S,1.4f,White,true);
    DrawRect(Ink,W-304*S,H-108*S,280*S,84*S);
    Label(TEXT("F4  NEXT MAP      F5  FREE RUN"),W-286*S,H-92*S,1.16f,Ice);
    Label(TEXT("F2 LAB    F3 RULES    R RESTART"),W-286*S,H-62*S,1.08f,White);
    if(Hero->SettingsTimer>0){
        DrawRect(Ink,X-288*S,83*S,576*S,92*S);
        DrawRect(Ice,X-288*S,83*S,4*S,92*S);
        Label(FString::Printf(TEXT("%s     FOV %.0f     MOUSE %.1f     %s"),
            Hero->bFieldCamera?TEXT("FIELD"):TEXT("CLEAR"),
            Hero->PlayerFov>0?Hero->PlayerFov:State->Rules.Fov,Hero->LookScale,
            Hero->bInvertPitch?TEXT("INVERTED"):TEXT("NORMAL")),X,94*S,1.28f,Ice,true);
        Label(TEXT("F6  LOOK      F7  HIDE HUD      [  ]  FOV      -  =  SENSITIVITY"),X,123*S,1.06f,White,true);
        Label(TEXT("I  INVERT Y       BACKSPACE  RESET       F8  CLOSE"),X,146*S,1.06f,White,true);
    }
    if(State->Elapsed<10){
        DrawRect(Ink,X-331*S,H-137*S,662*S,40*S);
        Label(TEXT("WASD MOVE    SPACE HOP    LMB PULSE    RMB BURST    F8 VIEW"),X,H-126*S,1.16f,White,true);
    }
    float Gap=(6+Hero->Flash*90)*S;
    for(float D:{-1.f,1.f}){
        DrawLine(X+D*Gap,Y,X+D*(Gap+7*S),Y,White,2*S);
        DrawLine(X,Y+D*Gap,X,Y+D*(Gap+7*S),White,2*S);
        if(Hero->Confirm>0) for(float E:{-1.f,1.f}) DrawLine(X+D*10*S,Y+E*10*S,X+D*18*S,Y+E*18*S,Red,3*S);
    }
    DrawRect(Ice,X-S,Y-S,2*S,2*S);
    if(State->Frags>=State->Rules.Goal){
        DrawRect(Ink,0,Y-80*S,W,160*S);
        Label(TEXT("ROUND CLEAR"),X,Y-57*S,3.4f,Ice,true);
        Label(FString::Printf(TEXT("%.1f SECONDS      /      R   PLAY AGAIN"),State->Elapsed),X,Y+22*S,1.4f,White,true);
    }
}
