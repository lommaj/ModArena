#include "ArenaMode.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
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
static_assert(Eclipse+1==ArenaCatalog::Size);

struct FMoving
{
    TWeakObjectPtr<ACharacter> Owner;
    TWeakObjectPtr<UArenaGear> RunnerGear;
    uint32 OwnerLife=0;
    TWeakObjectPtr<UStaticMeshComponent> Visual;
    FVector At=FVector::ZeroVector;
    FVector Velocity=FVector::ZeroVector;
    int32 StepsLeft=0;
    int32 Bounces=0;
    uint8 Kind=Pulse;
    bool Heavy=false;
    bool Field=false;

    FVector Advance(float Gravity)
    {
        if(Kind==Comet) Velocity.Z-=760.*Step*Gravity/2.05;
        return At+Velocity*Step;
    }
    bool Bounce(FVector Normal)
    {
        if(Kind!=Comet || Bounces>=3 || StepsLeft<=0) return false;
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
    double Carry=0;
    int32 TakeSteps(float Dt)
    {
        Carry+=FMath::Clamp(double(Dt),0.,.25);
        const int32 Steps=FMath::FloorToInt(Carry/ArenaCorePlay::Step);
        Carry-=Steps*ArenaCorePlay::Step;
        return Steps;
    }
};

bool AArenaMode::PlayCore(ACharacter* Who,uint8 Core,bool Heavy,FVector Start,FVector Aim)
{
    using namespace ArenaCorePlay;
    if(!Core || Core>Eclipse) return false;
    if(!HasAuthority() || !Match || Match->bLobbyOpen || Match->Winner>=0 || Match->Warmup>0 ||
       !IsValid(Who)) return true;
    auto* Hero=Cast<AArenaRunner>(Who);
    const int32 Bot=Hero?INDEX_NONE:Guides.IndexOfByKey(Who);
    if(Hero){
        if(!Players.Contains(Hero) || Hero->Health<=0 || !AllowContact(Hero)) return true;
    }else if(!Stats.IsValidIndex(Bot) || Stats[Bot].HP<=0) return true;
    // A fan, field or bouncing effect can resolve repeatedly. Only its
    // initial activation owns the sound and consumes a voice.
    if(Core==Comet || Core==Vortex || Core==Eclipse){
        if((Hero && !Hero->FindComponentByClass<UArenaGear>()) ||
           (CoreSim && CoreSim->Moving.Num()>=MaxOrbs)) return true;
    }
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && (!Hero || Hero->Scorecard()))
        Pool->PresentAction(Start,Hero?Hero->Scorecard()->GetPlayerId():AArenaState::BotId(Bot),Core,Heavy);
    auto CastLine=[&](const FVector& Direction,double Range,int32 Value,bool Announce=true){
        FHitResult Contact;
        if(TraceArenaPulse(Start,Start+Direction*Range,Who,Contact)) BreakWindow();
        const FVector DrawAim=Contact.bBlockingHit?Direction:Direction*(Range/4000.);
        ResolveCore(Who,Heavy,Start,DrawAim,Contact,Value,Announce);
    };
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
                ResolveCore(Who,Heavy,Center,Dir,Contact,Value,First);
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
        Orb.Kind=Core;
        Orb.Heavy=Heavy;
        Orb.At=Start;
        Orb.Velocity=Aim*(Core==Comet?1400.:Core==Vortex?1750.:1150.);
        Orb.StepsLeft=Core==Comet?288:Core==Vortex?360:144;
        if(GetNetMode()!=NM_DedicatedServer){
            const FLinearColor Tint=ArenaCatalog::Base[Core].Tint;
            auto* Shape=Panel(Start,FVector(Core==Eclipse?36.:24.),Tint,11,false);
            if(Shape){Shape->SetStaticMesh(Match->Sphere); Orb.Visual=Shape;}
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
                    ResolveCore(OwnerPlayer,Orb.Heavy,Orb.At,Dir,Contact,Value,false,Orb.Kind);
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
                ResolveCore(OwnerPlayer,Orb.Heavy,From,Orb.Velocity.GetSafeNormal(),Contact,
                    Orb.Kind==Eclipse?36:Orb.Heavy?108:88,false,Orb.Kind);
            }
            if(Orb.Kind==Eclipse){
                Orb.OpenField();
                if(auto* Shape=Orb.Visual.Get()) Shape->SetWorldScale3D(FVector(.75));
            }else{
                Spread(Orb.Kind==Comet?260:345,Orb.Heavy?95:74,Other);
                Done=true;
            }
        }
        if(Done || Match->Winner>=0){
            if(auto* Shape=Orb.Visual.Get()) Shape->DestroyComponent();
            Sim.Moving.RemoveAtSwap(I);
        }else if(auto* Shape=Orb.Visual.Get()){
            Shape->SetWorldLocation(Orb.At);
        }
    }
    if(Sim.Moving.IsEmpty()) CoreSim.Reset();
}

void AArenaMode::AppendCoreOrbs() const
{
    if(!CoreSim || !Match) return;
    for(const auto& Orb:CoreSim->Moving){
        auto& View=Match->OrbPositions.AddDefaulted_GetRef();
        View.Location=Orb.At;
        View.Kind=Orb.Kind;
        View.Field=Orb.Field;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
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
    return true;
}
#endif
