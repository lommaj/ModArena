#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ArenaIdentity.h"
#include "ArenaBindings.h"
#include "ArenaAim.h"
#include "Conversion/CircuitPlay.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaSettingsSubsystem.h"
#include "ArenaReactionNet.h"
#include "ArenaRunner.generated.h"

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
    UPROPERTY(Transient) TObjectPtr<class AImpactRig> FallRig;
    UPROPERTY(Replicated) FArenaWounds Wounds;
    // Hit momentum, after Quake III g_combat.c. Ground friction pauses until
    // KnockUntil so the push is not cancelled at once. Modern Strike instead
    // tags the runner: a short loss of pace that recovers by TagUntil.
    UPROPERTY(Replicated) float KnockUntil=0.f;
    UPROPERTY(Replicated) float TagUntil=0.f;
    UPROPERTY(Replicated) uint8 TagDepth=0;
    bool Knocked(double Now) const {return Now<KnockUntil;}
    float HitPace(double Now) const;
    TWeakObjectPtr<class AImpactRig> WoundRig;
    TWeakObjectPtr<class AImpactRig> ArenaStains;
    uint16 SeenLife=0,SeenHit=0;
    FArenaReactionCursor ReactionCursor;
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
    TWeakObjectPtr<class AImpactRig> LastIceRig;
    UFUNCTION(NetMulticast,Reliable) void BreakEffect(FVector_NetQuantize10 Center,FVector_NetQuantizeNormal Direction,int32 Seed);
    void ScatterFrozenBody(const FVector& Center,const FVector& Direction,int32 Seed);
    UPROPERTY(Replicated) uint8 Thaw=0;
    UPROPERTY(Replicated) bool bGrappling=false;
    UPROPERTY(Replicated) FVector_NetQuantize10 GrappleAnchor=FVector::ZeroVector;
    UPROPERTY(Replicated) FVector_NetQuantizeNormal GrappleNormal=FVector::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> GrappleBeam;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> GrappleAnchorNode;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> GrappleShoes;
    double GrappleLatchTime=0.;
    double GrappleReleasedAt=-1.;
    uint16 GrappleRequest=0;
    bool bLocalGrappleWanted=false;
    UFUNCTION(Server,Reliable) void ServerSetGrapple(bool bAttach,FVector_NetQuantize10 AimOrigin,FVector_NetQuantizeNormal AimDir,bool bVault=false,uint16 Request=0);
    UFUNCTION(Client,Reliable) void ClientGrappleReply(uint16 Request,bool Accepted,FVector_NetQuantize10 Anchor,FVector_NetQuantizeNormal Normal);
    void UpdateGrapple(const AArenaState* State,float Dt);
    void UpdateGrappleVisual(const AArenaState* State);
    void ClearGrappleVisual();
    static FVector ComputeGrappleVelocity(const FVector& CurrentVel,const FVector& RunnerLoc,const FVector& AnchorLoc,float Dt,bool& OutReached);
    float ThawSeconds=0, Shield=0;
    // Authority tests the actual timers. The compact replicated value is HUD-only.
    UPROPERTY(Replicated) uint8 ProtectionTenths=0;
    UPROPERTY(Replicated) float QuadTime=0.f;
    UPROPERTY(Replicated) float HasteTime=0.f;
    UPROPERTY(Replicated) float RegenTime=0.f;
    UPROPERTY(Replicated) float InvisTime=0.f;
    UPROPERTY(Replicated) float BattleSuitTime=0.f;
    UPROPERTY(Replicated) uint32 GuidedMissileId=0;
    float OverhealDecayAccum=0.f;
    float RegenAccum=0.f;
    float TeleportCooldown=0.f;
    float HazardTickAccum=0.f;
    float DodgeCooldownUntil=0.f;
    bool bWallDodgedSinceGround=false;
    int8 LastTapDir=-1;
    double LastTapTime=-10.0;
    int32 KillingSpreeCount=0;
    UFUNCTION(Server,Reliable) void ServerDodge(FVector_NetQuantizeNormal WorldDir);
    UFUNCTION(Server,Reliable) void ServerDetonateGuided();
    bool ProtectedNow() const { return Grace>0 || Shield>0; }
    void UpdateProtectionCue(){
        ProtectionTenths=(Health<=0 || Frozen)?0:uint8(FMath::Clamp(FMath::CeilToInt(FMath::Max(Grace,Shield)*10.f),0,10));
    }
    UFUNCTION() void RefreshFrost();
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Frost;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    // Optional owner feedback correlation only. Never used to authorize a shot.
    UFUNCTION(Server,Reliable) void ServerPulse(bool Heavy,int32 ToolRequest=0,bool bDuetAttemptOdd=false);
    UFUNCTION(Server,Reliable) void ServerCircuitVolley(uint8 WeaponSlot,bool bTight,uint8 Count);
    CircuitPlay::FTriggerState CircuitTrigger;
    AArenaPlayer* Scorecard() const { return GetPlayerState<AArenaPlayer>(); }
    UFUNCTION(Client,Reliable) void Feedback(uint8 Kind);
    UFUNCTION(Client,Unreliable) void ClientMedal(const FString& Title,const FString& Subtitle,uint8 AccentKind);
    UFUNCTION(Server,Reliable) void ServerSendChat(const FString& Message,bool bTeamOnly);
    UFUNCTION(Client,Reliable) void ClientReceiveChat(const FString& Sender,const FString& Message,int32 SenderTeam,bool bTeamOnly);
    bool bTypingChat=false, bChatTeamOnly=false;
    FString ChatDraft;
    float SmoothedFrameMs=16.67f;
    void AddCameraShake(float Amount);
    FString MedalTitle, MedalSub;
    float MedalTime=0.f;
    uint8 MedalAccent=0;
    uint8 HitMarkerTier=0; // 0=normal white, 1=headshot gold, 2=frag crimson
    float HitMarkerTime=0.f;
    float ShakeTrauma=0.f, ShakePhase=0.f;
    float RecoilPitch=0.f, RecoilPitchVel=0.f;
    double LastFragServerTime=-100.;
    int32 MultiKillStreak=0;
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
    using FListing = FArenaServerListing;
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
    int32 ReticleStyle=0; // 0=Cross, 1=Dot, 2=Circle+Dot, 3=T-Cross, 4=Chevron
    int32 ReticleColor=0; // 0=Cyan, 1=Green, 2=Yellow, 3=Magenta, 4=White
    bool bShowCGaz=false;
    float Volume=.8f;
    int32 MenuRow=0, ChoiceMap=0, ChoiceRules=0, ChoiceMode=0;
    FString MenuPlaylist() const;
    int32 ResultsRow=0, ResultsPage=0;
    bool bResultsFocus=false;
    bool ResultsInput(APlayerController* PC,const AArenaState* State);
    const UStaticMeshComponent* FiringCollector(uint8 FormId,TOptional<bool> DuetLeft={}) const;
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
    bool bSaltDefusal=false;
    bool bCisternPenetration=true;
    int32 LobbySwitches() const;
    int32 SaltMapChoice=0; // 0=Saltworks Hold, 1=Saltworks Defusal, 2=DustII, 3=Inferno, 4=Nuke, 5=Office Hostage
    FArenaBindings Bindings,BindDraft;
    FArenaGraphicsSettings Graphics,GraphicsDraft;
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
    virtual bool DismissConversionOverlay(APlayerController* PC){return false;}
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
    bool bFaceWasInactive=true;
    FString FrontNotice;
    bool bTypingFrontText=false;
    FString FrontTextDraft;
    void CommitFrontTextDraft(const FString& InText);
    void CancelFrontTextDraft();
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
    uint64 FluxHeavyFrame=MAX_uint64; // Cosmetic prediction only, consumed by the same frame's camera.
    uint64 ChorusBeamFrame=MAX_uint64;
    float LastWarmupSeen=0.f;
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
