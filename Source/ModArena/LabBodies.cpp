#include "GoreLab.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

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
