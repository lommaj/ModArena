#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StreetMarket.generated.h"

struct FStreetGoods;

// Local presentation driven by confirmed shot segments. No network actors,
// physics bodies or additional blocking channels are created for the goods.
UCLASS()
class UStreetMarket : public UActorComponent
{
    GENERATED_BODY()
public:
    UStreetMarket();
    void Populate();
    bool Strike(FVector Start,FVector Stop);
    void Simulate(float Seconds);
    virtual void TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick) override;
private:
    TSharedPtr<FStreetGoods> Goods;
    friend class FStreetMarketProof;
};

