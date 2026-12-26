#pragma once

#include "CoreMinimal.h"

class AArenaState;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

// Local cosmetic trails. Endpoints are the resolved shot, never a fresh trace.
struct FArenaBeamTrails
{
    enum class EStyle : uint8 { Arc, Prism, Lance, Glacier, Surge };
    struct FTrail
    {
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TWeakObjectPtr<UMaterialInstanceDynamic> Paint[3];
        double Length=0, Phase=0;
        FVector Normal=FVector::ZeroVector;
        float Age=0, Life=0;
        EStyle Style=EStyle::Arc;
        bool Shown=false;
        // Optional local muzzle sample, consumed exactly once before drawing.
        TFunction<FVector()> FirstOrigin;
        bool IsRail() const {return Style!=EStyle::Arc && Style!=EStyle::Surge;}
    };

    static constexpr int32 Limit=32;
    TArray<FTrail> Trails;
    int32 Cursor=0;

    void Fire(AArenaState* State, FVector From, FVector End, FVector Normal, EStyle Style,
              TFunction<FVector()> FirstOrigin={});
    void Update(float Dt, bool Stop);
};
