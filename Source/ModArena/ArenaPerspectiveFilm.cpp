#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GoreLab.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace ArenaPerspective
{
// A standalone presentation fixture. No inventory writes, shot RPCs, lens
// changes to the world or gameplay movement bindings. Reuse the normal local
// animation, attached collector, mirrored hand and mounted shot flash.
class FTake final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Runner;
    FString Folder;
    int32 Cut=0,Frame=-20;
    FVector CameraSample[90];
    const FVector NearTarget{-1310,-84,0};
    const FVector FarTarget{-845,61,0};
    bool Fail(const TCHAR* Why){
        Test.AddError(FString::Printf(TEXT("Perspective cut=%d frame=%d %s"),Cut,Frame,Why));
        return true;
    }
    bool PlaceTarget(AArenaState* S,FVector Point)
    {
        auto* Rig=S->GetWorld()->SpawnActor<AImpactRig>();
        if(!Rig) return false;
        Rig->Origin=Point;
        Rig->Model=0;
        Rig->Rebuild();
        auto* Mesh=Rig->Body.Get();
        if(!Mesh) return false;
        ArenaOpponent::Dress(Mesh,0,-1,false,TEXT("/Game/Rigs/Roster/SK_Q3_Ranger"));
        Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        Mesh->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
        Mesh->InitAnim(true);
        ArenaBotMotion::Update(Mesh,FVector::ZeroVector,{-1.,0.,0.},0,false,ArenaCatalog::EForm::Pulse);
        for(int32 I=0;I<20;++I) Mesh->TickAnimation(.05f,false);
        Mesh->RefreshBoneTransforms();
        Mesh->bPauseAnims=true;
        return AttachArenaCoreRow(S,Mesh,ArenaCatalog::Base[0])!=nullptr;
    }
public:
    FTake(FAutomationTestBase& T,AArenaRunner& P,const FString& Dir):Test(T),Runner(&P),Folder(Dir){}
    ~FTake() override{ArenaView::Review={};}
    bool Update() override
    {
        auto* P=Runner.Get();
        auto* S=P?P->GetWorld()->GetGameState<AArenaState>():nullptr;
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        if(!S || !PC || !PC->PlayerCameraManager || !P->Eyes || !S->Ready) return Fail(TEXT("lost camera"));
        auto* Move=P->GetCharacterMovement();
        if(Cut==0 && Frame==-20){
            if(!PlaceTarget(S,NearTarget) || !PlaceTarget(S,FarTarget)) return Fail(TEXT("target rig"));
            S->Surface({-1390,-84,50},{34,148,100},FLinearColor(.24f,.29f,.31f),1,true);
            S->Panel({-1390,-84,94},{36,148,5},FLinearColor(.93f,.52f,.07f),0,false);
            if(PC->GetHUD()) PC->GetHUD()->bShowHUD=false;
            P->SetActorTickEnabled(false);
            Move->SetComponentTickEnabled(false);
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->Eyes->SetRelativeLocation({0,0,66});
            P->Eyes->SetFieldOfView(106);
            P->bCleanView=P->bReduced=false;
            P->EffectsPreset=1;
            P->Confirm=P->NextPulse=P->Hurt=0;
        }
        const auto& Item=Cut%3==0?ArenaCatalog::Rows(TEXT("salt"))[1]:Cut%3==1?ArenaCatalog::Circuit[2]:ArenaCatalog::Base[5];
        ArenaView::Review={P,&Item,Cut<3};
        // Repeat exactly the same 30 Hz lateral pass and 40 cm squat in both
        // takes. The pawn eye offset stays unchanged throughout.
        const double A=FMath::SmoothStep(16.,40.,double(Frame));
        const double B=FMath::SmoothStep(40.,64.,double(Frame));
        const double Down=FMath::SmoothStep(42.,52.,double(Frame))-FMath::SmoothStep(62.,72.,double(Frame));
        const double Side=56.*(A-B);
        const double Previous=P->GetActorLocation().Y;
        P->SetActorLocation({-1850.,Side,92.-40.*Down},false,nullptr,ETeleportType::TeleportPhysics);
        Move->MovementMode=MOVE_Walking;
        Move->Velocity={0.,30.*(Side-Previous),0.};
        P->bStableView=Frame==-20;
        const int32 Since=Frame>=75?Frame-75:Frame-27;
        P->Flash=Since<0?0.f:FMath::Max(0.f,.085f-float(Since)/30.f);
        P->UpdateViewModel(S,1.f/30);
        PC->PlayerCameraManager->UpdateCamera(1.f/30);
        if(Frame>=0){
            const auto& Camera=PC->PlayerCameraManager->GetCameraCacheView();
            if(!FMath::IsNearlyEqual(Camera.FOV,106.f,.01f) || !Camera.Rotation.Equals(FRotator::ZeroRotator,.01))
                return Fail(TEXT("world lens or aim changed"));
            if(!Cut) CameraSample[Frame]=Camera.Location;
            else if(!CameraSample[Frame].Equals(Camera.Location,.05)) return Fail(TEXT("camera path mismatch"));
            if(Frame==0 || Frame==56){
                FVector2D Top,Bottom,FarTop,FarBottom,Edge;
                if(!PC->ProjectWorldLocationToScreen(NearTarget+FVector(0,0,180),Top) ||
                   !PC->ProjectWorldLocationToScreen(NearTarget,Bottom) ||
                   !PC->ProjectWorldLocationToScreen(FarTarget+FVector(0,0,180),FarTop) ||
                   !PC->ProjectWorldLocationToScreen(FarTarget,FarBottom) ||
                   !PC->ProjectWorldLocationToScreen({-1390,-84,100},Edge)) return Fail(TEXT("target projection"));
                UE_LOG(LogTemp,Display,TEXT("PERSPECTIVE cut=%d frame=%d eye=%.2f fov=%.1f lens=%.1f nearPx=%.2f farPx=%.2f coverY=%.2f"),
                    Cut,Frame,Camera.Location.Z,Camera.FOV,Camera.FirstPersonFOV,Bottom.Y-Top.Y,FarBottom.Y-FarTop.Y,Edge.Y);
            }
            if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("outstanding image"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Rig%03d.png"),Cut*90+Frame),false,false);
        }
        if(++Frame==90){
            Frame=-20;
            if(++Cut==6) return true;
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPerspectiveFilm,"ModArena.Gear.PerspectiveFilm",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaPerspectiveFilm::RunTest(const FString&)
{
    FString Dir;
    if(!FParse::Value(FCommandLine::Get(),TEXT("PerspectiveFilm="),Dir)){
        AddInfo(TEXT("Requires the isolated Tools/PreviewPerspective.ps1 process"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& C:GEngine->GetWorldContexts())
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetNetMode()==NM_Standalone) World=C.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* S=World?World->GetGameState<AArenaState>():nullptr;
    if(!P || !S || !S->FreeRun || S->Layout!="PumpHouse" || !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){
        AddError(TEXT("Expected offline Pump House practice"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaPerspective::FTake(*this,*P,Dir));
    return true;
}
#endif
