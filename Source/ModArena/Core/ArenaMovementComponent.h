#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/ArenaRules.h"
#include "ArenaMovementComponent.generated.h"

UCLASS()
class MODARENA_API UArenaMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual void CalcVelocity(float Dt,float Friction,bool bFluid,float Brake) override;
    bool OnLadder() const;
    static FVector Accelerate(FVector V,FVector Wish,bool Ground,float Dt,const FArenaRules& Rules,FVector* Mean=nullptr,float Pace=1.f,bool Knocked=false);
private:
    virtual void MaintainHorizontalGroundVelocity() override;
    virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
    virtual void PhysSwimming(float Dt,int32 Iterations) override;
    virtual void PhysCustom(float Dt,int32 Iterations) override;
    void CatchLadder(const class AArenaState& State);
    FVector PlannedMean=FVector::ZeroVector, PlannedEnd=FVector::ZeroVector;
    bool bGroundStep=false;
};
