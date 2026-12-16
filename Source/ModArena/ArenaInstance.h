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
    static constexpr int32 ScaleRow=14;
    FString ScaleLabel() const;
    void ChangeScale(int32 Step);
    void RefreshScale();
    int32 JoinedListedPort=0;
private:
    int32 ScaleMode=0;
    float PriorScale=0;
    void ReleaseScale();
    FDelegateHandle FailureHandle;
    void NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Reason);
    bool Recover(float Dt);
};
