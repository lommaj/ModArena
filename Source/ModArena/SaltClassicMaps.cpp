#include "SaltClassicMaps.h"
#include "Saltworks.h"
#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Conversion/SaltBallistics.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"

static constexpr double FortScale=13.5;
static FVector FortPoint(double U,double V,double Z)
{
    return {(512.-V)*FortScale,(U-512.)*FortScale,Z};
}

namespace SaltMap
{
bool IsSaltLayout(const FString& Layout)
{
    return Layout == TEXT("Saltworks") || Layout == TEXT("DustII") ||
           Layout == TEXT("Inferno") || Layout == TEXT("Nuke") || Layout == TEXT("Office");
}

bool IsHostageMap(const FString& Layout)
{
    return Layout == TEXT("Office");
}

FVector Start(const FString& Layout, int32 Side, int32 Slot)
{
    if (Layout == TEXT("Saltworks")) return Saltworks::Start(Side, Slot);
    const int32 S = FMath::Clamp(Slot, 0, 5);
    const double Offset = ((S % 3) - 1) * 145.0;
    const double Row = (S / 3) * 140.0;
    if (Layout == TEXT("DustII"))
        return Side == 0 ? FortPoint(505,949,527)+FVector(Row,Offset,0) : FortPoint(550,260,42)+FVector(-Row,Offset,0);
    if (Layout == TEXT("Inferno"))
        return Side == 0 ? FVector(-2250.0 + Row, -240.0 + Offset, 92.0) : FVector(2160.0 - Row, 180.0 + Offset, 92.0);
    if (Layout == TEXT("Nuke"))
        return Side == 0 ? FVector(-2200.0 + Row, -180.0 + Offset, 92.0) : FVector(2120.0 - Row, -120.0 + Offset, 92.0);
    if (Layout == TEXT("Office"))
        return Side == 0 ? FVector(-2050.0 + Row, Offset, 92.0) : FVector(1860.0 - Row, Offset, 92.0);
    return Saltworks::Start(Side, Slot);
}

FVector Site(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Saltworks")) return Saltworks::Site(Index);
    if (Layout == TEXT("DustII"))
        return Index == 0 ? FortPoint(818,206,495) : FortPoint(205,156,220);
    if (Layout == TEXT("Inferno"))
        return Index == 0 ? FVector(1360.0, -1180.0, 0.0) : FVector(1260.0, 1280.0, 0.0);
    if (Layout == TEXT("Nuke"))
        return Index == 0 ? FVector(760.0, -240.0, 260.0) : FVector(760.0, 240.0, 0.0);
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1280.0, -760.0, 0.0) : FVector(1380.0, 720.0, 0.0);
    return Saltworks::Site(Index);
}

double SiteRadius(const FString& Layout)
{
    if(Layout==TEXT("DustII")) return 212.;
    return Layout == TEXT("Saltworks") ? Saltworks::SiteRadius : 390.0;
}

FVector HostageStart(const FString& Layout, int32 Index)
{
    if (Layout == TEXT("Office"))
        return Index == 0 ? FVector(1280.0, -760.0, 92.0) : FVector(1380.0, 720.0, 92.0);
    return Index == 0 ? Site(Layout, 0) + FVector(0, 0, 92.0) : Site(Layout, 1) + FVector(0, 0, 92.0);
}

FVector RescueZone(const FString& Layout)
{
    if (Layout == TEXT("Office")) return FVector(-2020.0, 0.0, 0.0);
    return Start(Layout, 0, 0) - FVector(0, 0, 92.0);
}

FVector2D RadarBounds(const FString& Layout)
{
    if (Layout == TEXT("Saltworks")) return FVector2D(2100.0, 1650.0);
    if (Layout == TEXT("DustII")) return FVector2D(7344.0, 7344.0);
    if (Layout == TEXT("Inferno")) return FVector2D(2700.0, 2000.0);
    if (Layout == TEXT("Nuke")) return FVector2D(2600.0, 1900.0);
    if (Layout == TEXT("Office")) return FVector2D(2500.0, 1800.0);
    return FVector2D(2200.0, 1700.0);
}
}

namespace
{
enum class ESaltMat : uint8 { Brick, Sandstone, Drywall, Metal, Wood };

static void TagSaltSurface(UStaticMeshComponent* Comp, ESaltMat Mat)
{
    if (!Comp) return;
    switch (Mat)
    {
    case ESaltMat::Brick:
        // Solid brick & load-bearing masonry: NEVER penetrable.
        Comp->ComponentTags.AddUnique(SaltBallistics::MatBrick);
        break;
    case ESaltMat::Sandstone:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatSandstone);
        break;
    case ESaltMat::Drywall:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatDrywall);
        break;
    case ESaltMat::Metal:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatMetal);
        break;
    case ESaltMat::Wood:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatWood);
        break;
    }
}

// Authoring helper using exact Counter-Strike style edge coordinates [X0..X1, Y0..Y1, Z0..Z1].
static UStaticMeshComponent* SaltBox(AArenaState& S, double X0, double Y0, double X1, double Y1,
    double Z0, double Z1, FLinearColor Tint, int32 SurfaceKind, ESaltMat Mat)
{
    const FVector At((X0 + X1) * 0.5, (Y0 + Y1) * 0.5, (Z0 + Z1) * 0.5);
    const FVector Size(FMath::Abs(X1 - X0), FMath::Abs(Y1 - Y0), FMath::Abs(Z1 - Z0));
    UStaticMeshComponent* Comp = S.Surface(At, Size, Tint, SurfaceKind, true);
    TagSaltSurface(Comp, Mat);
    return Comp;
}

static void SaltRampX(AArenaState& S, double FromX, double ToX, double Y, double Width,
    double FromZ, double ToZ, FLinearColor Tint, int32 SurfaceKind)
{
    const FVector A(FromX, Y, FromZ), D(ToX - FromX, 0.0, ToZ - FromZ);
    const FRotator Tilt = D.Rotation();
    if (auto* Deck = S.Surface(A + D * 0.5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), Width, 40}, Tint, SurfaceKind, true))
    {
        Deck->SetWorldRotation(Tilt);
        TagSaltSurface(Deck, ESaltMat::Brick);
    }
    const int32 Steps = 10;
    for (int32 I = 1; I < Steps; ++I)
    {
        const double T = (I + 0.5) / double(Steps);
        const double H = FMath::Lerp(FromZ, ToZ, T) - 10.0;
        if (H > 2.0)
            SaltBox(S, FMath::Lerp(FromX, ToX, double(I) / Steps), Y - Width * 0.49,
                FMath::Lerp(FromX, ToX, double(I + 1) / Steps), Y + Width * 0.49, 0.0, H, Tint, SurfaceKind, ESaltMat::Brick);
    }
}

static void SaltRampY(AArenaState& S, double X, double FromY, double ToY, double Width,
    double FromZ, double ToZ, FLinearColor Tint, int32 SurfaceKind)
{
    const FVector A(X, FromY, FromZ), D(0.0, ToY - FromY, ToZ - FromZ);
    const FRotator Tilt = D.Rotation();
    if (auto* Deck = S.Surface(A + D * 0.5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), Width, 40}, Tint, SurfaceKind, true))
    {
        Deck->SetWorldRotation(Tilt);
        TagSaltSurface(Deck, ESaltMat::Brick);
    }
    const int32 Steps = 10;
    for (int32 I = 1; I < Steps; ++I)
    {
        const double T = (I + 0.5) / double(Steps);
        const double H = FMath::Lerp(FromZ, ToZ, T) - 10.0;
        if (H > 2.0)
            SaltBox(S, X - Width * 0.49, FMath::Lerp(FromY, ToY, double(I) / Steps),
                X + Width * 0.49, FMath::Lerp(FromY, ToY, double(I + 1) / Steps), 0.0, H, Tint, SurfaceKind, ESaltMat::Brick);
    }
}

static void SaltSky(AArenaState* Arena, FRotator SunRot, FLinearColor SunCol, float SunPower,
    FLinearColor FogCol, float FogDensity)
{
    if (Arena->GetNetMode() == NM_DedicatedServer) return;
    auto* Sky = NewObject<USkyAtmosphereComponent>(Arena);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetSkyLuminanceFactor({1.35f, 1.45f, 1.55f});
    Sky->RegisterComponent();

    auto* Sun = NewObject<UDirectionalLightComponent>(Arena);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(SunRot);
    Sun->SetAtmosphereSunLight(true);
    Sun->SetDynamicShadowDistanceMovableLight(16000);
    Sun->SetLightSourceAngle(1.4f);
    Sun->SetLightColor(SunCol);
    Sun->SetIntensity(SunPower);
    const bool Market=Arena->Layout==TEXT("DustII");
    if(Market){
        Sun->SetCastVolumetricShadow(true);
        Sun->SetVolumetricScatteringIntensity(3.65f);
    }
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();

    auto* Fill = NewObject<USkyLightComponent>(Arena);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(1.35f);
    Fill->SetRealTimeCapture(false);
    Fill->RegisterComponent();

    auto* Fog = NewObject<UExponentialHeightFogComponent>(Arena);
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(FogDensity);
    Fog->SetStartDistance(1400);
    Fog->SetFogInscatteringColor(FogCol);
    Fog->SetFogMaxOpacity(0.38f);
    if(Market){
        // Low background extinction keeps the street clear. The vault has
        // its own dust volume. Respect the competitive volumetric fog cvar.
        Fog->SetVolumetricFog(true);
        Fog->SetVolumetricFogDistance(3650.f);
        Fog->SetVolumetricFogStartDistance(15.f);
        Fog->SetVolumetricFogNearFadeInDistance(110.f);
        Fog->SetVolumetricFogScatteringDistribution(.19f);
        Fog->SetVolumetricFogExtinctionScale(.42f);
        Fog->SetVolumetricFogAlbedo(FColor(240,234,221));
    }
    Fog->RegisterComponent();
}

static void SaltLamp(AArenaState* Arena, FVector At, FLinearColor Col, float Intensity, float Radius)
{
    if (Arena->GetNetMode() == NM_DedicatedServer) return;
    auto* L = NewObject<UPointLightComponent>(Arena);
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    if(Arena->Layout==TEXT("DustII")){
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetVolumetricScatteringIntensity(0.f);
    }
    L->SetLightColor(Col);
    L->SetIntensity(Intensity);
    L->SetAttenuationRadius(Radius);
    L->SetSourceRadius(36.f);
    L->SetCastShadows(false);
    L->RegisterComponent();
}
}

// ============================================================================
// Survey coordinates on the supplied 1024-square overhead. East is +Y,
// north is +X. Heights in centimetres are estimates from the ground views.
const TArray<TArray<FVector>>& SaltMap::CisternRoutes()
{
    static const TArray<TArray<FVector>> Lanes=[]{
        TArray<TArray<FVector>> Result;
        auto Path=[&](TArray<FVector> Line){
            for(auto& P:Line) P=FortPoint(P.X,P.Y,P.Z);
            Result.Add(MoveTemp(Line));
        };
        // Spawn, outer terrace, upper tunnel and B
        Path({{505,949,435},{420,949,435},{338,949,220},{228,949,220},{180,877,220},
              {180,755,220},{178,655,220},{178,510,220},{126,510,220},{126,397,220},
              {175,392,220},{214,348,220},{201,267,220},{205,156,220}});
        // Stair landing from upper tunnels down to lower mid
        Path({{178,510,220},{275,510,220},{305,510,220},{305,481,85},{305,452,-50},
              {328,440,-50},{408,440,-50},{461,440,-50}});
        // Suicide, middle doors, B cross and defender start
        Path({{505,949,435},{456,878,435},{456,713,435},{461,632,345},
              {461,596,345},{461,440,-50},{461,344,-50},{455,260,-50},{550,260,-50}});
        Path({{455,260,-50},{407,260,-50},{267,260,220},{201,267,220}});
        // Top mid into short, rising steps and the high side of A
        Path({{505,949,435},{624,889,435},{624,695,435},{616,685,435},{520,657,345},
              {513,652,345},{513,604,345},{525,549,345},{525,438,345},{641,438,345},
              {641,402,345},{641,340,495},{641,260,495},{641,186,495},{737,185,495},{818,206,495}});
        Path({{461,596,345},{513,604,345}});
        // Outer and inner long doors, corner, long road and A ramp
        Path({{624,695,435},{640,695,435},{708,695,215},{720,677,215},{720,619,215},{694,613,215},{684,538,215},{718,538,215},
              {778,538,215},{814,526,215},{878,526,215},{878,449,215},{878,329,215},{878,255,215},
              {878,232,215},{878,136,495},{878,104,495},{808,104,495},{818,206,495}});
        // Lower level passes under the short bridge at the same XY.
        Path({{550,260,-50},{641,260,-50},{700,260,-50},{846,260,215},{878,255,215}});
        Path({{878,526,215},{890,566,215},{890,640,-32},{890,677,-32}});
        return Result;
    }();
    return Lanes;
}

void AArenaState::BuildDustII()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem=false;
    Spawn=SaltMap::Start(Layout,0,0);
    const FLinearColor Sand(.78f,.61f,.41f),Lime(.82f,.72f,.53f),Ochre(.63f,.36f,.19f),Oak(.34f,.19f,.08f);
    auto Solid=[&](FVector At,FVector Size,FRotator Angle,const TCHAR* Kind,FLinearColor Paint,bool Timber=false){
        if(auto* C=Surface(At,Size,Paint,Timber?0:2,true)){
            C->SetWorldRotation(Angle);
            TagSaltSurface(C,Timber?ESaltMat::Wood:ESaltMat::Brick);
            C->ComponentTags.Add(FName(Kind));
            if(Timber) C->ComponentTags.Add(FCString::Strcmp(Kind,TEXT("FortGate"))==0?
                SaltBallistics::GateBoard:SaltBallistics::CrateShell);
        }
    };
    auto Rect=[&](double U,double V,double X,double Y,double Low,double High,const TCHAR* Kind,FLinearColor Paint){
        Solid(FortPoint((U+X)*.5,(V+Y)*.5,(Low+High)*.5),{(Y-V)*FortScale,(X-U)*FortScale,High-Low},
              FRotator::ZeroRotator,Kind,Paint);
    };
    auto Floor=[&](double U,double V,double X,double Y,double H){
        Rect(U,V,X,Y,-200,H,TEXT("FortFloor"),Sand);
    };
    auto Wall=[&](double U,double V,double X,double Y,double H=1100.){
        Rect(U,V,X,Y,-210,H,TEXT("FortWall"),Lime);
    };
    auto Rail=[&](double U,double V,double X,double Y,double Z,double H=87.){
        Rect(U,V,X,Y,Z,Z+H,TEXT("FortRail"),Ochre);
    };
    auto Beam=[&](double U,double V,double X,double Y,double Low,double High){
        Rect(U,V,X,Y,Low,High,TEXT("FortVault"),Lime);
    };
    auto Bank=[&](FVector A,FVector B,double Width,bool Steps=false){
        const FVector P=FortPoint(A.X,A.Y,A.Z),D=FortPoint(B.X,B.Y,B.Z)-P;
        const FRotator Tilt=D.Rotation();
        // Players travel on a continuous surface under the visible treads.
        Solid(P+D*.5-Tilt.RotateVector({0,0,20}),{D.Size()+5.,Width*FortScale,40},Tilt,
            Steps?TEXT("FortSteps"):TEXT("FortBank"),Sand);
    };
    auto Crate=[&](double U,double V,double Z,double Size=18.,double H=176.,double Yaw=0.){
        Solid(FortPoint(U,V,Z+H*.5),{Size*FortScale,Size*FortScale,H},{0,Yaw,0},TEXT("FortCrate"),Oak,true);
    };
    // Paired leaves with a walkable gap and a load-bearing stone header.
    auto Gate=[&](double U,double V,double Z,bool Vertical=false){
        for(double Sign:{-1.,1.}){
            const double Angle=U==706?39.:U==840?-37.:0.;
            const double Half=Angle!=0.?17.:10.;
            const double Off=Sign*(32.-Half*FMath::Cos(FMath::DegreesToRadians(Angle)));
            const double Swing=Half*FMath::Sin(FMath::DegreesToRadians(Angle));
            Solid(FortPoint(U+(Vertical?Swing:Off),V+(Vertical?Off:0),Z+175),
                {20,2.*Half*FortScale,350},{0,Vertical?90.+Sign*Angle:0.,0},TEXT("FortGate"),Oak,true);
        }
        Solid(FortPoint(U,V,Z+547),{10*FortScale,64*FortScale,362},{0,Vertical?90.:0.,0},
            TEXT("FortArch"),Lime);
    };

    // Attackers stand on the south ridge. Both forks descend away from it.
    Floor(420,713,648,988,435);
    Bank({338,948,220},{420,948,435},80);
    Wall(337,805,420,908,1340); Wall(335,780,389,810,1170);
    Wall(41,987,338,1014,987); Wall(338,984,663,1016,1110);
    Wall(646,860,668,1000); Wall(640,713,752,863);
    Wall(387,727,420,909,1240); Wall(378,642,387,730);
    Wall(382,720,437,745,1170);
    Wall(482,731,579,817,1410);
    Wall(469,749,591,800,1380);
    Wall(478,852,546,866,521);
    Crate(432,838,435,17,125); Crate(609,818,435,17,169);

    // Outside B, upper and lower tunnels. A two-flight stair drops 270 cm.
    Floor(53,802,338,987,220); Floor(68,597,268,802,220);
    Wall(42,801,68,991,954); Wall(54,590,68,805,1050);
    Wall(65,586,161,607); Wall(195,586,272,607);
    Wall(258,601,381,800,1235); Wall(258,795,338,815,1120);
    Wall(320,799,338,908,1015);
    Floor(161,530,195,607,220);
    Wall(119,530,161,599,942); Wall(195,530,263,599,942);
    Beam(161,533,195,602,590,890);
    Floor(49,473,286,532,220); Floor(104,360,148,473,220);
    Wall(33,458,53,548,974); Wall(47,436,104,473,958);
    Wall(47,530,161,552,932); Wall(193,530,302,551,932);
    Wall(88,359,104,473,921); Wall(148,406,272,473,994);
    Beam(48,473,149,530,700,774); Beam(166,473,247,530,700,774);
    Beam(263,473,287,530,700,774); Beam(104,408,148,473,635,765);
    Floor(286,510,324,532,220);
    Bank({305,510,220},{305,452,-50},38,true);
    Floor(286,411,437,452,-50); Floor(324,452,437,466,-50);
    Wall(257,315,412,411,1020); Wall(264,398,286,473,900);
    Wall(324,466,419,630,1190); Wall(303,531,333,649,1175);
    Beam(286,411,419,466,365,492); Beam(286,466,324,531,703,765);
    Wall(148,357,185,376,823); Wall(145,402,257,416,950);
    Wall(245,305,260,410,916);
    Floor(148,360,250,408,220);
    Crate(94,894,220,21,212); Crate(118,894,220,21,144); Crate(225,779,220);
    Crate(79,498,220,21,240); Crate(213,484,220,18,141); Crate(347,421,-50,17,173);

    // Western site, rear platform and window looking out over the climb from CT.
    Floor(42,214,252,360,220); Floor(144,95,252,214,220);
    Floor(57,24,144,182,302); Bank({100.5,214,220},{100.5,182,302},87);
    Wall(44,10,155,24,915); Wall(44,20,57,216,1030);
    Wall(144,22,161,95,900); Wall(146,84,255,96,1000);
    Wall(30,210,48,368,1050); Wall(44,353,91,371,970);
    Wall(246,93,264,137,1060); Wall(246,178,264,228,960);
    Wall(246,292,264,354,1050);
    Wall(246,137,264,178,303); Beam(246,137,264,178,565,960);
    Gate(253,260,220,true);
    Crate(143,228,220,19,152); Crate(108,61,302,22,213);
    Crate(108,61,515,18,135); Crate(228,183,220,17,160);
    Crate(81,172,302,16,164); Crate(229,321,220,18,128,-14);
    Rail(53,28,60,174,302); Rail(149,108,155,206,220,58);
    // The cut through the rock drops to the defender arcade.
    Floor(252,105,267,310,220);
    Bank({267,209,220},{407,209,-50},202);
    Wall(254,85,322,108,1150); Wall(322,95,368,129,970);
    Wall(366,104,459,149,859); Wall(445,108,621,135,840);
    Wall(255,303,410,331,860);
    Floor(407,129,613,307,-50); Floor(613,199,677,303,-50); Floor(410,307,500,440,-50);
    Wall(403,300,423,409,936); Wall(497,295,613,398,1115);
    Wall(500,126,613,199,1150);
    Beam(502,199,613,295,389,1125);
    Wall(407,394,429,406,805); Wall(493,394,506,406,807);
    Gate(461,400,-50); Wall(493,404,500,440,342);
    Crate(485,435,-50,20,208); Crate(275,198,206,16,151);
    Crate(522,214,-50,19,167); Crate(568,285,-50,17,143);
    // Lower mid falls away immediately beside the raised catwalk.
    Wall(416,466,437,590,1040);
    Bank({468.5,440,-50},{468.5,596,345},63);
    Floor(437,596,500,632,345);
    Bank({468.5,632,345},{468.5,713,435},63);
    Wall(408,466,437,598,1135); Wall(382,590,437,639,1120);
    Wall(375,632,437,675,1090); Wall(375,670,387,735,1170); Wall(376,648,435,675,1158);
    Floor(385,675,437,723,435);
    Wall(415,404,437,411,823);
    Floor(500,398,548,640,345); Floor(548,398,677,470,345);
    Rail(500,410,504,565,345,42); Rail(505,395,610,401,345,58);
    Wall(548,470,661,641,1245); Wall(670,307,689,481,1200);
    Floor(500,640,520,713,345);
    Bank({520,676.5,345},{616,676.5,435},73);
    Floor(616,640,640,713,435);
    Crate(570,700,392,15,126); Crate(535,487,345,14,150);
    // Short bridge. There are two traversable floors over the same crossing.
    Floor(613,132,677,199,495);
    Beam(613,199,677,303,397,495);
    Floor(613,303,677,340,495);
    Bank({641.5,402,345},{641.5,340,495},57,true);
    Wall(607,304,614,398,1010);
    Rail(613,199,617,301,495,69); Rail(672,231,677,303,495,65);
    Wall(613,116,777,135,1110); Wall(676,301,836,320,1070);
    Crate(662,326,495,14,181);
    // Raised A, low cross under short, sloping road and a separate uphill
    // entry. Thin perimeter stones leave the full lower street playable.
    Floor(677,135,846,225,495); Floor(776,57,846,135,495);
    Floor(677,225,700,301,-50);
    Bank({700,263,-50},{846,263,215},76);
    Rail(678,219,794,225,495,61); Rail(840,147,846,225,495,55);
    Wall(761,47,776,135,1120); Wall(771,45,948,57,1166);
    Wall(932,55,946,248,1193);
    Floor(846,57,932,136,495);
    Bank({889,136,495},{889,232,215},86);
    Floor(846,232,936,370,215); Wall(917,361,942,498,1000);
    Wall(928,235,982,249,995); Wall(967,246,984,376,978);
    Floor(936,246,968,371,215);
    Wall(923,360,978,377,1089);
    Crate(703,207,495,20,159); Crate(703,207,654,19,142);
    Crate(724,207,495,20,138); Crate(746,207,495,16,158);
    Crate(772,236,81,16,164,-5); Crate(792,104,495,17,112);
    Crate(921,338,215,18,140);
    // Long street terminates in a recessed pit. Its inner face can be held
    // from the raised lip of the door court.
    Wall(825,301,846,494,1120); Wall(919,365,934,530,1040);
    Floor(846,370,919,492,215); Floor(846,492,949,566,215);
    Wall(929,472,966,492,970); Wall(949,484,968,701,1010);
    Wall(918,469,932,492,1063); Wall(834,490,846,494,1100);
    Bank({902,566,215},{902,640,-32},94);
    Floor(855,640,949,700,-32);
    Wall(847,694,965,713,920);
    Floor(709,558,855,719,215);
    Rail(847,578,855,696,215,48);
    Wall(744,714,861,747,974); Wall(844,698,865,724,1018);
    Crate(810,690,215,19,135); Crate(939,515,215,17,203);
    // Long Doors. The north wall sets the back of the slatted crate.
    // Keep a clear southern lane and offset the two thresholds.
    Bank({640,676.5,435},{708,676.5,215},73);
    Floor(708,640,709,713,215); Floor(658,489,709,640,215);
    Floor(709,490,846,558,215);
    Wall(651,461,843,490,1084); Wall(636,471,661,639,1080); Wall(646,477,661,640,1080);
    Wall(700,486,712,506,1060); Wall(700,570,712,597,1000);
    Wall(710,558,834,600,1000);
    Wall(834,461,846,494,1081); Wall(834,558,846,585,1030);
    Gate(706,538,215,true); Gate(840,526,215,true);
    Beam(712,490,834,505,727,820); Beam(712,548,834,558,727,820);
    for(int I=0;I<4;++I) Beam(712+I*34,505,728+I*34,548,727,820);
    Solid(FortPoint(744,506,335),{26*FortScale,260,240},
          FRotator::ZeroRotator,TEXT("FortKeyCrate"),Oak,true);
    Crate(670,568,215,16,138);
    Crate(763,611,215,18,174); Crate(763,629,215,18,120);
    Crate(763,611,389,18,117);

    // Facade props sit off the routes. Only the cart bed and scooter body
    // need collision. Keep the spoke gaps, handlebars and awning open.
    Solid(FortPoint(906,434,301),{184,93,32},{0,180,0},TEXT("FortCart"),Oak,true);
    Solid(FortPoint(861,67,581),{184,93,32},{0,90,0},TEXT("FortCart"),Oak,true);
    auto Scooter=[&](FVector At,double Yaw){
        const FRotator Rotation(0,Yaw,0);
        auto Panel=[&](FVector Offset,FVector Size,const TCHAR* Name){
            if(auto* C=Surface(At+Rotation.RotateVector(Offset),Size,{.22f,.29f,.27f},1,true)){
                C->SetWorldRotation(Rotation);
                TagSaltSurface(C,ESaltMat::Metal);
                C->ComponentTags.Add(FName(Name));
            }
        };
        Panel({-48,0,48},{68,38,48},TEXT("FortScooter"));
        Panel({40,0,59},{10,34,58},TEXT("FortShield"));
    };
    Scooter(FortPoint(710,141,495),83);
    Scooter(FortPoint(54,307,220),5);

    // Rounded buttresses share the same radius and positions as the Blender cladding.
    auto Turret=[&](double U,double V,double Low,double High,double R){
        // Inscribed octagon approximated by intersecting oriented slabs.
        for(int I=0;I<4;++I)
            Solid(FortPoint(U,V,(High+Low)*.5),{1.848*R,.766*R,High-Low},
                  {0,45.*I,0},TEXT("FortSupport"),Lime);
    };
    Turret(613,397,345,1230,132); Turret(502,394,-50,1084,119);
    Turret(676,303,-50,1044,103); Turret(418,304,-50,895,128);
    Turret(844,311,215,1124,116); Turret(847,471,215,1160,104);
    Turret(144,588,220,1094,133); Turret(257,315,220,974,123);
    Turret(670,471,345,1230,113); Turret(490,753,435,1470,141);
    Turret(570,752,435,1470,141); Turret(476,805,435,1448,95);
    Turret(920,369,215,1216,105); Turret(614,148,495,1260,117);

    // Broken painted perimeter follows the actual plant radius. Read the
    // letters from the two approaches, even with the tactical display off.
    for(int I=0;I<2;++I){
        const FVector P=SaltMap::Site(Layout,I)+FVector(0,0,1);
        const FLinearColor Paint=I?FLinearColor(.035f,.35f,.53f):FLinearColor(.85f,.16f,.045f);
        auto Mark=[&](FVector A,FVector B,double W){
            BatchStatic((A+B)*.5,{(B-A).Size(),W,1.2},Paint,.04f,(B-A).Rotation());
        };
        const FVector R(SaltMap::SiteRadius(Layout),0,0);
        for(int J=0;J<40;++J)
            Mark(P+R.RotateAngleAxis(J*9.,FVector::UpVector),P+R.RotateAngleAxis(J*9.+7.6,FVector::UpVector),17);
        auto Stroke=[&](double A,double B,double C,double D){
            Mark(P+FVector(A,B,0),P+FVector(C,D,0),32);
        };
        if(!I){
            Stroke(-120,-96,120,0); Stroke(120,0,-120,96); Stroke(-32,-64,-32,64);
        }else{
            Stroke(-120,-74,120,-74);
            for(double X:{-120.,0.}){
                Stroke(X,-74,X,54); Stroke(X,54,X+32,88); Stroke(X+32,88,X+88,88);
                Stroke(X+88,88,X+120,54); Stroke(X+120,54,X+120,-74);
            }
        }
    }
    auto Glow=[&](double U,double V,double Z,float Cd){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.79f,.57f},Cd,1100.f);
    };
    Glow(740,528,593,163); Glow(812,526,600,141);
    // Sunlit paving reflects onto the gate leaves and the lower stonework.
    // Keep the falloff local so it cannot flatten the vault or the upper skyline.
    auto ReflectedSun=[&](double U,double V,double Z,float Cd,float Radius){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.82f,.63f},Cd,Radius);
    };
    ReflectedSun(870,525,396,85,770);
    ReflectedSun(684,538,384,56,655);
    ReflectedSun(733,535,467,41,530);
    ReflectedSun(879,450,420,62,825);
    Glow(128,489,564,215); Glow(217,501,555,172); Glow(172,562,479,125);
    Glow(304,475,411,177); Glow(366,440,234,147);
    Glow(552,251,279,215); Glow(638,245,260,162);
    // Local bounce beneath the garden awnings and beside the tiled fountain.
    // Limit the radius to the facade so the lanes retain their daylight contrast.
    auto CourtyardLight=[&](double U,double V,double Z){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.84f,.64f},24.f,435.f);
    };
    CourtyardLight(895,434,410); CourtyardLight(786,702,450);
    CourtyardLight(702,147,718); CourtyardLight(747,146,732);
    CourtyardLight(61,237,449); CourtyardLight(203,108,465);
    CourtyardLight(536,554,586); CourtyardLight(482,972,668);
    SaltSky(this,{-61,-16,0},{1.f,.92f,.82f},8.6f,{.81f,.83f,.84f},.011f);
    DressArena();
}

// ============================================================================
// Inferno (de_inferno) — Authentic Italian village specification:
// - Mid + Second Mid / Apartments (elevated plaster balcony, wallbangable drywall!)
// - Banana corridor (solid Brick outer walls, Sandstone Half-Wall, Wood Car/Logs) -> B Site Fountain
// - Arch & Boiler connectors -> Bombsite A courtyard + Pit + Graveyard
// ============================================================================
void AArenaState::BuildInferno()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Inferno"), 0, 0);

    const FLinearColor Cobble(.46f, .41f, .36f), Plaster(.78f, .64f, .46f), Brick(.54f, .25f, .17f);
    const FLinearColor WoodCrate(.48f, .30f, .14f), Roof(.60f, .24f, .15f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Cobblestone ground & solid brick village perimeter walls (impenetrable)
    SaltBox(*this, -2700, -2000, 2700, 2000, -80, 0, Cobble, 0, ESaltMat::Brick);
    SaltBox(*this, -2700, -2000, -2580, 2000, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2580, -2000, 2700, 2000, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2580, -2000, 2580, -1880, 0, 540, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2580, 1880, 2580, 2000, 0, 540, Brick, 0, ESaltMat::Brick);

    // T-Spawn bridge/ramp divider splitting Mid vs Alt-Mid (solid brick villa spine)
    SaltBox(*this, -1580, -760, -1440, -120, 0, 380, Brick, 0, ESaltMat::Brick);
    // Banana corridor (North-West -> North-East to B Site)
    SaltBox(*this, -1280, 420, 320, 560, 0, 400, Brick, 0, ESaltMat::Brick);       // South Banana brick wall
    SaltBox(*this, -1280, 1480, 320, 1600, 0, 400, Brick, 0, ESaltMat::Brick);     // North Banana brick wall
    SaltBox(*this, -560, 920, -440, 1260, 0, 112, Plaster, 0, ESaltMat::Sandstone);// Banana Half-Wall (wallbangable!)
    SaltBox(*this, -160, 680, -20, 880, 0, 115, WoodCrate, 5, ESaltMat::Wood);     // Banana Car/Logs cover
    SaltBox(*this, 180, 1120, 280, 1340, 0, 110, WoodCrate, 5, ESaltMat::Wood);    // Sandbags corner

    // Bombsite B (North-East): Central stone Fountain (Brick base) + Oranges/Newbox/Coffins (Wood)
    Panel({1260, 1280, 3}, {480, 480, 4}, SiteB, 1.4f, false);
    SaltBox(*this, 1160, 1180, 1360, 1380, 0, 88, Brick, 0, ESaltMat::Brick);      // Stone Fountain (impenetrable!)
    SaltBox(*this, 880, 940, 1010, 1080, 0, 125, WoodCrate, 5, ESaltMat::Wood);    // First Oranges
    SaltBox(*this, 880, 1100, 1010, 1220, 0, 125, WoodCrate, 5, ESaltMat::Wood);   // Second Oranges
    SaltBox(*this, 1520, 1440, 1660, 1580, 0, 165, WoodCrate, 5, ESaltMat::Wood);  // Newbox
    SaltBox(*this, 1680, 980, 1820, 1180, 0, 130, WoodCrate, 5, ESaltMat::Wood);   // Coffins / Construction cover
    // CT-to-B Church Archway divider (brick piers)
    SaltBox(*this, 680, 420, 800, 860, 0, 400, Brick, 0, ESaltMat::Brick);

    // Mid -> Arch & Boiler buildings (plaster drywall interiors — wallbangable!)
    SaltBox(*this, -640, -680, 460, -580, 0, 380, Plaster, 0, ESaltMat::Drywall);  // Boiler north plaster wall
    SaltBox(*this, 420, -680, 520, -140, 0, 380, Plaster, 0, ESaltMat::Drywall);   // Short/Arch corner plaster wall
    // Elevated Apartments Balcony overlooking Bombsite A (Z=160, drywall partitions — wallbangable!)
    SaltBox(*this, -960, -1880, 620, -1360, 0, 160, Plaster, 0, ESaltMat::Brick);
    SaltRampX(*this, -1380, -960, -1620, 320, 0, 160, Cobble, 0);                  // T Apartments Stairs
    SaltRampX(*this, 620, 1020, -1620, 320, 160, 0, Cobble, 0);                    // Balcony drop ramp to A Pit
    SaltBox(*this, -420, -1390, 540, -1350, 160, 260, Plaster, 0, ESaltMat::Drywall); // Wallbangable Apartments wall!
    SaltBox(*this, 120, -1860, 180, -1580, 160, 380, Plaster, 0, ESaltMat::Drywall);  // Interior Apartments divider
    SaltLamp(this, {-180, -1620, 340}, FLinearColor(1.f, .82f, .55f), 2400.f, 950.f);

    // Bombsite A Courtyard + Default Crates + Pit & Graveyard cover
    Panel({1360, -1180, 3}, {480, 480, 4}, SiteA, 1.4f, false);
    SaltBox(*this, 1240, -1240, 1370, -1110, 0, 130, WoodCrate, 5, ESaltMat::Wood); // Default A crate
    SaltBox(*this, 1380, -1100, 1500, -980, 0, 185, WoodCrate, 5, ESaltMat::Wood);  // Quad stack
    SaltBox(*this, 1840, -1560, 1980, -1360, 0, 120, Roof, 5, ESaltMat::Wood);      // Pit / Graveyard wood cover
    SaltBox(*this, 960, -860, 1100, -740, 0, 115, WoodCrate, 5, ESaltMat::Wood);    // Truck / Porch cover

    SaltSky(this, FRotator(-34, 42, 0), FLinearColor(1.f, .84f, .64f), 6.0f, FLinearColor(.90f, .68f, .48f), 0.015f);
    DressArena();
}

// ============================================================================
// Nuke (de_nuke) — Authentic vertical stacked power-plant specification:
// - Upper Bombsite A (Z=260) directly stacked above Lower Bombsite B (Z=0)!
// - Lobby -> Squeaky Door & Hut (wallbangable Sheet Metal!) -> A Site
// - Twin Reactor Silos (impenetrable Brick/Heavy Steel core) + Heaven catwalk (Z=420)
// - Outside Yard with Red Container / Garage (wallbangable Sheet Metal) + Secret stairs to B
// - Ramp Room connecting Lobby/A directly down to Lower B Containment
// ============================================================================
void AArenaState::BuildNuke()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Nuke"), 0, 0);

    const FLinearColor Concrete(.30f, .33f, .37f), BrickWall(.24f, .26f, .30f), Steel(.18f, .23f, .30f);
    const FLinearColor Yellow(.90f, .68f, .12f), RedBox(.72f, .18f, .14f), BlueBox(.16f, .38f, .58f);
    const FLinearColor SiteA(.96f, .42f, .10f), SiteB(.14f, .76f, 1.f);

    // Lower deck (B Site + Yard + Spawns) & heavy masonry perimeter (impenetrable Brick)
    SaltBox(*this, -2600, -1900, 2600, 1900, -80, 0, Concrete, 0, ESaltMat::Brick);
    SaltBox(*this, -2600, -1900, -2480, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, 2480, -1900, 2600, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, -2480, -1900, 2480, -1780, 0, 720, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, -2480, 1780, 2480, 1900, 0, 720, BrickWall, 0, ESaltMat::Brick);

    // Upper Bombsite A Reactor Deck (Z=260) directly stacked above Lower Bombsite B (Z=0)!
    // Sheet-metal floor grate center allows vertical A-to-B wallbangs!
    SaltBox(*this, 60, -960, 1480, 560, 232, 260, Steel, 1, ESaltMat::Metal);
    Panel({760, -240, 263}, {440, 440, 4}, SiteA, 1.5f, false);
    Panel({760, 240, 3}, {440, 440, 4}, SiteB, 1.5f, false);

    // Iconic Twin Nuclear Reactor Silos (heavy impenetrable core on A and B)
    SaltBox(*this, 640, -340, 880, -120, 260, 470, Yellow, 1, ESaltMat::Brick);
    SaltBox(*this, 640, 120, 880, 360, 0, 232, Yellow, 1, ESaltMat::Brick);

    // A-Site Hut & Squeaky Sheet-Metal Enclosure (iconic CS wallbangable sheet metal!)
    SaltBox(*this, 60, -480, 340, -445, 260, 470, Steel, 5, ESaltMat::Metal);      // Hut north sheet metal
    SaltBox(*this, 310, -445, 340, -180, 260, 470, Steel, 5, ESaltMat::Metal);     // Hut east wall (wallbangable!)
    SaltBox(*this, 60, -880, 90, -680, 260, 460, BlueBox, 5, ESaltMat::Metal);     // Squeaky metal door

    // Heaven Catwalk overlooking Bombsite A (Z=420) + Ramp from CT side
    SaltBox(*this, 1280, -960, 1620, 220, 396, 420, Steel, 1, ESaltMat::Metal);
    SaltRampY(*this, 1450, 220, 620, 260, 420, 260, Steel, 1);

    // West Lobby Ramp (ground -> Upper A) & East CT Ramp (ground -> Upper A)
    SaltRampX(*this, -540, 60, -260, 340, 0, 260, Concrete, 0);
    SaltRampX(*this, 2080, 1480, -260, 340, 0, 260, Concrete, 0);

    // North Ramp Room connecting Lobby directly to Lower B Containment (Z=0)
    SaltBox(*this, -180, -1780, -60, -960, 0, 420, BrickWall, 0, ESaltMat::Brick);
    SaltBox(*this, 320, -1380, 460, -1180, 0, 130, BlueBox, 5, ESaltMat::Metal);   // Ramp headshot box

    // Lower Bombsite B Interior Lighting & Wallbangable Toxic / Control Metal Partitions
    SaltLamp(this, {760, 240, 195}, FLinearColor(.75f, .92f, 1.f), 3200.f, 1250.f);
    SaltLamp(this, {260, 120, 195}, FLinearColor(1.f, .86f, .52f), 2600.f, 1050.f);
    SaltBox(*this, 220, -80, 252, 340, 0, 230, Steel, 5, ESaltMat::Metal);         // B Double-door metal partition
    SaltBox(*this, 1180, -60, 1212, 320, 0, 230, Steel, 5, ESaltMat::Metal);       // Control room metal wall

    // Outside Yard (South lane): Red Container, Garage, & Silo boxes (wallbangable Sheet Metal!)
    SaltBox(*this, -420, 1040, 20, 1220, 0, 165, RedBox, 5, ESaltMat::Metal);      // Iconic Red Container
    SaltBox(*this, 560, 1120, 960, 1300, 0, 165, BlueBox, 5, ESaltMat::Metal);     // Blue Container
    SaltBox(*this, -960, 740, -760, 960, 0, 175, Yellow, 5, ESaltMat::Metal);      // Marshmallow Silo crate
    SaltBox(*this, 1440, 920, 1760, 1120, 0, 165, Steel, 5, ESaltMat::Metal);      // Garage cover

    SaltSky(this, FRotator(-46, 68, 0), FLinearColor(.92f, .96f, 1.f), 5.4f, FLinearColor(.68f, .76f, .84f), 0.012f);
    DressArena();
}

// ============================================================================
// Office (cs_office) — Authentic winter hostage-rescue specification:
// - Exterior snow courtyard (CT Spawn + Rescue Zone) + impenetrable Brick facade
// - Garage, Main Front Hall, and Long Hall entrances into corporate interior
// - Paper Room, Projector Room, Conference Room, Cubicle Farm (wallbangable Drywall & Wood!)
// - Two Hostages in East Interior Offices (Projector & Paper/Back Office)
// ============================================================================
void AArenaState::BuildOffice()
{
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Office"), 0, 0);

    const FLinearColor Snow(.82f, .86f, .92f), Carpet(.24f, .29f, .36f), Brick(.48f, .24f, .20f);
    const FLinearColor Drywall(.80f, .78f, .72f), DeskWood(.46f, .30f, .16f), MetalVan(.24f, .32f, .40f);
    const FLinearColor RescueCol(.14f, 1.f, .46f), HostageCol(1.f, .76f, .14f);

    // Exterior snow courtyard (West) + interior corporate carpet (East)
    SaltBox(*this, -2500, -1800, -160, 1800, -80, 0, Snow, 2, ESaltMat::Brick);
    SaltBox(*this, -160, -1800, 2500, 1800, -80, 0, Carpet, 0, ESaltMat::Brick);
    // Solid Brick exterior perimeter walls (impenetrable!)
    SaltBox(*this, -2500, -1800, -2380, 1800, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, 2380, -1800, 2500, 1800, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2380, -1800, 2380, -1680, 0, 520, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -2380, 1680, 2380, 1800, 0, 520, Brick, 0, ESaltMat::Brick);

    // CT Rescue Zone in West snow courtyard + parked van & crates
    Panel(SaltMap::RescueZone(TEXT("Office")) + FVector(0, 0, 3), {480, 480, 4}, RescueCol, 1.6f, false);
    SaltBox(*this, -1380, -680, -1040, -480, 0, 145, MetalVan, 5, ESaltMat::Metal); // Parked swat van
    SaltBox(*this, -1240, 560, -1060, 740, 0, 115, DeskWood, 5, ESaltMat::Wood);    // Snow courtyard crates
    SaltBox(*this, -760, -120, -640, 120, 0, 115, DeskWood, 5, ESaltMat::Wood);     // Fountain/planter box

    // Solid Brick building facade separating snow courtyard from office interior
    // Three wide entrances: North Garage (Y=1020..1460), Center Lobby (Y=-220..220), South Long Hall (Y=-1460..-1020)
    SaltBox(*this, -240, -1680, -120, -1460, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, -1020, -120, -220, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, 220, -120, 1020, 0, 400, Brick, 0, ESaltMat::Brick);
    SaltBox(*this, -240, 1460, -120, 1680, 0, 400, Brick, 0, ESaltMat::Brick);

    // Interior Office Drywall Partitions (ALL wallbangable Drywall — iconic cs_office gunplay!)
    // Main Corridor walls dividing North (Paper / Garage), Center (Cubicles / Conference), South (Projector / Long Hall)
    SaltBox(*this, 180, -560, 960, -515, 0, 360, Drywall, 0, ESaltMat::Drywall);    // South corridor drywall
    SaltBox(*this, 180, 515, 960, 560, 0, 360, Drywall, 0, ESaltMat::Drywall);      // North corridor drywall
    SaltBox(*this, 960, -1260, 1005, -860, 0, 360, Drywall, 0, ESaltMat::Drywall);  // Projector room wall (wallbangable!)
    SaltBox(*this, 960, 860, 1005, 1260, 0, 360, Drywall, 0, ESaltMat::Drywall);    // Paper room wall (wallbangable!)
    SaltBox(*this, 1540, -320, 1585, 320, 0, 360, Drywall, 0, ESaltMat::Drywall);   // T-Spawn center divider

    // Cubicle Farm, Paper Pallets & Conference Desks (wallbangable Wood & Drywall!)
    for (double X : {260.0, 680.0, 1180.0})
    {
        SaltBox(*this, X - 65, -180, X + 65, -60, 0, 108, DeskWood, 5, ESaltMat::Wood);
        SaltBox(*this, X - 65, 60, X + 65, 180, 0, 108, DeskWood, 5, ESaltMat::Wood);
    }
    SaltBox(*this, 420, -1160, 560, -980, 0, 112, DeskWood, 5, ESaltMat::Wood);     // Long Hall desks
    SaltBox(*this, 420, 980, 560, 1160, 0, 118, DeskWood, 5, ESaltMat::Wood);       // Paper pallets
    SaltBox(*this, 1560, -1020, 1700, -860, 0, 112, DeskWood, 5, ESaltMat::Wood);   // Projector table
    SaltBox(*this, 1620, 840, 1780, 1020, 0, 112, DeskWood, 5, ESaltMat::Wood);     // Back office desk

    // Hostage room beacons & warm overhead office lights
    Panel({1280, -760, 3}, {260, 260, 4}, HostageCol, 1.4f, false);
    Panel({1380, 720, 3}, {260, 260, 4}, HostageCol, 1.4f, false);
    SaltLamp(this, {580, 0, 320}, FLinearColor(1.f, .95f, .86f), 2800.f, 1300.f);
    SaltLamp(this, {1320, -760, 320}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);
    SaltLamp(this, {1380, 720, 320}, FLinearColor(1.f, .92f, .80f), 2600.f, 1100.f);

    SaltSky(this, FRotator(-32, 35, 0), FLinearColor(.88f, .93f, 1.f), 5.2f, FLinearColor(.78f, .84f, .92f), 0.016f);
    DressArena();
}
