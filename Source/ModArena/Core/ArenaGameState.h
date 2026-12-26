#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ArenaLifecycle.h"
#include "Core/ArenaPlaylistRules.h"
#include "Core/ArenaRules.h"
#include "ArenaLanDiscovery.h"
#include "ArenaGameState.generated.h"

UCLASS()
class MODARENA_API AArenaState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(ReplicatedUsing=OnRep_Flow,BlueprintReadOnly,Category="Lifecycle") FArenaFlowState Flow;
    UPROPERTY(Replicated,BlueprintReadOnly,Category="Lifecycle") EArenaMatchPhase MatchPhase=EArenaMatchPhase::Lobby;
    UPROPERTY(Replicated,BlueprintReadOnly,Category="Lifecycle") double MatchClockStart=0.;
    UFUNCTION(BlueprintPure,Category="Lifecycle") EArenaMatchPhase ComputeMatchPhase() const;
    void SyncMatchPhase();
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
    bool HasDeployedBeacon(int32 SourceId) const;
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
    UPROPERTY(ReplicatedUsing=OnControlPoints) TArray<FArenaControlPoint> ControlPoints;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ControlBeacons;
    UFUNCTION() void OnControlPoints();
    const FArenaPlaylistDescriptor& PlaylistRules() const { return FArenaPlaylistDescriptor::FromName(Playlist); }
    bool TeamGame() const { return PlaylistRules().IsTeamPlaylist(); }
    bool CaptureGame() const { return PlaylistRules().IsCapturePlaylist(); }
    bool FreezeGame() const { return PlaylistRules().IsFreezePlaylist(); }
    bool BeamGame() const { return PlaylistRules().IsBeamPlaylist(); }
    bool DuelGame() const { return PlaylistRules().IsDuelPlaylist(); }
    bool ClanArenaGame() const { return PlaylistRules().IsClanArenaPlaylist(); }
    bool DominationGame() const { return PlaylistRules().IsDominationPlaylist(); }
    bool AttackDefendGame() const { return PlaylistRules().IsAttackDefendPlaylist(); }
    UPROPERTY(ReplicatedUsing=OnSnapshots) bool PickupAvailable=true;
    UPROPERTY(Replicated) FString Notice;
    UPROPERTY() TObjectPtr<class AImpactRig> Window;
    UPROPERTY(ReplicatedUsing=OnPane) bool PaneBroken=false;
    UFUNCTION() void OnPane();
    void InstallPane();
    UPROPERTY(ReplicatedUsing=OnRoomReady) bool Ready=false;
    UPROPERTY(Replicated) FArenaBotList Snapshot;
    UPROPERTY(Replicated) FArenaOrbList OrbPositions;
    UPROPERTY(Replicated) TArray<FVector_NetQuantize10> DroppedEnforcers;
    UPROPERTY() TArray<TObjectPtr<class AImpactRig>> RemoteBots;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RemoteOrbs;
    UPROPERTY(Transient) TArray<TObjectPtr<class USoundWaveProcedural>> CueWavePool;
    int32 CueWaveCursor=0;
    TSharedPtr<struct FArenaRemoteFlights> RemoteFlights;
    void SyncRemoteOrbs();
    void TickRemoteOrbs();
    TArray<int32> Lives;
    // Local presentation only. Neither queue owns a live participant.
    TArray<TWeakObjectPtr<AImpactRig>> Remains,LooseCuts;
    // A fall is interactive locally even before its owner respawns.
    struct FLocalFall {
        TWeakObjectPtr<AImpactRig> Rig;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Flights;
    };
    TArray<FLocalFall> ActiveFalls;
    void TraceRemains(const FVector& Start,const FVector& End,UStaticMeshComponent* Flight=nullptr,float Force=1.f);
    static constexpr float RemainsSeconds=30.f;
    static constexpr int32 RemainsLimit=8;
    static void RetireDebris(AImpactRig* Rig);
    static AImpactRig* NextBotRig(AImpactRig* Rig);
    UFUNCTION() void OnRoomReady();
    UFUNCTION() void OnSnapshots();
    UFUNCTION(NetMulticast,Unreliable) void Impact(int32 Id,int32 Life,FName Bone,FVector_NetQuantize10 Point,FVector_NetQuantizeNormal Normal,uint32 Sequence);
    UFUNCTION(NetMulticast,Reliable) void MulticastChat(const FString& Sender,const FString& Message,int32 SenderTeam,bool bTeamOnly);
    TArray<FArenaChatLine> ChatLog;
    AArenaState();
#if !UE_BUILD_SHIPPING
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    TSharedPtr<struct FArenaReactionMetrics> ReactionMetrics;
#endif
    virtual void BuildGeometry();
    bool BuildFortress();
    bool BuildCustomMap(const FString& MapId);
    void AddOpponent(FVector Start);
    TArray<FVector> Opponents, Pads;
    TArray<FArenaPadLaunch> PadLaunches;
    TArray<FArenaTeleporter> Teleporters;
    TArray<FArenaHazardZone> HazardZones;
    FVector HealthItemPos=FVector::ZeroVector;
    bool bHasHealthItem=true;
    FVector Spawn=FVector(-1060,0,92);
    // Optional per-map gravity multiplier (1.f by default). Reset before Build*() in
    // Foundry.cpp; map builders such as MapMorpheus.cpp can set e.g. CustomMapGravityScale = 0.35f.
    // Integrator: multiply by State->MapGravityScale() at ArenaRunner.cpp:749 (and Match->MapGravityScale() at ArenaBots.cpp:58).
    float CustomMapGravityScale=1.f;
    float MapGravityScale() const { return CustomMapGravityScale; }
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
    void BuildOrbital();
    void BuildLongestYard();
    void BuildCampingGrounds();
    void BuildSpaceCTF();
    void BuildDeck16();
    void BuildFacingWorlds();
    void BuildMorpheus();
    void BuildDustII();
    void BuildInferno();
    void BuildNuke();
    void BuildOffice();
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
