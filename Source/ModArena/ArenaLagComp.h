#pragma once
#include "CoreMinimal.h"

class AArenaRunner;
class UWorld;
struct FCollisionQueryParams;
class ACharacter;
struct FHitResult;

// Server-only hitscan lag compensation (bounded 250 ms history ring buffer)
// and skeletal PhysicsAsset bone refinement for human runner hitboxes.
struct MODARENA_API FArenaLagComp
{
    static constexpr double MaxRewindSeconds = 0.25;
    static constexpr int32 HistoryCapacity = 64;

    // Indexed by PhysicsAsset body, not by all the render skeleton's joints.
    struct FBodyPose
    {
        TArray<FTransform> Bodies;
        bool Reacting = false;
        void Capture(const AArenaRunner& Runner);
    };

    struct FSample
    {
        double Time = 0.0;
        FVector Location = FVector::ZeroVector;
        FRotator Rotation = FRotator::ZeroRotator;
        uint16 Life = 0;
        FBodyPose Pose;
    };

    struct FTrack
    {
        FSample Samples[HistoryCapacity];
        int32 Count = 0;
        int32 Head = 0;

        void Reset() { Count = 0; Head = 0; }
        void Push(double Time, const FVector& Location, const FRotator& Rotation, uint16 Life,
                  const AArenaRunner* Runner = nullptr);
        bool Sample(double TargetTime, uint16 RequiredLife, FVector& OutLocation, FRotator& OutRotation,
                    FBodyPose* OutPose = nullptr) const;
    };

    void Record(double ServerTime, const TArray<TObjectPtr<AArenaRunner>>& Players);
    void Clear(const AArenaRunner* Runner);
    void Reset() { Tracks.Reset(); }

    static double RewindSeconds(const AArenaRunner* Shooter);
    static bool Trace(UWorld* World, const TArray<TObjectPtr<AArenaRunner>>& Players, const FArenaLagComp* History,
                      const FVector& Start, const FVector& End, const ACharacter* Source, FHitResult& Hit,
                      const FCollisionQueryParams& Query, bool bRefineStanding = true);
    static void RefineRunnerHit(const FVector& Start, const FVector& End, const ACharacter* Source, FHitResult& Hit);
    static bool RefineFatalHit(const AArenaRunner& Victim, const FHitResult& Hit, FHitResult& Out);
    static bool IsHeadHit(const FHitResult& Hit);

    struct FScope
    {
        FScope(FArenaLagComp* Comp, double ServerTime, const AArenaRunner* Shooter,
               const TArray<TObjectPtr<AArenaRunner>>& Players, double ExplicitRewind = -1.0);
        ~FScope();
        FScope(const FScope&) = delete;
        FScope& operator=(const FScope&) = delete;
        bool Active() const { return !Saved.IsEmpty() || !Poses.IsEmpty(); }
    private:
        friend struct FArenaLagComp;
        FArenaLagComp* Owner = nullptr;
        const FScope* Previous = nullptr;
        TMap<const AArenaRunner*, FBodyPose> Poses;
        struct FBackup
        {
            TWeakObjectPtr<AArenaRunner> Runner;
            FVector Location = FVector::ZeroVector;
            FRotator Rotation = FRotator::ZeroRotator;
        };
        TArray<FBackup> Saved;
    };

private:
    const FScope* Current = nullptr;
    TMap<TWeakObjectPtr<const AArenaRunner>, FTrack> Tracks;
};
