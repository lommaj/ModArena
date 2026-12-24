#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RelayBuildables.generated.h"

class ARelayRunner;
class AArenaState;
class UBoxComponent;
class UProceduralMeshComponent;

UENUM()
enum class ERelayBuildKind : uint8
{
    Sentry = 0,
    Dispenser = 1,
    TeleEntrance = 2,
    TeleExit = 3
};

UCLASS()
class ARelayBuildable : public AActor
{
    GENERATED_BODY()
public:
    ARelayBuildable();
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(Replicated) ERelayBuildKind Kind = ERelayBuildKind::Sentry;
    UPROPERTY(Replicated) int32 Team = 0;
    UPROPERTY(Replicated) int32 OwnerPlayerId = INDEX_NONE;
    UPROPERTY(Replicated) uint8 Level = 1;
    UPROPERTY(Replicated) int32 Health = 150;
    UPROPERTY(Replicated) int32 MaxHealth = 150;
    UPROPERTY(Replicated) int32 UpgradeProgress = 0; // 0..200 per level
    UPROPERTY(Replicated) float TurretYaw = 0.f;

    TWeakObjectPtr<ARelayRunner> Builder;
    float ActionCooldown = 0.f;
    float RocketCooldown = 0.f;
    float TeleCooldown = 0.f;

    static int32 MetalCost(ERelayBuildKind InKind);
    static ARelayBuildable* Deploy(UWorld* World, ARelayRunner* Engineer, ERelayBuildKind InKind, const FVector& At, float Yaw);
    bool ApplyWrench(ARelayRunner* Engineer);
    void ApplyDamage(int32 Amount, ACharacter* InstigatorChar);

private:
    UPROPERTY() TObjectPtr<UBoxComponent> HitBox;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Visual;
    uint8 BuiltVisualLevel = 0;
    void RebuildVisual(AArenaState* State);
    void TickSentry(float Dt, AArenaState* State);
    void TickDispenser(float Dt, AArenaState* State);
    void TickTeleporter(float Dt, AArenaState* State);
};
