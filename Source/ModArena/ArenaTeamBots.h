#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "ArenaTeamBots.generated.h"

class AArenaMode;
namespace ArenaTeams
{
    // Both authored fortresses provide four starts per side. Reserve places
    // before the first guest joins, including the time spent in warmup.
    constexpr int32 MaxRoster=8, MaxBots=4;
    inline int32 HumanSlots(int32 Bots){return MaxRoster-FMath::Clamp(Bots,0,MaxBots);}
    bool Hosted(const AArenaMode& Mode);
    bool SoloDeathmatch(const AArenaMode& Mode);
#if WITH_EDITOR
    bool ActiveBenchmark(const AArenaMode& Mode);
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
};

// Pass the world velocity and the facing direction of the pawn, before any
// local rotation needed to align its mesh.
class USkeletalMeshComponent;
namespace ArenaBotMotion
{
    void Update(USkeletalMeshComponent* Mesh,FVector Velocity,FVector Facing);
}
