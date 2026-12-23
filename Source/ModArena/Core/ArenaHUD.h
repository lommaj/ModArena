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
    void DrawText(const FString& Text,FLinearColor TextColor,float ScreenX,float ScreenY,UFont* Font=nullptr,float Scale=1.f,bool bScalePosition=false);
    void DrawResults(AArenaRunner* Hero,const AArenaState* State,bool bLive=false);
    void DrawMatchInfo(const AArenaRunner* Hero,const AArenaState* State);
    void DrawReturnVote(const AArenaRunner* Hero,const AArenaState* State);
    void DrawSharedCombatOverlays(AArenaRunner* Hero,const AArenaState* State);
    void DrawLobby(AArenaRunner* Hero,const AArenaState* State);
    void DrawMenu(AArenaRunner* Hero,AArenaState const* State);
};
