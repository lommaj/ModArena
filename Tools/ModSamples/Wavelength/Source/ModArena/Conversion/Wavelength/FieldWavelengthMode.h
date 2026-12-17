#pragma once

#include "CoreMinimal.h"
#include "../../ArenaMode.h"
#include "FieldWavelengthMode.generated.h"

UCLASS()
class AFieldWavelengthState : public AArenaState
{
    GENERATED_BODY()
public:
    virtual void BuildGeometry() override;
};

UCLASS()
class AFieldWavelengthRunner : public AArenaRunner
{
    GENERATED_BODY()
public:
    AFieldWavelengthRunner(const FObjectInitializer& Init) : Super(Init) {}
    virtual void Tick(float Dt) override;
private:
    bool bInBay=false;
};

UCLASS()
class AFieldWavelengthHUD : public AArenaHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class AFieldWavelengthMode : public AArenaMode
{
    GENERATED_BODY()
public:
    AFieldWavelengthMode();
    virtual void ConfigureMatch() override;
    virtual int32 PointsForFrag(AArenaRunner* Player) const override;
};
