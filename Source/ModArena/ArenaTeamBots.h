#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "ArenaTeamBots.generated.h"

class AArenaMode;
class AArenaRunner;
namespace ArenaTeams
{
    // Both authored fortresses provide four starts per side. Reserve places
    // before the first guest joins, including the time spent in warmup.
    constexpr int32 MaxRoster=8, MaxBots=4;
    inline int32 HumanSlots(int32 Bots){return MaxRoster-FMath::Clamp(Bots,0,MaxBots);}
    bool Hosted(const AArenaMode& Mode);
    bool HostedDeathmatch(const AArenaMode& Mode);
    bool Contestant(const AArenaMode& Mode,const AArenaRunner* Player);
    bool SoloDeathmatch(const AArenaMode& Mode);
    int32 SoloStart(int32 Slot,int32 Count,int32 Seed,int32 Round,bool Observer);
    int32 PhysicalSlot(const AArenaRunner& Pawn);
#if WITH_EDITOR
    bool ActiveBenchmark(const AArenaMode& Mode);
    void CheckRivalRotation(AArenaMode& Mode,int32 Seed,int32 Round,bool Observer);
#endif
}

// Team players use the same pawn and scorecard as a human, without
// a local viewport, player input bindings, or a navigation mesh dependency.
UCLASS(NotBlueprintable)
class MODARENA_API AArenaTeamController : public AController
{
    GENERATED_BODY()
public:
    bool Prepare(int32 Id,int32 Side,const FString& Name);
    // Assigned once per solo match. Respawns keep the same physical start.
    int32 SoloStartSlot=INDEX_NONE;
    // Authored start index, independent of the room's human slot numbers.
    int32 HostedStartIndex=INDEX_NONE;
};

// Pass the world velocity and the facing direction of the pawn, before any
// local rotation needed to align its mesh.
class USkeletalMeshComponent;
enum class EArenaGripStyle : uint8;
enum class EArenaFaceLifeState : uint8;
namespace ArenaBotMotion
{
    void Update(USkeletalMeshComponent* Mesh,FVector Velocity,FVector Facing,float AimPitchDeg=0.f,bool bAirborne=false,
        EArenaGripStyle GripStyle=static_cast<EArenaGripStyle>(0),bool bCrouching=false,float FireFlash=0.f);
    void UpdateFace(USkeletalMeshComponent* Mesh,EArenaFaceLifeState LifeState,float GazeYawDeg,float GazePitchDeg,
        float HurtAlpha,uint32 AppearanceStyle,bool bResetForSpawn=false,int32 Seed=0);
}
