#include "ArenaViewModel.h"
#include "ArenaCatalog.h"

namespace
{
// Local centimetres, measured against each split's seated geometry. The
// source origin stays fixed for both meshes, including the slanted wells.
struct FMagazinePath { FVector Grip; double Slope, Clearance; };
FMagazinePath MagazinePath(ArenaCatalog::EForm Form)
{
    using ArenaCatalog::EForm;
    switch(Form){
        case EForm::Wave: return {{22,-1,-8.5},.48,6};
        case EForm::Skip: return {{13,-1,-11},.36,6};
        case EForm::Reach: return {{18.4,-1,-10.5},0,6};
        case EForm::Chime: return {{11.4,-1,-9.3},0,6};
        case EForm::SaltPrism: return {{16.4,-1,-8.6},0,5};
        case EForm::Spark: return {{-1.8,-1,-13.6},-.24,10};
        case EForm::Veil: return {{-4.1,-1,-12.2},-.27,9.5};
        case EForm::M4A1S: return {{18.0,-1,-9.0},.14,6};
        case EForm::Deagle: return {{-2.0,-1,-13.0},-.22,10};
        default: return {};
    }
}

void DriveMagazine(ArenaView::FReloadPose& Pose,ArenaCatalog::EForm Form,float T,bool Held)
{
    using ArenaCatalog::EForm;
    const auto Path=MagazinePath(Form);
    const FVector Seat=Path.Grip;
    auto Ramp=[T](float A,float B){return FMath::SmoothStep(A,B,T);};
    // Slide clear before rotating. Hold briefly at the belt for the exchange.
    const double Slide=Ramp(.16f,.255f)-Ramp(.535f,.64f);
    const double Away=Ramp(.255f,.345f)-Ramp(.38f,.535f);
    const FVector Rest=Held?FVector(2,-17,-27):Pose.Weapon.InverseTransformVectorNoScale(FVector(0,-17,-43));
    const FVector Clear=FVector(Path.Slope,0,-1)*Path.Clearance;
    const FVector Grip=FMath::Lerp(Seat+Clear*Slide,Rest,Away);
    const FQuat Tilt=FRotator(-12*Away,8*Away,15*Away).Quaternion();
    Pose.Insert=FTransform(Tilt,Grip-Tilt.RotateVector(Seat));
    Pose.bSplit=T>.16f && T<.64f;
    Pose.bInsert=Pose.bSplit;

    const double Rack=Ramp(.725f,.785f)-Ramp(.785f,.86f);
    const bool Pistol=Form==EForm::Spark || Form==EForm::Veil || Form==EForm::Deagle;
    const FVector RackPoint=Form==EForm::SaltPrism?FVector(.4-5.*Rack,-7.,-2.6+2.1*Rack):
        Pistol?FVector(2.-3.4*Rack,-4.,-.3):FVector(8.-4.5*Rack,-4.5,-1.);
    const FVector Start=Held?Seat:Rest;
    Pose.Palm=FMath::Lerp(Start,Grip,Ramp(.025f,.16f));
    Pose.Palm=FMath::Lerp(Pose.Palm,RackPoint,Ramp(.65f,.745f));
    Pose.Palm=FMath::Lerp(Pose.Palm,Start,Ramp(.81f,.955f));
    Pose.bSupport=T>.025f && T<.955f;
}
}

bool ArenaView::HasDetachableMagazine(ArenaCatalog::EForm Form)
{
    return MagazinePath(Form).Clearance>0;
}

ArenaView::FReloadPose ArenaView::ReloadPose(ArenaCatalog::EForm Form,float Progress,double Fit,bool Stable,bool Reduced)
{
    using ArenaCatalog::EForm;
    FReloadPose Out;
    const bool Pistol=Form==EForm::Spark || Form==EForm::Veil || Form==EForm::Deagle;
    const bool Bolt=Form==EForm::SaltPrism;
    const bool Shell=Form==EForm::Fold;
    if(Stable || !FMath::IsFinite(Progress) || Progress<=0 || Progress>=1 ||
       !(Shell || HasDetachableMagazine(Form))) return Out;

    // Use the server interval directly, with no accumulating phase or local
    // completion event. The Fold interval covers a single shell.
    const float T=Progress;
    auto Ramp=[T](float Start,float Finish){return FMath::SmoothStep(Start,Finish,T);};
    auto Beat=[&](float Start,float Peak,float End){return Ramp(Start,Peak)-Ramp(Peak,End);};
    const float Raise=Ramp(0,Shell?.26f:.18f)-Ramp(Bolt?.87f:.81f,1.f);
    const float Seat=Beat(.56f,.64f,.735f);
    const float Rack=Shell?0:Beat(.725f,.785f,.86f);
    const float Pull=Shell?0:Beat(.17f,.27f,.47f);
    const double Roll=Shell?17.:Pistol?56.:Bolt?38.:48.;
    const double Yaw=Shell?-11.:Pistol?-19.:Bolt?-31.:-27.;
    const double Pitch=Shell?8.:Pistol?16.:Bolt?5.:9.;
    Out.Weapon=FTransform(FRotator(Pitch+Seat*1.8-Rack*3,Yaw+Pull*4,Roll+Seat*3-Rack*6),
        FVector(52.+(Pistol?-4.:0.)+Fit*(Seat*1.8-Rack*3.4),
                16.2+Fit*(Pistol?-.5:1.5),Fit*((Shell?-10.:Pistol?-5.:-7.)-Pull*2.3+Seat*.9)),FVector(Fit));
    Out.Weight=Raise*(Reduced?.14f:1.f);
    if(Reduced) return Out;

    if(!Shell){
        DriveMagazine(Out,Form,T,false);
        return Out;
    }
    const float Distance=1.f-Ramp(.31f,.615f);
    const FRotator Tilt(8.+Distance*17.,Distance*12.,Distance*16.);
    const FVector Rest=Out.Weapon.InverseTransformVectorNoScale(FVector(0,-17,-43));
    const FVector Mouth(14.,0,-6.6);
    const FVector Travel=Rest*FMath::Square(Distance)+FVector(-7,-5,-4)*Distance;
    const FVector Feed=Mouth+Travel+FVector(6.,0,1.5)*Ramp(.565f,.68f);
    Out.Insert=FTransform(Tilt,Feed);
    Out.bInsert=T>.30f && T<.68f;
    const FVector Hold=FMath::Lerp(Feed+FVector(-1.8,-2,-1.6),Mouth+FVector(0,-1.3,-1.8),Ramp(.56f,.66f));
    Out.Palm=FMath::Lerp(Hold,Rest,Ramp(.67f,.86f));
    Out.bSupport=T>.30f && T<.86f;
    return Out;
}

ArenaView::FReloadPose ArenaView::HeldReloadPose(ArenaCatalog::EForm Form,float Progress)
{
    using ArenaCatalog::EForm;
    auto Pose=ReloadPose(Form,Progress,1.,false,false);
    if(Pose.Weight<=0) return Pose;
    if(Form!=EForm::Fold){
        DriveMagazine(Pose,Form,Progress,true);
    }else{
        const float Fetch=1.f-FMath::SmoothStep(.34f,.59f,Progress);
        const float Stow=FMath::SmoothStep(.05f,.32f,Progress)*Fetch;
        const float Return=FMath::SmoothStep(.68f,.85f,Progress);
        const FVector AtSeat=ReloadPose(Form,.62f,1.,false,false).Palm;
        Pose.Palm=FMath::Lerp(AtSeat,FVector(2.,-17.,-27.),double(FMath::Max(Stow,Return)));
        Pose.bInsert=Progress>.32f && Progress<.64f;
        if(Pose.bInsert)
            Pose.Insert.SetTranslation(Pose.Palm+Pose.Insert.GetRotation().RotateVector(FVector(2.,1.5,1.)));
    }
    const auto Angle=Pose.Weapon.Rotator();
    Pose.Weapon=FTransform(FRotator(Angle.Pitch*.65,Angle.Yaw*.64,Angle.Roll*.74),
        FVector(-4.,-3.,3.));
    return Pose;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSaltReloadMotionTest,"ModArena.Salt.ReloadMotion",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaSaltReloadMotionTest::RunTest(const FString&)
{
    using namespace ArenaView;
    using ArenaCatalog::EForm;
    for(const auto& Row:ArenaCatalog::Rows(TEXT("salt"))){
        const auto Form=Row.Form;
        const auto Center=ReloadPose(Form,.55f,1.,false,false);
        if(Form==EForm::Knot){
            TestFalse(TEXT("No knife reload"),Center.Weight>0 || Center.bSupport || Center.bInsert);
            continue;
        }
        const bool Shell=Form==EForm::Fold;
        const FVector Seat=MagazinePath(Form).Grip;
        TestTrue(TEXT("Support and insert travel together"),Center.bSupport && Center.bInsert &&
            (Shell?FVector::Dist(Center.Palm,Center.Insert.GetTranslation())<9.:
            Center.Insert.TransformPosition(Seat).Equals(Center.Palm,.01)));
        if(!Shell){
            TestTrue(TEXT("Magazine clears well"),HeldReloadPose(Form,.35f).Palm.Z<Seat.Z-10.);
            for(float T:{.16f,.64f}){
                const auto End=ReloadPose(Form,T,1.,false,false);
                TestTrue(TEXT("Stock swap at seated transform"),!End.bSplit && End.Insert.Equals(FTransform::Identity));
            }
        }
        const auto Stable=ReloadPose(Form,.55f,1.,true,false);
        const auto Reduced=ReloadPose(Form,.55f,1.,false,true);
        TestTrue(TEXT("Stable and reduced settings"),Stable.Weight==0 && Reduced.Weight<.2f &&
            !Reduced.bSupport && !Reduced.bInsert && !Stable.bSupport && !Stable.bInsert);
        for(float T:{0.f,1.f}){
            const auto Edge=ReloadPose(Form,T,1.,false,false);
            TestTrue(TEXT("No stale insert"),Edge.Weight==0 && !Edge.bInsert && !Edge.bSupport);
        }
        for(int32 I=1;I<120;++I){
            const auto Held=HeldReloadPose(Form,I/120.f);
            TestTrue(TEXT("World reload follows the grip with bounded hand travel"),
                Held.Weapon.IsValid() && Held.Insert.IsValid() && Held.Palm.Size()<46. &&
                (!Held.bInsert || (Shell?FVector::Dist(Held.Insert.GetLocation(),Held.Palm)<6.:
                    Held.Insert.TransformPosition(Seat).Equals(Held.Palm,.01))));
            TestTrue(TEXT("World insert clears on interrupted reload"),!HeldReloadPose(Form,0.f).bInsert);
            const auto Pose=ReloadPose(Form,I/120.f,.88,false,false);
            if(!Shell && Pose.bInsert)
                TestTrue(TEXT("Contact in both views"),Pose.bSplit && Held.bSplit &&
                    Pose.Insert.TransformPosition(Seat).Equals(Pose.Palm,.01));
            TestTrue(TEXT("Finite, bounded reload"),Pose.Weapon.IsValid() && Pose.Insert.IsValid() &&
                !Pose.Palm.ContainsNaN() && Pose.Weight>=0 && Pose.Weight<=1);
        }
    }
    const auto Bolt=ReloadPose(EForm::SaltPrism,.785f,1.,false,false);
    TestTrue(TEXT("Bolt pull reaches receiver"),Bolt.bSupport && !Bolt.bInsert && Bolt.Palm.X<0);
    return true;
}
#endif
