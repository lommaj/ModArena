#pragma once
#include "CoreMinimal.h"

class AArenaState;
class UNiagaraComponent;
class UNiagaraSystem;

// Bounded per-match pool of Niagara weapon VFX components (muzzle flash,
// tracer streak, surface-typed impact sparks, and explosive shockwave bursts).
// Never allocates per shot once warmed, never collides, and never runs on
// dedicated servers.
struct MODARENA_API FArenaNiagaraPool
{
    enum class EKind : uint8 { Muzzle = 0, Impact = 1, Blast = 2, Tracer = 3, Count = 4 };

    static constexpr int32 Limit = 32;

    struct FEntry
    {
        TWeakObjectPtr<UNiagaraComponent> Comp;
        EKind Kind = EKind::Muzzle;
        float Age = 1.f;
        float Duration = 0.f;
    };

    TArray<FEntry> Entries;
    int32 Cursor = 0;
    int32 Active = 0;

    bool EnsureAssets();
    bool HasAssets() const;

    void SpawnMuzzle(AArenaState* State, const FVector& At, const FVector& Forward, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnImpact(AArenaState* State, const FVector& At, const FVector& Normal, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnBlast(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnTracer(AArenaState* State, const FVector& Start, const FVector& End, const FLinearColor& Tint, float Scale, bool Reduced);
    void Update(float Dt, bool Stop);

private:
    TWeakObjectPtr<UNiagaraSystem> Systems[int32(EKind::Count)];
    bool bLoaded = false;

    void Emit(AArenaState* State, EKind Kind, const FVector& At, const FRotator& Rot,
              const FLinearColor& Tint, float Scale, float Duration);
};
