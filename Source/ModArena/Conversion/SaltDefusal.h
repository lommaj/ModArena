#pragma once

#include "CoreMinimal.h"

enum class ESaltCorePhase : uint8
{
    Carried = 0,
    Dropped,
    Planting,
    Planted,
    Defusing,
    Detonated,
    Defused
};

enum class ESaltDefusalOutcome : uint8
{
    None = 0,
    AttackersDetonated,
    AttackersWipe,
    DefendersDefused,
    DefendersWipe,
    DefendersTimeout
};

/**
 * Server-authoritative Signal Core (Bomb) Defusal state machine for Modern Strike (TACT-7).
 * Supports carrier assignment, drop on death/disconnect, single-teammate recovery,
 * Site A/B planting with interruption reset, 40s independent post-plant fuse (even after
 * all attackers are eliminated), strict before-deadline defusal (exact tie favors expiry),
 * single terminal round award lock, and clean reset across overtime and rematch.
 */
struct MODARENA_API FSaltDefusalState
{
    static constexpr const TCHAR* RulesVersion = TEXT("salt_defusal_v1");
    static constexpr float PlantDurationSec = 3.2f;
    static constexpr float DetonationTimerSec = 40.0f;
    static constexpr float DefuseDurationStandardSec = 10.0f;
    static constexpr float DefuseDurationKitSec = 5.0f;
    static constexpr float PickupRadiusCm = 135.0f;
    static constexpr float DefuseRadiusCm = 160.0f;

    ESaltCorePhase Phase = ESaltCorePhase::Carried;
    ESaltDefusalOutcome Outcome = ESaltDefusalOutcome::None;
    int32 CarrierId = INDEX_NONE;
    int32 DefuserId = INDEX_NONE;
    int32 PlantedSite = INDEX_NONE; // 0 = A, 1 = B
    int32 AttackingTeam = 0;
    FVector CoreLocation = FVector::ZeroVector;
    float PlantProgress = 0.f;
    float FuseRemaining = 0.f;
    float DefuseProgress = 0.f;
    bool bDefuserHasKit = false;
    bool bRoundResolved = false;

    // Among eligible defenders keep the incumbent, regardless of player order.
    bool PreferDefuser(int32 CandidateId, int32 SelectedId) const
    {
        return CandidateId >= 0 && (SelectedId == INDEX_NONE || CandidateId == DefuserId);
    }

    float RequiredDefuseSeconds() const
    {
        return bDefuserHasKit ? DefuseDurationKitSec : DefuseDurationStandardSec;
    }

    void ResetForRound(int32 InAttackingTeam);
    bool AssignCarrier(int32 AttackerId, const FVector& AtLocation);
    bool DropCore(int32 PlayerId, const FVector& DropLocation);
    bool TryRecoverCore(int32 AttackerId, bool bIsAttacker, bool bAlive, const FVector& AttackerPos);

    bool StepPlant(int32 PlayerId, int32 SiteIndex, bool bHoldingPlant, bool bInsideSite, const FVector& CarrierPos, float Dt);
    ESaltDefusalOutcome StepRound(
        float Dt,
        bool bRoundClockExpired,
        int32 AliveAttackers,
        int32 AliveDefenders,
        int32 DefuserCandidateId = INDEX_NONE,
        bool bHoldingDefuse = false,
        const FVector& DefuserPos = FVector::ZeroVector,
        bool bHasDefuseKit = false);

    int32 WinningTeam() const;
    int32 ProgressPercent() const;
};
