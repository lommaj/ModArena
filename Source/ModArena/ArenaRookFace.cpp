#include "ArenaRookFace.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace ArenaRookFace
{
#if !UE_SERVER
struct FSample
{
    int16 X,Y,Z,NX,NY,NZ;
    uint16 U,V;
    int16 Offset[4][3];
};

#include "ArenaRookContours.inl"

struct FContour
{
    TArray<FVector> Positions,Normals;
    TArray<FVector2D> UV;
    TArray<int32> Triangles;
    TArray<FProcMeshTangent> Tangents;

    explicit FContour(uint32 Style)
    {
        // Authoring space matches the locks. Rook's Skin slot also covers the
        // hands and neck. Only fully head-weighted triangles are used here.
        constexpr int32 Count=UE_ARRAY_COUNT(Samples);
        TArray<FVector> Rest,OriginalFans,PosedFans;
        TBitArray<> Raised(false,Count);
        OriginalFans.SetNumZeroed(Count);
        PosedFans.SetNumZeroed(Count);
        const FVector Pivot(0,.663123,162.575101);
        for(const FSample& V:Samples){
            const auto& D=V.Offset[Style];
            const FVector P=FVector(V.X,V.Y,V.Z)*.001+FVector(0,0,162)-Pivot;
            const FVector N=FVector(V.NX,V.NY,V.NZ).GetSafeNormal();
            const FVector Shift=FVector(D[0],D[1],D[2])*.001;
            // Keep an inset overlap of at least 0.05 mm at cut edges after
            // quantisation. See the matching border test in RookFaces.py.
            Raised[Rest.Add(P)]=(N|Shift)>-.006;
            Positions.Add(P+Shift);
            Normals.Add(N);
            UV.Emplace(V.U/65535.,V.V/65535.);
        }
        // Rotate the original smooth normals by the change in their local
        // triangle fans. Replacing them with cropped fan averages alone would
        // introduce a shading seam at the edges. Skip buried triangles.
        constexpr int32 CornerCount=UE_ARRAY_COUNT(Corners);
        for(int32 I=0;I<CornerCount;I+=3){
            const int32 A=Corners[I],B=Corners[I+1],C=Corners[I+2];
            const FVector Before=((Rest[C]-Rest[A])^(Rest[B]-Rest[A])).GetSafeNormal();
            const FVector After=((Positions[C]-Positions[A])^(Positions[B]-Positions[A])).GetSafeNormal();
            for(int32 K:{A,B,C}){
                OriginalFans[K]+=Before;
                PosedFans[K]+=After;
            }
            if(Raised[A] || Raised[B] || Raised[C]) Triangles.Append({A,B,C});
        }
        for(int32 I=0;I<Count;++I){
            const FVector Before=OriginalFans[I].GetSafeNormal();
            const FVector After=PosedFans[I].GetSafeNormal();
            auto& N=Normals[I];
            if(!Before.IsNearlyZero() && !After.IsNearlyZero())
                N=FQuat::FindBetweenNormals(Before,After).RotateVector(N).GetSafeNormal();
            FVector U,V;
            N.FindBestAxisVectors(U,V);
            Tangents.Emplace(U,false);
        }
    }
};
#endif

void Add(UProceduralMeshComponent* Part,UMaterialInterface* Skin,uint32 Style)
{
#if !UE_SERVER
    if(!IsValid(Part) || !IsValid(Skin)) return;
    static const FContour Looks[]={FContour(0),FContour(1),FContour(2),FContour(3)};
    const FContour& Shape=Looks[Style%4];
    Part->CreateMeshSection(Section,Shape.Positions,Shape.Triangles,Shape.Normals,Shape.UV,{},Shape.Tangents,false);
    Part->SetMaterial(Section,Skin);
#endif
}
}
