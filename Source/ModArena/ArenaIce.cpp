#include "ArenaMode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ArenaIce
{
void Burst(AArenaRunner& Pawn,const FVector& Center,const FVector& Direction,int32 Seed);
void Pop(AArenaRunner& Pawn,const FVector& Center,int32 Seed);
constexpr double Radius=66., HalfHeight=99., CenterZ=11.;

static void VisualOnly(UPrimitiveComponent& C)
{
    C.SetMobility(EComponentMobility::Movable);
    C.SetCollisionProfileName(TEXT("NoCollision"));
    C.SetGenerateOverlapEvents(false);
    C.SetCanEverAffectNavigation(false);
    C.SetCastShadow(false);
    C.SetReceivesDecals(false);
    C.SetVisibleInRayTracing(false);
}

// Face-local coordinates in centimetres. No texture dependencies. The front
// face has a clear central window for the eyes, shoulder crests and suit.
struct FFacetBatch
{
    TArray<FVector> Points,Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Indices;
    FVector Face=FVector::ForwardVector;

    void Tri(FVector2D A,FVector2D B,FVector2D C,double Depth)
    {
        const int32 I=Points.Num();
        const FVector Across(-Face.Y,Face.X,0);
        for(FVector2D P:{A,B,C}){
            Points.Add(Face*Depth+Across*P.X+FVector(0,0,P.Y));
            Normals.Add(Face);
            Tangents.Emplace(Across,false);
        }
        if(FVector2D::CrossProduct(B-A,C-A)>0) Indices.Append({I,I+2,I+1});
        else Indices.Append({I,I+1,I+2});
    }

    void Vein(FVector2D A,FVector2D B,double Width,double Tip)
    {
        const FVector2D T=(B-A).GetSafeNormal();
        const FVector2D N(-T.Y,T.X);
        Tri(A-N*Width,A+N*Width,B-N*Tip,Radius+.24);
        if(Tip>0) Tri(A+N*Width,B+N*Tip,B-N*Tip,Radius+.24);
    }

    void Submit(UProceduralMeshComponent& Mesh,int32 Section,UMaterialInterface* Finish)
    {
        Mesh.CreateMeshSection(Section,Points,Indices,Normals,TArray<FVector2D>(),TArray<FColor>(),Tangents,false);
        Mesh.SetMaterial(Section,Finish);
    }
};

static void Detail(AArenaRunner& Pawn,UStaticMeshComponent& Core,UMaterialInterface* Haze,UMaterialInterface* Alloy)
{
    auto* DetailMesh=NewObject<UProceduralMeshComponent>(&Pawn);
    VisualOnly(*DetailMesh);
    DetailMesh->SetupAttachment(&Core);
    DetailMesh->SetAbsolute(false,false,true);
    DetailMesh->SetOwnerNoSee(true);
    DetailMesh->ComponentTags.Add(TEXT("IceDetail"));
    FRandomStream Rng(59117);
    FFacetBatch Crystal,Glint;
    for(FVector Face:{FVector(1,0,0),FVector(0,1,0),FVector(-1,0,0),FVector(0,-1,0)}){
        Crystal.Face=Glint.Face=Face;
        for(double S:{-1.,1.}){
            // Thin polished ridges and broken reflections on all four edges.
            Glint.Vein({S*63.,-95},{S*63.,95},.58,.28);
            Glint.Vein({-63,S*95.},{63,S*95.},.36,.54);
            Glint.Vein({S*61.,-78},{S*61.,-12},.55,0.);
            Glint.Vein({S*61.,84},{S*61.,27},.69,0.);
            // Irregular rime grows along the top and bottom with denser corners.
            for(int32 I=0;I<12;++I){
                const double X=-63.+10.5*I;
                const double D=Rng.FRandRange(6.f,15.f)+FMath::Square((X+5.)/58.)*17.;
                Crystal.Tri({X,95*S},{X+10.5,95*S},{X+Rng.FRandRange(1.f,10.f),S*(95.-D)},Radius+.12);
            }
            Crystal.Tri({S*63.,93},{S*63.,-93},{S*Rng.FRandRange(50.f,58.f),Rng.FRandRange(-48.f,48.f)},Radius+.10);
            // Hairline bifurcations descend from opposite corners. Vary paths
            // by face, keep them well away from the centre of the chest.
            const auto J=[&](){return Rng.FRandRange(-3.f,3.f);};
            const FVector2D A(S*60,S*94),B(S*(43+J()),S*(79+J())),C(S*(48+J()),S*(67+J()));
            const FVector2D D(S*(31+J()),S*(44+J())),E(S*(36+J()),S*(29+J()));
            Glint.Vein(A,B,.98,.68); Glint.Vein(B,C,.68,.53); Glint.Vein(C,D,.53,.37);
            Glint.Vein(D,E,.37,.25); Glint.Vein(E,{S*(22+J()),S*(14+J())},.25,0.);
            Glint.Vein(B,{S*(22+J()),S*(74+J())},.55,0.);
            Glint.Vein(D,{S*56,S*(30+J())},.35,0.);
            // Fine trapped air pockets under the surface, clustered at the rim.
            for(int32 I=0;I<15;++I){
                const double X=S*Rng.FRandRange(39.f,57.f),Y=Rng.FRandRange(-84.f,84.f),Size=Rng.FRandRange(.27f,.86f);
                const double Depth=Rng.FRandRange(56.f,63.f);
                Glint.Tri({X-Size,Y},{X,Y+1.4*Size},{X+Size,Y},Depth);
                Glint.Tri({X-Size,Y},{X,Y-.8*Size},{X+Size,Y},Depth);
            }
        }
    }
    auto* Rim=UMaterialInstanceDynamic::Create(Alloy,&Pawn);
    Rim->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.46f,.89f,1.f));
    Rim->SetScalarParameterValue(TEXT("Glow"),.68f);
    Rim->SetScalarParameterValue(TEXT("Rough"),.17f);
    Glint.Submit(*DetailMesh,0,Rim);
    Crystal.Submit(*DetailMesh,1,Haze);
    DetailMesh->RegisterComponent();
}

static void Build(AArenaRunner& Pawn)
{
    auto* Pane=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/M_SimpleTranslucent.M_SimpleTranslucent"));
    auto* Block=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Foundry/SM_Panel.SM_Panel"));
    auto* Alloy=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Foundry/M_Alloy.M_Alloy"));
    if(!Block || !Alloy || !Pane || Pane->GetBlendMode()!=BLEND_Translucent){
        UE_LOG(LogTemp,Warning,TEXT("ICE missing translucent finish or panel"));
        return;
    }
    auto Tint=[&](FLinearColor Color){
        auto* Mat=UMaterialInstanceDynamic::Create(Pane,&Pawn);
        Mat->SetVectorParameterValue(TEXT("Color"),Color);
        return Mat;
    };
    auto* Clear=Tint({.22f,.64f,.91f,.17f});
    auto* Rime=Tint({.48f,.85f,1.f,.53f});
    auto* Haze=Tint({.29f,.72f,.98f,.32f});
    // Pawn ownership guarantees cleanup on disconnect even without a final
    // thaw notify. Closed one-sided faces leave the inside view unobstructed.
    auto Panel=[&](FVector Offset,FVector Size,UMaterialInterface* Finish,int32 Order){
        auto* C=NewObject<UStaticMeshComponent>(&Pawn);
        VisualOnly(*C);
        C->SetupAttachment(Pawn.GetRootComponent());
        C->SetRelativeLocation(Offset+FVector(0,0,CenterZ));
        C->SetRelativeScale3D(Size/100.);
        C->bDisallowNanite=true;
        C->SetStaticMesh(Block);
        C->SetMaterial(0,Finish);
        C->SetTranslucentSortPriority(Order);
        C->RegisterComponent();
        Pawn.Frost.Add(C);
    };
    Panel({0,0,0},{2*Radius,2*Radius,2*HalfHeight},Clear,0);
    for(double S:{-1.,1.}){
        for(double T:{-1.,1.}) Panel({S*61.,T*61.,0},{8.4,8.4,192},Rime,1);
        Panel({0,0,S*94.5},{129,129,7},Rime,1);
        Panel({0,0,S*87.},{124,124,11},Haze,1);
    }
    Detail(Pawn,*Pawn.Frost[0],Haze,Alloy);

}
}

void AArenaRunner::RefreshFrost()
{
    const bool Intact=Frozen && !IceBroken;
    const bool Broken=Frozen && IceBroken;
    if(GetNetMode()==NM_DedicatedServer) return;
    if(Frozen && Frost.IsEmpty()) ArenaIce::Build(*this);
    for(auto& C:Frost) if(IsValid(C.Get())) C->SetVisibility(Intact,true);
    // Hold the captured pose. Only undo a pause made here, including round resets.
    if(auto* Body=GetMesh()){
        Body->SetHiddenInGame(Broken,true);
        static const FName Paused(TEXT("IcePaused"));
        if(Frozen && !Body->bPauseAnims){
            Body->bPauseAnims=true;
            Body->ComponentTags.AddUnique(Paused);
        }else if(!Frozen && Body->ComponentTags.Remove(Paused)){
            Body->bPauseAnims=false;
        }
    }
}

void AArenaRunner::BreakEffect_Implementation(FVector_NetQuantize10 Center,FVector_NetQuantizeNormal Direction,int32 Seed)
{
    if(GetNetMode()==NM_DedicatedServer) return;
    LastIceSeed=Seed;
    ++LocalShatters;
    ScatterFrozenBody(Center,Direction,Seed);
    ArenaIce::Burst(*this,Center,Direction,Seed);
    ArenaIce::Pop(*this,Center,Seed);
}
