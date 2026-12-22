#pragma once

#include "CoreMinimal.h"

class AArenaState;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

// Local cosmetic trails. Endpoints are the resolved shot, never a fresh trace.
struct FArenaBeamTrails
{
    struct FTrail
    {
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TWeakObjectPtr<UMaterialInstanceDynamic> Paint[3];
        double Length=0, Phase=0;
        FVector Normal=FVector::ZeroVector;
        float Age=0, Life=0;
        bool Rail=false, Shown=false;
    };

    static constexpr int32 Limit=32;
    TArray<FTrail> Trails;
    int32 Cursor=0;

    void Fire(AArenaState* State, FVector From, FVector End, FVector Normal, bool Rail);
    void Update(float Dt, bool Stop);
};
