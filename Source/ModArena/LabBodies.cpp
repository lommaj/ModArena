#include "GoreLab.h"
#include "Core/ArenaRunner.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Math/TranslationMatrix.h"
#include "ProceduralMeshComponent.h"
#include "SceneInterface.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif

namespace
{
constexpr int32 MaxLandingHits=36;

// View space is +Z forward. Compare the slopes of rays to the visible gloves
// and weapon, including the FOV and depth correction applied to first-person
// vertices by the renderer. Each component has its own far depth.
struct FFragmentMask
{
    struct FRegion { FBox2D Rays; double Depth; };
    TArray<FRegion,TInlineAllocator<6>> Regions;

    static FBox2D Project(const FBox& Box)
    {
        const double Near=FMath::Max(1.,Box.Min.Z),Far=FMath::Max(Near,Box.Max.Z);
        FBox2D Rays(ForceInit);
        for(const double Z:{Near,Far}){
            Rays+=FVector2D(Box.Min.X,Box.Min.Y)/Z;
            Rays+=FVector2D(Box.Max.X,Box.Max.Y)/Z;
        }
        return Rays;
    }

    void AddGear(const FBox& Box)
    {
        if(Box.Max.Z>0.) Regions.Add({Project(Box),FMath::Min(40.,Box.Max.Z+1.)});
    }

    bool Covers(const FBox& Box) const
    {
        if(Box.Max.Z<=0. || Box.Min.Z>40.) return false;
        const FBox2D Rays=Project(Box);
        for(const auto& Region:Regions)
            if(Box.Min.Z<=Region.Depth && Region.Rays.Intersect(Rays)) return true;
        return false;
    }

    static void HideBranch(const USceneComponent* Part,TSet<FPrimitiveComponentId>& Hidden)
    {
        if(const auto* Mesh=Cast<UPrimitiveComponent>(Part)) Hidden.Add(Mesh->GetPrimitiveSceneId());
        // The stump cap, transferred sleeve and embedded marks follow the limb.
        for(const USceneComponent* Child:Part->GetAttachChildren())
            if(IsValid(Child) && Child->GetOwner()==Part->GetOwner()) HideBranch(Child,Hidden);
    }

    void Filter(const AImpactRig& Rig,const FMatrix& WorldToView,TSet<FPrimitiveComponentId>& Hidden) const
    {
        for(const auto& Piece:Rig.Flying){
            const auto* Part=Piece.Part.Get();
            const auto* Shape=Piece.Rigid.Get();
            if(!Part || !Shape || !Part->IsVisible()) continue;
            // The skinned fragment still has a whole-character reference pose
            // and an origin at its feet. Use the tumbling branch capsule.
            const FVector Center=WorldToView.TransformPosition(Shape->GetComponentLocation());
            const FVector Axis=WorldToView.TransformVector(Shape->GetUpVector());
            const FVector Extent=Axis.GetAbs()*(Piece.Length*.5)+FVector(Piece.Radius);
            if(Covers(FBox(Center-Extent,Center+Extent))) HideBranch(Part,Hidden);
        }
        // Tube vertices deform away from their spawn origin. Use the updated
        // mesh bounds and only the active entries of the droplet pool.
        auto FilterMesh=[&](const UPrimitiveComponent* Mesh){
            if(IsValid(Mesh) && Mesh->IsVisible() && Covers(Mesh->Bounds.GetBox().TransformBy(WorldToView)))
                Hidden.Add(Mesh->GetPrimitiveSceneId());
        };
        for(const auto& Mesh:Rig.SoftMeshes) FilterMesh(Mesh.Get());
        for(int32 I=0;I<Rig.Drops.Num();++I) FilterMesh(Rig.DropMeshes[I].Get());
    }
};
}

// One shared hook while there are loose parts. SetupView runs on the game
// thread after physics, once per camera. No component visibility is changed.
class FArenaFragmentView final : public FSceneViewExtensionBase
{
    TArray<TWeakObjectPtr<AImpactRig>> Rigs;
public:
    explicit FArenaFragmentView(const FAutoRegister& Auto):FSceneViewExtensionBase(Auto){}

    static void Track(AImpactRig& Rig)
    {
        if(Rig.FragmentView || Rig.LabMode || Rig.GetNetMode()==NM_DedicatedServer) return;
        static TWeakPtr<FArenaFragmentView,ESPMode::ThreadSafe> Shared;
        Rig.FragmentView=Shared.Pin();
        if(!Rig.FragmentView){
            Rig.FragmentView=FSceneViewExtensions::NewExtension<FArenaFragmentView>();
            Shared=Rig.FragmentView;
        }
        Rig.FragmentView->Rigs.Add(&Rig);
    }

    virtual void SetupView(FSceneViewFamily& Family,FSceneView& View) override
    {
        if(!View.bIsGameView || View.bIsSceneCapture || View.bIsReflectionCapture || View.bIsPlanarReflection ||
           View.PlayerIndex==INDEX_NONE || View.ViewMatrices.GetFirstPersonScale()>=1.f) return;
        auto* World=Family.Scene?Family.Scene->GetWorld():nullptr;
        if(!World) return;
        const AArenaRunner* Hero=nullptr;
        for(auto It=World->GetPlayerControllerIterator();It;++It){
            const auto* PC=It->Get();
            if(!PC || !PC->IsLocalController()) continue;
            const auto* Target=Cast<AArenaRunner>(PC->GetViewTarget());
            if(Target && Target->GetUniqueID()==View.ViewActor.ActorUniqueId){ Hero=Target; break; }
        }
        if(!Hero || Hero->Health<=0 || !Hero->Eyes ||
           !View.ViewMatrices.GetViewOrigin().Equals(Hero->Eyes->GetComponentLocation(),2.)) return;

        FFragmentMask Mask;
        const auto& Matrices=View.ViewMatrices;
        // GetWorldToFirstPerson operates on camera-relative positions.
        const FMatrix GearToView=FTranslationMatrix(-Matrices.GetViewOrigin())*
            Matrices.GetWorldToFirstPerson()*Matrices.GetWorldToView().RemoveTranslation();
        for(const auto* Component:Hero->GetComponents()){
            const auto* Mesh=Cast<UPrimitiveComponent>(Component);
            if(!Mesh || Mesh->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
               !Mesh->IsVisible() || Mesh->bHiddenInGame) continue;
            if(Mesh->ComponentHasTag(TEXT("ArenaCollector")) || Mesh->ComponentHasTag(TEXT("ArenaGrip")) ||
               Mesh->ComponentHasTag(TEXT("ArenaSupportGrip")) || Mesh->ComponentHasTag(TEXT("ArenaLanceArm")) ||
               Mesh->ComponentHasTag(TEXT("ArenaMechanism")))
                Mask.AddGear(Mesh->Bounds.GetBox().TransformBy(GearToView));
        }
        if(Mask.Regions.IsEmpty()) return;
        for(int32 I=Rigs.Num()-1;I>=0;--I){
            const auto* Rig=Rigs[I].Get();
            if(!Rig){ Rigs.RemoveAtSwap(I,1,EAllowShrinking::No); continue; }
            if(Rig->GetWorld()==World && !Rig->LabMode)
                Mask.Filter(*Rig,Matrices.GetWorldToView(),View.HiddenPrimitives);
        }
    }
};

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFirstPersonFragmentsTest,"ModArena.Reaction.FirstPersonFragments",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFirstPersonFragmentsTest::RunTest(const FString&)
{
    FFragmentMask Mask;
    const FBox Near(FVector(3,-4,9),FVector(5,-2,12));
    TestFalse(TEXT("No visible gear does not filter debris"),Mask.Covers(Near));
    Mask.AddGear(FBox(FVector(4,-7,14),FVector(10,-2,20)));
    TestTrue(TEXT("Nearer fragment on a glove ray"),Mask.Covers(Near));
    TestFalse(TEXT("Behind the glove"),Mask.Covers(FBox(FVector(8,-8,24),FVector(10,-4,27))));
    TestFalse(TEXT("Beside the glove"),Mask.Covers(FBox(FVector(-9,-4,9),FVector(-5,-2,12))));
    TestFalse(TEXT("Behind the eye"),Mask.Covers(FBox(FVector(-3,-3,-9),FVector(3,3,-1))));

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Fragment world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Rig=World->SpawnActor<AImpactRig>();
    if(!TestNotNull(TEXT("Fragment rig"),Rig)) return false;
    // The fragment's reference origin is far away, but its rotating end
    // crosses the glove. As in SimulatePart, only the solver capsule is
    // hidden in game. The branch and cap have independent render IDs.
    auto* Rigid=NewObject<UCapsuleComponent>(Rig);
    Rigid->InitCapsuleSize(2.f,13.f);
    Rigid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rigid->SetHiddenInGame(true);
    Rigid->SetWorldLocation(FVector(6,-4,30));
    Rigid->RegisterComponent();
    auto* Part=Rig->Shape(FVector(6,-4,-90),FVector(4),FLinearColor::Red);
    auto* Cap=Rig->Shape(FVector(6,-4,19),FVector(3),FLinearColor::Red);
    Part->AttachToComponent(Rigid,FAttachmentTransformRules::KeepWorldTransform);
    Cap->AttachToComponent(Part,FAttachmentTransformRules::KeepWorldTransform);
    Rig->Flying.Add({Part,FVector(10,20,30),FVector::ZeroVector,2.f});
    Rig->Flying.Last().Length=22.f;
    Rig->Flying.Last().Rigid=Rigid;
    auto* Soft=NewObject<UProceduralMeshComponent>(Rig);
    Soft->SetWorldLocation(FVector(0,0,100));
    Soft->RegisterComponent();
    Soft->CreateMeshSection(0,{{3,-4,-91},{5,-2,-88},{3,-2,-89}},{0,1,2},{},{},{},{},false);
    Rig->SoftMeshes.Add(Soft);
    TestFalse(TEXT("Solver capsule is hidden in game"),Rigid->IsVisible());
    TestTrue(TEXT("Renderable branch starts visible"),Part->IsVisible());
    TestTrue(TEXT("Attached cap starts visible"),Cap->IsVisible());
    TestTrue(TEXT("Tube starts visible"),Soft->IsVisible());
    TestTrue(TEXT("Tube deformed into the glove rays"),Mask.Covers(Soft->Bounds.GetBox()));
    TSet<FPrimitiveComponentId> Hidden,Other;
    Mask.Filter(*Rig,FMatrix::Identity,Hidden);
    Mask.Filter(*Rig,FTranslationMatrix(FVector(0,0,100)),Other);
    TestEqual(TEXT("Only three render components masked"),Hidden.Num(),3);
    TestTrue(TEXT("Capsule endpoint masks branch"),Hidden.Contains(Part->GetPrimitiveSceneId()));
    TestTrue(TEXT("Cap inherits branch mask"),Hidden.Contains(Cap->GetPrimitiveSceneId()));
    TestTrue(TEXT("Deformed tube masked"),Hidden.Contains(Soft->GetPrimitiveSceneId()));
    TestFalse(TEXT("Solver capsule excluded"),Hidden.Contains(Rigid->GetPrimitiveSceneId()));
    TestEqual(TEXT("No mask in distant camera"),Other.Num(),0);
    TestTrue(TEXT("Branch still globally visible"),Part->IsVisible());
    TestTrue(TEXT("Cap still globally visible"),Cap->IsVisible());
    TestTrue(TEXT("Tube still globally visible"),Soft->IsVisible());
    TestEqual(TEXT("Flight velocity unchanged"),Rig->Flying[0].Velocity,FVector(10,20,30));
    return true;
}
#endif

FVector AImpactRig::FMotion::JointPosition() const
{
    if(auto* C=Rigid.Get()) return C->GetComponentLocation()-C->GetUpVector()*(Length*.5);
    return Part->GetComponentLocation()+Pivot;
}

void AImpactRig::FMotion::Launch(FVector Speed,FVector Spin)
{
    Velocity=Speed;
    if(auto* C=Rigid.Get()){
        C->WakeAllRigidBodies();
        C->SetPhysicsLinearVelocity(Speed);
        C->SetPhysicsAngularVelocityInRadians(Spin);
    }
}

void AImpactRig::SimulatePart(FMotion& M)
{
    FArenaFragmentView::Track(*this);
    // The captured pose has its origin at the mannequin's feet. Put the
    // physics origin at the branch midpoint so it tumbles around its own mass.
    const FVector Axis=M.Length>0?M.LongAxis:FVector::UpVector;
    auto* C=NewObject<UCapsuleComponent>(this);
    C->InitCapsuleSize(M.Radius,M.Radius+.5f*M.Length);
    C->SetWorldLocationAndRotation(M.JointPosition()+Axis*(M.Length*.5),
        FQuat::FindBetweenNormals(FVector::UpVector,Axis));
    C->SetCollisionProfileName(TEXT("PhysicsActor"));
    C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    if(!LabMode){
        C->SetCollisionResponseToAllChannels(ECR_Ignore);
        C->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
        C->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    }
    C->SetCanEverAffectNavigation(false);
    C->SetHiddenInGame(true);
    C->SetLinearDamping(.12f);
    C->SetAngularDamping(.6f);
    C->SetUseCCD(true);
    C->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    if(!LabMode && GetNetMode()!=NM_DedicatedServer && LimbBloodHits<MaxLandingHits){
        C->SetNotifyRigidBodyCollision(true);
        C->OnComponentHit.AddDynamic(this,&AImpactRig::LimbContact);
    }
    C->SetMaxDepenetrationVelocity(NAME_None,90.f);
    C->RegisterComponent();
    const bool Large=M.Part->IsA<ULabFragment>();
    C->SetMassOverrideInKg(NAME_None,Large?FMath::Clamp(M.Length*.085f,2.f,8.f):.18f);
    M.Part->AttachToComponent(C,FAttachmentTransformRules::KeepWorldTransform);
    Effects.Add(C);
    M.Rigid=C;
    C->SetSimulatePhysics(true);
    M.Launch(M.Velocity,FVector(M.Velocity.Y>=0?4.5:-4.5,1.6,-1.2));
}

void AImpactRig::LimbContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
    FVector Impulse,const FHitResult& Hit)
{
    if(LabMode || GetNetMode()==NM_DedicatedServer || !IsValid(Part) || !IsValid(Other) ||
       !IsValid(OtherActor) || OtherActor==this || Other->IsSimulatingPhysics()) return;
    if(LimbBloodHits>=MaxLandingHits){
        Part->SetNotifyRigidBodyCollision(false);
        return;
    }
    const auto Channel=Other->GetCollisionObjectType();
    if(Channel!=ECC_WorldStatic && Channel!=ECC_WorldDynamic) return;
    for(auto* Parent=OtherActor;Parent;Parent=Parent->GetAttachParentActor())
        if(Parent->IsA<APawn>() || Parent->IsA<AImpactRig>()) return;

    for(auto& Piece:Flying){
        if(Piece.Rigid.Get()!=Part) continue;
        if(Piece.bBloodMarked || !Piece.Part.IsValid()) return;
        const FVector N=Hit.ImpactNormal.GetSafeNormal();
        if(N.IsNearlyZero()) return;
        const double Speed=FMath::Max(FMath::Abs(Piece.Velocity|N),
            FMath::Abs(Impulse|N)/FMath::Max(.01f,Part->GetMass()));
        if(Speed<85.) return;
        // Resolve the solver contact back onto this exact receiver. A near
        // edge, corner or thin wall must never paint the floor behind it.
        FHitResult Surface;
        const FVector P=Hit.ImpactPoint;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaLimbLanding),false);
        if(!Other->LineTraceComponent(Surface,P+N*8.,P-N*8.,Query) || Surface.bStartPenetrating) return;
        const bool Large=Piece.Part->IsA<ULabFragment>();
        const float Width=FMath::Clamp(float(Piece.Radius*2.+Speed*.035)+(Large?15.f:0.f),
            Large?31.f:13.f,Large?56.f:30.f);
        if(LandingMarks()->SurfaceMark(Surface,Piece.Velocity,Width,false)){
            Piece.bBloodMarked=true;
            ++LimbBloodHits;
            if(!Large) ++GibBloodHits;
            Part->SetNotifyRigidBodyCollision(false);
        }
        return;
    }
}

FName AImpactRig::NearCaseArm() const
{
    return Body->GetBoneLocation("lowerarm_l").Y>Body->GetBoneLocation("lowerarm_r").Y?
        FName("lowerarm_l"):FName("lowerarm_r");
}

void AImpactRig::BuildCases()
{
    const FLinearColor Rim(.038f,.054f,.069f),Trim(.31f,.38f,.42f),Amber(.97f,.34f,.038f);
    for(int32 I=0;I<3;++I){
        const FVector Center(-12,94,14.5+I*29.1);
        auto* C=Shape(Center,{62,50,29},I==1?FLinearColor(.105f,.175f,.21f):FLinearColor(.165f,.25f,.29f));
        C->SetStaticMesh(Box);
        C->SetCollisionProfileName(TEXT("PhysicsActor"));
        C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        C->SetNotifyRigidBodyCollision(true);
        C->OnComponentHit.AddDynamic(this,&AImpactRig::CaseContact);
        C->SetMassOverrideInKg(NAME_None,4.f+2.f*(2-I));
        C->SetAngularDamping(.45f);
        // The trim follows one box collider per case, including on its underside.
        auto Detail=[&](FVector Local,FVector Size,FLinearColor Color){
            auto* Face=Shape(Center+Local,Size,Color);
            Face->SetStaticMesh(Box);
            Face->AttachToComponent(C,FAttachmentTransformRules::KeepWorldTransform);
        };
        for(double S:{-1.,1.}){
            Detail({0,0,S*12.7},{63,51,3.25},Rim);
            Detail({-31.45,S*17,0},{1.4,5,25},Rim);
            Detail({-32.3,S*17,6},{1,3.6,6},Trim);
            Detail({0,S*25.4,1},{25,1,5},Rim);
            Detail({S*31.5,0,-5},{1.2,18,2.5},Amber);
        }
        Detail({-31.5,0,4},{1.3,15,5},Rim);
        Detail({-32.3,0,4},{1,11,1.6},Trim);
        Cases.Add({C});
        C->SetSimulatePhysics(true);
    }
}

bool AImpactRig::PushCase(const FHitResult& Hit,FVector Direction)
{
    for(auto& Item:Cases){
        auto* C=Item.Mesh.Get();
        if(!C || Hit.GetComponent()!=C) continue;
        C->AddImpulseAtLocation((Direction*185+FVector(0,0,90))*C->GetMass(),Hit.ImpactPoint);
        Status=TEXT("CASE   /   PUSH");
        return true;
    }
    return false;
}

void AImpactRig::CaseContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
    FVector Impulse,const FHitResult& Hit)
{
    if(!Other || !Other->IsA<UCapsuleComponent>() || Impulse.IsNearlyZero()) return;
    for(auto& M:Flying){
        if(M.Rigid.Get()!=Other) continue;
        if(M.TouchedCase) return;
        M.TouchedCase=true;
        ++CaseContacts;
        if(M.Part.IsValid() && M.Part->IsA<ULabFragment>()) ++LimbContacts;
        return;
    }
}
