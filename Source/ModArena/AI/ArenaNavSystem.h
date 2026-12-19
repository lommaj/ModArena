#pragma once

#include "CoreMinimal.h"

class UWorld;
class ANavLinkProxy;

enum class EArenaBotSkill : uint8
{
    Normal = 0,
    Hard,
    Nightmare
};

struct MODARENA_API FArenaBotSkillProfile
{
    EArenaBotSkill Tier = EArenaBotSkill::Normal;
    float StrafeJumpMinDistance = 620.f;
    float PickupAnticipationSec = 2.0f;
    int32 RocketJumpMinHealth = 65;
    float EscortLeadDistance = 260.f;
    float EscortLateralOffset = 180.f;
    bool bEnableStrafeJump = false;
    bool bEnableRocketJump = false;

    static FArenaBotSkillProfile ForDifficulty(EArenaBotSkill Tier);

    bool ShouldStrafeJump(bool bOnGround, float HorizontalSpeed, float MaxWalkSpeed, float DistanceToGoal) const;
    float ScorePickupPriority(int32 CurrentHP, int32 CurrentArmor, bool bIsArmor, bool bIsHealth, float RespawnRemainingSec, float DistanceCm) const;
    bool ShouldRocketJump(bool bRocketJumpSwitchOn, bool bOnGround, int32 CurrentHP, float VerticalDeltaCm, float HorizontalDistCm) const;
    FVector ComputeEscortGoal(const FVector& CarrierPos, const FVector& CarrierVel, int32 EscortSlot) const;
};

/**
 * Runtime UE5 Recast NavMesh + UNavLinkProxy helper unifying bot navigation across
 * stock arenas and declarative JSON custom maps (WORKSHOP-13).
 */
class MODARENA_API FArenaNavSystem
{
public:
    static TArray<TWeakObjectPtr<ANavLinkProxy>> SpawnJumpPadLinks(UWorld* World, const TArray<FVector>& JumpPads, float ApexHeightCm = 320.f);
    static void DestroyNavLinks(TArray<TWeakObjectPtr<ANavLinkProxy>>& Links);
    static bool FindNavPath(UWorld* World, const FVector& From, const FVector& To, TArray<FVector>& OutPoints);
};
