#include "ArenaCrest.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "ReferenceSkeleton.h"

namespace ArenaCrest
{
const FName Tag(TEXT("Arena.Rook.Crest"));
const FName Mounts[]={TEXT("spine_05"),TEXT("upperarm_l"),TEXT("upperarm_r")};

struct FSection
{
    TArray<FVector> Positions,Normals;
    TArray<int32> Triangles;
    void Triangle(int32 A,int32 B,int32 C)
    {
        // Mirroring the sleeve reverses the surface winding.
        const FVector Cross=(Positions[B]-Positions[A])^(Positions[C]-Positions[A]);
        if((Cross|Normals[A])>0) Swap(B,C);
        Triangles.Append({A,B,C});
    }
};

// The patch is authored in reference-pose centimetres, then baked into
// one bone's local space. No per-frame vertex work or animation polling.
struct FPatch
{
    FTransform Bone;
    FVector Center,Across,Up,Out;
    bool Sleeve=false,Front=false;
    FSection Backing,Symbol;

    void TurnToChest()
    {
        // The jacket stands further from the spine at the sternum than at
        // the collar. Both faces share one component and the same sections.
        Front=true;
        Out=-Out;
        Center=Bone.GetLocation()+Out*18.95-Up*6.6;
    }

    FVector SurfacePoint(double X,double Y,double Lift,FVector& N) const
    {
        if(Sleeve){
            const double Angle=.18+X*1.01;
            N=Out*FMath::Cos(Angle)+Across*FMath::Sin(Angle);
            return Center+Up*(7.35*Y)+N*(7.05+Lift);
        }
        // A shallow crown on the yoke and a gently inclined chest bib.
        const double Slope=Front?2.9:0.;
        N=(Out+Across*(.19*X)+Up*(Slope/9.25)).GetSafeNormal();
        return Center+Across*(9.9*X)+Up*(9.25*Y)+Out*(Lift-.91*X*X-Slope*Y);
    }

    int32 Add(FSection& Section,double X,double Y)
    {
        FVector N;
        const FVector P=SurfacePoint(X,Y,(&Section==&Symbol)?.24:0.,N);
        Section.Normals.Add(Bone.InverseTransformVectorNoScale(N));
        return Section.Positions.Add(Bone.InverseTransformPosition(P));
    }

    // Subdivide across X so the glyph follows the same curved surface as the base.
    void Strip(FSection& Section,double A,double B,double LowA,double LowB,double HighA,double HighB)
    {
        const int32 Steps=FMath::CeilToInt((B-A)*8.);
        for(int32 I=0;I<=Steps;++I){
            const double T=double(I)/Steps, X=FMath::Lerp(A,B,T);
            const int32 J=Add(Section,X,FMath::Lerp(LowA,LowB,T));
            Add(Section,X,FMath::Lerp(HighA,HighB,T));
            if(I){
                Section.Triangle(J-2,J,J+1);
                Section.Triangle(J-2,J+1,J-1);
            }
        }
    }

    void Build(int32 Team)
    {
        Strip(Backing,-1,-.78,-.78,-1,.78,1);
        Strip(Backing,-.78,.78,-1,-1,1,1);
        Strip(Backing,.78,1,-1,-.78,1,.78);
        if(Team==0){
            // Two rising chevrons with a dark gap between the strokes.
            for(double Tip:{.84,.05}){
                Strip(Symbol,-.82,0,Tip-.82,Tip-.40,Tip-.42,Tip);
                Strip(Symbol,0,.82,Tip-.40,Tip-.82,Tip,Tip-.42);
            }
        }else{
            // Closed ring with a separate central disc.
            const int32 CenterIndex=Add(Symbol,0,0);
            for(int32 I=0;I<=32;++I){
                const double Theta=UE_TWO_PI*I/32.;
                const double X=FMath::Cos(Theta),Y=FMath::Sin(Theta);
                const int32 J=Add(Symbol,.19*X,.19*Y);
                Add(Symbol,.52*X,.52*Y);
                Add(Symbol,.86*X,.86*Y);
                if(I){
                    Symbol.Triangle(CenterIndex,J-3,J);
                    Symbol.Triangle(J-2,J+1,J+2);
                    Symbol.Triangle(J-2,J+2,J-1);
                }
            }
        }
    }
};

void Clear(USkeletalMeshComponent* Mesh)
{
    if(!IsValid(Mesh)) return;
    const auto Children=Mesh->GetAttachChildren();
    for(USceneComponent* Child:Children)
        if(IsValid(Child) && Child->ComponentHasTag(Tag)) Child->DestroyComponent();
}

void ShowOnly(USkeletalMeshComponent* Mesh,USceneCaptureComponent2D* Capture)
{
    Capture->ClearShowOnlyComponents();
    Capture->ShowOnlyComponent(Mesh);
    for(USceneComponent* Child:Mesh->GetAttachChildren())
        if(auto* Part=Cast<UProceduralMeshComponent>(Child); Part && Part->ComponentHasTag(Tag))
            Capture->ShowOnlyComponent(Part);
}

static bool Fit(USkeletalMeshComponent& Mesh,FPatch* Patches)
{
    const FReferenceSkeleton& Ref=Mesh.GetSkeletalMeshAsset()->GetRefSkeleton();
    const FName Bones[]={Mounts[0],Mounts[1],Mounts[2],TEXT("lowerarm_l"),TEXT("lowerarm_r")};
    FTransform Bind[UE_ARRAY_COUNT(Bones)];
    for(int32 I=0;I<UE_ARRAY_COUNT(Bones);++I){
        const int32 Index=Ref.FindBoneIndex(Bones[I]);
        if(Index==INDEX_NONE) return false;
        Bind[I]=Ref.GetBoneAbsoluteTransform(Index);
    }
    const FVector Left=(Bind[1].GetLocation()-Bind[2].GetLocation()).GetSafeNormal2D();
    for(int32 I=0;I<UE_ARRAY_COUNT(Mounts);++I){
        FPatch& Patch=Patches[I];
        Patch.Bone=Bind[I];
        if(I==0){
            Patch.Across=Left;
            Patch.Up=FVector::UpVector;
            Patch.Out=Left^Patch.Up;
            Patch.Center=Bind[0].GetLocation()+Patch.Out*15.65-Patch.Up*6.6;
        }else{
            Patch.Sleeve=true;
            const double Side=I==1?1.:-1.;
            Patch.Up=(Bind[I].GetLocation()-Bind[I+2].GetLocation()).GetSafeNormal();
            Patch.Out=FVector::VectorPlaneProject(Left*Side,Patch.Up).GetSafeNormal();
            Patch.Across=(Patch.Up^Patch.Out)*Side;
            Patch.Center=Bind[I].GetLocation()-Patch.Up*10.2;
        }
    }
    return true;
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
bool Surface(USkeletalMeshComponent& Mesh,EPanel Panel,int32 Grid,TArray<FVector>& Out)
{
    FPatch Patches[UE_ARRAY_COUNT(Mounts)];
    if(Grid<2 || Grid>64 || !Mesh.GetSkeletalMeshAsset() || !Fit(Mesh,Patches)) return false;
    const int32 I=Panel==EPanel::Left?1:Panel==EPanel::Right?2:0;
    FPatch& Patch=Patches[I];
    if(Panel==EPanel::Chest) Patch.TurnToChest();
    for(USceneComponent* Child:Mesh.GetAttachChildren()){
        if(!IsValid(Child) || !Child->ComponentHasTag(Tag) || Child->GetAttachSocketName()!=Mounts[I]) continue;
        if(!Child->IsRegistered() || !Child->IsVisible()) return false;
        const FTransform Pose=Child->GetComponentTransform();
        Out.Reset(Grid*Grid);
        for(int32 Y=0;Y<Grid;++Y) for(int32 X=0;X<Grid;++X){
            FVector N;
            const FVector P=Patch.SurfacePoint(2.*X/(Grid-1)-1.,2.*Y/(Grid-1)-1.,.24,N);
            Out.Add(Pose.TransformPosition(Patch.Bone.InverseTransformPosition(P)));
        }
        return true;
    }
    return false;
}
#endif

void Dress(USkeletalMeshComponent* Mesh,int32 Team)
{
    Clear(Mesh);
    if((Team!=0 && Team!=1) || !IsValid(Mesh) || !Mesh->GetWorld() ||
       Mesh->GetWorld()->GetNetMode()==NM_DedicatedServer || !Mesh->GetSkeletalMeshAsset()) return;
    const int32 ClothIndex=Mesh->GetMaterialIndex(TEXT("Harness"));
    const int32 InkIndex=Mesh->GetMaterialIndex(TEXT("Reflector"));
    if(ClothIndex==INDEX_NONE || InkIndex==INDEX_NONE) return;
    auto* Cloth=Mesh->GetMaterial(ClothIndex);
    auto* Ink=Mesh->GetMaterial(InkIndex);
    FPatch Patches[UE_ARRAY_COUNT(Mounts)];
    if(!Cloth || !Ink || !Fit(*Mesh,Patches)) return;
    for(int32 I=0;I<UE_ARRAY_COUNT(Mounts);++I){
        FPatch& Patch=Patches[I];
        Patch.Build(Team);
        if(!I){
            Patch.TurnToChest();
            Patch.Build(Team);
        }
        auto* Part=NewObject<UProceduralMeshComponent>(Mesh,NAME_None,RF_Transient);
        Part->ComponentTags.Add(Tag);
        Part->SetupAttachment(Mesh,Mounts[I]);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetAffectDynamicIndirectLighting(false);
        Part->SetVisibleInRayTracing(false);
        Part->SetOwnerNoSee(Mesh->bOwnerNoSee);
        Part->SetVisibleInSceneCaptureOnly(Mesh->bVisibleInSceneCaptureOnly);
        Part->SetCachedMaxDrawDistance(6000.f);
        const auto& Channels=Mesh->LightingChannels;
        Part->SetLightingChannels(Channels.bChannel0,Channels.bChannel1,Channels.bChannel2);
        auto Submit=[&](int32 Section,FSection& Data,UMaterialInterface* Material){
            Part->CreateMeshSection(Section,Data.Positions,Data.Triangles,Data.Normals,{},{},{},false);
            Part->SetMaterial(Section,Material);
        };
        Submit(0,Patch.Backing,Cloth);
        Submit(1,Patch.Symbol,Ink);
        Part->RegisterComponentWithWorld(Mesh->GetWorld());
    }
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaOpponent.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaTeamCrestTest,"ModArena.Cast.TeamCrests",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaTeamCrestTest::RunTest(const FString& Parameters)
{
    UWorld* World=nullptr;
    for(const FWorldContext& Context:GEngine->GetWorldContexts()){
        auto* Candidate=Context.World();
        if(Candidate && Candidate->IsGameWorld() && Candidate->GetNetMode()!=NM_DedicatedServer){
            World=Candidate;
            break;
        }
    }
    auto* Asset=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Rook/SK_Rook"));
    if(!TestNotNull(TEXT("game world"),World) || !TestNotNull(TEXT("Rook asset"),Asset)) return false;
    auto* Mesh=NewObject<USkeletalMeshComponent>();
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetVisibleInSceneCaptureOnly(true);
    Mesh->SetLightingChannels(false,true,false);
    Mesh->SetSkeletalMesh(Asset);
    Mesh->RegisterComponentWithWorld(World);
    auto* Extra=NewObject<USceneComponent>();
    Extra->SetupAttachment(Mesh);
    Extra->RegisterComponentWithWorld(World);
    auto* Preview=NewObject<USceneCaptureComponent2D>();
    int32 Counts[2]={};
    for(int32 Side:{-1,0,0,1,1,-1}){
        ArenaOpponent::Dress(Mesh,1,Side);
        ArenaCrest::ShowOnly(Mesh,Preview);
        TestEqual(TEXT("preview includes only the current kit"),Preview->ShowOnlyComponents.Num(),Side<0?1:4);
        TestTrue(TEXT("unrelated attachment retained"),Extra->GetAttachParent()==Mesh);
        TSet<FName> Seen;
        for(USceneComponent* Child:Mesh->GetAttachChildren()){
            auto* Part=Cast<UProceduralMeshComponent>(Child);
            if(!Part || !Part->ComponentHasTag(ArenaCrest::Tag)) continue;
            TestTrue(TEXT("registered cosmetic"),Part->IsRegistered() && !Part->GetIsReplicated() &&
                Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                !Part->GetGenerateOverlapEvents() && !Part->CanEverAffectNavigation());
            TestTrue(TEXT("portrait visibility and lighting"),Part->bVisibleInSceneCaptureOnly &&
                Part->LightingChannels.bChannel1 && !Part->LightingChannels.bChannel0);
            TestFalse(TEXT("one per bone"),Seen.Contains(Part->GetAttachSocketName()));
            Seen.Add(Part->GetAttachSocketName());
            auto* Glyph=Part->GetProcMeshSection(1);
            if(!TestNotNull(TEXT("reflective section"),Glyph)) continue;
            TestTrue(TEXT("no collision mesh"),!Glyph->bEnableCollision);
            TestTrue(TEXT("uses reflective material"),Part->GetMaterial(1)==Mesh->GetMaterial(Mesh->GetMaterialIndex(TEXT("Reflector"))));
            if(Side>=0) Counts[Side]=Glyph->ProcIndexBuffer.Num();
            bool Valid=Glyph->ProcIndexBuffer.Num()>0 && Glyph->ProcIndexBuffer.Num()%3==0;
            for(const auto& V:Glyph->ProcVertexBuffer)
                if(V.Position.ContainsNaN() || V.Position.Size()>32. || !V.Normal.IsNormalized()) Valid=false;
            for(uint32 Index:Glyph->ProcIndexBuffer)
                if(Index>=uint32(Glyph->ProcVertexBuffer.Num())) Valid=false;
            TestTrue(TEXT("finite local geometry, normals and indices"),Valid);
        }
        TestEqual(TEXT("neutral removes all mounts"),Seen.Num(),Side<0?0:3);
        if(Side>=0) for(const FName Bone:ArenaCrest::Mounts)
            TestTrue(TEXT("mounted at intended bone"),Seen.Contains(Bone));
    }
    TestTrue(TEXT("teams have different geometry"),Counts[0]>0 && Counts[1]>0 && Counts[0]!=Counts[1]);
    TestTrue(TEXT("original skeleton and collision retained"),Mesh->GetSkeletalMeshAsset()==Asset &&
        Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
    ArenaCrest::Clear(Mesh);
    Extra->DestroyComponent();
    Mesh->DestroyComponent();
    return true;
}
#endif
