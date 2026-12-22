#include "ArenaViewModel.h"
#include "ArenaCatalog.h"

ArenaView::FReloadPose ArenaView::ReloadPose(ArenaCatalog::EForm Form,float Progress,double Fit,bool Stable,bool Reduced)
{
    using ArenaCatalog::EForm;
    FReloadPose Out;
    const bool Pistol=Form==EForm::Spark || Form==EForm::Veil;
    const bool Bolt=Form==EForm::SaltPrism;
    const bool Shell=Form==EForm::Fold;
    if(Stable || !FMath::IsFinite(Progress) || Progress<=0 || Progress>=1 ||
       !(Pistol || Bolt || Shell || Form==EForm::Wave || Form==EForm::Skip ||
         Form==EForm::Reach || Form==EForm::Chime)) return Out;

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

    const float Approach=Ramp(.31f,.615f);
    const float Release=Ramp(.67f,.86f);
    const float Distance=1.f-Approach;
    // The forged receivers include their fixed housings. Insert tops travel
    // into the base of each housing, never detaching the sight or firing grip.
    FVector Mouth;
    switch(Form){
        case EForm::Wave: Mouth={24.4,0,-22.1}; break;
        case EForm::Skip: Mouth={18.,0,-21.4}; break;
        case EForm::Reach:Mouth={16.7,0,-13.9}; break;
        case EForm::Chime:Mouth={14.6,0,-14.1}; break;
        case EForm::SaltPrism:Mouth={16.2,0,-10.5}; break;
        case EForm::Fold:Mouth={14.,0,-6.6}; break;
        default:Mouth={0.,0,-18.}; break;
    }
    const double Lean=Form==EForm::Wave?31.:Form==EForm::Skip?11.:0.;
    const FRotator Tilt(Shell?8.+Distance*17.:Lean-Distance*8.,Distance*12.,Distance*16.);
    const FVector Down=Out.Weapon.InverseTransformVectorNoScale(FVector(0,-17,-43));
    const FVector Travel=Down*FMath::Square(Distance)+
        (Shell?FVector(-7,-5,-4):FVector(Form==EForm::Wave?8.:3.,-6,-8))*Distance;
    const FVector Slide=Shell?FVector(6.,0,1.5):Tilt.RotateVector(FVector(0,0,Pistol?11.:8.));
    const FVector Feed=Mouth+Travel+Slide*Ramp(.565f,.68f);
    Out.Insert=FTransform(Tilt,Feed);
    Out.bInsert=T>.30f && T<.68f;

    // Reach to the floorplate, lower the hand, bring up the insert and
    // follow the seating impulse. The scoped rifle then gets a bolt stroke.
    const FVector SeatPoint=Mouth+FVector(0,-1.3,-1.8);
    const FVector Rest=Down;
    const FVector Extract=FMath::Lerp(Rest,SeatPoint,Beat(.025f,.18f,.33f));
    const FVector Grasp=Shell?FVector(-1.8,-2,-1.6):Tilt.RotateVector(FVector(0,-1.2,-6.));
    const FVector Hold=FMath::Lerp(Feed+Grasp,SeatPoint,Ramp(.56f,.66f));
    const FVector Deliver=FMath::Lerp(Extract,Hold,Ramp(.3f,.39f));
    const FVector RackPoint=Bolt?FVector(.4-5.*Rack,-7.,-2.6+2.1*Rack):
        Pistol?FVector(2.-3.4*Rack,-4.,-.3):FVector(8.-4.5*Rack,-4.5,-1.);
    const FVector Withdraw=Shell?Rest:FMath::Lerp(SeatPoint,RackPoint,Ramp(.66f,.745f))+
        FVector(0,-6.,-1.)*Beat(.66f,.70f,.745f);
    Out.Palm=Shell?FMath::Lerp(Hold,Rest,Release):
        FMath::Lerp(FMath::Lerp(Deliver,Withdraw,Ramp(.645f,.68f)),Rest,Ramp(.81f,.955f));
    Out.bSupport=T>(Shell?.30f:.025f) && T<(Shell?.86f:.955f);
    return Out;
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
        TestTrue(TEXT("Support and insert travel together"),Center.bSupport && Center.bInsert &&
            FVector::Distance(Center.Palm,Center.Insert.GetTranslation())<9.);
        const auto Stable=ReloadPose(Form,.55f,1.,true,false);
        const auto Reduced=ReloadPose(Form,.55f,1.,false,true);
        TestTrue(TEXT("Stable and reduced settings"),Stable.Weight==0 && Reduced.Weight<.2f &&
            !Reduced.bSupport && !Reduced.bInsert && !Stable.bSupport && !Stable.bInsert);
        for(float T:{0.f,1.f}){
            const auto Edge=ReloadPose(Form,T,1.,false,false);
            TestTrue(TEXT("No stale insert"),Edge.Weight==0 && !Edge.bInsert && !Edge.bSupport);
        }
        for(int32 I=1;I<120;++I){
            const auto Pose=ReloadPose(Form,I/120.f,.88,false,false);
            TestTrue(TEXT("Finite, bounded reload"),Pose.Weapon.IsValid() && Pose.Insert.IsValid() &&
                !Pose.Palm.ContainsNaN() && Pose.Weight>=0 && Pose.Weight<=1);
        }
    }
    const auto Bolt=ReloadPose(EForm::SaltPrism,.785f,1.,false,false);
    TestTrue(TEXT("Bolt pull reaches receiver"),Bolt.bSupport && !Bolt.bInsert && Bolt.Palm.X<0);
    return true;
}
#endif
