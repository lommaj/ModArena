#pragma once
#include "CoreMinimal.h"

class AArenaState;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

// Bounded per-match pool of Niagara weapon VFX components (muzzle flash,
// tracer streak, surface-typed impact sparks, explosive shockwave bursts,
// transient blast flash lights, and charred surface scorch marks).
// Never allocates per shot once warmed, never collides, and never runs on
// dedicated servers.
struct MODARENA_API FArenaNiagaraPool
{
    enum class EKind : uint8 { Muzzle = 0, Impact = 1, Blast = 2, Tracer = 3, Count = 4 };

    static constexpr int32 Limit = 32;
    static constexpr int32 LightLimit = 8;
    static constexpr int32 ScorchLimit = 28;
    static constexpr int32 ShockwaveLimit = 16;
    static constexpr int32 SmokeLimit = 40;

    struct FShockwave
    {
        TWeakObjectPtr<UProceduralMeshComponent> RingA;
        TWeakObjectPtr<UProceduralMeshComponent> RingB;
        TWeakObjectPtr<UProceduralMeshComponent> RingC;
        TWeakObjectPtr<class UMaterialInstanceDynamic> CoreMat;
        TWeakObjectPtr<class UMaterialInstanceDynamic> RingMat;
        FVector Center = FVector::ZeroVector;
        float Age = 1.f;
        float Duration = 0.f;
        float MaxRadius = 180.f;
        float PeakGlow = 8.f;
        bool bDoubleRing = false;
    };

    struct FSmokePuff
    {
        TWeakObjectPtr<UStaticMeshComponent> Puff;
        TWeakObjectPtr<class UMaterialInstanceDynamic> Mat;
        FVector Origin = FVector::ZeroVector;
        FVector Drift = FVector::ZeroVector;
        FRotator AlignRot = FRotator::ZeroRotator;
        float Age = 1.f;
        float Duration = 0.f;
        float StartScale = 0.04f;
        float EndScale = 0.005f;
        float PeakGlow = 3.5f;
    };

    struct FEntry
    {
        TWeakObjectPtr<UNiagaraComponent> Comp;
        EKind Kind = EKind::Muzzle;
        float Age = 1.f;
        float Duration = 0.f;
    };

    struct FBlastLight
    {
        TWeakObjectPtr<UPointLightComponent> Light;
        float Age = 1.f;
        float Duration = 0.f;
        float PeakIntensity = 0.f;
    };

    struct FScorch
    {
        TWeakObjectPtr<UStaticMeshComponent> Disc;
        float Age = 1.f;
        float Duration = 0.f;
    };

    TArray<FEntry> Entries;
    TArray<FBlastLight> Lights;
    TArray<FScorch> Scorches;
    TArray<FShockwave> Shockwaves;
    TArray<FSmokePuff> Smokes;
    int32 Cursor = 0;
    int32 LightCursor = 0;
    int32 ScorchCursor = 0;
    int32 ShockCursor = 0;
    int32 SmokeCursor = 0;
    int32 Active = 0;

    bool EnsureAssets();
    bool HasAssets() const;

    void SpawnMuzzle(AArenaState* State, const FVector& At, const FVector& Forward, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnImpact(AArenaState* State, const FVector& At, const FVector& Normal, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnBlast(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale, bool Reduced, const FVector& SurfaceNormal = FVector::ZeroVector);
    void SpawnShockwave(AArenaState* State, const FVector& At, const FLinearColor& Tint, float MaxRadiusCm, float Duration, bool bDoubleRing, bool Reduced);
    void SpawnSmokePuff(AArenaState* State, const FVector& At, const FVector& DriftDir, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnTracer(AArenaState* State, const FVector& Start, const FVector& End, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnTrail(AArenaState* State, const FVector& At, const FVector& BackwardDir, const FLinearColor& Tint, float Scale, bool Reduced);
    void Update(float Dt, bool Stop);

private:
    TWeakObjectPtr<UNiagaraSystem> Systems[int32(EKind::Count)];
    bool bLoaded = false;

    void Emit(AArenaState* State, EKind Kind, const FVector& At, const FRotator& Rot,
              const FLinearColor& Tint, float Scale, float Duration);
    void EmitBlastLight(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale);
    void EmitScorch(AArenaState* State, const FVector& At, const FVector& Normal, float Scale);
};
