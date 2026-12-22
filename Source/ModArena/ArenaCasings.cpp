#include "ArenaCasings.h"
#include "ArenaCatalog.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaRunner.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ArenaBrass
{
using ArenaCatalog::EForm;
enum EShape : uint8 { Short, Rifle, Long, Shell, Invalid };
enum ESurface : uint8 { Brass, Primer, Inside, Plastic };

struct FDimensions { double Length,Radius,Neck; };
constexpr FDimensions Sizes[]={{1.95,.49,.49},{4.25,.57,.39},{6.1,.73,.47},{6.75,1.02,1.02}};
struct FPort { EShape Shape; FVector Local; double Delay=0.; };

static FPort Port(EForm Form)
{
    // Receiver coordinates in the same weapon frame as the magazine and sights.
    switch(Form){
    case EForm::Spark: return {Short,{5.,1.5,2.72}};
    case EForm::Veil: return {Short,{5.8,1.55,1.4}};
    case EForm::Skip: return {Short,{13.7,1.85,1.92}};
    case EForm::Wave: return {Rifle,{19.6,2.25,3.8}};
    case EForm::Chime: return {Rifle,{13.6,2.,2.}};
    case EForm::Reach: return {Rifle,{16.,2.17,1.1}};
    case EForm::SaltPrism: return {Long,{12.8,2.38,.6},.325};
    case EForm::Fold: return {Shell,{13.4,2.3,.7},.18};
    default: return {Invalid,FVector::ZeroVector};
    }
}

struct FSection
{
    TArray<FVector> Vertices,Normals;
    TArray<int32> Indices;

    // Revolve a beveled cross-section. Shared normals around each ring preserve
    // continuous highlights as the case rolls, with hard edges at the lip.
    void Turn(double X0,double R0,double X1,double R1)
    {
        constexpr int32 Sides=16;
        const int32 Start=Vertices.Num();
        for(int32 I=0;I<Sides;++I){
            const double A=UE_TWO_PI*I/Sides;
            const FVector D(0,FMath::Cos(A),FMath::Sin(A));
            const FVector N=(D*(X1-X0)+FVector::ForwardVector*(R0-R1)).GetSafeNormal();
            Vertices.Add(FVector(X0,0,0)+D*R0);
            Vertices.Add(FVector(X1,0,0)+D*R1);
            Normals.Add(N); Normals.Add(N);
            const int32 L=Start+2*I, R=Start+2*((I+1)%Sides);
            Indices.Append({L,R+1,R,L,L+1,R+1});
        }
    }
};

static void Build(UProceduralMeshComponent& Mesh,uint8 Shape)
{
    Mesh.ClearAllMeshSections();
    FSection Sections[4];
    auto& Gold=Sections[Brass];
    auto& Bore=Sections[Inside];
    const auto& Size=Sizes[Shape];
    const double R=Size.Radius, H=Size.Length*.5, M=Size.Neck;
    const double Rim=R*(Shape==Shell?1.11:1.035);
    // Struck primer, extractor groove, rolled rim, and hollow blackened mouth.
    Sections[Primer].Turn(-H,0,-H,R*.38);
    Bore.Turn(-H,R*.38,-H,R*.45);
    Gold.Turn(-H,R*.45,-H,Rim*.94);
    Gold.Turn(-H,Rim*.94,-H+.045,Rim);
    Gold.Turn(-H+.045,Rim,-H+.13,Rim);
    Gold.Turn(-H+.13,Rim,-H+.16,R*.82);
    Bore.Turn(-H+.16,R*.82,-H+.23,R*.82);
    Gold.Turn(-H+.23,R*.82,-H+.31,R);
    auto& Lip=Shape==Shell?Sections[Plastic]:Gold;
    if(Shape==Shell){
        Gold.Turn(-H+.31,R,-H+1.58,R);
        Gold.Turn(-H+1.58,R,-H+1.63,R*.95);
        Lip.Turn(-H+1.63,R*.95,H-.25,R*.95);
        Lip.Turn(H-.25,R*.95,H,R);
    }else if(Shape==Short){
        Gold.Turn(-H+.31,R,H,M);
    }else{
        Gold.Turn(-H+.31,R,H-1.05,R*.94);
        Gold.Turn(H-1.05,R*.94,H-.59,M);
        Gold.Turn(H-.59,M,H,M);
    }
    Lip.Turn(H,M,H,M-.055);
    Bore.Turn(H,M-.055,H-.58,M-.055);
    Bore.Turn(H-.58,M-.055,H-.58,0);
    for(int32 I=0;I<4;++I){
        auto& S=Sections[I];
        if(!S.Vertices.IsEmpty()) Mesh.CreateMeshSection(I,S.Vertices,S.Indices,S.Normals,{},{},{},false);
    }
}

static void Bounce(FVector& V,FVector& Spin,const FVector& Normal)
{
    const double Speed=FVector::DotProduct(V,Normal);
    if(Speed>=0.) return;
    V=(V-Normal*Speed)*.68-Normal*Speed*.32;
    Spin=Spin*.51+FVector::CrossProduct(Normal,V)*.085;
}
}

void FArenaCasings::Clear()
{
    Delay=0;
    for(auto& C:Cases){
        if(C.Active && C.Mesh.IsValid()) C.Mesh->SetVisibility(false);
        C.Active=false;
    }
}


void FArenaCasings::Eject(AArenaRunner* Hero,const AArenaState* State,USceneComponent* Collector,ArenaCatalog::EForm Form)
{
    using namespace ArenaBrass;
    const auto Receiver=Port(Form);
    if(Receiver.Shape==Invalid) return;
    const auto& Gun=Collector->GetComponentTransform();
    // The receiver is drawn in a separate weapon FOV. Match its screen-space
    // port but leave the spent case full size and free to touch the real floor.
    FMinimalViewInfo View;
    View.Location=Hero->Eyes->GetComponentLocation();
    View.Rotation=Hero->Eyes->GetComponentRotation();
    View.FOV=Hero->Eyes->FieldOfView;
    View.FirstPersonFOV=Hero->Eyes->FirstPersonFieldOfView;
    View.bUseFirstPersonParameters=Hero->Eyes->bEnableFirstPersonFieldOfView;
    const FVector PortAt=View.TransformWorldToFirstPerson(Gun.TransformPosition(Receiver.Local),true);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BrassPort),false,Hero);
    FHitResult Wall;
    FVector Origin=PortAt;
    if(Hero->GetWorld()->LineTraceSingleByChannel(Wall,View.Location,PortAt,ECC_Visibility,Query)){
        if(Wall.bStartPenetrating || Wall.Distance<20.f) return;
        Origin=Wall.ImpactPoint+Wall.ImpactNormal*4.;
    }

    int32 Index=Cases.IndexOfByPredicate([&](const FCase& C){return !C.Active && C.Shape==Receiver.Shape;});
    if(Index==INDEX_NONE) Index=Cases.IndexOfByPredicate([](const FCase& C){return !C.Active;});
    if(Index==INDEX_NONE){
        if(Cases.Num()<Limit) Index=Cases.AddDefaulted();
        else {Index=Cursor; Cursor=(Cursor+1)%Limit;}
    }
    auto& C=Cases[Index];
    auto* Mesh=C.Mesh.Get();
    if(!Mesh){
        Mesh=NewObject<UProceduralMeshComponent>(Hero);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetOnlyOwnerSee(true);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibleInRayTracing(false);
        Mesh->SetAffectDynamicIndirectLighting(false);
        Mesh->SetReceivesDecals(false);
        Mesh->SetVisibility(false);
        Mesh->ComponentTags.Add(TEXT("ArenaCasing"));
        C.Mesh=Mesh;
        C.Shape=Invalid;
    }
    if(C.Shape!=Receiver.Shape){
        Build(*Mesh,Receiver.Shape);
        C.Shape=Receiver.Shape;
        const FLinearColor Colors[]={{.85f,.49f,.113f},{.53f,.46f,.35f},{.041f,.021f,.008f},{.52f,.017f,.012f}};
        for(int32 I=0;I<4;++I){
            if(!Finish[I].IsValid()){
                auto* Mat=UMaterialInstanceDynamic::Create(State->Alloy,Hero);
                Mat->SetVectorParameterValue(TEXT("Tint"),Colors[I]);
                Mat->SetScalarParameterValue(TEXT("Metal"),I==Plastic?.02f:.79f);
                Mat->SetScalarParameterValue(TEXT("Rough"),I==Brass?.23f:.45f);
                Mat->SetScalarParameterValue(TEXT("Glow"),I==Brass?.12f:0.f);
                Finish[I]=Mat;
            }
            Mesh->SetMaterial(I,Finish[I].Get());
        }
    }
    C.Age=0;
    C.Bounces=0;
    C.Active=true;
    C.Position=Origin;
    C.Rotation=Gun.GetRotation();
    const auto Axes=View.Rotation.Quaternion();
    const double Speed=Receiver.Shape==Shell?.86:1.;
    C.Velocity=Hero->GetVelocity()+Axes.RotateVector(FVector(Variance.FRandRange(-46.f,-8.f),
        Variance.FRandRange(142.f,193.f),Variance.FRandRange(134.f,184.f)))*Speed;
    C.Spin=Axes.RotateVector(FVector(Variance.FRandRange(-16.f,16.f),Variance.FRandRange(16.f,31.f),
        Variance.FRandRange(-39.f,-22.f)))*Speed;
    Mesh->SetWorldLocationAndRotation(C.Position,C.Rotation);
    if(!Mesh->IsRegistered()) Mesh->RegisterComponent();
    Mesh->SetVisibility(true);
}

void FArenaCasings::Update(AArenaRunner* Hero,const AArenaState* State,USceneComponent* Collector,
                           ArenaCatalog::EForm Form,float Dt,bool Fired)
{
    using namespace ArenaBrass;
    if(!IsValid(Hero) || !IsValid(State) || !State->Alloy || !Hero->Eyes || !IsValid(Collector) ||
        !Collector->IsVisible() || Collector->bHiddenInGame || Hero->GetNetMode()==NM_DedicatedServer ||
        Hero->bStableView || Hero->bReduced || Hero->EffectsPreset==0 || Hero->bCleanView ||
        Hero->bMenu || Hero->Health<=0 || State->bLobbyOpen || State->Winner>=0){
        Clear();
        return;
    }
    auto* World=Hero->GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BrassBounce),false,Hero);
    const FVector Gravity(0,0,World->GetGravityZ());
    const double Time=FMath::Max(0.f,Dt);
    for(auto& C:Cases){
        if(!C.Active) continue;
        auto* Mesh=C.Mesh.Get();
        if(!Mesh || (C.Age+=Time)>=1.65 || Time>.25){
            if(Mesh) Mesh->SetVisibility(false);
            C.Active=false;
            continue;
        }
        if(C.Bounces>=3) continue;
        const auto& Size=Sizes[C.Shape];
        const double Radius=Size.Radius*(C.Shape==Shell?1.11:1.035);
        // A swept sphere at the case center avoids tunneling even on a hitch.
        // Stop tracing after the third contact and let the case rest on its side.
        double Remaining=Time;
        while(Remaining>0. && C.Bounces<3){
            const double Step=FMath::Min(Remaining,1./45.);
            const FVector End=C.Position+(C.Velocity+Gravity*(Step*.5))*Step;
            FHitResult Hit;
            const bool Blocked=World->SweepSingleByChannel(Hit,C.Position,End,FQuat::Identity,ECC_Visibility,
                FCollisionShape::MakeSphere(float(Radius)),Query);
            const double Used=Blocked?Step*Hit.Time:Step;
            const double Rate=C.Spin.Size();
            if(Rate>.001) C.Rotation=(FQuat(C.Spin/Rate,Rate*Used)*C.Rotation).GetNormalized();
            C.Velocity+=Gravity*Used;
            C.Position=Blocked?FVector(Hit.Location)+Hit.Normal*.07:End;
            Remaining-=Used;
            if(!Blocked) continue;
            if(Hit.bStartPenetrating){
                C.Active=false;
                Mesh->SetVisibility(false);
                break;
            }
            Bounce(C.Velocity,C.Spin,Hit.Normal);
            if(Hit.Normal.Z>.6 && (++C.Bounces>=3 || C.Velocity.SizeSquared()<400.)){
                C.Bounces=3;
                C.Rotation=FRotationMatrix::MakeFromZX(Hit.Normal,C.Rotation.GetAxisX()).ToQuat();
            }
            // Avoid repeated zero-time sweeps against a corner.
            if(Used<.0001) break;
        }
        if(C.Active) Mesh->SetWorldLocationAndRotation(C.Position,C.Rotation);
    }

    if(Pending!=Form) Delay=0;
    if(Delay>0 && (Delay-=Time)<=0) Eject(Hero,State,Collector,Form);
    if(Fired){
        Pending=Form;
        Delay=Port(Form).Delay;
        if(Delay<=0) Eject(Hero,State,Collector,Form);
    }
}


#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCasingsTest,"ModArena.Salt.Casings",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaCasingsTest::RunTest(const FString&)
{
    using ArenaCatalog::EForm;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Case world"),World)) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* Hero=World->SpawnActor<AArenaRunner>(FVector(0,0,92),FRotator::ZeroRotator);
    if(!TestTrue(TEXT("Range setup"),Hero && State && State->Alloy && Hero->Eyes)) return false;
    State->Panel(FVector(0,0,-10),FVector(1600,1600,20),FLinearColor::White,0,true);
    Hero->bReduced=Hero->bStableView=Hero->bMenu=Hero->bCleanView=false;
    Hero->EffectsPreset=2;
    Hero->Eyes->SetWorldLocationAndRotation(FVector(0,0,160),FRotator::ZeroRotator);
    auto* Receiver=NewObject<USceneComponent>(Hero);
    Receiver->SetWorldLocation(FVector(52,16,148));
    Receiver->RegisterComponent();
    FArenaCasings FX;
    auto Tick=[&](EForm Form,float Dt,bool Fired=false){FX.Update(Hero,State,Receiver,Form,Dt,Fired);};
    Tick(EForm::Knot,0,true);
    Tick(EForm::SaltPrism,0,true);
    Tick(EForm::SaltPrism,.2f);
    TestTrue(TEXT("Melee and closed bolt eject nothing"),FX.Cases.IsEmpty());
    Tick(EForm::SaltPrism,.13f);
    if(!TestEqual(TEXT("One case at bolt stroke"),FX.Cases.Num(),1)) return false;
    auto& C=FX.Cases[0];
    if(!TestTrue(TEXT("Detailed brass"),C.Mesh.IsValid() && C.Mesh->GetNumSections()>=3)) return false;
    TestTrue(TEXT("Local inert geometry"),C.Mesh->bOnlyOwnerSee && !C.Mesh->IsCollisionEnabled() &&
        C.Mesh->ComponentHasTag(TEXT("ArenaCasing")));
    const auto Start=C.Position;
    Tick(EForm::SaltPrism,.08f);
    TestTrue(TEXT("Tumble right and upward"),C.Position.Y>Start.Y+8 && C.Position.Z>Start.Z &&
        C.Rotation.IsNormalized() && !C.Rotation.Equals(FQuat::Identity,.001));
    bool Rebounded=false;
    for(int32 I=0;I<75;++I){
        Tick(EForm::SaltPrism,1.f/60);
        Rebounded|=C.Bounces>0 && C.Velocity.Z>0;
    }
    TestTrue(TEXT("Gravity and rebound off stage floor"),Rebounded && C.Position.Z>=0);
    for(int32 I=0;I<30;++I) Tick(EForm::SaltPrism,1.f/60);
    TestFalse(TEXT("Lifetime expires"),C.Mesh->IsVisible());
    Tick(EForm::Fold,0,true);
    Tick(EForm::Fold,.19f);
    TestTrue(TEXT("Pump ejects a hull"),C.Mesh->IsVisible() && C.Mesh->GetNumSections()==4);
    for(int32 I=0;I<60;++I) Tick(EForm::Skip,.001f,true);
    TestEqual(TEXT("Bounded case pool"),FX.Cases.Num(),FArenaCasings::Limit);
    Hero->bReduced=true;
    Tick(EForm::Skip,.01f,true);
    for(const auto& Slot:FX.Cases) TestFalse(TEXT("Reduced hides all cases"),Slot.Mesh->IsVisible());
    Hero->bReduced=false;
    Tick(EForm::SaltPrism,0,true);
    FX.Clear();
    Tick(EForm::SaltPrism,.2f);
    Tick(EForm::SaltPrism,.2f);
    for(const auto& Slot:FX.Cases) TestFalse(TEXT("Clear cancels delayed ejection"),Slot.Active);
    return true;
}
#endif
