#include "ArenaVFX.h"
#include "ArenaGear.h"
#include "Core/ArenaGameState.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

// Recycle expired effects first, then the oldest active one under heavy fire.
template<class T, class F>
static T& ReserveBurstSlot(TArray<T>& Pool, F Remaining)
{
    int32 Best = 0;
    for (int32 I = 0; I < Pool.Num(); ++I)
    {
        if (Remaining(Pool[I]) <= 0) return Pool[I];
        if (Remaining(Pool[I]) < Remaining(Pool[Best])) Best = I;
    }
    return Pool.Num() < FArenaNiagaraPool::BurstLimit ? Pool.AddDefaulted_GetRef() : Pool[Best];
}

namespace
{
// A camera-facing quad is tangent to a sphere about the eye. Keep its
// closest point behind the projected gun and hands during point-blank hits.
// The extra margin covers camera displacement between pool and camera ticks.
bool PlaceBlastCard(const FVector& Eye,const FVector& Impact,FVector& Center,float& Scale)
{
    // A direct hit on a nearby wall must still leave the fire in front of it.
    const double Clearance=FMath::Min(60.,FVector::Distance(Eye,Impact)-2.);
    const FVector Ray=Center-Eye;
    const double Range=Ray.Size();
    if(Range<UE_KINDA_SMALL_NUMBER) return false;
    if(Range>=Clearance) return true;
    const double Push=Clearance/Range;
    Center=Eye+Ray*Push;
    // Preserve apparent size, bounding the geometry as a lobe crosses the eye.
    Scale*=float(FMath::Min(Push,3.));
    return true;
}
}

void FArenaNiagaraPool::FAmmoBurst::Draw()
{
    if (!Faces[0].IsValid()) return;
    const auto* PC = Faces[0]->GetWorld()->GetFirstPlayerController();
    const auto* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
    const bool Rocket = Kind == ArenaTimbre::EBlast::Vortex;
    const bool Ion = Kind == ArenaTimbre::EBlast::Eclipse;
    FVector U, V;
    Normal.FindBestAxisVectors(U,V);
    for (int32 I=0; I<Layers; ++I)
    {
        auto* Face = Faces[I].Get();
        auto* Mat = Materials[I].Get();
        if (!Face || !Mat) continue;
        // Stagger the outer lobes. Each rolls and rises independently.
        const float Start = I * .055f;
        const float T = (Age / Duration - Start) / (1.f - Start);
        Face->SetVisibility(T >= 0 && T < 1);
        if (T < 0 || T >= 1) continue;
        const float Spread = 1.f - FMath::Square(1.f-T);
        const double Angle = Seed + I * 2.4;
        const FVector Side = U*FMath::Cos(Angle) + V*FMath::Sin(Angle);
        const float Size = Ion ? 1.24f : Rocket ? (I ? 1.71f : 2.88f) : (I ? .93f : 1.72f);
        float Scale = Size * (bReduced ? .64f : 1.f) * (Ion ? 1.f : .44f + .56f*Spread);
        FVector Pos = Center + Normal*(Ion ? 12. : 20. + 32.*Spread)
            + Side*(I ? (Rocket ? 68. : 36.)*(.33+.67*Spread) : 0.)
            + FVector::UpVector * (Ion ? 0. : T*(Rocket ? 88. : 38.));
        if(Camera && Ion){
            // Bound the near-field flare without pushing the impact through cover.
            const float Distance=float(FVector::Distance(Camera->GetCameraLocation(),Pos));
            Scale*=FMath::Clamp(Distance/240.f,.085f,1.f);
        }
        if(Camera && (Rocket || Ion) && !PlaceBlastCard(Camera->GetCameraLocation(),Center,Pos,Scale)){
            Face->SetVisibility(false);
            continue;
        }
        const FVector Facing = Camera ? (Camera->GetCameraLocation()-Pos).GetSafeNormal() : Normal;
        const FQuat Spin(FVector::UnitZ(),Angle+(I%2 ? -.6 : .6)*T);
        Face->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Facing).ToQuat()*Spin,Pos,FVector(Scale)));
        Mat->SetScalarParameterValue(TEXT("Age"),T);
    }
}

void FArenaNiagaraPool::StampScorch(AArenaState* State, FVector At, FVector Normal, float Radius)
{
    if(!IsValid(State) || State->GetNetMode()==NM_DedicatedServer || Normal.IsNearlyZero()) return;
    // Fuse events can be in open air. Project only onto nearby arena geometry.
    FHitResult Hit;
    if (!State->GetWorld()->LineTraceSingleByChannel(Hit,At+Normal*8.,At-Normal*32.,ECC_Visibility)
        || !Hit.GetComponent() || (Hit.GetActor()!=State && Hit.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic)) return;
    auto& Slot = ReserveBurstSlot(Scorches, [](const FScorch& S){return S.Remaining;});
    if (!Slot.Decal.IsValid())
    {
        auto* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Effects/VFX/M_CometScorch.M_CometScorch"));
        if (!Base) return;
        auto* Decal = NewObject<UDecalComponent>(State);
        Slot.Mat = UMaterialInstanceDynamic::Create(Base,Decal);
        Decal->SetDecalMaterial(Slot.Mat.Get());
        Decal->RegisterComponent();
        Slot.Decal = Decal;
    }
    Slot.Decal->DecalSize = FVector(5.,Radius,Radius);
    Slot.Mat->SetScalarParameterValue(TEXT("Age"),0);
    Slot.Mat->SetScalarParameterValue(TEXT("Seed"),FMath::FRandRange(0.f,32.f));
    Slot.Decal->SetWorldLocationAndRotation(Hit.ImpactPoint,(-Hit.ImpactNormal).Rotation());
    Slot.Decal->SetVisibility(true);
    Slot.Remaining = 4.f;
}

void FArenaNiagaraPool::SpawnAmmoBurst(AArenaState* State, FVector At, FVector Normal, ArenaTimbre::EBlast Kind, bool Reduced)
{
    using ArenaTimbre::EBlast;
    if (!IsValid(State) || State->GetNetMode()==NM_DedicatedServer || Kind==EBlast::Standard || Kind>=EBlast::Count) return;
    const bool Rocket = Kind==EBlast::Vortex;
    const bool Ion = Kind==EBlast::Eclipse;
    const float Power = Ion ? .62f : Rocket ? 1.45f : 1.f;
    if (auto* Gear = State->FindComponentByClass<UArenaGearPool>()) Gear->PlayExplosion(At,Power,Kind);

    auto& Slot = ReserveBurstSlot(Bursts, [](const FAmmoBurst& S){return S.Duration-S.Age;});
    for (auto& Face : Slot.Faces) if (Face.IsValid()) Face->SetVisibility(false);
    if (Slot.bIonMaterial!=Ion)
    {
        Swap(Slot.Faces[0],Slot.SpareCore);
        Swap(Slot.Materials[0],Slot.SpareMaterial);
        Slot.bIonMaterial = Ion;
    }
    Slot.Center = At;
    Slot.Normal = Normal;
    Slot.Kind = Kind;
    Slot.Seed = FMath::FRandRange(0.f,32.f);
    Slot.bReduced = Reduced;
    Slot.Layers = Reduced || Ion ? 1 : Rocket ? FAmmoBurst::MaxLayers : 3;
    Slot.Duration = (Ion ? .17f : Rocket ? .64f : .32f) * (Reduced ? .72f : 1.f);
    Slot.Age = 0;
    for (int32 I=0; I<Slot.Layers; ++I)
    {
        auto* Face = Slot.Faces[I].Get();
        if (!Face)
        {
            auto* Plane = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
            if (!Plane) return;
            Face = NewObject<UStaticMeshComponent>(State);
            Face->SetStaticMesh(Plane);
            Face->SetMobility(EComponentMobility::Movable);
            Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Face->SetGenerateOverlapEvents(false);
            Face->SetCanEverAffectNavigation(false);
            Face->SetCastShadow(false);
            Face->SetVisibleInRayTracing(false);
            Face->SetVisibility(false);
            Face->RegisterComponent();
            Slot.Faces[I] = Face;
        }
        auto* Mat = Slot.Materials[I].Get();
        if (!Mat)
        {
            auto* Base = LoadObject<UMaterialInterface>(nullptr,Ion ? TEXT("/Game/Effects/VFX/M_IonBloom.M_IonBloom")
                : TEXT("/Game/Effects/VFX/M_FireBloom.M_FireBloom"));
            if (!Base) return;
            Mat = UMaterialInstanceDynamic::Create(Base,Face);
            Face->SetMaterial(0,Mat);
            Slot.Materials[I] = Mat;
        }
        Mat->SetScalarParameterValue(TEXT("Seed"),Slot.Seed+I*3.72f);
        Mat->SetScalarParameterValue(TEXT("Gain"),Reduced ? .53f : 1.f);
    }
    Slot.Draw();
    if (Reduced) return;

    if (Ion)
    {
        // Pull the light back toward the contact at close range. A fixed
        // 44 cm offset can put a bright, unshadowed source inside the grip.
        const auto* PC = State->GetWorld()->GetFirstPlayerController();
        const auto* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
        const float Range = Camera ? float(FVector::Distance(Camera->GetCameraLocation(),At)) : 480.f;
        // At capsule contact only 2 cm can separate the wall from the viewmodel.
        // The near light extends (44 + 110) * Size cm back from the surface.
        const float Size = FMath::Min(FMath::Clamp(Range / 480.f,.085f,1.f),
            FMath::Max(.01f,(Range - 32.f)/160.f));
        EmitBlastLight(State,At+Normal*(44.f*Size),FLinearColor(.025f,.39f,1.f),Size,true);
        return;
    }
    EmitBlastLight(State,At+Normal*44.,FLinearColor(1.f,.24f,.038f),Power);
    StampScorch(State,At,Normal,Rocket ? 88.f : 62.f);
    SpawnBlastDust(State,At,Normal,Rocket);
}

void FArenaNiagaraPool::UpdateBursts(float Dt, bool Stop)
{
    for (auto& Slot : Bursts)
    {
        if (Slot.Age>=Slot.Duration) continue;
        Slot.Age = Stop ? Slot.Duration : Slot.Age+Dt;
        Slot.Draw();
    }
    for (auto& Slot : Scorches)
    {
        if (Slot.Remaining<=0) continue;
        Slot.Remaining = Stop ? 0.f : Slot.Remaining-Dt;
        if (Slot.Decal.IsValid() && Slot.Remaining<=0) Slot.Decal->SetVisibility(false);
        else if (Slot.Mat.IsValid() && Slot.Remaining<1) Slot.Mat->SetScalarParameterValue(TEXT("Age"),1.f-Slot.Remaining);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAmmoBurstTest,"ModArena.FX.AmmoBursts",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaAmmoBurstTest::RunTest(const FString&)
{
    using namespace ArenaTimbre;
    const FVector Eye(178.,-36.,156.);
    const FVector Ray=FVector(1.,.52,-.85).GetSafeNormal();
    for(double Range:{.01,10.,22.,48.,60.,160.}){
        const FVector Original=Eye+Ray*Range;
        FVector P=Original;
        float Scale=1.f;
        TestTrue(TEXT("Visible blast card"),PlaceBlastCard(Eye,Eye+Ray*160.,P,Scale));
        const double D=FVector::Distance(Eye,P);
        TestTrue(TEXT("Blast remains behind hands on its original ray"),
            D>=59.999 && (P-Eye).GetSafeNormal().Equals(Ray,1.e-5) && Scale<=3.f);
        if(Range>=20.) TestTrue(TEXT("Preserve angular extent"),FMath::Abs(Scale/D-1./Range)<1.e-6);
        if(Range>60.) TestTrue(TEXT("No displacement of distant impacts"),P==Original && Scale==1.f);
    }
    FVector Coincident=Eye;
    float Unit=1.f;
    TestFalse(TEXT("Skip zero facing direction"),PlaceBlastCard(Eye,Eye,Coincident,Unit));
    for(float Size:{1.f,.64f}){
        FVector Card=Eye+Ray*28.;
        TestTrue(TEXT("Keep the close rocket flash ahead of a 48 cm wall"),
            PlaceBlastCard(Eye,Eye+Ray*48.,Card,Size) && FMath::IsNearlyEqual(FVector::Distance(Eye,Card),46.,.001));
    }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    if (!TestNotNull(TEXT("Test arena"),State)) return false;
    State->Panel(FVector(0,0,-10),FVector(400,400,20),FLinearColor::Gray,0,true);
    FArenaNiagaraPool FX;
    const FVector Up = FVector::UpVector, At(0,0,4);
    FX.SpawnAmmoBurst(State,At,Up,EBlast::Comet,false);
    if (!TestEqual(TEXT("Surface scorch"),FX.Scorches.Num(),1) ||
        !TestTrue(TEXT("Surface material"),FX.Scorches[0].Decal.IsValid())) return false;
    TestEqual(TEXT("Fragmentation layers"),FX.Bursts[0].Layers,3);
    TestTrue(TEXT("Grenade scatters dust without a ring"),FX.Shockwaves.IsEmpty() && FX.Smokes.Num()==6);
    for(const auto& Puff:FX.Smokes)
        TestTrue(TEXT("Dust outlasts the flame"),Puff.Duration>FX.Bursts[0].Duration &&
            Puff.Puff.IsValid() && !Puff.Puff->IsCollisionEnabled());
    FX.Update(.5f,false);
    TestTrue(TEXT("Soot lasts beyond fire"),FX.Scorches[0].Decal->IsVisible());
    FX.SpawnAmmoBurst(State,Up*240.,Up,EBlast::Comet,false);
    TestEqual(TEXT("No airborne mark"),FX.Scorches.Num(),1);
    FX.Update(5.f,false);
    TestFalse(TEXT("Scorch cleared"),FX.Scorches[0].Decal->IsVisible());
    FX.SpawnAmmoBurst(State,At,FVector::ForwardVector,EBlast::Vortex,false);
    FX.Update(.24f,false);
    TestTrue(TEXT("Rocket fire and dust without a ring"),FX.Shockwaves.IsEmpty() && FX.Smokes.Num()>=5);
    for (auto& Face : FX.Bursts[0].Faces)
    {
        if (!TestTrue(TEXT("Rolling fire"),Face.IsValid() && Face->IsVisible())) return false;
        TestFalse(TEXT("Cosmetic only"),Face->IsCollisionEnabled());
        TestTrue(TEXT("Translucent"),Face->GetMaterial(0)->GetBlendMode()==BLEND_Translucent);
    }
    const auto FireCore = FX.Bursts[0].Faces[0];
    const auto FireMat = FX.Bursts[0].Materials[0];
    FX.Update(0,true);
    FX.SpawnAmmoBurst(State,At,Up,EBlast::Eclipse,false);
    TestTrue(TEXT("Ion material on reuse"),FX.Bursts[0].bIonMaterial && FX.Bursts[0].Layers==1);
    TestFalse(TEXT("No leftover flame"),FX.Bursts[0].Faces[1]->IsVisible());
    TestTrue(TEXT("Blue flash"),FX.Lights[0].Light->GetLightColor().B > FX.Lights[0].Light->GetLightColor().R);
    FX.Update(.2f,false);
    TestFalse(TEXT("Plasma dissipated"),FX.Bursts[0].Faces[0]->IsVisible());
    const auto PlasmaCore = FX.Bursts[0].Faces[0];
    FX.SpawnAmmoBurst(State,At,Up,EBlast::Vortex,false);
    TestTrue(TEXT("Reused original fire core"),FX.Bursts[0].Faces[0]==FireCore && FX.Bursts[0].Materials[0]==FireMat);
    TestFalse(TEXT("Cached plasma stays hidden"),PlasmaCore->IsVisible());
    FX.Update(0,true);
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Contact light camera"),PC && PC->PlayerCameraManager)) return false;
    PC->SetAsLocalPlayerController();
    const FVector View = PC->PlayerCameraManager->GetCameraLocation();
    for (double Range : {34.,48.,96.,128.,168.,600.})
    {
        const FVector Contact = View + Ray * Range;
        FX.SpawnAmmoBurst(State,Contact,-Ray,EBlast::Eclipse,false);
        const auto* Face=FX.Bursts[0].Faces[0].Get();
        if(!TestTrue(TEXT("Visible plasma face"),Face && Face->IsVisible())) return false;
        const double Depth=FVector::Distance(View,Face->GetComponentLocation());
        TestTrue(TEXT("Close ion face stays between the grip and the wall"),
            Depth>=31.999 && Depth<Range && Face->GetComponentLocation().Equals(View+Ray*Depth,.001));
        auto* Light = FX.Lights[0].Light.Get();
        if (!TestTrue(TEXT("Visible blue contact"),Light && Light->IsVisible() &&
            Light->GetLightColor().B > Light->GetLightColor().G)) return false;
        const double Height = FVector::Distance(Contact,Light->GetComponentLocation());
        const double Peak = Light->Intensity;
        // Incidence at the struck surface should be close to 240 lux
        // before the attenuation window, at either end of the range.
        TestTrue(TEXT("Keep contact illuminated"),Height > 0. && Height*2. < Light->AttenuationRadius &&
            Light->GetComponentLocation().Equals(Contact-Ray*Height,.001) &&
            FMath::IsNearlyEqual(10000.*Peak/FMath::Square(Height),240.,10.));
        if (Range < 200.)
            TestTrue(TEXT("Near discharge clears the projected grip"),
                FVector::Distance(View,Light->GetComponentLocation()) - Light->AttenuationRadius > 32.);
        else
            TestTrue(TEXT("Full distant discharge"),FMath::IsNearlyEqual(Height,44.,.01) &&
                FMath::IsNearlyEqual(Peak,46.5,.01) && Light->AttenuationRadius==665.f);
        FX.Update(.0525f,false);
        TestTrue(TEXT("Ion flash decays from its local peak"),
            FMath::IsNearlyEqual(double(Light->Intensity),Peak*.25,.001));
        FX.Update(.06f,false);
        TestFalse(TEXT("Blue contact goes dark"),Light->IsVisible());
        FX.Update(0,true);
    }
    FX.SpawnAmmoBurst(State,View+Ray*96.,-Ray,EBlast::Vortex,false);
    TestTrue(TEXT("Reused rocket light restores its full reach and power"),
        FX.Lights.Num()==1 && FX.Lights[0].Light.IsValid() && FX.Lights[0].Light->AttenuationRadius>1300.f &&
        FMath::IsNearlyEqual(FX.Lights[0].Light->Intensity,108.75f,.01f));
    FX.Update(0,true);
    FArenaNiagaraPool Reduced;
    for (int32 I=0; I<60; ++I) Reduced.SpawnAmmoBurst(State,At,Up,EBlast(1+I%3),true);
    TestEqual(TEXT("Burst cap"),Reduced.Bursts.Num(),FArenaNiagaraPool::BurstLimit);
    TestTrue(TEXT("Reduced extras off"),Reduced.Scorches.IsEmpty() && Reduced.Lights.IsEmpty() &&
        Reduced.Smokes.IsEmpty() && Reduced.Shockwaves.IsEmpty());
    Reduced.Update(0,true);
    for (auto& Slot : Reduced.Bursts)
        TestTrue(TEXT("Stopped reduced effect"),Slot.Layers==1 && !Slot.Faces[0]->IsVisible());
    for (uint8 V=0; V<2; ++V)
    {
        const int32 Short = ExplosionSamples(V,EBlast::Eclipse).Num();
        const int32 Medium = ExplosionSamples(V,EBlast::Comet).Num();
        const int32 Long = ExplosionSamples(V,EBlast::Vortex).Num();
        TestTrue(TEXT("Distinct impact tails"),Short>0 && Short<Medium && Medium<Long);
    }
    return true;
}
#endif
