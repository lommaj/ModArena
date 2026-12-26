#include "GoreLab.h"
#include "Core/ArenaRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "PhysicsControlComponent.h"
#include "PhysicsEngine/BodyInstance.h"

// Parent-space drives exchange force between two simulated parts. No world
// joint holds up the ragdoll. Only actual ground and wall contacts can do so.
struct FArenaFallControl
{
    TWeakObjectPtr<UPhysicsControlComponent> Driver;
    struct FLimb
    {
        FName Name, Parent, Child;
        FVector Rest, Goal;
        double Power=1.;
        bool Foot=false;
        bool Bracing=false;
        FVector Contact=FVector::ZeroVector;
    };
    TArray<FLimb,TInlineAllocator<3>> Limbs;
    FName Spine, SpineChild;
    FVector Heading=FVector::ForwardVector;
    double Release=.65;
    double SpineScale=1.;
    double Floor=-1.e5;
    double ContactTime=-1.;
};

namespace ArenaBrace
{
static FBodyInstance* Part(USkeletalMeshComponent* Mesh,FName Bone)
{
    auto* B=Mesh->GetBodyInstance(Bone);
    return B && B->IsValidBodyInstance() && B->IsInstanceSimulatingPhysics()?B:nullptr;
}

static FPhysicsControlData Drive(double Scale,bool Angular)
{
    FPhysicsControlData D;
    D.bUseSkeletalAnimation=false;
    D.LinearStrength=Angular?0.f:float(4.1*Scale);
    D.AngularStrength=Angular?float(3.25*Scale):0.f;
    D.LinearDampingRatio=.8f;
    D.AngularDampingRatio=.85f;
    D.MaxForce=FMath::Max(1.f,float(6200.*Scale));
    D.MaxTorque=FMath::Max(1.f,float(68000.*Scale));
    return D;
}

static bool Surface(AImpactRig& Rig,FVector Start,FVector End,FHitResult& Result)
{
    FCollisionObjectQueryParams Geometry;
    Geometry.AddObjectTypesToQuery(ECC_WorldStatic);
    Geometry.AddObjectTypesToQuery(ECC_WorldDynamic);
    return Rig.GetWorld()->SweepSingleByObjectType(Result,Start,End,FQuat::Identity,Geometry,
        FCollisionShape::MakeSphere(4.f),FCollisionQueryParams(SCENE_QUERY_STAT(ArenaBrace),false,&Rig))
        && !Result.bStartPenetrating && Result.GetComponent() && !Result.GetComponent()->IsSimulatingPhysics()
        && Result.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block;
}
}

void AImpactRig::ReleaseFallControl()
{
#if WITH_EDITOR
    BraceDrives=0;
#endif
    if(!FallControl) return;
    if(auto* D=FallControl->Driver.Get()) D->DestroyComponent();
    FallControl.Reset();
}

void AImpactRig::ReleaseFallControlForBranch(FName Joint)
{
    if(!FallControl || Joint.IsNone() || !Body || Body->GetBoneIndex(Joint)==INDEX_NONE) return;
    if(Joint==TEXT("pelvis") || Joint==TEXT("spine_03") || Joint==TEXT("spine_02") || Joint==TEXT("spine_01")){
        ReleaseFallControl();
        return;
    }
    auto& S=*FallControl;
    auto* Driver=S.Driver.Get();
    if(!Driver){ ReleaseFallControl(); return; }
    auto Affects=[&](FName Bone){
        return Bone==Joint || Body->BoneIsChildOf(Bone,Joint);
    };
    for(int32 I=S.Limbs.Num()-1;I>=0;--I){
        if(Affects(S.Limbs[I].Parent) || Affects(S.Limbs[I].Child)){
            Driver->DestroyControl(S.Limbs[I].Name);
            S.Limbs.RemoveAt(I);
        }
    }
#if WITH_EDITOR
    BraceDrives=S.Limbs.Num()+int32(!S.Spine.IsNone());
#endif
    if(S.Limbs.IsEmpty() && S.Spine.IsNone()) ReleaseFallControl();
}

void AImpactRig::BeginFallControl(FVector Push,FVector Carry,uint8 Region,const FArenaFatalContact* Fatal)
{
    using namespace ArenaBrace;
    ReleaseFallControl();
    auto* Mesh=Body.Get();
    auto* Hips=Part(Mesh,"pelvis");
    if(!Hips || GetNetMode()==NM_DedicatedServer || !bIntactFall) return;
    const FName ChestBone=Part(Mesh,"spine_03")?FName("spine_03"):FName("spine_02");
    auto* Chest=Part(Mesh,ChestBone);
    if(!Chest) return;
    const double Severity=Fatal?FMath::Clamp(Fatal->Severity/120.,0.,1.):.45;
    const bool Air=Fatal && Fatal->Airborne;
    const uint8 Weak=Fatal?Fatal->Weakened:0;
    const FVector Hip=Hips->GetCOMPosition();
    const double Speed=Carry.Size2D();
    const double Duration=FMath::Clamp(.68-.24*Severity-(Region==4?.22:0.)-
        (Air?.15:0.)-(Weak?.06:0.)-.10*FMath::Min(1.,Speed/850.),.18,.65);
    if(GetWorld()->GetTimeSeconds()-FallStartedAt>=Duration) return;

    auto* Driver=NewObject<UPhysicsControlComponent>(this);
    Driver->RegisterComponent();
    Driver->AddTickPrerequisiteActor(this);
    FallControl=MakeShared<FArenaFallControl>();
    auto& S=*FallControl;
    S.Driver=Driver;
    S.Release=Duration;
    // A heavy kill should fold. The torso drive resists less as severity rises.
    S.SpineScale=1.-.55*Severity;
    const FVector Across=-Mesh->GetForwardVector().GetSafeNormal2D();
    const FVector Facing=Mesh->GetRightVector().GetSafeNormal2D();
    const FVector Drift=Carry.GetSafeNormal2D()*FMath::Min(1.,Speed/350.);
    S.Heading=(Push.GetSafeNormal2D()*.74+Drift+(Chest->GetCOMPosition()-Hip).GetSafeNormal2D()*.28).GetSafeNormal2D();
    if(S.Heading.IsNearlyZero()) S.Heading=Facing;
    const FTransform Root=Hips->GetUnrealWorldTransform();
    FPhysicsControlTarget SpineTarget;
    // Lean along the fall/shot direction instead of always bowing forward.
    const FVector FallAxis=(FVector::UpVector^S.Heading).GetSafeNormal();
    const FQuat Tuck=FallAxis.IsNearlyZero()?FQuat::Identity:FQuat(FallAxis,.14);
    SpineTarget.TargetOrientation=(Root.GetRotation().Inverse()*Tuck*Chest->GetUnrealWorldTransform().GetRotation()).Rotator();
    S.SpineChild=ChestBone;
    S.Spine=Driver->CreateControl(Mesh,"pelvis",Mesh,ChestBone,Drive(.38*S.SpineScale,true),SpineTarget,"Brace");

    auto Limb=[&](FName Parent,FName Child,FVector Goal,bool Foot,double Power){
        auto* P=Part(Mesh,Parent);
        auto* B=Part(Mesh,Child);
        if(!P || !B) return;
        FPhysicsControlTarget T;
        T.TargetPosition=P->GetUnrealWorldTransform().InverseTransformPosition(B->GetCOMPosition());
        const FName Name=Driver->CreateControl(Mesh,Parent,Mesh,Child,Drive(Power,false),T,"Brace");
        if(!Name.IsNone()) S.Limbs.Add({Name,Parent,Child,T.TargetPosition,Goal,Power,Foot});
    };
    // If a step can reach the projected center of mass, free the trailing
    // healthy foot. The opposite foot remains unconstrained and can slip.
    FHitResult Floor;
    if(Surface(*this,Hip,Hip-FVector(0,0,180),Floor)){
        S.Floor=Floor.ImpactPoint.Z;
        if(!Air && Hip.Z-S.Floor>76. && Hip.Z-S.Floor<118. && Speed<575.){
            const FVector Goal=Hip+S.Heading*FMath::Clamp(25.+Speed*.06,25.,52.);
            double Best=0.;
            int Index=-1;
            for(int I=0;I<2;++I){
                if((Weak&(4<<I)) || Region==I+2) continue;
                if(auto* Foot=Part(Mesh,I?"foot_r":"foot_l")){
                    const double Gap=FVector::Dist2D(Goal,Foot->GetCOMPosition());
                    if(Gap>Best){Best=Gap;Index=I;}
                }
            }
            const FVector Step=Goal+Across*(Index?12.:-12.);
            FHitResult Ground;
            if(Index>=0 && Surface(*this,Step,Step-FVector(0,0,126),Ground) && Ground.ImpactNormal.Z>.65 &&
               FMath::Abs(Ground.ImpactPoint.Z-S.Floor)<28.)
                Limb("pelvis",Index?"foot_r":"foot_l",Ground.ImpactPoint+FVector(0,0,10),true,.87);
        }
    }
    for(int I=0;I<2;++I){
        const FName Hand=I?"hand_r":"hand_l";
        const FName End=Part(Mesh,Hand)?Hand:FName(I?"lowerarm_r":"lowerarm_l");
        const double Power=(Region==I || (Weak&(1<<I)))?.32:1.;
        Limb(ChestBone,End,Across*(I?26.:-26.),false,Power);
    }
#if WITH_EDITOR
    BraceDrives=S.Limbs.Num()+int32(!S.Spine.IsNone());
#endif
    AdvanceFallControl();
}

void AImpactRig::AdvanceFallControl()
{
    using namespace ArenaBrace;
    if(!FallControl) return;
    auto& S=*FallControl;
    auto* Driver=S.Driver.Get();
    const double Age=GetWorld()->GetTimeSeconds()-FallStartedAt;
    auto* Pelvis=Body?Part(Body,"pelvis"):nullptr;
    if(!Driver || !Pelvis || !bIntactFall || Age>=S.Release){
        ReleaseFallControl();
        return;
    }

    FVector Center=FVector::ZeroVector,Velocity=FVector::ZeroVector;
    double Mass=0.;
    for(auto* B:Body->Bodies){
        if(!B || !B->IsInstanceSimulatingPhysics()) continue;
        const double M=B->GetBodyMass();
        Mass+=M;
        Center+=B->GetCOMPosition()*M;
        Velocity+=B->GetUnrealWorldVelocity()*M;
    }
    if(Mass<=0.){ ReleaseFallControl(); return; }
    Center/=Mass;
    Velocity/=Mass;
    const FVector Hip=Pelvis->GetCOMPosition();
    const FVector Lean=(Center-Hip+Velocity*.11).GetClampedToMaxSize2D(65.);
    const FVector Reach=(S.Heading+Lean.GetSafeNormal2D()*.75).GetSafeNormal2D();
    if(S.ContactTime<0. && Hip.Z-S.Floor<40.) S.ContactTime=Age;
    const double Fade=1.-FMath::SmoothStep(.23,1.,Age/S.Release);
    const double Load=Fade*(S.ContactTime<0.?1.:1.-FMath::SmoothStep(0.,.15,Age-S.ContactTime));
    if(Load<=.02){ReleaseFallControl();return;}
    bool bChanged=false;
    if(!S.Spine.IsNone()){
        if(!Part(Body,S.SpineChild)){
            Driver->DestroyControl(S.Spine);
            S.Spine=NAME_None;
            bChanged=true;
        }else{
            Driver->SetControlData(S.Spine,Drive(Load*.38*S.SpineScale,true));
        }
    }
    for(int32 I=S.Limbs.Num()-1;I>=0;--I){
        auto& Limb=S.Limbs[I];
        auto* Parent=Part(Body,Limb.Parent);
        if(!Parent || !Part(Body,Limb.Child)){
            Driver->DestroyControl(Limb.Name);
            S.Limbs.RemoveAt(I);
            bChanged=true;
            continue;
        }
        const FTransform Frame=Parent->GetUnrealWorldTransform();
        FVector Target=Limb.Goal;
        double Blend=FMath::SmoothStep(0.,Limb.Foot?.18:.145,Age);
        double Power=Load*Limb.Power;
        if(Limb.Foot){
            Target.Z+=13.*4.*Blend*(1.-Blend);
            Power*=1.-FMath::SmoothStep(.18,.33,Age);
        }else{
            // Probe a wall first, or reach down as the torso approaches the floor.
            const FVector From=Parent->GetCOMPosition();
            const double Down=FMath::Clamp((118.-(From.Z-S.Floor))*.011-Velocity.Z*.0011,.05,1.);
            const FVector Ray=(Reach*1.05+Limb.Goal*.012-FVector(0,0,Down*1.7)).GetSafeNormal();
            FHitResult SurfaceHit;
            Target=From+Ray*56.+Limb.Goal*.48;
            if(!Limb.Bracing && Surface(*this,From,From+Ray*80.,SurfaceHit)){
                Limb.Bracing=true;
                // Hold one plant as the torso rotates. The parent-relative
                // drive cannot suspend the character by the wrist.
                Limb.Contact=SurfaceHit.ImpactPoint+SurfaceHit.ImpactNormal*2.;
#if WITH_EDITOR
                if(FMath::Abs(SurfaceHit.ImpactNormal.Z)<.35) bReachSurface=true;
#endif
            }
            if(Limb.Bracing){
                const double ReachDistance=FVector::Distance(From,Limb.Contact);
                if(ReachDistance>90.) Limb.Bracing=false;
                else{
                    Target=Limb.Contact;
                    Blend=FMath::SmoothStep(0.,.085,Age);
                    Power*=1.55;
                }
            }
        }
        const FVector Local=Frame.InverseTransformPosition(Target);
        Driver->SetControlData(Limb.Name,Drive(Power,false));
        Driver->SetControlTargetPosition(Limb.Name,FMath::Lerp(Limb.Rest,Local,Blend),0.f);
    }
    if(bChanged){
#if WITH_EDITOR
        BraceDrives=S.Limbs.Num()+int32(!S.Spine.IsNone());
#endif
        if(S.Limbs.IsEmpty() && S.Spine.IsNone()) ReleaseFallControl();
    }
}
