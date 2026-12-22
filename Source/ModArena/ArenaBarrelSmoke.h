#pragma once
#include "CoreMinimal.h"
#include "ArenaCatalog.h"

class AArenaRunner;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

struct FArenaBarrelSmoke
{
    void Update(AArenaRunner* Hero,UStaticMeshComponent* Gun,ArenaCatalog::EForm Form,float Dt,bool Fired);
    void Clear();
private:
    struct FWisp
    {
        TWeakObjectPtr<UStaticMeshComponent> Plane;
        TWeakObjectPtr<UMaterialInstanceDynamic> Mat;
        FVector Start,Drift;
        float Time=1.f,Seed=0.f,Alpha=0.f;
    };
    FWisp Wisps[6];
    int32 Next=0;
    ArenaCatalog::EForm Source=ArenaCatalog::EForm::Count;
    float Heat=0.f,Quiet=1.f,Interval=0.f;
    void Release(AArenaRunner* Hero,const FTransform& Gun);
};
