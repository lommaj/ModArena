#pragma once
#include "CoreMinimal.h"
#include "../ArenaMode.h"
#include "RelayMode.generated.h"

namespace Relay
{
enum ERole : uint8 { Courier, Warden, Mender, Anchor, Kite, Weaver, Pyro, Spy, Engineer, Count };
// Cosmetic results carry no target identity, location, team or resource totals.
enum class EToolOutcome : uint8 { None, Repair, Resupply, Progress, LevelUp, Barrier, Heal, Overheal, Cure, Debuff };
enum ERefusal : uint8 { NoRefusal, InvalidRole, ReturnToSpawn, NeedFullHealth, CarryingFlag, TeamFull, OutOfReach };
constexpr float Pace[]={1.24f,.91f,1.10f,.86f,.98f,.74f,.94f,1.06f,.96f};
constexpr int32 Hull[]={100,100,100,125,90,150,115,95,100};
constexpr int32 Armor[]={0,35,15,55,10,100,40,10,25};
constexpr float SpinSeconds=.48f;
constexpr float Cooldown=14.f;
constexpr int32 KiteHeadDamage=115;
constexpr int32 SplashDamage(uint8 Role){return Role==Anchor?85:Role==Warden?80:Role==Pyro?65:0;}

// The opening shot requires a continuous hold. Follow-up shots use the
// ordinary weapon deadline, so each elapsed interval recharges the rifle.
struct FKiteCharge
{
    double Started=-1.;
    bool Active() const {return Started>=0.;}
    void Set(bool Held,double Now)
    {
        if(!Held) Started=-1.;
        else if(!Active()) Started=Now;
    }
    bool Ready(double Now,float Period) const {return Active() && Now-Started+.00001>=Period;}
};
}

UCLASS()
class ARelayState : public AArenaState
{
    GENERATED_BODY()
public:
    ARelayState();
    UFUNCTION(NetMulticast,Unreliable) void ShowOrdnance(FVector_NetQuantize At,uint8 Kind,bool bChild);
#if WITH_EDITOR
    virtual void Tick(float Dt) override;
#endif
};

UCLASS()
class ARelayRunner : public AArenaRunner
{
    GENERATED_BODY()
public:
    ARelayRunner(const FObjectInitializer& Init):Super(Init){}
    UPROPERTY(Replicated) uint8 RelayRole=Relay::Courier;
    UPROPERTY(Replicated) uint8 RelayWeaponSlot=0;
    UFUNCTION(Server,Reliable) void SelectRole(uint8 Choice);
    UFUNCTION(Server,Reliable) void ServerSelectWeaponSlot(uint8 WeaponSlot);
    int32 MaxHP() const { return RelayRole<Relay::Count?Relay::Hull[RelayRole]:100; }
    int32 MaxArmor() const { return RelayRole<Relay::Count?Relay::Armor[RelayRole]:0; }
    UPROPERTY(Replicated) int32 RelayArmor=0;
    UPROPERTY(Replicated) int32 Magazine=36;
    UPROPERTY(Replicated) int32 Reserve=144;
    UPROPERTY(Replicated) int32 Backup=8;
    UPROPERTY(Replicated) int32 BackupReserve=32;
    UPROPERTY(Replicated) float ReloadEnd=0;
    UPROPERTY(Replicated) float SpinStart=-1;
    UPROPERTY(Replicated) float ScopeStart=-1;
    double SpinRelease=0;
    bool bLocalSpin=false, bLocalScope=false, bHandlingInput=false;
    float SpinFraction() const;
    float FocusFraction() const;
    float CarryScale() const;
    int32 ClipSize() const;
    int32 Loaded() const {return RelayWeaponSlot?Backup:Magazine;}
    int32 Spare() const {return RelayWeaponSlot?BackupReserve:Reserve;}
    int32 AbsorbArmor(int32 Damage);
    void ResetKit();
    bool RefillKit(bool Home);
    void UpdateKit(float Dt);
    void UpdateCrewArt(float Dt);
    TSharedPtr<struct FRelayCrewArt> CrewArt;
    UFUNCTION(Server,Reliable) void ServerReloadKit();
    UFUNCTION(Server,Reliable) void ServerHandling(bool Spin,bool Scope);
    bool CanPredictShot(bool Alternate);
    bool SpendRound(bool Alternate);
    float LoadProgress() const;
    void SampleHandling(bool Spin,bool Scope);
    int32 RifleDamage(bool Head) const;
    void BreakDisguise();
    UFUNCTION(Server,Reliable) void ServerSelectDisguise(uint8 Choice);
    void UpdateFeign(float Dt);
    double ContactStartedAt=-1., LocalContactAt=-1.;
    bool HasContactTool() const {return RelayWeaponSlot==1 && (RelayRole==Relay::Spy || RelayRole==Relay::Mender || RelayRole==Relay::Engineer);}
    float ContactWeight(bool Predicted=false) const;
    float ToolPulse(Relay::EToolOutcome& Out) const;
#if WITH_EDITOR
    // Observe receipt before validation, including deliberately untagged calls.
    int32 ProofToolReplies=0,ProofToolEcho=0;
    uint8 ProofToolResult=0;
    int32 ProofToolSequence() const { return NextToolId; }
#endif
private:
    friend class ARelayMode;
    friend class AArenaRunner;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FRelayToolOutcomesTest;
#endif
    // Separate from predicted motion, the HUD feedback and the world shot.
    void ReportTool(Relay::EToolOutcome Outcome);
    UFUNCTION(Client,Unreliable) void ClientToolOutcome(uint8 Result,int32 Request);
    int32 PredictToolContact();
    bool AwaitingToolOutcome() const;
    int32 NextToolId=0,PendingToolId=0,ReportingToolId=0;
    uint16 PendingToolLife=0;
    uint8 PendingToolRole=Relay::Count;
    Relay::EToolOutcome LastToolOutcome=Relay::EToolOutcome::None;
    double LastToolAt=-1.;
public:
    virtual bool CanJumpInternal_Implementation() const override {return !bFeigning && Super::CanJumpInternal_Implementation();}
    virtual void CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) override;
    TSharedPtr<struct FRelayFeign> FeignView;
    double NextOverhealDecay=0.,NextScanAt=0.,NextMaskAt=0.;
    int32 PendingBuild=INDEX_NONE;
    bool bCancelBuild=false;
    UFUNCTION(Server,Reliable) void ServerBuild(uint8 BuildKind);
    UFUNCTION(Server,Reliable) void ServerDetonatePipes();
    UFUNCTION(Server,Reliable) void ServerPlantDetpack(float FuseSeconds);
    uint8 DetpackFuseIndex=0;
    UFUNCTION(Server,Reliable) void ServerToggleDisguise();
    UFUNCTION(Server,Reliable) void ServerToggleFeign();
    UFUNCTION(Server,Reliable) void ServerPrimeGrenade(bool bStart);
    bool HasSecondaryWeapon() const { return RelayRole!=Relay::Kite; }
    bool GrappleTakesSwapKey(const AArenaState& State) const
    {
        return (State.Rules.Switches&FArenaRules::OffhandGrapple)!=0 && Bindings.Key(EKeys::Q)==EKeys::Q;
    }
    UPROPERTY(Replicated) int32 Metal=200;
    UPROPERTY(Replicated) int32 DisguiseTeam=-1;
    UPROPERTY(Replicated) uint8 DisguiseRole=255;
    UPROPERTY(Replicated) bool bFeigning=false;
    UPROPERTY(Replicated) float SlowUntil=0.f;
    UPROPERTY(Replicated) float InfectedUntil=0.f;
    UPROPERTY(Replicated) float ConcussedUntil=0.f;
    UPROPERTY(Replicated) float PrimeStartedAt=-1.f;
    UPROPERTY(Replicated) uint8 GrenadeStock=4;
    TWeakObjectPtr<ARelayRunner> Infector;
    double NextInfectTick=0.;
    bool bLocalPriming=false;
    int32 VisualDisguiseTeam=-2;
    bool bVisualFeigning=false;
    UFUNCTION(Server,Reliable) void ServerSupport();
    UFUNCTION(Server,Reliable) void ServerSetKiteCharge(bool Held);
    Relay::FKiteCharge LocalKiteCharge,ServerKiteCharge;
    bool bSawKiteInput=false;
    bool bKitePending=false;
    uint8 RotaryStep=0;
    bool SampleKiteCharge(bool Held);
    bool CanFireKite(float Now) const;
    bool AcceptKiteShot(float Now,bool Alternate);
    UFUNCTION(Client,Reliable) void RoleDenied(uint8 Reason);
    UPROPERTY(Replicated) float HasteUntil=0;
    UPROPERTY(Replicated) float BarrierUntil=0;
    UPROPERTY(Replicated) float ReadyAt=0;
    float RailSupportPulse(double ServerNow) const;
private:
    // Only an accepted Engineer cast with the pistol selected can start this light.
    UPROPERTY(Replicated) float RailSupportAt=-1.f;
public:
    UPROPERTY(Replicated) uint8 Barrier=0;
    UPROPERTY(Replicated) float BurningUntil=0;
    TWeakObjectPtr<ARelayRunner> Igniter;
    double NextScorch=0;
    UFUNCTION(NetMulticast,Unreliable) void ShowFlame(FVector_NetQuantize Origin,FVector_NetQuantize End,FVector_NetQuantizeNormal Normal);
    TSharedPtr<struct FRelayFlameView> FlameView;
    void UpdateFlame(const AArenaState* State,float Dt);
    void Extinguish();
    // Local presentation only. Server timers above remain the single source of truth.
    TSharedPtr<struct FRelayWard> WardView;
    float DeniedUntil=0;
    uint8 DeniedReason=Relay::NoRefusal;
    uint8 DeniedRole=Relay::Courier;
    // Local UI state. Role, support and denials still come from the normal RPCs.
    bool bRoleMenu=false, bRoleRelease=false;
    int32 RoleHover=INDEX_NONE, RoleSelected=0, RoleRequest=INDEX_NONE;
    float RolePendingUntil=0;
    bool MiddleOpensRoles() const;
    bool WaitingForRole() const;
    void RoleAction(int32 Action);
    virtual bool ConversionInput(APlayerController* PC,AArenaState* State) override;
    virtual bool ConsumePlayInput(APlayerController*,AArenaState*) override {return bRoleRelease || bCancelBuild;}
#if WITH_EDITOR
    bool FlameContactVisible() const;
    int32 ReviewState=INDEX_NONE;
    void CheckRelayMenu(APlayerController* PC,const AArenaState& State);
    TOptional<FVector2D> ProofPointer;
    FIntPoint ProofViewport=FIntPoint::ZeroValue;
#endif
    bool SupportReady() const;
    float SupportFraction(float Now) const;
    virtual float MovementScale() const override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class ARelayHUD : public AArenaHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void DrawRoles(const ARelayRunner& P,const AArenaState& State);
};

UCLASS()
class ARelayMode : public AArenaMode
{
    GENERATED_BODY()
public:
    ARelayMode();
    bool bFullCrew=false;
    virtual void ConfigureMatch() override;
    int32 StageAttackerTeam(int32 StageIndex) const;
    int32 ActiveStageIndex() const;
    bool GetActiveStageSpawns(int32 Team,TArray<FVector>& OutSpawns) const;
    virtual bool UseAlternateStart(AArenaRunner* Player,FVector& Location) const override;
    virtual void AdvanceMode(float Dt) override;
    virtual bool CheckTeamRules(AArenaRunner* A,AArenaRunner* B) override;
    virtual void ResetModeEffects(AArenaRunner* Player,bool Spawning) override;
    virtual int32 FilterDamage(AArenaRunner* Player,int32 Damage) override;
    virtual void AlternateContact(AArenaRunner* Player,AArenaRunner* Target) override;
    virtual bool PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim) override;
    virtual bool DamageModeActor(AArenaRunner* Attacker,AActor* Target,int32 Damage,const FHitResult& Hit,bool bBurst) override;
    virtual void DamageModeActorsInRadius(FVector Center,double Radius,int32 MaxDmg,ACharacter* InstigatorChar,const AActor* Direct) override;
    virtual int32 PlayerContact(AArenaRunner* Player,bool Heavy) const override;
    void Support(ARelayRunner* Source);
    const ARelayRunner* BotSupportTarget(const ARelayRunner& Source,bool Contact,bool FlagRun) const;
    float Recovery=0;
    void TickBurn(ARelayRunner& Target,double Now);
    void MedicalContact(ARelayRunner* Source,FVector Start,FVector Aim);
    void TickField(ARelayRunner& Target,double Now);
    void TickInfection(ARelayRunner& Target,double Now);
    void EmitFlame(ARelayRunner& Shooter,FVector Start,FVector Aim,int32 Damage,double Range);
#if WITH_EDITOR
    bool CheckCrew(ARelayRunner* First,ARelayRunner* Second);
#endif
};
