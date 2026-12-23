#include "ArenaGroundPose.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

namespace ArenaGround
{
static const FName FootNames[] = {TEXT("foot_l"), TEXT("foot_r")};
static const FName ToeNames[] = {TEXT("ball_l"), TEXT("ball_r")};
static const FName KneeNames[] = {TEXT("calf_l"), TEXT("calf_r")};
static const FName HipNames[] = {TEXT("thigh_l"), TEXT("thigh_r")};
}

void FArenaGroundPose::Sample(USkeletalMeshComponent* Mesh, float Dt, bool bGrounded, bool bReacting)
{
    check(IsInGameThread());
    UWorld* World = Mesh ? Mesh->GetWorld() : nullptr;
    // During hit recovery server hitboxes follow the same slope and tread
    // adjustment even when the authority uses an undressed owner mesh.
    if (!bGrounded || !World || Mesh->IsSimulatingPhysics() || Mesh->bVisibleInSceneCaptureOnly ||
        (!bReacting && (World->GetNetMode()==NM_DedicatedServer || Mesh->bHiddenInGame ||
            !Mesh->ComponentHasTag(TEXT("ArenaRoster")))))
    {
        *this = {};
        return;
    }

    const FTransform Base = Mesh->GetComponentTransform();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaFootContact), false, Mesh->GetOwner());
    FCollisionObjectQueryParams Geometry;
    Geometry.AddObjectTypesToQuery(ECC_WorldStatic);
    Geometry.AddObjectTypesToQuery(ECC_WorldDynamic);
    auto Probe = [&](FVector At, FSupport& Out)
    {
        At.Z = Base.GetLocation().Z;
        FHitResult Hit;
        const FVector Span(0., 0., 27.);
        if (!World->LineTraceSingleByObjectType(Hit, At + Span, At - Span, Geometry, Query) ||
            Hit.bStartPenetrating || Hit.ImpactNormal.Z < .71 || !Hit.GetComponent() ||
            Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block ||
            Hit.GetComponent()->IsSimulatingPhysics()) return false;
        const FVector Local = Base.InverseTransformPosition(Hit.ImpactPoint);
        Out.Point = Local;
        Out.Height = Local.Z;
        Out.Normal = Base.InverseTransformVectorNoScale(Hit.ImpactNormal).GetSafeNormal();
        return Out.Normal.Z > .7;
    };

    // Use the previous evaluated ankle XY. The worker projects this sample
    // onto the current contact position, without querying the world.
    FSupport Next[2];
    bool Both = true;
    for (int32 I = 0; I < 2; ++I)
    {
        const int32 Index = Mesh->GetBoneIndex(ArenaGround::FootNames[I]);
        const auto& Bones = Mesh->GetComponentSpaceTransforms();
        if (!Bones.IsValidIndex(Index) || !Probe(Base.TransformPosition(Bones[Index].GetLocation()), Next[I]))
        {
            Both = false;
            break;
        }
    }
    // The movement capsule normally hovers slightly above a flat floor.
    // Never bake that clearance into the authored animation.
    const bool Uneven = Both && (FMath::Abs(Next[0].Height - Next[1].Height) > .5 ||
        Next[0].Normal.Z < .9999 || Next[1].Normal.Z < .9999);
    FSupport Center;
    if (Uneven && Probe(Base.GetLocation(), Center) && FMath::Abs(Center.Height) < 4.)
        for (auto& Foot : Next) Foot.Height -= Center.Height;
    const double Alpha = 1. - FMath::Exp(-32. * FMath::Max(0.f, Dt));
    bActive = false;
    for (int32 I = 0; I < 2; ++I)
    {
        auto& Foot = Feet[I];
        const auto Target = Uneven ? Next[I] : FSupport{};
        // Smooth the plane intercept, not the previous stride's height.
        // Moving along an uninterrupted slope should have no vertical lag.
        const FVector N = Target.Normal;
        const double Intercept = Target.Height + (Target.Point.X*N.X + Target.Point.Y*N.Y) / N.Z;
        Foot.Height = FMath::Lerp(Foot.Height, FMath::Clamp(Intercept, -16., 20.), Alpha);
        Foot.Normal = FMath::Lerp(Foot.Normal, Target.Normal, Alpha).GetSafeNormal();
        bActive |= FMath::Abs(Foot.Height) > .025 || Foot.Normal.Z < .999999;
    }
    if (!bActive) *this = {};
}

double FArenaGroundPose::Apply(FCompactPose& Pose, bool bJogging) const
{
    if (!bActive) return 0.;
    const FBoneContainer& Bones = Pose.GetBoneContainer();
    if (!Bones.IsValid() || !Bones.GetSkeletonAsset()) return 0.;
    auto Index = [&](FName Name)
    {
        const int32 Id = Bones.GetSkeletonAsset()->GetReferenceSkeleton().FindBoneIndex(Name);
        return Id == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.GetCompactPoseIndexFromSkeletonIndex(Id);
    };
    const auto Pelvis = Index(TEXT("pelvis"));
    if (!Pelvis.IsValid()) return 0.;
    FCSPose<FCompactPose> CS;
    CS.InitPose(Pose);
    struct FLeg
    {
        FCompactPoseBoneIndex Thigh, Calf, Ankle;
        FTransform A, B, C;
        double Lift = 0.;
        FQuat Tilt = FQuat::Identity;
    };
    FLeg Legs[2];
    double Lower = 0.;
    for (int32 I = 0; I < 2; ++I)
    {
        FLeg& Leg = Legs[I];
        Leg.Thigh = Index(ArenaGround::HipNames[I]);
        Leg.Calf = Index(ArenaGround::KneeNames[I]);
        Leg.Ankle = Index(ArenaGround::FootNames[I]);
        const auto Toe = Index(ArenaGround::ToeNames[I]);
        if (!Leg.Thigh.IsValid() || !Leg.Calf.IsValid() || !Leg.Ankle.IsValid() || !Toe.IsValid()) return 0.;
        Leg.A = CS.GetComponentSpaceTransform(Leg.Thigh);
        Leg.B = CS.GetComponentSpaceTransform(Leg.Calf);
        Leg.C = CS.GetComponentSpaceTransform(Leg.Ankle);
        const FVector Ankle = Leg.C.GetLocation();
        const FVector Ball = Leg.C.TransformPosition(Pose[Toe].GetLocation());
        // Fade the adjustment out through the swing phase. The foot retains
        // its original roll and points uphill relative to that animation.
        const double Weight = bJogging ? 1. - FMath::SmoothStep(5., 15., Ball.Z) : 1.;
        const FSupport& Floor = Feet[I];
        const FVector N = Floor.Normal;
        const double Projection = -(Ankle.X*N.X + Ankle.Y*N.Y) / N.Z;
        const double Sole = FMath::Clamp(Ankle.Z, 0., 13.);
        Leg.Lift = Weight * FMath::Clamp(Floor.Height + Projection + Sole * (1. / N.Z - 1.), -16., 20.);
        Leg.Tilt = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector::UpVector, N), Weight);
        Lower = FMath::Min(Lower, Leg.Lift);
    }

    // Lower the pelvis with the downhill leg. The entire upper body follows
    // as one unit, preserving the solved weapon grip and aim.
    FTransform Hip = CS.GetComponentSpaceTransform(Pelvis);
    const FVector Shift(0, 0, Lower);
    Hip.AddToTranslation(Shift);
    CS.SetComponentSpaceTransform(Pelvis, Hip);
    for (auto& Leg : Legs)
    {
        const FVector A = Leg.A.GetLocation();
        const FVector B = Leg.B.GetLocation();
        const FVector C = Leg.C.GetLocation();
        const double Upper = (B - A).Size(), LowerLen = (C - B).Size();
        if (Upper < 1. || LowerLen < 1.) return 0.;
        const FVector Target = C + FVector(0,0,Leg.Lift) - A - Shift;
        const FVector Dir = Target.GetSafeNormal();
        const double Reach = FMath::Clamp(Target.Size(), FMath::Abs(Upper - LowerLen) + .01, Upper + LowerLen);
        const double Along = (Upper*Upper + Reach*Reach - LowerLen*LowerLen) / (2.*Reach);
        const double Bend = FMath::Sqrt(FMath::Max(0., Upper*Upper - Along*Along));
        // Preserve the authored knee plane even when the target rises.
        const FVector Pole = FVector::VectorPlaneProject(B - A, (C - A).GetSafeNormal());
        FVector Across = FVector::VectorPlaneProject(Pole.SizeSquared() < .01 ? FVector::UnitY() : Pole, Dir);
        if (!Across.Normalize()) return 0.;
        const FVector Knee = A + Shift + Dir*Along + Across*Bend;
        const FVector Foot = A + Shift + Dir*Reach;
        Leg.A.AddToTranslation(Shift);
        Leg.B.SetLocation(Knee);
        Leg.C.SetLocation(Foot);
        Leg.A.SetRotation((FQuat::FindBetweenVectors(B-A, Knee-A-Shift) * Leg.A.GetRotation()).GetNormalized());
        Leg.B.SetRotation((FQuat::FindBetweenVectors(C-B, Foot-Knee) * Leg.B.GetRotation()).GetNormalized());
        Leg.C.SetRotation((Leg.Tilt * Leg.C.GetRotation()).GetNormalized());
        CS.SetComponentSpaceTransform(Leg.Thigh, Leg.A);
        CS.SetComponentSpaceTransform(Leg.Calf, Leg.B);
        CS.SetComponentSpaceTransform(Leg.Ankle, Leg.C);
    }
    FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose);
    return Lower;
}
