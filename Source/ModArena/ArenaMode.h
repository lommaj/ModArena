#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "ArenaLifecycle.h"
#include "ArenaCommunityPlan.h"
#include "ArenaGear.h"
#include "ArenaBotSupply.h"
#include "ArenaBotAim.h"
#include "ArenaIdentity.h"
#include "ArenaBindings.h"
#include "ArenaAim.h"
#include "ArenaResources.h"
#include "ArenaIntervals.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "ArenaMode.generated.h"

namespace ArenaHostToolsProof { struct FJourney; }

// Numeric identities keep a server event unambiguous when players share a name.
USTRUCT(BlueprintType)
struct MODARENA_API FArenaAnnouncement : public FFastArraySerializerItem
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Serial=0;
    UPROPERTY(BlueprintReadOnly) FName Kind;
    UPROPERTY(BlueprintReadOnly) int32 PlayerId=-1;
    UPROPERTY(BlueprintReadOnly) int32 Detail=-1;
    UPROPERTY(BlueprintReadOnly) float At=0;
    UPROPERTY(BlueprintReadOnly) FString Weapon;
    int32 Priority() const;
    float Opacity(float Now) const;
};

USTRUCT(BlueprintType)
struct MODARENA_API FArenaAnnouncementList : public FFastArraySerializer
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) TArray<FArenaAnnouncement> Items;
    int32 Num() const { return Items.Num(); }
    bool IsEmpty() const { return Items.IsEmpty(); }
    bool IsValidIndex(int32 Index) const { return Items.IsValidIndex(Index); }
    FArenaAnnouncement& operator[](int32 Index) { return Items[Index]; }
    const FArenaAnnouncement& operator[](int32 Index) const { return Items[Index]; }
    void Reset() { if(!Items.IsEmpty()){ Items.Reset(); MarkArrayDirty(); } }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FArenaAnnouncement, FArenaAnnouncementList>(Items, DeltaParms, *this);
    }
};
template<> struct TStructOpsTypeTraits<FArenaAnnouncementList> : public TStructOpsTypeTraitsBase2<FArenaAnnouncementList>
{
    enum { WithNetDeltaSerializer = true };
};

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

USTRUCT()
struct FArenaOrbView : public FFastArraySerializerItem
{
    GENERATED_BODY()
    UPROPERTY() uint32 Id=0;
    UPROPERTY() FVector_NetQuantize10 Origin=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 Velocity=FVector::ZeroVector;
    UPROPERTY() float Gravity=0.f;
    UPROPERTY() float LaunchTime=0.f;
    UPROPERTY() FVector_NetQuantize10 Location=FVector::ZeroVector;
    UPROPERTY() uint8 Kind=0;
    UPROPERTY() bool Field=false;

    FVector PredictAt(double Now) const
    {
        if(Field) return FVector(Origin);
        const double Age=FMath::Clamp(Now-double(LaunchTime),0.0,12.0);
        return FVector(Origin)+FVector(Velocity)*Age+FVector(0.0,0.0,0.5*double(Gravity)*Age*Age);
    }
};

USTRUCT()
struct FArenaOrbList : public FFastArraySerializer
{
    GENERATED_BODY()
    UPROPERTY() TArray<FArenaOrbView> Items;
    UPROPERTY(NotReplicated) TWeakObjectPtr<class AArenaState> Owner;

    int32 Num() const { return Items.Num(); }
    bool IsEmpty() const { return Items.IsEmpty(); }
    bool IsValidIndex(int32 Index) const { return Items.IsValidIndex(Index); }
    FArenaOrbView& operator[](int32 Index) { return Items[Index]; }
    const FArenaOrbView& operator[](int32 Index) const { return Items[Index]; }
    void Reset() { if(!Items.IsEmpty()){ Items.Reset(); MarkArrayDirty(); } }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FArenaOrbView, FArenaOrbList>(Items, DeltaParms, *this);
    }
    void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);
    void PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize);
    void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize);
};
template<> struct TStructOpsTypeTraits<FArenaOrbList> : public TStructOpsTypeTraitsBase2<FArenaOrbList>
{
    enum { WithNetDeltaSerializer = true };
};

// Server-owned cosmetic markers. No bones, particles or physics bodies replicate.
USTRUCT()
struct FArenaWounds
{
    GENERATED_BODY()
    UPROPERTY() uint16 Life=0;
    UPROPERTY() uint16 Serial=0;
    UPROPERTY() uint8 Missing=0;
    UPROPERTY() uint8 Region=0;
    UPROPERTY() uint8 Energy=0;
    UPROPERTY() float At=0.f;
    UPROPERTY() FVector_NetQuantizeNormal Direction=FVector::ZeroVector;
    void Contact(const class AArenaRunner* Pawn,const FHitResult& Hit,int32 Amount,bool Heavy,bool Burst,
        float Now,int32& Progress,bool Alive);
    void PresentGuide(class AImpactRig* Rig,bool Down,float Now,float Spray,uint32 Seed) const;
};

USTRUCT()
struct FArenaBotView : public FFastArraySerializerItem
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Location;
    UPROPERTY() float Yaw=0;
    UPROPERTY() bool Down=false;
    UPROPERTY() int32 Life=0;
    UPROPERTY() uint8 Equipped=0;
    UPROPERTY() bool bProtected=false;
    UPROPERTY() FArenaWounds Wounds;
};

USTRUCT()
struct FArenaBotList : public FFastArraySerializer
{
    GENERATED_BODY()
    UPROPERTY() TArray<FArenaBotView> Items;
    UPROPERTY(NotReplicated) TWeakObjectPtr<class AArenaState> Owner;

    int32 Num() const { return Items.Num(); }
    bool IsEmpty() const { return Items.IsEmpty(); }
    bool IsValidIndex(int32 Index) const { return Items.IsValidIndex(Index); }
    FArenaBotView& operator[](int32 Index) { return Items[Index]; }
    const FArenaBotView& operator[](int32 Index) const { return Items[Index]; }
    void Reset() { if(!Items.IsEmpty()){ Items.Reset(); MarkArrayDirty(); } }
    void SetNum(int32 Count) { if(Items.Num()!=Count){ Items.SetNum(Count); MarkArrayDirty(); } }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FArenaBotView, FArenaBotList>(Items, DeltaParms, *this);
    }
    void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);
    void PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize);
    void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize);
};
template<> struct TStructOpsTypeTraits<FArenaBotList> : public TStructOpsTypeTraitsBase2<FArenaBotList>
{
    enum { WithNetDeltaSerializer = true };
};

USTRUCT()
struct FArenaFlag
{
    GENERATED_BODY()
    UPROPERTY() int32 Carrier=-1;
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() float ReturnAt=0;
    UPROPERTY() FVector Capture=FVector::ZeroVector;
    bool Home() const {return Carrier<0 && ReturnAt==0;}
};

USTRUCT(BlueprintType)
struct MODARENA_API FArenaRules
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Switches=0;
    UPROPERTY(BlueprintReadOnly) FString Digest;
    enum ESwitch : int32 { LowGravity=1, DoubleJump=2, RocketJump=4, Penetration=8 };
    float EffectiveGravity() const {return (Switches&LowGravity)?Gravity*.55f:Gravity;}
    UPROPERTY(BlueprintReadOnly) FString Title=TEXT("FOUNDRY");
    UPROPERTY(BlueprintReadOnly) float Speed=820;
    UPROPERTY(BlueprintReadOnly) float Gravity=2.05f;
    UPROPERTY(BlueprintReadOnly) float JumpSpeed=690;
    UPROPERTY(BlueprintReadOnly) float AirAccel=1.4f;
    UPROPERTY(BlueprintReadOnly) float GroundAccel=11;
    UPROPERTY(BlueprintReadOnly) float Friction=6;
    UPROPERTY(BlueprintReadOnly) float Fov=106;
    UPROPERTY(BlueprintReadOnly) float Spray=2;
    UPROPERTY(BlueprintReadOnly) int32 Goal=12;
    UPROPERTY(BlueprintReadOnly) float BotDelay=2.2f;
    // Replicated with Rules on travel. A recipe filters the stock slots, never reindexes them.
    static constexpr int32 FullCatalog=(1<<9)-1;
    UPROPERTY(BlueprintReadOnly) int32 CatalogMask=FullCatalog;
    UPROPERTY(BlueprintReadOnly) FString CatalogArt;
    // Local prediction and authority read the same approved action intervals.
    UPROPERTY(BlueprintReadOnly) TArray<int32> IntervalsMS;
    // Server-local input to pickup grants and refill scheduling. Never replicated.
    ArenaResources::FPolicy Resources;
    bool AllowsSlot(int32 Slot) const {return Slot>=0 && Slot<9 && (CatalogMask&(1<<Slot))!=0;}
    bool Load(const FString& Profile,FString* OutCommunityPin=nullptr,FArenaCommunityPlan* OutPlan=nullptr);
};

USTRUCT()
struct FArenaReturnVote
{
    GENERATED_BODY()
    UPROPERTY() int32 Serial=0;
    UPROPERTY() TArray<int32> Yes;
    UPROPERTY() int32 Required=0;
    UPROPERTY() double Deadline=0;
    UPROPERTY() FString Message;
    bool Active() const { return Required>0; }
    int32 Seconds(double Now) const { return FMath::Clamp(FMath::CeilToInt(Deadline-Now),0,15); }
    FString Caption(double Now,int32 PlayerId) const;
};

UCLASS()
class MODARENA_API AArenaState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(ReplicatedUsing=OnRep_Flow,BlueprintReadOnly,Category="Lifecycle") FArenaFlowState Flow;
    UPROPERTY(BlueprintAssignable,Category="Lifecycle") FArenaPhaseChanged PhaseChanged;
    UFUNCTION(BlueprintPure,Category="Lifecycle") int32 PhaseSecondsLeft() const;
    UFUNCTION() void OnRep_Flow();
    UPROPERTY(Replicated,BlueprintReadOnly) FArenaRules Rules;
    UPROPERTY(Replicated,BlueprintReadOnly) FString Layout=TEXT("Foundry");
    UPROPERTY(Replicated,BlueprintReadOnly) bool FreeRun=false;
    UPROPERTY(Replicated,BlueprintReadOnly) float Elapsed=0;
    UPROPERTY(Replicated) bool bLobbyOpen=false;
    UPROPERTY(Replicated) bool bFromLobby=false;
    UPROPERTY(Replicated) bool bHumansOnly=false;
    UPROPERTY(Replicated) bool bRunnerDeathmatch=false;
    UPROPERTY(Replicated) FArenaReturnVote ReturnVote;
    UPROPERTY(Replicated) int32 BotSlots=4;
    UPROPERTY(Replicated) float Warmup=0;
    UPROPERTY(Replicated) int32 Winner=-1;
    // Keep bot entries separate from connected player slots. X = frags, Y = deaths.
    UPROPERTY(Replicated) TArray<FIntPoint> BotCards;
    static int32 BotId(int32 Index){return MAX_int32-Index;}
    UPROPERTY(Replicated) int32 RoundNumber=1;
    UPROPERTY(Replicated) int32 TimeLimit=0;
    UFUNCTION(BlueprintPure,Category="Match") int32 SecondsLeft() const;
    UPROPERTY(Replicated,BlueprintReadOnly,Category="Match") FArenaAnnouncementList Announcements;
    int32 LastAnnouncement=0;
    void Announce(FName Kind,int32 PlayerId=-1,int32 Detail=-1,const FString& Weapon=FString());
    UPROPERTY(Replicated) bool Overtime=false;
    UPROPERTY(Replicated) FString Playlist=TEXT("DM");
    UPROPERTY(Replicated) FIntPoint TeamScores=FIntPoint::ZeroValue;
    UPROPERTY(ReplicatedUsing=OnFlags) TArray<FArenaFlag> Flags;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Banners;
    UFUNCTION() void OnFlags();
    bool TeamGame() const {return Playlist=="SALTRUN" || Playlist=="CTF" || Playlist=="TDM" || FreezeGame();}
    bool FreezeGame() const {return Playlist=="FREEZE" || Playlist=="INSTAFREEZE";}
    bool BeamGame() const {return Playlist=="INSTAGIB" || Playlist=="INSTAFREEZE";}
    UPROPERTY(ReplicatedUsing=OnSnapshots) bool PickupAvailable=true;
    UPROPERTY(Replicated) FString Notice;
    UPROPERTY() TObjectPtr<class AImpactRig> Window;
    UPROPERTY(ReplicatedUsing=OnPane) bool PaneBroken=false;
    UFUNCTION() void OnPane();
    void InstallPane();
    UPROPERTY(ReplicatedUsing=OnRoomReady) bool Ready=false;
    UPROPERTY(Replicated) FArenaBotList Snapshot;
    UPROPERTY(Replicated) FArenaOrbList OrbPositions;
    UPROPERTY() TArray<TObjectPtr<class AImpactRig>> RemoteBots;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RemoteOrbs;
    UPROPERTY(Transient) TArray<TObjectPtr<class USoundWaveProcedural>> CueWavePool;
    int32 CueWaveCursor=0;
    bool bOrbsDirty=false;
    void SyncRemoteOrbs(int32 ExpectedCount=-1);
    void TickRemoteOrbs();
    TArray<int32> Lives;
    // Local presentation only. Neither queue owns a live participant.
    TArray<TWeakObjectPtr<AImpactRig>> Remains,LooseCuts;
    static constexpr float RemainsSeconds=30.f;
    static constexpr int32 RemainsLimit=8;
    static void RetireDebris(AImpactRig* Rig);
    static AImpactRig* NextBotRig(AImpactRig* Rig);
    UFUNCTION() void OnRoomReady();
    UFUNCTION() void OnSnapshots();
    UFUNCTION(NetMulticast,Unreliable) void Impact(int32 Id,int32 Life,FName Bone,FVector_NetQuantize10 Point,FVector_NetQuantizeNormal Normal,uint32 Sequence);
    AArenaState();
    virtual void BuildGeometry();
    bool BuildFortress();
    void AddOpponent(FVector Start);
    TArray<FVector> Opponents, Pads;
    FVector Spawn=FVector(-1060,0,92);
    UStaticMeshComponent* Panel(FVector At,FVector Size,FLinearColor Tint,float Glow=0,bool Solid=true);
    UPROPERTY() TObjectPtr<UStaticMesh> Block;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> Alloy;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> HealthItem;
    void DressArena();
    void BuildHealthItem();
    void BuildPumpHouse();
    void BuildSpillway();
    void BuildSaltworks();
    void LoadEnvironment();
    UStaticMeshComponent* Surface(FVector At,FVector Size,FLinearColor Tint,int32 Kind,bool Solid=true);
    UStaticMeshComponent* Boulder(FVector At,FVector Size,FRotator Rotation,FLinearColor Tint);
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Surfaces;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Crags;
    UPROPERTY(Transient) TMap<uint64,TObjectPtr<class UMaterialInstanceDynamic>> MapMaterials;
    UPROPERTY(Transient) TMap<uint64,TObjectPtr<class UInstancedStaticMeshComponent>> MapBatches;
    bool bBuildingMap=false;
    class UMaterialInstanceDynamic* SharedMaterial(UMaterialInterface* Base,FLinearColor Tint,float Glow,float Rough,float Wetness=-1.f);
    void BatchStatic(FVector At,FVector Size,FLinearColor Tint,float Glow=0,FRotator Rot=FRotator::ZeroRotator,UStaticMesh* CustomMesh=nullptr,int32 SurfaceKind=-1);
    int32 RockID=0, SolidSurfaceID=0, SolidPanelID=0;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class MODARENA_API UArenaMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual void CalcVelocity(float Dt,float Friction,bool bFluid,float Brake) override;
    static FVector Accelerate(FVector V,FVector Wish,bool Ground,float Dt,const FArenaRules& Rules,FVector* Mean=nullptr,float Pace=1.f);
private:
    virtual void MaintainHorizontalGroundVelocity() override;
    FVector PlannedMean=FVector::ZeroVector, PlannedEnd=FVector::ZeroVector;
    bool bGroundStep=false;
};


UCLASS()
class MODARENA_API AArenaRunner : public ACharacter
{
    GENERATED_BODY()
public:
    AArenaRunner(const FObjectInitializer& Init);
    virtual float MovementScale() const {return 1.f;}
    virtual void Tick(float Delta) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<class UCameraComponent> Eyes;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Health=100;
    // The server chooses the opponent. Keep possession and input on the eliminated pawn.
    UPROPERTY(Replicated) TObjectPtr<AArenaRunner> RespawnFocus;
    bool bFollowingFrag=false;
    UPROPERTY(Replicated) double FallExpires=0;
    UPROPERTY(Replicated) FVector_NetQuantizeNormal FallDirection=FVector::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<AImpactRig> FallRig;
    UPROPERTY(Replicated) FArenaWounds Wounds;
    TWeakObjectPtr<AImpactRig> WoundRig;
    TWeakObjectPtr<AImpactRig> ArenaStains;
    uint16 SeenLife=0,SeenHit=0;
    uint8 VisibleWounds=0;
    int32 WoundProgress=0;
    void ResetWounds();
    void RegisterWound(const FHitResult& Contact,int32 Amount,bool Heavy,bool Burst,float Now);
    void UpdateWounds(const AArenaState* State);
    double PresentedFall=0;
    bool bHiddenForFall=false;
    TOptional<ECollisionEnabled::Type> LiveCollision;
    void SetOutCollision(bool Out);
    void UpdateFall(const AArenaState* State);
    void ClearFall();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool CanFollowFrag(const AArenaRunner* Target,const AArenaState* State) const;
    void UpdateRespawnView(APlayerController* PC,const AArenaState* State);
    virtual void CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) override;
    UPROPERTY(ReplicatedUsing=RefreshFrost) bool Frozen=false;
    UPROPERTY(ReplicatedUsing=RefreshFrost) bool IceBroken=false;
    FVector FreezePush=FVector::ZeroVector;
    int32 IceSequence=0;
    int32 LastIceSeed=0;
    int32 LocalShatters=0;
    TWeakObjectPtr<AImpactRig> LastIceRig;
    UFUNCTION(NetMulticast,Reliable) void BreakEffect(FVector_NetQuantize10 Center,FVector_NetQuantizeNormal Direction,int32 Seed);
    void ScatterFrozenBody(const FVector& Center,const FVector& Direction,int32 Seed);
    UPROPERTY(Replicated) uint8 Thaw=0;
    float ThawSeconds=0, Shield=0;
    // Authority tests the actual timers. The compact replicated value is HUD-only.
    UPROPERTY(Replicated) uint8 ProtectionTenths=0;
    bool ProtectedNow() const { return Grace>0 || Shield>0; }
    void UpdateProtectionCue(){
        ProtectionTenths=(Health<=0 || Frozen)?0:uint8(FMath::Clamp(FMath::CeilToInt(FMath::Max(Grace,Shield)*10.f),0,10));
    }
    UFUNCTION() void RefreshFrost();
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Frost;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION(Server,Reliable) void ServerPulse(bool Heavy);
    AArenaPlayer* Scorecard() const { return GetPlayerState<AArenaPlayer>(); }
    UFUNCTION(Client,Reliable) void Feedback(uint8 Kind);
    struct FDamageArc { FVector Origin=FVector::ZeroVector; float Age=0.f; float Duration=.95f; float Strength=1.f; };
    TArray<FDamageArc> DamageArcs;
    UFUNCTION(Client,Unreliable) void ClientHitDirection(FVector_NetQuantize10 SourceLocation,uint8 Intensity);
    float PadDelay=0, Respawn=0, JumpQueue=0, CueTime=0;
    int32 Slot=0;
    float Grace=0;
    bool bReportedRoomAction=false;
    bool bProofAck=false, bSawOrb=false, bSawSnapshot=false;
    void ApplyJumpInput(float Dt,bool Pressed,bool Held);
    void ObserveJumpProof(float Dt,bool Local);
    int32 ProofJumps=0,ProofPresses=0;
    float JumpTestTime=0;
    bool bProofLanded=false;
    UFUNCTION(Server,Reliable) void ServerReturnProof();
    UFUNCTION(Server,Reliable) void ServerProofAck();
    uint8 Cue=0;
    float SupplyCue=0, DamageCue=0, FragCue=0;
    bool SupportsLocalSession() const;
    bool bSessionMenu=false;
    int32 LocalPort=17866;
    struct FListing {
        int32 Port=0;
        FString Map,Profile,Mode,Score,Population,Problem,Hash;
        int32 Mask=0;
    };
    TArray<FListing> Listings;
    float NextRefresh=0;
    int32 ChosenPort=0;
    void RefreshListings();
    bool WatchListing(APlayerController* Controller);
    bool bListingMissing=false,bListingRestored=false;
    const FListing* SelectedListing() const;
    void LocalAction(int32 Row, int32 Step);
    void CheckLocalSession(float Dt);
    bool bSessionTest=false;
    bool bMenu=false, bContrast=false, bReduced=false, bStableView=false;
    ArenaAim::FFocus WeaponFocus;
    bool bContrastReticle=false;
    float Volume=.8f;
    int32 MenuRow=0, ChoiceMap=0, ChoiceRules=0, ChoiceMode=0;
    FString MenuPlaylist() const;
    int32 ResultsRow=0, ResultsPage=0;
    bool bResultsFocus=false;
    bool ResultsInput(APlayerController* PC,const AArenaState* State);
    void UpdateViewModel(const AArenaState* State,float Dt);
    TSharedPtr<struct FArenaViewModel> ViewModel;
    void CheckRoomClient(float Dt,AArenaState* S);
#if WITH_EDITOR
    void CheckPartyClient(float Dt,AArenaState* S);
    void CheckHostTools(float Dt,AArenaState* S);
    void CheckListenRivals(float Dt,AArenaState* S);
    void CheckReturnVote(float Dt,AArenaState* S);
    void CheckDedicatedReplay(float Dt,AArenaState* S);
#endif
    bool PendingRoomChanges() const;
    void ApplyRoomChanges();
    void ReopenHostedRoom();
    UFUNCTION(Server,Reliable) void ServerReturnVote(int32 Serial,bool bStart,bool bYes);
    int32 ChoiceBots=4;
    bool bRelayCrew=false;
    bool bSaltSeries=false;
    FArenaBindings Bindings,BindDraft;
    FKey AwaitBinding;
    FString SlotHint(int32 Index) const;
    FString MovementHint() const;
    void Rematch();
    FString LobbyOptions(bool Host,bool Free) const;
    void OpenFrontPage(int Page);
    TSharedPtr<struct FModBrowser> ModBrowser;
    int32 ModIndex=0;
    void ReturnToLobby();
    void LaunchMatch(bool Host,bool Free=false);
    // Conversions can own a modal surface before shortcuts, or suppress only gameplay after them.
    virtual bool ConversionInput(APlayerController* PC,AArenaState* State){return false;}
    virtual bool ConsumePlayInput(APlayerController* PC,AArenaState* State){return false;}
    bool FrontInput(APlayerController* PC,AArenaState* State);
    void FrontAction(int Row,int Direction);
    void SetFrontFocus(bool Show);
    UFUNCTION(Server,Reliable) void ServerLobbyAction();
    UFUNCTION(Client,Reliable) void ClientCheckRoomProfile(FGuid Request,const FString& Profile,const FString& Digest);
    UFUNCTION(Server,Reliable) void ServerRoomProfileReply(FGuid Request,bool bAvailable);
    FString ChoiceCommunity;
    FGuid RoomCheck;
    FString ProposedRoom,ProposedDigest;
    TArray<TWeakObjectPtr<AArenaRunner>> RoomGuests,AwaitingProfiles;
    FTimerHandle RoomCheckExpiry;
    void FinishRoomCheck(bool bAccepted);
    void RestoreLobbySettings();
    void RememberLobbySettings();
    int32 FrontRow=0, FrontPage=0, GoalChoice=0, TimeChoice=2;
    bool bFrontFocus=false, bFrontTravel=false;
    int32 DressedTeam=-2,DressedStyle=-2;
    FString FrontNotice;
    bool bTypingFrontText=false;
    FString FrontTextDraft;
    ArenaIdentity::FProfile ProfileDraft;
    float TravelAge=0;
    bool bSwitchMenu=false;
    int32 ChoiceBits=0;
    void ToggleMenu();
    void MenuInput(APlayerController* PC);
    static void ApplyGraphics(bool Competitive);
    bool bCompetitive=false;
    int32 EffectsPreset=1;
    int32 GorePreset=2; // 0=Off, 1=Reduced, 2=Default, 3=Excessive
    FVector2D MenuMouse=FVector2D::ZeroVector;
    void SelectMenu(int32 Row,int32 Step=1);
    void SaveSettings();
    void Travel(FString Map,FString Profile,bool Practice,bool Lab=false);
    float Flash=0, Confirm=0, Hurt=0, NextPulse=0, LastAccepted=-1;
    float LocalPulsePeriod=.67f;
    bool bSettingsLoaded=false;
    float EffectScale(float Default) const;
    bool bPractice=false;
    bool bFieldCamera=false, bCleanView=false, bInvertPitch=false;
    float FootstepStride=0.f;
    uint8 FootstepCount=0;
    bool bWasFalling=false;
    float LookScale=1.7f, PlayerFov=0, SettingsTimer=0;
    void SetFieldCamera(bool Enabled);
    void LoadViewSettings(bool Test);
};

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

UCLASS(Blueprintable)
class MODARENA_API AArenaMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArenaMode();
#if WITH_EDITOR
    void RecordReviewCue(uint8 Kind,float Volume);
    void MixReviewSamples(TConstArrayView<int16> Samples,float Gain);
#endif
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Lifecycle") TArray<FArenaPhase> Lifecycle;
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category="Lifecycle") bool SignalPhase(FName Event);
    UFUNCTION(BlueprintImplementableEvent,Category="Lifecycle") void OnPhaseEntered(const FArenaFlowState& State);
    UFUNCTION(BlueprintImplementableEvent,Category="Lifecycle") void OnRosterChanged(int32 Count,bool Joined);
    virtual void PhaseEntered(const FArenaFlowState& State) {}
    virtual void RosterChanged() {}
protected:
    void AdvanceLifecycle(double Now);
    virtual bool SuspendRound() {return false;}
    void ResumePhaseClock(double Pause){FlowMachine.ResumeAfter(Pause);Match->Flow=FlowMachine.Current();}
private:
#if WITH_EDITOR
    friend class FArenaBlueprintLifecycleTest;
    friend class FSaltSeatAdmissionTest;
    friend class FSaltSeriesTest;
#endif
    void StartLifecycle();
    void BeginLobbyGame();
    void CheckLobby(float Dt);
    void NotifyRosterChange(bool Joined);
    // Freeze the exact recipe used at world creation for all incoming peers.
    bool bCommunityRequested=false;
    FString ActiveCommunityPin;
    FArenaCommunityPlan ActiveCommunityPlan;
    bool bReportedWin=false;
    void PublishPhase();
    FArenaLifecycle FlowMachine;
    bool bPublishingPhase=false;
public:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual int32 DefaultSwitches() const { return 0; }
    virtual void ConfigureMatch();
    virtual void AdvanceMode(float Dt) {}
    virtual void ResetModeEffects(AArenaRunner* Player,bool Spawning) {}
    virtual int32 FilterDamage(AArenaRunner* Player,int32 Damage) {return Damage;}
    virtual bool PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim){return false;}
    virtual void AlternateContact(AArenaRunner* Player,AArenaRunner* Target) {}
    virtual bool AllowRespawn() const {return true;}
    virtual bool AllowContact(AArenaRunner* Player) const {return true;}
    virtual bool UseAlternateStart(AArenaRunner* Player,FVector& Location) const {return false;}
    virtual int32 PlayerContact(AArenaRunner* Player,bool Heavy) const {return Heavy?105:36;}
    virtual bool CanCross(AArenaRunner* Player) const {return Match && (Match->Rules.Switches&FArenaRules::Penetration);}
    void UpdateTeamBots(float Dt);
    TSharedPtr<struct FArenaTeamBotSession> TeamBots;
    void FreezeRunner(AArenaRunner* Victim,AArenaRunner* Source);
    void BreakIce(AArenaRunner* Victim);
    void UpdateFrozen(float Dt);
    void TestIceRound(AArenaRunner* A,AArenaRunner* B,AArenaRunner* C);
    void UpdateObjectives(float Dt);
    void ReleaseFlags(int32 PlayerId,bool bReturn);
    void ScoreTeam(AArenaRunner* Player);
    void ReturnFlag(int32 Team);
    virtual bool CheckTeamRules(AArenaRunner* A,AArenaRunner* B);
    TSharedPtr<struct FFortressMap> Fortress;
    FVector HomeFlags[2], CaptureZones[2];
    float CaptureRange[2]={130,130};
    void BeginStats();
    void Heartbeat(float Dt,bool bClose=false);
    float ListingTime=0;
    int32 ListingPort=0,ListingLimit=0;
    void Record(const TCHAR* Event,AArenaRunner* Player=nullptr,int32 Value=0,int32 ActorId=-1);
    TSharedPtr<struct FArenaStatsWriter> StatsWriter;
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* PC) override;
    virtual void Logout(AController* Exiting) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayerController,const FUniqueNetIdRepl& UniqueId,const FString& Options,const FString& Portal) override;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& ID,FString& ErrorMessage) override;
    void ToggleDedicatedReady(AArenaRunner* Player);
    void TickDedicatedLobby(float Dt);
    bool ReloadDedicatedRoom();
#if WITH_EDITOR
    void CheckDedicatedReplay(float Dt);
    void CheckDeadline(const FString& Case);
    void CheckMatchClock(float Dt);
    void CheckMatchFeed(float Dt);
#endif
    void ReadHostedSettings();
    void CheckHostedCountdown();
    void UpdateReturnVote(AArenaRunner* Voter=nullptr,int32 Serial=0,bool bStart=false,bool bYes=false);
    TArray<TWeakObjectPtr<AArenaRunner>> ReturnRoster;
    int32 HostedCountdownCount=0;
    void TryBeginHostedGame(AArenaRunner* Host);
    virtual void AddRunner(APlayerController* PC);
    virtual int32 RestoreSeat(AArenaRunner* Player){return INDEX_NONE;}
    void TogglePracticeDifficulty();
    FString PracticeDifficultyLabel() const;
    float GuidePace() const {return bHard?490.f:365.f;}
    void ResetRunner(AArenaRunner* Player);
    void HurtPlayer(AArenaRunner* Player,int32 Amount,AArenaRunner* Attacker=nullptr,const FHitResult* Contact=nullptr,bool Heavy=false,bool Burst=false);
    void Award(AArenaRunner* Player,int32 Victim=-1);
    void ResolveDeadline(int32 Scorer=-1);
    virtual int32 PointsForFrag(AArenaRunner* Player) const { return 1; }
    UPROPERTY() TArray<TObjectPtr<AArenaRunner>> Players;
    bool bNetProof=false, bStress=false;
    float ProofTime=0, ProofStart=0;
    int32 ProofPhase=0;
    void NetProof(float Dt);
    bool ProtectedGuide(int32 Index) const;
    void BotContact(int32 Index,AArenaRunner* P,int32 Amount,const FHitResult* Contact=nullptr,bool Heavy=false,bool Burst=false);
    void RestartDeathmatch();
    void CheckDeathmatch(AArenaRunner* A,AArenaRunner* B);
    float ResultsDelay=0;
    virtual void RunHandoff();
    void RunRuleCheck(AArenaRunner* A,AArenaRunner* B);
    int32 Departing=-1;
    uint32 Sequence=0;
    float NextSnapshot=0, PaneReset=0;
    void BreakWindow();
    bool ClaimSupply(AArenaRunner* P,FVector Position);
    void Pulse(AArenaRunner* Who,bool Heavy);
    void ResolveCore(ACharacter* Source,bool Heavy,FVector Start,FVector Aim,const FHitResult& Hit,int32 Value=0,bool Announce=true,uint8 Origin=255,bool Burst=false);
    bool CircuitCapacity(uint8 Slot,bool Alternate) const;
    bool PlayCore(ACharacter* Source,uint8 Core,bool Heavy,FVector Start,FVector Aim);
    void TickCores(float Dt);
    void AppendCoreOrbs() const;
    TSharedPtr<struct FArenaCoreSim> CoreSim;
    TSharedPtr<struct FArenaLagComp> LagComp;
    bool TraceArenaPulse(FVector Start,FVector End,ACharacter* Source,FHitResult& Hit);
    bool BoostFromContact(AArenaRunner* Who,const FHitResult& Hit);
    UFUNCTION(BlueprintNativeEvent, Category="Arena") void BuildRoom();
    UFUNCTION(BlueprintNativeEvent, Category="Arena") int32 ImpactDamage(FName Joint,bool Heavy);
    UFUNCTION(BlueprintImplementableEvent, Category="Arena") void OnFrag(int32 NewScore);
    UPROPERTY(EditDefaultsOnly, Category="Arena") TSubclassOf<class AImpactRig> RigClass;
    UPROPERTY(EditDefaultsOnly, Category="Arena") TSubclassOf<AArenaRunner> RunnerClass;
    UFUNCTION(BlueprintImplementableEvent, Category="Arena") void OnRoundComplete();
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AArenaState> Match;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AArenaRunner> Runner;
    UPROPERTY(BlueprintReadOnly) TArray<TObjectPtr<AImpactRig>> Bots;
    UFUNCTION(BlueprintCallable,Category="Arena") void AddOpponent(FVector Start);
    UFUNCTION(BlueprintCallable,Category="Arena") UStaticMeshComponent* Panel(FVector At,FVector Size,FLinearColor Color,float Glow=0,bool Solid=true);
    TArray<FVector> HostedStarts;
    UPROPERTY(BlueprintReadWrite,Category="Arena") TArray<FVector> Pads;
    UPROPERTY(BlueprintReadWrite,Category="Arena") FVector Spawn=FVector(-1060,0,92);
    bool Automated=false;
private:
    friend class UArenaGearPool;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct ArenaHostToolsProof::FJourney;
#endif
    enum class EIntent : uint8 { Patrol, Pursue, Cover, Recover, Escape };
    struct FBot {
        int HP=100;
        float Respawn=0, Next=0;
        int32 Life=0;
        EIntent Intent=EIntent::Patrol;
        FVector Last=FVector::ZeroVector, Goal=FVector::ZeroVector;
        FVector WatchGoal=FVector::ZeroVector;
        float Excursion=0;
        float Think=0, Watch=0, Lost=0, Pad=0, Escape=0, Retry=0, Unreachable=0;
        int32 Waypoint=0, Recoveries=0, Pickups=0;
        bool Sees=false, FollowUp=false;
        FVector LastSeen=FVector::ZeroVector;
        float Reposition=0;
        int32 StepSide=0;
        FArenaGearState Bag;
        FArenaBotSupply Supply;
        float Grace=0;
        FArenaWounds Wounds;
        int32 WoundProgress=0;
        FArenaBotAim Aim;
    };
    UPROPERTY() TArray<TObjectPtr<ACharacter>> Guides;
    bool bFxTest=false,bSwitchTest=false;
    void RunSwitchTest(float Dt);
    int32 FXComponents=0;
    void RunFxTest(float Dt);
    void ReviewDeathmatch();
    bool bDMReview=false;
#if WITH_EDITOR
    bool bCueReview=false;
    int32 CueSeen=0;
    TArray<int16> CueAudio;
    void ReviewCombat(float Dt);
#endif
    bool bBotTest=false, bHard=false, bBotMatch=false, bMenuTest=false;
    int32 BotPickups=0,BotRecoveries=0;
    float StuckTime=0;
    void RunBotMatch(float Dt);
    void RunMenuTest(float Dt);
    void UpdateHost(float Dt);
    float HostCheck=0, HostLimit=0, ResultsTime=0;
    FString StopMarker;
    int32 Seed=7919;
    FRandomStream Decisions;
    bool UseDuelAI() const;
    void SetupGuide(int32 Index);
    bool Steer(int32 Index,AArenaRunner* Target,float Dt);
    void RunBotTest(float Dt);
#if WITH_EDITOR
    void CheckBotSupply();
#endif
    void DriveGuide(ACharacter* Guide,FVector Goal,float Dt,FBot& S);
    TArray<FVector> Circuit() const;
    void QueueBotPulse(int32 Index,FVector Start,FVector Velocity);
    struct FOrb {TWeakObjectPtr<UStaticMeshComponent> Visual; FVector Velocity; float TTL; int32 OwnerIndex,OwnerLife; uint32 NetId=0;};
    mutable uint32 NextOrbId=0;
    void SyncOrbsToState() const;
    TArray<FBot> Stats;
    TArray<FOrb> Orbs;
    UPROPERTY() TObjectPtr<class UAnimSequence> Strafe;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> HealthItem;
    void RespawnBot(int32 Index);
    void SimulateBots(float Delta);
    void RunChecks(float Delta);
    void RunCourse(float Delta);
    void RunSaltCourse(float Delta);
    void Survey(float Delta);
    bool CourseTest=false;
    bool PhotoTest=false;
    int32 Leg=0;
    float Lap=0, MaxZ=0;
    int32 CourseFrames=0;
    float PickupTime=0,CheckTime=0;
    int32 Stage=0;
};
