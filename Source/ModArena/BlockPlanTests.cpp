#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "SaltClassicMaps.h"
#include "Maps/BlockPlan.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltGrenades.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/ScopeExit.h"

static FString BlockMapName()      // -BlockMap=Office on the command line picks the map
{
    FString Name;
    return FParse::Value(FCommandLine::Get(),TEXT("BlockMap="),Name) && BlockPlan::Find(Name)?Name:FString(TEXT("Office"));
}

// Spawns screened from each other, room to plant all round both sites, and every bot lane wide enough to walk.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockPlanTest,"ModArena.Maps.Block",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FBlockPlanTest::RunTest(const FString&)
{
    const BlockPlan::FPlan& Plan=*BlockPlan::Find(BlockMapName());
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    ON_SCOPE_EXIT{ GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    auto* State=World->SpawnActor<ASaltRunState>();
    State->Layout=Plan.Map;
    State->BuildGeometry();
    const auto Hull=FCollisionShape::MakeCapsule(34,88);
    auto Stands=[&](const FVector& Feet){
        const FVector D(0,0,12);
        return World->SweepTestByChannel(Feet+D,Feet-D,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(2)) &&
            !World->OverlapBlockingTestByChannel(Feet+FVector(0,0,98),FQuat::Identity,ECC_Pawn,Hull);
    };
    if(State->Layout==TEXT("Office")) for(int32 I=0;I<2;++I){
        const FVector P=SaltMap::Site(State->Layout,I);
        if(!Stands(P)) AddError(FString::Printf(TEXT("Middle of site %d is not clear"),I));
        for(int32 J=0;J<6;++J){
            const FVector S=SaltMap::Start(State->Layout,I,J), Eye(0,0,68);
            if(!Stands(S-FVector(0,0,92))) AddError(FString::Printf(TEXT("Spawn %d %d blocked"),I,J));
            for(int32 K=0;K<6;++K)
                if(!World->LineTraceTestByChannel(S+Eye,SaltMap::Start(State->Layout,1-I,K)+Eye,ECC_Visibility))
                    AddError(FString::Printf(TEXT("Spawn %d %d sees the other side"),I,J));
        }
    }
    for(const auto& Lane:Plan.Lanes) for(int32 I=1;I<Lane.Num();++I){
        const FVector A=Lane[I-1], B=Lane[I];
        const bool Drop=FMath::Abs(A.Z-B.Z)>150 && FVector::Dist2D(A,B)<200;   // ladders and the drop off the ramp walk
        if(Drop) continue;
        const int32 N=FMath::CeilToInt(FVector::Distance(A,B)/35.);
        for(int32 J=0;J<=N;++J){
            FVector P=FMath::Lerp(A,B,double(J)/N);
            FHitResult Hit;
            World->LineTraceSingleByChannel(Hit,P+FVector(0,0,140),P-FVector(0,0,120),ECC_Pawn);
            if(!Hit.bBlockingHit || FMath::Abs(Hit.ImpactPoint.Z-P.Z)>8){      // exactly on a joint: look a hair beside it
                P+=FVector(1.7,1.3,0);
                World->LineTraceSingleByChannel(Hit,P+FVector(0,0,140),P-FVector(0,0,120),ECC_Pawn);
            }
            if(!Hit.bBlockingHit || FMath::Abs(Hit.ImpactPoint.Z-P.Z)>110 || !Stands(Hit.ImpactPoint+FVector(0,0,Hit.ImpactNormal.Z<.999?8:0))){
                AddError(TEXT("Lane blocked at ")+P.ToString()+TEXT(" from ")+A.ToString()+TEXT(" to ")+B.ToString());
                break;
            }
        }
    }
    return true;
}

namespace
{
struct FBlockRange
{
    UWorld* World=nullptr;
    ASaltRunState* State=nullptr;
    FBlockRange()
    {
        World=UWorld::CreateWorld(EWorldType::Game,false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        State=World->SpawnActor<ASaltRunState>();
        World->SetGameState(State);
        State->Layout=BlockMapName();
        State->BuildGeometry();
    }
    ~FBlockRange(){ GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
};
}

// A shot aimed exactly at the seam where two solids meet, from every open side, has to stop there.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockSeamTest,"ModArena.Maps.BlockSeams",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FBlockSeamTest::RunTest(const FString&)
{
    FBlockRange Range;
    const BlockPlan::FPlan& Plan=*BlockPlan::Find(BlockMapName());
    const FBox Box=Plan.World;
    const double Ground=Box.Min.Z+100.;
    TInlineComponentArray<UStaticMeshComponent*> Parts(Range.State);
    int32 Shots=0,Grazes=0,Leaks=0;
    // Collision here is a surface only, so inside and outside come from the blocks' own sizes.
    struct FPart { FTransform Place; FBox Local; };
    TArray<FPart> Solids;
    for(const auto* C:Parts) if(C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision && C->GetStaticMesh())
        Solids.Add({C->GetComponentTransform(),C->GetStaticMesh()->GetBoundingBox()});
    auto Inside=[&](const FVector& P,double Grow){
        for(const auto& S:Solids){
            const FVector Margin=FVector(Grow)/S.Place.GetScale3D();
            if(FBox(S.Local.Min-Margin,S.Local.Max+Margin).IsInside(S.Place.InverseTransformPosition(P))) return true;
        }
        return false;
    };
    for(const auto* C:Parts){
        if(C->GetCollisionEnabled()==ECollisionEnabled::NoCollision || !C->GetStaticMesh()) continue;
        const FBox Local=C->GetStaticMesh()->GetBoundingBox();      // true corners, turned pieces included
        const FTransform Place=C->GetComponentTransform();
        const double Low=Place.TransformPosition(Local.Min).Z, High=Place.TransformPosition(Local.Max).Z;
        TArray<double> Heights;
        for(double Z=FMath::Max(Low,Ground)+6.;Z<FMath::Min(High,Box.Max.Z-10.);Z+=62.) Heights.Add(Z);
        for(double Edge:{Low,High}) for(double Off:{-1.,1.}) if(Edge+Off>Ground-.5 && Edge+Off<Box.Max.Z-10.) Heights.Add(Edge+Off);
        for(int32 K=0;K<4;++K) for(double Z:Heights) for(int32 D=0;D<16;++D) for(double Side:{-.4,0.,.4}){
            FVector Q=Place.TransformPosition(FVector(K&1?Local.Max.X:Local.Min.X,K&2?Local.Max.Y:Local.Min.Y,0));
            Q.Z=Z;
            const FVector Dir=FRotator(0,D*22.5+7.,0).Vector(), Shift=FVector(-Dir.Y,Dir.X,0)*Side;
            const FVector A=Q-Dir*60.+Shift, B=Q+Dir*45.+Shift;
            if(Inside(A,.5) || !Inside(B,-.2)) continue;
            if(!Box.ExpandBy(-50.).IsInsideXY(A)) continue;      // from outside the world
            ++Shots;
            FHitResult Hit;      // the far end is inside something solid, so the shot must be stopped on the way
            if(Range.World->LineTraceSingleByChannel(Hit,A,B,ECC_Visibility)) continue;
            // Within a centimetre of a block's own edge the engine can miss the face. That only
            // matters if the shot comes out again, so follow it to where the solid ends.
            ++Grazes;
            FVector Out=B;
            for(int32 N=0;N<1700 && Inside(Out,.5);++N) Out+=Dir*5.;
            if(!Box.IsInsideXY(Out)) continue;
            if(!Range.World->LineTraceSingleByChannel(Hit,A,Out+Dir*5.,ECC_Visibility) && ++Leaks<12)
                AddError(TEXT("Shot goes in at ")+Q.ToString()+TEXT(" and comes out at ")+Out.ToString());
        }
    }
    UE_LOG(LogTemp,Display,TEXT("BLOCK seams shots=%d grazes=%d leaks=%d"),Shots,Grazes,Leaks);
    TestTrue(TEXT("Seams were tried"),Shots>5000);
    TestEqual(TEXT("Shots through seams"),Leaks,0);
    return true;
}

// Real grenades: useful throws have to land, and no throw may leave the streets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockThrowTest,"ModArena.Maps.BlockThrows",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FBlockThrowTest::RunTest(const FString&)
{
    FBlockRange Range;
    const BlockPlan::FPlan& Plan=*BlockPlan::Find(BlockMapName());
    const FBox Box=Plan.World;
    const double Ground=Box.Min.Z+100.;
    auto Fly=[&](const FVector& Feet,const FRotator& Aim){
        auto* G=ASaltGrenade::Preview(Range.World,Feet+FVector(0,0,160),Aim.Vector(),uint8(1) /* smoke */);
        if(!G) return FVector(0,0,-9999);
        for(int32 I=0;I<150;++I) G->AdvanceFlight(1.f/30);
        const FVector P=G->GetActorLocation();
        G->Destroy();
        return P;
    };
    int32 Count=0,Roof=0,Lost=0;
    for(const auto& Lane:Plan.Lanes) for(int32 I=0;I<Lane.Num();I+=2)
        for(int32 Yaw=0;Yaw<360;Yaw+=30) for(int32 Pitch:{25,50,75}){
            const FVector P=Fly(Lane[I],FRotator(Pitch,Yaw,0));
            ++Count;
            if(P.Z>Box.Max.Z-10.) ++Roof;
            if(!Plan.Core.IsEmpty() && (P.Z<Ground-8. || !Box.IsInsideXY(P))){
                if(++Lost<6) AddError(TEXT("Grenade left the map from ")+Lane[I].ToString()+TEXT(" to ")+P.ToString());
            }
        }
    UE_LOG(LogTemp,Display,TEXT("BLOCK throws=%d on roofs=%d lost=%d"),Count,Roof,Lost);
    return true;
}

// Eyes on every lane look every way: whatever is seen must be reached without passing through anything solid, and nothing may be seen below the map.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockSightTest,"ModArena.Maps.BlockSight",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FBlockSightTest::RunTest(const FString&)
{
    FBlockRange Range;
    const BlockPlan::FPlan& Plan=*BlockPlan::Find(BlockMapName());
    const FBox Box=Plan.World;
    const double Ground=Box.Min.Z+100.;
    TInlineComponentArray<UStaticMeshComponent*> Parts(Range.State);
    struct FPart { FTransform Place; FBox Local; };
    TArray<FPart> Solids;
    for(const auto* C:Parts) if(C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision && C->GetStaticMesh())
        Solids.Add({C->GetComponentTransform(),C->GetStaticMesh()->GetBoundingBox()});
    FRandomStream Dice(384);
    int32 Rays=0,Through=0,Below=0;
    for(const auto& Lane:Plan.Lanes) for(const FVector& Foot:Lane) for(double High:{8.,156.}) for(int32 I=0;I<90;++I){
        const FVector A=Foot+FVector(0,0,High+14.), Dir=Dice.GetUnitVector();
        FHitResult Hit;
        const bool Struck=Range.World->LineTraceSingleByChannel(Hit,A,A+Dir*9000.,ECC_Visibility);
        ++Rays;
        if(!Struck){
            if(Dir.Z<0 && !Plan.Core.IsEmpty() && ++Below<6) AddError(TEXT("Sees out below from ")+A.ToString()+TEXT(" toward ")+Dir.ToString());
            continue;
        }
        const double Length=Hit.Distance-3.;
        for(double D=6.;D<Length;D+=40.){
            const FVector P=A+Dir*D;
            const auto* In=Solids.FindByPredicate([&](const FPart& S){
                const FVector Size=S.Local.GetSize()*S.Place.GetScale3D(), M=FVector(Size.GetMin()<24.?1.:11.)/S.Place.GetScale3D();      // the hidden core stops what slips in at a joint
                return FBox(S.Local.Min+M,S.Local.Max-M).IsInside(S.Place.InverseTransformPosition(P));
            });
            if(In){ if(++Through<6) AddError(TEXT("Sees through a solid at ")+P.ToString()+TEXT(" from ")+A.ToString()); break; }
        }
    }
    // Floors: a small ball dropped anywhere above the lower floor has to stop on something.
    int32 Drops=0,Fell=0;
    const bool Open=Plan.Core.IsEmpty();       // towers over open air: falling and looking down is the map
    // The outer metre is under the unseen sides.
    if(!Open) for(double X=Box.Min.X+110.;X<Box.Max.X-110.;X+=37.) for(double Y=Box.Min.Y+110.;Y<Box.Max.Y-110.;Y+=37.) for(double Z:{Box.Max.Z-20.,Ground+430.,Ground+200.}){
        FHitResult Hit;
        const FVector P(X,Y,Z);
        ++Drops;
        const FVector Q=P+FVector(1.7,1.3,0);      // a line exactly on a joint can slip through: look a hair beside it too
        if(!Range.World->LineTraceSingleByChannel(Hit,P,P-FVector(0,0,1400),ECC_Pawn) &&
           !Range.World->LineTraceSingleByChannel(Hit,Q,Q-FVector(0,0,1400),ECC_Pawn) && ++Fell<6) AddError(TEXT("No floor below ")+P.ToString());
    }
    UE_LOG(LogTemp,Display,TEXT("BLOCK sight rays=%d through=%d below=%d drops=%d fell=%d"),Rays,Through,Below,Drops,Fell);
    TestEqual(TEXT("Through solids"),Through,0);
    if(!Open) TestEqual(TEXT("Below the map"),Below,0);
    TestEqual(TEXT("Missing floor"),Fell,0);
    return true;
}

#endif
