#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../ArenaProjectileArt.h"
#include "RelayGrenades.generated.h"

class AArenaRunner;
class ARelayRunner;
namespace RelayBlast
{
    bool Reaches(const AActor& Target, FVector Origin, const AActor* Source);
    void Ignite(ARelayRunner& Target, ARelayRunner& Source, double Now, double Seconds);
    void Airblast(ARelayRunner& Shooter, FVector Start, FVector Aim);
}
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
struct FArenaHandRelease;

UENUM()
enum class ERelayGrenadeKind : uint8
{
    Frag = 0,
    Conc = 1,
    MIRV = 2,
    EMP = 3,
    Napalm = 4
};

namespace RelayBlast
{
    FLinearColor PrimeSignal(ERelayGrenadeKind Kind,float Elapsed,bool Reduced);
    bool HandOffPrime(AArenaRunner& Owner,ERelayGrenadeKind Kind,double ReleasedAt);
}

// Primeable 4-second TFC/Q3F class grenades (including handheld Conc-jumps & MIRV split!).
UCLASS()
class ARelayGrenade : public AActor
{
    GENERATED_BODY()
public:
    ARelayGrenade();
    virtual void PostNetInit() override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(Replicated) ERelayGrenadeKind Kind = ERelayGrenadeKind::Frag;
    UPROPERTY(Replicated) bool bSubmunition = false;
    // Cosmetic handoff only. FuseRemaining is still the authority clock.
    UPROPERTY(Replicated) float SignalEnd=-1.f;
    TWeakObjectPtr<ARelayRunner> Thrower;
    int32 Team = 0;
    FVector Velocity = FVector::ZeroVector;
    float FuseRemaining = 4.0f;

    static ERelayGrenadeKind KindForRole(uint8 RelayRole);
    static ARelayGrenade* Launch(UWorld* World, ARelayRunner* Source, ERelayGrenadeKind InKind, const FVector& At, const FVector& Dir, float FuseSec, bool bIsChild = false);
    static void DetonateEffect(UWorld* World, ARelayRunner* Source, int32 Team, ERelayGrenadeKind InKind, const FVector& At, bool bIsChild);

private:
    // Identity is initial-only. The first collision invalidates the timestamp on peers.
    UPROPERTY(Replicated) int32 ReleasePlayer=INDEX_NONE;
    UPROPERTY(Replicated) uint32 ReleaseLife=0;
    UPROPERTY(ReplicatedUsing=OnRep_ReleasedAt) double ReleasedAt=-1.;
    UFUNCTION() void OnRep_ReleasedAt();
    TSharedPtr<FArenaHandRelease> Release;
    void SampleRelease();
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shell;
    TWeakObjectPtr<UMaterialInstanceDynamic> Band;
    void Explode();
};

// Demoman (Warden) remote-detonated sticky Detpipe!
UCLASS()
class ARelayDetpipe : public AActor
{
    GENERATED_BODY()
public:
    ARelayDetpipe();
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(Replicated) int32 Team = 0;
    UPROPERTY(Replicated) int32 OwnerPlayerId = INDEX_NONE;
    TWeakObjectPtr<ARelayRunner> Thrower;
    FVector Velocity = FVector::ZeroVector;
    UPROPERTY(Replicated) bool bStuck = false;
    static constexpr int32 Limit = 8;
    static int32 CountFor(const ARelayRunner* Runner);
    void ApplyDamage(int32 Damage, AArenaRunner* Attacker);
    int32 Durability = 18;

    static ARelayDetpipe* Launch(UWorld* World, ARelayRunner* Source, const FVector& At, const FVector& Dir);
    static int32 DetonateAllFor(UWorld* World, ARelayRunner* Owner);
    void Detonate();

private:
    bool bSeated=false;
    UPROPERTY(Replicated) double PipeLaunchedAt=-1.;
    ArenaProjectileArt::FBarrelExit PipeExit;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shell;
};

// Demoman (Warden) timed breaching Detpack (5s / 20s / 50s fuse; enemy Scout disarms; breaches FortressGrates).
UCLASS()
class ARelayDetpack : public AActor
{
    GENERATED_BODY()
public:
    ARelayDetpack();
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    static constexpr float DisarmRadius = 120.f;
    static constexpr float BlastRadius = 380.f;
    static constexpr int32 MaxDamage = 260;

    UPROPERTY(Replicated) int32 Team = 0;
    UPROPERTY(Replicated) int32 OwnerPlayerId = INDEX_NONE;
    UPROPERTY(Replicated) float FuseRemaining = 5.f;
    UPROPERTY(Replicated) bool bArmed = false;
    TWeakObjectPtr<ARelayRunner> Planter;

    static float SanitizeFuse(float FuseSeconds);
    static ARelayDetpack* PlantDetpack(UWorld* World, ARelayRunner* Source, const FVector& At, float FuseSeconds = 5.f);
    static int32 CountFor(const ARelayRunner* Runner);
    static int32 BreachGratesInRadius(UWorld* World, const FVector& Origin, float Radius = BlastRadius);
    bool TryDisarmBy(ARelayRunner* Disarmer);
    void Detonate();

private:
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shell;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> StatusLight;
    float PulsePhase = 0.f;
};
