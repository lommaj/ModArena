#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RelayBuildables.generated.h"

class ARelayRunner;
class AArenaState;
class UBoxComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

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

    UPROPERTY(Replicated) float TurretPitch = 0.f;
    UPROPERTY(Replicated) int32 Ammo = 100;
    UPROPERTY(Replicated) int32 Rockets = 0;
    UPROPERTY(Replicated) double ReadyAt = 0.;
    UPROPERTY(Replicated) uint16 FiringSerial = 0;
    static constexpr int32 Clip=100, Rack=12;
    static constexpr float AssemblyTime=1.6f;
    bool Online(const AArenaState& State) const;
    bool NeedsAmmo() const { return Ammo<Clip || (Level==3 && Rockets<Rack); }
    static bool Placement(UWorld* World, ARelayRunner* Engineer, ERelayBuildKind Type,
        FVector At, float Yaw, FVector& Floor, FString& Reason);
    void Present(AArenaState& State,float Dt);
    TWeakObjectPtr<ARelayRunner> Builder;
    float ActionCooldown = 0.f;
    float RocketCooldown = 0.f;
    float TeleCooldown = 0.f;
    UPROPERTY(Replicated) TObjectPtr<ARelayBuildable> Partner;
    UPROPERTY(Replicated) double PadReadyAt=0.;
    bool Linked(const AArenaState& State) const;
    bool PadAvailable(const AArenaState& State) const;

    static int32 MetalCost(ERelayBuildKind InKind);
    static ARelayBuildable* Deploy(UWorld* World, ARelayRunner* Engineer, ERelayBuildKind InKind, const FVector& At, float Yaw);
    bool ApplyWrench(ARelayRunner* Engineer);
    void ApplyDamage(int32 Amount, ACharacter* InstigatorChar);

private:
    UPROPERTY() TObjectPtr<UBoxComponent> HitBox;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Lamps;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Coat;
    uint16 SeenShot=0;
    float Spin=0, SpinSpeed=0, Kick=0;
    int32 VisualTeam=INDEX_NONE;
    ERelayBuildKind VisualKind=ERelayBuildKind::Sentry;
    float TurnYaw=0,TurnPitch=0;
    UFUNCTION(NetMulticast,Unreliable) void Breakdown();
    UFUNCTION(NetMulticast,Unreliable) void ShowSupply(const TArray<FVector_NetQuantize10>& Recipients);
    UFUNCTION(NetMulticast,Unreliable) void ShowTransit();
    uint8 BuiltVisualLevel = 0;
    void RebuildVisual(AArenaState* State);
    void TickSentry(float Dt, AArenaState* State);
    void TickDispenser(float Dt, AArenaState* State);
    void TickTeleporter(float Dt, AArenaState* State);
};
