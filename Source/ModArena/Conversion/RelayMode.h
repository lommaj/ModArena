#pragma once
#include "CoreMinimal.h"
#include "../ArenaMode.h"
#include "RelayMode.generated.h"

UCLASS()
class ARelayRunner : public AArenaRunner
{
    GENERATED_BODY()
public:
    ARelayRunner(const FObjectInitializer& Init):Super(Init){}
    UPROPERTY(Replicated) bool bWarden=false;
    UFUNCTION(Server,Reliable) void SelectRole(bool Warden);
    UFUNCTION(Server,Reliable) void ServerSupport();
    UFUNCTION(Client,Reliable) void RoleDenied();
    UPROPERTY(Replicated) float HasteUntil=0;
    UPROPERTY(Replicated) float BarrierUntil=0;
    UPROPERTY(Replicated) float ReadyAt=0;
    UPROPERTY(Replicated) uint8 Barrier=0;
    float DeniedUntil=0;
#if WITH_EDITOR
    int32 ReviewState=INDEX_NONE;
#endif
    bool SupportReady() const;
    float SupportFraction(float Now) const;
    virtual float MovementScale() const override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class ARelayHUD : public AArenaHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class ARelayMode : public AArenaMode
{
    GENERATED_BODY()
public:
    ARelayMode();
    virtual void AdvanceMode(float Dt) override;
    virtual bool CheckTeamRules(AArenaRunner* A,AArenaRunner* B) override;
    virtual void ResetModeEffects(AArenaRunner* Player,bool Spawning) override;
    virtual int32 FilterDamage(AArenaRunner* Player,int32 Damage) override;
    virtual void AlternateContact(AArenaRunner* Player,AArenaRunner* Target) override;
    virtual int32 PlayerContact(AArenaRunner* Player,bool Heavy) const override;
    void Support(ARelayRunner* Source);
    float Recovery=0;
};
