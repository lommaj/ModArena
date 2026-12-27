#include "GoreLab.h"
#include "ArenaFinisher.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Core/ArenaRules.h"

float ArenaFinisher::BranchMass(const USkeletalMeshComponent& Mesh,FName Joint)
{
    float Kg=0.f;
    for(const FBodyInstance* Part:Mesh.Bodies){
        if(!Part || !Part->IsValidBodyInstance()) continue;
        const FName Bone=Mesh.GetBoneName(Part->InstanceBoneIndex);
        if(Bone==Joint || Mesh.BoneIsChildOf(Bone,Joint)) Kg+=Part->GetBodyMass();
    }
    return Kg;
}

namespace ArenaRemains
{
static const FName RegionBones[]={"lowerarm_l","lowerarm_r","calf_l","calf_r","head","spine_03"};

static void Cosmetic(UPrimitiveComponent* Part)
{
    Part->SetCanEverAffectNavigation(false);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCollisionResponseToAllChannels(ECR_Ignore);
    Part->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Part->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Part->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
}

static void Damping(USkeletalMeshComponent* Body,float Linear,float Angular)
{
    for(auto* Instance:Body->Bodies){
        if(!Instance || !Instance->IsValidBodyInstance()) continue;
        Instance->LinearDamping=Linear;
        Instance->AngularDamping=Angular;
        Instance->UpdateDampingProperties();
    }
}

// Find the physical parent of a small render bone, never crossing a cut.
static FBodyInstance* Segment(AImpactRig& Rig,FName Bone)
{
    auto* Body=Rig.Body.Get();
    if(Bone.IsNone() || Body->GetBoneIndex(Bone)==INDEX_NONE) return nullptr;
    for(FName Gone:Rig.Removed)
        if(Bone==Gone || Body->BoneIsChildOf(Bone,Gone)) return nullptr;
    for(FName Joint=Bone;!Joint.IsNone();Joint=Body->GetParentBone(Joint)){
        auto* Inst=Body->GetBodyInstance(Joint);
        if(Inst && Inst->IsValidBodyInstance() && Inst->IsInstanceSimulatingPhysics()) return Inst;
    }
    return nullptr;
}

static bool DetachPart(AImpactRig& Rig,FName Bone,FVector Point,FVector Direction,FVector Launch,float MassKg=0.f)
{
    const int32 Before=Rig.Flying.Num();
    const uint32 Sequence=Rig.LastSequence+1;
    if(!Rig.PresentImpact({Bone,Point,-Direction,.8f,Sequence*7919u,Sequence,true}) ||
       Rig.Flying.Num()<=Before) return false;
    auto& Limb=Rig.Flying[Before];
    if(auto* Rigid=Limb.Rigid.Get()){
        Cosmetic(Rigid);
        if(MassKg>0.f){
            Rigid->SetMassOverrideInKg(NAME_None,MassKg);
            Rigid->SetLinearDamping(.85f);
        }
    }
    if(auto* Skin=Cast<UPrimitiveComponent>(Limb.Part.Get())){
        Skin->SetCanEverAffectNavigation(false);
        Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    Limb.Launch(Launch,Rig.ImpactRandom.VRand()*7.);
    return true;
}

static void Fragments(AImpactRig& Rig,FVector Point,FVector Push,int32 Count)
{
    for(int32 I=0;I<Count && Rig.Flying.Num()<16 && Rig.Effects.Num()+2<AImpactRig::CosmeticLimit;++I){
        const FVector Scatter=Rig.ImpactRandom.VRand();
        const float Size=Rig.ImpactRandom.FRandRange(3.f,6.f);
        const FVector At=Point+Scatter*6.+Push*4.;
        auto* Part=Rig.CreateGibChunk(At,Size,I,Rig.ImpactRandom.GetUnsignedInt());
        if(!Part) continue;
        Rig.Flying.Add({Part,Push*75.+Scatter*63.+FVector(0,0,68),FVector::ZeroVector,Size*.55f});
        auto& Chunk=Rig.Flying.Last();
        Rig.SimulatePart(Chunk);
        if(auto* Shape=Chunk.Rigid.Get()) Cosmetic(Shape);
    }
}
}

void AImpactRig::FallIntact(FVector Push,uint8 Region,uint8 MissingMask,int32 GoreLevel,double DeathAge,
    const FArenaFatalContact* Fatal,uint32 DeathSeed)
{
    using namespace ArenaRemains;
    if(!Body || !Body->GetPhysicsAsset() || !GetWorld() || GetNetMode()==NM_DedicatedServer ||
       bIntactFall || Push.ContainsNaN()) return;
    FallStartedAt=GetWorld()->GetTimeSeconds()-FMath::Clamp(DeathAge,0.,.75);
    bIntactFall=true;
    bEliminationPresented=true;
    RemainsGore=FMath::Clamp(GoreLevel,0,3);
    RemainsHits=0;
#if WITH_EDITOR
    BraceDrives=0;
    bReachSurface=false;
    InitialAngularSpeed=InitialLimbSpeed=ContactLever=0.;
#endif
    FirstRemainsHit=-1.;
    PeakRemainsImpulse=0.f;
    if(WoundedPose){
        WoundedPose->DestroyComponent();
        WoundedPose=nullptr;
    }
    auto* Mesh=Body.Get();
    Mesh->SetHiddenInGame(false);
    Mesh->SetComponentTickEnabled(true);
    Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    if(!LabMode) Cosmetic(Mesh);
    Mesh->SetEnableGravity(true);
    if(!Push.Normalize()) Push=-Mesh->GetRightVector();

    // Start Chaos from the actual final evaluated pose, including the grip,
    // pitch, support knee and interrupted recovery. Matching bone names also
    // support the undressed first-person mesh and a differently dressed copy.
    USkeletalMeshComponent* Moving=FallSource.IsValid()?FallSource.Get():Mesh;
    const FVector Carry=Fatal && Fatal->Severity?FVector(Fatal->Velocity):Moving->GetComponentVelocity();
    const auto& Prev=Moving->GetPreviousComponentTransformsArray();
    const double Dt=GetWorld()->GetDeltaSeconds();
    const FQuat Facing=Mesh->GetComponentQuat();
    auto Final=Mesh->GetComponentSpaceTransforms();
    if(auto* Source=FallSource.Get()){
        const auto& Live=Source->GetComponentSpaceTransforms();
        for(int32 I=0;I<Final.Num();++I){
            const int32 Id=Source->GetBoneIndex(Mesh->GetBoneName(I));
            if(!Live.IsValidIndex(Id) || Live[Id].ContainsNaN() || Live[Id].GetScale3D().IsNearlyZero()) continue;
            Final[I]=Live[Id];
        }
        // The newly spawned copy has only evaluated the base locomotion
        // clip. Seed both buffers before any first-frame socket reads.
        Mesh->SetComponentSpaceTransformsDoubleBuffering(false);
        Mesh->GetEditableComponentSpaceTransforms()=Final;
        Mesh->SetComponentSpaceTransformsDoubleBuffering(true);
        Mesh->GetEditableComponentSpaceTransforms()=Final;
        Mesh->MarkRenderDynamicDataDirty();
    }
    FallSource.Reset();
    if(!Final.IsEmpty())
        Mesh->UpdateKinematicBonesToAnim(Final,ETeleportType::TeleportPhysics,false,EAllowKinematicDeferral::DisallowDeferral);
    if(RemainsGore>=2){
        for(int32 I=0;I<4;++I) if(MissingMask&(1<<I)){
            const FName Joint=RegionBones[I];
            if(Mesh->GetBoneIndex(Joint)==INDEX_NONE || Removed.Contains(Joint)) continue;
            Removed.Add(Joint);
            Mesh->HideBoneByName(Joint,PBO_Term);
        }
    }

    // Initialize each body from its last animated motion, without injecting
    // capsule translation twice. Ignore stale samples and cap pose discontinuities.
    const float Power=FMath::Clamp((Fatal && Fatal->Severity?Fatal->Severity:36)/100.f,.08f,1.f);
    const bool Finishing=Fatal && Fatal->Severity && !LabMode;
    const bool Precise=Fatal && !Fatal->Bone.IsNone() && Mesh->GetBoneIndex(Fatal->Bone)!=INDEX_NONE;
    const FName Joint=Precise?Fatal->Bone:RegionBones[FMath::Min(int32(Region),5)];
    const FName Branch=SelectJoint(Joint);
    const bool Limb=Region<4 || (!Branch.IsNone() && Branch!="head");
    // A limb hit has no whole-body impulse, even if cuts are disabled.
    // A torso hit can tip the body over without lifting it off the floor.
    FVector Whole=Push*(Finishing?(Limb?0.:55.+65.*Power):120.+220.*Power);
    Whole.Z=FMath::Min(Whole.Z,Finishing?0.:15.);
    Collapse(FVector::ZeroVector);
    Mesh->WakeAllRigidBodies();
    Damping(Mesh,.1f,.32f);
    for(auto* Part:Mesh->Bodies){
        if(!Part || !Part->IsInstanceSimulatingPhysics()) continue;
        const int32 I=Part->InstanceBoneIndex;
        if(!Final.IsValidIndex(I)) continue;
        // Enabling simulation can recreate a body from its reference pose.
        const FTransform Goal=Final[I]*Mesh->GetComponentTransform();
        if(!Goal.GetScale3D().IsNearlyZero() && !Part->GetUnrealWorldTransform().EqualsNoScale(Goal,.001))
            Part->SetBodyTransform(Goal,ETeleportType::TeleportPhysics);
        const int32 Id=Moving->GetBoneIndex(Mesh->GetBoneName(I));
        FVector V=FVector::ZeroVector, W=FVector::ZeroVector;
        if(Prev.IsValidIndex(Id) && Dt>.001 && Dt<.1 && !Prev[Id].ContainsNaN() &&
           !Prev[Id].GetScale3D().IsNearlyZero() && !Final[I].GetScale3D().IsNearlyZero()){
            const auto& Last=Prev[Id];
            const FQuat Turn=(Final[I].GetRotation()*Last.GetRotation().Inverse()).GetNormalized();
            const FVector LocalCOM=Part->GetUnrealWorldTransform().InverseTransformPosition(Part->GetCOMPosition());
            V=Facing.RotateVector((Final[I].TransformPosition(LocalCOM)-Last.TransformPosition(LocalCOM))/Dt);
            W=Facing.RotateVector(Turn.ToRotationVector()/Dt);
            if(V.SizeSquared()>FMath::Square(2400.) || W.SizeSquared()>FMath::Square(65.)) V=W=FVector::ZeroVector;
        }
        Part->SetLinearVelocity(Carry+Whole+V.GetClampedToMaxSize(850.),false);
        Part->SetAngularVelocityInRadians(W.GetClampedToMaxSize(22.),false);
#if WITH_EDITOR
        InitialLimbSpeed=FMath::Max(InitialLimbSpeed,(Part->GetUnrealWorldVelocity()-Carry).Size());
        InitialAngularSpeed=FMath::Max(InitialAngularSpeed,Part->GetUnrealWorldAngularVelocityInRadians().Size());
#endif
    }

    auto* Hit=Segment(*this,Joint);
    if(!Hit) Hit=Segment(*this,"spine_03");
    FVector Point=Mesh->GetBoneLocation("pelvis");
    if(Hit){
        const FVector Center=Hit->GetCOMPosition();
        const int32 Id=Mesh->GetBoneIndex(Joint);
        Point=Precise && Final.IsValidIndex(Id)?
            Mesh->GetComponentTransform().TransformPosition(Final[Id].TransformPosition(Fatal->Offset)):Center;

#if WITH_EDITOR
        ContactLever=(Push^(Point-Center).GetClampedToMaxSize(22.)).Size();
#endif
        // Route the impulse to exactly one recipient. Severing terminates
        // the original body, so never touch Hit again after a successful cut.
        bool Detached=false;
        if(Finishing && Precise && RemainsGore>=2 && Flying.Num()<16 &&
           FRandomStream(int32(DeathSeed)).GetFraction()<ArenaFinisher::CutChance(Branch,Fatal->Severity)){
            bool Complete=true;
            for(FName Gone:Removed) if(Mesh->BoneIsChildOf(Gone,Branch)) Complete=false;
            if(Complete){
                const float Kg=ArenaFinisher::BranchMass(*Mesh,Branch);
                const FVector Toss=(Push*(620.+280.*Power)+FVector(0,0,150))*ArenaFinisher::LaunchScale(Kg);
                Detached=DetachPart(*this,Joint,Point,Push,Carry+Toss,Kg);
            }
        }
        if(!Detached){
            const double Speed=Finishing?(Limb?310.+230.*Power:230.+130.*Power):320.+520.*Power;
            Hit->AddImpulseAtPosition(Push*Hit->GetBodyMass()*Speed,Center+(Point-Center).GetClampedToMaxSize(22.));
        }
    }
    BeginFallControl(Push,Carry,Region,Fatal);
    if(RemainsGore>0) Spray(Point,-Push,RemainsGore==1?4:12,.85f);
    if(RemainsGore>=2) Fragments(*this,Point,Push,RemainsGore==3?4:2);
}

void AImpactRig::HitRemains(FName Bone,FVector Point,FVector Direction,float Force,int32 LooseIndex)
{
    using namespace ArenaRemains;
    if(!bIntactFall || !Body || !Fallen || !GetWorld() || GetNetMode()==NM_DedicatedServer ||
       Point.ContainsNaN() || Direction.ContainsNaN() || !Direction.Normalize()) return;
    const double Age=GetWorld()->GetTimeSeconds()-FallStartedAt;
    if(!AcceptsContact(Age)) return;
    // Preserve active bracing on intact limbs during non-detaching or loose-limb impacts.
    auto Record=[&](float Speed){
        if(!RemainsHits++) FirstRemainsHit=Age;
        PeakRemainsImpulse=FMath::Max(PeakRemainsImpulse,Speed);
#if WITH_EDITOR
        static const bool Log=FParse::Param(FCommandLine::Get(),TEXT("ArenaMotionLog"));
        if(Log) UE_LOG(LogTemp,Display,TEXT("MOTION remains ageMs=%.1f hit=%d bone=%s loose=%d kick=%.1f"),
            1000.*Age,RemainsHits,*Bone.ToString(),LooseIndex,Speed);
#endif
    };
    if(Flying.IsValidIndex(LooseIndex)){
        auto& Limb=Flying[LooseIndex];
        if(auto* Shape=Limb.Rigid.Get()){
            const FVector Before=Shape->GetPhysicsLinearVelocity();
            const FVector Kick=Direction*(310.*Force)+FVector(0,0,110);
            const FVector After=(Before+Kick).GetClampedToMaxSize(660.);
            Limb.Launch(After,ImpactRandom.VRand()*8.);
            Record((After-Before).Size());
        }
        return;
    }
    if(!Segment(*this,Bone)) return;
    const FName Joint=SelectJoint(Bone);
    bool Detach=RemainsGore>=2 && !Joint.IsNone() && Flying.Num()<16;
    // Do not restore a missing child by capturing a larger branch later.
    if(Detach){
        for(FName Gone:Removed){
            if(Body->BoneIsChildOf(Gone,Joint)){
                Detach=false;
                break;
            }
        }
    }
    // When the lab cut terminates the struck body, deliver recoil to the
    // retained side of the joint. Limit linear and angular energy on bursts.
    auto* Hit=Segment(*this,Detach?Body->GetParentBone(Joint):Bone);
    if(!Hit) Hit=Segment(*this,"spine_03");
    if(!Hit) return;
    Body->WakeAllRigidBodies();
    const FVector Center=Hit->GetCOMPosition();
    const FVector Lever=(Point-Center).GetClampedToMaxSize(8.);
    const float Mass=FMath::Max(.1f,Hit->GetBodyMass());
    const double Along=FVector::DotProduct(Hit->GetUnrealWorldVelocity(),Direction);
    const double Speed=FMath::Min(FMath::Max(0.,500.-Along),FMath::Min(4100.f/Mass,310.f)*double(Force));
    Hit->AddImpulseAtPosition(Direction*(Mass*Speed),Center+Lever);
    Record(Speed);
    if(!RemainsGore) return;
    if(!Detach){
        Spray(Point,-Direction,RemainsGore==1?2:6,.65f);
        return;
    }
    // Release only bracing drives connected to the branch being severed after DetachPart succeeds.
    if(!DetachPart(*this,Bone,Point,Direction,Direction*(310.*Force)+FVector(0,0,130))) return;
    ReleaseFallControlForBranch(Joint);
    Fragments(*this,Point,Direction,RemainsGore==3?3:1);
}
