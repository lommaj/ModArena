#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ArenaPlayerState.generated.h"

UCLASS()
class MODARENA_API AArenaPlayer : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool bLobbyReady=false;
    UPROPERTY(Replicated) bool bRoomHost=false;
    UPROPERTY(Replicated) int32 FeedAfter=0;
    int32 PreferredTeam=-1;
    UPROPERTY(Replicated) int32 RookStyle=-1;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Team=-1;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Frags=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Deaths=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};
