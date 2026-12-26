#include "RelayMode.h"
#include "RelayField.h"
#include "../ArenaCatalog.h"
#include "../ArenaVFX.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"

namespace
{
bool CanEmitSupportVFX(const AArenaState* State)
{
    return IsValid(State) &&
           State->GetNetMode() != NM_DedicatedServer &&
           FApp::CanEverRender() &&
           !GUsingNullRHI;
}

bool IsViewerReduced(const UWorld* World)
{
    const auto* PC = World ? World->GetFirstPlayerController() : nullptr;
    const auto* Viewer = PC ? Cast<AArenaRunner>(PC->GetPawn()) : nullptr;
    return Viewer && (Viewer->bReduced || Viewer->EffectsPreset == 0);
}

constexpr float RelaySupportRange=600.f;
constexpr float SupportCooldown=Relay::Cooldown;
constexpr float HasteSeconds=3.f, BarrierSeconds=5.f;
constexpr uint8 Capacity=25;
constexpr uint8 RechargeBarrier=12;
bool Live(const AArenaState* State){
    return State && State->Ready && !State->bLobbyOpen && State->Warmup<=0 && State->Winner<0 &&
        (State->PlaylistRules().IsCapturePlaylist() || State->PlaylistRules().IsAttackDefendPlaylist());
}

bool RelayTeammate(const ARelayRunner& Source,const ARelayRunner* Ally)
{
    return IsValid(Ally) && Ally->Scorecard() && Ally->Health>0 && !Ally->Frozen &&
        Ally->Scorecard()->Team==Source.Scorecard()->Team;
}

int32 RelayShield(const ARelayRunner& Runner,float Now)
{
    return Runner.BarrierUntil>Now?Runner.Barrier:0;
}

bool RelayRechargeDue(const ARelayRunner& Runner,float Now)
{
    return Runner.RelayRole!=Relay::Weaver && Runner.ReadyAt>Now;
}

// A nearby ally is credited only if something improves. A duration refresh
// is useful even at full strength, but never displaces a stronger shield.
bool RelayBenefit(uint8 Choice,const ARelayRunner& Runner,float Now)
{
    const int32 Shield=RelayShield(Runner,Now);
    switch(Choice){
    case Relay::Mender: return RelayField::NeedsCare(Runner);
    case Relay::Warden: return Shield<Capacity || (Shield==Capacity && Runner.BarrierUntil<Now+BarrierSeconds);
    case Relay::Weaver: return Shield<RechargeBarrier || RelayRechargeDue(Runner,Now);
    case Relay::Courier: return Runner.HasteUntil<Now+HasteSeconds;
    case Relay::Kite: return Runner.HasteUntil<Now+5.f;
    case Relay::Spy: return Runner.HasteUntil<Now+5.f;
    case Relay::Anchor: return Shield<40 || (Shield==40 && Runner.BarrierUntil<Now+6.f);
    case Relay::Pyro: return Shield<20 || (Shield==20 && Runner.BarrierUntil<Now+4.f);
    case Relay::Engineer: return Shield<Capacity || RelayRechargeDue(Runner,Now);
    default: return false;
    }
}

// The cast and the decision to cast use the same radius and obstructions.
// A runner crossing between teammates never blocks a group pulse.
bool RelayReaches(const ARelayMode& Mode,const ARelayRunner& Source,const ARelayRunner& Ally)
{
    if(&Source==&Ally) return true;
    if(Source.RelayRole==Relay::Kite || Source.RelayRole==Relay::Anchor || Source.RelayRole==Relay::Spy) return false;
    const FVector A=Source.GetActorLocation(), B=Ally.GetActorLocation();
    if(FVector::DistSquared(A,B)>RelaySupportRange*RelaySupportRange) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RelayAid),false);
    for(const auto& Other:Mode.Players) if(IsValid(Other.Get())) Query.AddIgnoredActor(Other.Get());
    return !Mode.GetWorld()->LineTraceTestByChannel(A,B,ECC_Visibility,Query);
}
}

void ARelayRunner::RoleDenied_Implementation(uint8 Reason)
{
    DeniedReason=Reason;
    DeniedRole=RelayRole;
    DeniedUntil=GetWorld()->GetTimeSeconds()+2.f;
}

float ARelayRunner::MovementScale() const
{
    if(bFeigning) return 0.f;
    const auto* S=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    const bool Boosted=Health>0 && Live(S) && HasteUntil>S->Elapsed;
    const bool Slowed=S && SlowUntil>float(S->GetServerWorldTimeSeconds());
    return (RelayRole<Relay::Count?Relay::Pace[RelayRole]:1.f)*(Boosted?1.2f:1.f)*(Slowed?0.58f:1.f)*CarryScale();
}

float ARelayRunner::SupportFraction(float Now) const
{
    return FMath::Clamp(1.f-(ReadyAt-Now)/SupportCooldown,0.f,1.f);
}

float ARelayRunner::RailSupportPulse(double ServerNow) const
{
    if(RailSupportAt<0.f || RelayRole!=Relay::Engineer || RelayWeaponSlot!=0 ||
       Health<=0 || Frozen || bFeigning || !IsLocallyControlled() || !IsPlayerControlled()) return 0.f;
    const double Age=ServerNow-RailSupportAt;
    return Age>=-.01 && Age<.42 ? float(1.-FMath::Max(0.,Age)/.42) : 0.f;
}

bool ARelayRunner::SupportReady() const
{
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    return Live(S) && !bFeigning && Health>0 && !Frozen && Scorecard() && (Scorecard()->Team==0 || Scorecard()->Team==1)
        && ReadyAt<=S->Elapsed;
}

void ARelayRunner::ServerSupport_Implementation()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>()) Mode->Support(this);
}

// Select a reason to cast, not a single recipient. ServerSupport still applies
// the ordinary group effect to every eligible runner at the instant of use.
const ARelayRunner* ARelayMode::BotSupportTarget(const ARelayRunner& Source,bool Contact,bool FlagRun) const
{
    if(!HasAuthority() || !Fortress || !Source.SupportReady() || (!Match->AttackDefendGame() && Match->Flags.Num()!=2)) return nullptr;
    const float Now=Match->Elapsed;
    const uint8 Choice=Source.RelayRole;
    const int32 Carrier=Match->Flags.Num()==2?Match->Flags[1-Source.Scorecard()->Team].Carrier:INDEX_NONE;
    const auto NeedsAid=[&](const ARelayRunner& Recipient,bool Urgent){
        const int32 Shield=RelayShield(Recipient,Now);
        switch(Choice){
        case Relay::Mender:
            return RelayField::NeedsCare(Recipient);
        case Relay::Weaver:
            return RelayRechargeDue(Recipient,Now) || (Urgent && Shield<RechargeBarrier);
        case Relay::Anchor:
            return Urgent && Shield<40;
        case Relay::Warden:
            return Urgent && Shield<Capacity;
        case Relay::Kite:
        case Relay::Spy:
        case Relay::Courier:
            return Urgent && Recipient.HasteUntil<=Now;
        case Relay::Pyro:
            return Urgent && Shield<20;
        case Relay::Engineer:
            return RelayRechargeDue(Recipient,Now) || (Urgent && Shield<Capacity);
        default:
            return false;
        }
    };
    if(Choice!=Relay::Anchor && Choice!=Relay::Kite && Choice!=Relay::Spy){
        for(const auto& Other:Players){
            const auto* Ally=Cast<ARelayRunner>(Other.Get());
            if(Ally==&Source || !RelayTeammate(Source,Ally)) continue;
            const bool Pushing=Contact || Ally->Scorecard()->GetPlayerId()==Carrier ||
                Ally->GetVelocity().SizeSquared2D()>120.*120.;
            if(NeedsAid(*Ally,Pushing) && RelayReaches(*this,Source,*Ally)) return Ally;
        }
    }
    return NeedsAid(Source,Contact || FlagRun)?&Source:nullptr;
}

void ARelayMode::Support(ARelayRunner* Source)
{
    if(!HasAuthority() || !Fortress || !IsValid(Source) || !Players.Contains(Source) || !Source->SupportReady()) return;
    const uint8 Choice=Source->RelayRole;
    if(Choice>=Relay::Count) return;
    const float Now=Match->Elapsed;
    TArray<ARelayRunner*,TInlineAllocator<12>> Recipients;
    bool HasPatient=false;
    for(auto& Other:Players){
        auto* Ally=Cast<ARelayRunner>(Other.Get());
        if(!RelayTeammate(*Source,Ally)) continue;
        if(RelayField::NeedsCare(*Ally)) HasPatient=true;
        if(!RelayBenefit(Choice,*Ally,Now)) continue;
        if(RelayReaches(*this,*Source,*Ally)) Recipients.Add(Ally);
    }
    // A pulse that changes nothing consumes no charge. The shared timer survives
    // changing roles, death and respawn.
    const bool Revealed=Choice==Relay::Courier && RelayField::Scan(*this,*Source,900.)>0;
    if(Recipients.IsEmpty() && !Revealed){
        if(Choice==Relay::Mender && !Source->Scorecard()->IsABot())
            Source->RoleDenied(HasPatient?Relay::OutOfReach:Relay::TeamFull);
        return;
    }
    if(Choice==Relay::Spy){
        if((Source->DisguiseTeam>=0 || Source->bFeigning) && CanEmitSupportVFX(Match)){
            if(FArenaNiagaraPool* FX=FArenaNiagaraPool::SharedForState(Match))
                FX->SpawnAbilityPulse(Match,Source->GetActorLocation(),FVector::UpVector,
                    FLinearColor(.58f,.60f,.64f),0.9f,TEXT("DisguisePuff"),IsViewerReduced(GetWorld()));
        }
        Source->BreakDisguise();
    }
    // ReadyAt survives role changes and can jump on an enemy counter.
    // Replicate only the time of the accepted cast, never the recipients.
    if(Choice==Relay::Engineer && Source->RelayWeaponSlot==0 && Source->IsPlayerControlled())
        Source->RailSupportAt=float(Match->GetServerWorldTimeSeconds());
    Source->ReadyAt=Now+SupportCooldown;
    Source->ForceNetUpdate();
    Record(TEXT("relay.support"),Source,Choice);
    int32 Allies=0;
    for(auto* Ally:Recipients){
        if(Ally!=Source){Record(TEXT("relay.assist"),Ally,Choice); ++Allies;}
        switch(Choice){
        case Relay::Mender:{
            const int32 Restored=RelayField::Treat(*Ally,35,false,Match->GetServerWorldTimeSeconds());
            Record(TEXT("relay.restore"),Ally,Restored);
            if(CanEmitSupportVFX(Match)){
                if(FArenaNiagaraPool* FX=FArenaNiagaraPool::SharedForState(Match)){
                    const FVector Target=(Ally!=Source)?Ally->GetActorLocation():(Source->GetActorLocation()+FVector(0,0,72));
                    FX->SpawnAbilityPulse(Match,Source->GetActorLocation()+FVector(0,0,18),Target,
                        FLinearColor(.12f,1.f,.44f),0.95f,TEXT("MedicBeam"),IsViewerReduced(GetWorld()));
                }
            }
            break;
        }
        case Relay::Anchor:
            Ally->Barrier=40;
            Ally->BarrierUntil=Now+6.f;
            break;
        case Relay::Warden:
            Ally->Barrier=Capacity;
            Ally->BarrierUntil=Now+BarrierSeconds;
            break;
        case Relay::Weaver:
            // Weavers cannot refresh one another, and minor shields never
            // replace an active stronger shield.
            if(RelayRechargeDue(*Ally,Now))
                Ally->ReadyAt=FMath::Max(Now,Ally->ReadyAt-4.f);
            if(RelayShield(*Ally,Now)<RechargeBarrier){
                Ally->Barrier=RechargeBarrier;
                Ally->BarrierUntil=Now+4.f;
            }
            break;
        case Relay::Kite:
        case Relay::Spy:
            Ally->HasteUntil=Now+5.f;
            break;
        case Relay::Pyro:
            Ally->Barrier=FMath::Max<uint8>(Ally->Barrier,20);
            Ally->BarrierUntil=FMath::Max(Ally->BarrierUntil,Now+4.f);
            break;
        case Relay::Engineer:
            if(RelayRechargeDue(*Ally,Now))
                Ally->ReadyAt=FMath::Max(Now,Ally->ReadyAt-3.f);
            if(RelayShield(*Ally,Now)<Capacity){
                Ally->Barrier=Capacity;
                Ally->BarrierUntil=Now+BarrierSeconds;
            }
            break;
        default:
            Ally->HasteUntil=FMath::Max(Ally->HasteUntil,Now+HasteSeconds);
        }
        if(Ally!=Source) Ally->ForceNetUpdate();
    }
    UE_LOG(LogTemp,Display,TEXT("RELAY support id=%d role=%d allies=%d"),Source->Scorecard()->GetPlayerId(),int32(Choice),Allies);
}

void ARelayMode::ResetModeEffects(AArenaRunner* Player,bool Spawning)
{
    if(auto* P=Cast<ARelayRunner>(Player)){
        P->Extinguish();
        P->HasteUntil=P->BarrierUntil=0;
        P->Barrier=0;
        P->DisguiseTeam=-1;
        P->DisguiseRole=255;
        P->bFeigning=false;
        P->SlowUntil=0.f;
        P->InfectedUntil=0.f;
        P->Infector.Reset();
        P->NextInfectTick=P->NextOverhealDecay=P->NextScanAt=P->NextMaskAt=0.;
        P->ConcussedUntil=0.f;
        P->PrimeStartedAt=-1.f;
        P->bLocalPriming=false;
        if(Spawning){
            P->Metal=200;
            P->GrenadeStock=4;
            P->RelayWeaponSlot=0;
            P->ResetKit();
        }
        P->ServerKiteCharge.Set(false,0.);
        P->LocalKiteCharge.Set(false,0.);
        P->bKitePending=false;
        P->RotaryStep=0;
        // Respawning or changing class must not bypass the shared cooldown.
        if(Spawning && P->Scorecard()) Record(TEXT("relay.role"),P,P->RelayRole);
        P->ForceNetUpdate();
    }
}

int32 ARelayMode::FilterDamage(AArenaRunner* Player,int32 Damage)
{
    auto* P=Cast<ARelayRunner>(Player);
    if(!P || Damage<=0) return Damage;
    if(P->DisguiseTeam>=0 || P->bFeigning){
        if(CanEmitSupportVFX(Match)){
            if(FArenaNiagaraPool* FX=FArenaNiagaraPool::SharedForState(Match))
                FX->SpawnAbilityPulse(Match,P->GetActorLocation(),FVector::UpVector,
                    FLinearColor(.58f,.60f,.64f),0.9f,TEXT("DisguisePuff"),IsViewerReduced(GetWorld()));
        }
        P->BreakDisguise();
    }
    if(!P->Barrier || P->BarrierUntil<=Match->Elapsed) return P->AbsorbArmor(Damage);
    const int32 Used=FMath::Min<int32>(Damage,P->Barrier);
    P->Barrier-=Used;
    if(!P->Barrier) P->BarrierUntil=0;
    P->ForceNetUpdate();
    Record(TEXT("relay.absorb"),P,Used);
    return P->AbsorbArmor(Damage-Used);
}

int32 ARelayMode::PlayerContact(AArenaRunner* Player,bool Heavy) const
{
    const auto& Row=ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player));
    return Heavy?Row.Secondary:Row.Primary;
}

void ARelayMode::AlternateContact(AArenaRunner* Player,AArenaRunner* Target)
{
    auto* P=Cast<ARelayRunner>(Player);
    auto* Enemy=Cast<ARelayRunner>(Target);
    if(!P || !Enemy || !Live(Match) || !P->Scorecard() || !Enemy->Scorecard() ||
       P->Scorecard()->Team==Enemy->Scorecard()->Team || Enemy->ProtectedNow() || Enemy->Health<=0) return;
    if(P->RelayRole==Relay::Mender){
        // Medic bio-infection contagion on enemy contact (spreads to enemy teammates within 140 cm).
        const double Now=Match->GetServerWorldTimeSeconds();
        if(RelayField::Infect(*P,*Enemy,Now,Now+10.) && CanEmitSupportVFX(Match)){
            if(FArenaNiagaraPool* FX=FArenaNiagaraPool::SharedForState(Match))
                FX->SpawnAbilityPulse(Match,Enemy->GetActorLocation()+FVector(0,0,12),FVector::UpVector,
                    FLinearColor(.36f,.92f,.14f),0.92f,TEXT("InfectionHaze"),IsViewerReduced(GetWorld()));
        }
        if(P->Health>0 && P->Health<P->MaxHP()){
            const int32 Restored=FMath::Min(8,P->MaxHP()-P->Health);
            P->Health+=Restored;
            Record(TEXT("relay.restore"),P,Restored);
            P->ForceNetUpdate();
        }
    }else if(P->RelayRole==Relay::Anchor || P->RelayRole==Relay::Kite){
        if(!Enemy->Barrier || Enemy->BarrierUntil<=Match->Elapsed) return;
        if(P->RelayRole==Relay::Anchor) Enemy->Barrier=FMath::Max(0,int32(Enemy->Barrier)-10);
        else Enemy->BarrierUntil-=2.f;
        if(Enemy->BarrierUntil<=Match->Elapsed || !Enemy->Barrier){Enemy->BarrierUntil=0; Enemy->Barrier=0;}
        Enemy->ForceNetUpdate();
    }else if(P->RelayRole==Relay::Weaver){
        Enemy->ReadyAt=FMath::Min(Match->Elapsed+SupportCooldown,FMath::Max(Match->Elapsed,Enemy->ReadyAt)+2.f);
        Enemy->ForceNetUpdate();
    }else if(P->RelayRole==Relay::Spy && Enemy->HasteUntil>Match->Elapsed){
        Enemy->HasteUntil=Match->Elapsed;
        Enemy->ForceNetUpdate();
    }else if(P->RelayRole==Relay::Warden){
        if(Enemy->HasteUntil<=Match->Elapsed) return;
        Enemy->HasteUntil=0;
        Enemy->ForceNetUpdate();
    }else{
        if(P->ReadyAt<=Match->Elapsed) return;
        P->ReadyAt=FMath::Max(Match->Elapsed,P->ReadyAt-2.f);
        P->ForceNetUpdate();
    }
    Record(TEXT("relay.counter"),P,P->RelayRole);
}
