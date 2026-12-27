// Editor-only post-pose measurement included by ArenaReactionReel.cpp.
// Both hands and the moving part share a first-person parent. Measure in part-local
// centimetres before projection, using the actual skinning matrices for this tick.
#if WITH_EDITOR
#include "StaticMeshResources.h"
#include "Misc/FileHelper.h"

namespace ArenaVortexGripProof
{
struct FTriangle
{
    FVector P[3];
    FBox Box;

    FTriangle(const FVector& A,const FVector& B,const FVector& C)
        :P{A,B,C},Box(P,3){}
};

// An edge can pierce a triangle's interior without touching any of its edges.
// Test both directions. Coplanar contact is covered by point and edge distances.
static bool Pierces(const FVector& A,const FVector& B,const FTriangle& Face)
{
    const FVector D=B-A,E=Face.P[1]-Face.P[0],F=Face.P[2]-Face.P[0];
    const FVector P=D^F,S=A-Face.P[0],Q=S^E;
    const double Det=E|P;
    if(FMath::Abs(Det)<1.e-24) return false;
    const double U=(S|P)/Det,V=(D|Q)/Det,T=(F|Q)/Det;
    return U>=0. && V>=0. && U+V<=1. && T>=0. && T<=1.;
}

static double DistanceSquared(const FTriangle& A,const FTriangle& B)
{
    double Best=DBL_MAX;
    for(int32 I=0;I<3;++I){
        const int32 Next=(I+1)%3;
        if(Pierces(A.P[I],A.P[Next],B) || Pierces(B.P[I],B.P[Next],A)) return 0.;
        auto ToFace=[](const FVector& Point,const FTriangle& Face){
            const auto& P=Face.P;
            if(((P[1]-P[0])^(P[2]-P[0])).SizeSquared()<1.e-20) return DBL_MAX;
            return FVector::DistSquared(Point,FMath::ClosestPointOnTriangleToPoint(Point,P[0],P[1],P[2]));
        };
        Best=FMath::Min(Best,FMath::Min(ToFace(A.P[I],B),ToFace(B.P[I],A)));
        for(int32 J=0;J<3;++J){
            FVector U,V;
            FMath::SegmentDistToSegmentSafe(A.P[I],A.P[Next],B.P[J],B.P[(J+1)%3],U,V);
            Best=FMath::Min(Best,FVector::DistSquared(U,V));
        }
    }
    return Best;
}

struct FResult
{
    int32 Faces=0,Hits=0;
    double GapSq=1.; // Report the closest surface distance up to one centimetre.
};

struct FMeshTree
{
    struct FNode
    {
        FBox Box{ForceInit};
        int32 Begin=0,End=0,Child=INDEX_NONE;
    };
    TArray<FNode> Nodes;
    TArray<FTriangle> Faces;
    TWeakObjectPtr<const UStaticMesh> Mesh;
    const void* VertexData=nullptr;

    void Build(int32 Index,int32 Begin,int32 End)
    {
        FBox Box(ForceInit);
        for(int32 I=Begin;I<End;++I) Box+=Faces[I].Box;
        Nodes[Index]={Box,Begin,End,INDEX_NONE};
        if(End-Begin<=8) return;
        const auto Extent=Box.GetExtent();
        const int32 Axis=Extent.X>=Extent.Y && Extent.X>=Extent.Z?0:Extent.Y>=Extent.Z?1:2;
        const double Mid=Box.GetCenter()[Axis];
        int32 Split=Begin;
        for(int32 I=Begin;I<End;++I){
            if(Faces[I].Box.GetCenter()[Axis]<Mid){
                Faces.Swap(I,Split);
                ++Split;
            }
        }
        if(Split==Begin || Split==End) Split=Begin+(End-Begin)/2;
        const int32 Child=Nodes.AddDefaulted(2);
        Nodes[Index].Child=Child;
        Build(Child,Begin,Split);
        Build(Child+1,Split,End);
    }

    bool Prepare(const UStaticMesh* Asset)
    {
        const auto* Data=Asset?Asset->GetRenderData():nullptr;
        if(!Data || Data->LODResources.IsEmpty() || Data->CurrentFirstLODIdx!=0) return false;
        const auto& LOD=Data->LODResources[0];
        const auto& Points=LOD.VertexBuffers.PositionVertexBuffer;
        if(!Points.GetVertexData() || !LOD.IndexBuffer.GetAllowCPUAccess() ||
           LOD.IndexBuffer.GetIndexDataSize()<=0) return false;
        const auto Indices=LOD.IndexBuffer.GetArrayView();
        if(Indices.Num()<=0 || Indices.Num()%3) return false;
        if(Mesh.Get()==Asset && VertexData==Points.GetVertexData() && Faces.Num()==Indices.Num()/3) return true;
        Mesh.Reset();
        Faces.Reset(Indices.Num()/3);
        for(int32 I=0;I<Indices.Num();I+=3){
            const uint32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
            if(FMath::Max3(A,B,C)>=Points.GetNumVertices()) return false;
            Faces.Emplace(FVector(Points.VertexPosition(A)),FVector(Points.VertexPosition(B)),FVector(Points.VertexPosition(C)));
            if(Faces.Last().Box.Min.ContainsNaN() || Faces.Last().Box.Max.ContainsNaN()) return false;
        }
        Nodes.Reset();
        Build(Nodes.AddDefaulted(),0,Faces.Num());
        Mesh=Asset;
        VertexData=Points.GetVertexData();
        return true;
    }

    void Visit(int32 Index,const FTriangle& Hand,FResult& Out) const
    {
        const FNode& Node=Nodes[Index];
        if(Node.Box.ComputeSquaredDistanceToBox(Hand.Box)>Out.GapSq) return;
        if(Node.Child!=INDEX_NONE){
            Visit(Node.Child,Hand,Out);
            Visit(Node.Child+1,Hand,Out);
            return;
        }
        for(int32 I=Node.Begin;I<Node.End;++I){
            if(Faces[I].Box.ComputeSquaredDistanceToBox(Hand.Box)>Out.GapSq) continue;
            const double D=DistanceSquared(Hand,Faces[I]);
            if(D<=1.e-12) ++Out.Hits;
            Out.GapSq=FMath::Min(Out.GapSq,D);
        }
    }

    bool Check(UPoseableMeshComponent& Glove,const UStaticMeshComponent& Surface,FResult& Out) const
    {
        const auto* Data=Glove.GetSkeletalMeshRenderData();
        if(!Data || Data->LODRenderData.IsEmpty() || Data->CurrentFirstLODIdx!=0) return false;
        const auto& LOD=Data->LODRenderData[0];
        const auto* Weights=Glove.GetSkinWeightBuffer(0);
        const auto* IndexBuffer=LOD.MultiSizeIndexContainer.GetIndexBuffer();
        if(!IndexBuffer || !IndexBuffer->GetNeedsCPUAccess() ||
           !LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() || !Weights ||
           !Weights->GetNeedsCPUAccess() || Weights->GetNumVertices()!=LOD.GetNumVertices()) return false;
        TArray<FMatrix44f> Matrices;
        Glove.CacheRefToLocalMatrices(Matrices);
        if(Matrices.IsEmpty()) return false;
        TArray<FVector3f> Skin;
        USkinnedMeshComponent::ComputeSkinnedPositions(&Glove,Skin,Matrices,LOD,*Weights);
        if(Skin.IsEmpty() || uint32(Skin.Num())!=LOD.GetNumVertices()) return false;
        const FTransform ToMesh=Glove.GetComponentTransform().GetRelativeTransform(Surface.GetComponentTransform());
        if(ToMesh.ContainsNaN() || ToMesh.GetScale3D().GetAbsMin()<.001) return false;
        TArray<FVector> Points;
        Points.Reserve(Skin.Num());
        for(const FVector3f& V:Skin){
            if(V.ContainsNaN()) return false;
            Points.Add(ToMesh.TransformPosition(FVector(V)));
        }
        TArray<uint32> Indices;
        LOD.MultiSizeIndexContainer.GetIndexBuffer(Indices);
        if(Indices.IsEmpty() || Indices.Num()%3) return false;
        Out.Faces=Indices.Num()/3;
        for(int32 I=0;I<Indices.Num();I+=3){
            const uint32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
            if(FMath::Max3(A,B,C)>=uint32(Points.Num())) return false;
            Visit(0,FTriangle(Points[A],Points[B],Points[C]),Out);
        }
        return true;
    }
};

// Optional, bounded diagnostic for solving local wrist corrections. A study can
// continue past a penetration, but must still fail the take at the final sample.
static bool WriteStudy(const UStaticMeshComponent& Drum,const UStaticMeshComponent* Body,UPoseableMeshComponent& Right,
                       UPoseableMeshComponent* Left,int32 Frame,const FMinimalViewInfo* View,
                       const UStaticMeshComponent* RightFin=nullptr)
{
    FString Folder;
    if(!FParse::Value(FCommandLine::Get(),TEXT("ReactionReel="),Folder) || FPaths::IsRelative(Folder)) return false;
    const FTransform Space=Body->GetComponentTransform();
    FString Json=FString::Printf(TEXT("{\"frame\":%d,\"units\":\"UE collector cm\""),Frame);
    if(View){
        // Record the actual view transform in collector space for visibility
        // checks on the posed triangles, including the first-person lens.
        if(Body->GetStaticMesh()->GetName()==TEXT("SM_Chorus158") || Body->GetStaticMesh()->GetName()==TEXT("SM_Minigun158")){
            const FVector Axis=Space.InverseTransformVectorNoScale(Drum.GetRightVector());
            Json.Appendf(TEXT(",\"collarRad\":%.10f"),FMath::Atan2(Axis.Z,Axis.Y));
        }
        if(Body->GetStaticMesh()->GetName()==TEXT("SM_ImpactHammer158") || Body->GetStaticMesh()->GetName()==TEXT("SM_Anchor158")){
            const FVector Stroke=Space.InverseTransformPosition(Drum.GetComponentLocation());
            Json.Appendf(TEXT(",\"pistonCm\":%.8f"),Stroke.X);
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("ServiceGripStudy"))){
            const FVector Stroke=Space.InverseTransformPosition(Drum.GetComponentLocation());
            Json.Appendf(TEXT(",\"motionCm\":%.8f"),Body->GetStaticMesh()->GetName()==TEXT("SM_Wrench158")?-Stroke.Z:-Stroke.X);
        }
        if(Body->GetStaticMesh()->GetName()==TEXT("SM_Translocator158")){
            const FVector Axis=Space.InverseTransformVectorNoScale(Drum.GetForwardVector());
            Json.Appendf(TEXT(",\"discRad\":%.10f,\"docked\":%s"),FMath::Atan2(Axis.Y,Axis.X),
                         Drum.IsVisible()?TEXT("true"):TEXT("false"));
        }
        const FVector Tip=Space.InverseTransformPosition(Body->GetSocketLocation(TEXT("Muzzle")));
        Json.Appendf(TEXT(",\"engine\":%llu,\"muzzle\":[%.7f,%.7f,%.7f]"),uint64(GFrameCounter),Tip.X,Tip.Y,Tip.Z);
        if(RightFin){
            const FVector A=Space.InverseTransformPosition(Drum.GetComponentLocation());
            const FVector B=Space.InverseTransformPosition(RightFin->GetComponentLocation());
            Json.Appendf(TEXT(",\"leftFinCm\":%.8f,\"rightFinCm\":%.8f"),A.X,B.X);
            Json.Appendf(TEXT(",\"muzzleLeft\":[%.7f,%.7f,%.7f],\"muzzleRight\":[%.7f,%.7f,%.7f]"),
                         Tip.X,Tip.Y-2.055,Tip.Z,Tip.X,Tip.Y+2.055,Tip.Z);
        }
        Json.Appendf(TEXT(",\"mesh\":\"%s\",\"fov\":%.7f,\"camera\":["),*Body->GetStaticMesh()->GetName(),View->FOV);
        int32 Count=0;
        for(const auto& P:{FVector::ZeroVector,FVector::ForwardVector,FVector::RightVector,FVector::UpVector}){
            const FVector At=View->TransformWorldToFirstPerson(Space.TransformPosition(P),false);
            const FVector V=View->Rotation.UnrotateVector(At-View->Location);
            Json.Appendf(TEXT("%s[%.10f,%.10f,%.10f]"),Count++?TEXT(","):TEXT(""),V.X,V.Y,V.Z);
        }
        Json+=TEXT("]");
    }
    auto Geometry=[&](const TCHAR* Name,int32 Count,auto At,const auto& Indices){
        if(!Count || !Indices.Num() || Indices.Num()%3) return false;
        Json.Appendf(TEXT(",\"%s\":{\"v\":["),Name);
        for(int32 I=0;I<Count;++I){
            const FVector V=At(I);
            if(V.ContainsNaN()) return false;
            Json.Appendf(TEXT("%s[%.7f,%.7f,%.7f]"),I?TEXT(","):TEXT(""),V.X,V.Y,V.Z);
        }
        Json+=TEXT("],\"f\":[");
        for(int32 I=0;I<Indices.Num();I+=3){
            const uint32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
            if(FMath::Max3(A,B,C)>=uint32(Count)) return false;
            Json.Appendf(TEXT("%s[%u,%u,%u]"),I?TEXT(","):TEXT(""),A,B,C);
        }
        Json+=TEXT("]");
        return true;
    };
    auto Hardware=[&](const TCHAR* Name,const UStaticMeshComponent& Component){
        const auto* Data=Component.GetStaticMesh()->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty()) return false;
        const auto& LOD=Data->LODResources[0];
        const auto& Vertices=LOD.VertexBuffers.PositionVertexBuffer;
        const auto Xf=Component.GetComponentTransform().GetRelativeTransform(Space);
        if(!Vertices.GetVertexData() || !LOD.IndexBuffer.GetAllowCPUAccess() ||
           !Geometry(Name,int32(Vertices.GetNumVertices()),[&](int32 I){
                return Xf.TransformPosition(FVector(Vertices.VertexPosition(I)));
           },LOD.IndexBuffer.GetArrayView())) return false;
        Json+=TEXT("}");
        return true;
    };
    auto Hand=[&](const TCHAR* Name,UPoseableMeshComponent& Glove){
        const auto& LOD=Glove.GetSkeletalMeshRenderData()->LODRenderData[0];
        const auto* Weights=Glove.GetSkinWeightBuffer(0);
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> Skin;
        Glove.CacheRefToLocalMatrices(Matrices);
        USkinnedMeshComponent::ComputeSkinnedPositions(&Glove,Skin,Matrices,LOD,*Weights);
        TArray<uint32> Indices;
        LOD.MultiSizeIndexContainer.GetIndexBuffer(Indices);
        const auto Xf=Glove.GetComponentTransform().GetRelativeTransform(Space);
        if(!Geometry(Name,Skin.Num(),[&](int32 I){
            return Xf.TransformPosition(FVector(Skin[I]));
        },Indices)) return false;
        if(View){
            const auto& UV=LOD.StaticVertexBuffers.StaticMeshVertexBuffer;
            if(!UV.GetNumTexCoords() || UV.GetNumVertices()!=uint32(Skin.Num())) return false;
            Json+=TEXT(",\"uv\":[");
            for(int32 I=0;I<Skin.Num();++I){
                const auto P=UV.GetVertexUV(I,0);
                Json.Appendf(TEXT("%s[%.7f,%.7f]"),I?TEXT(","):TEXT(""),P.X,P.Y);
            }
            Json+=TEXT("],\"sections\":[");
            int32 N=0;
            const auto Names=Glove.GetMaterialSlotNames();
            for(const auto& Section:LOD.RenderSections){
                if(!Names.IsValidIndex(Section.MaterialIndex) || Section.BaseIndex%3) return false;
                Json.Appendf(TEXT("%s[\"%s\",%u,%u]"),N++?TEXT(","):TEXT(""),*Names[Section.MaterialIndex].ToString(),
                    uint32(Section.BaseIndex/3),uint32(Section.NumTriangles));
            }
            Json+=TEXT("]");
        }
        Json+=TEXT(",\"bones\":[");
        for(int32 I=0;I<Glove.GetNumBones();++I){
            const FName Bone=Glove.GetBoneName(I);
            const FVector Pivot=Xf.TransformPosition(Glove.GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace).GetLocation());
            Json.Appendf(TEXT("%s[\"%s\",%.7f,%.7f,%.7f]"),I?TEXT(","):TEXT(""),*Bone.ToString(),Pivot.X,Pivot.Y,Pivot.Z);
        }
        Json+=TEXT("],\"weights\":[");
        int32 Count=0;
        for(const auto& Section:LOD.RenderSections){
            for(uint32 V=Section.BaseVertexIndex;V<Section.BaseVertexIndex+Section.NumVertices;++V){
                if(V!=uint32(Count) || V>=Weights->GetNumVertices()) return false;
                Json+=Count?TEXT(",["):TEXT("[");
                bool Any=false;
                for(uint32 K=0;K<Weights->GetMaxBoneInfluences();++K){
                    const uint16 Weight=Weights->GetBoneWeight(V,K);
                    if(!Weight) continue;
                    const int32 Local=int32(Weights->GetBoneIndex(V,K));
                    if(!Section.BoneMap.IsValidIndex(Local)) return false;
                    Json.Appendf(TEXT("%s[%d,%d]"),Any?TEXT(","):TEXT(""),int32(Section.BoneMap[Local]),int32(Weight));
                    Any=true;
                }
                if(!Any) return false;
                Json+=TEXT("]");
                ++Count;
            }
        }
        Json+=TEXT("]}");
        return Count==Skin.Num();
    };
    if(!Hardware(TEXT("body"),*Body)) return false;
    if(RightFin){
        // Keep both independently posed fins in the single visibility occluder.
        // Record the split so a study can check each part against its own stroke.
        TArray<FVector> Points;
        TArray<uint32> Indices;
        for(const UStaticMeshComponent* Part:{&Drum,RightFin}){
            const auto& LOD=Part->GetStaticMesh()->GetRenderData()->LODResources[0];
            const auto& Vertices=LOD.VertexBuffers.PositionVertexBuffer;
            const auto Xf=Part->GetComponentTransform().GetRelativeTransform(Space);
            const uint32 Base=uint32(Points.Num());
            for(uint32 I=0;I<Vertices.GetNumVertices();++I)
                Points.Add(Xf.TransformPosition(FVector(Vertices.VertexPosition(I))));
            const auto Faces=LOD.IndexBuffer.GetArrayView();
            for(int32 I=0;I<Faces.Num();++I) Indices.Add(Base+Faces[I]);
            if(Part==&Drum) Json.Appendf(TEXT(",\"leftFinFaces\":%d,\"leftFinVertices\":%d"),Indices.Num()/3,Points.Num());
        }
        if(!Geometry(TEXT("rotor"),Points.Num(),[&](int32 I){ return Points[I]; },Indices)) return false;
        Json+=TEXT("}");
    }else if(!Hardware(TEXT("rotor"),Drum)) return false;
    if(!Hand(TEXT("right"),Right) || (Left && !Hand(TEXT("left"),*Left))) return false;
    Json+=TEXT("}");
    const FString Path=Folder/FString::Printf(TEXT("%sGrip-%03d.json"),Body->GetStaticMesh()->GetName()==TEXT("SM_Vortex158")?TEXT("Vortex"):TEXT("Owner"),Frame);
    return FFileHelper::SaveStringToFile(Json,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

// Flux has no second grip. Sample the actual dressed hand, including the
// sleeve, against both the fixed guard and the turning wheel in every pose.
static bool MeasureFlux(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Wheel,
                        int32 Frame,const FMinimalViewInfo& View)
{
    static FMeshTree Moving,Fixed;
    const auto* Root=Body.GetAttachParent();
    if(!Root || Wheel.GetAttachParent()!=Root || Body.GetOwner()!=&Hero || Wheel.GetOwner()!=&Hero ||
       !Body.IsRegistered() || !Body.IsVisible() || Body.bHiddenInGame || !Body.GetStaticMesh() ||
       !Wheel.IsRegistered() || !Wheel.IsVisible() || Wheel.bHiddenInGame || !Wheel.GetStaticMesh() ||
       Body.GetStaticMesh()->GetName()!=TEXT("SM_Flux158") || Wheel.GetStaticMesh()->GetName()!=TEXT("SM_Flux158_Action") ||
       !Moving.Prepare(Wheel.GetStaticMesh()) || !Fixed.Prepare(Body.GetStaticMesh())) return false;
    UPoseableMeshComponent* Hand=nullptr;
    for(USceneComponent* Child:Root->GetAttachChildren()){
        auto* Candidate=Cast<UPoseableMeshComponent>(Child);
        if(!Candidate || !Candidate->IsVisible() || Candidate->bHiddenInGame) continue;
        if(Candidate->ComponentHasTag(TEXT("ArenaSupportGrip"))) return false;
        if(!Candidate->ComponentHasTag(TEXT("ArenaGrip"))) continue;
        if(Hand) return false;
        Hand=Candidate;
    }
    FResult Rotor,Guard,Handle;
    if(!Hand || Hand->GetOwner()!=&Hero || !Hand->IsRegistered() || !Hand->bOnlyOwnerSee || Hand->bOwnerNoSee ||
       Hand->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson || !Hand->GetSkinnedAsset() ||
       !ArenaView::MatchesCharacterGrip(Hand,false) || !Moving.Check(*Hand,Wheel,Rotor) ||
       !Fixed.Check(*Hand,Body,Guard) || !Guard.Faces || Guard.Faces!=Rotor.Faces) return false;
    // Select only the vertical rubber stem and its side ribs. Proximity
    // to the knuckle guard alone does not mean that anyone holds the tool.
    static FMeshTree Stem;
    if(Stem.Mesh.Get()!=Fixed.Mesh.Get() || Stem.VertexData!=Fixed.VertexData){
        Stem.Faces.Reset();
        for(const FTriangle& Face:Fixed.Faces){
            const auto& B=Face.Box;
            if(B.Min.X>=-4.31 && B.Max.X<=.31 && B.Min.Y>=-2.01 && B.Max.Y<=2.01 &&
               B.Max.Z<-6.35 && B.Min.Z>-13.96) Stem.Faces.Add(Face);
        }
        if(Stem.Faces.IsEmpty()) return false;
        Stem.Nodes.Reset();
        Stem.Build(Stem.Nodes.AddDefaulted(),0,Stem.Faces.Num());
        Stem.Mesh=Fixed.Mesh;
        Stem.VertexData=Fixed.VertexData;
    }
    if(!Stem.Check(*Hand,Body,Handle)) return false;
    UE_LOG(LogTemp,Display,TEXT("FLUX_HANDLE f=%d gapCm=%.6f"),Frame,FMath::Sqrt(Handle.GapSq));
    UE_LOG(LogTemp,Display,TEXT("FLUX_GRIP f=%d engine=%llu hand=%s faces=%d rotorCm=%.6f guardCm=%.6f rotorHits=%d guardHits=%d"),
        Frame,uint64(GFrameCounter),*Hand->GetSkinnedAsset()->GetName(),Guard.Faces,
        FMath::Sqrt(Rotor.GapSq),FMath::Sqrt(Guard.GapSq),Rotor.Hits,Guard.Hits);
    const bool Seated=!Rotor.Hits && !Guard.Hits && Handle.GapSq<=.25*.25;
    if(!FParse::Param(FCommandLine::Get(),TEXT("FluxGripStudy"))) return Seated;
    static int32 Last=INDEX_NONE,Samples=0,Blocked=0,Dumps=0;
    if(Frame<=Last) Samples=Blocked=Dumps=0;
    Last=Frame;
    ++Samples;
    Blocked+=int32(!Seated);
    if(Frame==45 || Frame==60 || Frame==65 || Frame==71 || Frame==83){
        if(!WriteStudy(Wheel,&Body,*Hand,nullptr,Frame,&View)) return false;
        ++Dumps;
    }
    if(Frame<299) return true;
    UE_LOG(LogTemp,Display,TEXT("FLUX_GRIP_STUDY samples=%d blocked=%d dumps=%d"),Samples,Blocked,Dumps);
    return Frame==299 && Samples==270 && Dumps==5 && !Blocked;
}

enum class EGripTrial { Vortex, Pulse, Glacier, Chorus, Minigun, Hammer, Translocator, Anchor, Swift, Wrench, Injector, RailPistol };

struct FCircuitGripStudy
{
    const TCHAR* Body;
    const TCHAR* Moving;
    const TCHAR* Flag;
    const TCHAR* Label;
    int32 Frames[5];
};

static const FCircuitGripStudy* CircuitStudy(EGripTrial Trial)
{
    static constexpr FCircuitGripStudy Chorus={TEXT("SM_Chorus158"),TEXT("SM_Chorus158_Action"),
        TEXT("ChorusGripStudy"),TEXT("CHORUS"),{45,60,71,200,213}};
    static constexpr FCircuitGripStudy Minigun={TEXT("SM_Minigun158"),TEXT("SM_Minigun158_Action"),
        TEXT("MinigunGripStudy"),TEXT("MINIGUN"),{35,60,145,201,213}};
    static constexpr FCircuitGripStudy Hammer={TEXT("SM_ImpactHammer158"),TEXT("SM_ImpactHammer158_Action"),
        TEXT("HammerGripStudy"),TEXT("HAMMER"),{35,60,65,74,82}};
    switch(Trial){
    case EGripTrial::Chorus: return &Chorus;
    case EGripTrial::Minigun: return &Minigun;
    case EGripTrial::Hammer: return &Hammer;
    case EGripTrial::Wrench:
    case EGripTrial::Injector:
    case EGripTrial::RailPistol:{
        static constexpr FCircuitGripStudy Wrench={TEXT("SM_Wrench158"),TEXT("SM_Wrench158_Action"),
            TEXT("ServiceGripStudy"),TEXT("WRENCH"),{35,60,67,151,299}};
        static constexpr FCircuitGripStudy Injector={TEXT("SM_Injector158"),TEXT("SM_Injector158_Action"),
            TEXT("ServiceGripStudy"),TEXT("INJECTOR"),{35,60,67,151,299}};
        static constexpr FCircuitGripStudy Pistol={TEXT("SM_RailPistol158"),TEXT("SM_RailPistol158_Action"),
            TEXT("ServiceGripStudy"),TEXT("RAILPISTOL"),{35,60,67,151,299}};
        return Trial==EGripTrial::Wrench?&Wrench:Trial==EGripTrial::Injector?&Injector:&Pistol;
    }
    case EGripTrial::Swift:{
        static constexpr FCircuitGripStudy Swift={TEXT("SM_Swift158"),TEXT("SM_Swift158_Action"),
            TEXT("SwiftGripStudy"),TEXT("SWIFT"),{35,61,67,73,115}};
        return &Swift;
    }
    case EGripTrial::Anchor:{
        static constexpr FCircuitGripStudy Anchor={TEXT("SM_Anchor158"),TEXT("SM_Anchor158_Action"),
            TEXT("AnchorGripStudy"),TEXT("ANCHOR"),{35,60,65,82,144}};
        return &Anchor;
    }
    case EGripTrial::Translocator:{
        static constexpr FCircuitGripStudy Disc={TEXT("SM_Translocator158"),TEXT("SM_Translocator158_Action"),
            TEXT("TranslocatorGripStudy"),TEXT("TRANSLOCATOR"),{35,60,68,144,175}};
        return &Disc;
    }
    default: return nullptr;
    }
}

static bool MeasurePair(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Drum,int32 Frame,
                        const FMinimalViewInfo* View,EGripTrial Trial,const UStaticMeshComponent* RightFin=nullptr)
{
    static FMeshTree Tree,Fixed; // Cache rigid meshes only, never a posed glove.
    const auto* Parent=Drum.GetAttachParent();
    const FCircuitGripStudy* Circuit=CircuitStudy(Trial);
    const bool Glacier=Trial==EGripTrial::Glacier;
    const bool Vortex=Trial==EGripTrial::Vortex;
    if(Circuit && (!View || Frame<30 || Frame>299 || Body.GetAttachParent()!=Parent ||
       !Body.GetStaticMesh() || Body.GetStaticMesh()->GetName()!=Circuit->Body)) return false;
    const TCHAR* Expected=Circuit?Circuit->Moving:Vortex?TEXT("SM_Vortex158_Action"):
        Glacier?TEXT("SM_Glacier158_Action"):TEXT("SM_Pulse158_Action");
    // The deployed disc is hidden on the hand but still indexes on its pivot.
    // Check the return envelope too. The reel verifies visibility against live state.
    const bool OneHand=Trial==EGripTrial::Translocator || Trial==EGripTrial::Wrench || Trial==EGripTrial::RailPistol;
    if(!Parent || Drum.GetOwner()!=&Hero || !Drum.IsRegistered() || (Trial!=EGripTrial::Translocator && !Drum.IsVisible()) ||
       Drum.bHiddenInGame || !Drum.GetStaticMesh() || Drum.GetStaticMesh()->GetName()!=Expected ||
       !Tree.Prepare(Drum.GetStaticMesh())) return false;
    if(Body.GetOwner()!=&Hero || !Body.IsRegistered() || !Body.IsVisible() || Body.bHiddenInGame ||
       !Fixed.Prepare(Body.GetStaticMesh())) return false;
    static FMeshTree Second;
    if((Trial==EGripTrial::Swift)!=(RightFin!=nullptr)) return false;
    if(RightFin){
        if(!Body.DoesSocketExist(TEXT("Muzzle")) || RightFin->GetAttachParent()!=Parent ||
           RightFin->GetOwner()!=&Hero || !RightFin->IsRegistered() || !RightFin->IsVisible() || RightFin->bHiddenInGame ||
           !RightFin->GetStaticMesh() || RightFin->GetStaticMesh()->GetName()!=TEXT("SM_Swift158_Right") ||
           !RightFin->ComponentHasTag(TEXT("ArenaSwiftRight")) || Drum.ComponentHasTag(TEXT("ArenaSwiftRight")) ||
           !Second.Prepare(RightFin->GetStaticMesh())) return false;
        for(const UStaticMeshComponent* Fin:{&Drum,RightFin})
            if(!Fin->ComponentHasTag(TEXT("ArenaMechanism")) || !Fin->bOnlyOwnerSee || Fin->bOwnerNoSee ||
               Fin->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
               Fin->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               !Fin->GetRelativeTransform().Equals(FTransform(FVector(Fin->GetRelativeLocation().X,0.,0.)),.0001)) return false;
    }
    FResult Right,Left,RightFixed,LeftFixed;
    UPoseableMeshComponent* RightHand=nullptr;
    UPoseableMeshComponent* LeftHand=nullptr;
    for(USceneComponent* Part:Parent->GetAttachChildren()){
        auto* Glove=Cast<UPoseableMeshComponent>(Part);
        if(!Glove || !Glove->IsVisible() || Glove->bHiddenInGame) continue;
        const bool Support=Glove->ComponentHasTag(TEXT("ArenaSupportGrip"));
        if(!Support && !Glove->ComponentHasTag(TEXT("ArenaGrip"))) continue;
        FResult& Result=Support?Left:Right;
        if(Result.Faces || !Glove->IsRegistered() || !Glove->bOnlyOwnerSee || Glove->bOwnerNoSee ||
           Glove->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson || !Glove->GetSkinnedAsset() ||
           !ArenaView::MatchesCharacterGrip(Glove,Support) ||
           !Tree.Check(*Glove,Drum,Result) || !Fixed.Check(*Glove,Body,Support?LeftFixed:RightFixed)) return false;
        if(RightFin){
            FResult Other;
            if(!Second.Check(*Glove,*RightFin,Other) || Other.Faces!=Result.Faces) return false;
            Result.GapSq=FMath::Min(Result.GapSq,Other.GapSq);
            Result.Hits+=Other.Hits;
        }
        (Support?LeftHand:RightHand)=Glove;
    }
    if(!RightHand || !Right.Faces || (OneHand ? LeftHand!=nullptr : (!LeftHand || !Left.Faces))) return false;
    if(OneHand){
        if(Frame==30) UE_LOG(LogTemp,Display,TEXT("GRIP_ROSTER right=%s"),*RightHand->GetSkinnedAsset()->GetName());
        UE_LOG(LogTemp,Display,TEXT("OWNER_GRIP f=%d frame=%llu rotor=%d right=%d rGapCm=%.6f rHits=%d rFixedCm=%.6f rFixedHits=%d"),
            Frame,uint64(GFrameCounter),Tree.Faces.Num(),Right.Faces,FMath::Sqrt(Right.GapSq),Right.Hits,
            FMath::Sqrt(RightFixed.GapSq),RightFixed.Hits);
    }else{
        if(Frame==(Circuit?30:1))
            UE_LOG(LogTemp,Display,TEXT("GRIP_ROSTER right=%s left=%s"),*RightHand->GetSkinnedAsset()->GetName(),*LeftHand->GetSkinnedAsset()->GetName());
        UE_LOG(LogTemp,Display,TEXT("%s_GRIP f=%d frame=%llu rotor=%d right=%d left=%d rGapCm=%.6f lGapCm=%.6f rHits=%d lHits=%d rFixedCm=%.6f lFixedCm=%.6f rFixedHits=%d lFixedHits=%d"),
            Vortex?TEXT("VORTEX"):TEXT("OWNER"),Frame,uint64(GFrameCounter),
            Tree.Faces.Num()+(RightFin?Second.Faces.Num():0),Right.Faces,Left.Faces,
            FMath::Sqrt(Right.GapSq),FMath::Sqrt(Left.GapSq),Right.Hits,Left.Hits,
            FMath::Sqrt(RightFixed.GapSq),FMath::Sqrt(LeftFixed.GapSq),RightFixed.Hits,LeftFixed.Hits);
    }
    const bool Clear=!Right.Hits && !Left.Hits && !RightFixed.Hits && !LeftFixed.Hits;
    if(Circuit){
        if(!FParse::Param(FCommandLine::Get(),Circuit->Flag)) return Clear;
        static int32 Samples=0,Blocked=0,Dumps=0;
        if(Frame==30) Samples=Blocked=Dumps=0;
        if(Frame!=30+Samples) return false;
        ++Samples;
        Blocked+=int32(!Clear);
        // Dump selected phases while testing all equipped hands every frame.
        for(int32 Sample:Circuit->Frames) if(Frame==Sample){
            if(!WriteStudy(Drum,&Body,*RightHand,LeftHand,Frame,View,RightFin)) return false;
            ++Dumps;
        }
        if(Frame<299) return true;
        UE_LOG(LogTemp,Display,TEXT("%s_GRIP_STUDY samples=%d blocked=%d dumps=%d"),Circuit->Label,Samples,Blocked,Dumps);
        return Samples==270 && Dumps==5 && !Blocked;
    }
    if(!FParse::Param(FCommandLine::Get(),Vortex?TEXT("VortexGripStudy"):TEXT("OwnerGripStudy"))) return Clear;
    static int32 Last=INDEX_NONE,Samples=0,BlockedR=0,BlockedL=0,Dumps=0;
    if(Frame<=Last) Samples=BlockedR=BlockedL=Dumps=0;
    Last=Frame;
    ++Samples;
    BlockedR+=int32(Right.Hits!=0 || RightFixed.Hits!=0);
    BlockedL+=int32(Left.Hits!=0 || LeftFixed.Hits!=0);
    if(Frame==1 || Frame==45 || Frame==(Glacier?58:63) || Frame==70 || Frame==83){
        if(!WriteStudy(Drum,&Body,*RightHand,LeftHand,Frame,View)) return false;
        ++Dumps;
    }
    // Frame zero may show the previous equipment during a cold switch.
    const int32 LastFrame=Glacier?99:299;
    if(Frame<LastFrame) return true;
    UE_LOG(LogTemp,Display,TEXT("%s_GRIP_STUDY samples=%d rightBlocked=%d leftBlocked=%d dumps=%d"),
           Vortex?TEXT("VORTEX"):TEXT("OWNER"),Samples,BlockedR,BlockedL,Dumps);
    return Frame==LastFrame && Samples>=LastFrame && Dumps==5 && !BlockedR && !BlockedL;
}

static bool Measure(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Drum,int32 Frame,
                    const FMinimalViewInfo* View,bool Glacier)
{
    return MeasurePair(Hero,Body,Drum,Frame,View,
                       Glacier?EGripTrial::Glacier:EGripTrial::Pulse);
}

static bool MeasureAnchor(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Sleeve,
                          int32 Frame,const FMinimalViewInfo& View)
{
    return MeasurePair(Hero,Body,Sleeve,Frame,&View,EGripTrial::Anchor);
}

static bool MeasureSwift(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& LeftFin,
                         const UStaticMeshComponent& RightFin,int32 Frame,const FMinimalViewInfo& View)
{
    return MeasurePair(Hero,Body,LeftFin,Frame,&View,EGripTrial::Swift,&RightFin);
}

static bool MeasureTranslocator(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Disc,
                                int32 Frame,const FMinimalViewInfo& View)
{
    return MeasurePair(Hero,Body,Disc,Frame,&View,EGripTrial::Translocator);
}

static bool MeasureHammer(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Head,
                          int32 Frame,const FMinimalViewInfo& View)
{
    return MeasurePair(Hero,Body,Head,Frame,&View,EGripTrial::Hammer);
}

static bool MeasureMinigun(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Wheel,
                           int32 Frame,const FMinimalViewInfo& View)
{
    return MeasurePair(Hero,Body,Wheel,Frame,&View,EGripTrial::Minigun);
}

static bool MeasureChorus(AArenaRunner& Hero,const UStaticMeshComponent& Body,const UStaticMeshComponent& Collar,
                          int32 Frame,const FMinimalViewInfo& View)
{
    return MeasurePair(Hero,Body,Collar,Frame,&View,EGripTrial::Chorus);
}
}
#endif
