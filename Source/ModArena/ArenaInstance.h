#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "ArenaInstance.generated.h"

UCLASS()
class MODARENA_API UArenaInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;
    FString Error;
    bool ReturnMenu=false;
    bool HardPractice=false;
    int32 JoinedListedPort=0;
private:
    FDelegateHandle FailureHandle;
    void NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Reason);
    bool Recover(float Dt);
};
