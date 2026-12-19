#pragma once
#include "CoreMinimal.h"
#include "../ArenaMode.h"
#include "SaltDefusal.h"
#include "GameFramework/PlayerController.h"
#include "SaltRun.generated.h"

UCLASS()
class ASaltSeatController : public APlayerController
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FSaltSeatAdmissionTest;
    friend class FSaltSeriesTest;
#endif
    friend class ASaltRunMode;
    virtual void PawnLeavingGame() override;
    virtual void ClientWasKicked_Implementation(const FText& KickReason) override;
    UFUNCTION(Client,Reliable) void ClientChallenge(FGuid Room,FGuid Nonce);
    UFUNCTION(Server,Reliable) void ServerProof(const TArray<uint8>& Key,const TArray<uint8>& Signature);
    FGuid Challenge;
    TArray<uint8> Enrolled;
    double ChallengeUntil=0;
};

USTRUCT()
struct FSaltDrop
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=0;
    UPROPERTY() int32 Kit=0;
    UPROPERTY() FVector_NetQuantize10 Location=FVector::ZeroVector;
};

UCLASS()
class ASaltRunState : public AArenaState
{
    GENERATED_BODY()
public:
    ASaltRunState();
#if WITH_EDITOR
    virtual void Tick(float Dt) override;
#endif
    UPROPERTY(ReplicatedUsing=OnRep_Drops) TArray<FSaltDrop> Drops;
    UFUNCTION() void OnRep_Drops();
    const FSaltDrop* Nearest(const class ASaltRunner& Player) const;
    void ClearDrops();
private:
    friend class ASaltRunner;
    friend class ASaltRunMode;
    bool Publish(class ASaltRunner& OwnerRunner,const FSaltDrop* Taken=nullptr);
    int32 LastDrop=0;
    UPROPERTY(Transient) TMap<int32,TObjectPtr<UStaticMeshComponent>> FloorModels;
public:
    UPROPERTY(Replicated) double ReconnectUntil=0;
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
    UFUNCTION(Server,Reliable) void ServerTransfer(int32 DropId,int32 Phase);
    UPROPERTY(Replicated) bool bUtilitySpent=false;
    UFUNCTION(Client,Reliable) void ShopReply(const FString& Message);
    FString ShopNotice;
    double ShopNoticeUntil=0;
    int32 AbsorbArmor(int32 Damage);
    bool CanFollowSalt(const AArenaRunner* Target,const AArenaState* State) const;
#if WITH_EDITOR
    bool VerifySpectatorGear(const AArenaRunner* Focus,const AArenaState* State) const;
#endif
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual bool ConsumePlayInput(APlayerController* PC,AArenaState* State) override;
private:
    friend class ASaltHUD;
    int32 HoveredCard=INDEX_NONE;
    bool bShopCursor=false,bWaitForShopRelease=false;
    void CloseShopCursor(APlayerController& PC);
#if WITH_EDITOR
    void CheckShopPointer(ASaltRunState& State,APlayerController& PC,float Dt);
    TOptional<FVector2D> TestShopPointer;
#endif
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
#if WITH_DEV_AUTOMATION_TESTS
    friend class FSaltSeatAdmissionTest;
    friend class FSaltSeriesTest;
#endif
public:
    ASaltRunMode();
    virtual void ConfigureMatch() override;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& ID,FString& ErrorMessage) override;
    virtual void AddRunner(APlayerController* PC) override;
    virtual void Tick(float Dt) override;
    virtual bool SuspendRound() override;
    virtual int32 RestoreSeat(AArenaRunner* Player) override;
    virtual void Logout(AController* Exiting) override;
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
    friend class ASaltSeatController;
    bool UsesReservedSeats() const;
    void Admit(ASaltSeatController* PC,const TArray<uint8>& Key,const TArray<uint8>& Signature);
    void Decline(ASaltSeatController* PC,bool Reserved);
    void Reserve(ASaltSeatController* PC);
    void JoinNormally(APlayerController* PC);
    FGuid RoomId;
    TSharedPtr<struct FSaltReservation> ReservedSeat;
    bool bRoomReloading=false;
    ASaltRunState* Board() const {return CastChecked<ASaltRunState>(Match.Get());}
    virtual void PhaseEntered(const FArenaFlowState& State) override;
    virtual void RosterChanged() override;
    float Hold=0;
    bool bDefusalRules=false;
    FSaltDefusalState Defusal;
    void AwardSide(int32 Winner);
    void FinishSide(int32 Winner);
};
