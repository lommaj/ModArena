#include "RelayMode.h"
#include "../ArenaCatalog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
constexpr float RelaySupportRange=600.f;
constexpr float SupportCooldown=14.f;
constexpr float HasteSeconds=3.f, BarrierSeconds=5.f;
constexpr uint8 Capacity=25;
bool Live(const AArenaState* State){
    return State && State->Ready && !State->bLobbyOpen && State->Warmup<=0 && State->Winner<0 && State->Playlist=="CTF";
}
}

void ARelayRunner::RoleDenied_Implementation()
{
    DeniedUntil=GetWorld()->GetTimeSeconds()+2.f;
}

float ARelayRunner::MovementScale() const
{
    const auto* S=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    const bool Boosted=Health>0 && Live(S) && HasteUntil>S->Elapsed;
    return (bWarden?.9f:1.1f)*(Boosted?1.2f:1.f);
}

float ARelayRunner::SupportFraction(float Now) const
{
    return FMath::Clamp(1.f-(ReadyAt-Now)/SupportCooldown,0.f,1.f);
}

bool ARelayRunner::SupportReady() const
{
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    return Live(S) && Health>0 && !Frozen && Scorecard() && (Scorecard()->Team==0 || Scorecard()->Team==1)
        && ReadyAt<=S->Elapsed;
}

void ARelayRunner::ServerSupport_Implementation()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>()) Mode->Support(this);
}

void ARelayMode::Support(ARelayRunner* Source)
{
    if(!HasAuthority() || !Fortress || !IsValid(Source) || !Players.Contains(Source) || !Source->SupportReady()) return;
    const int32 Team=Source->Scorecard()->Team;
    const bool Armor=Source->bWarden;
    const float Now=Match->Elapsed;
    const float End=Now+(Armor?BarrierSeconds:HasteSeconds);
    Source->ReadyAt=Now+SupportCooldown;
    Record(TEXT("relay.support"),Source,int32(Armor));
    int32 Allies=0;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RelayAid),false);
    for(auto& Other:Players) if(IsValid(Other.Get())) Query.AddIgnoredActor(Other.Get());
    for(auto& Other:Players){
        auto* Ally=Cast<ARelayRunner>(Other.Get());
        if(!IsValid(Ally) || !Ally->Scorecard() || Ally->Health<=0 || Ally->Frozen ||
           Ally->Scorecard()->Team!=Team) continue;
        if(Ally!=Source){
            const FVector A=Source->GetActorLocation(), B=Ally->GetActorLocation();
            if(FVector::DistSquared(A,B)>RelaySupportRange*RelaySupportRange || GetWorld()->LineTraceTestByChannel(A,B,ECC_Visibility,Query)) continue;
            Record(TEXT("relay.assist"),Ally,int32(Armor));
            ++Allies;
        }
        if(Armor){
            Ally->Barrier=Capacity;
            Ally->BarrierUntil=End;
        }else Ally->HasteUntil=End;
        Ally->ForceNetUpdate();
    }
    UE_LOG(LogTemp,Display,TEXT("RELAY support id=%d role=%d allies=%d"),Source->Scorecard()->GetPlayerId(),int32(Armor),Allies);
}

void ARelayMode::ResetModeEffects(AArenaRunner* Player,bool Spawning)
{
    if(auto* P=Cast<ARelayRunner>(Player)){
        P->HasteUntil=P->BarrierUntil=0;
        P->Barrier=0;
        // Respawning or changing class must not bypass the shared cooldown.
        if(Spawning && P->Scorecard()) Record(TEXT("relay.role"),P,int32(P->bWarden));
        P->ForceNetUpdate();
    }
}

int32 ARelayMode::FilterDamage(AArenaRunner* Player,int32 Damage)
{
    auto* P=Cast<ARelayRunner>(Player);
    if(!P || !P->Barrier || P->BarrierUntil<=Match->Elapsed) return Damage;
    const int32 Used=FMath::Min<int32>(Damage,P->Barrier);
    P->Barrier-=Used;
    if(!P->Barrier) P->BarrierUntil=0;
    P->ForceNetUpdate();
    Record(TEXT("relay.absorb"),P,Used);
    return Damage-Used;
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
    if(P->bWarden){
        if(Enemy->HasteUntil<=Match->Elapsed) return;
        Enemy->HasteUntil=0;
        Enemy->ForceNetUpdate();
    }else{
        if(P->ReadyAt<=Match->Elapsed) return;
        P->ReadyAt=FMath::Max(Match->Elapsed,P->ReadyAt-2.f);
        P->ForceNetUpdate();
    }
    Record(TEXT("relay.counter"),P,int32(P->bWarden));
}
