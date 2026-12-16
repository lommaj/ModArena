#pragma once
#include "CoreMinimal.h"
#include "../ArenaMode.h"
#include "SaltRun.generated.h"

UCLASS()
class ASaltRunState : public AArenaState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) int32 Round=1;
    UPROPERTY(Replicated) int32 Attacking=0;
    UPROPERTY(Replicated) int32 Progress=0;
    UPROPERTY(Replicated) int32 Site=-1;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class ASaltRunner : public AArenaRunner
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) int32 Credits=4;
    UPROPERTY(Replicated) int32 Kit=0;
    UPROPERTY(Replicated) int32 Armor=0;
    UPROPERTY(Replicated) bool bCarriedKit=false;
    // Server-only. A late spectator did not participate in this round.
    bool bPlayedRound=false;
    void ChooseKit(int32 Index);
    void BuyArmor();
    UFUNCTION(Server,Reliable) void ServerOrder(int32 Index,bool bArmor,int32 Phase);
    UPROPERTY(Replicated) bool bUtilitySpent=false;
    UFUNCTION(Client,Reliable) void ShopReply(const FString& Message);
    FString ShopNotice;
    double ShopNoticeUntil=0;
    int32 AbsorbArmor(int32 Damage);
#if WITH_EDITOR
    bool VerifySpectatorGear(const AArenaRunner* Focus,const AArenaState* State) const;
#endif
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class ASaltHUD : public AArenaHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
#if WITH_EDITOR
private:
    void SampleShop(ASaltRunner& Player,const ASaltRunState& State);
    double LobbyReadyAt=0;
    int32 ShopFrame=0;
    bool bTriedLateKit=false;
#endif
};

UCLASS()
class ASaltRunMode : public AArenaMode
{
    GENERATED_BODY()
public:
    ASaltRunMode();
    virtual void ConfigureMatch() override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* PC) override;
    virtual void RunHandoff() override;
    virtual void AdvanceMode(float Dt) override;
    virtual bool AllowRespawn() const override {return false;}
    virtual void ResetModeEffects(AArenaRunner* Player,bool Spawning) override;
    virtual int32 FilterDamage(AArenaRunner* Player,int32 Damage) override;
    virtual bool AllowContact(AArenaRunner* Player) const override;
    virtual bool UseAlternateStart(AArenaRunner* Player,FVector& Location) const override;
    virtual bool PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim) override;
    virtual int32 PlayerContact(AArenaRunner* Player,bool Heavy) const override;
    virtual bool CanCross(AArenaRunner* Player) const override;
    virtual bool CheckTeamRules(AArenaRunner* A,AArenaRunner* B) override;
private:
#if WITH_EDITOR
    bool VerifyStock(ASaltRunner* Buyer,ASaltRunner* Rival);
#endif
    ASaltRunState* Board() const {return CastChecked<ASaltRunState>(Match.Get());}
    virtual void PhaseEntered(const FArenaFlowState& State) override;
    virtual void RosterChanged() override;
    float Hold=0;
    void AwardSide(int32 Winner);
    void FinishSide(int32 Winner);
};
