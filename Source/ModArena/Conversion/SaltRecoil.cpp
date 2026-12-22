#include "SaltRecoil.h"
#include "SaltShop.h"

// X is lateral drift, Y is muzzle climb, both in degrees. The first
// rounds climb steadily before the pattern sweeps back across center.
double FSaltRecoil::Position(double Now,int32 Kit,int32 Phase) const
{
    if(Kit!=LastKit || LastPhase!=Phase || Now<LastShot) return 0.;
    const double Hold=Kit==SaltShop::Chime?.215:Kit==SaltShop::Skip?.115:.14;
    const double Recovery=Kit==SaltShop::Skip?.28:.39;
    return Step*FMath::Clamp(1.-(Now-LastShot-Hold)/Recovery,0.,1.);
}

FVector2D FSaltRecoil::Offset(double Now,int32 Kit,int32 Phase) const
{
    const double T=Position(Now,Kit,Phase);
    if(T<=0.) return FVector2D::ZeroVector;
    const double Rise=1.-FMath::Exp(-T*.142);
    const double Sway=FMath::Clamp((T-2.)/7.,0.,1.);
    if(Kit==SaltShop::Skip) return {Sway*.96*FMath::Sin(.59*T),Rise*2.55};
    if(Kit==SaltShop::Chime) return {Sway*.62*FMath::Sin(.47*T),Rise*2.05};
    if(Kit==1) return {Sway*1.47*FMath::Sin(.38*T-.8),Rise*4.3};
    return FVector2D::ZeroVector;
}

FVector FSaltRecoil::Apply(FVector Aim,FVector2D Degrees)
{
    if(Degrees.IsNearlyZero()) return Aim;
    const FRotationMatrix Basis(Aim.Rotation());
    return FVector(Basis.TransformVector(FRotator(Degrees.Y,Degrees.X,0.).Vector())).GetSafeNormal();
}

FVector FSaltRecoil::Fire(FVector Aim,double Now,int32 Kit,int32 Phase)
{
    const FVector Path=Apply(Aim,Offset(Now,Kit,Phase));
    Step=FMath::Min(Position(Now,Kit,Phase)+1.,32.);
    LastShot=Now;
    LastPhase=Phase;
    LastKit=Kit;
    return Path;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltSprayTest,"ModArena.Salt.Recoil",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSaltSprayTest::RunTest(const FString&)
{
    const FVector Aim=FVector::ForwardVector;
    for(int32 Kit=0;Kit<9;++Kit){
        FSaltRecoil Server,Local;
        const double Gap=Kit==1?.110:Kit==SaltShop::Skip?.085:.185;
        const bool Automatic=Kit==1 || Kit==SaltShop::Skip || Kit==SaltShop::Chime;
        for(int32 I=0;I<30;++I){
            const double Now=I*Gap;
            const FVector Path=Server.Fire(Aim,Now,Kit,12);
            const FVector Predicted=FSaltRecoil::Apply(Aim,Local.Offset(Now,Kit,12));
            TestTrue(TEXT("Client preview matches server at same times"),Path.Equals(Predicted,.0001));
            Local.Fire(Aim,Now,Kit,12);
            TestTrue(TEXT("Only sustained automatic fire climbs"),(Automatic && I>0)?Path.Z>0:Path.Equals(Aim));
            TestTrue(TEXT("Bounded climb"),Path.IsNormalized() && Path.Z<.08);
        }
        TestTrue(TEXT("Round reset"),Server.Offset(30*Gap,Kit,13).IsNearlyZero());
        TestTrue(TEXT("Kit reset"),Server.Offset(30*Gap,(Kit+1)%9,12).IsNearlyZero());
        TestTrue(TEXT("Pause resets first shot"),Server.Fire(Aim,30*Gap+1.,Kit,12).Equals(Aim));
    }
    return true;
}
#endif
