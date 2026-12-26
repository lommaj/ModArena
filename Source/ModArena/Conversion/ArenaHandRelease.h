#pragma once

#include "../Core/ArenaRunner.h"
#include "../ArenaGripPose.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/App.h"
#include "RHI.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// Capture one real pose at release. No replicated hand transform and no
// attachment to a moving thrower. Only the local shell leaves the flight path.
struct FArenaHandRelease
{
    FVector Hand,First,Previous;
    FQuat Rotation=FQuat::Identity;
    double Scale=1.,Start=-1.,SampleTime=0.;
    bool Prime=false;
    TWeakObjectPtr<AActor> Viewer;
    TWeakObjectPtr<AArenaRunner> Source;

    static TSharedPtr<FArenaHandRelease> Sample(AActor& Grenade,int32 Player,uint32 Life,double Stamp,FName Primed=NAME_None)
    {
        auto* W=Grenade.GetWorld();
        if(!W || W->GetNetMode()==NM_DedicatedServer || Player==INDEX_NONE || Stamp<0. ||
           !FApp::CanEverRender() || GUsingNullRHI) return {};
        const auto* State=W->GetGameState<AArenaState>();
        const auto* PC=W->GetFirstPlayerController();
        if(!State || !PC || !PC->PlayerCameraManager || !PC->GetViewTarget()) return {};
        const double Age=State->GetServerWorldTimeSeconds()-Stamp;
        if(Age<-.05 || Age>.10) return {};
        AArenaRunner* Hero=nullptr;
        for(const auto& Card:State->PlayerArray)
            if(Card && Card->GetPlayerId()==Player){Hero=Cast<AArenaRunner>(Card->GetPawn()); break;}
        if(!IsValid(Hero) || Hero->Health<=0 || Hero->Frozen || Hero->Wounds.Life!=Life ||
           !Hero->Eyes || Hero->IsHidden() || FVector::Dist(Hero->Eyes->GetComponentLocation(),Grenade.GetActorLocation())>135.) return {};
        auto Pose=MakeShared<FArenaHandRelease>();
        Pose->Viewer=PC->GetViewTarget();
        Pose->Source=Hero;
        Pose->SampleTime=W->GetTimeSeconds();
        const auto Live=[](const UPrimitiveComponent* C){
            return IsValid(C) && C->IsRegistered() && C->IsVisible() && !C->bHiddenInGame;
        };
        if(PC->GetViewTarget()==Hero){
            // A follow camera must never read another player's prime rig.
            if(PC->GetPawn()!=Hero || !Hero->IsLocallyControlled() || Hero->bCleanView || Hero->bMenu) return {};
            const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
            if(View.FirstPersonScale<=0. || View.FirstPersonFOV<=0.) return {};
            auto OwnerPart=[&](const UPrimitiveComponent* Part){
                return Live(Part) && Part->bOnlyOwnerSee && !Part->bOwnerNoSee && Part->IsAttachedTo(Hero->Eyes) &&
                    Part->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson;
            };
            FVector Point;
            double Size=1.;
            if(!Primed.IsNone()){
                const UStaticMeshComponent* Prop=nullptr;
                for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Hero))
                    if(Part->ComponentHasTag(TEXT("ArenaPrimeProp")) && OwnerPart(Part) && Part->GetStaticMesh() &&
                       Part->GetStaticMesh()->GetFName()==Primed){Prop=Part; break;}
                if(!Prop || !OwnerPart(Cast<UPrimitiveComponent>(Prop->GetAttachParent()))) return {};
                Pose->Prime=true;
                Point=Prop->GetComponentLocation();
                Size=Prop->GetComponentScale().X;
                Pose->Rotation=Prop->GetComponentQuat();
            }else{
                // Salt lowers its gun. Use the exposed side of the existing
                // support glove only on kits that actually draw that glove.
                UPoseableMeshComponent* HandMesh=nullptr;
                for(auto* Part:TInlineComponentArray<UPoseableMeshComponent*>(Hero))
                    if(Part->ComponentHasTag(TEXT("ArenaSupportGrip")) && OwnerPart(Part) &&
                       Part->GetBoneIndex(TEXT("middle_01"))!=INDEX_NONE){HandMesh=Part; break;}
                if(!HandMesh) return {};
                Point=HandMesh->GetBoneTransformByName(TEXT("middle_01"),EBoneSpaces::WorldSpace).GetLocation();
                Point-=View.Rotation.RotateVector(FVector::RightVector)*5.;
            }
            Pose->Hand=View.TransformWorldToFirstPerson(Point,false);
            Pose->Scale=Size*View.FirstPersonScale*View.CalculateFirstPersonFOVCorrectionFactor();
            if((Pose->Hand-View.Location).Dot(View.Rotation.Vector())<10. || !(Pose->Scale>.05 && Pose->Scale<2.)) return {};
        }else{
            const auto* Rig=Hero->GetMesh();
            if(!Live(Rig) || Rig->bOnlyOwnerSee || !Rig->GetSkeletalMeshAsset() ||
               Rig->GetBoneIndex(TEXT("hand_l"))==INDEX_NONE || Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("hand_l")))) return {};
            Pose->Hand=Rig->GetSocketTransform(TEXT("hand_l")).TransformPosition(ArenaGripPose::SupportPalmLocalOffset())
                -Hero->GetActorRightVector()*6.;
        }
        FCollisionQueryParams Q(SCENE_QUERY_STAT(HandRelease),false,Hero);
        Q.AddIgnoredActor(&Grenade);
        if(Pose->Hand.ContainsNaN() || FVector::Dist(Grenade.GetActorLocation(),Pose->Hand)>150. ||
           W->LineTraceTestByChannel(Hero->Eyes->GetComponentLocation(),Pose->Hand,ECC_Visibility,Q)) return {};
        return Pose;
    }

    // Preserve the original interpolator and contact trace independently
    // of the draw offset. Never reacquire a hand after a camera cut or hit.
    FVector Draw(AActor& Grenade,UStaticMeshComponent& Shell,FVector Flight,double NormalSize)
    {
        auto* W=Grenade.GetWorld();
        const auto* PC=W->GetFirstPlayerController();
        const bool Initial=Start<0.;
        if(Initial){Start=W->GetTimeSeconds(); First=Flight;}
        Previous=Flight;
        const double Age=W->GetTimeSeconds()-Start;
        const double Progress=FMath::Max(Age/.15,FVector::Distance(First,Flight)/155.);
        const double Blend=FMath::SmoothStep(0.,1.,Progress);
        const FVector Drawn=FMath::Lerp(Hand+(Flight-First)*.68,Flight,Blend);
        FCollisionQueryParams Q(SCENE_QUERY_STAT(HandReleaseCover),false,Source.Get());
        Q.AddIgnoredActor(&Grenade);
        if(!PC || !Viewer.IsValid() || PC->GetViewTarget()!=Viewer.Get() || Progress>=1. || Start-SampleTime>.10 ||
           W->LineTraceTestByChannel(Flight,Drawn,ECC_Visibility,Q)){
            Shell.SetWorldScale3D(FVector(NormalSize));
            if(Prime) Shell.SetWorldRotation(Grenade.GetActorQuat());
            Start=-2.;
            return Flight;
        }
        Shell.SetWorldScale3D(FVector(FMath::Lerp(Scale,NormalSize,Blend)));
        if(Prime) Shell.SetWorldRotation(FQuat::Slerp(Rotation,Grenade.GetActorQuat(),Blend));
#if WITH_EDITOR
        if(Initial) UE_LOG(LogTemp,Display,TEXT("HANDOFF shell=%s prime=%d scale=%.4f from=%s flight=%s engine=%llu"),
            *GetNameSafe(Shell.GetStaticMesh()),int32(Prime),Scale,*Hand.ToString(),*Flight.ToString(),uint64(GFrameCounter));
#endif
        return Drawn;
    }
};
