#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArenaHUD.generated.h"

class AArenaRunner;
class AArenaState;

UCLASS()
class MODARENA_API AArenaHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void DrawResults(AArenaRunner* Hero,const AArenaState* State,bool bLive=false);
    void DrawMatchInfo(const AArenaRunner* Hero,const AArenaState* State);
    void DrawReturnVote(const AArenaRunner* Hero,const AArenaState* State);
    void DrawLobby(AArenaRunner* Hero,const AArenaState* State);
    void DrawMenu(AArenaRunner* Hero,AArenaState const* State);
};
