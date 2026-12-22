#include "ArenaBarrelSmoke.h"
#include "ArenaMode.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace BarrelSmoke
{
constexpr float Life=.51f;

// Cap the heat of a long burst. A tap or a cold pair leaves the sights clear.
static bool Advance(float& Heat,float& Quiet,float& Interval,float Dt,bool Fired)
{
    Heat=FMath::Max(0.f,Heat-Dt*1.32f);
    Quiet=Fired?0.f:Quiet+Dt;
    Interval-=Dt;
    if(Fired) Heat=FMath::Min(1.f,Heat+.34f);
    if(Interval>0.f || Quiet>.28f || Heat<.60f) return false;
    Interval=.102f;
    return true;
}
}

void FArenaBarrelSmoke::Clear()
{
    Heat=Interval=0.f;
    Quiet=1.f;
    Source=ArenaCatalog::EForm::Count;
    for(auto& W:Wisps){
        if(auto* Plane=W.Plane.Get()) Plane->SetVisibility(false);
        W.Time=1.f;
    }
}

void FArenaBarrelSmoke::Release(AArenaRunner* Hero,const FTransform& Gun)
{
    auto& W=Wisps[Next];
    Next=(Next+1)%UE_ARRAY_COUNT(Wisps);
    if(!W.Plane.IsValid()){
        auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Vapor=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Effects/VFX/M_ProjectileVapor.M_ProjectileVapor"));
        if(!Shape || !Vapor) return;
        auto* Plane=NewObject<UStaticMeshComponent>(Hero);
        Plane->SetStaticMesh(Shape);
        Plane->SetMobility(EComponentMobility::Movable);
        Plane->SetOnlyOwnerSee(true);
        Plane->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Plane->SetGenerateOverlapEvents(false);
        Plane->SetCanEverAffectNavigation(false);
        Plane->SetCastShadow(false);
        Plane->SetVisibleInRayTracing(false);
        Plane->SetVisibility(false);
        Plane->ComponentTags.Add(TEXT("ArenaBarrelSmoke"));
        auto* Mat=UMaterialInstanceDynamic::Create(Vapor,Plane);
        Mat->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.51f,.54f,.55f));
        Mat->SetScalarParameterValue(TEXT("Glow"),.83f);
        Plane->SetMaterial(0,Mat);
        Plane->RegisterComponent();
        W.Plane=Plane;
        W.Mat=Mat;
    }
    // Start in the same projection as the bore. Once released, smoke drifts
    // independently of the barrel, including through the recovery from recoil.
    W.Start=Gun.TransformPosition(ArenaView::Muzzle(Source)+FVector(.6,0,0));
    W.Seed=FMath::Fmod(W.Seed+3.17f+Next*1.4f,31.f);
    W.Drift=Gun.TransformVector(FVector(11,4+FMath::Sin(W.Seed)*5,0));
    W.Alpha=Heat*.27f*(Source==ArenaCatalog::EForm::Veil?.45f:1.f);
    W.Time=0.f;
    W.Mat->SetScalarParameterValue(TEXT("Seed"),W.Seed);
}

void FArenaBarrelSmoke::Update(AArenaRunner* Hero,UStaticMeshComponent* Gun,ArenaCatalog::EForm Form,float Dt,bool Fired)
{
    if(Source!=Form){Clear(); Source=Form;}
    if(!Gun || !Gun->GetStaticMesh() || !Gun->IsVisible() || Form==ArenaCatalog::EForm::Knot){
        Clear();
        return;
    }
    if(BarrelSmoke::Advance(Heat,Quiet,Interval,Dt,Fired)) Release(Hero,Gun->GetComponentTransform());
    const FVector Eye=Hero->Eyes->GetComponentLocation();
    for(auto& W:Wisps){
        if(W.Time>=BarrelSmoke::Life || !W.Plane.IsValid() || !W.Mat.IsValid()) continue;
        const float T=W.Time/BarrelSmoke::Life;
        const FVector At=W.Start+W.Drift*(1.-FMath::Square(1.-T))+FVector::UpVector*(T*(8.+9.*T));
        const FVector Facing=Eye-At;
        if(Facing.SizeSquared()<FMath::Square(34.) || W.Time+Dt>=BarrelSmoke::Life){
            W.Plane->SetVisibility(false);
            W.Time=1.f;
            continue;
        }
        const FQuat Tilt(FVector::UpVector,.32*FMath::Sin(W.Seed+T*2.));
        const auto Rotation=FRotationMatrix::MakeFromZX(Facing.GetSafeNormal(),FVector::UpVector).ToQuat()*Tilt;
        const double Size=.06+.18*T;
        W.Plane->SetWorldTransform(FTransform(Rotation,At,FVector(Size*1.45,Size*.81,1.)));
        W.Mat->SetScalarParameterValue(TEXT("Age"),T);
        W.Mat->SetScalarParameterValue(TEXT("OpacityScale"),W.Alpha*FMath::SmoothStep(0.f,.12f,T)*FMath::Square(1.f-T));
        W.Plane->SetVisibility(true);
        W.Time+=Dt;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltSmokeHeatTest,"ModArena.Salt.BarrelSmoke",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltSmokeHeatTest::RunTest(const FString&)
{
    for(int32 Rate:{30,60,144}){
        float Heat=0,Quiet=1,Interval=0;
        int32 Puffs=0;
        for(int32 Frame=0;Frame<Rate*3;++Frame){
            const bool Fire=Frame<Rate && Frame%(Rate/9+1)==0;
            if(BarrelSmoke::Advance(Heat,Quiet,Interval,1.f/Rate,Fire)){
                TestTrue(TEXT("No tap or stale puff"),Frame>Rate/6 && Frame<Rate*1.3f);
                ++Puffs;
            }
        }
        TestTrue(TEXT("Sustained fire, bounded and cool"),Puffs>=4 && Puffs<=11 && Heat==0);
    }
    return true;
}
#endif
