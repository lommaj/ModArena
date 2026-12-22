#include "ArenaMode.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
#include "ArenaProjectileArt.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

namespace ArenaCorePlay
{
enum ESlot : uint8 { Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism, Eclipse };
constexpr double Step=1./120.;
constexpr int MaxOrbs=64;
constexpr int32 VortexDirectDamage(bool Heavy){return Heavy?135:115;}
constexpr int32 VortexSplashDamage(bool Heavy){return Heavy?125:105;}
constexpr double VortexSplashRadius=380.;
constexpr int32 CometDirectDamage(bool Heavy){return Heavy?108:100;}
constexpr int32 CometSplashDamage(bool){return 95;}
constexpr double CometSplashRadius=260.;
static_assert(Eclipse+1==ArenaCatalog::Size);
static_assert(CircuitPlay::Count==ArenaCatalog::Size && CircuitPlay::Step==Step);

// Circuit flights stay separate from the base catalog even when the slot
// number is shared. Children inherit ownership and life, never a visual.
struct FCircuitOrb
{
    CircuitPlay::FFlight Path;
    TWeakObjectPtr<ACharacter> Owner;
    TWeakObjectPtr<UArenaGear> Gear;
    uint32 Life=0;
    uint32 NetId=0;
    float TrailTimer=0.f;
    TWeakObjectPtr<UStaticMeshComponent> Visual;

    void Retire()
    {
        if(auto* Shape=Visual.Get()) ArenaProjectileArt::Retire(Shape);
        Visual.Reset();
    }
    void Present(AArenaMode& Mode,float Dt)
    {
        if(Mode.GetNetMode()==NM_DedicatedServer) return;
        auto* Shape=Visual.Get();
        if(!Shape){
            const auto Tint=ArenaCatalog::View(Mode.Match,Path.Kind,0).Tint;
            Shape=Mode.Panel(Path.At,FVector(Path.Kind==CircuitPlay::Crown?48.:24.),Tint,11,false);
            if(!Shape) return;
            Shape->SetStaticMesh(Mode.Match->Sphere);
            ArenaProjectileArt::Dress(Shape,Mode.Match,Path.Kind,true,Path.Field,Path.Alternate,Path.Shard,false);
            Visual=Shape;
        }
        ArenaProjectileArt::Update(Shape,Mode.Match,Path.At,Path.Velocity,Path.Kind,true,Path.Field,TrailTimer,Dt,Path.Alternate,Path.Shard,false);
    }
};

struct FMoving
{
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
    FHitResult Hit;
    Hit.TraceStart=Orb.At;
    Hit.ImpactPoint=Center;
    Hit.ImpactNormal=(Orb.At-Center).GetSafeNormal();
    // Half splash before armor, routed as environmental damage so team
    // immunity stays intact and a self-elimination never grants a frag.
    Mode.HurtPlayer(Hero,FMath::Max(1,Splash/2),nullptr,&Hit,Orb.Heavy,true);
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
    return Count;
}
}

struct FArenaCoreSim
{
    TArray<ArenaCorePlay::FMoving> Moving;
    TArray<ArenaCorePlay::FCircuitOrb> Circuit;
    bool UpdatingCircuit=false;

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
    if(!IsCircuit && Core>Eclipse) return false;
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
    }else if(Core==Comet || Core==Vortex || Core==Eclipse){
        if((Hero && !Hero->FindComponentByClass<UArenaGear>()) ||
           (CoreSim && CoreSim->Moving.Num()>=MaxOrbs)) return true;
    }
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && (!Hero || Hero->Scorecard()))
        Pool->PresentAction(Start,Hero?Hero->Scorecard()->GetPlayerId():AArenaState::BotId(Bot),Core,Heavy);
    if(IsCircuit){
        const auto R=CircuitPlay::Rule(Core,Heavy);
        const uint32 Life=Hero?CircuitGear->InventoryLife():uint32(Stats[Bot].Life);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitProof")))
            UE_LOG(LogTemp,Display,TEXT("CIRCUIT cast slot=%d alt=%d lanes=%d steps=%d"),
                int32(Core),int32(Heavy),int32(R.Count),int32(R.Steps));
#endif
        if(R.Steps){
            if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
            for(int32 Lane=0;Lane<R.Count;++Lane){
                FCircuitOrb Orb;
                if(!Orb.Path.Start(Core,Heavy,Start,Aim,Lane)) continue;
                Orb.Owner=Who;
                Orb.Gear=CircuitGear;
                Orb.Life=Life;
                Orb.NetId=++NextOrbId;
                CoreSim->Circuit.Add(MoveTemp(Orb));
            }
            if(Hero) Hero->Feedback(Heavy?5:4);
            return true;
        }
        for(int32 Lane=0;Lane<R.Count && Match->Winner<0;++Lane){
            const FVector Direction=CircuitPlay::Direction(Core,Heavy,Aim,Lane,FMath::RoundToInt(Match->Elapsed*1000.f));
            const FVector End=Start+Direction*R.Range;
            FHitResult Contact;
            const bool Through=TraceArenaPulse(Start,End,Who,Contact);
            if(Core==CircuitPlay::Nexus && CoreSim){
                const FVector Limit=Contact.bBlockingHit?FVector(Contact.ImpactPoint):End;
                const int32 Index=CoreSim->NexusOnLine(Who,Life,Start,Limit);
                if(Index!=INDEX_NONE){
                    const FVector Center=CoreSim->Circuit[Index].Path.At;
                    // The radius tolerance cannot reach around a corner. Only
                    // break a crossed pane on the route actually resolved.
                    FHitResult Block;
                    const bool Crossed=TraceArenaPulse(Start,Center,Who,Block);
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
                                ResolveCore(Who,true,Center,Dir,Hit,Value,false,Core,true,false);
                            });
                        return true;
                    }
                }
            }
            if(Through) BreakWindow();
            ResolveCore(Who,Heavy,Start,Direction*(R.Range/4000.),Contact,R.Value,Lane==0,Core);
        }
        return true;
    }
    auto CastLine=[&](const FVector& Direction,double Range,int32 Value,bool Announce=true,bool AllowHeadshot=true){
        FHitResult Contact;
        if(TraceArenaPulse(Start,Start+Direction*Range,Who,Contact)) BreakWindow();
        if(Hero && Heavy && Core==ArenaCorePlay::Pulse) BoostFromContact(Hero,Contact);
        const FVector DrawAim=Contact.bBlockingHit?Direction:Direction*(Range/4000.);
        ResolveCore(Who,Heavy,Start,DrawAim,Contact,Value,Announce,255,false,true,AllowHeadshot);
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
                    CastLine(Fan(Aim,Lane),Custom->RangeCm,ScaledDmg,I==0);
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
                if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
                FMoving& Orb=CoreSim->Moving.AddDefaulted_GetRef();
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
            CastLine(ShotgunCone(Aim,I,11,0.068),Item.BotRange,Damage,I==0,false);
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
                First=false;
            },&Aim);
        if(!Hits) ResolveCore(Who,Heavy,Start,Aim*(Item.BotRange/4000.),FHitResult(),1);
        break;}
    case Arc:
        CastLine(Aim,1100,Heavy?11:8,true,false);
        break;
    case Prism:{
        // Quake III Railgun: instant piercing beam across multiple targets with iconic helical spiral!
        TArray<FHitResult> RailHits;
        bool BrokeGlass=false;
        TraceRailBeam(Start,Start+Aim*8000,Who,RailHits,BrokeGlass);
        if(BrokeGlass) BreakWindow();
        // A piercing shot has one visual path, regardless of damage recipients.
        // Draw it before a lethal hit can end the match.
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>()){
            const auto* Stop=RailHits.IsEmpty() || Cast<AArenaRunner>(RailHits.Last().GetActor()) ? nullptr : &RailHits.Last();
            const FVector From=Hero?Start+Hero->GetControlRotation().RotateVector({45,17,-16}):Start;
            Pool->PresentPulse(Who,From,Stop?FVector(Stop->ImpactPoint):Start+Aim*8000,
                Stop?FVector(Stop->ImpactNormal):FVector::ZeroVector,Heavy,Core);
        }
        if(RailHits.IsEmpty()) ResolveCore(Who,Heavy,Start,Aim*2.,FHitResult(),Heavy?120:100,true,255,false,false);
        for(int32 I=0;I<RailHits.Num() && Match->Winner<0;++I)
            ResolveCore(Who,Heavy,Start,Aim,RailHits[I],Heavy?120:100,I==0,255,false,false,false);
        break;}
    case Comet:
    case Vortex:
    case Eclipse:{
        auto* Gear=Hero?Hero->FindComponentByClass<UArenaGear>():nullptr;
        if(!CoreSim) CoreSim=MakeShared<FArenaCoreSim>();
        FMoving& Orb=CoreSim->Moving.AddDefaulted_GetRef();
        Orb.Owner=Who;
        Orb.RunnerGear=Gear;
        Orb.OwnerLife=Gear?Gear->InventoryLife():uint32(Stats[Bot].Life);
        Orb.NetId=++NextOrbId;
        Orb.Kind=Core;
        Orb.Heavy=Heavy;
        Orb.At=Start;
        // Comet (Q3 Grenade) launches with authentic upward lob arc; Vortex (Rocket) flies straight;
        // Eclipse (Q3 Plasma Gun) fires fast 2400 cm/s rapid glowing electric-cyan plasma bolts!
        Orb.Velocity=Aim*(Core==Comet?1350.:Core==Vortex?1750.:2400.);
        if(Core==Comet) Orb.Velocity.Z+=260.;
        Orb.StepsLeft=Core==Comet?300:Core==Vortex?360:220;
        if(GetNetMode()!=NM_DedicatedServer){
            const FLinearColor Tint=ArenaCatalog::Base[Core].Tint;
            auto* Shape=Panel(Start,FVector(24.),Tint,11,false);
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

bool AArenaMode::LaunchRelayProjectile(AArenaRunner* Who,uint8 RoleIndex,bool Heavy,FVector Start,FVector Aim)
{
    using namespace ArenaCorePlay;
    if(!HasAuthority() || !Match || Match->bLobbyOpen || Match->Winner>=0 || Match->Warmup>0 || !IsValid(Who)) return false;
    // Roles 0 (Swift Nailgun), 1 (Bastion Demoman Pipebomb), 2 (Mender Super-Nail), 3 (Anchor Soldier Rocket)
    if(RoleIndex>3) return false;
    if(CoreSim && CoreSim->Moving.Num()>=MaxOrbs) return true;
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Who->Scorecard())
        Pool->PresentAction(Start,Who->Scorecard()->GetPlayerId(),RoleIndex,Heavy);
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
    const auto& Weapon=ArenaCatalog::Rows(TEXT("relay"))[RoleIndex];
    Orb.CustomDamage=Heavy?Weapon.Secondary:Weapon.Primary;
    const FVector Right=Aim.Rotation().RotateVector(FVector::RightVector);
    const double BarrelSide=(RoleIndex==0 || RoleIndex==2)?((NextOrbId&1)?6.0:-6.0):0.0;
    Orb.At=Start+Aim*28.0+Right*BarrelSide;
    if(RoleIndex==3){ // Soldier Rocket
        Orb.Velocity=Aim*1750.;
        Orb.StepsLeft=360;
        Orb.CustomSplash=280.f;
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
    if(GetNetMode()!=NM_DedicatedServer){
        const FLinearColor Tint=ArenaCatalog::View(Match,0,RoleIndex).Tint;
        auto* Shape=Panel(Orb.At,FVector(20.),Tint,11,false);
        if(Shape){
            Shape->SetStaticMesh(Match->Sphere);
            ArenaProjectileArt::Dress(Shape,Match,RoleIndex,false,false,Heavy,false,true);
            Orb.Visual=Shape;
        }
    }
    Who->Feedback(Heavy?5:4);
    return true;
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
            Done=Hero->Health<=0 || Hero->Frozen || Hero->GetActorLocation().Z<-600 ||
                (!Gear && !Orb.bRelay) || (Gear && Gear->InventoryLife()!=Orb.OwnerLife) || !Players.Contains(Hero) ||
                !Hero->GetController() || !AllowContact(Hero);
        }
        if(!Done && !Hero){
            const int32 Bot=Guides.IndexOfByKey(OwnerPlayer);
            Done=!Stats.IsValidIndex(Bot) || Stats[Bot].HP<=0 || uint32(Stats[Bot].Life)!=Orb.OwnerLife ||
                OwnerPlayer->GetActorLocation().Z<-500;
        }
        const bool BaseProjectile=!Orb.bRelay && (Orb.Kind==Comet || Orb.Kind==Vortex || Orb.Kind==Eclipse);
        auto Spread=[&](double Radius,int32 MaxValue,const AActor* Direct){
            Around(*this,OwnerPlayer,Orb.At,Radius,MaxValue,Direct,
                [&](FVector Dir,const FHitResult& Contact,int32 Value){
                    ResolveCore(OwnerPlayer,Orb.Heavy,Orb.At,Dir,Contact,Value,false,Orb.Kind,true,!BaseProjectile);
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
            if(TraceArenaPulse(From,To,OwnerPlayer,Contact)) BreakWindow();
            Orb.At=Contact.bBlockingHit?FVector(Contact.ImpactPoint)+FVector(Contact.ImpactNormal)*2.:To;
            --Orb.StepsLeft;
            if(!Contact.bBlockingHit && Orb.StepsLeft>0) continue;
            AActor* Other=Contact.GetActor();
            if(Contact.bBlockingHit && !Cast<AArenaRunner>(Other) && !Cast<AImpactRig>(Other) &&
               Orb.Bounce(Contact.ImpactNormal)){
                if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
                    Pool->PresentPulse(OwnerPlayer,From,Orb.At,Contact.ImpactNormal,false,Orb.bRelay?255:Orb.Kind,BaseProjectile && Orb.Kind==Comet);
                continue;
            }
            // One detonation at the impact or fuse position, even if the
            // blast touches several players or the grenade expires mid-air.
            if(BaseProjectile){
                if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>()){
                    const FVector Normal=Contact.bBlockingHit?FVector(Contact.ImpactNormal):FVector::UpVector;
                    Pool->PresentPulse(OwnerPlayer,From,Contact.bBlockingHit?FVector(Contact.ImpactPoint):Orb.At,Normal,Orb.Heavy,Orb.Kind);
                }
            }
            if(Contact.bBlockingHit){
                const bool bRocketJump=Hero && (Orb.bRelay?(Orb.Kind==Relay::Anchor || Orb.Kind==Relay::Warden):
                    Orb.CustomDamage>0 && (Orb.Kind==Vortex || Orb.Kind==Comet));
                if(bRocketJump) BoostFromContact(Hero,Contact);
                const int32 DirectDamage=Orb.CustomDamage>0?Orb.CustomDamage:
                    Orb.Kind==Eclipse?(Orb.Heavy?28:22):Orb.Kind==Vortex?VortexDirectDamage(Orb.Heavy):CometDirectDamage(Orb.Heavy);
                const bool bExplosive=Orb.bRelay?(Orb.CustomSplash>0.f):(Orb.Kind!=Eclipse);
                // Only direct alternate hits may trigger the class counter. A zero
                // value asks ResolveCore to check protection, apply the counter,
                // then read PlayerContact from the same catalog as at launch.
                // A changed class keeps its original shot damage, never a new counter.
                const bool RoleContact=Orb.bRelay && Orb.Heavy && Hero && Cast<AArenaRunner>(Other) &&
                    ArenaCatalog::Kit(Hero)==Orb.Kind;
                ResolveCore(OwnerPlayer,Orb.Heavy,From,Orb.Velocity.GetSafeNormal(),Contact,
                    RoleContact?0:DirectDamage,false,Orb.bRelay?255:Orb.Kind,bExplosive,!BaseProjectile,
                    !BaseProjectile || Orb.CustomDamage>0);
            }
            const double Radius=Orb.CustomSplash>=0.f?double(Orb.CustomSplash):
                Orb.Kind==Eclipse?110.:Orb.Kind==Comet?CometSplashRadius:VortexSplashRadius;
            if(Radius>0.){
                const int32 SplashDamage=Orb.bRelay?Relay::SplashDamage(Orb.Kind):
                    Orb.CustomDamage>0?FMath::Max(1,FMath::RoundToInt(Orb.CustomDamage*.85f)):
                    Orb.Kind==Eclipse?16:Orb.Kind==Vortex?VortexSplashDamage(Orb.Heavy):CometSplashDamage(Orb.Heavy);
                Spread(Radius,SplashDamage,Other);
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
            ArenaProjectileArt::Update(Shape,Match,Orb.PresentationAt(Sim.Carry),Orb.Velocity,Orb.Kind,false,Orb.Field,Orb.TrailTimer,Dt,Orb.Heavy,false,Orb.bRelay);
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
                            ResolveCore(Source,P.Alternate,P.At,Dir,Hit,Value,false,P.Kind,true,false);
                        });
                };
                if(P.Field){
                    // UT99 Bio-Rifle sticky mine: detonates when an enemy enters 135 cm proximity OR fuse expires!
                    if(P.Pulse()){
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
                    const FVector From=P.At;
                    FVector Guide=FVector::ZeroVector;
                    if(P.Kind==CircuitPlay::Crown && P.Alternate){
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
                        ResolveCore(Source,P.Alternate,From,Dir,Contact,R.Value,false,P.Kind,R.Radius>0,false);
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
                            }
                        }
                    }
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

void AArenaMode::SyncOrbsToState() const
{
    if(!Match) return;
    struct FDesc { uint32 Id; FVector At,Vel; float Gravity; uint8 Kind; bool Field; uint8 StyleFlags; };
    TArray<FDesc,TInlineAllocator<16>> Active;
    const float GravityScale=Match->Rules.EffectiveGravity()/2.05f;
    for(const auto& O:Orbs){
        if(!O.Visual.IsValid()) continue;
        Active.Add({O.NetId,O.Visual->GetComponentLocation(),O.Velocity,0.f,0,false,0});
    }
    if(CoreSim){
        for(const auto& Orb:CoreSim->Moving){
            const float Grav=(!Orb.Field && ((Orb.bRelay && Orb.Kind==1) || (!Orb.bRelay && Orb.Kind==ArenaCorePlay::Comet)))?-860.f*GravityScale:0.f;
            const uint8 Flags=uint8((Orb.Heavy?1:0)|(Orb.bRelay?4:0));
            Active.Add({Orb.NetId,Orb.PresentationAt(CoreSim->Carry),Orb.Field?FVector::ZeroVector:Orb.Velocity,Grav,Orb.Kind,Orb.Field,Flags});
        }
        for(const auto& Orb:CoreSim->Circuit){
            float Grav=0.f;
            if(!Orb.Path.Field){
                if(Orb.Path.Kind==CircuitPlay::Vault) Grav=-980.f*GravityScale;
                else if(Orb.Path.Kind==CircuitPlay::Wisp && Orb.Path.Alternate) Grav=-920.f*GravityScale;
                else if(Orb.Path.Kind==CircuitPlay::Bloom) Grav=(Orb.Path.Alternate && !Orb.Path.Shard?-920.f:-340.f)*GravityScale;
            }
            const uint8 Flags=uint8((Orb.Path.Alternate?1:0)|(Orb.Path.Shard?2:0));
            Active.Add({Orb.NetId,Orb.Path.At,Orb.Path.Field?FVector::ZeroVector:Orb.Path.Velocity,Grav,Orb.Path.Kind,Orb.Path.Field,Flags});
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
            List.MarkItemDirty(View);
            NetChanged=true;
        }else{
            // Keep server-local Location fresh for host proofs without dirtying network state.
            Found->Location=D.At;
            const FVector Pred=Found->PredictAt(Now);
            const bool Diverged=Found->Field!=D.Field || Found->Kind!=D.Kind || Found->StyleFlags!=D.StyleFlags ||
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ArenaTeamBots.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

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
        TestEqual(TEXT("Vortex half splash before armor"),Detonate(Vortex),42);
        TestTrue(TEXT("Disabled jump switch"),Move->PendingLaunchVelocity.IsZero());
        State->Rules.Switches=FArenaRules::RocketJump;
        TestEqual(TEXT("Comet fuse self-damage"),Detonate(Comet),34);
        TestTrue(TEXT("Comet fuse boosts surviving owner"),Move->PendingLaunchVelocity.Z>900.);
        TestEqual(TEXT("Vortex self-damage with jump enabled"),Detonate(Vortex),42);
        TestTrue(TEXT("Rocket boosts surviving owner"),Move->PendingLaunchVelocity.Z>900.);
        TestEqual(TEXT("Eclipse stays exempt"),Detonate(Eclipse),0);
        TestTrue(TEXT("Eclipse does not boost"),Move->PendingLaunchVelocity.IsZero());
    }
    Hero->Grace=1.f;
    TestEqual(TEXT("Spawn grace protects the shooter"),Detonate(Vortex),0);
    Hero->Grace=0.f;
    FMoving Hidden;
    Hidden.Kind=Vortex;
    Hidden.At=Center-FVector(0,0,150);
    OwnerBlast(*Mode,Hero,Hidden,380.,105);
    TestEqual(TEXT("Solid cover blocks self-damage"),Hero->Health,100);
    TestTrue(TEXT("Solid cover blocks jumps"),Move->PendingLaunchVelocity.IsZero());
    Hidden.At=Center-FVector(0,0,95);
    Hidden.CustomDamage=75;
    OwnerBlast(*Mode,Hero,Hidden,380.,105);
    TestEqual(TEXT("Custom launcher retains its own policy"),Hero->Health,100);
    State->Playlist=TEXT("DM");
    TestEqual(TEXT("Self-elimination"),Detonate(Vortex,20),20);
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
    return true;
}
#endif
