#include "ArenaReaction.h"
#include "ArenaGripPose.h"
#include "Core/ArenaRules.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

namespace ArenaRecoil
{
// Angular limits in degrees, separate from client interpolation and weapon kick.
constexpr float LocalLifetime = 2.15f;
constexpr float MinorLifetime = .72f;
constexpr float ShoulderLimit = 28.f, ElbowLimit = 32.f, HipLimit = 20.f, ShinLimit = 30.f;
constexpr float TorsoLimit = 30.f, FlinchLimit = 24.f, NeckLimit = 32.f;
constexpr float SpringHz = 1.95f;
constexpr float KickRate = 26.f; // impulse per unit, sized for underdamped ~90 ms snap / ~360 ms recovery

static void Add(FArenaReaction::FJoint& J, FVector Drive, float Limit, float Age)
{
    // A delayed packet contributes only the residual response of the NEW hit.
    // Never advance the existing springs a second time.
    FVector A = FVector::ZeroVector;
    FVector V = Drive.GetClampedToMaxSize(1.) * (KickRate * Limit);
    if (Age > 0.f)
        FMath::SpringDamper(A, V, FVector::ZeroVector, FVector::ZeroVector, Age, SpringHz, 1.f);
    J.Angle = (J.Angle + A).GetClampedToMaxSize(Limit);
    J.Speed = (J.Speed + V).GetClampedToMaxSize(Limit * KickRate);
}

static void Settle(FArenaReaction::FJoint& J, float Limit, float Dt, float Frequency, float Damping)
{
    FMath::SpringDamper(J.Angle, J.Speed, FVector::ZeroVector, FVector::ZeroVector, Dt, Frequency, Damping);
    J.Angle = J.Angle.GetClampedToMaxSize(Limit);
    // At a hard limit discard only the outward angular velocity.
    const double SpeedOut = FVector::DotProduct(J.Angle, J.Speed);
    if (J.Angle.SizeSquared() >= Limit*Limit-.001 && SpeedOut > 0.)
        J.Speed -= J.Angle * (SpeedOut / J.Angle.SizeSquared());
}

static void Approach(float& Weight, float& Rate, float& Timer, float Dt, float Attack, float Release)
{
    const float On = FMath::Min(Dt, Timer);
    FMath::SpringDamper(Weight, Rate, 1.f, 0.f, On, Attack, 1.f);
    Timer -= On;
    FMath::SpringDamper(Weight, Rate, 0.f, 0.f, Dt-On, Release, 1.f);
    Weight = FMath::Clamp(Weight, 0.f, 1.f);
}

static const FName Clavicle[] = {TEXT("clavicle_l"),TEXT("clavicle_r")};
static const FName Arm[] = {TEXT("upperarm_l"),TEXT("upperarm_r")};
static const FName Forearm[] = {TEXT("lowerarm_l"),TEXT("lowerarm_r")};
static const FName Hand[] = {TEXT("hand_l"),TEXT("hand_r")};
static const FName Thigh[] = {TEXT("thigh_l"),TEXT("thigh_r")};
static const FName Calf[] = {TEXT("calf_l"),TEXT("calf_r")};
static const FName Ankle[] = {TEXT("foot_l"),TEXT("foot_r")};
static const FName Toe[] = {TEXT("ball_l"),TEXT("ball_r")};
}

void FArenaReaction::Strike(FName Bone, FVector Offset, FVector Direction, float Strength, bool FullBody,
    bool bPlanted, bool bGrounded, float Age, float Variation, uint8 Style, bool bCombat)
{
    using namespace ArenaRecoil;
    const float Duration = FullBody ? LocalLifetime : MinorLifetime;
    if (Bone.IsNone() || !FMath::IsFinite(Strength) || Strength <= 0.f ||
        !FMath::IsFinite(Age) || Age < 0.f || Age >= Duration || Offset.ContainsNaN() ||
        Direction.ContainsNaN() || !Direction.Normalize()) return;
    if (Active() && FullBody != bFullBody) *this = {};
    bFullBody = FullBody;
    Remaining = FMath::Max(Remaining, Duration - Age);
    Strength = FMath::Min(Strength, 1.f);
    Variation = bFullBody && FMath::IsFinite(Variation) ? FMath::Clamp(Variation,-1.f,1.f) : 0.f;
    // Manny skeleton faces +Y. Its anatomical right is -X.
    const int32 I = Bone == Arm[1] || Bone == Forearm[1] || Bone == Clavicle[1] ||
        Bone == Hand[1] || Bone == Thigh[1] || Bone == Calf[1] || Bone == Ankle[1] || Bone == Toe[1] ? 1 : 0;
    const float Side = I ? 1.f : -1.f;
    const uint8 Upper = (Style / 3) % 3;
    const bool DistalArm = Bone == Forearm[I] || Bone == Hand[I];
    const bool IsArm = DistalArm || Bone == Arm[I] || Bone == Clavicle[I];
    const bool DistalLeg = Bone == Calf[I] || Bone == Ankle[I] || Bone == Toe[I];
    const bool IsLeg = DistalLeg || Bone == Thigh[I];
    // Vary the impulse, never the gameplay strength or the support decision.
    // Even a small hit interrupts the stance. Keep the original severity for
    // choosing a brace vs. drop, independently of the visible recoil floor.
    const bool Combat = bFullBody && bCombat;
    const float Drive = Combat ? .68f+.32f*Strength : Strength;
    const FVector Force = Direction * (Drive*(1.f+.065f*Variation));
    if (Combat)
    {
        // A short, fast displacement makes separate rounds readable during
        // the slower guard or stumble. Add velocity rather than restarting
        // the pose. Simultaneous pellets saturate the same impulse budget.
        // Airborne and sprinting players are the common case in arena
        // modes. They still jolt, without the planted sink.
        const double Away = IsArm || IsLeg ? Side :
            FMath::Abs(Offset.X)>2. ? -FMath::Sign(Offset.X) : (Variation>=0.f ? 1. : -1.);
        const FVector Kick(Direction.X+Away*(IsLeg?.72:.39),Direction.Y,
            bGrounded ? -(IsLeg?.85:.58)+Direction.Z*.23 : Direction.Z*.3);
        TravelRate=(TravelRate+Kick.GetSafeNormal()*((bGrounded?660.:540.)*Drive)).GetClampedToMaxSize(780.);
    }
    // Contact torque plus the transmitted force at each parent joint. Short
    // moment arms still push the chain when a ray hits a joint head-on.
    const FVector Torque = (Offset.GetClampedToMaxSize(32.) ^ Force) / 32.;
    const FVector Swing = (FVector(0,0,-1) ^ Force) + Torque*.55;
    const FVector Twist = (FVector(IsArm || IsLeg ? -Side*.75f : 0.f, 0, IsLeg ? -.6f : .85f) ^ Force) + Torque*.4;
    if (bFullBody) Add(Torso, Twist*(Combat ? (IsLeg?.95:1.32) : (IsLeg?.45:.9)), TorsoLimit, Age);
    if (bFullBody && Bone == TEXT("head"))
        Add(Neck, Swing*1.65 + Torque*.55, NeckLimit, Age);
    if (IsLeg)
    {
        if (Combat) Add(Flinch, FVector(-.55, Side*.5, -Side*.45)*Drive, FlinchLimit, Age);
        const FVector2D HorizDir(Direction.X, Direction.Y);
        ImpactDir2D = !HorizDir.IsNearlyZero(1e-3) ? HorizDir.GetSafeNormal() : FVector2D(0., -1.);
        const float Load = bPlanted && bGrounded ? .45f : 1.f;
        Add(Hip[I], Swing*Load*(DistalLeg ? .55 : 1.), HipLimit, Age);
        Add(Shin[I], (Swing*.7 + Torque*.3)*Load*(DistalLeg ? 1. : .4), ShinLimit, Age);
        if (bFullBody && bGrounded)
        {
            // Do not flip the supporting leg underneath a recovering player.
            if (KneeSide == 0 || (Knee < .01f && Step < .01f && Brace < .01f &&
                Hold <= 0.f && BraceHold <= 0.f && StepHold <= 0.f))
            {
                KneeSide = I ? 1 : -1;
                RecoveryBias = Variation;
            }
            if (bPlanted && Strength >= .8f)
            {
                // Never swap the foot targets or the bracing hand half way
                // through the fall. A second round can still interrupt a rise.
                if (Hold <= 0.f && Knee < .01f)
                {
                    Stance = Style % 3;
                    UpperStyle = Upper;
                }
                const float Dwell = Stance==0 ? .85f : Stance==1 ? .55f : .35f;
                Hold = FMath::Max(Hold, Dwell+.15f*RecoveryBias);
            }
            else if (bPlanted && Strength >= .5f) BraceHold = FMath::Max(BraceHold, .34f);
            else StepHold = FMath::Max(StepHold, .28f);
        }
    }
    else
    {
        if (bFullBody)
        {
            // The initial joint torque follows the shot. A slower response
            // then protects the chest, rolls a shoulder, or turns away.
            const double Near = IsArm ? Side : FMath::Abs(Offset.X)>2. ?
                -FMath::Sign(Offset.X) : (Variation>=0.f ? 1. : -1.);
            FVector Follow = Upper==0 ? FVector(-.76,Near*.23,-Near*.18) :
                Upper==1 ? FVector(-.25,-Near*.46,Near*.95) :
                           FVector(.25,Near*.93,-Near*.56);
            // A protective tuck must not cancel the initial impact. Retain
            // the shoulder roll and most of the perpendicular motion.
            if(Combat){
                const FVector Axis=Twist.GetSafeNormal();
                Follow-=Axis*(.8*FMath::Min(0.,Follow|Axis));
                Follow.Z+=Near*(Upper==1?.12:-.22);
            }
            Add(Flinch,Follow*Drive,FlinchLimit,Age);
        }
        if (IsArm)
        {
            if (bFullBody)
            {
                // Add lateral abduction/lift and outward shoulder twist on front-facing
                // arm hits so the response reads from the shooter's head-on perspective
                // instead of collapsing purely along shot-ray depth.
                const float Front = float(FMath::Clamp(FMath::Abs(Direction.Y), 0., 1.));
                const float FrontSign = Direction.Y <= 0. ? 1.f : -1.f;
                const FVector Readable = FVector(0., Side * .72, Side * .58) * (Front * FrontSign * Drive);
                const double Cap = FMath::Min(1., FMath::Max(double(Drive), Swing.Size()));
                const FVector ShoulderDrive = (Swing + Readable).GetClampedToMaxSize(Cap) * (DistalArm ? .65 : 1.);
                Add(Shoulder[I], ShoulderDrive, ShoulderLimit, Age);
                Add(Elbow[I], (Swing*.65 + Torque*.55)*(DistalArm ? 1. : .4), ElbowLimit, Age);
                if (Guard[I]<.06f) GuardStyle[I]=Upper;
                GuardSpeed[I] = FMath::Min(34.f, GuardSpeed[I]+Drive*(DistalArm ? 34.f : 24.f)*(1.f-.06f*Variation));
                Add(Shoulder[1-I], -ShoulderDrive*.26, ShoulderLimit, Age);
            }
            else
            {
                Add(Shoulder[I], Swing*(DistalArm ? .65 : 1.), ShoulderLimit, Age);
                Add(Elbow[I], (Swing*.65 + Torque*.55)*(DistalArm ? 1. : .4), ElbowLimit, Age);
            }
        }
        else
        {
            // The shoulder closer to the impact recoils first. Preserve the
            // symmetric response to a centered shot and the minor pose budget.
            const double Bias = bFullBody ? FMath::Clamp(Offset.X/28.,-1.,1.)*.21+.04*Variation : 0.;
            for (int32 J = 0; J < 2; ++J)
                Add(Shoulder[J], Twist*(.85+(J ? -Bias : Bias)), ShoulderLimit, Age);
        }
    }
    if (bFullBody && bGrounded && Knee > .25f && Strength >= .75f)
    {
        CollapseHold = FMath::Max(CollapseHold, Stance==0 ? .65f : .45f);
        if (Hold < .35f)
            Hold = FMath::Max(Stance==0 ? .65f : .45f, Hold);
    }
}

void FArenaReaction::LoadStride(bool Right,float Strength)
{
    // Signed load, with recovery continuing through another strike.
    StumbleRate=FMath::Clamp(StumbleRate+(Right?1.f:-1.f)*Strength*27.f,-30.f,30.f);
}

void FArenaReaction::Advance(float Dt, bool bGrounded, bool bRunning)
{
    using namespace ArenaRecoil;
    if (!Active() || !FMath::IsFinite(Dt) || Dt <= 0.f) return;
    if (Dt >= Remaining)
    {
        const float R = Resistance, D = Damping;
        *this = {};
        Resistance = R;
        Damping = D;
        return;
    }
    Remaining -= Dt;
    // A player can sprint straight out of a hit. Release the floor hold
    // rapidly to avoid sliding a planted knee across the map.
    if (bRunning)
    {
        if(KneeSide && (Hold>0.f || BraceHold>0.f || CollapseHold>0.f)){
            LoadStride(KneeSide>0,FMath::Max(Knee,Brace));
            StepHold=FMath::Max(StepHold,.18f);
        }
        Hold = BraceHold = CollapseHold = 0.f;
    }
    if (!bGrounded)
    {
        Hold = StepHold = BraceHold = CollapseHold = 0.f;
        const float AirDecay = 8.5f * Dt;
        Knee = FMath::Max(0.f, Knee - AirDecay);
        Brace = FMath::Max(0.f, Brace - AirDecay);
        Step = FMath::Max(0.f, Step - AirDecay);
        Collapse = FMath::Max(0.f, Collapse - AirDecay);
        Push = FMath::Max(0.f, Push - AirDecay);
        KneeRate = BraceRate = StepRate = CollapseRate = PushRate = 0.f;
        Stumble = 0.f;
        StumbleRate = 0.f;
        if (Knee <= 0.f && Brace <= 0.f && Step <= 0.f && Collapse <= 0.f)
        {
            RecoveryBias = 0.f;
            KneeSide = 0;
            Stance = UpperStyle = 0;
        }
    }
    const float Freq = SpringHz * FMath::Clamp(Resistance, .7f, 1.6f);
    const float Ratio = FMath::Clamp(Damping, .45f, 1.4f);
    while (Dt > 0.f)
    {
        const float H = FMath::Min(1.f/60.f, Dt);
        Dt -= H;
        FMath::SpringDamper(Stumble,StumbleRate,0.f,0.f,H,1.45f,.82f);
        Stumble=FMath::Clamp(Stumble,-1.f,1.f);
        FMath::SpringDamper(Travel,TravelRate,FVector::ZeroVector,FVector::ZeroVector,H,2.25f,.68f);
        Travel=Travel.GetClampedToMaxSize(22.);
        Settle(Torso, TorsoLimit, H, Freq, Ratio);
        Settle(Neck, NeckLimit, H, Freq*1.15f, Ratio);
        Settle(Flinch, FlinchLimit, H, Freq*.63f, Ratio);
        for (int32 I=0; I<2; ++I)
        {
            Settle(Shoulder[I], ShoulderLimit, H, Freq, Ratio);
            Settle(Elbow[I], ElbowLimit, H, bFullBody ? Freq*.89f : Freq, Ratio);
            Settle(Hip[I], HipLimit, H, Freq, Ratio);
            Settle(Shin[I], ShinLimit, H, Freq, Ratio);
            const float ReturnHz = GuardStyle[I]==0 ? 1.85f : GuardStyle[I]==1 ? 2.25f : 1.65f;
            FMath::SpringDamper(Guard[I], GuardSpeed[I], 0.f, 0.f, H, ReturnHz, 1.f);
            Guard[I] = FMath::Clamp(Guard[I], 0.f, 1.f);
        }
        // Start shifting the load just before rising. Split at the timer
        // boundary so a late replay follows the same path as live updates.
        if (KneeSide)
        {
            const float Wait = bRunning || Knee<.02f ? H : FMath::Clamp(Hold-.08f,0.f,H);
            FMath::SpringDamper(Push, PushRate, 0.f, 0.f, Wait, 4.f, 1.f);
            FMath::SpringDamper(Push, PushRate, 1.f, 0.f, H-Wait, 4.f, 1.f);
        }
        const float Attack = Stance==0 ? 4.2f : Stance==1 ? 4.5f : 4.8f;
        const float Rise = Stance==0 ? 1.95f : Stance==1 ? 2.25f : 2.65f;
        Approach(Knee, KneeRate, Hold, H, Attack, bRunning ? 4.8f : Rise-.12f*RecoveryBias);
        Approach(Brace, BraceRate, BraceHold, H, 3.6f, 2.2f);
        Approach(Step, StepRate, StepHold, H, 4.2f, 2.5f);
        Approach(Collapse, CollapseRate, CollapseHold, H, 3.4f, bRunning ? 4.8f : 2.4f);
    }
}

void FArenaReaction::SampleGround(USkeletalMeshComponent* Mesh)
{
    if (!bFullBody || !KneeSide || Knee+Brace+Step <= .0001f || !Mesh || !Mesh->GetWorld()) return;
    check(IsInGameThread());
    const FTransform Base = Mesh->GetComponentTransform();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ReactionSupport), false, Mesh->GetOwner());
    auto Probe = [&](double X, double Y)
    {
        FFloor Result;
        FHitResult Hit;
        FCollisionObjectQueryParams ObjParams;
        ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
        ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
        if (Mesh->GetWorld()->LineTraceSingleByObjectType(Hit, Base.TransformPosition({X,Y,32.}),
            Base.TransformPosition({X,Y,-32.}), ObjParams, Params) && !Hit.bStartPenetrating &&
            Hit.ImpactNormal.Z > .73 && Hit.GetComponent() && !Hit.GetComponent()->IsSimulatingPhysics())
        {
            Result.Height = FMath::Clamp(Base.InverseTransformPosition(Hit.ImpactPoint).Z,-20.,20.);
            Result.Normal = Base.InverseTransformVectorNoScale(Hit.ImpactNormal).GetSafeNormal();
        }
        return Result;
    };
    const int32 Down = KneeSide > 0 ? 1 : 0;
    if (Stance==1 || Stance==2)
    {
        for (int32 I=0; I<2; ++I)
        {
            const FVector At = StandingFoot(I==Down);
            Feet[I] = Probe(At.X,At.Y);
        }
        return;
    }
    Patella = Probe(-KneeSide*12., 6.);
    Feet[Down] = Probe(-KneeSide*12., -36.);
    Feet[1-Down] = Probe(KneeSide*12., 40.);
}

namespace ArenaRecoil
{
struct FChain
{
    FCompactPoseBoneIndex A, B, C;
    FTransform Upper, Lower, End;
};

static FQuat Rotation(const FVector& Degrees)
{
    const double Angle = Degrees.Size();
    return Angle > .0001 ? FQuat(Degrees/Angle, FMath::DegreesToRadians(Angle)) : FQuat::Identity;
}

// Work in component space. Keep segment lengths intact and rotate the pole
// continuously away from the incoming animation's elbow or knee plane.
static FVector Solve(FCSPose<FCompactPose>& CS, FChain Chain, FVector Shift, FVector Goal,
    FVector Pole, double Alpha, FQuat TipRotation)
{
    const FVector A0 = Chain.Upper.GetLocation(), B0 = Chain.Lower.GetLocation(), C0 = Chain.End.GetLocation();
    const double U = (B0-A0).Size(), L = (C0-B0).Size();
    if (U < 1. || L < 1.) return B0;
    const FVector Root = A0 + Shift;
    const FVector Span = Goal - Root;
    const FVector Axis = Span.GetSafeNormal();
    if (Axis.IsNearlyZero()) return B0;
    const double Reach = FMath::Clamp(Span.Size(), FMath::Abs(U-L)+.2, U+L-.01);
    const double Along = (U*U + Reach*Reach - L*L)/(2.*Reach);
    const double Bend = FMath::Sqrt(FMath::Max(0., U*U-Along*Along));
    const FVector Plane = FVector::VectorPlaneProject(B0-A0, (C0-A0).GetSafeNormal()).GetSafeNormal();
    FVector Across = FVector::VectorPlaneProject(FMath::Lerp(Plane, Pole.GetSafeNormal(), Alpha), Axis);
    if (!Across.Normalize()) Across = FVector::VectorPlaneProject(FVector::UnitY(),Axis).GetSafeNormal();
    if (Across.IsNearlyZero()) Across = FVector::UnitX();
    const FVector Hinge = Root + Axis*Along + Across*Bend;
    const FVector Tip = Root + Axis*Reach;
    const FQuat UpperTurn = FQuat::FindBetweenVectors(B0-A0, Hinge-Root);
    const FQuat LowerTurn = FQuat::FindBetweenVectors(UpperTurn.RotateVector(C0-B0), Tip-Hinge)*UpperTurn;
    Chain.Upper.SetLocation(Root);
    Chain.Lower.SetLocation(Hinge);
    Chain.End.SetLocation(Tip);
    Chain.Upper.SetRotation((UpperTurn*Chain.Upper.GetRotation()).GetNormalized());
    Chain.Lower.SetRotation((LowerTurn*Chain.Lower.GetRotation()).GetNormalized());
    Chain.End.SetRotation(TipRotation.GetNormalized());
    CS.SetComponentSpaceTransform(Chain.A, Chain.Upper);
    CS.SetComponentSpaceTransform(Chain.B, Chain.Lower);
    CS.SetComponentSpaceTransform(Chain.C, Chain.End);
    return Hinge;
}
}

float FArenaInjuryPose::FChannel::Weight(float Duration) const
{
    if (Age<0.f || Age>=Duration || Strength<=0.f) return 0.f;
    // Let the abrupt recoil lead, then hand off to a slower protective pose.
    return Strength*FMath::SmoothStep(0.f,.32f,Age)*
        (1.f-FMath::SmoothStep(Duration*.38f,Duration,Age));
}

void FArenaInjuryPose::Sync(const FArenaInjury& M,double Now)
{
    if (!FMath::IsFinite(Now)) { *this={}; return; }
    Time=Now;
    auto Read=[Now](float At,uint8 Severity)->FChannel{
        if (!Severity || !FMath::IsFinite(At) || Now<At-.25) return {};
        return {float(FMath::Max(0.,Now-At)),FMath::Min(1.f,Severity*.01f)};
    };
    Limb=Read(M.LegAt,M.LegSeverity);
    Shoulder=Read(M.ArmAt,M.ArmSeverity);
    Chest=Read(M.DistressAt,M.DistressSeverity);
    FootSide=M.LegSide==0?-1.f:1.f;
    HandSide=M.ArmSide==0?-1.f:1.f;
    if (!M.LegSeverity) Leg=LegBias=0.f;
    if (!M.ArmSeverity) Arm=ArmBias=0.f;
    if (!M.DistressSeverity) Distress=Breath=0.f;
}

void FArenaInjuryPose::Advance(float Dt)
{
    if (!FMath::IsFinite(Dt) || Dt<=0.f) return;
    // Snapshot bots may only receive updates on contact, so age locally too.
    Time+=Dt;
    const float Alpha=1.f-FMath::Exp(-16.f*Dt);
    auto Evolve=[&](FChannel& C,float& Value,float Lifetime){
        C.Age+=Dt;
        Value=FMath::Lerp(Value,C.Weight(Lifetime),Alpha);
        if (C.Age>=Lifetime) Value=0.f;
    };
    Evolve(Limb,Leg,6.f);
    Evolve(Shoulder,Arm,5.f);
    Evolve(Chest,Distress,8.f);
    LegBias=FMath::Lerp(LegBias,FootSide,Alpha);
    ArmBias=FMath::Lerp(ArmBias,HandSide,Alpha);
    // Continuous server-clock phase across hits. Shorter inhale than exhale.
    const double Phase=Time*UE_TWO_PI*.62;
    Breath=Distress*float(FMath::Sin(Phase)+.19*FMath::Sin(2.*Phase));
}

void FArenaInjuryPose::Apply(FCompactPose& Pose,double GroundSpeed,bool Grounded,float Load) const
{
    using namespace ArenaRecoil;
    if (!Active()) return;
    const FBoneContainer& Bones=Pose.GetBoneContainer();
    if (!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;
    const auto& Skeleton=Bones.GetSkeletonAsset()->GetReferenceSkeleton();
    auto Find=[&](FName Bone){
        const int32 Id=Skeleton.FindBoneIndex(Bone);
        return Id==INDEX_NONE?FCompactPoseBoneIndex(INDEX_NONE):Bones.GetCompactPoseIndexFromSkeletonIndex(Id);
    };
    FCSPose<FCompactPose> CS;
    CS.InitPose(Pose);
    const double Free=1.-FMath::SmoothStep(.01,.65,double(Load));
    const double Gait=Grounded?Leg*Free*FMath::SmoothStep(35.,245.,GroundSpeed):0.;
    double Roll=0.;
    if (Gait>.0001 && FMath::Abs(LegBias)>.01f)
    {
        // Read actual toe separation after locomotion blending and slope IK.
        // Keep the supporting boot fixed while the sore side unloads early.
        const int32 Hurt=LegBias>0.f?1:0;
        const auto Hip=Find("pelvis");
        FChain Legs[2];
        double Height[2];
        for (int32 I=0;I<2;++I)
        {
            FChain& L=Legs[I];
            L.A=Find(Thigh[I]); L.B=Find(Calf[I]); L.C=Find(Ankle[I]);
            const auto Ball=Find(Toe[I]);
            if (!Hip.IsValid() || !L.A.IsValid() || !L.B.IsValid() || !L.C.IsValid() || !Ball.IsValid()) return;
            L.Upper=CS.GetComponentSpaceTransform(L.A);
            L.Lower=CS.GetComponentSpaceTransform(L.B);
            L.End=CS.GetComponentSpaceTransform(L.C);
            Height[I]=L.End.TransformPosition(Pose[Ball].GetLocation()).Z;
        }
        const double Contact=FMath::SmoothStep(-3.,10.,Height[1-Hurt]-Height[Hurt]);
        const double Swing=FMath::SmoothStep(4.,17.,Height[Hurt]-Height[1-Hurt]);
        const double Weight=Gait*FMath::Abs(LegBias);
        const FVector Shift(LegBias*Gait*(1.+2.3*Contact),-.8*Weight,-Weight*(.7+3.3*Contact));
        auto Center=CS.GetComponentSpaceTransform(Hip);
        Center.AddToTranslation(Shift);
        CS.SetComponentSpaceTransform(Hip,Center);
        for (int32 I=0;I<2;++I)
        {
            const FChain& L=Legs[I];
            FVector Goal=L.End.GetLocation();
            if (I==Hurt){
                const FVector Back=L.Upper.GetLocation()-Goal;
                Goal+=FVector(Back.X*.16,Back.Y*.16,3.8)*Swing*Weight;
            }
            Solve(CS,L,Shift,Goal,FVector::UnitY(),0.,L.End.GetRotation());
        }
        Roll=Gait*LegBias*(1.5+4.*Contact);
    }
    // Rotate above the hips as one chain so the two grip sockets and weapon
    // stay together. Tilt back at the neck to keep the head tracking the aim.
    auto Rotate=[&](FName Bone,FVector Degrees){
        const auto Id=Find(Bone);
        if(!Id.IsValid()) return;
        auto Part=CS.GetComponentSpaceTransform(Id);
        Part.SetRotation((Rotation(Degrees)*Part.GetRotation()).GetNormalized());
        CS.SetComponentSpaceTransform(Id,Part);
    };
    const double Guard=Arm*ArmBias*Free;
    const FVector Curl((-5.4*Distress+1.65*Breath)*Free,Roll-Guard*3.6,Guard*5.8);
    Rotate("spine_01",Curl*.4);
    Rotate("spine_03",Curl*.6);
    Rotate("neck_01",Curl*-.46);
    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS),Pose);
}

void FArenaReaction::Apply(FCompactPose& Pose, bool bArmed, double GroundShift) const
{
    using namespace ArenaRecoil;
    if (!Active()) return;
    const FBoneContainer& Bones = Pose.GetBoneContainer();
    if (!Bones.IsValid() || !Bones.GetSkeletonAsset()) return;
    const auto& Skeleton = Bones.GetSkeletonAsset()->GetReferenceSkeleton();
    auto Index = [&](FName Bone)
    {
        const int32 Id = Skeleton.FindBoneIndex(Bone);
        return Id == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.GetCompactPoseIndexFromSkeletonIndex(Id);
    };
    FCSPose<FCompactPose> CS;
    CS.InitPose(Pose);
    auto Rotate = [&](FName Name, FVector Vector)
    {
        if (Vector.IsNearlyZero(.0001)) return;
        const auto Id = Index(Name);
        if (!Id.IsValid()) return;
        auto X = CS.GetComponentSpaceTransform(Id);
        X.SetRotation((Rotation(Vector) * X.GetRotation()).GetNormalized());
        CS.SetComponentSpaceTransform(Id, X);
    };
    // The low-amplitude control pose has a fixed angular budget. Apply in
    // parent-to-child order, with no pelvis, spine or head adjustment.
    if (!bFullBody)
    {
        for (int32 I = 0; I < 2; ++I)
        {
            Rotate(Arm[I], Shoulder[I].Angle*(.96/ShoulderLimit));
            Rotate(Forearm[I], Elbow[I].Angle*(1.38/ElbowLimit));
            Rotate(Thigh[I], Hip[I].Angle*(.8/HipLimit));
            Rotate(Calf[I], Shin[I].Angle*(.92/ShinLimit));
        }
        FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose);
        return;
    }

    auto Chain = [&](FName Root, FName Joint, FName Tip, FChain& Out)
    {
        Out.A = Index(Root);
        Out.B = Index(Joint);
        Out.C = Index(Tip);
        if (!Out.A.IsValid() || !Out.B.IsValid() || !Out.C.IsValid()) return false;
        Out.Upper = CS.GetComponentSpaceTransform(Out.A);
        Out.Lower = CS.GetComponentSpaceTransform(Out.B);
        Out.End = CS.GetComponentSpaceTransform(Out.C);
        return true;
    };

    const int32 Down = KneeSide > 0 ? 1 : 0;
    const double Drop = Knee, Catch = Brace*(1.-Drop), Move = Step*(1.-Drop)*(1.-Catch);
    // Blend out at both limits so the fully planted contacts and the
    // recovered locomotion pose remain exact on every skeleton.
    const double Transfer = 4.*Drop*(1.-Drop)*Push;
    const double Support = Drop + Catch + Move;
    FVector FrontKnee = FVector::ZeroVector;
    const bool Supported=KneeSide && Support>.0001;
    if (Supported || !Travel.IsNearlyZero(.005))
    {
        const auto Pelvis = Index(TEXT("pelvis"));
        FChain Legs[2];
        if (!Pelvis.IsValid() || !Chain(Thigh[0],Calf[0],Ankle[0],Legs[0]) ||
            !Chain(Thigh[1],Calf[1],Ankle[1],Legs[1])) return;
        auto Hips = CS.GetComponentSpaceTransform(Pelvis);
        const FVector A = Legs[Down].Upper.GetLocation(), B = Legs[Down].Lower.GetLocation();
        const double U = (A-B).Size(), L = (B-Legs[Down].End.GetLocation()).Size();
        if (U < 1. || L < 1.) return;
        const bool Lunge = Stance==1, Lateral = Stance==2, Standing = Lunge || Lateral;
        const FVector KneePoint(-KneeSide*12.,6.,Patella.Height+7.);
        FVector DropShift, ForwardLoad;
        if (Standing)
        {
            // The uninjured leg takes the load, with the hurt leg either
            // reaching back to brake the fall or trailing a sideways catch.
            // Blend to the target height above the new supports, removing
            // the original downhill correction in proportion to the load.
            const double Ground = FMath::Clamp((Feet[0].Height+Feet[1].Height)*.5,-4.,3.)-GroundShift;
            const double Sink = Lunge ? 31.+1.5*RecoveryBias : 18.+RecoveryBias;
            DropShift = FVector(KneeSide*(Lunge ? 8. : 15.)-Hips.GetLocation().X,
                (Lunge ? -11. : -3.)-Hips.GetLocation().Y,Ground-Sink-3.*Collapse);
            ForwardLoad = Lunge ? FVector(KneeSide*4.,10.,-1.) : FVector(KneeSide*6.,3.,-.5);
        }
        else
        {
            // The trailing knee is seven cm above its support. Back-solve the
            // hip height and rear ankle reach for this mesh's actual proportions.
            const FVector Offset(KneeSide*2.-Hips.GetLocation().X, -7.-Collapse*13.-Hips.GetLocation().Y, 0.);
            const double Rise = FMath::Sqrt(FMath::Max(1., U*U-(A+Offset-KneePoint).SizeSquared2D()));
            DropShift = FVector(Offset.X,Offset.Y,KneePoint.Z+Rise-A.Z);
            ForwardLoad = FVector(KneeSide*(4.5+.65*RecoveryBias),8.+1.5*RecoveryBias,-1.);
        }
        // Apply directional horizontal shift only on standing lunges/slips; shifting
        // pelvis horizontally off KneePoint on a kneeling plant drives Chaos depenetration bounce.
        const FVector DirShift = Standing ? FVector(ImpactDir2D.X * 6., ImpactDir2D.Y * 6., 0.) : FVector::ZeroVector;
        const FVector Shift = (DropShift + DirShift)*Drop + ForwardLoad*Transfer + Travel*(1.-Drop) +
            FVector(9.*Stumble,4.*FMath::Abs(Stumble),-13.*FMath::Abs(Stumble))*(1.-Drop) +
            FVector(KneeSide*4.,-4.,-15.)*Catch + FVector(KneeSide*4.,4.,-4.)*Move;
        Hips.AddToTranslation(Shift);
        CS.SetComponentSpaceTransform(Pelvis,Hips);
        for (int32 I=0; I<2; ++I)
        {
            const bool Rear = I == Down;
            const auto& Leg = Legs[I];
            const FVector Start = Leg.End.GetLocation();
            const FQuat Initial = Leg.End.GetRotation();
            const FVector N = Feet[I].Normal;
            const double Outward = Rear ? -KneeSide : KneeSide;
            const FVector Probe = Standing ? StandingFoot(Rear) : FVector(Outward*12.,Rear ? -36. : 40.,0.);
            FVector Target(Probe.X,Probe.Y,Feet[I].Height+12.);
            FQuat Turn = FQuat::FindBetweenNormals(FVector::UnitZ(), N);
            const auto Ball = Index(Toe[I]);
            if (Supported && Ball.IsValid())
            {
                const FVector Tip = Leg.End.TransformVector(Pose[Ball].GetLocation());
                // Lunge onto the ball of the trailing foot. Both feet stay
                // flatter in the wide stance, toes tracking the knee planes.
                FVector Facing = Rear ? FVector(0.,.31,-.95) : FVector(0.,.84,-.54);
                if (Standing)
                    Facing = Lunge && Rear ? FVector(Outward*.13,.64,-.76) :
                        FVector(Outward*(Lateral ? .34 : .12),.82,-.55);
                const FVector Desired = Turn.RotateVector(Facing);
                Turn = FQuat::FindBetweenVectors(Tip, Desired);
                Target.Z = Feet[I].Height + (1.25-(N|Turn.RotateVector(Tip))) / N.Z;
            }
            if (Rear && !Standing)
            {
                Target.X = KneePoint.X;
                Target.Y = KneePoint.Y - FMath::Sqrt(FMath::Max(1., L*L-FMath::Square(Target.Z-KneePoint.Z)));
            }
            // Bring the rear boot under the hips first. Keep the front toe on
            // the sampled support while the opposite knee starts to lift.
            double Plant = Rear ? Drop-.16*Transfer :
                FMath::Lerp(Drop,FMath::SmoothStep(0.,.68,Drop),double(Push));
            const bool Reaching = Lunge ? Rear : !Rear;
            if (Standing)
            {
                const double Landing = Reaching ? FMath::SmoothStep(0.,.83,Drop) : FMath::SmoothStep(.2,1.,Drop);
                const double Returning = Rear ? Drop-.64*Drop*(1.-Drop) : FMath::SmoothStep(0.,.68,Drop);
                Plant = FMath::Lerp(Landing,Returning,double(Push));
            }
            FVector Goal = FMath::Lerp(Start, Target, Plant);
            if (Rear)
            {
                Goal += FVector(-KneeSide*7.,17.,0.)*Move + FVector(-KneeSide*8.,-9.,0.)*Catch;
                Goal.Z += 7.*FMath::Sin(UE_DOUBLE_PI*Move);
            }
            const double Lift = Standing ? (Reaching ? 8. : 3.) : (Rear ? 6. : 8.);
            Goal.Z += Lift*FMath::Sin(UE_DOUBLE_PI*Plant);
            // Feed the two joint impulses into the IK target during transfer
            // of weight. A loaded leg has lower angular velocity. Once the knee
            // is supporting the body, keep that contact planted.
            const FVector Femur = Leg.Lower.GetLocation()-Leg.Upper.GetLocation();
            const FVector Tibia = Start-Leg.Lower.GetLocation();
            const FVector Delta = Rotation(Hip[I].Angle).RotateVector(Femur) - Femur +
                Rotation(Hip[I].Angle+Shin[I].Angle).RotateVector(Tibia) - Tibia;
            Goal += Delta.GetClampedToMaxSize(11.) * (1.-(Standing ? Plant : Drop));
            const FVector Pole = Standing ? FVector(Outward*(Lateral ? .54 : .18),1.,0.) :
                (Rear ? KneePoint - (Leg.Upper.GetLocation()+DropShift) : FVector::UnitY());
            const FQuat Boot = FQuat::Slerp(Initial, Turn*Initial, Plant);
            if (Supported && Ball.IsValid())
            {
                // Roll onto the rear toe without sweeping it through the
                // sampled ramp or tread as the ankle travels backwards.
                const FVector Sole = Goal + Boot.RotateVector(Pose[Ball].GetLocation());
                const FVector PlanePoint(Probe.X,Probe.Y,Feet[I].Height);
                const double Clearance = (Sole-PlanePoint)|N;
                Goal.Z += FMath::Clamp(.5-Clearance, 0., 22.) / N.Z;
            }
            const FVector Joint = Solve(CS, Leg, Shift, Goal, Pole, Drop, Boot);
            if (!Rear) FrontKnee = Joint;
        }
    }
    else
    {
        for (int32 I=0; I<2; ++I)
        {
            Rotate(Thigh[I], Hip[I].Angle);
            Rotate(Calf[I], Shin[I].Angle);
        }
    }

    // The chest can post over the lead knee, turn inward around a retained
    // grip, or lean away while the free arm counters the fall. These choices
    // are independent of the feet and persist through an interrupted rise.
    const bool Tuck = UpperStyle==1, Reach = UpperStyle==2;
    const double Loaded = Drop*(1.-.28*Collapse);
    const double Fold = Stance==0 ? 39. : Stance==1 ? 27. : 20.;
    const double Lean = (Tuck ? 11. : Reach ? 8. : 19.)*Drop + 13.*Catch + 6.*Move +
        Fold*Collapse + (Tuck ? 6. : 10.)*Transfer;
    const double Roll = (Tuck ? -7. : Reach ? 15. : 4.)*Loaded + Catch*6. + 4.*Transfer;
    const double Yaw = (Tuck ? 23. : Reach ? -14. : 0.)*Loaded + (5.+RecoveryBias)*Transfer;
    const FVector Trunk = Torso.Angle + FVector(-Lean,KneeSide*Roll,KneeSide*Yaw) +
        FVector(-14.*FMath::Abs(Stumble),16.*Stumble,-11.*Stumble)*(1.-Drop);
    Rotate(TEXT("spine_01"), Trunk*.56 + Flinch.Angle*.25);
    Rotate(TEXT("spine_03"), Trunk*.44 + Flinch.Angle*.75);
    // A partial head counter-turn keeps the eyes toward the fight. Apply
    // only to the character skeleton, never the player's aim or camera.
    Rotate(TEXT("neck_01"),FVector(Lean*.19,-KneeSide*Roll*.32,-KneeSide*Yaw*.48) -
        Flinch.Angle*.27 + Neck.Angle*.45);
    Rotate(TEXT("head"),Neck.Angle*.55);
    for (int32 I=0; I<2; ++I)
    {
        const double Side = I ? 1. : -1.;
        const double Lift = Guard[I], Balance = Guard[1-I]*(bArmed ? .27 : .6) +
            .48*Move + .25*Catch + (I==Down ? .36 : .08)*Transfer +
            FMath::Abs(Stumble)*(I==Down?.17:.84)*(1.-Drop);
        Rotate(Arm[I], Shoulder[I].Angle + FVector(0., Side*22.*Balance, Side*8.*Balance));
        Rotate(Forearm[I], Elbow[I].Angle);
        const double Rest = (!bArmed || I==0) && !Tuck && !Reach && I!=Down ? Drop-.12*Transfer : 0.;
        const double Counter = Reach && I==(bArmed ? 0 : Down) ? Loaded*(1.-.35*Push) : 0.;
        if (Lift + Rest + Counter < .0001) continue;
        FChain Limb;
        if (!Chain(Arm[I],Forearm[I],Hand[I],Limb)) continue;
        // Interpolate from the solved grip, not from a bind pose. At zero
        // weight the exact current reload, pistol or support grip is restored.
        const FVector ShoulderAt = Limb.Upper.GetLocation();
        // A high shield across the face, a compact chest cover, or an
        // outward check. Keep the elbow on the anatomical side of the ribs.
        const FVector GuardAt = ShoulderAt + (GuardStyle[I]==1 ? FVector(Side*18.,20.,-11.) :
            GuardStyle[I]==2 ? FVector(-Side*22.,31.,4.) : FVector(Side*10.,24.,5.));
        // Place the palm center on top of the forward knee, leaving the wrist
        // above and slightly behind it. Blend the wrist back during a guard.
        const FVector Palm = I == 0 ? ArenaGripPose::SupportPalmLocalOffset() : ArenaGripPose::HandPalmLocalOffset();
        const FQuat Wrist = Limb.End.GetRotation();
        const FQuat RestWrist = FQuat::FindBetweenVectors(Wrist.RotateVector(Palm),FVector(0.,6.,-4.))*Wrist;
        const FVector BraceAt = FrontKnee + FVector(0.,0.,7.) - RestWrist.RotateVector(Palm);
        const FVector OutAt = ShoulderAt + FVector(-Side*38.,25.,-24.);
        const FVector HoldAt = Counter>0. ? FMath::Lerp(Limb.End.GetLocation(),OutAt,Counter) :
            FMath::Lerp(Limb.End.GetLocation(),BraceAt,Rest);
        // Blend a shoulder-derived lateral/upward offset into the guard target so
        // grip constraints never erase the front-facing recoil. It settles to exact
        // zero with the shoulder spring for exact rifle and 1H grip recovery.
        const FVector RecoilOffset(-Shoulder[I].Angle.Y*.38,0.,Side*Shoulder[I].Angle.Z*.28);
        const double Flare=FMath::Clamp(FMath::Abs(Shoulder[I].Angle.Y)/double(ShoulderLimit),0.,1.);
        const FVector Target = FMath::Lerp(HoldAt, GuardAt, Lift) + RecoilOffset*Lift;
        const FVector Pole(-Side*(.65+.4*Counter+.35*Flare),-.18,-.85+.25*Flare);
        const FQuat OutWrist = FQuat(FVector::UnitY(),Side*.53*Counter*(1.-Lift))*Wrist;
        Solve(CS,Limb,FVector::ZeroVector,Target,Pole,FMath::Max3(Lift,Rest,Counter),
            FQuat::Slerp(OutWrist, RestWrist, Rest*(1.-Lift)));
    }
    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose);
}
