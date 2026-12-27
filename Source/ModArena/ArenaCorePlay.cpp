#include "ArenaMode.h"
#include "ArenaFinisher.h"
#include "ArenaLagComp.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
#include "ArenaProjectileArt.h"
#include "ArenaBlastContact.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Conversion/RelayGrenades.h"
#include "GoreLab.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/OverlapResult.h"

#if WITH_EDITOR
namespace ArenaReactionReel {
    void ObserveFlux(AArenaMode& Mode,AArenaRunner* Source,AActor* Victim,int32 Value);
    void ObserveBeacon(AArenaRunner* Source,bool Teleport,uint32 Id);
    void ObserveVolley(AArenaRunner* Source,uint8 Slot,bool Tight,uint8 Count);
    uint32 VaultLaunch(AArenaRunner* Source,uint32 Life,uint32 Id,bool Alt,int32 Cells);
    TFunction<void()> VaultContact(AArenaMode& Mode,ACharacter* Source,uint32 Life,uint32 Root,
        uint32 Id,AActor* Target,bool Shard,const TCHAR* Path);
}
#endif

namespace ArenaCorePlay
{
enum ESlot : uint8 { Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism, Eclipse, BFG10K };
static EArenaFatalSource CircuitSource(uint8 Kind,bool Alternate,bool Shard=false)
{
    using namespace CircuitPlay;
    if(Shard) return EArenaFatalSource::Ordinary;
    if(Kind==Needle || (Kind==Loop && !Alternate)) return EArenaFatalSource::Precision;
    if(Kind==Wisp || Kind==Crown || Kind==Translocator || (Alternate && (Kind==Loop || Kind==Bloom || Kind==Nexus)))
        return EArenaFatalSource::Explosion;
    return EArenaFatalSource::Ordinary;
}
constexpr double Step=1./120.;
constexpr int MaxOrbs=64;
constexpr int32 VortexDirectDamage(bool Heavy){return Heavy?135:115;}
constexpr int32 VortexSplashDamage(bool Heavy){return Heavy?125:105;}
constexpr double VortexSplashRadius=380.;
constexpr int32 CometDirectDamage(bool Heavy){return Heavy?108:100;}
constexpr int32 CometSplashDamage(bool){return 95;}
constexpr double CometSplashRadius=260.;
// Q3A v1.32 g_weapon.c MAX_RAIL_HITS: Prism caps penetration at 4 aligned targets
// (Beam/Instagib modes call TraceRailBeam directly and remain uncapped).
constexpr int32 MaxRailHits=4;
// Q3A v1.32 fire_bfg has NO laser tendrils (linear explosive plasma bolt only).
// Set false for vanilla Q3A parity, or true for Q2-style secondary tendrils (320 cm LOS beams).
constexpr bool bBfgQ2StyleTendrils=true;
constexpr double BfgTendrilRadius=320.;
constexpr int32 BfgTendrilDamage=45;
// Classic UT99 Translocator telefrag deals 1000 armor-piercing damage on enemy overlap.
constexpr int32 TranslocatorTelefragDamage=1000;
static_assert(Eclipse+1==ArenaCatalog::Size);
static_assert(BFG10K+1==ArenaCatalog::BaseSize);
static_assert(CircuitPlay::Count==ArenaCatalog::CircuitSize && CircuitPlay::Step==Step);

// Test only the actual swept path, before bounce offsets, rendering or
// retirement. A flight can cross a body and end within one rendered frame.
static void TraceFlight(AArenaState& State,UStaticMeshComponent* Flight,
    const FVector& Start,const FVector& End,const FHitResult& Hit,const CircuitPlay::FFlight* Path=nullptr)
{
    if(!State.ActiveFalls.IsEmpty() && Flight && !Hit.bStartPenetrating)
        State.TraceRemains(Start,Hit.bBlockingHit?FVector(Hit.ImpactPoint):End,Flight,
            Path && Path->Kind==CircuitPlay::Bloom?1.6f:1.35f);
}

// Circuit flights stay separate from the base catalog even when the slot
// number is shared. Children inherit ownership and life, never a visual.
struct FCircuitOrb
{
    CircuitPlay::FFlight Path;
    ArenaProjectileArt::FBarrelExit Exit;
    FVector LaunchPoint=FVector::ZeroVector;
    TWeakObjectPtr<ACharacter> Owner;
    TWeakObjectPtr<UArenaGear> Gear;
    uint32 Life=0;
    int32 BeaconOwner=INDEX_NONE;
    uint32 NetId=0;
    bool bGuidanceLost=false;
    bool bParryPending=false;
#if WITH_EDITOR
    uint32 ReelRoot=0; // Retain the original cast across its delayed droplets.
#endif
    float TrailTimer=0.f;
    TWeakObjectPtr<UStaticMeshComponent> Visual;

    void Retire()
    {
        if(auto* Shape=Visual.Get()) ArenaProjectileArt::Retire(Shape);
        Visual.Reset();
    }
    FVector BeaconNormal() const
    {
        return Path.Field && Path.Kind==CircuitPlay::Translocator ?
            Path.SurfaceNormal.GetSafeNormal(UE_DOUBLE_SMALL_NUMBER,FVector::UpVector):FVector::UpVector;
    }
    // A pre-step remains trace needs an identity, but starting the exit
    // here would advance the first visible flight by an extra simulation step.
    UStaticMeshComponent* EnsureVisual(AArenaMode& Mode)
    {
        if(Mode.GetNetMode()==NM_DedicatedServer) return nullptr;
        auto* Shape=Visual.Get();
        if(!Shape){
            const auto Tint=ArenaCatalog::View(Mode.Match,Path.Kind,0).Tint;
            Shape=Mode.Panel(Path.At,FVector(Path.Kind==CircuitPlay::Crown?48.:24.),Tint,11,false);
            if(!Shape) return nullptr;
            Shape->SetStaticMesh(Mode.Match->Sphere);
            ArenaProjectileArt::Dress(Shape,Mode.Match,Path.Kind,true,Path.Field,Path.Alternate,Path.Shard,false);
            Visual=Shape;
        }
        return Shape;
    }
    void Present(AArenaMode& Mode,float Dt)
    {
        auto* Shape=EnsureVisual(Mode);
        if(!Shape) return;
        if(Path.Bounces || Path.Field || Path.Returning) Exit.Finished=true;
        ArenaProjectileArt::Update(Shape,Mode.Match,Path.At,Path.Velocity,Path.Kind,true,Path.Field,TrailTimer,Dt,Path.Alternate,Path.Shard,false,BeaconNormal(),&Exit);
    }
};

struct FMoving
{
    ArenaProjectileArt::FBarrelExit Exit;
    TWeakObjectPtr<ACharacter> Owner;
    TWeakObjectPtr<UArenaGear> RunnerGear;
    uint32 OwnerLife=0;
    uint32 NetId=0;
    TWeakObjectPtr<UStaticMeshComponent> Visual;
    FVector At=FVector::ZeroVector;
    FVector Velocity=FVector::ZeroVector;
    int32 StepsLeft=0;
    int32 Bounces=0;
    int32 CustomMaxBounces=-1;
    float CustomGravity=-1.f;
    float CustomSplash=-1.f;
    float TrailTimer=0.f;
    int32 CustomDamage=0;
    uint8 Kind=Pulse;
    bool Heavy=false;
    bool Field=false;
    bool bRelay=false;
    bool bSentry=false;
    TWeakObjectPtr<AActor> SentrySource;

    EArenaFatalSource FatalSource() const
    {
        // Shared slot numbers have different meanings across packs. Resolve
        // from the stored flight, including custom weapons and role switches.
        const bool Explodes=bRelay ? (Kind==Relay::Anchor || Kind==Relay::Warden || Kind==Relay::Pyro) :
            CustomDamage>0 ? CustomSplash>0.f : (Kind==Comet || Kind==Vortex || Kind==BFG10K);
        return Explodes?EArenaFatalSource::Explosion:EArenaFatalSource::Ordinary;
    }

    // A high refresh rate or time dilation can leave a partial step
    // between shots of the same straight-line flight. Sample that fraction
    // for the model, trail and snapshot only. Traces always start at At.
    FVector PresentationAt(double Remainder) const
    {
        if(Kind!=Vortex || bRelay || Field || CustomGravity>=0.f) return At;
        return At+Velocity*Remainder;
    }

    FVector Advance(float Gravity)
    {
        if(CustomGravity>=0.f) Velocity.Z-=CustomGravity*Step*Gravity/2.05;
        else if(bRelay && Kind==1) Velocity.Z-=860.*Step*Gravity/2.05;
        else if(!bRelay && Kind==Comet) Velocity.Z-=860.*Step*Gravity/2.05;
        return At+Velocity*Step;
    }
    bool Bounce(FVector Normal)
    {
        const int32 Limit=CustomMaxBounces>=0?CustomMaxBounces:(bRelay?(Kind==1?3:0):(Kind==Comet?4:0));
        if(Limit<=0 || Bounces>=Limit || StepsLeft<=0) return false;
        Velocity=Velocity.MirrorByVector(Normal)*.72;
        ++Bounces;
        return true;
    }
    void OpenField(){Field=true; StepsLeft=180;}
    bool FieldPulse()
    {
        if(StepsLeft<=0) return false;
        const bool Active=StepsLeft%30==0;
        --StepsLeft;
        return Active;
    }
};

// Keep fan directions centered even when viewing vertically.
FVector Fan(const FVector& Aim,int32 Lane)
{
    const FVector Across=Aim.Rotation().RotateVector(FVector::RightVector);
    return (Aim+Across*(.072*Lane)).GetSafeNormal();
}

// Authentic 2D circular pellet spread cone (Q3 11-pellet shotgun / CS 8-pellet buckshot).
FVector ShotgunCone(const FVector& Aim,int32 Index,int32 Total,double MaxSpread)
{
    const FVector Forward=Aim.GetSafeNormal();
    if(Index<=0 || Total<=1 || Forward.IsNearlyZero()) return Forward;
    const FVector Side=Forward.Rotation().RotateVector(FVector::RightVector);
    const FVector Up=FVector::CrossProduct(Side,Forward).GetSafeNormal();
    // Inner ring (first 4 pellets) + outer ring (remaining pellets) for realistic 2D buckshot density.
    const int32 InnerCount=FMath::Min(4,Total-1);
    double Radius=MaxSpread;
    double Angle=0.;
    if(Index<=InnerCount){
        Radius=MaxSpread*0.48;
        Angle=UE_TWO_PI*(Index-1)/InnerCount+0.39;
    }else{
        const int32 OuterIdx=Index-InnerCount-1;
        const int32 OuterCount=FMath::Max(1,Total-1-InnerCount);
        Radius=MaxSpread;
        Angle=UE_TWO_PI*OuterIdx/OuterCount;
    }
    return (Forward+(Side*FMath::Cos(Angle)+Up*FMath::Sin(Angle))*Radius).GetSafeNormal();
}

int32 Points(int32 Max,double Distance,double Range)
{
    if(Distance>Range) return 0;
    return FMath::Max(1,FMath::RoundToInt(Max*(1.-.75*Distance/Range)));
}

// Flux uses a 90-degree forward sweep. Only radial explosions lose damage
// with distance. Both paths still require an unobstructed trace to the target.
int32 ContactPoints(int32 Max,const FVector& Delta,double Range,const FVector* Sweep)
{
    if(!Sweep) return Points(Max,Delta.Size(),Range);
    if(Delta.SizeSquared()>Range*Range || FVector::DotProduct(*Sweep,Delta.GetSafeNormal())<UE_INV_SQRT_2) return 0;
    return Max;
}

// Only stock Comet and Vortex have a self-damage rule. Resolve it once at
// detonation, after direct and area contacts, never on a grenade bounce.
void OwnerBlast(AArenaMode& Mode,AArenaRunner* Hero,const FMoving& Orb,double Radius,int32 Peak)
{
    if(!Hero || Orb.bRelay || Orb.CustomDamage || (Orb.Kind!=Comet && Orb.Kind!=Vortex) ||
       Hero->Health<=0 || Hero->ProtectedNow() || Mode.Match->Winner>=0 ||
       ArenaCatalog::Profile(Mode.Match)!=TEXT("arena")) return;
    const FVector Center=Hero->GetActorLocation();
    const int32 Splash=Points(Peak,FVector::Distance(Orb.At,Center),Radius);
    if(!Splash) return;
    // A fuse can expire inside the owner's capsule. Ignore the owner while
    // testing cover, then use the explosion's actual origin for wound direction.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaOwnerBlast),false,Hero);
    if(Mode.GetWorld()->LineTraceTestByChannel(Orb.At,Center,ECC_Visibility,Query)) return;
    const FHitResult Hit=ArenaBlast::Contact(*Hero,Orb.At);
    // Half splash before armor, routed as environmental damage so team
    // immunity stays intact and a self-elimination never grants a frag.
    Mode.HurtPlayer(Hero,FMath::Max(1,Splash/2),nullptr,&Hit,Orb.Heavy,true,false,Orb.FatalSource(),true);
    if(Hero->Health>0) Mode.BoostFromBlast(Hero,Orb.At);
}

// A player behind cover cannot consume a mine through the wall.
bool VisibleMineTarget(const AArenaMode& Mode,ACharacter* Source,FVector From,AActor* Target,FVector At)
{
    if(FVector::DistSquared(From,At)>135.*135.) return false;
    FHitResult Contact;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(CircuitMine),false,Source);
    if(!Source->IsA<AArenaRunner>()) for(AImpactRig* Rig:Mode.Bots) Params.AddIgnoredActor(Rig);
    return Mode.GetWorld()->LineTraceSingleByChannel(Contact,From,At,ECC_Visibility,Params) &&
           Contact.GetActor()==Target;
}

// A direct contact already scored. Other players and rigs need an
// unobstructed line from the center of the effect to their own collider.
template<typename Apply>
int32 Around(AArenaMode& Mode,ACharacter* Owner,FVector Center,double Range,int32 Max,
             const AActor* Direct,Apply&& Resolve,const FVector* Sweep=nullptr)
{
    int32 Count=0;
    auto Visit=[&](AActor* Other,const FVector& At){
        if(Other==Owner || Other==Direct || Mode.Match->Winner>=0) return;
        const int32 Value=ContactPoints(Max,At-Center,Range,Sweep);
        if(!Value) return;
        FHitResult Contact;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaField),false,Owner);
        if(!Owner->IsA<AArenaRunner>()) for(AImpactRig* Rig:Mode.Bots) Params.AddIgnoredActor(Rig);
        Mode.GetWorld()->LineTraceSingleByChannel(Contact,Center,At,ECC_Visibility,Params);
        if(Contact.GetActor()!=Other || !Contact.bBlockingHit) return;
        Resolve((At-Center).GetSafeNormal(),Contact,Value);
        ++Count;
    };
    const auto* RunnerOwner=Cast<AArenaRunner>(Owner);
    for(AArenaRunner* Other:Mode.Players){
        if(!IsValid(Other) || Other->Health<=0 || Other->Frozen || Other->ProtectedNow()) continue;
        if(Mode.Match->TeamGame() && RunnerOwner && RunnerOwner->Scorecard() && Other->Scorecard() &&
           RunnerOwner->Scorecard()->Team==Other->Scorecard()->Team) continue;
        Visit(Other,Other->GetActorLocation());
    }
    if(!RunnerOwner) return Count;
    for(AImpactRig* Rig:Mode.Bots){
        if(!IsValid(Rig) || Rig->Fallen || !IsValid(Rig->Body)) continue;
        Visit(Rig,Rig->Body->GetComponentLocation()+FVector(0,0,95));
    }
    Mode.DamageModeActorsInRadius(Center,Range,Max,Owner,Direct);
    return Count;
}
}

struct FArenaCoreSim
{
    TArray<ArenaCorePlay::FMoving> Moving;
    TArray<ArenaCorePlay::FCircuitOrb> Circuit;
    // Tracks unbounced point-blank Flak shard trauma per victim within 160 ms
    // so multi-shard blasts tear limbs and gib while single ricochets stay ordinary.
    TMap<TWeakObjectPtr<AActor>, TPair<double, int32>> RecentFlakHits;
    bool UpdatingCircuit=false;

    static void EvaluateFlakTrauma(int32 Bounces,int32 ShardDmg,double Now,TPair<double,int32>& Entry,bool& OutTearLimb,EArenaFatalSource& OutFatal)
    {
        if(Bounces>0){
            OutTearLimb=false;
            OutFatal=EArenaFatalSource::Ordinary;
            return;
        }
        if(Entry.Value<=0 || (Now-Entry.Key)>0.16){
            Entry.Key=Now;
            Entry.Value=ShardDmg;
        }else{
            Entry.Key=Now;
            Entry.Value+=ShardDmg;
        }
        OutTearLimb=(Entry.Value>=48);
        OutFatal=(Entry.Value>=64)?EArenaFatalSource::Explosion:EArenaFatalSource::Ordinary;
    }

    static bool FindSafeTranslocatorSpot(UWorld* World,ACharacter* Who,const FVector& BeaconAt,const FVector& SurfaceNormal,FVector& OutDest,
        bool bAllowEnemyTelefrag=false,const AArenaState* State=nullptr)
    {
        if(!World || !Who) return false;
        const UCapsuleComponent* Cap=Who->GetCapsuleComponent();
        const float Radius=Cap?Cap->GetScaledCapsuleRadius():34.f;
        const float HalfH=Cap?Cap->GetScaledCapsuleHalfHeight():88.f;
        const FVector N=SurfaceNormal.IsNearlyZero()?FVector::UpVector:SurfaceNormal.GetSafeNormal();
        const FVector Candidates[]={
            BeaconAt+N*(Radius+4.f)+FVector(0,0,FMath::Max(0.0,HalfH-N.Z*Radius)),
            BeaconAt+FVector(0,0,HalfH+4.f),
            BeaconAt+N*(Radius+16.f)+FVector(0,0,HalfH*0.5),
            BeaconAt+N*(Radius+24.f)-FVector(0,0,HalfH+4.f)
        };
        const int32 CandidateCount=(N.Z<-0.5f)?4:(FMath::Abs(N.Z)<0.5f?3:2);
        FCollisionObjectQueryParams StaticOnly;
        StaticOnly.AddObjectTypesToQuery(ECC_WorldStatic);
        StaticOnly.AddObjectTypesToQuery(ECC_WorldDynamic);
        FCollisionObjectQueryParams PawnOnly;
        PawnOnly.AddObjectTypesToQuery(ECC_Pawn);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(TranslocatorFit),false,Who);
        const FCollisionShape Fit=FCollisionShape::MakeCapsule(FMath::Max(4.f,Radius-1.f),FMath::Max(8.f,HalfH-1.f));
        const auto* SelfRunner=Cast<AArenaRunner>(Who);
        const auto* SelfCard=SelfRunner?SelfRunner->Scorecard():nullptr;
        auto ClassifyBlockers=[&](const FVector& At,bool& bOutFriendly,bool& bOutEnemy){
            bOutFriendly=false;
            bOutEnemy=false;
            TArray<FOverlapResult> Hits;
            World->OverlapMultiByObjectType(Hits,At,FQuat::Identity,PawnOnly,Fit,Query);
            for(const FOverlapResult& Ov:Hits){
                if(const auto* Other=Cast<AArenaRunner>(Ov.GetActor())){
                    if(!IsValid(Other) || Other==SelfRunner || Other->Health<=0 || Other->Frozen) continue;
                    const bool bSameTeam=State && State->TeamGame() && SelfCard && Other->Scorecard() &&
                        Other->Scorecard()->Team==SelfCard->Team;
                    if(bSameTeam) bOutFriendly=true;
                    else bOutEnemy=true;
                }else if(const auto* Rig=Cast<AImpactRig>(Ov.GetActor())){
                    if(IsValid(Rig) && !Rig->Fallen && SelfRunner) bOutEnemy=true;
                }
            }
        };
        for(int32 CIdx=0;CIdx<CandidateCount;++CIdx){
            const FVector& Cand=Candidates[CIdx];
            // Never teleport into walls, floors, or low ceilings.
            if(World->OverlapAnyTestByObjectType(Cand,FQuat::Identity,StaticOnly,Fit,Query)) continue;
            bool bFriendly=false,bEnemy=false;
            ClassifyBlockers(Cand,bFriendly,bEnemy);
            if(bFriendly){
                FVector Refined=Cand;
                if(World->FindTeleportSpot(Who,Refined,Who->GetActorRotation()) &&
                   FVector::DistSquared(Refined,BeaconAt)<=FMath::Square(160.f) &&
                   !World->OverlapAnyTestByObjectType(Refined,FQuat::Identity,StaticOnly,Fit,Query)){
                    bool bRefinedFriendly=false,bRefinedEnemy=false;
                    ClassifyBlockers(Refined,bRefinedFriendly,bRefinedEnemy);
                    if(!bRefinedFriendly && (bAllowEnemyTelefrag || !bRefinedEnemy)){
                        OutDest=Refined;
                        return true;
                    }
                }
                continue;
            }
            if(bEnemy){
                // Classic UT99 rule: when geometry is clear and only an enemy occupies the spot,
                // land directly on them to telefrag instead of nudging away or rejecting.
                if(bAllowEnemyTelefrag){
                    OutDest=Cand;
                    return true;
                }
                continue;
            }
            FVector Refined=Cand;
            if(World->FindTeleportSpot(Who,Refined,Who->GetActorRotation()) &&
               FVector::DistSquared(Refined,BeaconAt)<=FMath::Square(160.f) &&
               !World->OverlapAnyTestByObjectType(Refined,FQuat::Identity,StaticOnly,Fit,Query)){
                bool bRefinedFriendly=false,bRefinedEnemy=false;
                ClassifyBlockers(Refined,bRefinedFriendly,bRefinedEnemy);
                if(!bRefinedFriendly && (bAllowEnemyTelefrag || !bRefinedEnemy)){
                    OutDest=Refined;
                    return true;
                }
            }
            OutDest=Cand;
            return true;
        }
        return false;
    }

    bool RoomFor(uint8 Slot,bool Alternate) const
    {
        if(Slot>=CircuitPlay::Count || UpdatingCircuit) return false;
        const auto R=CircuitPlay::Rule(Slot,Alternate);
        if(!R.Steps) return true;
        // Reserve the eventual fan at launch, so a full arena cannot truncate
        // a split after the player's charge has already been consumed.
        CircuitPlay::FFlight Launch;
        Launch.Kind=Slot;
        Launch.Alternate=Alternate;
        int32 Reserved=Moving.Num()+R.Count*FMath::Max(1,Launch.Children());
        for(const auto& Orb:Circuit) Reserved+=FMath::Max(1,Orb.Path.Children());
        return Reserved<=ArenaCorePlay::MaxOrbs;
    }

    // Only the same owner's current life can energize a live Nexus. Select
    // the closest one along the ray, independent of removal-by-swap order.
    int32 NexusOnLine(const ACharacter* Who,uint32 Life,FVector From,FVector To) const
    {
        int32 Found=INDEX_NONE;
        double Best=0;
        for(int32 I=0;I<Circuit.Num();++I){
            const auto& Orb=Circuit[I];
            const auto& P=Orb.Path;
            if(Orb.Owner.Get()!=Who || Orb.Life!=Life || P.Kind!=CircuitPlay::Nexus ||
               !P.Alternate || P.StepsLeft<=0 || !CircuitPlay::Intersects(From,To,P.At)) continue;
            const double Along=FVector::DotProduct(P.At-From,To-From);
            if(Found==INDEX_NONE || Along<Best){Found=I; Best=Along;}
        }
        return Found;
    }
    double Carry=0;
    int32 TakeSteps(float Dt)
    {
        Carry+=FMath::Clamp(double(Dt),0.,.25);
        const int32 Steps=FMath::FloorToInt(Carry/ArenaCorePlay::Step);
        Carry-=Steps*ArenaCorePlay::Step;
        return Steps;
    }
};

bool AArenaMode::LoadWeaponPack(const FString& FileOrJson, FString& OutError)
{
    FArenaWeaponPack Parsed;
    const bool bOk = FileOrJson.TrimStart().StartsWith(TEXT("{"))
        ? FArenaWeaponPack::ParseAndValidate(FileOrJson, Parsed, OutError)
        : FArenaWeaponPack::LoadFromFile(FileOrJson, Parsed, OutError);
    if (!bOk) return false;
    ActiveWeaponPack = MoveTemp(Parsed);
    return true;
}

bool AArenaMode::CircuitCapacity(uint8 Slot,bool Alternate) const
{
    return Slot<CircuitPlay::Count && (!CoreSim || CoreSim->RoomFor(Slot,Alternate));
}

bool AArenaMode::PlayCore(ACharacter* Who,uint8 Core,bool Heavy,FVector Start,FVector Aim)
{
    using namespace ArenaCorePlay;
    const bool IsCircuit=Match && ArenaCatalog::Profile(Match)==TEXT("circuit");
    if(!IsCircuit && Core>BFG10K) return false;
    if(!HasAuthority() || !Match || Match->bLobbyOpen || Match->Winner>=0 || Match->Warmup>0 ||
       !IsValid(Who)) return true;
    auto* Hero=Cast<AArenaRunner>(Who);
    const int32 Bot=Hero?INDEX_NONE:Guides.IndexOfByKey(Who);
    if(Hero){
        if(!Players.Contains(Hero) || Hero->Health<=0 || !AllowContact(Hero)) return true;
    }else if(!Stats.IsValidIndex(Bot) || Stats[Bot].HP<=0) return true;
    // A fan, field or bouncing effect can resolve repeatedly. Only its
    // initial activation owns the sound and consumes a voice.
    auto* CircuitGear=IsCircuit && Hero?Hero->FindComponentByClass<UArenaGear>():nullptr;
    if(IsCircuit){
        if(!CircuitCapacity(Core,Heavy) || Start.ContainsNaN() || Aim.ContainsNaN() || Aim.IsNearlyZero() ||
           (Hero && (Hero->Frozen || !Hero->GetController() || !CircuitGear))) return true;
    }else if(Core==Comet || Core==Vortex || Core==Eclipse || Core==BFG10K){
        if((Hero && !Hero->FindComponentByClass<UArenaGear>()) ||
           (CoreSim && CoreSim->Moving.Num()>=MaxOrbs)) return true;
    }
    // Commit exactly once after validation, even on a headless server with no art pool.
    const bool DuetShot=CircuitGear && Core==CircuitPlay::Duet;
    if(DuetShot) CircuitGear->CommitDuetShot();
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && (!Hero || Hero->Scorecard()))
        Pool->PresentAction(Start,Hero?Hero->Scorecard()->GetPlayerId():AArenaState::BotId(Bot),Core,Heavy,
                            false,DuetShot && CircuitGear->CommittedDuetLeft());
    if(IsCircuit){
        const auto R=CircuitPlay::Rule(Core,Heavy);
        const uint32 Life=Hero?CircuitGear->InventoryLife():uint32(Stats[Bot].Life);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitProof")))
            UE_LOG(LogTemp,Display,TEXT("CIRCUIT cast slot=%d alt=%d lanes=%d steps=%d"),
                int32(Core),int32(Heavy),int32(R.Count),int32(R.Steps));
#endif
        if(Core==CircuitPlay::ImpactHammer){
            const FVector Center=Who->GetActorLocation();
            bool First=true,SurfaceDrawn=false;
            Around(*this,Who,Center,R.Range,R.Value,nullptr,
                [&](FVector Dir,const FHitResult& Hit,int32 Value){
                    ResolveCore(Who,Heavy,Center,Dir,Hit,Value,First,Core,false,First,true,EArenaFatalSource::Ordinary);
#if WITH_EDITOR
                    if(Hero) ArenaReactionReel::ObserveFlux(*this,Hero,Hit.GetActor(),Value);
#endif
                    First=false;
                },&Aim);
            if(!Heavy){
                FHitResult Surface;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(ImpactHammerJump),false,Who);
                if(Hero && GetWorld()->LineTraceSingleByChannel(Surface,Start,Start+Aim*160.,ECC_Visibility,Q)){
                    Hero->LaunchCharacter(-Aim*760.+FVector(0,0,260.),false,true);
                    if(First){
                        if(auto* Art=Match->FindComponentByClass<UArenaGearPool>()){
                            Art->PresentPulse(Who,Start,Surface.ImpactPoint,Surface.ImpactNormal,Heavy,Core,false,&Surface);
                            SurfaceDrawn=true;
                        }
                    }
                }
            }else if(CoreSim){
                for(auto& Orb:CoreSim->Circuit){
                    if(Orb.Owner.Get()==Who || Orb.Path.Field || Orb.Path.Kind==CircuitPlay::Translocator) continue;
                    const FVector Delta=Orb.Path.At-Start;
                    if(Delta.SizeSquared()<=260.*260. && FVector::DotProduct(Delta.GetSafeNormal(),Aim)>0.5){
                        const double Speed=FMath::Max(800.,Orb.Path.Velocity.Size());
                        Orb.Path.Velocity=Aim.GetSafeNormal()*Speed;
                        // A parry is a change of course, never another muzzle launch.
                        // Release only the displaced pilot. Changing damage credit
                        // must not give the defender a steering link to the Crown.
                        if(Orb.Path.Kind==CircuitPlay::Crown && Orb.Path.Alternate){
                            if(auto* Pilot=Cast<AArenaRunner>(Orb.Owner.Get()); Pilot && Pilot->GuidedMissileId==Orb.NetId){
                                Pilot->GuidedMissileId=0;
                                Pilot->ForceNetUpdate();
                            }
                            Orb.bGuidanceLost=true;
                        }
                        Orb.bParryPending=true;
                        Orb.Exit.Player=INDEX_NONE;
                        Orb.Exit.Pose.Reset();
                        Orb.Exit.Finished=true;
                        Orb.Owner=Who;
                        Orb.Gear=CircuitGear;
                        Orb.Life=Life;
                    }
                }
            }
            if(First) ResolveCore(Who,Heavy,Start,Aim*(R.Range/4000.),FHitResult(),1,true,Core,false,!SurfaceDrawn);
            if(Hero) Hero->Feedback(Heavy?4:5);
            return true;
        }
        if(Core==CircuitPlay::Translocator){
            if(!Heavy){
                if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
                for(int32 I=CoreSim->Circuit.Num()-1;I>=0;--I){
                    const auto& Existing=CoreSim->Circuit[I];
                    if(Existing.Owner.Get()==Who && Existing.Path.Kind==CircuitPlay::Translocator){
                        CoreSim->Circuit[I].Retire();
                        CoreSim->Circuit.RemoveAtSwap(I);
                    }
                }
            }else{
                if(!CoreSim) return true;
                int32 FoundIdx=INDEX_NONE;
                for(int32 I=0;I<CoreSim->Circuit.Num();++I){
                    const auto& Existing=CoreSim->Circuit[I];
                    if(Existing.Owner.Get()==Who && Existing.Life==Life && Existing.Path.Kind==CircuitPlay::Translocator){
                        FoundIdx=I;
                        break;
                    }
                }
                if(FoundIdx==INDEX_NONE) return true;
                const FVector BeaconAt=CoreSim->Circuit[FoundIdx].Path.At;
                const FVector Normal=CoreSim->Circuit[FoundIdx].Path.SurfaceNormal;
                FVector Dest=BeaconAt;
                if(!FArenaCoreSim::FindSafeTranslocatorSpot(GetWorld(),Who,BeaconAt,Normal,Dest,true,Match)){
                    if(Hero) Hero->Feedback(2);
                    return true;
                }
#if WITH_EDITOR
                const uint32 BeaconId=CoreSim->Circuit[FoundIdx].NetId;
#endif
                CoreSim->Circuit[FoundIdx].Retire();
                CoreSim->Circuit.RemoveAtSwap(FoundIdx);
                // Classic UT99 CTF rule: translocating drops any carried flag at the departure point.
                if(Hero && Match->TeamGame() && Match->Flags.Num()==2 && Hero->Scorecard())
                    ReleaseFlags(Hero->Scorecard()->GetPlayerId(),false);
                // Classic UT99 telefrag: kill any living enemy overlapping the clear destination capsule, ignoring armor.
                const UCapsuleComponent* SelfCap=Who->GetCapsuleComponent();
                const float SelfR=SelfCap?SelfCap->GetScaledCapsuleRadius():34.f;
                const float SelfH=SelfCap?SelfCap->GetScaledCapsuleHalfHeight():88.f;
                TArray<AActor*,TInlineAllocator<4>> Telefragged;
                if(Hero){
                    for(AArenaRunner* Other:Players){
                        if(!IsValid(Other) || Other==Hero || Other->Health<=0 || Other->Frozen || Other->ProtectedNow()) continue;
                        if(Match->TeamGame() && Hero->Scorecard() && Other->Scorecard() &&
                           Hero->Scorecard()->Team==Other->Scorecard()->Team) continue;
                        const UCapsuleComponent* OtherCap=Other->GetCapsuleComponent();
                        const float OtherR=OtherCap?OtherCap->GetScaledCapsuleRadius():34.f;
                        const float OtherH=OtherCap?OtherCap->GetScaledCapsuleHalfHeight():88.f;
                        const FVector Delta=Other->GetActorLocation()-Dest;
                        if(Delta.SizeSquared2D()<=FMath::Square(SelfR+OtherR+4.f) &&
                           FMath::Abs(Delta.Z)<=SelfH+OtherH+4.f){
                            FHitResult Hit=ArenaBlast::Contact(*Other,Start);
                            HurtPlayer(Other,TranslocatorTelefragDamage,Hero,&Hit,true,true,true,EArenaFatalSource::Explosion);
                            Telefragged.Add(Other);
                        }
                    }
                }
                if(Who->SetActorLocation(Dest,false,nullptr,ETeleportType::TeleportPhysics)){
#if WITH_EDITOR
                    if(Hero) ArenaReactionReel::ObserveBeacon(Hero,true,BeaconId);
#endif
                }
                if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                    Pool->PresentPulse(Who,Start,Dest,FVector::UpVector,true,Core,true);
                Around(*this,Who,Dest,95.,R.Value,Telefragged.Num()==1?Telefragged[0]:nullptr,
                    [&](FVector Dir,const FHitResult& Hit,int32 Value){
                        if(Telefragged.Contains(Hit.GetActor())) return;
                        ResolveCore(Who,true,Dest,Dir,Hit,Value,false,Core,true,false,true,EArenaFatalSource::Explosion);
                    });
                if(Hero) Hero->Feedback(Telefragged.IsEmpty()?5:9);
                return true;
            }
        }
        if(R.Steps){
            if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
            for(int32 Lane=0;Lane<R.Count;++Lane){
                FCircuitOrb Orb;
                if(!Orb.Path.Start(Core,Heavy,Start,Aim,Lane)) continue;
                if(Hero && Hero->Scorecard()) Orb.Exit.Player=Hero->Scorecard()->GetPlayerId();
                else if(!Hero) Orb.Exit.Player=AArenaState::BotId(Bot);
                Orb.LaunchPoint=Start;
                Orb.Owner=Who;
                Orb.Gear=CircuitGear;
                Orb.Life=Life;
                Orb.NetId=++NextOrbId;
                if(Core==CircuitPlay::Translocator){
#if WITH_EDITOR
                    if(Hero) ArenaReactionReel::ObserveBeacon(Hero,false,Orb.NetId);
#endif
                    if(Hero && Hero->Scorecard()) Orb.BeaconOwner=Hero->Scorecard()->GetPlayerId();
                    else if(!Hero && Stats.IsValidIndex(Bot)) Orb.BeaconOwner=AArenaState::BotId(Bot);
                    // The cradle empties immediately on acceptance. Start the matching
                    // visible disc now even if this frame's simulation tick already ran.
                    if(GetNetMode()!=NM_DedicatedServer) Orb.Present(*this,0.f);
                }
                if(Core==CircuitPlay::Crown && Heavy && Hero){
                    Hero->GuidedMissileId=Orb.NetId;
                    Hero->ForceNetUpdate();
                }
                if(!Lane && CircuitGear){
                    if(Core==CircuitPlay::Vault) CircuitGear->ShowLoadRelease(Core,Heavy?Orb.Path.ChargeCount:1);
                    if(Core==CircuitPlay::Wisp) CircuitGear->ShowLoadRelease(Core,R.Count,Heavy);
                }
#if WITH_EDITOR
                if(Core==CircuitPlay::Vault && Hero)
                    Orb.ReelRoot=ArenaReactionReel::VaultLaunch(Hero,Orb.Life,Orb.NetId,Heavy,Heavy?Orb.Path.ChargeCount:1);
#endif
                CoreSim->Circuit.Add(MoveTemp(Orb));
            }
            if(Hero) Hero->Feedback(Heavy?5:4);
            return true;
        }
        for(int32 Lane=0;Lane<R.Count && Match->Winner<0;++Lane){
            const FVector Direction=CircuitPlay::Direction(Core,Heavy,Aim,Lane,FMath::RoundToInt(Match->Elapsed*1000.f));
            const FVector End=Start+Direction*R.Range;
            FHitResult Contact;
            bool Through=false;
            {
                FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Hero,Players);
                Through=TraceArenaPulse(Start,End,Who,Contact);
            }
            if(Core==CircuitPlay::Nexus && CoreSim){
                const FVector Limit=Contact.bBlockingHit?FVector(Contact.ImpactPoint):End;
                const int32 Index=CoreSim->NexusOnLine(Who,Life,Start,Limit);
                if(Index!=INDEX_NONE){
                    const FVector Center=CoreSim->Circuit[Index].Path.At;
                    // The radius tolerance cannot reach around a corner. Only
                    // break a crossed pane on the route actually resolved.
                    FHitResult Block;
                    bool Crossed=false;
                    {
                        FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Hero,Players);
                        Crossed=TraceArenaPulse(Start,Center,Who,Block);
                    }
                    if(!Block.bBlockingHit){
                        CoreSim->Circuit[Index].Retire();
                        CoreSim->Circuit.RemoveAtSwap(Index);
#if WITH_EDITOR
                        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitProof")))
                            UE_LOG(LogTemp,Display,TEXT("CIRCUIT event=combo slot=%d alt=0"),int32(Core));
#endif
                        if(Crossed) BreakWindow();
                        if(Hero) Hero->Feedback(4);
                        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                            Pool->PresentPulse(Who,Start,Center,-Direction,true,Core,true);
                        Around(*this,Who,Center,R.Radius,R.Area,nullptr,
                            [&](FVector Dir,const FHitResult& Hit,int32 Value){
                                ResolveCore(Who,true,Center,Dir,Hit,Value,false,Core,true,false,true,EArenaFatalSource::Explosion);
                            });
                        return true;
                    }
                }
            }
            if(Through) BreakWindow();
            if(InterceptGuidedMissile(Who,Start,Contact.bBlockingHit?FVector(Contact.ImpactPoint):End)) return true;
            ResolveCore(Who,Heavy,Start,Direction*(R.Range/4000.),Contact,R.Value,Lane==0,Core,
                false,true,true,CircuitSource(Core,Heavy));
        }
        return true;
    }
    auto CastLine=[&](const FVector& Direction,double Range,int32 Value,bool Announce=true,bool AllowHeadshot=true,int32 Pellets=1){
        FHitResult Contact;
        bool bWindowHit=false;
        {
            FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Hero,Players);
            bWindowHit=TraceArenaPulse(Start,Start+Direction*Range,Who,Contact);
        }
        if(bWindowHit) BreakWindow();
        if(Hero && Heavy && Core==ArenaCorePlay::Pulse) BoostFromContact(Hero,Contact);
        const FVector DrawAim=Contact.bBlockingHit?Direction:Direction*(Range/4000.);
        ResolveCore(Who,Heavy,Start,DrawAim,Contact,Value,Announce,255,false,true,AllowHeadshot,
            ArenaFinisher::Volley(Start,Contact,Pellets));
    };
    // Data-driven community JSON weapon override (WORKSHOP-12). Unloading restores stock switch(Core).
    if(ActiveWeaponPack.IsActive()){
        if(const FArenaWeaponDef* Custom=ActiveWeaponPack.FindSlot(Core)){
            const int32 ScaledDmg=FMath::Max(1,FMath::RoundToInt(Custom->Damage*ActiveWeaponPack.Mutators.DamageScale));
            switch(Custom->FireMode){
            case EArenaWeaponFireMode::Hitscan:
            case EArenaWeaponFireMode::Beam:
                CastLine(Aim,Custom->RangeCm,ScaledDmg,true);
                return true;
            case EArenaWeaponFireMode::Pellets:{
                const int32 Count=FMath::Clamp(Custom->PelletCount,1,12);
                const float Half=(Count-1)*0.5f;
                for(int32 I=0;I<Count && Match->Winner<0;++I){
                    const int32 Lane=FMath::RoundToInt(I-Half);
                    CastLine(Fan(Aim,Lane),Custom->RangeCm,ScaledDmg,I==0,true,Count);
                }
                return true;}
            case EArenaWeaponFireMode::Melee:
            case EArenaWeaponFireMode::AreaField:{
                const FVector Center=Who->GetActorLocation();
                const float Radius=Custom->SplashRadius>0.f?Custom->SplashRadius:240.f;
                bool First=true;
                const int32 Hits=Around(*this,Who,Center,Radius,ScaledDmg,nullptr,
                    [&](FVector Dir,const FHitResult& Contact,int32 Value){
                        ResolveCore(Who,Heavy,Center,Dir,Contact,Value,First,255,true);
                        First=false;
                    });
                if(!Hits) ResolveCore(Who,Heavy,Start,Aim*.05,FHitResult(),1);
                return true;}
            case EArenaWeaponFireMode::Projectile:{
                auto* Gear=Hero?Hero->FindComponentByClass<UArenaGear>():nullptr;
                if((Hero && !Gear) || (!Hero && !Stats.IsValidIndex(Bot)) || (CoreSim && CoreSim->Moving.Num()>=MaxOrbs)) return true;
                if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
                FMoving& Orb=CoreSim->Moving.AddDefaulted_GetRef();
                if(Hero && Hero->Scorecard()) Orb.Exit.Player=Hero->Scorecard()->GetPlayerId();
                else if(!Hero) Orb.Exit.Player=AArenaState::BotId(Bot);
                Orb.Owner=Who;
                Orb.RunnerGear=Gear;
                Orb.OwnerLife=Gear?Gear->InventoryLife():uint32(Stats[Bot].Life);
                Orb.NetId=++NextOrbId;
                Orb.Kind=Core;
                Orb.Heavy=Heavy;
                Orb.At=Start;
                Orb.Velocity=Aim*Custom->ProjectileSpeed;
                Orb.StepsLeft=FMath::Clamp(FMath::RoundToInt(Custom->RangeCm/FMath::Max(300.f,Custom->ProjectileSpeed)*120.f),48,480);
                Orb.CustomMaxBounces=Custom->MaxBounces;
                Orb.CustomGravity=Custom->ProjectileGravity;
                Orb.CustomSplash=Custom->SplashRadius;
                Orb.CustomDamage=ScaledDmg;
                if(GetNetMode()!=NM_DedicatedServer){
                    const FLinearColor Tint=ArenaCatalog::Base[FMath::Clamp<int32>(Core,0,Eclipse)].Tint;
                    auto* Shape=Panel(Start,FVector(26.),Tint,11,false);
                    if(Shape){
                        Shape->SetStaticMesh(Match->Sphere);
                        ArenaProjectileArt::Dress(Shape,Match,Core,false,false);
                        Orb.Visual=Shape;
                    }
                }
                if(Hero) Hero->Feedback(Heavy?5:4);
                return true;}
            }
        }
    }
    const auto& Item=ArenaCatalog::Base[Core];
    const int32 Damage=Heavy?Item.Secondary:Item.Primary;
    switch(Core){
    case ArenaCorePlay::Pulse:
        // Only community timing profiles expose alternate fire for Pulse.
        CastLine(Heavy?Aim:FMath::VRandCone(Aim,FMath::DegreesToRadians(.15f)),Item.BotRange,Damage);
        break;
    case Tide:
        // Each pellet deals a flat amount, including on a head contact.
        for(int32 I=0;I<11;++I){
            if(Match->Winner>=0) break;
            CastLine(ShotgunCone(Aim,I,11,0.068),Item.BotRange,Damage,I==0,false,11);
        }
        break;
    case Nova:
        CastLine(FMath::VRandCone(Aim,FMath::DegreesToRadians(.4f)),Item.BotRange,Damage);
        break;
    case Flux:{
        const FVector Center=Who->GetActorLocation();
        bool First=true;
        const int32 Hits=Around(*this,Who,Center,Item.BotRange,Damage,nullptr,
            [&](FVector Dir,const FHitResult& Contact,int32 Value){
                ResolveCore(Who,Heavy,Center,Dir,Contact,Value,First,255,true);
#if WITH_EDITOR
                if(Hero) ArenaReactionReel::ObserveFlux(*this,Hero,Contact.GetActor(),Value);
#endif
                First=false;
            },&Aim);
        if(!Hits) ResolveCore(Who,Heavy,Start,Aim*(Item.BotRange/4000.),FHitResult(),1);
        break;}
    case Arc:
        // Q3A WP_LIGHTNING 768 u @ 2.56 cm/u (1966 cm from ArenaCatalog::Base[Arc].BotRange).
        CastLine(Aim,Item.BotRange,Heavy?11:8,true,false);
        break;
    case Prism:{
        // Quake III Railgun: instant piercing beam across up to MAX_RAIL_HITS (4) aligned targets!
        TArray<FHitResult> RailHits;
        bool BrokeGlass=false;
        {
            FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Hero,Players);
            TraceRailBeam(Start,Start+Aim*8000,Who,RailHits,BrokeGlass);
        }
        if(BrokeGlass) BreakWindow();
        int32 CountedHits=0;
        int32 CapIndex=RailHits.Num();
        bool bCappedAtMax=false;
        for(int32 I=0;I<RailHits.Num();++I){
            AActor* HitActor=RailHits[I].GetActor();
            const bool bTarget=Cast<AArenaRunner>(HitActor) || Cast<AImpactRig>(HitActor);
            if(!bTarget){ CapIndex=I+1; break; }
            bool bFriendly=false;
            if(const auto* Target=Cast<AArenaRunner>(HitActor)){
                bFriendly=Match->TeamGame() && Hero && Hero->Scorecard() && Target->Scorecard() &&
                    Hero->Scorecard()->Team==Target->Scorecard()->Team;
            }
            if(!bFriendly){
                ++CountedHits;
                if(CountedHits>=MaxRailHits){
                    CapIndex=I+1;
                    bCappedAtMax=(CapIndex<RailHits.Num());
                    break;
                }
            }
        }
        // A piercing shot has one visual path, regardless of damage recipients.
        // Draw it before a lethal hit can end the match.
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>()){
            const auto* LastHit=CapIndex>0?&RailHits[CapIndex-1]:nullptr;
            const auto* Stop=(!LastHit || (!bCappedAtMax && Cast<AArenaRunner>(LastHit->GetActor()))) ? nullptr : LastHit;
            Pool->PresentPulse(Who,Start,Stop?FVector(Stop->ImpactPoint):Start+Aim*8000,
                Stop?FVector(Stop->ImpactNormal):FVector::ZeroVector,Heavy,Core);
        }
        if(CapIndex==0) ResolveCore(Who,Heavy,Start,Aim*2.,FHitResult(),Heavy?120:100,true,255,false,false);
        bool bAnnouncedAction=false;
        for(int32 I=0;I<CapIndex && Match->Winner<0;++I){
            bool bFriendly=false;
            if(const auto* Target=Cast<AArenaRunner>(RailHits[I].GetActor())){
                bFriendly=Match->TeamGame() && Hero && Hero->Scorecard() && Target->Scorecard() &&
                    Hero->Scorecard()->Team==Target->Scorecard()->Team;
            }
            const bool bAnnounce=!bAnnouncedAction && !bFriendly;
            if(bAnnounce) bAnnouncedAction=true;
            ResolveCore(Who,Heavy,Start,Aim,RailHits[I],Heavy?120:100,bAnnounce,255,false,false,false,EArenaFatalSource::Rail);
        }
        if(CapIndex>0 && !bAnnouncedAction)
            ResolveCore(Who,Heavy,Start,Aim,FHitResult(),0,true,255,false,false);
        break;}
    case Comet:
    case Vortex:
    case Eclipse:
    case BFG10K:{
        auto* Gear=Hero?Hero->FindComponentByClass<UArenaGear>():nullptr;
        if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
        FMoving& Orb=CoreSim->Moving.AddDefaulted_GetRef();
        if(Hero && Hero->Scorecard()) Orb.Exit.Player=Hero->Scorecard()->GetPlayerId();
        else if(!Hero) Orb.Exit.Player=AArenaState::BotId(Bot);
        Orb.Owner=Who;
        Orb.RunnerGear=Gear;
        Orb.OwnerLife=Gear?Gear->InventoryLife():uint32(Stats[Bot].Life);
        Orb.NetId=++NextOrbId;
        Orb.Kind=Core;
        Orb.Heavy=Heavy;
        Orb.At=Start;
        // Comet (Q3 Grenade) launches with authentic upward lob arc; Vortex (Rocket) flies straight;
        // Eclipse (Q3 Plasma Gun) fires fast 2400 cm/s cyan bolts; BFG10K fires rapid emerald plasma bolts!
        Orb.Velocity=Aim*(Core==Comet?1350.:Core==Vortex?1750.:Core==BFG10K?2200.:2400.);
        if(Core==Comet) Orb.Velocity.Z+=260.;
        Orb.StepsLeft=Core==Comet?300:Core==Vortex?360:Core==BFG10K?260:220;
        if(GetNetMode()!=NM_DedicatedServer){
            const FLinearColor Tint=ArenaCatalog::Base[Core].Tint;
            auto* Shape=Panel(Start,FVector(Core==BFG10K?34.:24.),Tint,Core==BFG10K?15:11,false);
            if(Shape){
                Shape->SetStaticMesh(Match->Sphere);
                ArenaProjectileArt::Dress(Shape,Match,Core,false,false);
                if(Core==Vortex) Shape->SetWorldRotation(Orb.Velocity.Rotation());
                Orb.Visual=Shape;
            }
        }
        if(Hero) Hero->Feedback(Heavy?5:4);
        break;}
    default:return false;
    }
    return true;
}

bool AArenaMode::LaunchRelayProjectile(AArenaRunner* Who,uint8 RoleIndex,bool Heavy,FVector Start,FVector Aim,AActor* Sentry)
{
    using namespace ArenaCorePlay;
    if(!HasAuthority() || !Match || Match->bLobbyOpen || Match->Winner>=0 || Match->Warmup>0 || !IsValid(Who)) return false;
    // Roles 0 (Swift Nailgun), 1 (Bastion Demoman Pipebomb), 2 (Mender Super-Nail), 3 (Anchor Soldier Rocket), 6 (Pyro Incendiary)
    if(RoleIndex>3 && RoleIndex!=Relay::Pyro) return false;
    if(CoreSim && CoreSim->Moving.Num()>=MaxOrbs) return !Sentry;
    auto* Gear=Who->FindComponentByClass<UArenaGear>();
    if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
    FMoving& Orb=CoreSim->Moving.AddDefaulted_GetRef();
    Orb.Owner=Who;
    Orb.RunnerGear=Gear;
    Orb.OwnerLife=Gear?Gear->InventoryLife():0u;
    Orb.NetId=++NextOrbId;
    Orb.Kind=RoleIndex;
    Orb.Heavy=Heavy;
    Orb.bRelay=true;
    Orb.bSentry=Sentry!=nullptr;
    if(!Sentry && Who->Scorecard()) Orb.Exit.Player=Who->Scorecard()->GetPlayerId();
    Orb.Exit.RightPort=(Orb.NetId&1)!=0;
    Orb.SentrySource=Sentry;
    const auto& Weapon=(RoleIndex==Relay::Pyro)?ArenaCatalog::RelaySidearms()[0]:ArenaCatalog::Rows(TEXT("relay"))[RoleIndex];
    Orb.CustomDamage=Heavy?Weapon.Secondary:Weapon.Primary;
    const FVector Right=Aim.Rotation().RotateVector(FVector::RightVector);
    const double BarrelSide=(RoleIndex==0 || RoleIndex==2)?((NextOrbId&1)?6.0:-6.0):0.0;
    Orb.At=Start+Aim*28.0+Right*BarrelSide;
    if(RoleIndex==3 || RoleIndex==Relay::Pyro){ // Soldier / Pyro Incendiary Rocket
        Orb.Velocity=Aim*(RoleIndex==Relay::Pyro?1550.:1750.);
        Orb.StepsLeft=360;
        Orb.CustomSplash=RoleIndex==Relay::Pyro?260.f:280.f;
    }else if(RoleIndex==1){ // Demoman Pipebomb / Bouncing Grenade
        Orb.Velocity=Aim*1350.+FVector(0,0,250.);
        Orb.StepsLeft=300;
        Orb.CustomSplash=260.f;
        Orb.CustomMaxBounces=3;
    }else{ // Scout Nailgun (0) or Medic Super-Nailgun (2)
        Orb.Velocity=Aim*(RoleIndex==2?2600.:2800.);
        Orb.StepsLeft=190;
        Orb.CustomSplash=0.f;
    }
    if(Sentry){
        // Same replicated flight and impact solver as a Soldier rocket. Begin at
        // the pod, never skip through cover and never boost the remote builder.
        Orb.At=Start;
        Orb.CustomDamage=65;
        Orb.CustomSplash=210.f;
    }
    if(GetNetMode()!=NM_DedicatedServer){
        const FLinearColor Tint=ArenaCatalog::View(Match,0,RoleIndex).Tint;
        auto* Shape=Panel(Orb.At,FVector(20.),Tint,11,false);
        if(Shape){
            Shape->SetStaticMesh(Match->Sphere);
            ArenaProjectileArt::Dress(Shape,Match,RoleIndex,false,false,Heavy,false,true);
            Orb.Visual=Shape;
            // An input can arrive after the flight tick. Seat the visible
            // rocket or nail at its port now without advancing the solver.
            if((RoleIndex==Relay::Anchor || RoleIndex==Relay::Courier) && !Sentry)
                ArenaProjectileArt::Update(Shape,Match,Orb.At,Orb.Velocity,RoleIndex,false,false,
                    Orb.TrailTimer,0.f,Heavy,false,true,FVector::UpVector,&Orb.Exit);
        }
    }
    // Derive presentation from the actual launch offset after allocation.
    // This uses the existing accepted event, independent of player predictions.
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Who->Scorecard() && !Sentry){
        const uint8 SoundSlot=(RoleIndex==Relay::Pyro)?uint8(Relay::Count+0):RoleIndex;
        Pool->PresentAction(Start,Who->Scorecard()->GetPlayerId(),SoundSlot,Heavy,RoleIndex==Relay::Courier && BarrelSide>0.);
    }
    if(!Sentry) Who->Feedback(Heavy?5:4);
    return true;
}

bool AArenaMode::PlayCircuitVolley(AArenaRunner* Who,uint8 Slot,bool bTight,uint8 Count,FVector Start,FVector Aim)
{
    using namespace ArenaCorePlay;
    if(!HasAuthority() || !Match || Match->bLobbyOpen || Match->Winner>=0 || Match->Warmup>0 || !IsValid(Who)) return false;
    if(!ArenaCatalog::IsCircuit(Match) || (Slot!=CircuitPlay::Wisp && Slot!=CircuitPlay::Vault) || !Players.Contains(Who) || Who->Health<=0 || Who->Frozen || !AllowContact(Who)) return false;
    if(Start.ContainsNaN() || Aim.ContainsNaN() || Aim.IsNearlyZero()) return false;
    auto* Gear=Who->FindComponentByClass<UArenaGear>();
    if(!Gear || Gear->ConfirmedSlot()!=Slot) return false;
    // Charged releases bypass PlayCore. Record one accepted activation, not
    // one per lane, just as for a normal trigger press.
    auto RecordVolley=[&](bool Alternate,int32 Lanes,int32 Cells,int32 Cost){
        if(Match->bFromLobby) Record(TEXT("gear.use"),Who,Slot);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitProof")))
            UE_LOG(LogTemp,Display,TEXT("CIRCUIT cast slot=%d alt=%d lanes=%d steps=%d cells=%d cost=%d"),
                int32(Slot),int32(Alternate),Lanes,int32(CircuitPlay::Rule(Slot,Alternate).Steps),Cells,Cost);
#endif
    };
    if(Slot==CircuitPlay::Vault){
        const uint8 BioCount=FMath::Clamp<uint8>(Count,1,CircuitPlay::FTriggerState::MaxBioCharge);
        const uint8 Cost=uint8(FMath::Clamp<int32>((BioCount+1)/2,1,3));
        if(!CircuitCapacity(Slot,true) || !Gear->SpendCharges(Slot,Cost)) return false;
        if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Who->Scorecard())
            Pool->PresentAction(Start,Who->Scorecard()->GetPlayerId(),Slot,true);
        FCircuitOrb Orb;
        if(!Orb.Path.Start(Slot,true,Start,Aim.GetSafeNormal(),0)) return false;
        if(Who->Scorecard()) Orb.Exit.Player=Who->Scorecard()->GetPlayerId();
        Orb.Path.ChargeCount=BioCount;
        Orb.Owner=Who;
        Orb.Gear=Gear;
        Orb.Life=Gear->InventoryLife();
        Orb.NetId=++NextOrbId;
#if WITH_EDITOR
        Orb.ReelRoot=ArenaReactionReel::VaultLaunch(Who,Orb.Life,Orb.NetId,true,BioCount);
#endif
        CoreSim->Circuit.Add(MoveTemp(Orb));
        Gear->ShowLoadRelease(Slot,BioCount);
        RecordVolley(true,1,BioCount,Cost);
        // Every charged Vault volley uses the alternate trigger, even at one cell.
        Who->Feedback(5);
        return true;
    }
    const uint8 SafeCount=FMath::Clamp<uint8>(Count,1,CircuitPlay::FTriggerState::MaxRocketLoad);
    if(!CircuitCapacity(Slot,false) || !Gear->SpendCharges(Slot,SafeCount)) return false;
    if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Who->Scorecard())
        Pool->PresentAction(Start,Who->Scorecard()->GetPlayerId(),Slot,bTight);
    const FVector Forward=Aim.GetSafeNormal();
    const FVector Side=Forward.Rotation().RotateVector(FVector::RightVector);
    const FVector Up=FVector::CrossProduct(Side,Forward).GetSafeNormal();
    const uint32 Life=Gear->InventoryLife();
    for(int32 I=0;I<SafeCount;++I){
        FVector Dir=Forward;
        FVector SpawnAt=Start;
        if(SafeCount>1){
            if(bTight){
                // Tight hexagonal cluster spiral!
                const double Ang=UE_TWO_PI*I/SafeCount;
                const FVector Ring=Side*FMath::Cos(Ang)+Up*FMath::Sin(Ang);
                SpawnAt+=Ring*9.0+Forward*(I*4.0);
                Dir=(Forward+Ring*0.018).GetSafeNormal();
            }else{
                // Horizontal UT99 fan spread!
                const double Offset=double(I)-0.5*double(SafeCount-1);
                SpawnAt+=Side*(Offset*8.5);
                Dir=(Forward+Side*(Offset*0.068)).GetSafeNormal();
            }
        }
        FCircuitOrb Orb;
        if(!Orb.Path.Start(Slot,false,SpawnAt,Dir,0)) continue;
        if(Who->Scorecard()) Orb.Exit.Player=Who->Scorecard()->GetPlayerId();
        Orb.Owner=Who;
        Orb.Gear=Gear;
        Orb.Life=Life;
        Orb.NetId=++NextOrbId;
        CoreSim->Circuit.Add(MoveTemp(Orb));
    }
    Gear->ShowLoadRelease(Slot,SafeCount);
    RecordVolley(false,SafeCount,SafeCount,SafeCount);
    Who->Feedback(bTight?5:4);
    return true;
}

void AArenaRunner::ServerCircuitVolley_Implementation(uint8 WeaponSlot,bool bTight,uint8 Count)
{
    auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<AArenaMode>():nullptr;
    if(!Mode || !Mode->Match || Mode->Match->bLobbyOpen || Mode->Match->Winner>=0 || Mode->Match->Warmup>0) return;
    if(Health<=0 || Frozen || !Eyes) return;
    const float Now=GetWorld()->GetTimeSeconds();
    if(Now-LastAccepted<0.32f) return;
    if(Mode->PlayCircuitVolley(this,WeaponSlot,bTight,Count,Eyes->GetComponentLocation(),GetControlRotation().Vector())){
        LastAccepted=Now;
#if WITH_EDITOR
        ArenaReactionReel::ObserveVolley(this,WeaponSlot,bTight,Count);
#endif
    }
}

void AArenaMode::TickCores(float Dt)
{
    using namespace ArenaCorePlay;
    if(!CoreSim || !HasAuthority()) return;
    auto& Sim=*CoreSim;
    const bool Live=Match && !Match->bLobbyOpen && Match->Warmup<=0 && Match->Winner<0;
    // A fixed simulation step keeps Comet rebounds and Eclipse pulse counts
    // independent of uncapped display frames. Bound work after a hitch.
    const int32 Steps=Sim.TakeSteps(Dt);
    for(int32 I=Sim.Moving.Num()-1;I>=0;--I){
        FMoving& Orb=Sim.Moving[I];
        ACharacter* OwnerPlayer=Orb.Owner.Get();
        auto* Hero=Cast<AArenaRunner>(OwnerPlayer);
        bool Done=!Live || Match->Winner>=0 || !OwnerPlayer;
        // Both rig guides and runners reuse their pawn across lives. A valid
        // weak pointer alone does not prove a delayed effect still belongs to it.
        if(!Done && Hero){
            const auto* Gear=Orb.RunnerGear.Get();
            Done=(!Orb.bSentry && (Hero->Health<=0 || Hero->Frozen || Hero->GetActorLocation().Z<-600)) ||
                (!Gear && !Orb.bRelay) || (Gear && !Orb.bSentry && Gear->InventoryLife()!=Orb.OwnerLife) || !Players.Contains(Hero) ||
                !Hero->GetController() || (!Orb.bSentry && !AllowContact(Hero));
        }
        if(!Done && !Hero){
            const int32 Bot=Guides.IndexOfByKey(OwnerPlayer);
            Done=!Stats.IsValidIndex(Bot) || Stats[Bot].HP<=0 || uint32(Stats[Bot].Life)!=Orb.OwnerLife ||
                OwnerPlayer->GetActorLocation().Z<-500;
        }
        // A workshop override can launch from a normally hitscan slot.
        // Its terminal effect is never another bullet or a fan of splash rays.
        const uint8 FlightStyle=(Orb.bRelay || Orb.Kind==Comet || Orb.Kind==Vortex || Orb.Kind==Eclipse)?
            Orb.Kind:uint8(Orb.CustomSplash>0.f?Vortex:Eclipse);
        auto* Incendiary=Orb.bRelay && !Orb.bSentry && Orb.Kind==Relay::Pyro?Cast<ARelayRunner>(Hero):nullptr;
        auto Afterburn=[&](ARelayRunner* Victim,int32 Before){
            if(Incendiary && Victim && Victim->Health<Before)
                RelayBlast::Ignite(*Victim,*Incendiary,Match->GetServerWorldTimeSeconds(),3.6);
        };
        auto Spread=[&](double Radius,int32 MaxValue,const AActor* Direct){
            Around(*this,OwnerPlayer,Orb.At,Radius,MaxValue,Direct,
                [&](FVector Dir,const FHitResult& Contact,int32 Value){
                    auto* Victim=Incendiary?Cast<ARelayRunner>(Contact.GetActor()):nullptr;
                    const int32 Before=Victim?Victim->Health:0;
                    ResolveCore(OwnerPlayer,Orb.Heavy,Orb.At,Dir,Contact,Value,false,Orb.Kind,true,false,
                        true,Orb.FatalSource());
                    Afterburn(Victim,Before);
                });
        };
        for(int32 N=0;N<Steps && !Done && Match->Winner<0;++N){
            if(Orb.Field){
                if(Orb.FieldPulse()) Spread(445,Orb.Heavy?38:30,nullptr);
                Done=Orb.StepsLeft<=0;
                continue;
            }
            const FVector From=Orb.At;
            const FVector To=Orb.Advance(Match->Rules.EffectiveGravity());
            FHitResult Contact;
            if(TraceArenaPulse(From,To,OwnerPlayer,Contact,Orb.SentrySource.Get())) BreakWindow();
            TraceFlight(*Match,Orb.Visual.Get(),From,To,Contact);
            Orb.At=Contact.bBlockingHit?FVector(Contact.ImpactPoint)+FVector(Contact.ImpactNormal)*2.:To;
            --Orb.StepsLeft;
            if(!Contact.bBlockingHit && Orb.StepsLeft>0) continue;
            AActor* Other=Contact.GetActor();
            if(Contact.bBlockingHit && !Cast<AArenaRunner>(Other) && !Cast<AImpactRig>(Other) &&
               Orb.Bounce(Contact.ImpactNormal)){
                if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                    Pool->PresentPulse(OwnerPlayer,From,Orb.At,Contact.ImpactNormal,false,FlightStyle,!Orb.bRelay && Orb.Kind==Comet);
                continue;
            }
            // One detonation at the impact or fuse position, even if the
            // blast touches several players or the grenade expires mid-air.
            // A nail has no fuse. Expiring in open air cannot light a contact.
            const bool MissedNail=!Contact.bBlockingHit && Orb.bRelay &&
                (Orb.Kind==Relay::Courier || Orb.Kind==Relay::Mender);
            if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && !MissedNail){
                const FVector Normal=Contact.bBlockingHit?FVector(Contact.ImpactNormal):FVector::UpVector;
                Pool->PresentPulse(OwnerPlayer,From,Contact.bBlockingHit?FVector(Contact.ImpactPoint):Orb.At,Normal,Orb.Heavy,FlightStyle);
            }
            if(Contact.bBlockingHit){
                const bool bRocketJump=Hero && !Orb.bSentry && (Orb.bRelay?(Orb.Kind==Relay::Anchor || Orb.Kind==Relay::Warden):
                    Orb.CustomDamage>0 && (Orb.Kind==Vortex || Orb.Kind==Comet));
                if(bRocketJump) BoostFromContact(Hero,Contact);
                const int32 DirectDamage=Orb.CustomDamage>0?Orb.CustomDamage:
                    Orb.Kind==BFG10K?100:Orb.Kind==Eclipse?(Orb.Heavy?28:22):Orb.Kind==Vortex?VortexDirectDamage(Orb.Heavy):CometDirectDamage(Orb.Heavy);
                const bool bExplosive=Orb.bRelay?(Orb.CustomSplash>0.f):(Orb.Kind!=Eclipse);
                // Only direct alternate hits may trigger the class counter. A zero
                // value asks ResolveCore to check protection, apply the counter,
                // then read PlayerContact from the same catalog as at launch.
                // A changed class keeps its original shot damage, never a new counter.
                const bool RoleContact=Orb.bRelay && Orb.Heavy && Hero && Cast<AArenaRunner>(Other) &&
                    ArenaCatalog::Kit(Hero)==Orb.Kind;
                auto* Victim=Incendiary?Cast<ARelayRunner>(Other):nullptr;
                const int32 Before=Victim?Victim->Health:0;
                ResolveCore(OwnerPlayer,Orb.Heavy,From,Orb.Velocity.GetSafeNormal(),Contact,
                    RoleContact?0:DirectDamage,false,Orb.bRelay?255:Orb.Kind,bExplosive,false,
                    Orb.bRelay || Orb.CustomDamage>0,Orb.FatalSource());
                Afterburn(Victim,Before);
            }
            const double Radius=Orb.CustomSplash>=0.f?double(Orb.CustomSplash):
                Orb.Kind==BFG10K?320.:Orb.Kind==Eclipse?110.:Orb.Kind==Comet?CometSplashRadius:VortexSplashRadius;
            if(Radius>0.){
                const int32 SplashDamage=Orb.bSentry?48:Orb.bRelay?Relay::SplashDamage(Orb.Kind):
                    Orb.CustomDamage>0?FMath::Max(1,FMath::RoundToInt(Orb.CustomDamage*.85f)):
                    Orb.Kind==BFG10K?90:Orb.Kind==Eclipse?16:Orb.Kind==Vortex?VortexSplashDamage(Orb.Heavy):CometSplashDamage(Orb.Heavy);
                Spread(Radius,SplashDamage,Other);
                // BFG10K signature plasma tendrils (controlled by bBfgQ2StyleTendrils: Q2-style vs vanilla Q3A).
                if constexpr(bBfgQ2StyleTendrils){
                    if(!Orb.bRelay && Orb.Kind==BFG10K){
                        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>()){
                            Pool->EmitShockwave(Orb.At,FLinearColor(.12f,1.f,.36f),float(BfgTendrilRadius),0.42f,true);
                        }
                        Around(*this,OwnerPlayer,Orb.At,BfgTendrilRadius,BfgTendrilDamage,Other,
                            [&](FVector Dir,const FHitResult& Hit,int32 Value){
                                if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                                    Pool->PresentPulse(OwnerPlayer,Orb.At,Hit.ImpactPoint,Hit.ImpactNormal,false,BFG10K);
                                ResolveCore(OwnerPlayer,false,Orb.At,Dir,Hit,Value,false,BFG10K,true,false,false,EArenaFatalSource::Explosion);
                            });
                    }
                }
                // Pipebombs can expire above the floor between bounces.
                // Allow a single clear, near-foot blast to lift the owner.
                if(Orb.bRelay && Orb.Kind==Relay::Warden && !Contact.bBlockingHit && Hero &&
                   Hero->Health>0 && Match->Winner<0 && (Match->Rules.Switches&FArenaRules::RocketJump)){
                    FCollisionQueryParams Query(SCENE_QUERY_STAT(RelayBlastJump),false,Hero);
                    if(!GetWorld()->LineTraceTestByChannel(Orb.At,Hero->GetActorLocation(),ECC_Visibility,Query))
                        BoostFromBlast(Hero,Orb.At);
                }
                OwnerBlast(*this,Hero,Orb,Radius,SplashDamage);
            }
            Done=true;
        }
        if(Done || Match->Winner>=0){
            if(auto* Shape=Orb.Visual.Get()) ArenaProjectileArt::Retire(Shape);
            Sim.Moving.RemoveAtSwap(I);
        }else if(auto* Shape=Orb.Visual.Get()){
            if(Orb.Bounces || Orb.Field) Orb.Exit.Finished=true;
            ArenaProjectileArt::Update(Shape,Match,Orb.PresentationAt(Sim.Carry),Orb.Velocity,Orb.Kind,false,Orb.Field,Orb.TrailTimer,Dt,Orb.Heavy,false,Orb.bRelay,FVector::UpVector,&Orb.Exit);
        }
    }
    // A Nexus line may have consumed the last orb between fixed ticks.
    if(!Sim.Circuit.IsEmpty() || (Sim.Moving.IsEmpty() && ArenaCatalog::IsCircuit(Match))){
        // A callback during scoring must never resize an array being iterated.
        TGuardValue<bool> Updating(Sim.UpdatingCircuit,true);
        const bool IsCircuit=Match && ArenaCatalog::Profile(Match)==TEXT("circuit");
        auto Active=[&](const FCircuitOrb& Orb){
            ACharacter* Source=Orb.Owner.Get();
            if(!IsCircuit || !Live || Match->Winner>=0 || !Source) return false;
            if(auto* Player=Cast<AArenaRunner>(Source)){
                auto* Gear=Orb.Gear.Get();
                return Player->Health>0 && !Player->Frozen && Player->GetActorLocation().Z>=-600 &&
                    Gear && Gear->InventoryLife()==Orb.Life && Players.Contains(Player) &&
                    Player->GetController() && AllowContact(Player);
            }
            const int32 Bot=Guides.IndexOfByKey(Source);
            return Stats.IsValidIndex(Bot) && Stats[Bot].HP>0 && uint32(Stats[Bot].Life)==Orb.Life &&
                Source->GetActorLocation().Z>=-500;
        };
        auto Event=[](const TCHAR* Name,const CircuitPlay::FFlight& Path){
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("CircuitProof")))
                UE_LOG(LogTemp,Display,TEXT("CIRCUIT event=%s slot=%d alt=%d"),Name,int32(Path.Kind),int32(Path.Alternate));
#endif
        };
        TArray<FCircuitOrb> DeferredShards;
        // Step the entire set together. Shards spawned on a substep start on
        // the very next substep, even when both occur during one render frame.
        for(int32 N=0;N<Steps && Live && IsCircuit && Match->Winner<0 && !Sim.Circuit.IsEmpty();++N){
            DeferredShards.Reset();
            for(int32 I=Sim.Circuit.Num()-1;I>=0 && Match->Winner<0;--I){
                FCircuitOrb& Orb=Sim.Circuit[I];
                if(!Active(Orb)) continue;
                auto& P=Orb.Path;
                auto* Source=Orb.Owner.Get();
                const auto R=P.ImpactRule();
                auto Area=[&](const AActor* Direct){
                    if(!R.Radius || !R.Area) return;
                    Around(*this,Source,P.At,R.Radius,R.Area,Direct,
                        [&](FVector Dir,const FHitResult& Hit,int32 Value){
                            // Damage recipients do not spawn additional blasts.
#if WITH_EDITOR
                            TFunction<void()> Credit;
                            if(Orb.ReelRoot) Credit=ArenaReactionReel::VaultContact(*this,Source,Orb.Life,Orb.ReelRoot,
                                Orb.NetId,Hit.GetActor(),P.Shard,P.Field?TEXT("field"):TEXT("splash"));
#endif
                            ResolveCore(Source,P.Alternate,P.At,Dir,Hit,Value,false,P.Kind,true,false,true,
                                CircuitSource(P.Kind,P.Alternate,P.Shard));
#if WITH_EDITOR
                            if(Credit) Credit();
#endif
                        });
                };
                if(P.Field){
                    // Translocator beacons wait on surface until RMB recall, expiry, or hazard fizzle.
                    if(P.Kind==CircuitPlay::Translocator){
                        bool bInHazard=false;
                        for(const auto& Hz:Match->HazardZones) if(Hz.Bounds.IsInsideOrOn(P.At)){ bInHazard=true; break; }
                        if(bInHazard){ P.StepsLeft=0; }
                        else{
                            --P.StepsLeft;
                            if(P.StepsLeft>0) continue;
                        }
                    }else if(P.Pulse()){
                        // UT99 Bio-Rifle sticky mine: detonates when an enemy enters 135 cm proximity OR fuse expires!
                        bool bTriggered=(P.StepsLeft<=0);
                        if(!bTriggered){
                            for(AArenaRunner* Cand:Players){
                                if(!IsValid(Cand) || Cand==Source || Cand->Health<=0 || Cand->Frozen || Cand->ProtectedNow()) continue;
                                if(VisibleMineTarget(*this,Source,P.At,Cand,Cand->GetActorLocation())){ bTriggered=true; break; }
                            }
                            if(!bTriggered && Source->IsA<AArenaRunner>()){
                                for(AImpactRig* Rig:Bots){
                                    if(!IsValid(Rig) || Rig->Fallen || !IsValid(Rig->Body)) continue;
                                    if(VisibleMineTarget(*this,Source,P.At,Rig,Rig->Body->GetComponentLocation()+FVector(0,0,95))){ bTriggered=true; break; }
                                }
                            }
                        }
                        if(bTriggered){
                            Event(TEXT("pulse"),P);
                            if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                                Pool->PresentPulse(Source,P.At,P.At+FVector(0,0,2),FVector::UpVector,P.Alternate,P.Kind);
                            Area(nullptr);
                            P.StepsLeft=0;
                        }
                    }
                    if(P.StepsLeft>0) continue;
                }else{
                    // A new shard may already be gone by the presentation pass.
                    // Acquire its identity before the first step, including splits.
                    if(!Match->ActiveFalls.IsEmpty() && !Orb.Visual.IsValid()) Orb.EnsureVisual(*this);
                    const FVector From=P.At;
                    FVector Guide=FVector::ZeroVector;
                    if(P.Kind==CircuitPlay::Crown && P.Alternate && !Orb.bGuidanceLost){
                        if(Source->GetController()) Guide=Source->GetControlRotation().Vector();
                        else{
                            const int32 Bot=Guides.IndexOfByKey(Source);
                            if(Stats.IsValidIndex(Bot) && Stats[Bot].Sees)
                                Guide=(Stats[Bot].LastSeen-P.At).GetSafeNormal();
                        }
                    }
                    const FVector To=P.Advance(Source->GetActorLocation(),Guide,Match->Rules.EffectiveGravity());
                    FHitResult Contact;
                    if(TraceArenaPulse(From,To,Source,Contact)) BreakWindow();
                    TraceFlight(*Match,Orb.Visual.Get(),From,To,Contact,&P);
                    P.At=Contact.bBlockingHit?FVector(Contact.ImpactPoint)+FVector(Contact.ImpactNormal)*2.:To;
                    if(!Contact.bBlockingHit && P.StepsLeft>0) continue;
                    auto* Other=Contact.GetActor();
                    if(Contact.bBlockingHit){
                        const FVector Dir=P.Velocity.GetSafeNormal();
                        if(P.Contact(Contact.ImpactNormal,Cast<AArenaRunner>(Other) || Cast<AImpactRig>(Other))){
                            Event(TEXT("rebound"),P);
                            if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                                Pool->PresentPulse(Source,From,P.At,Contact.ImpactNormal,P.Alternate,P.Kind,true);
                            continue;
                        }
                        if(auto* Player=Cast<AArenaRunner>(Source); Player && (P.Kind==CircuitPlay::Wisp || P.Kind==CircuitPlay::Bloom))
                            BoostFromContact(Player,Contact);
                        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                            Pool->PresentPulse(Source,From,Contact.ImpactPoint,Contact.ImpactNormal,
                                P.Alternate && !P.Shard,P.Kind,false,&Contact);
                        bool bTearLimb=false;
                        EArenaFatalSource DirectSource=CircuitSource(P.Kind,P.Alternate,P.Shard);
                        if(P.Kind==CircuitPlay::Bloom && (!P.Alternate || P.Shard) &&
                           (Cast<AArenaRunner>(Other) || Cast<AImpactRig>(Other))){
                            const double Now=Match->GetServerWorldTimeSeconds();
                            for(auto It=Sim.RecentFlakHits.CreateIterator();It;++It){
                                if(!It.Key().IsValid() || (Now-It.Value().Key)>0.25) It.RemoveCurrent();
                            }
                            auto& Entry=Sim.RecentFlakHits.FindOrAdd(Other,{Now,0});
                            FArenaCoreSim::EvaluateFlakTrauma(P.Bounces,R.Value,Now,Entry,bTearLimb,DirectSource);
                        }
                        // From is only the last substep. Measure the entire flight from the original muzzle.
                        if(DirectSource==EArenaFatalSource::Ordinary && !P.Shard && !P.Bounces && R.Count>1)
                            DirectSource=ArenaFinisher::Volley(Orb.LaunchPoint,Contact,R.Count);
#if WITH_EDITOR
                        TFunction<void()> Credit;
                        if(Orb.ReelRoot) Credit=ArenaReactionReel::VaultContact(*this,Source,Orb.Life,Orb.ReelRoot,
                            Orb.NetId,Other,P.Shard,TEXT("direct"));
#endif
                        ResolveCore(Source,P.Alternate,From,Dir,Contact,R.Value,false,P.Kind,R.Radius>0 || bTearLimb,false,true,
                            DirectSource);
#if WITH_EDITOR
                        if(Credit) Credit();
#endif
                    }else if(P.Kind==CircuitPlay::Crown || P.Kind==CircuitPlay::Wisp || P.Kind==CircuitPlay::Nexus){
                        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                            Pool->PresentPulse(Source,From,P.At,FVector::UpVector,P.Alternate,P.Kind);
                    }
                    if(Active(Orb)){
                        Area(Other);
                        const int32 Total=P.Children();
                        if(Total>0 && Sim.Moving.Num()+Sim.Circuit.Num()-1+DeferredShards.Num()+Total<=MaxOrbs){
                            Event(TEXT("split"),P);
                            for(int32 Lane=0;Lane<Total;++Lane){
                                auto& Child=DeferredShards.AddDefaulted_GetRef();
                                Child.Path=P.Child(Lane);
                                Event(TEXT("child"),Child.Path);
                                Child.Owner=Orb.Owner;
                                Child.Gear=Orb.Gear;
                                Child.Life=Orb.Life;
                                Child.NetId=++NextOrbId;
#if WITH_EDITOR
                                Child.ReelRoot=Orb.ReelRoot;
#endif
                            }
                        }
                    }
                }
                if(auto* OwnerRunner=Cast<AArenaRunner>(Orb.Owner.Get()); OwnerRunner && OwnerRunner->GuidedMissileId==Orb.NetId){
                    OwnerRunner->GuidedMissileId=0;
                    OwnerRunner->ForceNetUpdate();
                }
                Orb.Retire();
                Sim.Circuit.RemoveAtSwap(I);
            }
            Sim.Circuit.Append(DeferredShards);
        }
        // Cull even on zero-step frames and after an earlier orb ends play.
        for(int32 I=Sim.Circuit.Num()-1;I>=0;--I){
            auto& Orb=Sim.Circuit[I];
            if(Active(Orb)){
                Orb.Present(*this,Dt);
            }else{
                if(auto* OwnerRunner=Cast<AArenaRunner>(Orb.Owner.Get()); OwnerRunner && OwnerRunner->GuidedMissileId==Orb.NetId){
                    OwnerRunner->GuidedMissileId=0;
                    OwnerRunner->ForceNetUpdate();
                }
                Orb.Retire();
                Sim.Circuit.RemoveAtSwap(I);
            }
        }
        if(IsCircuit && Sim.Circuit.IsEmpty() && Orbs.IsEmpty() && Sim.Moving.IsEmpty() && !Match->OrbPositions.IsEmpty()){
            Match->OrbPositions.Reset();
            Match->ForceNetUpdate();
        }
    }
    if(Sim.Moving.IsEmpty() && Sim.Circuit.IsEmpty()) CoreSim.Reset();
}

bool AArenaState::HasDeployedBeacon(int32 SourceId) const
{
    if(SourceId<0 || !ArenaCatalog::IsCircuit(this)) return false;
    // Standalone never publishes the fast array. Hosts also see a successful
    // teleport immediately, without waiting for the next network snapshot.
    const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<AArenaMode>():nullptr;
    if(Mode && Mode->Match==this){
        return Mode->CoreSim && Mode->CoreSim->Circuit.ContainsByPredicate([SourceId](const auto& Orb){
            return Orb.Path.Kind==CircuitPlay::Translocator && Orb.BeaconOwner==SourceId;
        });
    }
    // Includes in-flight and settled discs. No dependency on cue delivery,
    // equipped slot at launch, or having observed the original shot.
    return OrbPositions.Items.ContainsByPredicate([SourceId](const FArenaOrbView& View){
        return View.Kind==CircuitPlay::Translocator && View.BeaconOwner==SourceId;
    });
}

void AArenaMode::SyncOrbsToState() const
{
    if(!Match) return;
    struct FDesc { uint32 Id; FVector At,Vel; float Gravity; uint8 Kind; bool Field; uint8 StyleFlags; int32 BeaconOwner=INDEX_NONE; FVector BeaconNormal=FVector::UpVector; int32 LaunchPlayer=INDEX_NONE; bool bParried=false; };
    TArray<FDesc,TInlineAllocator<16>> Active;
    const float GravityScale=Match->Rules.EffectiveGravity()/2.05f;
    for(const auto& O:Orbs){
        if(!O.Visual.IsValid()) continue;
        Active.Add({O.NetId,O.Visual->GetComponentLocation(),O.Velocity,0.f,0,false,0});
    }
    if(CoreSim){
        for(const auto& Orb:CoreSim->Moving){
            const float Grav=Orb.Field?0.f:
                Orb.CustomGravity>=0.f?-Orb.CustomGravity*GravityScale:
                (((Orb.bRelay && Orb.Kind==1) || (!Orb.bRelay && Orb.Kind==ArenaCorePlay::Comet))?-860.f*GravityScale:0.f);
            // Workshop can make slot zero a physical bolt. Distinguish it
            // from legacy bot pulses even when a bounce clears LaunchPlayer.
            const uint8 Flags=uint8((Orb.Heavy?1:0)|(Orb.bRelay?4:0)|(!Orb.bRelay && Orb.Kind==0?8:0));
            Active.Add({Orb.NetId,Orb.PresentationAt(CoreSim->Carry),Orb.Field?FVector::ZeroVector:Orb.Velocity,Grav,Orb.Kind,Orb.Field,Flags,
                INDEX_NONE,FVector::UpVector,Orb.Bounces || Orb.Field?INDEX_NONE:Orb.Exit.Player});
        }
        for(auto& Orb:CoreSim->Circuit){
            float Grav=0.f;
            if(!Orb.Path.Field){
                if(Orb.Path.Kind==CircuitPlay::Vault) Grav=-980.f*GravityScale;
                else if(Orb.Path.Kind==CircuitPlay::Translocator) Grav=-960.f*GravityScale;
                else if(Orb.Path.Kind==CircuitPlay::Wisp && Orb.Path.Alternate) Grav=-920.f*GravityScale;
                else if(Orb.Path.Kind==CircuitPlay::Bloom) Grav=(Orb.Path.Alternate && !Orb.Path.Shard?-920.f:-340.f)*GravityScale;
            }
            const uint8 Flags=uint8((Orb.Path.Alternate?1:0)|(Orb.Path.Shard?2:0));
            Active.Add({Orb.NetId,Orb.Path.At,Orb.Path.Field?FVector::ZeroVector:Orb.Path.Velocity,Grav,Orb.Path.Kind,Orb.Path.Field,Flags,Orb.BeaconOwner,Orb.BeaconNormal(),
                Orb.Path.Bounces || Orb.Path.Field || Orb.Path.Returning?INDEX_NONE:Orb.Exit.Player,Orb.bParryPending});
            Orb.bParryPending=false;
        }
    }
    auto& List=Match->OrbPositions;
    const float Now=float(Match->GetServerWorldTimeSeconds());
    bool NetChanged=false;

    // Remove retired orbs
    for(int32 I=List.Items.Num()-1;I>=0;--I){
        const uint32 Id=List.Items[I].Id;
        if(!Active.ContainsByPredicate([Id](const FDesc& D){return D.Id==Id;})){
            List.Items.RemoveAtSwap(I);
            List.MarkArrayDirty();
            NetChanged=true;
        }
    }
    // Insert new orbs or re-anchor only on state change / trajectory divergence (bounce, steer, field)
    for(const FDesc& D:Active){
        FArenaOrbView* Found=List.Items.FindByPredicate([Id=D.Id](const FArenaOrbView& V){return V.Id==Id;});
        if(!Found){
            auto& View=List.Items.AddDefaulted_GetRef();
            View.Id=D.Id;
            View.Origin=D.At;
            View.Velocity=D.Vel;
            View.Gravity=D.Gravity;
            View.LaunchTime=Now;
            View.Location=D.At;
            View.Kind=D.Kind;
            View.Field=D.Field;
            View.StyleFlags=D.StyleFlags;
            View.BeaconOwner=D.BeaconOwner;
            View.LaunchPlayer=D.LaunchPlayer;
            View.BeaconNormal=D.BeaconNormal;
            List.MarkItemDirty(View);
            NetChanged=true;
        }else{
            // Keep server-local Location fresh for host proofs without dirtying network state.
            Found->Location=D.At;
            const FVector Pred=Found->PredictAt(Now);
            // A parry reverses velocity before positional divergence is measurable.
            const bool Diverged=D.bParried || Found->Field!=D.Field || Found->Kind!=D.Kind || Found->StyleFlags!=D.StyleFlags ||
                (Found->LaunchPlayer!=INDEX_NONE && D.LaunchPlayer==INDEX_NONE) ||
                Found->BeaconOwner!=D.BeaconOwner || !FVector(Found->BeaconNormal).Equals(D.BeaconNormal) ||
                FMath::Abs(Found->Gravity-D.Gravity)>1.f ||
                FVector::DistSquared(Pred,D.At)>36.0;
            if(Diverged){
                Found->Origin=D.At;
                Found->Velocity=D.Vel;
                Found->Gravity=D.Gravity;
                Found->LaunchTime=Now;
                Found->Kind=D.Kind;
                Found->Field=D.Field;
                Found->StyleFlags=D.StyleFlags;
                Found->BeaconOwner=D.BeaconOwner;
                Found->LaunchPlayer=INDEX_NONE; // Corrections, especially rebounds, cannot relaunch.
                Found->BeaconNormal=D.BeaconNormal;
                List.MarkItemDirty(*Found);
                NetChanged=true;
            }
        }
    }
    if(NetChanged && GetNetMode()!=NM_Standalone) Match->ForceNetUpdate();
}

void AArenaMode::AppendCoreOrbs() const
{
    SyncOrbsToState();
}

bool AArenaMode::DetonateGuidedMissile(AArenaRunner* Hero)
{
    if(!HasAuthority() || !Hero || !Match || !CoreSim || Hero->GuidedMissileId==0) return false;
    const uint32 TargetId=Hero->GuidedMissileId;
    for(int32 I=0;I<CoreSim->Circuit.Num();++I){
        auto& Orb=CoreSim->Circuit[I];
        if(Orb.NetId!=TargetId || Orb.Owner.Get()!=Hero) continue;
        const FVector At=Orb.Path.At;
        const auto R=Orb.Path.ImpactRule();
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>()){
            Pool->PresentPulse(Hero,At,At+FVector(0,0,4),FVector::UpVector,true,CircuitPlay::Crown);
            Pool->PlayExplosion(At,1.5f,ArenaTimbre::EBlast::Eclipse);
            Pool->EmitShockwave(At,FLinearColor(1.f,.56f,.08f),float(R.Radius),0.65f,true);
        }
        ArenaCorePlay::Around(*this,Hero,At,R.Radius,R.Area,nullptr,
            [&](FVector Dir,const FHitResult& Hit,int32 Value){
                ResolveCore(Hero,true,At,Dir,Hit,Value,false,CircuitPlay::Crown,true,false,true,EArenaFatalSource::Explosion);
            });
        Hero->GuidedMissileId=0;
        Hero->ForceNetUpdate();
        Orb.Retire();
        CoreSim->Circuit.RemoveAtSwap(I);
        return true;
    }
    Hero->GuidedMissileId=0;
    Hero->ForceNetUpdate();
    return false;
}

bool AArenaMode::InterceptGuidedMissile(ACharacter* Who,FVector From,FVector To)
{
    if(!HasAuthority() || !Match || !CoreSim || !ArenaCatalog::IsCircuit(Match)) return false;
    const FVector Seg=To-From;
    const double SegLenSq=Seg.SizeSquared();
    if(SegLenSq<1.) return false;
    for(int32 I=0;I<CoreSim->Circuit.Num();++I){
        auto& Orb=CoreSim->Circuit[I];
        if(Orb.Path.Kind!=CircuitPlay::Crown || Orb.Owner.Get()==Who) continue;
        const double T=FMath::Clamp(FVector::DotProduct(Orb.Path.At-From,Seg)/SegLenSq,0.,1.);
        const FVector Closest=From+Seg*T;
        if(FVector::DistSquared(Closest,Orb.Path.At)>56.*56.) continue;
        // Shot down mid-flight! Fizzle detonation without nuclear blast.
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>()){
            Pool->PresentPulse(Who,From,Orb.Path.At,(From-Orb.Path.At).GetSafeNormal(),false,CircuitPlay::Crown);
            Pool->EmitShockwave(Orb.Path.At,FLinearColor(.25f,.86f,1.f),180.f,0.35f,false);
        }
        if(auto* OwnerRunner=Cast<AArenaRunner>(Orb.Owner.Get()); OwnerRunner && OwnerRunner->GuidedMissileId==Orb.NetId){
            OwnerRunner->GuidedMissileId=0;
            OwnerRunner->ForceNetUpdate();
        }
        if(auto* Shooter=Cast<AArenaRunner>(Who); Shooter && Shooter->IsPlayerControlled()){
            Shooter->ClientMedal(TEXT("REDEEMER INTERCEPT"),TEXT("WARHEAD SHOT DOWN"),2);
            Shooter->Feedback(12);
        }
        Orb.Retire();
        CoreSim->Circuit.RemoveAtSwap(I);
        return true;
    }
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ArenaTeamBots.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PhysicsEngine/BodyInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFlightRemainsTest,"ModArena.Gear.FlightRemains",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaFlightRemainsTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* Rig=World->SpawnActor<AImpactRig>();
    if(!State || !Rig || Rig->Models.IsEmpty()) return false;
    State->bLobbyOpen=false;
    State->Winner=-1;
    Rig->bRelay=false;
    Rig->Origin=FVector(0,0,1200);
    Rig->Rebuild();
    Rig->Body->RefreshBoneTransforms();
    Rig->FallIntact(FVector::ForwardVector,0,0,0);
    Rig->FallStartedAt=World->GetTimeSeconds()-.2;
    State->ActiveFalls.AddDefaulted_GetRef().Rig=Rig;
    const auto* Root=Rig->Body->GetBodyInstance(TEXT("pelvis"));
    if(!TestNotNull(TEXT("Simulated pelvis"),Root)) return false;
    const FVector Center=Root->GetCOMPosition();
    const FVector Start=Center-FVector(100,0,0),End=Center+FVector(100,0,0);
    FHitResult Wall;
    Wall.bBlockingHit=true;
    Wall.ImpactPoint=Start+FVector(8,0,0);
    CircuitPlay::FFlight Primary,Shell;
    if(!Primary.Start(CircuitPlay::Bloom,false,Start,FVector::ForwardVector) ||
       !Shell.Start(CircuitPlay::Bloom,true,Start,FVector::ForwardVector)) return false;
    int32 Count=0;
    for(const auto& Path:{Primary,Shell,Shell.Child(0)}){
        auto* Shape=NewObject<UStaticMeshComponent>(State);
        ArenaCorePlay::TraceFlight(*State,Shape,Start,End,Wall,&Path);
        TestEqual(TEXT("Cover clips flak before the body"),Rig->RemainsHits,Count);
        ArenaCorePlay::TraceFlight(*State,Shape,Start,End,FHitResult(),&Path);
        ++Count;
        TestEqual(TEXT("Primary, shell and split shard each register"),Rig->RemainsHits,Count);
        ArenaCorePlay::TraceFlight(*State,Shape,End,Start,FHitResult(),&Path);
        TestEqual(TEXT("A returning shard cannot repeat on the same body"),Rig->RemainsHits,Count);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDeathSourceTest,"ModArena.Gear.DeathSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaDeathSourceTest::RunTest(const FString&)
{
    using namespace ArenaCorePlay;
    using E=EArenaFatalSource;
    TestFalse(TEXT("Unclassified lethal damage stays intact"),ArenaShatters(E::Ordinary,0,false));
    for(const E Cause:{E::Rail,E::Precision,E::Explosion}){
        TestTrue(TEXT("Eligible lethal action"),ArenaShatters(Cause,0,false));
        TestFalse(TEXT("Armor or health prevented the kill"),ArenaShatters(Cause,1,false));
        TestFalse(TEXT("Freeze takes priority"),ArenaShatters(Cause,0,true));
    }
    FMoving Shot;
    Shot.Heavy=true;
    Shot.Kind=Eclipse;
    TestTrue(TEXT("Heavy plasma is not explosive"),Shot.FatalSource()==E::Ordinary);
    for(uint8 Slot:{Comet,Vortex}){
        Shot.Kind=Slot;
        TestTrue(TEXT("Stored explosive flight"),Shot.FatalSource()==E::Explosion);
    }
    Shot.CustomDamage=250;
    Shot.CustomSplash=0;
    TestTrue(TEXT("Non-explosive override of a rocket slot"),Shot.FatalSource()==E::Ordinary);
    Shot.CustomSplash=180;
    TestTrue(TEXT("Custom explosive projectile"),Shot.FatalSource()==E::Explosion);
    Shot.bRelay=true;
    for(uint8 Role:{Relay::Courier,Relay::Warden,Relay::Mender,Relay::Anchor}){
        Shot.Kind=Role;
        TestTrue(TEXT("Relay pipes and rockets, not nails"),
            Shot.FatalSource()==(Role==Relay::Warden || Role==Relay::Anchor?E::Explosion:E::Ordinary));
    }
    using namespace CircuitPlay;
    TestTrue(TEXT("Sniper and both rocket triggers"),CircuitSource(Needle,false)==E::Precision &&
        CircuitSource(Needle,true)==E::Precision && CircuitSource(Wisp,false)==E::Explosion &&
        CircuitSource(Wisp,true)==E::Explosion && CircuitSource(Crown,true)==E::Explosion);
    TestTrue(TEXT("Loop sawblade headshot precision vs alt explosive"),
        CircuitSource(Loop,false)==E::Precision && CircuitSource(Loop,true)==E::Explosion);
    for(uint8 Slot:{Bloom,Nexus}){
        TestTrue(TEXT("Only the detonation trigger"),CircuitSource(Slot,false)==E::Ordinary &&
            CircuitSource(Slot,true)==E::Explosion);
    }
    TestTrue(TEXT("Bio, flak shards, machine pistol and plasma remain intact"),
        CircuitSource(Vault,true)==E::Ordinary && CircuitSource(Bloom,true,true)==E::Ordinary &&
        CircuitSource(Duet,true)==E::Ordinary && CircuitSource(Chorus,true)==E::Ordinary);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSwiftFeedCueTest,"ModArena.Gear.SwiftFeedCue",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaSwiftFeedCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<ARelayMode>();
    auto* State=World->SpawnActor<ARelayState>();
    if(!Mode || !State || !State->FindComponentByClass<UArenaGearPool>()) return false;
    Mode->Match=State;
    World->SetGameState(State);
    State->GameModeClass=ARelayMode::StaticClass();
    State->Playlist=TEXT("CTF");
    State->Ready=State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Winner=-1;
    State->Warmup=0;
    auto Spawn=[&](int32 Side)->ARelayRunner*{
        auto* Hero=World->SpawnActor<ARelayRunner>(FVector(0,500*Side,150),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!Hero || !Card) return nullptr;
        Card->Team=Side;
        Card->SetPlayerId(20+Side);
        Hero->SetPlayerState(Card);
        State->AddPlayerState(Card);
        Hero->RelayRole=Relay::Courier;
        Hero->RelayWeaponSlot=0;
        Hero->ResetKit();
        Mode->Players.Add(Hero);
        return Hero;
    };
    auto* A=Spawn(0);
    auto* B=Spawn(1);
    if(!A || !B) return false;
    auto* First=A->FindComponentByClass<UArenaGear>();
    auto* Second=B->FindComponentByClass<UArenaGear>();
    if(!First || !Second) return false;
    auto Launch=[&](ARelayRunner* Hero,bool Heavy,uint32 Sequence){
        auto* Gear=Hero==A?First:Second;
        const FVector Start=Hero->GetActorLocation(),Aim=FRotator(9.,62.,0.).Vector();
        const int32 Count=Mode->CoreSim?Mode->CoreSim->Moving.Num():0;
        if(!Mode->LaunchRelayProjectile(Hero,Relay::Courier,Heavy,Start,Aim) || !Mode->CoreSim ||
           Mode->CoreSim->Moving.Num()!=Count+1) return false;
        const auto& Orb=Mode->CoreSim->Moving.Last();
        const double Side=FVector::DotProduct(Orb.At-Start,Aim.Rotation().RotateVector(FVector::RightVector));
        return Gear->SwiftSequence()==Sequence && Gear->LastSwiftRight()==(Side>0.) &&
            FMath::IsNearlyEqual(FMath::Abs(Side),6.,.001) && Orb.Heavy==Heavy &&
            Orb.Exit.RightPort==(Side>0.) && Orb.Velocity.Equals(Aim*2800.,.001) && Orb.StepsLeft==190;
    };
    if(!TestTrue(TEXT("First accepted side"),Launch(A,false,1))) return false;
    const bool Right=First->LastSwiftRight();
    TestTrue(TEXT("Other shooter uses the opposite port"),Launch(B,false,1) && Second->LastSwiftRight()!=Right);
    A->HasteTime=1.f;
    TestTrue(TEXT("Interleaving repeats the actual side"),Launch(A,false,2) && First->LastSwiftRight()==Right);
    TestTrue(TEXT("A consecutive launch changes sides"),Launch(A,true,3) && First->LastSwiftRight()!=Right);
    auto* Pool=State->FindComponentByClass<UArenaGearPool>();
    A->RelayWeaponSlot=1;
    Pool->PresentAction(A->GetActorLocation(),20,Relay::Courier,false,Right);
    A->RelayWeaponSlot=0;
    Pool->PresentAction(A->GetActorLocation(),20,Relay::Count+3,false);
    State->Warmup=1;
    TestFalse(TEXT("Blocked launch"),Mode->LaunchRelayProjectile(A,Relay::Courier,false,A->GetActorLocation(),FVector::ForwardVector));
    TestTrue(TEXT("Stale, backup and refused cues do not select a feed"),
        First->SwiftSequence()==3 && First->LastSwiftRight()!=Right && Second->SwiftSequence()==1);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaOwnerBlastTest,"ModArena.Gear.OwnerBlast",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaOwnerBlastTest::RunTest(const FString&)
{
    using namespace ArenaCorePlay;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Owner blast world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>();
    auto* State=World->SpawnActor<AArenaState>();
    auto* Controller=World->SpawnActor<AArenaTeamController>();
    auto* Hero=World->SpawnActor<AArenaRunner>(FVector(0,0,200),FRotator::ZeroRotator);
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!Mode || !State || !Controller || !Hero || !Card) return false;
    Controller->Possess(Hero);
    Card->Team=0;
    Card->SetPlayerId(11);
    Hero->SetPlayerState(Card);
    Hero->Grace=0;
    Mode->Match=State;
    Mode->Players={Hero};
    State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Winner=-1;
    State->Warmup=0;
    auto* Gear=Hero->FindComponentByClass<UArenaGear>();
    if(!TestNotNull(TEXT("Owner gear"),Gear)) return false;
    auto* Move=Hero->GetCharacterMovement();
    const FVector Center=Hero->GetActorLocation();
    auto* Floor=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Floor);
    Box->InitBoxExtent(FVector(240,240,5));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Floor->SetRootComponent(Box);
    Box->RegisterComponent();
    Floor->SetActorLocation(Center-FVector(0,0,107));

    // Seed the final part of a real fixed-step flight. Vortex impacts the
    // floor and Comet times out at almost the same height without hitting it.
    auto Detonate=[&](uint8 Kind,int32 InitialHealth=100){
        Hero->Health=InitialHealth;
        Move->PendingLaunchVelocity=FVector::ZeroVector;
        Mode->CoreSim=MakeShared<FArenaCoreSim>();
        auto& Shot=Mode->CoreSim->Moving.AddDefaulted_GetRef();
        Shot.Owner=Hero;
        Shot.RunnerGear=Gear;
        Shot.OwnerLife=Gear->InventoryLife();
        Shot.Kind=Kind;
        Shot.At=Center-FVector(0,0,Kind==Comet?100.:92.);
        Shot.Velocity=Kind==Comet?FVector::ZeroVector:FVector(0,0,-1750);
        Shot.StepsLeft=Kind==Comet?1:20;
        Mode->TickCores(1.f/120.f);
        TestFalse(TEXT("Detonation retires flight"),Mode->CoreSim.IsValid());
        Mode->TickCores(1.f/120.f);
        return InitialHealth-Hero->Health;
    };
    for(const TCHAR* Playlist:{TEXT("DM"),TEXT("TDM"),TEXT("CTF")}){
        State->Playlist=Playlist;
        State->Rules.Switches=0;
        const auto Before=Hero->Wounds.Serial;
        TestEqual(TEXT("Vortex half splash before armor"),Detonate(Vortex),42);
        TestTrue(TEXT("Floor blast reaches the legs once, with upward force"),
            Hero->Wounds.Serial==Before+1 && Hero->Wounds.Energy==3 &&
            (Hero->Wounds.Region==2 || Hero->Wounds.Region==3) && Hero->Wounds.Direction.Z>.99);
        TestTrue(TEXT("Disabled jump switch"),Move->PendingLaunchVelocity.IsZero());
        State->Rules.Switches=FArenaRules::RocketJump;
        TestEqual(TEXT("Comet fuse self-damage"),Detonate(Comet),34);
        TestTrue(TEXT("Comet fuse boosts surviving owner"),Move->PendingLaunchVelocity.Z>900.);
        TestEqual(TEXT("Vortex self-damage with jump enabled"),Detonate(Vortex),42);
        TestTrue(TEXT("Rocket boosts surviving owner"),Move->PendingLaunchVelocity.Z>900.);
        TestEqual(TEXT("Eclipse stays exempt"),Detonate(Eclipse),0);
        TestTrue(TEXT("Eclipse does not boost"),Move->PendingLaunchVelocity.IsZero());
    }
    const auto Prior=Hero->Wounds.Serial;
    Hero->Grace=1.f;
    TestEqual(TEXT("Spawn grace protects the shooter"),Detonate(Vortex),0);
    Hero->Grace=0.f;
    FMoving Hidden;
    Hidden.Kind=Vortex;
    Hidden.At=Center-FVector(0,0,150);
    OwnerBlast(*Mode,Hero,Hidden,380.,105);
    TestEqual(TEXT("Solid cover blocks self-damage"),Hero->Health,100);
    TestEqual(TEXT("Grace and cover block wound cues"),Hero->Wounds.Serial,Prior);
    TestTrue(TEXT("Solid cover blocks jumps"),Move->PendingLaunchVelocity.IsZero());
    Hidden.At=Center-FVector(0,0,95);
    Hidden.CustomDamage=75;
    OwnerBlast(*Mode,Hero,Hidden,380.,105);
    TestEqual(TEXT("Custom launcher retains its own policy"),Hero->Health,100);
    State->Playlist=TEXT("DM");
    TestEqual(TEXT("Self-elimination"),Detonate(Vortex,20),20);
    TestTrue(TEXT("Lethal owner rocket carries explosion classification"),Hero->Wounds.bShatter);
    TestTrue(TEXT("No jump after a lethal hit"),Move->PendingLaunchVelocity.IsZero());
    TestTrue(TEXT("One death and no frag"),Card->Deaths==1 && Card->Frags==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCircuitBudgetTest,"ModArena.Gear.CircuitBudget",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaCircuitBudgetTest::RunTest(const FString& Parameters)
{
    for(const double Side:{-1.,1.}){
        CircuitPlay::FFlight Nuke;
        const FVector Aim=FVector::ForwardVector*Side;
        Nuke.Start(CircuitPlay::Crown,true,FVector::ZeroVector,Aim);
        const FVector Next=Nuke.Advance(FVector::ZeroVector,FVector::ZeroVector);
        TestTrue(TEXT("Unguided Redeemer holds its course"),Next.GetSafeNormal().Equals(Aim));
        Nuke.At=Next;
        const FVector Target(0,Side*400.,0);
        const auto Steered=Nuke.Advance(FVector::ZeroVector,(Target-Next).GetSafeNormal());
        TestTrue(TEXT("Guided Redeemer Alt turns toward crosshair on either side"),Steered.Y*Side>0);
    }
    FArenaCoreSim Sim;
    Sim.Circuit.SetNum(ArenaCorePlay::MaxOrbs-6);
    TestTrue(TEXT("Six free seats for a full Flak Shell split"),Sim.RoomFor(CircuitPlay::Bloom,true));
    auto& Parent=Sim.Circuit.AddDefaulted_GetRef();
    Parent.Path.Start(CircuitPlay::Bloom,true,FVector::ZeroVector,FVector::ForwardVector);
    TestFalse(TEXT("Unsplit Flak Shell reserves all 6 shrapnel children"),Sim.RoomFor(CircuitPlay::Loop,false));
    TestTrue(TEXT("Instant actions remain available"),Sim.RoomFor(CircuitPlay::Needle,true) && Sim.RoomFor(CircuitPlay::Nexus,false) && Sim.RoomFor(CircuitPlay::Duet,false));
    Parent.Path=Parent.Path.Child(0);
    TestTrue(TEXT("Flak shrapnel cannot reserve another generation"),Sim.RoomFor(CircuitPlay::Chorus,false));
    TestFalse(TEXT("Five seats cannot launch six shards"),Sim.RoomFor(CircuitPlay::Bloom,true));
    Sim.Circuit.SetNum(ArenaCorePlay::MaxOrbs-2);
    TestTrue(TEXT("Two seats allow single rocket but block 3-grenade salvo"),Sim.RoomFor(CircuitPlay::Wisp,false) && !Sim.RoomFor(CircuitPlay::Wisp,true));
    TestFalse(TEXT("Reject invalid slot"),Sim.RoomFor(255,false));
    Sim.UpdatingCircuit=true;
    TestFalse(TEXT("No reentry while stepping"),Sim.RoomFor(CircuitPlay::Nexus,false));

    FArenaCoreSim Links;
    auto* Owner=GetMutableDefault<ACharacter>();
    for(int32 I:{4,1,2}){
        auto& Orb=Links.Circuit.AddDefaulted_GetRef();
        Orb.Owner=Owner;
        Orb.Life=I==1?1u:2u;
        Orb.Path.Start(CircuitPlay::Nexus,true,FVector(I*100.,0,0),FVector::ForwardVector);
    }
    TestEqual(TEXT("Nearest live Shock Core wins"),Links.NexusOnLine(Owner,2,FVector::ZeroVector,FVector(500,0,0)),2);
    TestEqual(TEXT("Older life and occluded Shock Cores ignored"),Links.NexusOnLine(Owner,2,FVector::ZeroVector,FVector(180,0,0)),INDEX_NONE);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCorePlayTest,"ModArena.Gear.CorePlay",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaCorePlayTest::RunTest(const FString& Parameters)
{
    using namespace ArenaCorePlay;
    TestEqual(TEXT("Comet direct damage"),CometDirectDamage(false),100);
    TestEqual(TEXT("Comet splash peak"),CometSplashDamage(false),95);
    TestEqual(TEXT("Arc charge"),int32(ArenaCatalog::Base[Arc].MaxCharge),100);
    TestEqual(TEXT("Arc interval"),int32(ArenaCatalog::Base[Arc].DelayMS),50);
    TestEqual(TEXT("Prism interval"),int32(ArenaCatalog::Base[Prism].DelayMS),1450);
    TestEqual(TEXT("Eclipse rapid plasma charge"),int32(ArenaCatalog::Base[Eclipse].MaxCharge),40);
    TestEqual(TEXT("Eclipse rapid plasma interval"),int32(ArenaCatalog::Base[Eclipse].DelayMS),105);
    const FVector Forward=FVector::ForwardVector;
    TestTrue(TEXT("Tide center"),ShotgunCone(Forward,0,11,0.068).Equals(Forward));
    TestEqual(TEXT("Flux full contact at reach"),ContactPoints(55,220.*Forward,220.,&Forward),55);
    TestEqual(TEXT("Flux outside reach"),ContactPoints(55,220.1*Forward,220.,&Forward),0);
    TestEqual(TEXT("Flux heavy inside sweep"),ContactPoints(80,FVector(100,95,0),220.,&Forward),80);
    TestEqual(TEXT("Flux outside sweep"),ContactPoints(55,FVector(100,105,0),220.,&Forward),0);
    TestEqual(TEXT("Flux cannot hit behind"),ContactPoints(55,-120.*Forward,220.,&Forward),0);
    TestTrue(TEXT("Tide 2D circular spread normalized"),ShotgunCone(FVector::ForwardVector,5,11,0.068).IsNormalized());
    TestTrue(TEXT("Tide 2D spread has vertical component"),FMath::Abs(ShotgunCone(FVector::ForwardVector,2,11,0.068).Z)>0.01);
    TestEqual(TEXT("Full field center"),Points(80,0,225),80);
    TestEqual(TEXT("Reduced edge"),Points(80,225,225),20);
    TestEqual(TEXT("Outside field"),Points(80,225.01,225),0);
    TestTrue(TEXT("Rocket direct hit frags unarmored target"),VortexDirectDamage(false)>=100 && VortexDirectDamage(true)>VortexDirectDamage(false));
    TestTrue(TEXT("Rocket close foot splash hits hard"),Points(VortexSplashDamage(false),90.,VortexSplashRadius)>=80);
    FMoving Ball;
    Ball.Kind=Comet;
    Ball.StepsLeft=300;
    Ball.Velocity=FVector(100,0,-100);
    TestTrue(TEXT("Comet rebound"),Ball.Bounce(FVector::UpVector) && Ball.Velocity.Equals(FVector(72,0,72)));
    TestTrue(TEXT("Comet 4 bounded rebounds"),Ball.Bounce(FVector::UpVector) && Ball.Bounce(FVector::UpVector) && Ball.Bounce(FVector::UpVector) && !Ball.Bounce(FVector::UpVector));
    Ball.Kind=Vortex;
    Ball.Bounces=0;
    TestFalse(TEXT("Vortex stays direct"),Ball.Bounce(FVector::UpVector));
    for(const int32 Rate:{30,60,120,240,480}){
        FArenaCoreSim Sim;
        FMoving Normal,Light;
        Normal.Kind=Light.Kind=Comet;
        Normal.Velocity=Light.Velocity=FVector(1000,0,0);
        int32 Steps=0;
        for(int32 Frame=0;Frame<Rate*2;++Frame){
            const int32 Delta=Sim.TakeSteps(1.f/Rate);
            Steps+=Delta;
            for(int32 N=0;N<Delta;++N){
                Normal.At=Normal.Advance(2.05f);
                Light.At=Light.Advance(2.05f*.55f);
            }
        }
        TestEqual(TEXT("Two seconds of simulation"),Steps,240);
        TestTrue(TEXT("Fixed path across rates"),FMath::IsNearlyEqual(Normal.At.X,2000.,.001));
        TestTrue(TEXT("Low gravity affects Comet"),FMath::IsNearlyEqual(Light.At.Z,Normal.At.Z*.55,.001));
    }
    // Include the original 30 fps, 18% speed camera pass. At this rate
    // a render interval is 6 ms while the simulation advances every 8.33 ms.
    for(int32 Rate:{30,60,144,240,480}){
        for(float Speed:{.18f,1.f}){
            FArenaCoreSim Sim;
            FMoving Flight;
            Flight.Kind=Vortex;
            Flight.Velocity=FVector(-1750,0,0);
            FVector Previous=Flight.At;
            const float Dt=Speed/Rate;
            double PeakError=0.;
            for(int32 I=0;I<Rate;++I){
                const int32 Steps=Sim.TakeSteps(Dt);
                for(int32 J=0;J<Steps;++J) Flight.At=Flight.Advance(2.05f);
                const FVector Draw=Flight.PresentationAt(Sim.Carry);
                PeakError=FMath::Max(PeakError,(Draw-Previous-Flight.Velocity*Dt).Size());
                Previous=Draw;
            }
            TestTrue(FString::Printf(TEXT("Steady rocket at %d fps and %.2fx"),Rate,Speed),PeakError<.001);
            TestTrue(TEXT("Flight sampling leaves the fixed-step trace position intact"),
                Flight.At.Equals(Flight.Velocity*(Dt*Rate-Sim.Carry),.001));
            Flight.Kind=Comet;
            TestTrue(TEXT("Do not project a bounce past cover"),Flight.PresentationAt(.006)==Flight.At);
        }
    }
    // Verify spawn-once deterministic client projectile prediction (NET-7).
    {
        FArenaOrbView Rocket;
        Rocket.Id=1;
        Rocket.Origin=FVector(100,200,300);
        Rocket.Velocity=FVector(1750,0,0);
        Rocket.Gravity=0.f;
        Rocket.LaunchTime=10.f;
        Rocket.Kind=Vortex;
        TestTrue(TEXT("Rocket linear prediction exact"),
            Rocket.PredictAt(11.5).Equals(FVector(100+1750*1.5,200,300),.05));
        TestTrue(TEXT("Rocket clamps pre-launch clock"),
            Rocket.PredictAt(9.5).Equals(Rocket.Origin,.01));

        FArenaOrbView Grenade;
        Grenade.Id=2;
        Grenade.Origin=FVector(0,0,400);
        Grenade.Velocity=FVector(1350,0,0);
        Grenade.Gravity=-860.f;
        Grenade.LaunchTime=20.f;
        Grenade.Kind=Comet;
        FMoving SimBall;
        SimBall.Kind=Comet;
        SimBall.At=FVector(0,0,400);
        SimBall.Velocity=FVector(1350,0,0);
        for(int32 N=0;N<120;++N) SimBall.At=SimBall.Advance(2.05f);
        TestTrue(TEXT("Comet parabolic prediction tracks 120 Hz sim"),
            FVector::Dist(Grenade.PredictAt(21.0),SimBall.At)<4.0);
    }
    // Verify point-blank unbounced Flak multi-shard gibbing vs ordinary ricochet falls.
    {
        TPair<double,int32> Entry{10.0,0};
        bool bTear=false;
        EArenaFatalSource Src=EArenaFatalSource::Ordinary;
        // Single unbounced shard stays ordinary.
        FArenaCoreSim::EvaluateFlakTrauma(0,16,10.00,Entry,bTear,Src);
        TestTrue(TEXT("Single Flak shard stays ordinary"),!bTear && Src==EArenaFatalSource::Ordinary);
        // 3rd shard (48 dmg) tears limbs; 4th shard (64 dmg) shatters/gibs!
        FArenaCoreSim::EvaluateFlakTrauma(0,16,10.02,Entry,bTear,Src);
        FArenaCoreSim::EvaluateFlakTrauma(0,16,10.03,Entry,bTear,Src);
        TestTrue(TEXT("3 unbounced Flak shards trigger limb tear"),bTear && Src==EArenaFatalSource::Ordinary);
        FArenaCoreSim::EvaluateFlakTrauma(0,16,10.04,Entry,bTear,Src);
        TestTrue(TEXT("4 unbounced Flak shards trigger explosive gib"),bTear && Src==EArenaFatalSource::Explosion);
        // Bounced ricochet shards NEVER escalate or gib.
        FArenaCoreSim::EvaluateFlakTrauma(1,16,10.05,Entry,bTear,Src);
        TestTrue(TEXT("Ricochet Flak shard stays ordinary"),!bTear && Src==EArenaFatalSource::Ordinary);
        // Stale window resets trauma counter.
        FArenaCoreSim::EvaluateFlakTrauma(0,16,10.50,Entry,bTear,Src);
        TestTrue(TEXT("Stale Flak burst resets cleanly"),!bTear && Src==EArenaFatalSource::Ordinary && Entry.Value==16);
    }
    // Verify Translocator capsule safety on open floor, beside wall, and under low ceiling.
    {
        auto* W=UWorld::CreateWorld(EWorldType::Game,false);
        if(TestNotNull(TEXT("Translocator safety world"),W)){
            ON_SCOPE_EXIT { W->DestroyWorld(false); };
            W->InitializeActorsForPlay(FURL());
            auto* TestPawn=W->SpawnActor<AArenaRunner>(FVector(0,0,500),FRotator::ZeroRotator);
            auto* State=W->SpawnActor<AArenaState>();
            if(TestNotNull(TEXT("Translocator test pawn"),TestPawn) && TestNotNull(TEXT("Translocator state"),State)){
                FVector Dest=FVector::ZeroVector;
                // Floor at Z=0 -> open space above should succeed.
                State->Panel(FVector(0,0,-10),FVector(600,600,20),FLinearColor::Gray,0,true);
                TestTrue(TEXT("Open floor Translocator spot valid"),
                    FArenaCoreSim::FindSafeTranslocatorSpot(W,TestPawn,FVector(0,0,2),FVector::UpVector,Dest) && Dest.Z>=85.f);
                // Wall at X=10 with normal -X -> pushes player outward to negative X.
                State->Panel(FVector(1000,0,90),FVector(20,400,400),FLinearColor::Gray,0,true);
                TestTrue(TEXT("Wall-mounted Translocator pushes outward"),
                    FArenaCoreSim::FindSafeTranslocatorSpot(W,TestPawn,FVector(988,0,90),FVector(-1,0,0),Dest) && Dest.X<=960.f);
                // Tight pocket under a 110 cm low ceiling -> capsule (176 cm tall) cannot fit, must reject!
                State->Panel(FVector(-1000,0,-10),FVector(400,400,20),FLinearColor::Gray,0,true);
                State->Panel(FVector(-1000,0,110),FVector(400,400,20),FLinearColor::Gray,0,true);
                TestFalse(TEXT("Low-ceiling pocket rejects unsafe Translocator teleport"),
                    FArenaCoreSim::FindSafeTranslocatorSpot(W,TestPawn,FVector(-1000,0,2),FVector::UpVector,Dest));
            }
        }
    }
    return true;
}
#endif
