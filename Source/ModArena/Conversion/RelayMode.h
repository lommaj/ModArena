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
    virtual float MovementScale() const override {return bWarden?.9f:1.1f;}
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
    float Recovery=0;
};
