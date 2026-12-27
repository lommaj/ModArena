#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "ArenaCadence.h"
#include "ArenaMechanism.h"
#include "ArenaTimbre.h"
#include "ArenaGear.generated.h"

namespace ArenaGear
{
    FQuat DuetLeftRotation();
    FVector Point(const FString& Map,int32 Index,bool Circuit=false);
    FVector FacingSniperPoint(double Side);
    int32 SupplyGain(const FString& Map,int32 Health);
    float SupplyDelay(const FString& Map);
}
namespace ArenaReactionReel { struct FReel; }
class AArenaRunner;
class ACharacter;
struct FArenaBotSupply;
class AArenaState;
class AArenaHUD;
class UProceduralMeshComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;

USTRUCT()
struct FArenaGearState
{
    GENERATED_BODY()
    UPROPERTY() uint32 Life=0;
    UPROPERTY() uint32 Ack=0;
    UPROPERTY() uint16 Owned=1;
    UPROPERTY() uint8 Charge[12]={};
    UPROPERTY() uint8 Selected=0;
    UPROPERTY() uint8 Previous=0;
    UPROPERTY() uint8 Armor=0;
    UPROPERTY() bool bDualDuet=false;
    UPROPERTY() bool bDuetFlip=false;
};

namespace ArenaGear
{
    int32 DamageAfterArmor(FArenaGearState& Bag,int32 Damage);
    uint8 PickForBot(const FArenaGearState& Bag,double Distance,bool Circuit=false);
    bool Spend(FArenaGearState& Bag,bool Circuit=false,bool Alternate=false);
}

// One section per selectable port, shared by runner and snapshot presentations.
struct FArenaHeldFlash
{
    static bool IsBullet(ArenaCatalog::EForm Form,bool Alternate);
    int32 Section=INDEX_NONE,RightSection=INDEX_NONE;
    float Remaining=0.f;
    void Bind(UProceduralMeshComponent* Part,ArenaCatalog::EForm Form);
    void Advance(UProceduralMeshComponent* Part,float Dt,bool Visible,bool Right=false);
};

// An owner-only inventory. Public equipment presentation is a separate concern.
UCLASS()
class UArenaGear : public UActorComponent
{
    GENERATED_BODY()
public:
    UArenaGear();
    static void ResetFor(AArenaRunner* Hero);
    static int32 Absorb(AArenaRunner* Hero,int32 Damage);
    static bool Draw(AArenaHUD* HUD,AArenaRunner* Hero,const AArenaState* State);
    int32 Charges(uint8 Slot) const;
    static bool Commit(AArenaRunner* Hero,bool Alternate=false);
    bool SpendCharges(uint8 Slot,uint8 Count);
    void SelectForBot(double Distance);
    bool SelectBotSlot(uint8 Slot);
    static float Delay(const AArenaRunner* Hero,bool Heavy);
    uint8 DisplaySlot() const {return Local.Selected;}
    bool SampleHold(bool Secondary){return Hold.Sample(GFrameCounter,Local.Life,Local.Selected,Secondary);}
    uint32 ShotSequence() const { return PresentedShots; }
    uint32 HeatSequence() const { return HeatShots; }
    bool LastAirblast() const { return bLastAirblast; }
    uint32 SwiftSequence() const { return SwiftShots; }
    float WeaverDrive() const;
    bool LastSwiftRight() const { return bLastSwiftRight; }
    const UProceduralMeshComponent* HeldFor(uint8 Form) const { return Worn==Form?Attachment.Get():nullptr; }
    const UProceduralMeshComponent* HeldDuetLeft() const { return DuetLeft.Get(); }
    bool LastDuetLeft() const { return bLastDuetLeft && DuetLeft.IsValid() && IsDualWielding(); }
    // Authority only. A cosmetic attachment or dropped cue cannot change this bank.
    bool HasCommittedDuetShot() const { return bHasCommittedDuetShot; }
    bool CommittedDuetLeft() const { return bCommittedDuetLeft; }
    float RemoteFlashTime() const { return LastDuetLeft()?DuetFlash.Remaining:HeldFlash.Remaining; }
#if WITH_EDITOR
    int32 RemoteFlashSection() const { return HeldFlash.Section; }
#endif
    float RemoteDial() const { return HeldAction.ArcSignal; }
    float RemoteCharge() const { return HeldAction.Charge; }
    bool RemoteFluxHeavy() const { return HeldAction.HeavyTurn; }
    bool RemoteChorusBeam() const { return HeldAction.BeamShot; }
    const ArenaView::FMechanism::FDrum& RemoteDrum() const { return HeldAction.Drum; }
    float RemoteShotPeriod() const { return LastDuetLeft()?DuetAction.ShotPeriod:HeldAction.ShotPeriod; }
    uint8 ConfirmedSlot() const {return Equipped;}
    bool IsDualWielding() const {return bDualWield || Local.bDualDuet;}
    bool GrantDualDuet();
    // Prediction belongs to the equip, even while F7 hides the camera rig.
    void PredictDuetShot();
    bool DuetAttemptOdd() const { return bDuetAttemptOdd; }
    void ReconcileDuet(bool AttemptOdd);
    TOptional<bool> PredictedDuetSide() const { return PredictedDuetLeft; }
    ArenaView::FLoadCue LoadCue() const;
    void PublishCircuitHold(uint8 Slot,uint8 Count);
    void ShowLoadRelease(uint8 Slot,uint8 Count,bool Grenades=false);
    uint32 InventoryLife() const {return Inventory.Life;}
    virtual void TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
    friend class UArenaGearPool;
    friend class AArenaMode;
    friend class FArenaPulseFireTest;
    friend class FArenaPulseCycleTest;
    friend class FArenaFluxCueTest;
    friend class FArenaDuetCueTest;
    friend class FArenaDuetCameraTest;
    friend class FArenaTranslocatorCueTest;
    friend class FArenaVaultCueTest;
    friend class FArenaHeatCueTest;
    friend class FArenaMinigunCueTest;
    friend class FArenaWispCueTest;
    friend class FArenaUtilityCueTest;
    friend class FArenaRailChargeTest;
#if WITH_EDITOR
    friend struct ArenaReactionReel::FReel;
#endif
    UPROPERTY(Replicated) uint8 Equipped=0;
    UPROPERTY(Replicated) bool bDualWield=false;
    // Bits 0..2 are the count. Slot tagging keeps a stale replicated
    // load out of the next weapon. This byte can never spend ammunition.
    static constexpr uint8 ReleasedBit=8, WispBit=16, GrenadesBit=32;
    UPROPERTY(Replicated) uint8 LoadState=0;
    UFUNCTION(Server,Reliable) void ServerCircuitHold(uint8 Slot,uint8 Count,uint32 Life);
    double LoadExpiry=0., NextCircuitHold=0.;
    void ExpireLoad(const AArenaRunner* Hero,const AArenaState* State);
    TWeakObjectPtr<UProceduralMeshComponent> Attachment;
    TWeakObjectPtr<UProceduralMeshComponent> DuetLeft;
    ArenaView::FMechanism DuetAction;
    FArenaHeldFlash DuetFlash;
    bool bLastDuetLeft=false;
    TOptional<bool> PredictedDuetLeft;
    bool bDuetAttemptOdd=false;
    bool bHasCommittedDuetShot=false, bCommittedDuetLeft=false;
    void CommitDuetShot();
    void SyncEquipped(bool ResetDuet=false);
    void RemoveDuetLeft();
    uint8 Worn=255;
    FArenaHeldFlash HeldFlash;
    uint32 PresentedShots=0;
    uint32 HeatShots=0;
    bool bLastAirblast=false;
    uint32 SwiftShots=0;
    bool bLastSwiftRight=false;
    double WeaverPulseEnd=-1.;
    ArenaView::FMechanism HeldAction;
    bool Watching=false;
    void UpdatePresentation(AArenaRunner* Hero,AArenaState* State,float Dt);
    bool Grant(uint8 Slot);
    UPROPERTY(ReplicatedUsing=ReceiveInventory) FArenaGearState Inventory;
    UFUNCTION() void ReceiveInventory();
    UFUNCTION(Server,Reliable) void ServerSelect(uint8 Slot,uint32 Life,uint32 Request);
    FArenaGearState Local;
    ArenaCadence::FHold Hold;
    uint32 RequestId=0;
    uint8 Recent=0;
    float CueLeft=0;
    uint8 ArmorGained=0;
    float ArmorCue=0;
};

USTRUCT()
struct FArenaActionCue
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 From=FVector::ZeroVector;
    UPROPERTY() int32 SourceId=INDEX_NONE;
    UPROPERTY() uint8 Slot=0;
    UPROPERTY() bool Alternate=false;
    UPROPERTY() bool bSwiftRight=false;
    UPROPERTY() bool bDuetLeft=false;
};

UENUM()
enum class EArenaImpactSurface : uint8 { Unknown, None, Concrete, Metal, Wood, Glass };

USTRUCT()
struct FArenaPulseEvent
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 From=FVector::ZeroVector;
    // Usually zero. A rail/beam starts at its barrel, while cosmetic
    // contact with remains must follow the original hit-test segment.
    UPROPERTY() FVector_NetQuantize10 SightOffset=FVector::ZeroVector;
    // Only the firing player's rail uses the private first-person projection.
    UPROPERTY() int32 SourcePlayerId=INDEX_NONE;
    UPROPERTY() FVector_NetQuantize10 End=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantizeNormal Normal=FVector::ZeroVector;
    UPROPERTY() uint8 Style=0;
    UPROPERTY() bool Burst=false;
    UPROPERTY() bool Bounce=false;
    UPROPERTY() bool bDuetLeft=false;
    UPROPERTY() EArenaImpactSurface Surface=EArenaImpactSurface::Unknown;
};

UCLASS()
class UArenaGearPool : public UActorComponent
{
    GENERATED_BODY()
public:
    UArenaGearPool();
    const UProceduralMeshComponent* BotMount(int32 Index) const;
    bool FacingSniperReady(double Side) const;
#if WITH_EDITOR
    bool VerifyPack(const AArenaState& S,AArenaRunner& Hero,int32 Mask,bool FirstFrame,bool StageRival) const;
#endif
    bool BotDetour(ACharacter* Pawn,FVector& Goal,float Dt,FArenaBotSupply& Trip,
                   const FArenaGearState* DuelBag=nullptr,const AActor* Rig=nullptr) const;
    void PresentAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight=false,bool bDuetLeft=false);
    void PredictLocalAction(const AArenaRunner* Hero,bool Alternate);
    void PlayFootstep(FVector At,bool Local,uint8 Surface,float Intensity=1.f);
    void PlayReload(ArenaTimbre::EReload Cue,float Volume);
    void PlayExplosion(FVector At,float Scale=1.f,ArenaTimbre::EBlast Kind=ArenaTimbre::EBlast::Standard);
    void PlayRicochet(FVector At,float Scale=0.65f);
    bool EmitProjectileTrail(FVector At,FVector BackwardDir,FLinearColor Tint,float Scale=1.f);
    void EmitGrenadeDebris(FVector At);
    void EmitShockwave(FVector At,FLinearColor Tint,float MaxRadiusCm,float Duration=0.45f,bool bDoubleRing=true);
    void PresentPulse(ACharacter* Source,FVector From,FVector End,FVector Normal,bool Burst,uint8 Origin=255,bool Bounce=false,const FHitResult* Contact=nullptr);
#if WITH_EDITOR
    void PreviewPulse(FVector From,FVector End,FVector Normal,const TCHAR* PackName,uint8 Style,bool Burst,const FHitResult* Contact=nullptr);
    void ClearTransientFX();
#if WITH_DEV_AUTOMATION_TESTS
    int32 ActivePulseMarksForTest() const;
#endif
#endif
    virtual void TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
#if WITH_DEV_AUTOMATION_TESTS
    friend class FArenaSaltSurfacesTest;
    friend class FArenaUtilityCueTest;
    float LastCarbineGlint=-1.f;
    friend class FArenaPulseFireTest;
    friend struct FArenaRailBeamProof;
#endif
    UPROPERTY(Replicated) uint16 Available=0;
    UPROPERTY(Replicated) bool bArmorAvailable=false;
    UPROPERTY(Replicated) uint8 PowerupMask=0; // One bit per physical pad. 2Fort pairs pads by effect.
    UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> Items;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PadRings;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ArmorItem;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ArmorPadRing;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PowerupItems;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PowerupPads;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DroppedEnforcerMeshes;
    float Refill[13]={};
    float PowerupRefill[6]={};
    bool Active=false;
    UFUNCTION(NetMulticast,Unreliable) void HearActions(const TArray<FArenaActionCue>& Cues);
    static void StockImpulse(const AArenaState* State,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight);
    void HearAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight=false,bool bDuetLeft=false);
    void FlushActionAudio(bool Stop);
    TArray<FArenaActionCue> PendingActions;
    int32 PredictedOwnerAudio=0;
    double PredictedOwnerAudioUntil=0.;
    UPROPERTY(Transient) TObjectPtr<class USoundAttenuation> ActionFalloff;
    UPROPERTY(Transient) TObjectPtr<class USoundConcurrency> ActionVoices;
    UPROPERTY(Transient) TArray<TObjectPtr<class USoundWaveProcedural>> ActionWavePool;
    int32 ActionWaveCursor=0;
    UPROPERTY(Transient) TObjectPtr<class USoundAttenuation> FootstepFalloff;
    UPROPERTY(Transient) TObjectPtr<class USoundConcurrency> FootstepVoices;
    UPROPERTY(Transient) TArray<TObjectPtr<class USoundWaveProcedural>> FootstepWavePool;
    int32 FootstepWaveCursor=0;
    class USoundWaveProcedural* AcquirePooledWave(TArray<TObjectPtr<class USoundWaveProcedural>>& Pool,int32& Cursor,int32 Capacity,int32 SampleRate);
    UFUNCTION(NetMulticast,Unreliable) void ShowPulses(const TArray<FArenaPulseEvent>& Events);
    void ShowPulse(FVector From,FVector End,FVector Normal,uint8 Style,bool Burst,const TCHAR* OverridePack=nullptr,bool Bounce=false,EArenaImpactSurface Surface=EArenaImpactSurface::Unknown,FVector SightOffset=FVector::ZeroVector,int32 SourcePlayerId=INDEX_NONE,bool bDuetLeft=false);
    TArray<FArenaPulseEvent> PendingPulses;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void UpdateRoomSound(const AArenaState& State);
    TSharedPtr<struct FArenaRoomSound> RoomSound;
    void UpdatePulseArt(float Dt,bool Stop);
    TSharedPtr<struct FArenaPulseCloud> Pulses;
    TSharedPtr<struct FArenaNiagaraPool> NiagaraFX;
    void UpdateBotGear(AArenaState* State,float Dt);
    TArray<ArenaView::FMechanism> BotActions;
    TArray<FArenaHeldFlash> BotFlashes;
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> BotItems;
    TArray<uint8> BotStyles;
#if WITH_EDITOR
    void CheckGear(AArenaState* State,float Dt);
    void CheckArmor(AArenaState* State,float Dt);
    int32 ArmorStep=0;
    float ArmorTime=0;
    TSharedPtr<struct FArenaGearProbe> Probe;
#endif
};

// Uses the same ring and crystal profiles as the player's camera model.
UProceduralMeshComponent* CreateArenaCore(AArenaState* State,uint8 Slot);
namespace ArenaCatalog { struct FRow; }
UProceduralMeshComponent* AttachArenaCore(AArenaState* State,USkeletalMeshComponent* Rig,uint8 Slot,int32 Kit);
UProceduralMeshComponent* AttachArenaCoreRow(AArenaState* State,USkeletalMeshComponent* Rig,const ArenaCatalog::FRow& Entry,bool DuetLeft=false);
void DestroyArenaCore(UProceduralMeshComponent* Part);
