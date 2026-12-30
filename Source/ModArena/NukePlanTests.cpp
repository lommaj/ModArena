#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "SaltClassicMaps.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltGrenades.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/ScopeExit.h"

// Spawns screened from each other, room to plant all round both sites, and every bot lane wide enough to walk.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNukePlanTest,"ModArena.Maps.Nuke",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FNukePlanTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    ON_SCOPE_EXIT{ GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    auto* State=World->SpawnActor<ASaltRunState>();
    State->Layout=TEXT("Nuke");
    State->BuildGeometry();
    const auto Hull=FCollisionShape::MakeCapsule(34,88);
    auto Stands=[&](const FVector& Feet){
        const FVector D(0,0,12);
        return World->SweepTestByChannel(Feet+D,Feet-D,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(2)) &&
            !World->OverlapBlockingTestByChannel(Feet+FVector(0,0,98),FQuat::Identity,ECC_Pawn,Hull);
    };
    for(int32 I=0;I<2;++I){
        const FVector P=SaltMap::Site(State->Layout,I);
        if(!Stands(P)) AddError(FString::Printf(TEXT("Middle of site %d is not clear"),I));
        int32 Shut=0;      // one stack of cover stands on the edge on purpose; the rest must be free
        for(int32 J=0;J<24;++J){
            const FVector Q=P+FVector(SaltMap::SiteRadius(State->Layout),0,0).RotateAngleAxis(J*15.,FVector::UpVector);
            if(!Stands(Q)) ++Shut;
        }
        if(Shut>4) AddError(FString::Printf(TEXT("Site %d has %d of 24 edge places blocked"),I,Shut));
        for(int32 J=0;J<6;++J){
            const FVector S=SaltMap::Start(State->Layout,I,J), Eye(0,0,68);
            if(!Stands(S-FVector(0,0,92))) AddError(FString::Printf(TEXT("Spawn %d %d blocked"),I,J));
            for(int32 K=0;K<6;++K)
                if(!World->LineTraceTestByChannel(S+Eye,SaltMap::Start(State->Layout,1-I,K)+Eye,ECC_Visibility))
                    AddError(FString::Printf(TEXT("Spawn %d %d sees the other side"),I,J));
        }
    }
    for(const auto& Lane:SaltMap::NukeRoutes()) for(int32 I=1;I<Lane.Num();++I){
        const FVector A=Lane[I-1], B=Lane[I];
        const bool Drop=FMath::Abs(A.Z-B.Z)>200 && FVector::Dist2D(A,B)<200;   // ladders and the drop off the ramp walk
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
struct FNukeRange
{
    UWorld* World=nullptr;
    ASaltRunState* State=nullptr;
    FNukeRange()
    {
        World=UWorld::CreateWorld(EWorldType::Game,false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        State=World->SpawnActor<ASaltRunState>();
        World->SetGameState(State);
        State->Layout=TEXT("Nuke");
        State->BuildGeometry();
    }
    ~FNukeRange(){ GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
};
}

// A shot aimed exactly at the seam where two solids meet, from every open side, has to stop there.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNukeSeamTest,"ModArena.Maps.NukeSeams",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FNukeSeamTest::RunTest(const FString&)
{
    FNukeRange Range;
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
        for(double Z=FMath::Max(Low,-430.)+6.;Z<FMath::Min(High,750.);Z+=62.) Heights.Add(Z);
        for(double Edge:{Low,High}) for(double Off:{-1.,1.}) if(Edge+Off>-431. && Edge+Off<750.) Heights.Add(Edge+Off);
        for(int32 K=0;K<4;++K) for(double Z:Heights) for(int32 D=0;D<16;++D) for(double Side:{-.4,0.,.4}){
            FVector Q=Place.TransformPosition(FVector(K&1?Local.Max.X:Local.Min.X,K&2?Local.Max.Y:Local.Min.Y,0));
            Q.Z=Z;
            const FVector Dir=FRotator(0,D*22.5+7.,0).Vector(), Shift=FVector(-Dir.Y,Dir.X,0)*Side;
            const FVector A=Q-Dir*60.+Shift, B=Q+Dir*45.+Shift;
            if(Inside(A,.5) || !Inside(B,-.2)) continue;
            if(A.X<-4900. || A.X>4200. || A.Y<-2800. || A.Y>2900.) continue;      // from outside the world
            ++Shots;
            FHitResult Hit;      // the far end is inside something solid, so the shot must be stopped on the way
            if(Range.World->LineTraceSingleByChannel(Hit,A,B,ECC_Visibility)) continue;
            // Within a centimetre of a block's own edge the engine can miss the face. That only
            // matters if the shot comes out again, so follow it to where the solid ends.
            ++Grazes;
            FVector Out=B;
            for(int32 N=0;N<1700 && Inside(Out,.5);++N) Out+=Dir*5.;
            if(Out.X<-4950. || Out.X>4250. || Out.Y<-2850. || Out.Y>2950.) continue;
            if(!Range.World->LineTraceSingleByChannel(Hit,A,Out+Dir*5.,ECC_Visibility) && ++Leaks<12)
                AddError(TEXT("Shot goes in at ")+Q.ToString()+TEXT(" and comes out at ")+Out.ToString());
        }
    }
    UE_LOG(LogTemp,Display,TEXT("NUKE seams shots=%d grazes=%d leaks=%d"),Shots,Grazes,Leaks);
    TestTrue(TEXT("Seams were tried"),Shots>5000);
    TestEqual(TEXT("Shots through seams"),Leaks,0);
    return true;
}

// Real grenades: useful throws have to land, and no throw may leave the streets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNukeThrowTest,"ModArena.Maps.NukeThrows",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FNukeThrowTest::RunTest(const FString&)
{
    FNukeRange Range;
    auto Fly=[&](const FVector& Feet,const FRotator& Aim){
        auto* G=ASaltGrenade::Preview(Range.World,Feet+FVector(0,0,160),Aim.Vector(),uint8(1) /* smoke */);
        if(!G) return FVector(0,0,-9999);
        for(int32 I=0;I<150;++I) G->AdvanceFlight(1.f/30);
        const FVector P=G->GetActorLocation();
        G->Destroy();
        return P;
    };
    struct FThrow { const TCHAR* Name; FVector From,To; };
    static const FThrow Throws[]={      // game coordinates
        {TEXT("lobby through the hut door"),{-1200,-40,0},{-200,-40,0}},
        {TEXT("squeaky into A"),{-700,360,0},{150,400,0}},
        {TEXT("main into A"),{1000,1200,0},{1000,200,0}},
        {TEXT("heaven onto A"),{1300,0,300},{400,-250,0}},
        {TEXT("down the vent into B"),{640,340,0},{770,340,-432}},
        {TEXT("ramp top to its foot"),{-340,-1700,0},{1000,-1700,-432}},
        {TEXT("ramp foot into B"),{1050,-1500,-432},{1050,-700,-432}},
        {TEXT("control into the ramp room"),{1600,-1880,-432},{1100,-1870,-432}},
        {TEXT("tunnels into B"),{220,1100,-432},{220,200,-432}},
        {TEXT("yard down secret"),{1620,2560,0},{1620,1700,-330}},
        {TEXT("garage into the yard"),{2900,1400,0},{1500,1400,0}},
        {TEXT("roof into the yard"),{-900,900,360},{-600,1400,0}},
        {TEXT("defenders into hell"),{2000,150,0},{1300,150,0}},
        {TEXT("yard to the main doors"),{800,1800,0},{1000,1150,0}}};
    for(const auto& T:Throws){
        double Best=1e9;
        for(int32 Pitch=-40;Pitch<=70;Pitch+=5) for(int32 Yaw=-8;Yaw<=8;Yaw+=4){
            const FVector P=Fly(T.From,FRotator(Pitch,(T.To-T.From).Rotation().Yaw+Yaw,0));
            Best=FMath::Min(Best,FVector::Dist(P,T.To));
        }
        UE_LOG(LogTemp,Display,TEXT("NUKE throw %s lands within %.0f cm"),T.Name,Best);
        TestTrue(FString(T.Name)+TEXT(" can land"),Best<260.);
    }
    int32 Count=0,Roof=0,Lost=0;
    for(const auto& Lane:SaltMap::NukeRoutes()) for(int32 I=0;I<Lane.Num();I+=2)
        for(int32 Yaw=0;Yaw<360;Yaw+=30) for(int32 Pitch:{25,50,75}){
            const FVector P=Fly(Lane[I],FRotator(Pitch,Yaw,0));
            ++Count;
            if(P.Z>750.) ++Roof;
            if(P.Z<-440. || P.X<-4950. || P.X>4250. || P.Y<-2850. || P.Y>2950.){
                if(++Lost<6) AddError(TEXT("Grenade left the map from ")+Lane[I].ToString()+TEXT(" to ")+P.ToString());
            }
        }
    UE_LOG(LogTemp,Display,TEXT("NUKE throws=%d on roofs=%d lost=%d"),Count,Roof,Lost);
    return true;
}

// Eyes on every lane look every way: whatever is seen must be reached without passing through anything solid, and nothing may be seen below the map.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNukeSightTest,"ModArena.Maps.NukeSight",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FNukeSightTest::RunTest(const FString&)
{
    FNukeRange Range;
    TInlineComponentArray<UStaticMeshComponent*> Parts(Range.State);
    struct FPart { FTransform Place; FBox Local; };
    TArray<FPart> Solids;
    for(const auto* C:Parts) if(C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision && C->GetStaticMesh())
        Solids.Add({C->GetComponentTransform(),C->GetStaticMesh()->GetBoundingBox()});
    FRandomStream Dice(384);
    int32 Rays=0,Through=0,Below=0;
    for(const auto& Lane:SaltMap::NukeRoutes()) for(const FVector& Foot:Lane) for(double High:{8.,156.}) for(int32 I=0;I<90;++I){
        const FVector A=Foot+FVector(0,0,High+(FMath::Abs(Foot.Z)>1. && Foot.Z>-431.?14.:0.)), Dir=Dice.GetUnitVector();
        FHitResult Hit;
        const bool Struck=Range.World->LineTraceSingleByChannel(Hit,A,A+Dir*9000.,ECC_Visibility);
        ++Rays;
        if(!Struck){
            if(Dir.Z<0 && ++Below<6) AddError(TEXT("Sees out below from ")+A.ToString()+TEXT(" toward ")+Dir.ToString());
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
    for(double X=-4680.;X<3990.;X+=37.) for(double Y=-2550.;Y<2600.;Y+=37.) for(double Z:{740.,-60.,-210.}){
        FHitResult Hit;
        const FVector P(X,Y,Z);
        ++Drops;
        if(!Range.World->LineTraceSingleByChannel(Hit,P,P-FVector(0,0,1400),ECC_Pawn) && ++Fell<6) AddError(TEXT("No floor below ")+P.ToString());
    }
    UE_LOG(LogTemp,Display,TEXT("NUKE sight rays=%d through=%d below=%d drops=%d fell=%d"),Rays,Through,Below,Drops,Fell);
    TestEqual(TEXT("Through solids"),Through,0);
    TestEqual(TEXT("Below the map"),Below,0);
    TestEqual(TEXT("Missing floor"),Fell,0);
    return true;
}

// The same spot on the map is A upstairs and B downstairs, never both.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNukeLevelsTest,"ModArena.Maps.NukeLevels",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FNukeLevelsTest::RunTest(const FString&)
{
    const FVector A=SaltMap::Site(TEXT("Nuke"),0), B=SaltMap::Site(TEXT("Nuke"),1);
    TestTrue(TEXT("B lies straight under A"),FVector::Dist2D(A,B)<1.);
    TestTrue(TEXT("Levels cannot be confused"),A.Z-B.Z>360.);
    TestTrue(TEXT("A is upper, B is lower"),A.Z>SaltMap::LevelSplit && B.Z<SaltMap::LevelSplit);
    for(const auto& L:SaltMap::NukeLadders()){
        const FVector P=L.Foot+L.Out*40.;
        TestNotNull(TEXT("Hold at the foot"),SaltMap::LadderAt(TEXT("Nuke"),P,L.Foot.Z+2.));
        TestNotNull(TEXT("Hold at the top"),SaltMap::LadderAt(TEXT("Nuke"),P,L.Top));
        TestNull(TEXT("Not from behind"),SaltMap::LadderAt(TEXT("Nuke"),L.Foot-L.Out*40.,L.Top));
        TestNull(TEXT("Only on Nuke"),SaltMap::LadderAt(TEXT("Inferno"),P,L.Foot.Z+2.));
    }
    return true;
}
#endif
