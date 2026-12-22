#pragma once

#include "CoreMinimal.h"

class AArenaRunner;
class AArenaState;
class USceneComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
namespace ArenaCatalog { enum class EForm : uint8; }

// Owner-local spent cases. Live trajectories are in world space, independent
// of subsequent camera motion. The gun's receiver supplies only the launch.
struct FArenaCasings
{
    static constexpr int32 Limit=24;
    void Update(AArenaRunner* Hero,const AArenaState* State,USceneComponent* Collector,
                ArenaCatalog::EForm Form,float Dt,bool Fired);
    void Clear();

private:
    struct FCase
    {
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        FVector Position=FVector::ZeroVector,Velocity=FVector::ZeroVector,Spin=FVector::ZeroVector;
        FQuat Rotation=FQuat::Identity;
        double Age=0;
        int32 Bounces=0;
        uint8 Shape=255;
        bool Active=false;
    };

    TArray<FCase> Cases;
    TWeakObjectPtr<UMaterialInstanceDynamic> Finish[4];
    FRandomStream Variance{481516};
    int32 Cursor=0;
    double Delay=0;
    ArenaCatalog::EForm Pending{};
    void Eject(AArenaRunner* Hero,const AArenaState* State,USceneComponent* Collector,ArenaCatalog::EForm Form);
#if WITH_DEV_AUTOMATION_TESTS
    friend class FArenaCasingsTest;
#endif
};
