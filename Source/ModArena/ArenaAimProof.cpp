#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

namespace ArenaAimProof
{
void Check(AArenaState& S,float Dt)
{
    static int Step=0;
    static float Time=0,StartFov=0,Before=0;
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto Finish=[&](bool Ok){
        if(Ok){UE_LOG(LogTemp,Display,TEXT("AIM passed pack=%s fov=%.1f"),*ArenaCatalog::Profile(&S),StartFov);}
        else{UE_LOG(LogTemp,Error,TEXT("AIM failed step=%d t=%.2f fov=%.2f fired=%.2f"),Step,Time,P?P->Eyes->FieldOfView:0,P?P->LastAccepted:0);}
        Step=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Step<0) return;
    if((Time+=Dt)>12 || S.GetNetMode()!=NM_Standalone) return Finish(false);
    if(!P || !P->Scorecard() || !S.Ready || S.Warmup>0 || S.bLobbyOpen || S.Elapsed<.22f) return;
    auto Key=[&](FKey Default,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),P->Bindings.Key(Default),
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Advance=[](){++Step;Time=0;};
    const bool Dual=ArenaCatalog::IsCircuit(&S);
    switch(Step){
    case 0:
        StartFov=P->Eyes->FieldOfView;
        Before=P->LastAccepted;
        if(StartFov<80 || StartFov>125 || P->WeaponFocus.Blend!=0) return Finish(false);
        if(!Dual && !S.BeamGame()){
            P->ServerPulse(true);
            if(P->LastAccepted!=Before) return Finish(false);
        }
        PC->SetControlRotation(FRotator(75,0,0));
        Key(EKeys::RightMouseButton,true); Advance(); break;
    case 1:
        if(Time<.28f) return;
        if(Dual){
            Key(EKeys::RightMouseButton,false);
            return Finish(P->LastAccepted>Before && P->Eyes->FieldOfView==StartFov && !P->WeaponFocus.Blend);
        }
        if(P->LastAccepted!=Before || !FMath::IsNearlyEqual(P->Eyes->FieldOfView,35.f) ||
           ArenaAim::FFocus::MouseRatio(35,StartFov)>=.5f) return Finish(false);
        Key(EKeys::LeftMouseButton,true); Advance(); break;
    case 2:
        if(Time<.065f) return;
        if(P->LastAccepted<=Before || P->Eyes->FieldOfView!=35) return Finish(false);
        Before=P->LastAccepted;
        Key(EKeys::LeftMouseButton,false); Key(EKeys::RightMouseButton,false); Advance(); break;
    case 3:
        if(Time<.25f) return;
        if(P->LastAccepted!=Before || P->Eyes->FieldOfView!=StartFov) return Finish(false);
        Key(EKeys::RightMouseButton,true); Advance(); break;
    case 4:
        if(Time<.2f) return;
        if(P->Eyes->FieldOfView!=35 || P->LastAccepted!=Before) return Finish(false);
        Key(EKeys::Escape,true); Advance(); break;
    case 5:
        if(Time<.08f) return;
        Key(EKeys::Escape,false); Key(EKeys::RightMouseButton,false);
        Finish(P->bMenu && P->WeaponFocus.Blend==0 && P->Eyes->FieldOfView==StartFov && P->LastAccepted==Before); break;
    }
}
}
#endif
