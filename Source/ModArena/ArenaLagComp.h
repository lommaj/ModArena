#pragma once
#include "CoreMinimal.h"

class AArenaRunner;
class ACharacter;
struct FHitResult;

// Server-only hitscan lag compensation (bounded 250 ms history ring buffer)
// and skeletal PhysicsAsset bone refinement for human runner hitboxes.
struct MODARENA_API FArenaLagComp
{
    static constexpr double MaxRewindSeconds = 0.25;
    static constexpr int32 HistoryCapacity = 32;

    struct FSample
    {
        double Time = 0.0;
        FVector Location = FVector::ZeroVector;
        FRotator Rotation = FRotator::ZeroRotator;
        uint16 Life = 0;
    };

    struct FTrack
    {
        FSample Samples[HistoryCapacity];
        int32 Count = 0;
        int32 Head = 0;

        void Reset() { Count = 0; Head = 0; }
        void Push(double Time, const FVector& Location, const FRotator& Rotation, uint16 Life);
        bool Sample(double TargetTime, uint16 RequiredLife, FVector& OutLocation, FRotator& OutRotation) const;
    };

    void Record(double ServerTime, const TArray<TObjectPtr<AArenaRunner>>& Players);
    void Clear(const AArenaRunner* Runner);
    void Reset() { Tracks.Reset(); }

    static double RewindSeconds(const AArenaRunner* Shooter);
    static void RefineRunnerHit(const FVector& Start, const FVector& End, const ACharacter* Source, FHitResult& Hit);
    static bool IsHeadHit(const FHitResult& Hit);

    struct FScope
    {
        FScope(FArenaLagComp* Comp, double ServerTime, const AArenaRunner* Shooter,
               const TArray<TObjectPtr<AArenaRunner>>& Players, double ExplicitRewind = -1.0);
        ~FScope();
        FScope(const FScope&) = delete;
        FScope& operator=(const FScope&) = delete;
        bool Active() const { return !Saved.IsEmpty(); }
    private:
        struct FBackup
        {
            TWeakObjectPtr<AArenaRunner> Runner;
            FVector Location = FVector::ZeroVector;
            FRotator Rotation = FRotator::ZeroRotator;
        };
        TArray<FBackup> Saved;
    };

private:
    TMap<TWeakObjectPtr<const AArenaRunner>, FTrack> Tracks;
};
