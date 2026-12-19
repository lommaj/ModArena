#include "ArenaRookHair.h"
#include "ArenaRookFace.h"
#include "GoreLab.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "ReferenceSkeleton.h"

namespace ArenaRookHair
{
static const FName Tag(TEXT("Arena.Rook.Hair"));
static const FName Head(TEXT("head"));

// The imported hair and brow maps are nearly black. The swept locks sample
// the dense, opaque strand field of T_Rook_Hair (mean sRGB 19/255).
struct FPalette
{
    FLinearColor Roots,Brows,Locks,Highlights;
};
static const FPalette Palettes[]={
    {{2.2f,1.25f,.8f},{2.8f,2.1f,1.6f},{4.9f,2.4f,1.24f},{8.6f,4.1f,1.9f}},
    {{.74f,.61f,.6f},{1.45f,1.6f,1.6f},{1.23f,1.02f,1.f},{2.45f,1.95f,1.69f}},
    {{5.7f,1.55f,.84f},{4.8f,2.1f,1.5f},{10.6f,2.8f,1.51f},{18.7f,6.4f,2.46f}},
    {{5.1f,4.75f,4.5f},{5.2f,7.f,7.f},{9.4f,8.8f,8.6f},{23.f,22.f,20.7f}}
};

// Authoring coordinates in centimetres from the Rook.mesh reference pose.
// X goes toward the wearer's left, Y toward the nose and Z up. The original
// short masked hair remains under the new silhouette and softens the hairline.
struct FLocks
{
    TArray<FVector> Positions,Normals;
    TArray<FVector2D> UV;
    TArray<int32> Triangles;

    void Face(int32 A,int32 B,int32 C)
    {
        const FVector N=(Positions[B]-Positions[A])^(Positions[C]-Positions[A]);
        if((N|Normals[A])>0) Swap(B,C);
        Triangles.Append({A,B,C});
    }

    // Sweep a tapered, flattened lock along a cubic, transporting its width
    // axis down the curve. The two UV edges share a normal at the seam.
    void Sweep(FVector A,FVector B,FVector C,FVector D,double Width,double Depth,
               FVector Across=FVector::ForwardVector,int32 Steps=9)
    {
        constexpr int32 Sides=8;
        const double U0=.172+.004*(Positions.Num()%7);
        const FVector Pivot(0,.663123,162.575101);
        for(int32 I=0;I<=Steps;++I){
            const double T=double(I)/Steps,S=1-T;
            const FVector Center=A*(S*S*S)+B*(3*S*S*T)+C*(3*S*T*T)+D*(T*T*T);
            const FVector Tangent=((B-A)*(S*S)+(C-B)*(2*S*T)+(D-C)*(T*T)).GetSafeNormal();
            Across=FVector::VectorPlaneProject(Across,Tangent).GetSafeNormal();
            FVector Out=Tangent^Across;
            if(Across.IsNearlyZero()) Tangent.FindBestAxisVectors(Across,Out);
            const double Radius=.045+.56*S*S+.82*FMath::Sin(UE_DOUBLE_PI*T);
            for(int32 J=0;J<=Sides;++J){
                const double Angle=2*UE_DOUBLE_PI*J/Sides;
                const double X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
                const int32 K=Positions.Add(Center-Pivot+(Across*(X*Width)+Out*(Y*Depth))*Radius);
                Normals.Add((Across*(X/Width)+Out*(Y/Depth)).GetSafeNormal());
                UV.Emplace(U0+.065*J/Sides,.194+.11*T);
                if(I && J){
                    Face(K-Sides-2,K-Sides-1,K);
                    Face(K-Sides-2,K,K-1);
                }
            }
        }
    }
};

struct FCut
{
    FLocks Shade[2];

    // Part just off the right temple, fan across the brow and roll backward.
    void Quiff()
    {
        for(int32 I=0;I<23;++I){
            const double X=-6.7+.61*I,R=X*X;
            const double Rise=.43*FMath::Sin(2.13*I);
            const double Sweep=X<-4.5?-1.25:2.45-.15*X;
            Shade[I%5==1].Sweep({X,12.7-.08*R,173.35-.04*R},
                {X+.1*Sweep,16.8-.079*R,181.8-.065*R+Rise},
                {X+Sweep,10.6-.04*R,186.2-.086*R+Rise},
                {.73*X+Sweep,-5.8,177.6-.052*R},.73,.79);
        }
        for(double S:{-1.,1.}) for(int32 I=0;I<6;++I){
            const double H=169.+I*.86;
            Shade[I==4].Sweep({7.1*S,8.4,H},{8.94*S,6,H+3.2},
                {9.25*S,-2,H+4.7},{6.3*S,-8,H+2.5},.69,.55,FVector::UpVector);
        }
    }

    // Stagger small hooked tufts over the crown. The outer rows recede at
    // the temples, leaving the ears and the natural short cut visible below.
    void Coils()
    {
        FRandomStream Random(81021);
        for(int32 Row=-6;Row<=6;++Row) for(int32 Col=-5;Col<=5;++Col){
            const double X=Col*1.59+(Row%2)*.67,Y=Row*1.77+1.72;
            const double R=FMath::Square(X/8.5)+FMath::Square((Y-1.72)/12.35);
            if(R>1) continue;
            const double Z=180.95-3.4*R-1.4*R*R+Random.FRandRange(-.24f,.31f);
            const double H=Random.FRandRange(2.1f,3.54f);
            const double Twist=Random.FRandRange(0.f,6.28f);
            const FVector Side(FMath::Cos(Twist),FMath::Sin(Twist),0);
            const FVector Dir=FVector::UpVector^Side;
            const FVector Root(X,Y,Z);
            const FVector Lift=FVector(X*.074,(Y-1.72)*.043,1).GetSafeNormal();
            Shade[Random.FRand()<.17f].Sweep(Root-.55*Side-.93*Lift,
                Root-1.45*Side+H*Lift+.52*Dir,Root+1.41*Side+H*Lift+.6*Dir,
                Root+.67*Side-.74*Lift,.93,.82,Dir,7);
        }
    }

    void Knot()
    {
        for(int32 I=0;I<24;++I){
            const double X=-7.4+.64*I,R=X*X;
            Shade[I%6==2].Sweep({X,12.95-.089*R,173.82-.052*R},
                {X*1.21,11.95-.055*R,182.3-.092*R},
                {.96*X,-.9,182.7-.053*R},{.24*X,-8,179.75},.89,.47);
        }
        // Interleaved turns around a buried center. Each root dives back
        // into the scalp or the next turn to prevent a hollow ring.
        const FVector Center(0,-8.4,181.35);
        for(int32 I=0;I<28;++I){
            const double A=2*UE_DOUBLE_PI*I/28;
            const FVector R(FMath::Cos(A),0,FMath::Sin(A));
            const FVector T(-R.Z,0,R.X);
            const FVector Back(0,-1,0);
            const double Radius=4.46+.25*FMath::Cos(5*A);
            Shade[I%4==1].Sweep(Center-3.9*Back+.38*R,
                Center+R*Radius-T*1.68-3.15*Back,Center+R*(Radius+1.1)+T*1.4+4.2*Back,
                Center-.47*R+3.18*Back,.94,1.13,T,11);
        }
        for(double S:{-1.,1.}) for(int32 I=0;I<8;++I){
            const double H=165.6+I*1.2;
            Shade[I==6].Sweep({7.28*S,5.8,H},{9.85*S,.3,H+.4},
                {7.65*S,-8.6,173.+I*.87},{.7*S,-7.6,181.},.92,.65,FVector::UpVector);
        }
    }

    void Silver()
    {
        for(int32 I=0;I<22;++I){
            const double X=-6.65+.63*I,R=X*X;
            const double Lift=.4*FMath::Cos(I*2.72);
            Shade[I%3==0 || X>4].Sweep({X,12.62-.075*R,173.35-.015*R},
                {X-.4,13.52-.055*R,179.5-.043*R+Lift},
                {X-3.2,4.7,184.65-.068*R+Lift},{.75*X-1.6,-7.4,177.-.04*R},.71,.61);
        }
        for(double S:{-1.,1.}) for(int32 I=0;I<9;++I){
            const double H=165.1+.95*I;
            Shade[I%4!=0].Sweep({7.35*S,5.9,H},{8.85*S,6.1,H+2.8},
                {9.55*S,.62,H+4.4},{7.26*S,-7.2,H+2.7},.63,.43,FVector::UpVector);
        }
    }

    void Facial(int32 Style)
    {
        // Paired short sweeps above the lip. Split at the philtrum. Keep
        // the nostrils and the mouth seam exposed for close portraits.
        for(double S:{-1.,1.}) for(int32 I=0;I<6;++I){
            const double H=160.32+.127*I;
            Shade[I==4].Sweep({S*.09,15.35,H},{S*1.23,16.48-.061*I,H+.42},
                {S*2.67,14.82,H-.31},{S*(3.32+.068*I),13.74,H-(Style==0?.65:1.6)},
                .167,.19,FVector::UpVector,7);
        }
        if(Style==0) return;
        const bool Long=Style==3;
        const double Length=Long?3.72:1.52;
        for(int32 I=-10;I<=10;++I){
            const double X=I*.32,R=X*X;
            const double H=(FMath::Abs(X)<1.18?157.89:157.54)+.13*R;
            Shade[(I%4==0) || (Long && I%3==0)].Sweep({X,15.42-.122*R,H},
                {X*1.19,17.29-.165*R,H-.52},{X,17.37-.18*R,154.27-Length+.21*R},
                {.84*X,13.49-.16*R,155.56-Length+.18*R+.24*FMath::Sin(I*2.1)},.44,.84);
        }
        if(!Long) return;
        // Fan the beard from the temple down the measured cheek contour.
        for(double S:{-1.,1.}) for(int32 I=0;I<14;++I){
            const double T=I/13.;
            const double X=3.12+4.36*T;
            const double Y=14.19-2.52*T-4.51*T*T;
            const double H=159.62+5.7*T*T;
            Shade[I%3==1].Sweep({S*X,Y-.27,H},{S*(X+.57),Y+.25,H-.74},
                {S*(X+.27),Y-.54,153.68+5.04*T},{S*(X-1.28),Y-2.9,153.63+4.15*T},
                .54,.92,FVector(1,-S*(.52+1.83*T),0),8);
        }
    }

    explicit FCut(int32 Style)
    {
        switch(Style){
            case 0: Quiff(); break;
            case 1: Coils(); break;
            case 2: Knot(); break;
            default: Silver(); break;
        }
        if(Style!=2) Facial(Style);
    }
};

void Clear(USkeletalMeshComponent* Mesh)
{
    if(!IsValid(Mesh)) return;
    auto* Rig=Cast<AImpactRig>(Mesh->GetOwner());
    const auto Children=Mesh->GetAttachChildren();
    for(USceneComponent* Part:Children){
        if(!IsValid(Part) || !Part->ComponentHasTag(Tag)) continue;
        if(Rig) Rig->Effects.Remove(Part);
        Part->DestroyComponent();
    }
}

void AddToPortrait(USkeletalMeshComponent* Mesh,USceneCaptureComponent2D* Capture)
{
    if(!IsValid(Mesh) || !IsValid(Capture)) return;
    for(USceneComponent* Child:Mesh->GetAttachChildren())
        if(auto* Part=Cast<UProceduralMeshComponent>(Child); Part && Part->ComponentHasTag(Tag))
            Capture->ShowOnlyComponent(Part);
}

void Dress(USkeletalMeshComponent* Mesh,uint32 Style)
{
    if(!IsValid(Mesh) || !Mesh->GetWorld() || Mesh->GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    Clear(Mesh);
    auto* Model=Mesh->GetSkeletalMeshAsset();
    if(!Model || Mesh->IsBoneHiddenByName(Head)) return;
    const int32 Hair=Mesh->GetMaterialIndex(TEXT("Hair")),Brows=Mesh->GetMaterialIndex(TEXT("Brows"));
    if(!Model->GetMaterials().IsValidIndex(Hair) || Brows==INDEX_NONE) return;
    auto* Material=Model->GetMaterials()[Hair].MaterialInterface.Get();
    if(!Material) return;
    const auto& Ref=Model->GetRefSkeleton();
    const int32 HeadIndex=Ref.FindBoneIndex(Head),LeftArm=Ref.FindBoneIndex(TEXT("upperarm_l")),
                RightArm=Ref.FindBoneIndex(TEXT("upperarm_r"));
    if(HeadIndex==INDEX_NONE || LeftArm==INDEX_NONE || RightArm==INDEX_NONE) return;
    const FVector Left=(Ref.GetBoneAbsoluteTransform(LeftArm).GetLocation()-
                        Ref.GetBoneAbsoluteTransform(RightArm).GetLocation()).GetSafeNormal2D();
    const auto& Palette=Palettes[Style%4];
    if(auto* Hairline=Mesh->CreateDynamicMaterialInstance(Hair)) Hairline->SetVectorParameterValue(TEXT("Tint"),Palette.Roots);
    if(auto* Brow=Mesh->CreateDynamicMaterialInstance(Brows)) Brow->SetVectorParameterValue(TEXT("Tint"),Palette.Brows);

    // Cache vertex data, never components, dynamic materials or game worlds.
    static const FCut Cuts[]={FCut(0),FCut(1),FCut(2),FCut(3)};
    auto* Part=NewObject<UProceduralMeshComponent>(Mesh,NAME_None,RF_Transient);
    Part->ComponentTags.Add(Tag);
    Part->SetupAttachment(Mesh,Head);
    Part->SetRelativeRotation(Ref.GetBoneAbsoluteTransform(HeadIndex).GetRotation().Inverse()*
        FRotationMatrix::MakeFromXY(Left,FVector::UpVector^Left).ToQuat());
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(!Mesh->bVisibleInSceneCaptureOnly && Mesh->CastShadow);
    Part->SetAffectDynamicIndirectLighting(false);
    Part->SetVisibleInRayTracing(false);
    Part->SetOwnerNoSee(Mesh->bOwnerNoSee);
    Part->SetVisibleInSceneCaptureOnly(Mesh->bVisibleInSceneCaptureOnly);
    Part->SetHiddenInGame(Mesh->bHiddenInGame);
    Part->SetVisibility(Mesh->GetVisibleFlag());
    Part->SetCachedMaxDrawDistance(6000.f);
    const auto& Channels=Mesh->LightingChannels;
    Part->SetLightingChannels(Channels.bChannel0,Channels.bChannel1,Channels.bChannel2);
    for(int32 Section=0;Section<2;++Section){
        const auto& Data=Cuts[Style%4].Shade[Section];
        Part->CreateMeshSection(Section,Data.Positions,Data.Triangles,Data.Normals,Data.UV,{},{},false);
        if(auto* Paint=UMaterialInstanceDynamic::Create(Material,Part)){
            Paint->SetVectorParameterValue(TEXT("Tint"),Section?Palette.Highlights:Palette.Locks);
            Paint->SetScalarParameterValue(TEXT("Rough"),Section?.59f:.71f);
            Part->SetMaterial(Section,Paint);
        }else Part->SetMaterial(Section,Material);
    }
    const int32 Skin=Mesh->GetMaterialIndex(TEXT("Skin"));
    if(Skin!=INDEX_NONE) ArenaRookFace::Add(Part,Mesh->GetMaterial(Skin),Style);
    Part->RegisterComponentWithWorld(Mesh->GetWorld());
    Part->SetComponentTickEnabled(false);
    // Impact rigs transfer attachments listed here to a detached branch in
    // world space, and destroy them on rebuild along with all other effects.
    if(auto* Rig=Cast<AImpactRig>(Mesh->GetOwner())) Rig->Effects.Add(Part);
}
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCrest.h"
#include "ArenaOpponent.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRookHairProof,"ModArena.Cast.RookHair",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaRookHairProof::RunTest(const FString&)
{
    using namespace ArenaRookHair;
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts()){
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone)
            World=Context.World();
    }
    auto* Model=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Rook/SK_Rook"));
    if(!TestNotNull(TEXT("standalone game"),World) || !TestNotNull(TEXT("Rook"),Model)) return false;
    auto Find=[&](USkeletalMeshComponent* Mesh){
        UProceduralMeshComponent* Found=nullptr;
        for(USceneComponent* Child:Mesh->GetAttachChildren()){
            if(!Child || !Child->ComponentHasTag(Tag)) continue;
            TestNull(TEXT("one hair component per head"),Found);
            Found=Cast<UProceduralMeshComponent>(Child);
        }
        return Found;
    };
    auto* Mesh=NewObject<USkeletalMeshComponent>();
    Mesh->SetSkeletalMesh(Model);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetLightingChannels(false,true,false);
    Mesh->SetVisibleInSceneCaptureOnly(true);
    Mesh->SetOwnerNoSee(true);
    Mesh->RegisterComponentWithWorld(World);
    auto* Preview=NewObject<USceneCaptureComponent2D>();
    TSet<int32> Shapes;
    TSet<FColor> Colors;
    TArray<TArray<FVector>> Faces;
    const int32 Skin=Mesh->GetMaterialIndex(TEXT("Skin"));
    for(int32 Style=0;Style<4;++Style){
        int32 Expected=0;
        auto& Look=Faces.AddDefaulted_GetRef();
        for(int32 Team:{-1,0,1}){
            Mesh->SetHiddenInGame(true,true);
            ArenaOpponent::Dress(Mesh,Style,Team);
            auto* Part=Find(Mesh);
            if(!TestNotNull(TEXT("hair mounted"),Part)) continue;
            TestTrue(TEXT("hidden when redressed"),Part->bHiddenInGame);
            Mesh->SetHiddenInGame(false,true);
            TestTrue(TEXT("visible after respawn"),Part->IsVisible());
            TestTrue(TEXT("head only, local, inert"),Part->GetAttachSocketName()==Head && !Part->GetIsReplicated() &&
                Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Part->GetGenerateOverlapEvents() &&
                !Part->CanEverAffectNavigation() && !Part->IsComponentTickEnabled() && Part->bOwnerNoSee);
            TestTrue(TEXT("portrait visibility"),Part->bVisibleInSceneCaptureOnly && Part->LightingChannels.bChannel1 &&
                     !Part->LightingChannels.bChannel0);
            ArenaCrest::ShowOnly(Mesh,Preview);
            AddToPortrait(Mesh,Preview);
            TestEqual(TEXT("body, hair and current crests"),Preview->ShowOnlyComponents.Num(),Team<0?2:5);
            int32 Triangles=0;
            bool Valid=Part->GetNumSections()==3;
            for(int32 Index=0;Index<2;++Index){
                const auto* Section=Part->GetProcMeshSection(Index);
                if(!Section || Section->bEnableCollision || Section->ProcIndexBuffer.IsEmpty()){Valid=false;continue;}
                Triangles+=Section->ProcIndexBuffer.Num()/3;
                for(const auto& V:Section->ProcVertexBuffer)
                    if(V.Position.ContainsNaN() || V.Position.Size()>30 || !V.Normal.IsNormalized() ||
                       V.UV0.X<.16 || V.UV0.X>.27 || V.UV0.Y<.19 || V.UV0.Y>.31) Valid=false;
                for(uint32 K:Section->ProcIndexBuffer)
                    if(K>=uint32(Section->ProcVertexBuffer.Num())) Valid=false;
                auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Index));
                const FLinearColor Tint=Index?Palettes[Style].Highlights:Palettes[Style].Locks;
                if(!Paint || !Paint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(Tint)) Valid=false;
            }
            TestTrue(TEXT("valid geometry, UVs and team-independent tints"),Valid);
            const auto* Face=Part->GetProcMeshSection(ArenaRookFace::Section);
            if(!TestNotNull(TEXT("contour section"),Face)) continue;
            TestTrue(TEXT("contours reuse current skin"),
                Skin!=INDEX_NONE && Part->GetMaterial(ArenaRookFace::Section)==Mesh->GetMaterial(Skin));
            const auto& Verts=Face->ProcVertexBuffer;
            const auto& Indices=Face->ProcIndexBuffer;
            bool Fit=!Face->bEnableCollision && Verts.Num()>500 && Indices.Num()>1500 && Indices.Num()%3==0;
            for(int32 I=0;I<Verts.Num();++I){
                const auto& V=Verts[I];
                if(V.Position.ContainsNaN() || V.Position.Y<2 || V.Position.Y>17 ||
                   FMath::Abs(V.Position.Z)>9 || !V.Normal.IsNormalized() ||
                   V.UV0.X<=0 || V.UV0.X>=1 || V.UV0.Y<=0 || V.UV0.Y>=1) Fit=false;
                if(Team<0) Look.Add(V.Position);
                else if(!Look.IsValidIndex(I) || !V.Position.Equals(Look[I],.0001)) Fit=false;
            }
            for(int32 I=0;Fit && I<Indices.Num();I+=3){
                const uint32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
                if(FMath::Max3(A,B,C)>=uint32(Verts.Num())){Fit=false;break;}
                const FVector N=(Verts[C].Position-Verts[A].Position)^(Verts[B].Position-Verts[A].Position);
                if((N|(Verts[A].Normal+Verts[B].Normal+Verts[C].Normal))<=0) Fit=false;
            }
            TestTrue(TEXT("fitted, non-degenerate contours unaffected by team"),Fit && Look.Num()==Verts.Num());
            if(Team<0){
                for(int32 Prior=0;Prior<Style;++Prior){
                    int32 Changed=0;
                    for(int32 I=0;I<FMath::Min(Look.Num(),Faces[Prior].Num());++I)
                        if(FVector::Dist(Look[I],Faces[Prior][I])>.125) ++Changed;
                    TestTrue(TEXT("different adult facial profiles"),Changed>25);
                }
                Expected=Triangles;
                Shapes.Add(Triangles);
                Colors.Add((Palettes[Style].Locks*.04f).ToFColor(true));
                UE_LOG(LogTemp,Display,TEXT("ROOK hair style=%d triangles=%d"),Style,Triangles);
                UE_LOG(LogTemp,Display,TEXT("ROOK face style=%d vertices=%d triangles=%d"),Style,Verts.Num(),Indices.Num()/3);
            }
            TestEqual(TEXT("team change preserves cut"),Triangles,Expected);
        }
    }
    TestEqual(TEXT("four distinct cuts"),Shapes.Num(),4);
    TestEqual(TEXT("four hair tints"),Colors.Num(),4);
    ArenaCrest::Clear(Mesh);
    ArenaRookHair::Clear(Mesh);
    TestNull(TEXT("profile cleanup"),Find(Mesh));
    Mesh->DestroyComponent();

    // The ordinary impact path must transfer the existing component exactly
    // once. Rebuilding a bot must retire even a previously detached accessory.
    auto* Rig=World->SpawnActor<AImpactRig>();
    if(!TestNotNull(TEXT("temporary rig"),Rig)) return false;
    Rig->Origin=FVector(0,0,12000);
    Rig->bRelay=false;
    Rig->Rebuild();
    ArenaOpponent::Dress(Rig->Body,2,-1,true);
    Rig->Body->RefreshBoneTransforms();
    if(auto* Part=Find(Rig->Body)){
        const FVector Before=Part->GetComponentLocation();
        auto* Paint=Rig->Body->GetMaterial(Skin);
        const bool Accepted=Rig->PresentImpact({Head,Before,FVector::ForwardVector,0.f,931u,1u,true});
        TestTrue(TEXT("head detail transferred with captured pose"),Accepted &&
            Cast<ULabFragment>(Part->GetAttachParent()) && !Find(Rig->Body) &&
            Part->GetComponentLocation().Equals(Before,.1));
        TestTrue(TEXT("transferred contours retain skin"),Paint && Part->GetProcMeshSection(ArenaRookFace::Section) &&
                 Part->GetMaterial(ArenaRookFace::Section)==Paint);
        Rig->Rebuild();
        TestFalse(TEXT("no orphan after bot reset"),IsValid(Part));
    }else AddError(TEXT("missing fallen hair"));
    Rig->Destroy();
    return !HasAnyErrors();
}
#endif
