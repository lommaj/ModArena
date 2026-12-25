#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ArenaLifecycle.h"
#include "ArenaCommunityPlan.h"
#include "ArenaGear.h"
#include "ArenaBotSupply.h"
#include "ArenaBotAim.h"
#include "ArenaIntervals.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaRunner.h"
#include "Mods/ArenaWeaponPack.h"
#include "ArenaGameMode.generated.h"

namespace ArenaHostToolsProof { struct FJourney; }
namespace ArenaReactionReel { struct FReel; }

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
    virtual int32 FilterDamageHit(AArenaRunner* Player,int32 Damage,bool bHeadshot) {return FilterDamage(Player,Damage);}
    virtual void OnElimination(AArenaRunner* Killer,AArenaRunner* Victim) {}
    virtual bool DamageModeActor(AArenaRunner* Attacker,AActor* Target,int32 Damage,const FHitResult& Hit,bool bBurst) { return false; }
    virtual void DamageModeActorsInRadius(FVector Center,double Radius,int32 MaxDmg,ACharacter* InstigatorChar,const AActor* Direct) {}
    virtual bool PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim){return false;}
    bool LaunchRelayProjectile(AArenaRunner* Player,uint8 Role,bool Heavy,FVector Start,FVector Aim,AActor* Sentry=nullptr);
    virtual void AlternateContact(AArenaRunner* Player,AArenaRunner* Target) {}
    virtual bool AllowRespawn() const {return !(Match && Match->ClanArenaGame());}
    virtual bool AllowContact(AArenaRunner* Player) const {return true;}
    virtual bool UseAlternateStart(AArenaRunner* Player,FVector& Location) const {return false;}
    virtual int32 PlayerContact(AArenaRunner* Player,bool Heavy) const {return Heavy?105:36;}
    virtual bool CanCross(AArenaRunner* Player) const {return Match && (Match->Rules.Switches&FArenaRules::Penetration);}
    void UpdateTeamBots(float Dt);
    void ObserveBotObjective(const TCHAR* Event,int32 ActorId,int32 Value);
    TSharedPtr<struct FArenaTeamBotSession> TeamBots;
    void FreezeRunner(AArenaRunner* Victim,AArenaRunner* Source);
    void BreakIce(AArenaRunner* Victim);
    void UpdateFrozen(float Dt);
    void UpdateClanArena(float Dt);
    void UpdateDomination(float Dt);
    void UpdateHazardsAndTeleporters(float Dt);
    float DominationTickAccum=0.f;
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
    void HurtPlayer(AArenaRunner* Player,int32 Amount,AArenaRunner* Attacker=nullptr,const FHitResult* Contact=nullptr,bool Heavy=false,bool Burst=false,bool PierceArmor=false,
        EArenaFatalSource FatalSource=EArenaFatalSource::Ordinary,bool bSelfBlast=false);
    // Quake III momentum for every contact, or Modern Strike tagging.
    FVector HitMomentum(AArenaRunner* Player,const FHitResult& Contact,int32 Damage,bool Burst);
    void Award(AArenaRunner* Player,int32 Victim=-1);
    void ResolveDeadline(int32 Scorer=-1);
    virtual int32 PointsForFrag(AArenaRunner* Player) const { return 1; }
    UPROPERTY() TArray<TObjectPtr<AArenaRunner>> Players;
    bool bNetProof=false, bStress=false;
    float ProofTime=0, ProofStart=0;
    int32 ProofPhase=0;
    void NetProof(float Dt);
    bool ProtectedGuide(int32 Index) const;
    void BotContact(int32 Index,AArenaRunner* P,int32 Amount,const FHitResult* Contact=nullptr,bool Heavy=false,bool Burst=false,
        EArenaFatalSource FatalSource=EArenaFatalSource::Ordinary);
    void RestartDeathmatch();
    void CheckDeathmatch(AArenaRunner* A,AArenaRunner* B);
    float ResultsDelay=0;
    virtual void RunHandoff();
    void RunRuleCheck(AArenaRunner* A,AArenaRunner* B);
    int32 Departing=-1;
    bool bFirstBloodAwarded=false;
    uint32 Sequence=0;
    float NextSnapshot=0, PaneReset=0;
    void BreakWindow();
    bool ClaimSupply(AArenaRunner* P,FVector Position);
    void Pulse(AArenaRunner* Who,bool Heavy);
    void ResolveCore(ACharacter* Source,bool Heavy,FVector Start,FVector Aim,const FHitResult& Hit,int32 Value=0,bool Announce=true,uint8 Origin=255,bool Burst=false,bool Draw=true,bool AllowHeadshot=true,
        EArenaFatalSource FatalSource=EArenaFatalSource::Ordinary);
    bool CircuitCapacity(uint8 Slot,bool Alternate) const;
    bool PlayCore(ACharacter* Source,uint8 Core,bool Heavy,FVector Start,FVector Aim);
    bool DetonateGuidedMissile(AArenaRunner* Hero);
    bool InterceptGuidedMissile(ACharacter* Who,FVector From,FVector To);
    bool PlayCircuitVolley(AArenaRunner* Who,uint8 Slot,bool bTight,uint8 Count,FVector Start,FVector Aim);
    void TickCores(float Dt);
    void AppendCoreOrbs() const;
    TSharedPtr<struct FArenaCoreSim> CoreSim;
    TSharedPtr<struct FArenaLagComp> LagComp;
    FArenaWeaponPack ActiveWeaponPack;
    bool LoadWeaponPack(const FString& FileOrJson, FString& OutError);
    void UnloadWeaponPack() { ActiveWeaponPack.Reset(); }
    bool TraceArenaPulse(FVector Start,FVector End,ACharacter* Source,FHitResult& Hit,const AActor* Ignore=nullptr);
    int32 TraceRailBeam(FVector Start,FVector End,ACharacter* Source,TArray<FHitResult>& OutHits,bool& OutBrokeWindow);
    bool BoostFromContact(AArenaRunner* Who,const FHitResult& Hit);
    bool BoostFromBlast(AArenaRunner* Who,FVector Center);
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
    TArray<TWeakObjectPtr<class ANavLinkProxy>> JumpPadNavLinks;
    UPROPERTY(BlueprintReadWrite,Category="Arena") FVector Spawn=FVector(-1060,0,92);
    bool Automated=false;
private:
    friend class UArenaGearPool;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct ArenaHostToolsProof::FJourney;
#endif
#if WITH_EDITOR
    friend struct ArenaReactionReel::FReel;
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
        float KnockUntil=0.f;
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
