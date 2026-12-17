#include "ArenaMode.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"

namespace ArenaIce
{
namespace Fracture
{
// Each plate has clear faces and a narrow polished rim. The six extreme
// points form the convex body. No debris participates in weapon traces.
struct FSurface
{
    TArray<FVector> Points,Normals;
    TArray<int32> Indices;

    void Face(FVector A,FVector B,FVector C,FVector Out)
    {
        const int32 I=Points.Num();
        Points.Append({A,B,C});
        const FVector N=((B-A)^(C-A)).GetSafeNormal();
        const bool Flip=(N|Out)<0;
        const FVector Front=Flip?-N:N;
        Normals.Append({Front,Front,Front});
        if(Flip) Indices.Append({I,I+1,I+2});
        else Indices.Append({I,I+2,I+1});
    }

    void Submit(UProceduralMeshComponent* C,int32 Section,UMaterialInterface* Mat)
    {
        C->CreateMeshSection(Section,Points,Indices,Normals,{},{},{},false);
        C->SetMaterial(Section,Mat);
    }
};

static UProceduralMeshComponent* NewMesh(AActor* Owner,const FVector& At)
{
    auto* C=NewObject<UProceduralMeshComponent>(Owner);
    C->SetMobility(EComponentMobility::Movable);
    C->SetWorldLocation(At);
    C->SetGenerateOverlapEvents(false);
    C->SetCanEverAffectNavigation(false);
    C->SetCastShadow(false);
    C->SetVisibleInRayTracing(false);
    C->SetReceivesDecals(false);
    C->bUseComplexAsSimpleCollision=false;
    return C;
}

struct FShell
{
    AActor* Owner;
    FVector Center,Push;
    FRandomStream Stream;
    UMaterialInterface *Glass,*Rim;

    void Plate(FVector A,FVector B,FVector C,FVector Normal)
    {
        const FVector Offset=(A+B+C)/3.;
        const double Thick=Stream.FRandRange(4.f,13.f);
        const FVector Front[]={A-Offset,B-Offset,C-Offset};
        FVector Back[3];
        TArray<FVector> Hull;
        FSurface Clear,Edge;
        for(int32 I=0;I<3;++I){
            Back[I]=Front[I]*.82-Normal*Thick;
            Hull.Add(Front[I]*.97);
            Hull.Add(Back[I]*.97);
        }
        Clear.Face(Front[0],Front[1],Front[2],Normal);
        Clear.Face(Back[0],Back[1],Back[2],-Normal);
        for(int32 I=0;I<3;++I){
            const int32 J=(I+1)%3;
            const FVector Mid=(Front[I]+Front[J])*.5;
            Clear.Face(Front[I],Back[I],Back[J],Mid);
            Clear.Face(Front[I],Back[J],Front[J],Mid);
            const FVector P=Front[I]*.935+Normal*.35,Q=Front[J]*.935+Normal*.35;
            Edge.Face(Front[I],Front[J],Q,Normal);
            Edge.Face(Front[I],Q,P,Normal);
            Edge.Face(Front[I],Back[I],FMath::Lerp(Back[I],Back[J],.092),Mid);
        }
        auto* Part=NewMesh(Owner,Center+Offset);
        Part->SetCollisionProfileName(TEXT("PhysicsActor"));
        Part->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
        Part->SetCollisionResponseToAllChannels(ECR_Ignore);
        Part->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
        Part->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
        Part->SetMaxDepenetrationVelocity(NAME_None,100.f);
        Part->bUseAsyncCooking=false;
        Clear.Submit(Part,0,Glass);
        Edge.Submit(Part,1,Rim);
        Part->AddCollisionConvexMesh(Hull);
        Part->RegisterComponent();
        Part->SetLinearDamping(.33f);
        Part->SetAngularDamping(.76f);
        Part->SetUseCCD(true);
        Part->SetSimulatePhysics(true);
        const FVector Ray=(Offset.GetSafeNormal()+Normal*.48+Stream.VRand()*.41).GetSafeNormal();
        const FVector Launch=Ray*Stream.FRandRange(340.f,995.f)+Push*Stream.FRandRange(80.f,315.f)
            +FVector(0,0,Stream.FRandRange(150.f,455.f));
        Part->SetPhysicsLinearVelocity(Launch);
        Part->SetPhysicsAngularVelocityInRadians(Stream.VRand()*Stream.FRandRange(5.f,21.f));
    }

    void Wall(FVector N,FVector U,FVector V,double Depth)
    {
        // Split into uneven cells. Neighbours use the same seam vertices.
        const int32 Rows=3;
        FVector P[4][3];
        for(int32 Y=0;Y<=Rows;++Y){
            for(int32 X=0;X<=2;++X){
                const double S=X==1?Stream.FRandRange(-.42f,.42f):X-1.;
                double T=2.*Y/Rows-1.;
                if(Y>0 && Y<Rows) T+=Stream.FRandRange(-.23f,.23f);
                P[Y][X]=N*Depth+U*S+V*T;
            }
        }
        for(int32 Y=0;Y<Rows;++Y){
            for(int32 X=0;X<2;++X){
                const FVector A=P[Y][X],B=P[Y][X+1],C=P[Y+1][X+1],D=P[Y+1][X];
                if(Stream.FRand()<.5f){
                    Plate(A,B,C,N);
                    Plate(C,D,A,N);
                }else{
                    Plate(B,C,D,N);
                    Plate(D,A,B,N);
                }
            }
        }
    }
};

// A single dynamic mesh for the short-lived spray. Only the big pieces need
// individual contacts. Shrink each splinter independently as it sublimates.
struct FSpray
{
    struct FChip { FVector Origin,Velocity,Axis; double Size,Life; };
    TArray<FChip> Chips;
    TArray<FVector> Points;
    double Start;

    void Move(double Age)
    {
        Points.Reset(Chips.Num()*3);
        for(const auto& Chip:Chips){
            const double T=FMath::Min(Age,Chip.Life);
            const FVector P=Chip.Origin+Chip.Velocity*(T/(1.+T*1.8))+FVector(0,0,-490.*T*T);
            const FVector Dir=Chip.Velocity.GetSafeNormal();
            const double Size=Chip.Size*(1.-T/Chip.Life);
            const FVector Span=FQuat(Dir,T*23.).RotateVector(Chip.Axis)*Size;
            Points.Append({P+Span,P-Span,P+Dir*(Size*3.8)});
        }
    }
};

static void Animate(UProceduralMeshComponent* Mesh,TSharedRef<FSpray> Data)
{
    UWorld* World=Mesh->GetWorld();
    const double Age=World->GetTimeSeconds()-Data->Start;
    if(Age>=.76){
        Mesh->DestroyComponent();
        return;
    }
    Data->Move(Age);
    Mesh->UpdateMeshSection(0,Data->Points,{},{},{},{});
    World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Mesh,[Mesh,Data]{
        Animate(Mesh,Data);
    }));
}

static void Flurry(FShell& Shell)
{
    auto* Cloud=NewMesh(Shell.Owner,Shell.Center);
    Cloud->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto Spray=MakeShared<FSpray>();
    FRandomStream& R=Shell.Stream;
    TArray<int32> Faces;
    for(int32 I=0;I<140;++I){
        const FVector Ray=R.VRand();
        const FVector V=(Ray*R.FRandRange(500.f,1770.f)+Shell.Push*210.+FVector(0,0,365));
        Spray->Chips.Add({Ray*56.,V,(V^R.VRand()).GetSafeNormal(),R.FRandRange(.6f,2.9f),R.FRandRange(.27f,.76f)});
        const int32 K=3*I;
        Faces.Append({K,K+1,K+2,K,K+2,K+1});
    }
    Spray->Move(0.);
    Cloud->CreateMeshSection(0,Spray->Points,Faces,{},{},{},{},false);
    Cloud->SetMaterial(0,Shell.Rim);
    Cloud->RegisterComponent();
    Spray->Start=Cloud->GetWorld()->GetTimeSeconds();
    Animate(Cloud,Spray);
}
}

void Burst(AArenaRunner& Pawn,const FVector& Center,const FVector& Direction,int32 Seed)
{
    auto* World=Pawn.GetWorld();
    if(!World || World->GetNetMode()==NM_DedicatedServer) return;
    auto* Pane=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/M_SimpleTranslucent.M_SimpleTranslucent"));
    auto* Alloy=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Foundry/M_Alloy.M_Alloy"));
    if(!Pane || !Alloy) return;

    // World-owned so respawning or teleporting a player never moves debris.
    auto* FX=World->SpawnActor<AActor>();
    if(!FX) return;
    FX->Tags.Add(TEXT("IceBurst"));
    FX->SetLifeSpan(3.4f);
    auto* Root=NewObject<USceneComponent>(FX);
    FX->SetRootComponent(Root);
    Root->SetWorldLocation(Center);
    Root->RegisterComponent();

    // Bound simultaneous rubble across both teams, including rapid rematches.
    static TArray<TWeakObjectPtr<AActor>> Active;
    Active.RemoveAll([](const TWeakObjectPtr<AActor>& A){return !A.IsValid();});
    Active.Add(FX);
    int32 Count=0;
    for(int32 I=Active.Num()-1;I>=0;--I){
        auto* Old=Active[I].Get();
        if(Old && Old->GetWorld()==World && ++Count>4) Old->Destroy();
    }

    auto* Glass=UMaterialInstanceDynamic::Create(Pane,FX);
    Glass->SetVectorParameterValue(TEXT("Color"),FLinearColor(.29f,.72f,.99f,.49f));
    Glass->SetScalarParameterValue(TEXT("Opacity"),.49f);
    auto* Rim=UMaterialInstanceDynamic::Create(Alloy,FX);
    Rim->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.55f,.91f,1.f));
    Rim->SetScalarParameterValue(TEXT("Rough"),.12f);
    Rim->SetScalarParameterValue(TEXT("Glow"),1.18f);
    Fracture::FShell Shell{FX,Center,Direction.GetSafeNormal(),FRandomStream(Seed),Glass,Rim};
    // Match the four 132 x 198 cm sides and crown of the actual ice shell.
    // The floor-facing slab crumbles in place instead of firing into the map.
    const FVector X=Pawn.GetActorForwardVector(),Y=Pawn.GetActorRightVector(),Z=Pawn.GetActorUpVector();
    for(double Sign:{-1.,1.}){
        Shell.Wall(Sign*X,Y*66.,Z*99.,66.);
        Shell.Wall(Sign*Y,X*66.,Z*99.,66.);
    }
    Shell.Wall(Z,X*66.,Y*66.,99.);
    Fracture::Flurry(Shell);
}
}
