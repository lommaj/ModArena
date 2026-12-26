#pragma once
#include "CoreMinimal.h"
#include "../ArenaMode.h"
#include "SaltDefusal.h"
#include "SaltRecoil.h"
#include "SaltAmmo.h"
#include "Core/ArenaPlayerController.h"
#include "SaltRun.generated.h"

UCLASS()
class ASaltSeatController : public AArenaPlayerController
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
    UPROPERTY() FSaltAmmo Ammo;
    UPROPERTY() FVector_NetQuantize10 Location=FVector::ZeroVector;
};

USTRUCT()
struct FSaltDefusalNetState
{
    GENERATED_BODY()
    UPROPERTY() bool bEnabled=false;
    UPROPERTY() uint8 Phase=0;
    UPROPERTY() uint8 Outcome=0;
    UPROPERTY() int32 CarrierId=INDEX_NONE;
    UPROPERTY() int32 DefuserId=INDEX_NONE;
    UPROPERTY() int32 PlantedSite=INDEX_NONE;
    UPROPERTY() int32 ProgressPct=0;
    UPROPERTY() float FuseRemaining=0.f;
    UPROPERTY() FVector_NetQuantize10 CoreLocation=FVector::ZeroVector;
};

USTRUCT()
struct FSaltRadarBlip
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Location=FVector::ZeroVector;
    UPROPERTY() uint8 Team=0;
    UPROPERTY() bool bFiring=false;
};

USTRUCT()
struct FSaltHostageNetState
{
    GENERATED_BODY()
    UPROPERTY() bool bEnabled=false;
    UPROPERTY() FVector_NetQuantize10 Pos0=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 Pos1=FVector::ZeroVector;
    UPROPERTY() int32 Carrier0=INDEX_NONE;
    UPROPERTY() int32 Carrier1=INDEX_NONE;
    UPROPERTY() bool bRescued0=false;
    UPROPERTY() bool bRescued1=false;
    UPROPERTY() FVector_NetQuantize10 RescueZone=FVector::ZeroVector;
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
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> CoreModel;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> CoreBlink;
public:
    UPROPERTY(Replicated) double ReconnectUntil=0;
    UPROPERTY(Replicated) int32 Round=1;
    UPROPERTY(Replicated) int32 Attacking=0;
    UPROPERTY(Replicated) int32 Progress=0;
    UPROPERTY(Replicated) int32 Site=-1;
    UPROPERTY(ReplicatedUsing=OnRep_DefusalNet) FSaltDefusalNetState DefusalNet;
    UFUNCTION() void OnRep_DefusalNet();
    static void SetCoreMarker(UStaticMeshComponent& Model,bool Armed,bool Pulse,bool Reduced);
    UPROPERTY(Replicated) FSaltHostageNetState HostageNet;
    UPROPERTY(Replicated) TArray<FSaltRadarBlip> RadarBlips;
    UPROPERTY(Replicated) double LiveStartedAt=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class ASaltRunner : public AArenaRunner
{
    GENERATED_BODY()
public:
    FSaltRecoil Spray;
    uint64 LocalShotFrame=MAX_uint64; // Cosmetic prediction only, excludes utility use.
    void StartBladeThrust();
    double BladeStartedAt=-1.; // Local cosmetic clock, never used for damage.
    uint8 SelectedGrenade=0;
    uint8 AvailableGrenade(bool Cycle=false) const;
    UPROPERTY(Replicated) int32 Credits=800;
    UPROPERTY(Replicated) int32 Kit=0;
    UPROPERTY(Replicated) int32 PrimaryKit=INDEX_NONE;
    UPROPERTY(Replicated) int32 SidearmKit=0;
    UPROPERTY(Replicated) uint8 ActiveSlot=1; // 0=Primary, 1=Sidearm, 2=Knife
    UPROPERTY(Replicated) uint8 PreviousSlot=1;
    UPROPERTY(Replicated) FSaltAmmo Ammo;
    // Server-only per-slot ammo backups. Switching slots preserves magazine/reserve state.
    FSaltAmmo StowedStarter;
    FSaltAmmo PrimaryAmmo;
    FSaltAmmo SidearmAmmo;
    void SaveActiveSlotAmmo();
    int32 PrimaryPaidThisRound=0;
    int32 SidearmPaidThisRound=0;
    TArray<FString> LedgerEntries;
    UPROPERTY(Replicated) FString RoundLedger;
    void AddLedgerEntry(const FString& Entry);
    void PublishLedger();
    UFUNCTION(Server,Reliable) void ServerReload(int32 Phase,int32 ExpectedKit);
    UFUNCTION(Server,Reliable) void ServerSelectSlot(uint8 NewSlot);
    UFUNCTION(Server,Reliable) void ServerSetInteract(bool bHeld);
    UFUNCTION(Server,Reliable) void ServerSetStance(bool bWalk,bool bCrouch);
    UFUNCTION(Server,Reliable) void ServerToggleSuppressor();
    UPROPERTY(Replicated) bool bSilentWalk=false;
    UPROPERTY(Replicated) bool bSaltCrouched=false;
    UPROPERTY(Replicated) bool bSuppressed=true;
    bool bLastSentWalk=false;
    bool bLastSentCrouch=false;
    double LastUnsuppressedShotAt=-10.;
    int32 SpectateIndex=0;
    bool bSpectateThirdPerson=false;
    virtual float MovementScale() const override;
    float CurrentMoveSpreadRad() const;
    bool EquipSlot(uint8 NewSlot);
    bool bHoldingInteract=false;
    bool bLastSentInteract=false;
    bool TrySpendAmmo();
    UPROPERTY(Replicated) int32 Armor=0;
    UPROPERTY(Replicated) bool bHasHelmet=false;
    UPROPERTY(Replicated) bool bHasDefuseKit=false;
    UPROPERTY(Replicated) bool bCarriedKit=false;
    // Server-only. A late spectator did not participate in this round.
    bool bPlayedRound=false;
    void ChooseKit(int32 Index);
    void BuyArmor();
    void BuyVestHelmet();
    void BuyDefuseKit();
    void BuyGrenade(uint8 Kind);
    void BuyMolotov();
    void SubmitPurchase(uint8 Kind,int32 Index);
    UFUNCTION(Server,Reliable) void ServerOrder(int32 Index,bool bArmor,int32 Phase);
    UFUNCTION(Server,Reliable) void ServerPurchase(uint8 Kind,int32 Index,int32 Phase);
    UFUNCTION(Server,Reliable) void ServerTransfer(int32 DropId,int32 Phase);
    // Buyable HE, smoke and flash grenades (starts empty; unthrown grenades survive rounds).
    UPROPERTY(Replicated) uint8 GrenadeMask=0;
    UPROPERTY(Replicated) double GrenadeReadyAt=0;
    double BlindedUntil=0;
    bool ThrowingGrenade() const;
    bool FlashBlinded() const;
    bool CanBuyNow(const ASaltRunState& State) const;
    void DismissBuyMenu(APlayerController& PC){bBuyMenuOpen=false; CloseShopCursor(PC);}
    bool bBuyMenuOpen=false;
    int32 SelectedCard=0;
    int32 LastBuySerial=-1;
    UFUNCTION(Server,Reliable) void ServerThrowGrenade(uint8 Kind,int32 Phase);
    UFUNCTION(Client,Reliable) void ClientGrenadeFlash(float Strength,int32 Phase);
    UPROPERTY(Replicated) bool bUtilitySpent=false;
    UFUNCTION(Client,Reliable) void ShopReply(const FString& Message);
    FString ShopNotice;
    double ShopNoticeUntil=0;
    int32 AbsorbArmor(int32 Damage,bool bHeadshot=false);
    bool CanFollowSalt(const AArenaRunner* Target,const AArenaState* State) const;
#if WITH_EDITOR
    bool VerifyWaveFlash(bool Fired) const;
    bool VerifyWaveReload(bool Detached) const;
    bool VerifySpectatorGear(const AArenaRunner* Focus,const AArenaState* State) const;
#endif
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual bool ConsumePlayInput(APlayerController* PC,AArenaState* State) override;
    virtual bool DismissConversionOverlay(APlayerController* PC) override { if(!bBuyMenuOpen || !PC) return false; DismissBuyMenu(*PC); return true; }
private:
    friend class ASaltHUD;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FSaltDefuseKitArtTest;
#endif
    void UpdateDefuseKit(const ASaltRunState* State);
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> DefuseKitModel;
    TOptional<FVector> DefuseKitSite;
#if !UE_BUILD_SHIPPING
    void ObserveReloadProof(ASaltRunState* State,float Dt);
    double BladeReadyAt=-1.;
    FVector BladeRest=FVector::ZeroVector;
    double BladeTravel=0.;
    bool bBladeVerified=false;
    TOptional<EVisibilityBasedAnimTickOption> BladeTickOption;
    uint8 ReloadProofStep=0;
    uint8 ReloadProofAck=0;
    bool bReloadProofSent=false;
    bool bReloadProofMoving=false;
#endif
    bool CanHandleAmmo(const ASaltRunState& State);
    double LastReloadSoundStart=-1;
    uint8 ReloadBeat=0;
    void UpdateReloadSound(ASaltRunState* State);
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
    friend class FSaltRangeSession;
    friend class FSaltEquipmentSession;
    friend class FSaltDefuseKitSession;
#endif
public:
    ASaltRunMode();
    virtual int32 DefaultSwitches() const override;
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
    virtual int32 FilterDamageHit(AArenaRunner* Player,int32 Damage,bool bHeadshot) override;
    virtual void OnElimination(AArenaRunner* Killer,AArenaRunner* Victim) override;
    virtual bool AllowContact(AArenaRunner* Player) const override;
    virtual bool UseAlternateStart(AArenaRunner* Player,FVector& Location) const override;
    virtual bool PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim) override;
    virtual int32 PlayerContact(AArenaRunner* Player,bool Heavy) const override;
    virtual bool CanCross(AArenaRunner* Player) const override;
    virtual bool CheckTeamRules(AArenaRunner* A,AArenaRunner* B) override;
#if !UE_BUILD_SHIPPING
    bool RunThrowProof();
    bool RunReloadProof();
    bool bInspectReloadFollow=false;
#endif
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
    void SyncDefusalNet();
    void SyncHostageNet();
    void UpdateRadar(float Dt);
    float RadarTickAccum=0.f;
    bool bHostageRules=false;
    FVector HostagePos[2]={FVector::ZeroVector,FVector::ZeroVector};
    int32 HostageCarrier[2]={INDEX_NONE,INDEX_NONE};
    bool HostageRescued[2]={false,false};
    FGuid RoomId;
    TSharedPtr<struct FSaltReservation> ReservedSeat;
    bool bRoomReloading=false;
    ASaltRunState* Board() const {return CastChecked<ASaltRunState>(Match.Get());}
    virtual void PhaseEntered(const FArenaFlowState& State) override;
    virtual void RosterChanged() override;
    float Hold=0;
    int32 LossStreak[2]={0,0};
    bool bPlantedThisRound=false;
    ESaltDefusalOutcome LastDefusalOutcome=ESaltDefusalOutcome::None;
    bool bDefusalRules=false;
    FSaltDefusalState Defusal;
    void AwardSide(int32 Winner);
    void FinishSide(int32 Winner);
};
