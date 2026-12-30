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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfernoPlanTest,"ModArena.Maps.Inferno",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FInfernoPlanTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    ON_SCOPE_EXIT{ GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    auto* State=World->SpawnActor<ASaltRunState>();
    State->Layout=TEXT("Inferno");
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
        for(int32 J=0;J<24;++J){
            const FVector Q=P+FVector(SaltMap::SiteRadius(State->Layout),0,0).RotateAngleAxis(J*15.,FVector::UpVector);
            if(!Stands(Q)) AddError(FString::Printf(TEXT("Site %d edge blocked at %s"),I,*Q.ToString()));
        }
        for(int32 J=0;J<6;++J){
            const FVector S=SaltMap::Start(State->Layout,I,J), Eye(0,0,68);
            if(!Stands(S-FVector(0,0,92))) AddError(FString::Printf(TEXT("Spawn %d %d blocked"),I,J));
            for(int32 K=0;K<6;++K)
                if(!World->LineTraceTestByChannel(S+Eye,SaltMap::Start(State->Layout,1-I,K)+Eye,ECC_Visibility))
                    AddError(FString::Printf(TEXT("Spawn %d %d sees the other side"),I,J));
        }
    }
    for(const auto& Lane:SaltMap::InfernoRoutes()) for(int32 I=1;I<Lane.Num();++I){
        const FVector A=Lane[I-1], B=Lane[I];
        const bool Drop=FMath::Abs(A.Z-B.Z)>100 && FVector::Dist2D(A,B)<260;   // off the balcony
        if(Drop) continue;
        const int32 N=FMath::CeilToInt(FVector::Distance(A,B)/35.);
        for(int32 J=0;J<=N;++J){
            FVector P=FMath::Lerp(A,B,double(J)/N);
            FHitResult Hit;
            World->LineTraceSingleByChannel(Hit,P+FVector(0,0,140),P-FVector(0,0,120),ECC_Pawn);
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
struct FInfernoRange
{
    UWorld* World=nullptr;
    ASaltRunState* State=nullptr;
    FInfernoRange()
    {
        World=UWorld::CreateWorld(EWorldType::Game,false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        State=World->SpawnActor<ASaltRunState>();
        World->SetGameState(State);
        State->Layout=TEXT("Inferno");
        State->BuildGeometry();
    }
    ~FInfernoRange(){ GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
};
}

// A shot aimed exactly at the seam where two solids meet, from every open side, has to stop there.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfernoSeamTest,"ModArena.Maps.InfernoSeams",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FInfernoSeamTest::RunTest(const FString&)
{
    FInfernoRange Range;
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
        for(double Z=FMath::Max(Low,-70.)+6.;Z<FMath::Min(High,690.);Z+=62.) Heights.Add(Z);
        for(double Edge:{Low,High}) for(double Off:{-1.,1.}) if(Edge+Off>-71. && Edge+Off<690.) Heights.Add(Edge+Off);
        for(int32 K=0;K<4;++K) for(double Z:Heights) for(int32 D=0;D<16;++D) for(double Side:{-.4,0.,.4}){
            FVector Q=Place.TransformPosition(FVector(K&1?Local.Max.X:Local.Min.X,K&2?Local.Max.Y:Local.Min.Y,0));
            Q.Z=Z;
            const FVector Dir=FRotator(0,D*22.5+7.,0).Vector(), Shift=FVector(-Dir.Y,Dir.X,0)*Side;
            const FVector A=Q-Dir*60.+Shift, B=Q+Dir*45.+Shift;
            if(Inside(A,.5) || !Inside(B,-.2)) continue;
            ++Shots;
            FHitResult Hit;      // the far end is inside something solid, so the shot must be stopped on the way
            if(Range.World->LineTraceSingleByChannel(Hit,A,B,ECC_Visibility)) continue;
            // Within a centimetre of a block's own edge the engine can miss the face. That only
            // matters if the shot comes out again, so follow it to where the solid ends.
            ++Grazes;
            FVector Out=B;
            for(int32 N=0;N<1700 && Inside(Out,.5);++N) Out+=Dir*5.;
            if(FMath::Abs(Out.X)>4200. || FMath::Abs(Out.Y)>2850.) continue;
            if(!Range.World->LineTraceSingleByChannel(Hit,A,Out+Dir*5.,ECC_Visibility) && ++Leaks<12)
                AddError(TEXT("Shot goes in at ")+Q.ToString()+TEXT(" and comes out at ")+Out.ToString());
        }
    }
    UE_LOG(LogTemp,Display,TEXT("INFERNO seams shots=%d grazes=%d leaks=%d"),Shots,Grazes,Leaks);
    TestTrue(TEXT("Seams were tried"),Shots>5000);
    TestEqual(TEXT("Shots through seams"),Leaks,0);
    return true;
}

// Real grenades: useful throws have to land, and no throw may leave the streets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfernoThrowTest,"ModArena.Maps.InfernoThrows",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FInfernoThrowTest::RunTest(const FString&)
{
    FInfernoRange Range;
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
        {TEXT("mid through the boiler door"),{-50,430,0},{-50,900,0}},
        {TEXT("mid through the arch"),{500,330,0},{640,-250,0}},
        {TEXT("mid into the cut"),{-1000,450,0},{-1000,1100,0}},
        {TEXT("long into the library"),{1590,-420,0},{1590,-760,0}},
        {TEXT("short into A"),{1000,930,0},{2100,1130,0}},
        {TEXT("long into A"),{1880,-100,0},{2100,1000,0}},
        {TEXT("balcony into the pit"),{1950,2050,168},{2500,2400,-72}},
        {TEXT("balcony into A"),{1900,2050,168},{2200,1200,0}},
        {TEXT("flats down the stairs"),{0,1920,168},{-900,1960,0}},
        {TEXT("banana into B"),{-300,-1780,30},{1200,-1850,48}},
        {TEXT("B back down banana"),{700,-1780,48},{-600,-1800,0}},
        {TEXT("works into B"),{2900,-1950,24},{1900,-1900,48}},
        {TEXT("low mid into banana"),{-2050,200,0},{-2100,-700,0}},
        {TEXT("top mid down mid"),{500,450,0},{-700,450,0}},
        {TEXT("over the A stack"),{2600,1050,0},{2050,1450,0}}};
    for(const auto& T:Throws){
        double Best=1e9;
        for(int32 Pitch=-40;Pitch<=70;Pitch+=5) for(int32 Yaw=-8;Yaw<=8;Yaw+=4){
            const FVector P=Fly(T.From,FRotator(Pitch,(T.To-T.From).Rotation().Yaw+Yaw,0));
            Best=FMath::Min(Best,FVector::Dist(P,T.To));
        }
        UE_LOG(LogTemp,Display,TEXT("INFERNO throw %s lands within %.0f cm"),T.Name,Best);
        TestTrue(FString(T.Name)+TEXT(" can land"),Best<260.);
    }
    int32 Count=0,Roof=0,Lost=0;
    for(const auto& Lane:SaltMap::InfernoRoutes()) for(int32 I=0;I<Lane.Num();I+=2)
        for(int32 Yaw=0;Yaw<360;Yaw+=30) for(int32 Pitch:{25,50,75}){
            const FVector P=Fly(Lane[I],FRotator(Pitch,Yaw,0));
            ++Count;
            if(P.Z>690.) ++Roof;
            if(P.Z<-90. || FMath::Abs(P.X)>4200. || FMath::Abs(P.Y)>2850.){
                if(++Lost<6) AddError(TEXT("Grenade left the map from ")+Lane[I].ToString()+TEXT(" to ")+P.ToString());
            }
        }
    UE_LOG(LogTemp,Display,TEXT("INFERNO throws=%d on roofs=%d lost=%d"),Count,Roof,Lost);
    return true;
}
#endif
