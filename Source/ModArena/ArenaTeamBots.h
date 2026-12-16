#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "ArenaTeamBots.generated.h"

// Standalone team players use the same pawn and scorecard as a human, without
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
