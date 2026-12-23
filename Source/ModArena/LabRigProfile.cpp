#include "LabRigProfile.h"
#include "GoreLab.h"
#include "ArenaAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"

void AImpactRig::SetMotion(int32 Index)
{
    MotionIndex=Clips.IsValidIndex(Index) && Clips[Index]?Index:0;
    LabVelocity=FVector::ZeroVector;
    if(!Body || !Clips.IsValidIndex(MotionIndex) || !Clips[MotionIndex]) return;
    if(bLocomotionLab && MotionIndex<=3){
        Body->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
        if(auto* Pose=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance())){
            const FVector Forward(-1,0,0);
            const FVector Heading=MotionIndex==1?Forward:MotionIndex==2?FVector(0,-1,0):
                MotionIndex==3?FVector(0,1,0):FVector::ZeroVector;
            LabVelocity=Heading*480.;
            Pose->SetMotionState(LabVelocity,Forward,0.f,false);
        }
    }else Body->PlayAnimation(Clips[MotionIndex],true);
    Status=FString::Printf(TEXT("%s   /   %s"),bRelay?TEXT("RELAY-01"):TEXT("BASE"),RelayRig::Clips[MotionIndex].Label);
}

void AImpactRig::TestRigProfile()
{
    const bool WasLab=LabMode;
    LabMode=false;
    for(bool Variant:{true,false}){
        bRelay=Variant;
        Rebuild();
        const auto* Physics=Body->GetPhysicsAsset();
        if(const auto* Render=Body->GetSkeletalMeshRenderData(); Variant && Render && !Render->LODRenderData.IsEmpty()){
            const auto& LOD=Render->LODRenderData[0];
            int32 Triangles=0;
            for(const auto& Section:LOD.RenderSections) Triangles+=Section.NumTriangles;
            if(Model==2 && (Triangles!=30752 || LOD.RenderSections.Num()!=7 || Body->GetNumBones()!=89))
                UE_LOG(LogTemp,Error,TEXT("LAB courier source geometry mismatch"));
            UE_LOG(LogTemp,Display,TEXT("LAB rig detail model=%d LOD0 triangles=%d sections=%d LODs=%d"),
                Model,Triangles,LOD.RenderSections.Num(),Render->LODRenderData.Num());
        }
        int32 Regions=0;
        for(const auto Joint:RelayRig::Regions){
            if(SelectJoint(Joint)!=Joint || !Physics || Physics->FindBodyIndex(Joint)==INDEX_NONE){
                UE_LOG(LogTemp,Error,TEXT("LAB no mapped body for %s"),*Joint.ToString());
                continue;
            }
            ++Regions;
        }
        const double Height=Body->GetBoneLocation("head").Z-Body->GetBoneLocation("foot_l").Z;
        if(Height<110 || Height>220 || !Body->GetComponentScale().Equals(FVector::OneVector,.001) ||
            Sleeves.Num()!=(Variant?2:0))
            UE_LOG(LogTemp,Error,TEXT("LAB rig dimensions or sleeves failed height=%.2f"),Height);
        int32 Animated=0;
        for(int32 I=0;I<Clips.Num();++I){
            auto* Clip=Clips[I].Get();
            if(!Clip || Clip->GetSkeleton()!=Body->GetSkeletalMeshAsset()->GetSkeleton() || Clip->GetPlayLength()<=0){
                UE_LOG(LogTemp,Error,TEXT("LAB clip compatibility failed %s"),RelayRig::Clips[I].Label);
                continue;
            }
            SetMotion(I);
            auto Pose=[&](float Alpha){
                Body->SetPosition(Alpha*Clip->GetPlayLength(),false);
                Body->TickAnimation(0.f,false);
                Body->RefreshBoneTransforms();
            };
            Pose(.09f);
            TArray<FVector> Start;
            for(auto Joint:RelayRig::Regions) Start.Add(Body->GetBoneLocation(Joint));
            Pose(.53f);
            double Peak=0;
            for(int32 J=0;J<Start.Num();++J){
                const FVector P=Body->GetBoneLocation(RelayRig::Regions[J]);
                if(P.ContainsNaN()) UE_LOG(LogTemp,Error,TEXT("LAB nonfinite pose"));
                Peak=FMath::Max(Peak,FVector::Distance(P,Start[J]));
            }
            if(Peak>.01) ++Animated;
            else UE_LOG(LogTemp,Error,TEXT("LAB stationary clip %s"),*Clip->GetName());
            for(const auto& Item:Sleeves){
                const FVector Elbow=Body->GetBoneLocation(Item.Key);
                const FVector Wrist=Body->GetBoneLocation(Item.Key=="lowerarm_l"?FName("hand_l"):FName("hand_r"));
                const auto* Shell=Item.Value.Get();
                if(!Shell || !Shell->GetComponentLocation().Equals(Elbow,.25) ||
                    (Shell->GetUpVector()|(Wrist-Elbow).GetSafeNormal())<.98)
                    UE_LOG(LogTemp,Error,TEXT("LAB gauntlet alignment failed %s %s"),*Item.Key.ToString(),*Clip->GetName());
            }
        }
        Strike("missing_region",Origin,true);
        if(Hits || !Removed.IsEmpty() || !SelectJoint("missing_region").IsNone())
            UE_LOG(LogTemp,Error,TEXT("LAB absent bone rejection failed"));
        // Distal-to-proximal chains preserve earlier fragments. A removed parent
        // also blocks subsequent child events, even with a newer sequence number.
        for(const auto Joint:{FName("hand_l"),FName("lowerarm_l"),FName("upperarm_l"),
            FName("lowerarm_r"),FName("upperarm_r"),FName("foot_l"),FName("calf_l"),
            FName("thigh_l"),FName("foot_r"),FName("calf_r"),FName("thigh_r"),FName("head")})
            Strike(Joint,Body->GetBoneLocation(Joint),true);
        Strike("hand_r",Origin,true);
        if(Removed.Num()!=12 || Hits!=12 || LooseCount()!=12 || !Fallen || !Body->IsSimulatingPhysics("pelvis"))
            UE_LOG(LogTemp,Error,TEXT("LAB chained removals or ragdoll failed hits=%d loose=%d"),Hits,LooseCount());
        UE_LOG(LogTemp,Display,TEXT("LAB profile %s v%d model=%d height=%.1f mapped=%d animated=%d chained=%d"),
            Model==2?(Variant?RelayRig::CourierId:TEXT("courier-base")):(Variant?RelayRig::Id:TEXT("template")),
            RelayRig::Revision,Model,Height,Regions,Animated,Hits);
        Rebuild();
        Strike("hand_r",Body->GetBoneLocation("hand_r"),true);
        if(Removed.Num()!=1 || !Removed.Contains("hand_r"))
            UE_LOG(LogTemp,Error,TEXT("LAB mirrored hand failed"));
    }
    bRelay=true;
    LabMode=WasLab;
    Rebuild();
}
