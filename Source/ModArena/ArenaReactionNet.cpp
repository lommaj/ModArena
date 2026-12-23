#include "ArenaReactionNet.h"
#include "ArenaAnimInstance.h"
#include "Core/ArenaRunner.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"

namespace ArenaReactionNet
{
#if WITH_EDITOR
// The isolated one-match proof uses synchronous logs. Flush after timing.
static TArray<FString> ProofEvents;
struct FResponsePeak { float Guard=0, Knee=0, Collapse=0; };
static TMap<int32,FResponsePeak> Peaks;
void FlushProof()
{
    for(const FString& Line : ProofEvents) UE_LOG(LogTemp,Display,TEXT("%s"),*Line);
    ProofEvents.Reset();
    for(const auto& P:Peaks)
        UE_LOG(LogTemp,Display,TEXT("REACTION peak player=%d guard=%.3f knee=%.3f collapse=%.3f"),
            P.Key,P.Value.Guard,P.Value.Knee,P.Value.Collapse);
    Peaks.Reset();
}
#endif

bool Enabled()
{
#if !UE_BUILD_SHIPPING
    static const bool bEnabled=!FParse::Param(FCommandLine::Get(),TEXT("NoArenaReactions"));
    return bEnabled;
#else
    return true;
#endif
}

static bool Newer(uint16 Incoming, uint16 Previous)
{
    const uint16 Distance=uint16(Incoming-Previous);
    return Distance && Distance<0x8000u;
}
}

FArenaReactionCursor::EAction FArenaReactionCursor::Consume(const FArenaWounds& Event,double Now,bool Live)
{
    const bool NewLife=!bSeen || Event.Life!=Life;
    if(bSeen && NewLife && !ArenaReactionNet::Newer(Event.Life,Life)) return EAction::None;
    bool Reset=bSeen && NewLife;
    if(NewLife){
        bSeen=true;
        Life=Event.Life;
        Serial=0;
        Missing=0;
    }
    Reset|=!Live && !bBlocked;
    bBlocked=!Live;
    const EAction Skip=Reset?EAction::Clear:EAction::None;
    if(!Event.Serial || (Serial && !ArenaReactionNet::Newer(Event.Serial,Serial))) return Skip;
    Serial=Event.Serial;
    Reset|=Missing!=Event.Missing;
    Missing=Event.Missing;
    const double Age=Now-Event.At;
    if(!Live || Event.Region>5 || !Event.Energy || Event.Energy>3 ||
       (Event.Region<4 && (Missing&(1<<Event.Region)) && Event.Recent.IsEmpty()) ||
       !FMath::IsFinite(Age) || Age<-.25 || Age>.45 || Event.Direction.ContainsNaN()){
        return Reset?EAction::Clear:EAction::None;
    }
    return Reset?EAction::ClearAndStrike:EAction::Strike;
}

namespace ArenaReactionNet
{
static void Apply(FArenaReactionCursor& Cursor, USkeletalMeshComponent* Mesh, const FArenaWounds& Event,
                  double Now, bool Live, AArenaRunner* Pawn)
{
    using EAction=FArenaReactionCursor::EAction;
    const bool NewLife=!Cursor.bSeen || Event.Life!=Cursor.Life;
    auto* Anim=Mesh?Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance()):nullptr;
    const bool Body=Anim && !Mesh->IsSimulatingPhysics();
    // A replicated marker can arrive before the roster mesh is dressed.
    // Leave the live serial pending until the pose can actually receive it.
    if(Live && Event.Serial && !Body) return;
    const EAction Action=Cursor.Consume(Event,Now,Live);
    const bool Current=Event.Life==Cursor.Life && Event.Serial==Cursor.Serial;
    if(Anim){
        if(NewLife && Current) Anim->ResetCombatMotion();
        // An old impulse can be outside the recoil window while its limp is
        // still visible. Refresh from the current snapshot independently of
        // the impulse cursor, including late joins and skipped serials.
        if(!Body || !Live) Anim->ClearInjury();
        else if(Current){
            if(Event.Serial && Event.Injury.DistressSeverity) Anim->UpdateInjury(Event.Injury,Now);
            else Anim->ClearInjury();
        }
    }
    if(Action==EAction::None) return;
    if(Anim && Action!=EAction::Strike) Anim->ClearReactions();
    if(Action==EAction::Clear) return;

    // Authority evaluates even the invisible owner to supply real shot
    // geometry. Only the third-person mesh receives the impact.
    if(Body) Anim->PlayCombatImpact(Event,Now);
#if WITH_EDITOR
    static const bool Motion=FParse::Param(FCommandLine::Get(),TEXT("ArenaMotionLog"));
    if(Motion && Body) UE_LOG(LogTemp,Display,TEXT("MOTION live id=%u serial=%u region=%u strength=%d active=%d speed=%.1f"),
        Mesh->GetUniqueID(),uint32(Event.Serial),uint32(Event.Region),Event.Recent.IsEmpty()?0:int32(Event.Recent.Last().Strength),
        int32(Anim->GetReaction().Active()),Mesh->GetComponentVelocity().Size2D());
    static const bool Proof=FParse::Param(FCommandLine::Get(),TEXT("ReactionProof"));
    if(Proof){
        const auto* Card=Pawn?Pawn->Scorecard():nullptr;
        const auto* Reaction=Body?&Anim->GetReaction():nullptr;
        const bool Owner=Pawn && Pawn->IsPlayerControlled() && Pawn->IsLocallyControlled();
        const bool Visible=!Owner && Mesh && Mesh->GetWorld()->GetNetMode()!=NM_DedicatedServer;
        const uint32 Style=Event.Recent.IsEmpty()?255u:uint32(Event.Recent.Last().Style);
        const auto& I=Event.Injury;
        ProofEvents.Add(FString::Printf(TEXT("REACTION event player=%d life=%u serial=%u region=%u owner=%d visual=%d major=%d style=%u leg=%u,%u,%.6f arm=%u,%u,%.6f distress=%u,%.6f"),
            Card?Card->GetPlayerId():-1,uint32(Event.Life),uint32(Event.Serial),uint32(Event.Region),
            int32(Owner),int32(Visible && Reaction && Reaction->Active()),int32(Reaction && Reaction->Active() && Reaction->bFullBody),Style,
            uint32(I.LegSide),uint32(I.LegSeverity),I.LegAt,uint32(I.ArmSide),uint32(I.ArmSeverity),I.ArmAt,
            uint32(I.DistressSeverity),I.DistressAt));
    }
#endif
}

void Runner(AArenaRunner& Pawn,double Now,bool Live)
{
    if(!Enabled()) return;
    // Some deaths and freeze transitions carry no final contact.
    if(Pawn.HasAuthority() && (Pawn.Frozen || Pawn.Health<=0) && Pawn.Wounds.Injury.DistressSeverity)
        Pawn.Wounds.Injury={};
    Apply(Pawn.ReactionCursor,Pawn.GetMesh(),Pawn.Wounds,Now,Live,&Pawn);
#if WITH_EDITOR
    static const bool Proof=FParse::Param(FCommandLine::Get(),TEXT("ReactionProof"));
    if(Proof && Live && Pawn.Scorecard()){
        if(const auto* Anim=Cast<UArenaLocomotionAnimInstance>(Pawn.GetMesh()->GetAnimInstance())){
            const auto& R=Anim->GetReaction();
            auto& Peak=Peaks.FindOrAdd(Pawn.Scorecard()->GetPlayerId());
            Peak.Guard=FMath::Max3(Peak.Guard,R.Guard[0],R.Guard[1]);
            Peak.Knee=FMath::Max(Peak.Knee,R.Knee);
            Peak.Collapse=FMath::Max(Peak.Collapse,R.Collapse);
        }
    }
#endif
}

void Guide(USkeletalMeshComponent* Mesh,const FArenaWounds& Event,double Now,bool Live)
{
    if(!Enabled() || !Mesh) return;
    if(auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance()))
        Apply(Anim->GuideReactionCursor,Mesh,Event,Now,Live,nullptr);
}
}
