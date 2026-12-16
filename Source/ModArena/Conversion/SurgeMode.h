#pragma once

#include "CoreMinimal.h"
#include "../ArenaMode.h"
#include "SurgeMode.generated.h"

// Optional source conversion. No default game class references these types.
UCLASS()
class ASurgeState : public AArenaState
{
    GENERATED_BODY()
public:
    virtual void BuildGeometry() override;
};

UCLASS()
class ASurgeRunner : public AArenaRunner
{
    GENERATED_BODY()
public:
    ASurgeRunner(const FObjectInitializer& Init);

};

UCLASS()
class ASurgeHUD : public AArenaHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class ASurgeMode : public AArenaMode
{
    GENERATED_BODY()
public:
    ASurgeMode();
    virtual int32 DefaultSwitches() const override { return FArenaRules::DoubleJump; }
    virtual int32 PointsForFrag(AArenaRunner* Player) const override;
    virtual void Tick(float Dt) override;
private:
    float TestClock=0.f;
    int32 TestStep=0;
};
