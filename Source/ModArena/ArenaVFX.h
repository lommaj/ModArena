#pragma once
#include "CoreMinimal.h"
#include "ArenaTimbre.h"

class AArenaState;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

// Bounded per-match pool of surface impacts, blast particles, lights and
// ability effects. Weapon-mounted flashes stay on the moving mesh.
// Never allocates per shot once warmed, never collides, and never runs on
// dedicated servers.
struct MODARENA_API FArenaNiagaraPool
{
    enum class EKind : uint8 { Impact, Blast, Muzzle, Tracer, Count };

    static constexpr int32 Limit = 32;
    static constexpr int32 LightLimit = 8;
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
        bool bSurfaceAligned = false;
    };

    static constexpr int32 BurstLimit = 16;
    struct FAmmoBurst
    {
        static constexpr int32 MaxLayers = 6;
        TWeakObjectPtr<UStaticMeshComponent> Faces[MaxLayers];
        TWeakObjectPtr<UMaterialInstanceDynamic> Materials[MaxLayers];
        // The alternate core keeps its own material alive when the slot changes ammo.
        TWeakObjectPtr<UStaticMeshComponent> SpareCore;
        TWeakObjectPtr<UMaterialInstanceDynamic> SpareMaterial;
        FVector Center, Normal;
        ArenaTimbre::EBlast Kind = ArenaTimbre::EBlast::Standard;
        float Age = 0, Duration = 0, Seed = 0;
        int32 Layers = 0;
        bool bReduced = false;
        bool bIonMaterial = false;
        void Draw();
    };
    struct FScorch
    {
        TWeakObjectPtr<class UDecalComponent> Decal;
        TWeakObjectPtr<UMaterialInstanceDynamic> Mat;
        float Remaining = 0;
    };
    TArray<FAmmoBurst> Bursts;
    TArray<FScorch> Scorches;

    struct FSmokePuff
    {
        TWeakObjectPtr<UStaticMeshComponent> Puff;
        TWeakObjectPtr<class UMaterialInstanceDynamic> Mat;
        FVector Origin = FVector::ZeroVector;
        FVector Drift = FVector::ZeroVector;
        float Spin = 0.f;
        float Age = 1.f;
        float Duration = 0.f;
        float StartScale = 0.04f;
        float EndScale = 0.005f;
        float Opacity = .52f;
    };

    struct FEntry
    {
        TWeakObjectPtr<UNiagaraComponent> Comp;
        EKind Kind = EKind::Impact;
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

    TArray<FEntry> Entries;
    struct FSupplyLink
    {
        TWeakObjectPtr<UStaticMeshComponent> Shape;
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        FVector Start = FVector::ZeroVector;
        float Remaining = 0.f;
        float Width = 0.f;
    };
    TArray<FSupplyLink> SupplyLinks;
    TArray<FBlastLight> Lights;
    TArray<FShockwave> Shockwaves;
    TArray<FSmokePuff> Smokes;
    int32 Cursor = 0;
    int32 LightCursor = 0;
    int32 ShockCursor = 0;
    int32 SmokeCursor = 0;
    int32 Active = 0;

    bool EnsureAssets();
    bool HasAssets() const;
    bool HasAsset(EKind Kind) const;
    bool HasAllAssets() const;

    static FArenaNiagaraPool* SharedForState(AArenaState* State);
    static void UpdateSharedForState(AArenaState* State, float Dt, bool Stop);

    void SpawnImpact(AArenaState* State, const FVector& At, const FVector& Normal, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnMuzzle(AArenaState* State, const FVector& At, const FRotator& Rot, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnTracer(AArenaState* State, const FVector& From, const FVector& To, const FLinearColor& Tint, float Scale, bool Reduced);
    void SpawnAbilityPulse(AArenaState* State, const FVector& At, const FVector& TargetOrDir, const FLinearColor& Tint, float Scale, FName KindTag, bool Reduced);
    void StampScorch(AArenaState* State, FVector At, FVector Normal, float Radius=62.f);
    void SpawnAmmoBurst(AArenaState* State, FVector At, FVector Normal, ArenaTimbre::EBlast Kind, bool Reduced);
    void SpawnBlast(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale, bool Reduced,
                    float SoundScale=1.f, ArenaTimbre::EBlast SoundKind=ArenaTimbre::EBlast::Standard);
    void SpawnShockwave(AArenaState* State, const FVector& At, const FLinearColor& Tint, float MaxRadiusCm, float Duration, bool bDoubleRing, bool Reduced, FVector SurfaceNormal = FVector::ZeroVector);
    void SpawnBlastDust(AArenaState* State,FVector At,FVector Normal,bool Rocket);
    void SpawnSmokePuff(AArenaState* State, const FVector& At, const FVector& DriftDir, const FLinearColor& Tint, float Scale, bool Reduced, bool BlastDust=false);
    void Update(float Dt, bool Stop);

private:
    TWeakObjectPtr<UNiagaraSystem> Systems[int32(EKind::Count)];
    bool bLoaded = false;

    void Emit(AArenaState* State, EKind Kind, const FVector& At, const FRotator& Rot,
              const FLinearColor& Tint, float Scale, float Duration,
              const FVector* EndPoint = nullptr, float LengthCm = 0.f);
    void UpdateBursts(float Dt, bool Stop);
    void EmitBlastLight(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale, bool bIon = false);
};
