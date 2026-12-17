#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "RawIndexBuffer.h"

// The bone attachment remains the fallback on meshes without CPU-readable skin data.
// Cache a full posed LOD only on impact frames, then evaluate three vertices per mark.
namespace
{
const FSkeletalMeshLODRenderData* ReadPose(USkeletalMeshComponent* Mesh,FSkinWeightVertexBuffer*& Weights)
{
    const auto* Render=Mesh->GetSkeletalMeshRenderData();
    if(!Render || Render->LODRenderData.IsEmpty() || Render->CurrentFirstLODIdx!=0) return nullptr;
    const auto& LOD=Render->LODRenderData[0];
    const auto* Index=LOD.MultiSizeIndexContainer.GetIndexBuffer();
    if(!Index || !Index->GetNeedsCPUAccess() || !LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData()) return nullptr;
    Weights=Mesh->GetSkinWeightBuffer(0);
    if(!Weights || !Weights->GetNeedsCPUAccess() || Weights->GetNumVertices()!=LOD.GetNumVertices()) return nullptr;
    return &LOD;
}

FQuat TriangleFrame(FVector A,FVector B,FVector C)
{
    return FRotationMatrix::MakeFromXZ(B-A,(B-A)^(C-A)).ToQuat();
}
}

void AImpactRig::BindContact(FName Bone,FVector& Point,USceneComponent* Mark,USceneComponent* Tip)
{
    FSkinWeightVertexBuffer* Weights=nullptr;
    const auto* LOD=ReadPose(Body,Weights);
    if(!LOD) return;
    const auto* Index=LOD->MultiSizeIndexContainer.GetIndexBuffer();
    if(SkinFrame!=GFrameCounter){
        TArray<FMatrix44f> Matrices;
        Body->CacheRefToLocalMatrices(Matrices);
        if(!Matrices.Num()) return;
        USkinnedMeshComponent::ComputeSkinnedPositions(Body,SkinPositions,Matrices,*LOD,*Weights);
        SkinFrame=GFrameCounter;
    }
    const auto Transform=Body->GetComponentTransform();
    const FVector P=Transform.InverseTransformPosition(Point);
    const FName Region=SelectJoint(Bone);
    double Best=FMath::Square(13.);
    FIntVector Chosen(-1,-1,-1);
    FVector Surface=P;
    for(const FSkelMeshRenderSection& Section:LOD->RenderSections){
        TBitArray<> Matches(false,Section.BoneMap.Num());
        for(int32 Slot=0;Slot<Section.BoneMap.Num();Slot++){
            FName Influence=Body->GetBoneName(Section.BoneMap[Slot]);
            Matches[Slot]=Influence==Bone || SelectJoint(Influence)==Region;
        }
        const uint32 End=Section.BaseIndex+3*Section.NumTriangles;
        if(End>uint32(Index->Num())) continue;
        for(uint32 I=Section.BaseIndex;I<End;I+=3){
            const int32 IA=Index->Get(I), IB=Index->Get(I+1), IC=Index->Get(I+2);
            const FVector A(SkinPositions[IA]), B(SkinPositions[IB]), C(SkinPositions[IC]);
            if(((B-A)^(C-A)).SizeSquared()<.00001) continue;
            const FVector Q=FMath::ClosestPointOnTriangleToPoint(P,A,B,C);
            const double D=(Q-P).SizeSquared();
            if(D>=Best) continue;
            // A close triangle from a crossing arm must not claim a torso hit.
            bool Influenced=false;
            for(int32 Vertex:{IA,IB,IC}){
                uint32 Offset=0, Limit=0;
                Weights->GetVertexInfluenceOffsetCount(Vertex,Offset,Limit);
                for(uint32 Slot=0;Slot<Limit;Slot++){
                    const int32 MapIndex=Weights->GetBoneIndex(Vertex,Slot);
                    if(MapIndex<Matches.Num() && Matches[MapIndex] && Weights->GetBoneWeight(Vertex,Slot)>0){
                        Influenced=true;
                        break;
                    }
                }
                if(Influenced) break;
            }
            if(!Influenced) continue;
            Chosen={IA,IB,IC};
            Surface=Q;
            Best=D;
        }
    }
    if(Chosen.X<0) return;
    const FVector A(SkinPositions[Chosen.X]), B(SkinPositions[Chosen.Y]), C(SkinPositions[Chosen.Z]);
    const FQuat Frame=Transform.GetRotation()*TriangleFrame(A,B,C);
    auto& Anchor=Anchors.AddDefaulted_GetRef();
    Anchor.Triangle=Chosen;
    Anchor.Weights=FMath::ComputeBaryCentric2D(Surface,A,B,C);
    Anchor.Mark=Mark;
    Anchor.Tip=Tip;
    const FVector World=Transform.TransformPosition(Surface);
    Mark->SetWorldLocation(World);
    if(Tip){
        Anchor.LocalOffset=Frame.UnrotateVector(Tip->GetComponentLocation()-Point);
        Anchor.LocalAngle=Frame.Inverse()*Tip->GetComponentQuat();
        Tip->SetWorldLocation(World+Frame.RotateVector(Anchor.LocalOffset));
    }
    Point=World;
}

void AImpactRig::FollowContacts()
{
    if(Anchors.IsEmpty()) return;
    FSkinWeightVertexBuffer* Weights=nullptr;
    const auto* LOD=ReadPose(Body,Weights);
    if(!LOD) return;
    TArray<FMatrix44f> Matrices;
    Body->CacheRefToLocalMatrices(Matrices);
    if(!Matrices.Num()) return;
    const auto Transform=Body->GetComponentTransform();
    auto Pose=[&](int32 Vertex){
        return FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Body,Vertex,*LOD,*Weights,Matrices));
    };
    for(const FGlassAnchor& Anchor:Anchors){
        auto* Mark=Anchor.Mark.Get();
        // A detached part takes ownership of its marks and tips.
        if(!Mark || Mark->GetAttachParent()!=Body) continue;
        const auto& T=Anchor.Triangle;
        const FVector A=Pose(T.X), B=Pose(T.Y), C=Pose(T.Z);
        if(((B-A)^(C-A)).SizeSquared()<.00001) continue;
        const auto& W=Anchor.Weights;
        const FVector World=Transform.TransformPosition(W.X*A+W.Y*B+W.Z*C);
        Mark->SetWorldLocation(World);
        if(auto* Tip=Anchor.Tip.Get()){
            const FQuat Frame=Transform.GetRotation()*TriangleFrame(A,B,C);
            Tip->SetWorldLocationAndRotation(World+Frame.RotateVector(Anchor.LocalOffset),Frame*Anchor.LocalAngle);
        }
        ++FollowUpdates;
    }
}
