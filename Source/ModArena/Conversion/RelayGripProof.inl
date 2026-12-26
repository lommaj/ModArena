// Included by RelayFilm.cpp only in the opt-in editor film fixture.
#if WITH_EDITOR
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "StaticMeshResources.h"

static bool ExportRelayGrip(UPoseableMeshComponent& Glove,const UStaticMeshComponent& Prop,const FString& Path)
{
    const UStaticMesh* Mesh=Prop.GetStaticMesh();
    const auto* Shell=Mesh?Mesh->GetRenderData():nullptr;
    const auto* Skin=Glove.GetSkeletalMeshRenderData();
    if(Prop.GetAttachParent()!=&Glove || !Prop.GetAttachSocketName().IsNone() ||
       !Shell || Shell->LODResources.IsEmpty() || !Skin || Skin->LODRenderData.IsEmpty() ||
       Skin->CurrentFirstLODIdx!=0) return false;
    const auto& Body=Shell->LODResources[0];
    const auto& Points=Body.VertexBuffers.PositionVertexBuffer;
    const auto& LOD=Skin->LODRenderData[0];
    const auto* Weights=Glove.GetSkinWeightBuffer(0);
    if(!Points.GetVertexData() || !LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() ||
       !Weights || !Weights->GetNeedsCPUAccess() || Weights->GetNumVertices()!=LOD.GetNumVertices()) return false;

    // Do not refresh the pose here. Use the same matrices available to the renderer.
    TArray<FMatrix44f> Matrices;
    Glove.CacheRefToLocalMatrices(Matrices);
    if(Matrices.IsEmpty()) return false;
    TArray<FVector3f> Posed;
    USkinnedMeshComponent::ComputeSkinnedPositions(&Glove,Posed,Matrices,LOD,*Weights);
    if(Posed.IsEmpty() || uint32(Posed.Num())!=Weights->GetNumVertices()) return false;
    TArray<FName> Dominant;
    Dominant.SetNum(Posed.Num());
    for(const auto& Section:LOD.RenderSections){
        if(uint64(Section.BaseVertexIndex)+Section.NumVertices>uint64(Posed.Num())) return false;
        for(uint32 V=Section.BaseVertexIndex;V<Section.BaseVertexIndex+Section.NumVertices;++V){
            uint16 Best=0;
            for(uint32 K=0;K<Weights->GetMaxBoneInfluences();++K){
                const uint16 Weight=Weights->GetBoneWeight(V,K);
                if(Weight<=Best) continue;
                const int32 Local=int32(Weights->GetBoneIndex(V,K));
                if(!Section.BoneMap.IsValidIndex(Local)) return false;
                Dominant[V]=Glove.GetBoneName(Section.BoneMap[Local]);
                Best=Weight;
            }
        }
    }

    // Both triangle soups in common glove-local centimetres, before camera projection.
    const FTransform Mount=Prop.GetRelativeTransform();
    const FVector Seat=Mount.GetTranslation();
    if(Mount.ContainsNaN()) return false;
    FString Json=FString::Printf(TEXT("{\"prop\":\"%s\",\"seat\":[%.7f,%.7f,%.7f],\"yaw\":%.7f,\"scale\":%.7f"),
        *Mesh->GetName(),Seat.X,Seat.Y,Seat.Z,Mount.Rotator().Yaw,Mount.GetScale3D().X);
    for(const TCHAR* Digit:{TEXT("ring"),TEXT("pinky")}){
        const FName Bone(*(FString(Digit)+TEXT("_01")));
        if(Glove.GetBoneIndex(Bone)==INDEX_NONE) return false;
        const FVector Pivot=Glove.GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace).GetTranslation();
        if(Pivot.ContainsNaN()) return false;
        Json.Appendf(TEXT(",\"%s\":[%.7f,%.7f,%.7f]"),Digit,Pivot.X,Pivot.Y,Pivot.Z);
    }
    Json+=TEXT(",\"bones\":[");
    for(int32 V=0;V<Dominant.Num();++V){
        if(Dominant[V].IsNone()) return false;
        Json.Appendf(TEXT("%s\"%s\""),V?TEXT(","):TEXT(""),*Dominant[V].ToString());
    }
    auto WriteMesh=[&](const TCHAR* Name,int32 Count,auto Position,const auto& Indices){
        if(Count<=0 || Indices.Num()<=0 || Indices.Num()%3) return false;
        Json.Appendf(TEXT("],\"%s\":["),Name);
        for(int32 V=0;V<Count;++V){
            const FVector P=Position(V);
            if(P.ContainsNaN()) return false;
            Json.Appendf(TEXT("%s[%.7f,%.7f,%.7f]"),V?TEXT(","):TEXT(""),P.X,P.Y,P.Z);
        }
        Json.Appendf(TEXT("],\"%sFaces\":["),Name);
        for(int32 I=0;I<Indices.Num();I+=3){
            const uint32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
            if(A>=uint32(Count) || B>=uint32(Count) || C>=uint32(Count)) return false;
            Json.Appendf(TEXT("%s[%u,%u,%u]"),I?TEXT(","):TEXT(""),A,B,C);
        }
        return true;
    };
    TArray<uint32> Faces;
    LOD.MultiSizeIndexContainer.GetIndexBuffer(Faces);
    if(!WriteMesh(TEXT("hand"),Posed.Num(),[&](int32 V){return FVector(Posed[V]);},Faces) ||
       !WriteMesh(TEXT("shell"),int32(Points.GetNumVertices()),[&](int32 V){
           return Mount.TransformPosition(FVector(Points.VertexPosition(V)));
       },Body.IndexBuffer.GetArrayView())) return false;
    Json+=TEXT("]}");
    return FFileHelper::SaveStringToFile(Json,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
#endif
