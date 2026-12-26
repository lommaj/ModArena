#include "ArenaMomentum.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace ArenaMomentum
{
static const FName Thigh[]={"thigh_l","thigh_r"};
static const FName Knee[]={"calf_l","calf_r"};
static const FName Foot[]={"foot_l","foot_r"};
static const FName Ball[]={"ball_l","ball_r"};

struct FStyle
{
    FName Mesh;
    float Lean,Speed,Brake;
};
// The same stride clocks and root motion serve every outfit. Only posture,
// the time taken to change posture and the depth of a stop differ.
static const FStyle Profiles[]={
    {"SK_Q3_Ranger",1.04f,1.05f,1.f}, {"SK_Q3_Visor",1.10f,1.12f,.92f},
    {"SK_CS_CT",.89f,.97f,.96f}, {"SK_CS_T",.98f,1.07f,1.02f},
    {"SK_UT_Xan",.87f,.87f,1.18f}, {"SK_UT_Commando",1.03f,.94f,1.10f},
    {"SK_Q3F_Trooper",.93f,.92f,1.13f}, {"SK_Variant_Cryo",1.08f,1.f,1.06f}
};
}

void FArenaMomentum::SetProfile(USkeletalMeshComponent* Mesh)
{
    check(IsInGameThread());
    auto* Asset=Mesh?Mesh->GetSkeletalMeshAsset():nullptr;
    if(Mesh && Source.Get()==Mesh && Model.Get()==Asset) return;
    *this={};
    Source=Mesh;
    Model=Asset;
    if(!Asset) return;
    for(const auto& Style:ArenaMomentum::Profiles)
        if(Style.Mesh==Asset->GetFName()){
            LeanScale=Style.Lean;
            Response=Style.Speed;
            StopDepth=Style.Brake;
            break;
        }
}

void FArenaMomentum::Advance(float Dt,FVector Velocity,FVector Facing,bool Grounded,float Load)
{
    check(IsInGameThread());
    if(!FMath::IsFinite(Dt) || Dt<=0.f) return;
    if(Velocity.ContainsNaN() || Facing.ContainsNaN() || !FMath::IsFinite(Load)) Grounded=false;
    if(!Grounded || Dt>.25f){
        Flow=LastHeading=Tilt=TiltRate=FVector::ZeroVector;
        Look=LookRate=Plant=Sink=Weight=StopTime=0.f;
        Contact=INDEX_NONE;
        bMoving=false;
        return;
    }

    using namespace ArenaMomentum;
    Facing=Facing.GetSafeNormal2D();
    if(Facing.IsNearlyZero()) Facing=LastHeading.IsNearlyZero()?FVector::ForwardVector:LastHeading;
    if(LastHeading.IsNearlyZero()) LastHeading=Facing;
    const FVector Right=FVector::UpVector^Facing;
    // Use the signed shortest arc. A wrap through +/-180 is a small turn.
    const double Yaw=FMath::RadiansToDegrees(FMath::Atan2((LastHeading^Facing).Z,LastHeading|Facing));
    const float Turn=FMath::Clamp(float(Yaw/(Dt*280.)),-1.f,1.f);
    LastHeading=Facing;
    Velocity.Z=0.;
    Velocity=Velocity.GetClampedToMaxSize(1450.);
    const double Speed=Velocity.Size2D();
    if(Speed<2.) Velocity=FVector::ZeroVector;

    // A velocity difference over a short moving average produces forward
    // drive on starts and a reversed lean under braking without dividing a
    // network correction by the frame time. Keep a steady lateral bank.
    for(float Left=Dt;Left>0.f;){
        const float H=FMath::Min(Left,1.f/90.f);
        Left-=H;
        const FVector Impulse=(Velocity-Flow).GetClampedToMaxSize(750.);
        Flow+=(Velocity-Flow)*(1.-FMath::Exp(-H*8.5f));
        const double Forward=(Velocity|Facing)*.0025+(Impulse|Facing)*.014;
        const double Across=(Velocity|Right)*.006+(Impulse|Right)*.012;
        const FVector Lean=FVector(-Forward,-Across,0.).GetClampedToMaxSize(11.)*LeanScale;
        const FVector Goal(Lean.X,Lean.Y,-10.f*Turn);
        FMath::SpringDamper(Tilt,TiltRate,Goal,FVector::ZeroVector,H,4.5f*Response,1.f);
        FMath::SpringDamper(Look,LookRate,14.f*Turn,0.f,H,7.2f*Response,1.f);
    }
    if(Velocity.IsZero() && Flow.SizeSquared()<.01) Flow=FVector::ZeroVector;
    if(Tilt.IsNearlyZero(.003) && TiltRate.IsNearlyZero(.04)) Tilt=TiltRate=FVector::ZeroVector;
    if(FMath::Abs(Look)<.003f && FMath::Abs(LookRate)<.04f) Look=LookRate=0.f;

    Weight=1.f-FMath::SmoothStep(0.f,.38f,Load);
    auto* Mesh=Source.Get();
    const FTransform Base=Mesh?Mesh->GetComponentTransform():FTransform::Identity;
    if(Load>.05f || !Mesh || Mesh->IsSimulatingPhysics() ||
       FVector::DistSquared(LastBase.GetLocation(),Base.GetLocation())>FMath::Square(85.)){
        bMoving=false;
        Contact=INDEX_NONE;
    }else if(Speed>135.){
        bMoving=true;
    }else if(bMoving && Speed<38.){
        bMoving=false;
        // The previous fully evaluated pose identifies which foot carried
        // the load. Store only the contact, never the whole previous pose.
        const auto& Bones=Mesh->GetComponentSpaceTransforms();
        double Low=TNumericLimits<double>::Max();
        for(int32 I=0;I<2;++I){
            const int32 Id=Mesh->GetBoneIndex(Ball[I]);
            if(!Bones.IsValidIndex(Id)) continue;
            const FVector P=Bones[Id].GetLocation();
            if(P.ContainsNaN() || P.Z>=Low || P.SizeSquared2D()>FMath::Square(80.)) continue;
            Low=P.Z;
            Anchor=LastBase.TransformPosition(P);
            Contact=I;
            StopTime=0.f;
        }
    }
    LastBase=Base;
    Plant=Sink=0.f;
    if(Contact!=INDEX_NONE){
        // Keep the toe through the jog-to-idle blend. Release promptly when
        // a reversal interrupts the stop. Terrain runs after us and owns Z.
        StopTime+=Dt*(Speed>65.?4.f:1.f);
        const float T=StopTime*Response;
        ToeTarget=Base.InverseTransformPosition(Anchor);
        if(T>=.32f || Speed>=290. || ToeTarget.SizeSquared2D()>FMath::Square(80.)){
            Contact=INDEX_NONE;
        }else{
            const float Hold=1.f-FMath::SmoothStep(60.f,290.f,float(Speed));
            Plant=Hold*(1.f-FMath::SmoothStep(.105f,.32f,T));
            Sink=Hold*4.3f*StopDepth*FMath::SmoothStep(0.f,.085f,T)*(1.f-FMath::SmoothStep(.085f,.32f,T));
        }
    }
}

void FArenaMomentum::Apply(FCompactPose& Pose) const
{
    using namespace ArenaMomentum;
    if(Weight<=0.f || (Tilt.IsZero() && Look==0.f && Contact==INDEX_NONE)) return;
    const auto& Bones=Pose.GetBoneContainer();
    if(!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;
    const auto& Ref=Bones.GetSkeletonAsset()->GetReferenceSkeleton();
    auto Find=[&](FName Name){
        const int32 Id=Ref.FindBoneIndex(Name);
        return Id==INDEX_NONE?FCompactPoseBoneIndex(INDEX_NONE):Bones.GetCompactPoseIndexFromSkeletonIndex(Id);
    };
    const auto Pelvis=Find("pelvis"),Spine=Find("spine_01"),Neck=Find("neck_01");
    const auto Collar=Find("clavicle_l");
    const auto Chest=Collar.IsValid()?Pose.GetParentBoneIndex(Collar):Find("spine_03");
    if(!Pelvis.IsValid() || !Spine.IsValid() || !Chest.IsValid()) return;
    FCSPose<FCompactPose> CS;
    CS.InitPose(Pose);
    const FQuat Twist(FVector::UnitZ(),FMath::DegreesToRadians(Tilt.Z*Weight));

    if(Contact!=INDEX_NONE || Tilt.Z!=0.){
        // Rebuild both leg chains after the hips pivot or compress. Preserve
        // the authored knee planes and both leg lengths. Outside a stop the
        // goals are the unmodified stride, including a running turn.
        struct FLeg
        {
            FCompactPoseBoneIndex A,B,C,Toe;
            FTransform Upper,Lower,End;
        };
        FLeg Legs[2];
        for(int32 I=0;I<2;++I){
            auto& L=Legs[I];
            L.A=Find(Thigh[I]); L.B=Find(Knee[I]); L.C=Find(Foot[I]); L.Toe=Find(Ball[I]);
            if(!L.A.IsValid() || !L.B.IsValid() || !L.C.IsValid() || !L.Toe.IsValid()) return;
            L.Upper=CS.GetComponentSpaceTransform(L.A);
            L.Lower=CS.GetComponentSpaceTransform(L.B);
            L.End=CS.GetComponentSpaceTransform(L.C);
        }
        auto Hip=CS.GetComponentSpaceTransform(Pelvis);
        const FVector Pivot=Hip.GetLocation();
        const FVector Down(0,0,-Sink*Weight);
        Hip.AddToTranslation(Down);
        Hip.SetRotation((Twist*Hip.GetRotation()).GetNormalized());
        CS.SetComponentSpaceTransform(Pelvis,Hip);
        for(int32 I=0;I<2;++I){
            auto& L=Legs[I];
            const FVector A=L.Upper.GetLocation(),B=L.Lower.GetLocation(),C=L.End.GetLocation();
            const FVector Root=Pivot+Down+Twist.RotateVector(A-Pivot);
            FVector Target=C;
            if(Contact==I){
                const FVector Toe=L.End.TransformPosition(Pose[L.Toe].GetLocation());
                FVector Lock=ToeTarget-Toe;
                Lock.Z=0.;
                Target+=Lock.GetClampedToMaxSize(46.)*(Weight*Plant);
                // Allow a short gathering step instead of dragging the planted
                // foot back along the floor as the idle stance takes over.
                Target.Z+=Weight*(4.*FMath::Sin(UE_DOUBLE_PI*Plant)-
                    FMath::Clamp(Toe.Z-2.,0.,12.)*Plant*FMath::SmoothStep(0.f,.075f,StopTime));
            }
            const double U=(B-A).Size(),V=(C-B).Size();
            const FVector Dir=(Target-Root).GetSafeNormal();
            if(U<1. || V<1. || Dir.IsNearlyZero()) return;
            const double Reach=FMath::Clamp((Target-Root).Size(),FMath::Abs(U-V)+.01,U+V);
            const double Along=(U*U-V*V+Reach*Reach)/(2.*Reach);
            const double Bend=FMath::Sqrt(FMath::Max(0.,U*U-Along*Along));
            const FVector Pole=FVector::VectorPlaneProject(B-A,(C-A).GetSafeNormal());
            FVector Plane=FVector::VectorPlaneProject(Pole.SizeSquared()<.01?FVector::UnitY():Pole,Dir);
            if(!Plane.Normalize()) return;
            const FVector Joint=Root+Dir*Along+Plane*Bend,Tip=Root+Dir*Reach;
            L.Upper.SetLocation(Root);
            L.Lower.SetLocation(Joint);
            L.End.SetLocation(Tip);
            L.Upper.SetRotation((FQuat::FindBetweenVectors(B-A,Joint-Root)*L.Upper.GetRotation()).GetNormalized());
            L.Lower.SetRotation((FQuat::FindBetweenVectors(C-B,Tip-Joint)*L.Lower.GetRotation()).GetNormalized());
            CS.SetComponentSpaceTransform(L.A,L.Upper);
            CS.SetComponentSpaceTransform(L.B,L.Lower);
            CS.SetComponentSpaceTransform(L.C,L.End);
        }
    }
    auto Rotate=[&](FCompactPoseBoneIndex Id,FQuat Delta){
        FTransform X=CS.GetComponentSpaceTransform(Id);
        X.SetRotation((Delta*X.GetRotation()).GetNormalized());
        CS.SetComponentSpaceTransform(Id,X);
    };
    // The lower spine carries weight and the shoulder girdle travels with
    // it. Cancel its rotation above that bend so the two solved wrists move
    // together with exactly the weapon's original orientation.
    const FQuat Lean=FQuat(FVector::UnitY(),FMath::DegreesToRadians(Tilt.Y*Weight))*
        FQuat(FVector::UnitX(),FMath::DegreesToRadians(Tilt.X*Weight));
    Rotate(Spine,Lean);
    Rotate(Chest,(Lean*Twist).Inverse());
    if(Neck.IsValid()) Rotate(Neck,FQuat(FVector::UnitZ(),FMath::DegreesToRadians(Look*Weight)));
    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS),Pose);
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaGripPose.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "LabRigProfile.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaMomentumTest,"ModArena.Animation.Momentum",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaMomentumTest::RunTest(const FString&)
{
    using namespace ArenaMomentum;
    const FVector Fwd=FVector::ForwardVector,Right=FVector::RightVector,Zero=FVector::ZeroVector;
    constexpr float Dt=1.f/60.f;
    FArenaMomentum Motion;
    Motion.Advance(Dt,Zero,Fwd,true,0.f);
    TestTrue(TEXT("Idle is untouched"),Motion.Tilt.IsZero() && Motion.Look==0.f && Motion.Contact==INDEX_NONE);
    for(int32 I=0;I<6;++I) Motion.Advance(Dt,Fwd*700.,Fwd,true,0.f);
    const double Drive=Motion.Tilt.X;
    for(int32 I=0;I<48;++I) Motion.Advance(Dt,Fwd*700.,Fwd,true,0.f);
    TestTrue(TEXT("Acceleration leans farther forward than cruising"),Drive<Motion.Tilt.X-1. && Motion.Tilt.X<0.);
    for(int32 I=0;I<7;++I) Motion.Advance(Dt,Zero,Fwd,true,0.f);
    TestTrue(TEXT("Braking opposes forward momentum"),Motion.Tilt.X>1.);
    for(int Side:{-1,1}){
        for(int32 I=0;I<48;++I) Motion.Advance(Dt,Right*(Side*700.),Fwd,true,0.f);
        TestTrue(TEXT("Bank toward strafe"),Motion.Tilt.Y*Side<-2.);
    }
    for(int32 I=1;I<=8;++I)
        Motion.Advance(Dt,Zero,FRotator(0,I*4.,0).Vector(),true,0.f);
    TestTrue(TEXT("Head leads as hips trail"),Motion.Look>6.f && Motion.Tilt.Z<-4.);
    Motion.Advance(Dt,Right*400.,Fwd,true,.75f);
    TestTrue(TEXT("Reaction support has priority"),Motion.Weight==0.f && Motion.Contact==INDEX_NONE);
    Motion.Advance(Dt,Right*400.,Fwd,false,0.f);
    TestTrue(TEXT("Airborne clears the ground layer"),Motion.Tilt.IsZero() && Motion.Look==0.f && Motion.Sink==0.f);
    Motion.Advance(Dt,Zero,FRotator(0,179,0).Vector(),true,0.f);
    Motion.Advance(Dt,Zero,FRotator(0,-179,0).Vector(),true,0.f);
    TestTrue(TEXT("Yaw crosses seam by short arc"),Motion.Look>0.f && Motion.Look<4.f);

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Motion world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Host=World->SpawnActor<AActor>();
    auto* Mesh=NewObject<USkeletalMeshComponent>(Host);
    Host->SetRootComponent(Mesh);
    Mesh->RegisterComponent();
    Mesh->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr,RelayRig::Primary));
    double MinBank=100.,MaxBank=0.;
    auto Bone=[&](FName Name){ return Mesh->GetBoneTransform(Mesh->GetBoneIndex(Name),FTransform::Identity); };
    const auto Form=ArenaCatalog::EForm::Pulse;
    const auto* Points=ArenaGripPose::Contacts(Form);
    if(!TestNotNull(TEXT("Rifle contacts"),Points)) return false;
    for(const auto& Style:ArenaMomentum::Profiles){
        const FString Path=FString(TEXT("/Game/Rigs/Roster/"))+Style.Mesh.ToString();
        ArenaOpponent::Dress(Mesh,0,0,false,*Path);
        if(!TestEqual(TEXT("Outfit"),Mesh->GetSkeletalMeshAsset()->GetFName(),Style.Mesh)) return false;
        auto Tick=[&](FVector V,FVector Face){
            ArenaBotMotion::Update(Mesh,V,Face,0.f,false,Form);
            Mesh->TickAnimation(Dt,false);
            Mesh->RefreshBoneTransforms();
        };
        for(int32 I=0;I<48;++I) Tick(Zero,Fwd);
        auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
        if(!TestNotNull(TEXT("Motion animation"),Anim)) return false;
        const auto& M=Anim->GetLocomotionProxy().Momentum;
        TestTrue(TEXT("Profile selected for equipped mesh"),M.Source.Get()==Mesh && M.LeanScale==Style.Lean);
        double Gap=0.,Aim=0.;
        auto CheckHands=[&](){
            const auto R=Bone("hand_r"),L=Bone("hand_l");
            const FQuat Gun=R.GetRotation()*ArenaGripPose::WeaponInHandRotation(ArenaGripPose::Classify(Form));
            Aim=FMath::Max(Aim,(Gun.GetAxisX()-FVector::UnitY()).Size());
            const auto Front=R.TransformPosition(ArenaGripPose::HandPalmLocalOffset())+
                Gun.RotateVector((Points->Front-Points->Rear)*ArenaGripPose::HeldScale);
            Gap=FMath::Max(Gap,(Front-L.TransformPosition(ArenaGripPose::SupportPalmLocalOffset())).Size());
        };
        for(int32 I=0;I<90;++I){
            Host->AddActorWorldOffset(Right*(600.*Dt));
            Tick(Right*600.,Fwd);
            CheckHands();
            if(I>=45){
                const FVector ToeL=Bone(Ball[0]).GetLocation(),ToeR=Bone(Ball[1]).GetLocation();
                const FVector Lower=ToeL.Z<ToeR.Z?ToeL:ToeR;
                if(Lower.Z<4. && Lower.Size2D()<25.) break;
            }
        }
        MinBank=FMath::Min(MinBank,FMath::Abs(M.Tilt.Y));
        MaxBank=FMath::Max(MaxBank,FMath::Abs(M.Tilt.Y));
        const FVector Previous[]={Mesh->GetBoneLocation(Ball[0]),Mesh->GetBoneLocation(Ball[1])};
        double Drift=0.;
        for(int32 I=0;I<5;++I){
            Tick(Zero,Fwd);
            CheckHands();
            if(!TestTrue(TEXT("Planted support while stopping"),M.Contact!=INDEX_NONE && M.Plant>.95f)) return false;
            Drift=FMath::Max(Drift,(Mesh->GetBoneLocation(Ball[M.Contact])-Previous[M.Contact]).Size2D());
        }
        TestTrue(TEXT("Braking compresses the stance"),M.Sink>2.f);
        TestTrue(TEXT("Support toe stays planted through braking"),Drift<2.);
        for(int32 I=1;I<=20;++I){
            Tick(Zero,FRotator(0,3.*I,0).Vector());
            CheckHands();
        }
        TestTrue(TEXT("Both palms retain the rifle and preserve aim"),Gap<1. && Aim<.009);
        for(int32 I=0;I<90;++I) Tick(Zero,FRotator(0,60,0).Vector());
        TestTrue(TEXT("No idle residual"),M.Contact==INDEX_NONE && M.Tilt.IsZero() && M.Look==0.f && M.Sink==0.f);
        AddInfo(FString::Printf(TEXT("MOMENTUM mesh=%s stopDrift=%.3fcm palmGap=%.3fcm aimVectorError=%.5f"),
            *Style.Mesh.ToString(),Drift,Gap,Aim));
    }
    TestTrue(TEXT("Roster banks differ subtly at identical speed"),MaxBank-MinBank>.2 && MaxBank-MinBank<1.5);
    return !HasAnyErrors();
}
#endif
