#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

void AArenaMode::LoadEnvironment()
{
    for(const TCHAR* S:{TEXT("concrete"),TEXT("rust"),TEXT("rock"),TEXT("gravel"),TEXT("concrete"),TEXT("corrugated")}){
        FString Ref=FString::Printf(TEXT("/Game/Environment/Common/MI_%s"),S);
        Surfaces.Add(ConstructorHelpers::FObjectFinder<UMaterialInterface>(*Ref).Object);
    }
    for(int32 I=0;I<3;I++){
        FString Ref=FString::Printf(TEXT("/Game/Environment/Common/SM_Crag%d"),I);
        Crags.Add(ConstructorHelpers::FObjectFinder<UStaticMesh>(*Ref).Object);
    }
}

UStaticMeshComponent* AArenaMode::Surface(FVector At,FVector Size,FLinearColor Tint,int32 Kind,bool Solid)
{
    if(!Surfaces.IsValidIndex(Kind) || !Surfaces[Kind]) return Panel(At,Size,Tint,0,Solid);
    auto* Mesh=NewObject<UStaticMeshComponent>(this);
    Mesh->SetStaticMesh(Block);
    Mesh->SetWorldLocation(At);
    Mesh->SetWorldScale3D(Size/100.);
    Mesh->SetCollisionProfileName(Solid?TEXT("BlockAllDynamic"):TEXT("NoCollision"));
    auto* Material=UMaterialInstanceDynamic::Create(Surfaces[Kind],this);
    Material->SetVectorParameterValue(TEXT("Tint"),Tint);
    if(Kind==4) Material->SetScalarParameterValue(TEXT("Wetness"),1);
    Mesh->SetMaterial(0,Material);
    Mesh->RegisterComponent();
    return Mesh;
}

UStaticMeshComponent* AArenaMode::Boulder(FVector At,FVector Size,FRotator Rotation,FLinearColor Tint)
{
    auto* Mesh=Surface(At,Size,Tint,2,false);
    if(auto* Rock=Crags[RockID++%Crags.Num()].Get()) Mesh->SetStaticMesh(Rock);
    Mesh->SetWorldRotation(Rotation);
    return Mesh;
}
