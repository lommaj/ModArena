#include "GoreLab.h"
#include "Camera/CameraActor.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"

// Opt-in offscreen capture. Run 60 fixed ticks per simulated second and
// present every captured frame at 24 fps for an uninterrupted slow-motion view.
void AGoreLab::CapturePreview()
{
    if(FParse::Param(FCommandLine::Get(),TEXT("CourierDistance"))){CheckDistance();return;}
    constexpr int Warmup=72, ResetFrames=28, Cut=84, Total=156;
    const int TickIndex=Step++-Warmup;
    const bool Cases=FParse::Param(FCommandLine::Get(),TEXT("PreviewCases"));
    const bool Timber=FParse::Param(FCommandLine::Get(),TEXT("PreviewTimber"));
    const bool Forearm=FParse::Param(FCommandLine::Get(),TEXT("PreviewForearm"));
    const bool Motion=FParse::Param(FCommandLine::Get(),TEXT("PreviewMotion"));
    const int Frame=Cases || Timber || Forearm || Motion || TickIndex<Cut?TickIndex:TickIndex-ResetFrames;
    auto SetCamera=[&](FVector Eye,FVector Focus,float Fov){
        auto* Camera=CastChecked<ACameraActor>(PC->GetViewTarget());
        Camera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        Camera->GetCameraComponent()->SetFieldOfView(Fov);
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    };
    if(Motion){
        if(TickIndex==-Warmup){
            Rig->bOffsetPane=true;
            Rig->Rebuild();
            SetCamera({-360,76,132},{0,0,103},37);
        }
        if(Frame<0) return;
        if(Frame<Total){
            const int32 Index=Frame/26;
            if(Frame%26==0){
                Rig->SetMotion(Index);
                if(!Rig->Clips[Index] || Rig->Sleeves.Num()!=2)
                    { UE_LOG(LogTemp,Error,TEXT("PREVIEW motion missing")); }
                else Rig->Body->SetPlayRate(Rig->Clips[Index]->GetPlayLength()*60.f/26.f);
            }
            const double T=FMath::Clamp((Frame-104.)/26.,0.,1.);
            Rig->Body->SetWorldLocation(Rig->Origin+FVector(0,0,158*T*(1-T)));
        }
    }else if(Forearm){
        const FName Joint=Rig->NearCaseArm();
        if(TickIndex==-Warmup){
            Rig->bOffsetPane=true;
            Rig->Rebuild();
        }
        if(Frame<0) return;
        if(Frame==0){
            const FVector P=Rig->Body->GetBoneLocation(Joint);
            SetCamera(P+FVector(-85,86,4),P+FVector(-3,0,-9),31);
        }
        if(Frame==28) Rig->Strike(Joint,Rig->Body->GetBoneLocation(Joint),true);
        if(Frame==60){
            auto* Socket=Rig->LastSocket.Get();
            if(Socket){
                const FVector P=Socket->GetComponentLocation();
                SetCamera(P+Socket->GetUpVector()*58+FVector(-12,48,0),P,27);
            }else UE_LOG(LogTemp,Error,TEXT("PREVIEW missing coupling"));
        }
        if(Frame==98 && !Rig->Flying.IsEmpty()){
            auto& Arm=Rig->Flying[0];
            auto* C=Arm.Rigid.Get();
            if(C && Arm.Authored){
                const FVector P=Arm.JointPosition();
                FVector Eye=P-C->GetUpVector()*68+FVector(-21,29,30);
                Eye.Z=FMath::Max(Eye.Z,26.);
                SetCamera(Eye,P+C->GetUpVector()*10,35);
                UE_LOG(LogTemp,Display,TEXT("PREVIEW forearm coupling and release"));
            }else UE_LOG(LogTemp,Error,TEXT("PREVIEW missing authored forearm"));
        }
    }else if(Timber){
        if(TickIndex==-Warmup){
            Rig->bTimber=true;
            Rig->bOffsetPane=true;
            Rig->Rebuild();
            SetCamera({-222,101,127},{-45,22,103},39);
        }
        if(Frame<0) return;
        if(Frame==6 || Frame==18){
            FHitResult Hit;
            if(!GetWorld()->LineTraceSingleByChannel(Hit,{-150,32,100},{0,32,100},ECC_Visibility) ||
                !Rig->HitTimber(Hit,false,FVector::ForwardVector))
                UE_LOG(LogTemp,Error,TEXT("PREVIEW timber ray failed"));
        }
        if(Frame==43) SetCamera({-153,275,155},{-33,0,92},49);
        if(Frame==49 || Frame==106) Rig->BlastAt({-95,0,119});
        if(Frame==99){
            UE_LOG(LogTemp,Display,TEXT("PREVIEW timber split=%d protected hp=%d"),Rig->BrokenPlanks,Rig->Health);
            if(Rig->BrokenPlanks!=7 || !Rig->Removed.IsEmpty() || Rig->Health<65)
                UE_LOG(LogTemp,Error,TEXT("PREVIEW timber protection failed"));
            SetCamera({-236,207,157},{-14,0,93},53);
        }
    }else if(Cases){
        if(TickIndex==-Warmup){
            Rig->bCases=true;
            Rig->Rebuild();
            SetCamera({-285,-15,159},{-24,63,96},44);
        }
        if(Frame<0) return;
        if(Frame==8){
            const FName Joint=Rig->NearCaseArm();
            Rig->Strike(Joint,Rig->Body->GetBoneLocation(Joint),true);
        }
        if(Frame==26) SetCamera({-196,16,140},{-10,80,87},32);
        if(Frame==78){
            UE_LOG(LogTemp,Display,TEXT("PREVIEW cases contacts=%d limb=%d"),Rig->CaseContacts,Rig->LimbContacts);
            if(!Rig->LimbContacts) UE_LOG(LogTemp,Error,TEXT("PREVIEW no arm contact"));
            SetCamera({-425,102,172},{12,60,87},59);
        }
        if(Frame==86) Rig->BlastAt({-25,58,0});
    }else{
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
    }
    if(Frame<Total){
        const FString Name=FString::Printf(TEXT("PreviewFrames/Frame%04d.png"),Frame);
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,false,false);
    }else if(Frame==Total+2){
        if(Cases && !Rig->Cases.ContainsByPredicate([](const auto& Item){
            return Item.WaveHit && Item.Mesh.IsValid() && Item.Mesh->GetComponentLocation().Y>120;
        })) UE_LOG(LogTemp,Error,TEXT("PREVIEW no case movement"));
        if(Motion){
            if(Rig->MotionIndex!=5) UE_LOG(LogTemp,Error,TEXT("PREVIEW landing failed"));
            UE_LOG(LogTemp,Display,TEXT("PREVIEW motion clips=6"));
        }else if(Rig->Removed.IsEmpty()) UE_LOG(LogTemp,Error,TEXT("PREVIEW wave failed"));
        if(Rig->LabPreset==2 && !Motion){
            UE_LOG(LogTemp,Display,TEXT("PREVIEW excessive active pool=%d"),Rig->SoftMeshes.Num());
            if(Rig->SoftPieces.IsEmpty() || Rig->SoftMeshes.Num()>AImpactRig::SoftLimit)
                UE_LOG(LogTemp,Error,TEXT("PREVIEW missing excessive pieces"));
        }
        UE_LOG(LogTemp,Display,TEXT("PREVIEW complete frames=%d"),Total);
        FPlatformMisc::RequestExit(false);
    }
}

// Opt-in rendered test. Change projected size without putting the camera
// behind the walls of the test room, then replay identical close-up poses.
void AGoreLab::CheckDistance()
{
    const double Now=FPlatformTime::Seconds();
    const double Ms=(Now-LastDistanceTick)*1000.;
    LastDistanceTick=Now;
    auto* Cam=CastChecked<ACameraActor>(PC->GetViewTarget());
    if(Step==0){
        Rig->bOffsetPane=true;
        Rig->Rebuild();
        const FVector Eye(-360,76,132);
        Cam->SetActorLocationAndRotation(Eye,(FVector(0,0,103)-Eye).Rotation());
    }
    const int Pass=Step/240, Frame=Step++%240;
    const int AutoIndex=Frame/48;
    const int Level=Pass?Pass-1:FMath::Min(AutoIndex,4-AutoIndex);
    if(!Pass && Frame%48==0){
        const float Fov[]={42,110,154};
        Cam->GetCameraComponent()->SetFieldOfView(Fov[Level]);
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    }
    if(Pass && Frame==0){
        DistanceTimes.Reset();
        Cam->GetCameraComponent()->SetFieldOfView(42);
        Rig->Body->SetForcedLOD(Pass);
    }
    if(Pass && Frame>=30){
        const int Clip=(Frame-30)/35;
        if((Frame-30)%35==0){
            Rig->SetMotion(Clip);
            if(!Rig->Clips.IsValidIndex(Clip) || !Rig->Clips[Clip]){
                UE_LOG(LogTemp,Error,TEXT("DISTANCE missing clip"));
                FPlatformMisc::RequestExit(false);
                return;
            }
            Rig->Body->SetPlayRate(Rig->Clips[Clip]->GetPlayLength()*60.f/35.f);
        }
        DistanceTimes.Add(Ms);
        if(Rig->Sleeves.Num()!=2) ++DistanceFailures;
        for(const auto& Item:Rig->Sleeves){
            const FVector A=Rig->Body->GetBoneLocation(Item.Key);
            const FVector B=Rig->Body->GetBoneLocation(Item.Key=="lowerarm_l"?FName("hand_l"):FName("hand_r"));
            const auto* Shell=Item.Value.Get();
            if(!Shell || A.ContainsNaN() || B.ContainsNaN() || !Shell->GetComponentLocation().Equals(A,.25) ||
                (Shell->GetUpVector()|(B-A).GetSafeNormal())<.98) ++DistanceFailures;
        }
    }
    if((!Pass && Frame%48==47) || (Pass && Frame>=30)){
        const int Actual=Rig->Body->GetPredictedLODLevel();
        if(!Pass) UE_LOG(LogTemp,Display,TEXT("DISTANCE auto expected=%d actual=%d"),Level,Actual);
        if(Actual!=Level || Rig->Model!=2) ++DistanceFailures;
    }
    if(Pass && Frame==239){
        DistanceTimes.Sort();
        UE_LOG(LogTemp,Display,TEXT("DISTANCE level=%d samples=%d wall_median=%.3f wall_p95=%.3f failures=%d"),
            Level,DistanceTimes.Num(),DistanceTimes[104],DistanceTimes[199],DistanceFailures);
        if(Pass==3){
            if(DistanceFailures){UE_LOG(LogTemp,Error,TEXT("DISTANCE verification failed"));}
            else {UE_LOG(LogTemp,Display,TEXT("DISTANCE complete"));}
            FPlatformMisc::RequestExit(false);
        }
    }
}
