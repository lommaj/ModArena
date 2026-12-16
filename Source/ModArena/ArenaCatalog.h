#pragma once
#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "ArenaCatalog.generated.h"

class AArenaState;

namespace ArenaCatalog
{
constexpr int32 Size=9;
struct FRow
{
    const TCHAR* Label;
    const TCHAR* Action;
    uint8 MaxCharge;
    uint16 DelayMS;
    FLinearColor Tint;
};
extern const FRow Base[Size];
FString Digest();
FString Profile(const AArenaState* S);
void CheckPeer(const FString& Options,FString& Error);
}

UCLASS()
class UArenaLocalPlayer : public ULocalPlayer
{
    GENERATED_BODY()
public:
    virtual FString GetGameLoginOptions() const override;
};
