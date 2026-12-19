#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

void AArenaState::LoadEnvironment()
{
    for(const TCHAR* S:{TEXT("concrete"),TEXT("rust"),TEXT("rock"),TEXT("gravel"),TEXT("concrete"),TEXT("corrugated"),TEXT("soil")}){
        FString Ref=FString::Printf(TEXT("/Game/Environment/Common/MI_%s"),S);
        Surfaces.Add(ConstructorHelpers::FObjectFinder<UMaterialInterface>(*Ref).Object);
    }
    for(int32 I=0;I<3;I++){
        FString Ref=FString::Printf(TEXT("/Game/Environment/Common/SM_Crag%d"),I);
        Crags.Add(ConstructorHelpers::FObjectFinder<UStaticMesh>(*Ref).Object);
    }
}

UStaticMeshComponent* AArenaState::Surface(FVector At,FVector Size,FLinearColor Tint,int32 Kind,bool Solid)
{
    if(!Surfaces.IsValidIndex(Kind) || !Surfaces[Kind]){
        UE_LOG(LogTemp,Warning,TEXT("MAPFALLBACK surface=%d at %s"),Kind,*At.ToString());
        return Panel(At,Size,Tint,0,Solid);
    }
    // Only the collision layout participates in the movement base namespace.
    // Lights, client-only dressing and dynamic effects can differ across peers.
    const FName Name=Solid?FName(*FString::Printf(TEXT("Surface_%d"),SolidSurfaceID++)):NAME_None;
    auto* Mesh=NewObject<UStaticMeshComponent>(this,Name);
    // Keep returned surfaces Movable so sloped ramps (Sunlock, Cableworks, Saltworks) accept SetWorldRotation().
    Mesh->SetMobility(EComponentMobility::Movable);
    if(Solid) Mesh->SetNetAddressable();
    Mesh->SetStaticMesh(Block);
    Mesh->SetWorldLocation(At);
    Mesh->SetWorldScale3D(Size/100.);
    Mesh->SetCollisionProfileName(Solid?TEXT("BlockAllDynamic"):TEXT("NoCollision"));
    auto* Material=bBuildingMap?
        SharedMaterial(Surfaces[Kind],Tint,-1.f,-1.f,Kind==4?1.f:-1.f):
        UMaterialInstanceDynamic::Create(Surfaces[Kind],this);
    if(!bBuildingMap){
        Material->SetVectorParameterValue(TEXT("Tint"),Tint);
        if(Kind==4) Material->SetScalarParameterValue(TEXT("Wetness"),1);
    }
    Mesh->SetMaterial(0,Material);
    Mesh->RegisterComponent();
    return Mesh;
}

UStaticMeshComponent* AArenaState::Boulder(FVector At,FVector Size,FRotator Rotation,FLinearColor Tint)
{
    auto* Rock=Crags.IsEmpty()?nullptr:Crags[RockID++%Crags.Num()].Get();
    if(bBuildingMap && Rock){
        BatchStatic(At,Size,Tint,0.f,Rotation,Rock,2);
        return nullptr;
    }
    auto* Mesh=Surface(At,Size,Tint,2,false);
    if(Rock) Mesh->SetStaticMesh(Rock);
    else UE_LOG(LogTemp,Warning,TEXT("MAPFALLBACK crag at %s"),*At.ToString());
    Mesh->SetWorldRotation(Rotation);
    return Mesh;
}


// A green supply case with lit crosses on all four sides, rotating around its center.
// Only the root owns the pickup position and respawn timer.
void AArenaState::BuildHealthItem()
{
    TGuardValue<bool> DynamicItem(bBuildingMap,false);
    const FVector Center(0,0,65);
    const FLinearColor Casing(.012f,.10f,.073f), Rubber(.016f,.022f,.023f), Light(.02f,1,.44f);
    HealthItem=Panel(Center,FVector(47,47,49),Casing,0,false);
    auto Trim=[&](FVector Offset,FVector Size,FLinearColor Color,float Glow=0){
        auto* Child=Panel(Center+Offset,Size,Color,Glow,false);
        Child->AttachToComponent(HealthItem,FAttachmentTransformRules::KeepWorldTransform);
    };
    for(double S:{-1.,1.}){
        Trim({0,0,23*S},{51,51,6},Rubber);
        Trim({0,0,19*S},{49,49,1.8},Light,3);
        for(double D:{-1.,1.}){
            Trim({22*S,22*D,0},{6,6,49},Rubber);
            Trim({24*S,0,0},{2.4,D>0?29.:9.,D>0?9.:29.},Light,4);
            Trim({0,24*S,0},{D>0?29.:9.,2.4,D>0?9.:29.},Light,4);
        }
        Trim({0,10*S,29},{5,4,9},Rubber);
    }
    Trim({0,0,33},{5,24,4},Rubber);
}
