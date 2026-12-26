#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SurgeMode.h"
#include "../ArenaMechanismProof.h"
#include "../ArenaTeamBots.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Solo Conduit. Only positions and two stationary opponents are staged.
// Input, damage, awards, the owner's meter and drum all run on game ticks.
class FSurgeLiveSession final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> Scene;
    TWeakObjectPtr<ASurgeRunner> Victims[2];
    int32 Frame=-1,Wait=0,Shots=0,Sent=0,Turns=0;
    float Deadline=-1.f;
    bool Fail(const TCHAR* Reason){
        Test.AddError(FString::Printf(TEXT("Conduit frame=%d sent=%d accepted=%d turns=%d %s"),
            Frame,Sent,Shots,Turns,Reason));
        return true;
    }

public:
    FSurgeLiveSession(FAutomationTestBase& T,UWorld* W):Test(T),Scene(W){}
    bool Update() override
    {
        auto* World=Scene.Get();
        auto* Mode=World?World->GetAuthGameMode<ASurgeMode>():nullptr;
        auto* State=World?World->GetGameState<ASurgeState>():nullptr;
        auto* PC=World?World->GetFirstPlayerController():nullptr;
        auto* Hero=PC?Cast<ASurgeRunner>(PC->GetPawn()):nullptr;
        if(!Hero || !Mode || !State || !PC->PlayerCameraManager || !Cast<ASurgeHUD>(PC->GetHUD()) ||
           !Hero->Scorecard() || !FApp::CanEverRender() || GUsingNullRHI)
            return Fail(TEXT("requires standalone rendered Surge"));
        if(Frame<0){
            if(++Wait>300) return Fail(TEXT("warmup timeout"));
            if(!State->Ready || State->Warmup>0.f) return false;
            if(!State->FreeRun || !State->bFromLobby || State->Layout!="Conduit" || State->Rules.Title!="SURGE" ||
               State->Playlist!="DM" || Mode->Players.Num()!=1 || Mode->Players[0]!=Hero || Hero->Scorecard()->Frags)
                return Fail(TEXT("expected fresh solo Conduit practice"));
            Hero->bReduced=Hero->bStableView=Hero->bCleanView=Hero->bMenu=false;
            Hero->EffectsPreset=1;
            Hero->PlayerFov=98.f;
            Deadline=Hero->LastAccepted;
            for(int32 I=0;I<2;++I){
                auto* C=World->SpawnActor<AArenaTeamController>();
                if(!C || !C->Prepare(14501+I,1,TEXT("Conduit rival"))) return Fail(TEXT("controller"));
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Enemy=World->SpawnActor<ASurgeRunner>(FVector(I?760.:-160.,180,90),FRotator(0,180,0),Params);
                if(!Enemy) return Fail(TEXT("target"));
                C->Possess(Enemy);
                Enemy->Slot=I+1;
                Enemy->Grace=Enemy->Shield=0.f;
                Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                Enemy->GetCharacterMovement()->SetComponentTickEnabled(false);
                if(!Enemy->Scorecard() || Enemy->Health!=100) return Fail(TEXT("target spawn"));
                Mode->Players.Add(Enemy);
                Victims[I]=Enemy;
            }
        }
        ++Frame;
        if(Frame>154 || FScreenshotRequest::IsScreenshotRequested() || !Victims[0].IsValid() || !Victims[1].IsValid() ||
           Hero->Health<=0 || PC->GetViewTarget()!=Hero || State->Winner>=0 || State->bLobbyOpen)
            return Fail(TEXT("lost live scene or capture"));
        const int32 Phase=Frame/64,Beat=Frame%64;
        const bool Inside=Phase==1;
        const int32 Count=Inside?3:1;
        auto* Target=Victims[Inside?1:0].Get();
        if(Beat==0){
            Hero->GetCharacterMovement()->StopMovementImmediately();
            if(!Hero->SetActorLocation(FVector(Inside?0.:-900.,180,92),false,nullptr,ETeleportType::TeleportPhysics))
                return Fail(TEXT("stage shooter"));
        }
        if(Phase<2 && Target->Health>0)
            PC->SetControlRotation((Target->GetActorLocation()+FVector(0,0,20)-Hero->Eyes->GetComponentLocation()).Rotation());
        if(Beat<12) return false;
        if((FVector(Hero->GetActorLocation()).Size2D()<=405.)!=Inside) return Fail(TEXT("wrong side of ring"));
        UStaticMeshComponent *Stock=nullptr,*Drum=nullptr;
        for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Hero)){
            if(!Part->bOnlyOwnerSee || !Part->IsVisible() || Part->bHiddenInGame || !Part->GetStaticMesh()) continue;
            if(Part->ComponentHasTag(TEXT("ArenaCollector"))) Stock=Part;
            if(Part->ComponentHasTag(TEXT("ArenaMechanism"))) Drum=Part;
        }
        if(!Stock || !Drum || Stock->GetAttachParent()!=Drum->GetAttachParent() ||
           Stock->GetStaticMesh()->GetName()!=TEXT("SM_Surge158") ||
           !ArenaMechanismProof::Complete(Stock->GetAttachParent()) ||
           !Stock->WasRecentlyRendered(.12f) || !Drum->WasRecentlyRendered(.12f))
            return Fail(TEXT("owner rifle and drum"));
        const int32 Slot=Stock->GetMaterialIndex(TEXT("Ion"));
        auto* Lamp=Slot<0?nullptr:Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Slot));
        if(!Lamp || !FMath::IsNearlyEqual(Lamp->K2_GetVectorParameterValue(TEXT("Signal")).R,float(Count),.001f))
            return Fail(TEXT("wrong ring signal"));
        if(Hero->LastAccepted!=Deadline){
            if(Hero->LastAccepted<=Deadline || Shots>=Sent || Phase>=2) return Fail(TEXT("stray discharge"));
            Deadline=Hero->LastAccepted;
            ++Shots;
            const int32 HP=FMath::Max(0,100-36*((Shots-1)%3+1));
            const int32 Points=Shots<3?0:Shots<6?1:4;
            UE_LOG(LogTemp,Display,TEXT("SURGE_LIVE accepted=%d hp=%d points=%d meter=%d frame=%d"),
                Shots,Target->Health,Hero->Scorecard()->Frags,Count,Frame);
            if(Target->Health!=HP || Hero->Scorecard()->Frags!=Points ||
               Target->Scorecard()->Deaths!=(HP==0?1:0)) return Fail(TEXT("hit or awarded points"));
        }
        const FTransform Pose=Drum->GetRelativeTransform();
        const FVector Pivot(0,0,-1.18);
        if(!Pose.TransformPosition(Pivot).Equals(Pivot,.002)) return Fail(TEXT("off-axis turn"));
        auto Capture=[&](const TCHAR* Label){
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
                FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s.png"),Label)),false,false);
        };
        if(Beat==20){
            const TCHAR* Name=Inside?TEXT("Charged"):Phase?TEXT("Returned"):TEXT("Outer");
            const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
            if(!View.bUseFirstPersonParameters) return Fail(TEXT("first-person projection"));
            for(int32 Row=0;Row<3;++Row){
                // Centers of the upward-pointing rear chevrons in Surge158.py.
                const FVector Tip(-6.191,0.,-.63+1.05*(Row-1)+.26);
                const FVector At=View.TransformWorldToFirstPerson(Stock->GetComponentTransform().TransformPosition(Tip),false);
                FVector2D Pixel;
                if(!PC->ProjectWorldLocationToScreen(At,Pixel) || Pixel.X<646 || Pixel.X>=1274 ||
                   Pixel.Y<366 || Pixel.Y>=714) return Fail(TEXT("chevron outside viewport"));
                UE_LOG(LogTemp,Display,TEXT("SURGE_LIVE view=%s row=%d x=%d y=%d"),Name,Row,
                    FMath::RoundToInt32(Pixel.X),FMath::RoundToInt32(Pixel.Y));
            }
            Capture(Name);
        }
        if(Phase<2 && Beat>=22){
            const int32 Shot=3*Phase+1+(Beat-22)/14;
            const int32 Age=(Beat-22)%14;
            if(Age==0 || Age==3){
                const bool Down=Age==0;
                PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                    Hero->Bindings.Key(EKeys::LeftMouseButton),Down?IE_Pressed:IE_Released,
                    Down?1.f:0.f,false,FPlatformTime::Cycles64()));
                if(Down) ++Sent;
            }
            const FQuat End(FVector::ForwardVector,FMath::DegreesToRadians(45.*Shot));
            if(Age==4){
                const FQuat Start(FVector::ForwardVector,FMath::DegreesToRadians(45.*(Shot-1)));
                const double Step=FMath::RadiansToDegrees(Start.AngularDistance(Pose.GetRotation()));
                if(Shots!=Shot || Step<1. || Step>=44.99 ||
                   FMath::Abs(Step+FMath::RadiansToDegrees(End.AngularDistance(Pose.GetRotation()))-45.)>.1)
                    return Fail(TEXT("no intermediate 45-degree stroke"));
                if(Shot%3==1) Capture(Inside?TEXT("ChargedShot"):TEXT("OuterShot"));
            }
            if(Age==13){
                if(Shots!=Shot || !Pose.GetRotation().Equals(End,.002)) return Fail(TEXT("drum did not index"));
                ++Turns;
            }
        }
        if(Frame<152) return false;
        if(Shots!=6 || Sent!=6 || Turns!=6 || Hero->Scorecard()->Frags!=4 ||
           !Pose.GetRotation().Equals(FQuat(FVector::ForwardVector,FMath::DegreesToRadians(270.)),.002))
            return Fail(TEXT("incomplete discharge or return"));
        UE_LOG(LogTemp,Display,TEXT("SURGE_LIVE complete shots=6 turns=6 points=1+3 meter=1-3-1"));
        return true;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurgeLiveTest,"ModArena.QA.SurgeLive",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSurgeLiveTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("SurgeLive"))){
        AddInfo(TEXT("Requires Tools/TestSurgeLive.ps1"));
        return true;
    }
    for(const auto& C:GEngine->GetWorldContexts()){
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetNetMode()==NM_Standalone){
            ADD_LATENT_AUTOMATION_COMMAND(FSurgeLiveSession(*this,C.World()));
            return true;
        }
    }
    AddError(TEXT("Requires standalone Conduit"));
    return false;
}
#endif
