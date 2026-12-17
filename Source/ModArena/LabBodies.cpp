#include "GoreLab.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"

namespace
{
constexpr int32 MaxLandingHits=36;
}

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
