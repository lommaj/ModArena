#include "ArenaMode.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
#include "ArenaProjectileArt.h"
#include "Conversion/CircuitPlay.h"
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
constexpr int32 CometDirectDamage(bool Heavy){return Heavy?108:88;}
constexpr int32 CometSplashDamage(bool Heavy){return Heavy?95:74;}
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
            Shape=Mode.Panel(Path.At,FVector(Path.Kind==CircuitPlay::Crown?36.:24.),Tint,11,false);
            if(!Shape) return;
            Shape->SetStaticMesh(Mode.Match->Sphere);
            ArenaProjectileArt::Dress(Shape,Mode.Match,Path.Kind,true,Path.Field);
            Visual=Shape;
        }
        ArenaProjectileArt::Update(Shape,Mode.Match,Path.At,Path.Velocity,Path.Kind,true,Path.Field,TrailTimer,Dt);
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

    FVector Advance(float Gravity)
    {
        if(CustomGravity>=0.f) Velocity.Z-=CustomGravity*Step*Gravity/2.05;
        else if(Kind==Comet) Velocity.Z-=760.*Step*Gravity/2.05;
        return At+Velocity*Step;
    }
    bool Bounce(FVector Normal)
    {
        const int32 Limit=CustomMaxBounces>=0?CustomMaxBounces:(Kind==Comet?3:0);
        if(Limit<=0 || Bounces>=Limit || StepsLeft<=0) return false;
        Velocity=Velocity.MirrorByVector(Normal)*.8;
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

int32 Points(int32 Max,double Distance,double Range)
{
    if(Distance>Range) return 0;
    return FMath::Max(1,FMath::RoundToInt(Max*(1.-.75*Distance/Range)));
}

// A direct contact already scored. Other players and rigs need an
// unobstructed line from the center of the effect to their own collider.
template<typename Apply>
int32 Around(AArenaMode& Mode,ACharacter* Owner,FVector Center,double Range,int32 Max,
             const AActor* Direct,Apply&& Resolve)
{
    int32 Count=0;
    auto Visit=[&](AActor* Other,const FVector& At){
        if(Other==Owner || Other==Direct || Mode.Match->Winner>=0) return;
        const int32 Value=Points(Max,FVector::Distance(Center,At),Range);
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
    if(!IsCircuit && (!Core || Core>Eclipse)) return false;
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
            const FVector Direction=CircuitPlay::Direction(Core,Heavy,Aim,Lane);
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
                            Pool->PresentPulse(Who,Start,Center,-Direction,true,Core);
                        Around(*this,Who,Center,R.Radius,R.Area,nullptr,
                            [&](FVector Dir,const FHitResult& Hit,int32 Value){
                                ResolveCore(Who,true,Center,Dir,Hit,Value,false,Core,true);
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
    auto CastLine=[&](const FVector& Direction,double Range,int32 Value,bool Announce=true){
        FHitResult Contact;
        if(TraceArenaPulse(Start,Start+Direction*Range,Who,Contact)) BreakWindow();
        const FVector DrawAim=Contact.bBlockingHit?Direction:Direction*(Range/4000.);
        ResolveCore(Who,Heavy,Start,DrawAim,Contact,Value,Announce);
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
    switch(Core){
    case Tide:
        for(const int32 Lane:{0,-1,1,-2,2}){
            if(Match->Winner>=0) break;
            CastLine(Fan(Aim,Lane),2350,Heavy?18:13,Lane==0);
        }
        break;
    case Nova:
        CastLine(Aim,3900,Heavy?24:16);
        break;
    case Flux:{
        const FVector Center=Who->GetActorLocation();
        bool First=true;
        const int32 Hits=Around(*this,Who,Center,Heavy?275.:225.,Heavy?105:78,nullptr,
            [&](FVector Dir,const FHitResult& Contact,int32 Value){
                ResolveCore(Who,Heavy,Center,Dir,Contact,Value,First,255,true);
                First=false;
            });
        if(!Hits) ResolveCore(Who,Heavy,Start,Aim*.05,FHitResult(),1);
        break;}
    case Arc:
        CastLine(Aim,960,Heavy?15:9);
        break;
    case Prism:
        CastLine(Aim,8000,Heavy?120:100);
        break;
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
        Orb.Velocity=Aim*(Core==Comet?1400.:Core==Vortex?1750.:1150.);
        Orb.StepsLeft=Core==Comet?288:Core==Vortex?360:144;
        if(GetNetMode()!=NM_DedicatedServer){
            const FLinearColor Tint=ArenaCatalog::Base[Core].Tint;
            auto* Shape=Panel(Start,FVector(Core==Eclipse?36.:24.),Tint,11,false);
            if(Shape){
                Shape->SetStaticMesh(Match->Sphere);
                ArenaProjectileArt::Dress(Shape,Match,Core,false,false);
                Orb.Visual=Shape;
            }
        }
        if(Hero) Hero->Feedback(Heavy?5:4);
        break;}
    default:return false;
    }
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
                !Gear || Gear->InventoryLife()!=Orb.OwnerLife || !Players.Contains(Hero) ||
                !Hero->GetController() || !AllowContact(Hero);
        }
        if(!Done && !Hero){
            const int32 Bot=Guides.IndexOfByKey(OwnerPlayer);
            Done=!Stats.IsValidIndex(Bot) || Stats[Bot].HP<=0 || uint32(Stats[Bot].Life)!=Orb.OwnerLife ||
                OwnerPlayer->GetActorLocation().Z<-500;
        }
        auto Spread=[&](double Radius,int32 MaxValue,const AActor* Direct){
            Around(*this,OwnerPlayer,Orb.At,Radius,MaxValue,Direct,
                [&](FVector Dir,const FHitResult& Contact,int32 Value){
                    ResolveCore(OwnerPlayer,Orb.Heavy,Orb.At,Dir,Contact,Value,false,Orb.Kind,true);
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
               Orb.Bounce(Contact.ImpactNormal)) continue;
            if(Contact.bBlockingHit){
                if(Hero && Orb.Kind!=Eclipse) BoostFromContact(Hero,Contact);
                const int32 DirectDamage=Orb.CustomDamage>0?Orb.CustomDamage:
                    Orb.Kind==Eclipse?36:Orb.Kind==Vortex?VortexDirectDamage(Orb.Heavy):CometDirectDamage(Orb.Heavy);
                ResolveCore(OwnerPlayer,Orb.Heavy,From,Orb.Velocity.GetSafeNormal(),Contact,
                    DirectDamage,false,Orb.Kind,true);
            }
            if(Orb.Kind==Eclipse){
                Orb.OpenField();
                if(auto* Shape=Orb.Visual.Get()) Shape->SetWorldScale3D(FVector(.75));
            }else{
                const double Radius=Orb.CustomSplash>0.f?double(Orb.CustomSplash):
                    Orb.Kind==Comet?CometSplashRadius:VortexSplashRadius;
                const int32 SplashDamage=Orb.CustomDamage>0?FMath::Max(1,FMath::RoundToInt(Orb.CustomDamage*.85f)):
                    Orb.Kind==Vortex?VortexSplashDamage(Orb.Heavy):CometSplashDamage(Orb.Heavy);
                Spread(Radius,SplashDamage,Other);
                Done=true;
            }
        }
        if(Done || Match->Winner>=0){
            if(auto* Shape=Orb.Visual.Get()) ArenaProjectileArt::Retire(Shape);
            Sim.Moving.RemoveAtSwap(I);
        }else if(auto* Shape=Orb.Visual.Get()){
            ArenaProjectileArt::Update(Shape,Match,Orb.At,Orb.Velocity,Orb.Kind,false,Orb.Field,Orb.TrailTimer,Dt);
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
                const auto R=CircuitPlay::Rule(P.Kind,P.Alternate);
                auto Area=[&](const AActor* Direct){
                    if(!R.Radius || !R.Area) return;
                    Around(*this,Source,P.At,R.Radius,R.Area,Direct,
                        [&](FVector Dir,const FHitResult& Hit,int32 Value){
                            ResolveCore(Source,P.Alternate,P.At,Dir,Hit,Value,false,P.Kind,true);
                        });
                };
                if(P.Field){
                    if(P.Pulse()){Event(TEXT("pulse"),P); Area(nullptr);}
                    if(P.StepsLeft>0) continue;
                }else{
                    const FVector From=P.At;
                    const bool WasReturning=P.Returning;
                    FVector Guide=FVector::ZeroVector;
                    if(P.Kind==CircuitPlay::Wisp){
                        if(Source->GetController()) Guide=Source->GetControlRotation().Vector();
                        else{
                            // Unpossessed DM guides have no control rotation. Only
                            // guide toward a position the bot can currently see.
                            const int32 Bot=Guides.IndexOfByKey(Source);
                            if(Stats.IsValidIndex(Bot) && Stats[Bot].Sees)
                                Guide=(Stats[Bot].LastSeen-P.At).GetSafeNormal();
                        }
                    }
                    const FVector To=P.Advance(Source->GetActorLocation(),Guide,Match->Rules.EffectiveGravity());
                    if(!WasReturning && P.Returning) Event(TEXT("return"),P);
                    FHitResult Contact;
                    if(TraceArenaPulse(From,To,Source,Contact)) BreakWindow();
                    P.At=Contact.bBlockingHit?FVector(Contact.ImpactPoint)+FVector(Contact.ImpactNormal)*2.:To;
                    if(!Contact.bBlockingHit && P.StepsLeft>0) continue;
                    auto* Other=Contact.GetActor();
                    if(Contact.bBlockingHit){
                        const FVector Dir=P.Velocity.GetSafeNormal();
                        if(P.Contact(Contact.ImpactNormal,Cast<AArenaRunner>(Other) || Cast<AImpactRig>(Other))){
                            Event(P.Returning?TEXT("return"):TEXT("rebound"),P);
                            continue;
                        }
                        if(auto* Player=Cast<AArenaRunner>(Source); Player && P.Kind==CircuitPlay::Vault)
                            BoostFromContact(Player,Contact);
                        ResolveCore(Source,P.Alternate,From,Dir,Contact,P.Value(),false,P.Kind,R.Radius>0);
                    }
                    if(Active(Orb)){
                        if(P.Kind==CircuitPlay::Crown){ P.OpenField(); continue; }
                        Area(Other);
                        const int32 Total=P.Children();
                        if(Total>0 && Sim.Moving.Num()+Sim.Circuit.Num()-1+DeferredShards.Num()+Total<=MaxOrbs){
                            Event(TEXT("split"),P);
                            for(int32 Lane=0;Lane<Total;++Lane){
                                auto& Child=DeferredShards.AddDefaulted_GetRef();
                                Child.Path=P.Child(Lane);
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
    struct FDesc { uint32 Id; FVector At,Vel; float Gravity; uint8 Kind; bool Field; };
    TArray<FDesc,TInlineAllocator<16>> Active;
    const float GravityScale=Match->Rules.EffectiveGravity()/2.05f;
    for(const auto& O:Orbs){
        if(!O.Visual.IsValid()) continue;
        Active.Add({O.NetId,O.Visual->GetComponentLocation(),O.Velocity,0.f,0,false});
    }
    if(CoreSim){
        for(const auto& Orb:CoreSim->Moving){
            const float Grav=(!Orb.Field && Orb.Kind==ArenaCorePlay::Comet)?-760.f*GravityScale:0.f;
            Active.Add({Orb.NetId,Orb.At,Orb.Field?FVector::ZeroVector:Orb.Velocity,Grav,Orb.Kind,Orb.Field});
        }
        for(const auto& Orb:CoreSim->Circuit){
            const float Grav=(!Orb.Path.Field && Orb.Path.Kind==CircuitPlay::Vault)?-1060.f*GravityScale:0.f;
            Active.Add({Orb.NetId,Orb.Path.At,Orb.Path.Field?FVector::ZeroVector:Orb.Path.Velocity,Grav,Orb.Path.Kind,Orb.Path.Field});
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
            List.MarkItemDirty(View);
            NetChanged=true;
        }else{
            // Keep server-local Location fresh for host proofs without dirtying network state.
            Found->Location=D.At;
            const FVector Pred=Found->PredictAt(Now);
            const bool Diverged=Found->Field!=D.Field || Found->Kind!=D.Kind ||
                FMath::Abs(Found->Gravity-D.Gravity)>1.f ||
                FVector::DistSquared(Pred,D.At)>36.0;
            if(Diverged){
                Found->Origin=D.At;
                Found->Velocity=D.Vel;
                Found->Gravity=D.Gravity;
                Found->LaunchTime=Now;
                Found->Kind=D.Kind;
                Found->Field=D.Field;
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCircuitBudgetTest,"ModArena.Gear.CircuitBudget",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaCircuitBudgetTest::RunTest(const FString& Parameters)
{
    for(const double Side:{-1.,1.}){
        CircuitPlay::FFlight Light;
        const FVector Aim=FVector::ForwardVector*Side;
        Light.Start(CircuitPlay::Wisp,false,FVector::ZeroVector,Aim);
        const FVector Next=Light.Advance(FVector::ZeroVector,FVector::ZeroVector);
        TestTrue(TEXT("Unguided Wisp holds its course"),Next.GetSafeNormal().Equals(Aim));
        Light.At=Next;
        const FVector Target(0,Side*400.,0);
        const auto Steered=Light.Advance(FVector::ZeroVector,(Target-Next).GetSafeNormal());
        TestTrue(TEXT("Wisp turns toward visible target on either side"),Steered.Y*Side>0);
    }
    FArenaCoreSim Sim;
    Sim.Circuit.SetNum(ArenaCorePlay::MaxOrbs-5);
    TestTrue(TEXT("Five free seats for a full split"),Sim.RoomFor(CircuitPlay::Bloom,true));
    auto& Parent=Sim.Circuit.AddDefaulted_GetRef();
    Parent.Path.Start(CircuitPlay::Bloom,true,FVector::ZeroVector,FVector::ForwardVector);
    TestFalse(TEXT("Unsplit parent reserves all children"),Sim.RoomFor(CircuitPlay::Loop,false));
    TestTrue(TEXT("Instant actions remain available"),Sim.RoomFor(CircuitPlay::Needle,true) && Sim.RoomFor(CircuitPlay::Nexus,false));
    Parent.Path=Parent.Path.Child(0);
    TestTrue(TEXT("Shard cannot reserve another generation"),Sim.RoomFor(CircuitPlay::Chorus,false));
    TestFalse(TEXT("Four seats cannot launch five shards"),Sim.RoomFor(CircuitPlay::Bloom,true));
    Sim.Circuit.SetNum(ArenaCorePlay::MaxOrbs-2);
    TestTrue(TEXT("All lanes must fit"),Sim.RoomFor(CircuitPlay::Duet,false) && !Sim.RoomFor(CircuitPlay::Chorus,true));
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
    TestEqual(TEXT("Nearest live orb wins"),Links.NexusOnLine(Owner,2,FVector::ZeroVector,FVector(500,0,0)),2);
    TestEqual(TEXT("Older life and occluded orbs ignored"),Links.NexusOnLine(Owner,2,FVector::ZeroVector,FVector(180,0,0)),INDEX_NONE);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCorePlayTest,"ModArena.Gear.CorePlay",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaCorePlayTest::RunTest(const FString& Parameters)
{
    using namespace ArenaCorePlay;
    TestEqual(TEXT("Arc charge"),int32(ArenaCatalog::Base[Arc].MaxCharge),80);
    TestEqual(TEXT("Arc interval"),int32(ArenaCatalog::Base[Arc].DelayMS),80);
    TestEqual(TEXT("Eclipse charge"),int32(ArenaCatalog::Base[Eclipse].MaxCharge),2);
    TestEqual(TEXT("Eclipse interval"),int32(ArenaCatalog::Base[Eclipse].DelayMS),1250);
    TestTrue(TEXT("Tide center"),Fan(FVector::ForwardVector,0).Equals(FVector::ForwardVector));
    TestTrue(TEXT("Tide symmetric"),FMath::IsNearlyZero(Fan(FVector::ForwardVector,-2).Y+Fan(FVector::ForwardVector,2).Y));
    TestTrue(TEXT("Tide vertical"),Fan(FVector::UpVector,1).IsNormalized());
    TestEqual(TEXT("Full field center"),Points(80,0,225),80);
    TestEqual(TEXT("Reduced edge"),Points(80,225,225),20);
    TestEqual(TEXT("Outside field"),Points(80,225.01,225),0);
    TestTrue(TEXT("Rocket direct hit frags unarmored target"),VortexDirectDamage(false)>=100 && VortexDirectDamage(true)>VortexDirectDamage(false));
    TestTrue(TEXT("Rocket close foot splash hits hard"),Points(VortexSplashDamage(false),90.,VortexSplashRadius)>=80);
    FMoving Ball;
    Ball.Kind=Comet;
    Ball.StepsLeft=288;
    Ball.Velocity=FVector(100,0,-100);
    TestTrue(TEXT("Comet rebound"),Ball.Bounce(FVector::UpVector) && Ball.Velocity.Equals(FVector(80,0,80)));
    TestTrue(TEXT("Comet bounded rebounds"),Ball.Bounce(FVector::UpVector) && Ball.Bounce(FVector::UpVector) && !Ball.Bounce(FVector::UpVector));
    Ball.Kind=Vortex;
    Ball.Bounces=0;
    TestFalse(TEXT("Vortex stays direct"),Ball.Bounce(FVector::UpVector));
    for(const int32 Rate:{30,60,120,240,480}){
        FArenaCoreSim Sim;
        FMoving Normal,Light,Field;
        Normal.Kind=Light.Kind=Comet;
        Normal.Velocity=Light.Velocity=FVector(1000,0,0);
        Field.OpenField();
        int32 Pulses=0,Steps=0;
        for(int32 Frame=0;Frame<Rate*2;++Frame){
            const int32 Delta=Sim.TakeSteps(1.f/Rate);
            Steps+=Delta;
            for(int32 N=0;N<Delta;++N){
                Normal.At=Normal.Advance(2.05f);
                Light.At=Light.Advance(2.05f*.55f);
                if(Field.FieldPulse()) ++Pulses;
            }
        }
        TestEqual(TEXT("Two seconds of simulation"),Steps,240);
        TestTrue(TEXT("Fixed path across rates"),FMath::IsNearlyEqual(Normal.At.X,2000.,.001));
        TestTrue(TEXT("Low gravity affects Comet"),FMath::IsNearlyEqual(Light.At.Z,Normal.At.Z*.55,.001));
        TestEqual(TEXT("Six Eclipse pulses"),Pulses,6);
        TestEqual(TEXT("Field expired"),Field.StepsLeft,0);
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
        Grenade.Velocity=FVector(1400,0,0);
        Grenade.Gravity=-760.f;
        Grenade.LaunchTime=20.f;
        Grenade.Kind=Comet;
        FMoving SimBall;
        SimBall.Kind=Comet;
        SimBall.At=FVector(0,0,400);
        SimBall.Velocity=FVector(1400,0,0);
        for(int32 N=0;N<120;++N) SimBall.At=SimBall.Advance(2.05f);
        // 1.0s parabolic arc matches 120 Hz server step within tight tolerance
        TestTrue(TEXT("Comet parabolic prediction tracks 120 Hz sim"),
            FVector::Dist(Grenade.PredictAt(21.0),SimBall.At)<4.0);

        Grenade.Field=true;
        Grenade.Origin=SimBall.At;
        TestTrue(TEXT("Field mode holds stationary anchor"),
            Grenade.PredictAt(25.0).Equals(SimBall.At,.01));
    }
    return true;
}
#endif
