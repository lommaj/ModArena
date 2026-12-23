#include "Saltworks.h"
#include "ArenaLighting.h"
#include "Conversion/SaltBallistics.h"
#include "ArenaMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Saltworks
{
// All permanent obstacles are authored as edge coordinates in centimeters.
// TestSaltworks.py reads these tables and the route polylines directly.
struct FVolume { double X0,Y0,X1,Y1,Bottom,Top; int32 Kind; };
static constexpr FVolume Volumes[]={
    {-4300,-2850,4300,2850,-65,0,6},
    {-4300,-2850,-4200,2850,0,825,0},
    {4200,-2850,4300,2850,0,705,0},
    {-4200,-2850,4200,-2750,0,585,0},
    {-4200,2750,4200,2850,0,790,0},
    // Unloading sheds screen both entries without sharing a direct lane.
    {-3380,-510,-3160,1370,0,385,0},
    {-4200,-510,-3160,1370,385,425,5},
    {3070,-1550,3290,390,0,354,0},
    {3070,-1550,4200,390,354,394,5},
    {-3040,-1740,-2690,-1280,0,312,5},
    {-2780,260,-2300,1210,0,245,0},
    {-2910,2080,-2540,2540,0,180,1},
    {2300,-1510,2520,-780,0,318,0},
    {1950,-420,2510,-60,0,225,5},
    {3000,1170,3340,1820,0,300,0},
    {2330,1050,2470,1510,0,204,0},
    // The inspection bridge, its stone piers and staggered low parapets.
    {-1340,-1310,1050,-810,320,360,0},
    {-1170,-1300,-1060,-820,0,320,0},
    {800,-1300,910,-820,0,320,0},
    {-1310,-1310,-535,-1270,360,466,0},
    {-250,-850,610,-810,360,456,0},
    {220,-1310,1015,-1270,360,469,0},
    {-1300,-850,-900,-810,360,500,0},
    {1630,-2220,1880,-2080,0,214,5},
    {1230,-1810,1500,-1480,0,152,0},
    {2510,-2520,2780,-2140,0,295,0},
    // West cooling chamber and a separate east hall. The slot between them
    // admits direct sun and connects the low run to the central salt beds.
    {-1800,510,-1270,680,0,355,0},
    {-820,510,-180,680,0,355,0},
    {-1800,1490,-1630,1650,0,355,0},
    {-1360,1490,-540,1650,0,355,0},
    {-350,1490,-180,1650,0,355,0},
    {-1820,490,-150,1670,355,395,0},
    {180,490,720,660,0,413,0},
    {1020,490,1580,660,0,413,0},
    {190,1410,450,1660,0,413,5},
    {1260,1330,1570,1510,0,413,0},
    {190,2120,520,2280,0,413,0},
    {1150,2120,1570,2280,0,413,0},
    {165,470,1590,2300,413,458,0},
    {1830,1030,1990,1450,0,245,5},
    {-1680,1950,-1180,2170,0,250,0},
    {-360,1860,-20,2170,0,170,1},
    {1750,2140,2010,2520,0,265,0}
};

struct FPan { double X,Y,W,D,H; int32 Tint; };
static constexpr FPan Pans[]={
    {-1480,-1690,542,502,36,0},
    {-936,-1690,542,502,71,1},
    {-392,-1690,542,502,106,2},
    {414,-1690,518,502,125,2},
    {934,-1690,518,502,90,0},
    {-1590,-248,476,620,105,1},
    {-1112,-248,476,620,70,2},
    {-634,-248,476,620,35,0},
    {501,-278,507,620,35,2},
    {1010,-278,507,620,70,0},
    {1519,-278,507,620,105,1}
};

struct FRise { double From,To,Y,Width,Height; };
static constexpr FRise Rises[]={{-2160,-1340,-1060,500,360},{1870,1050,-1060,500,360}};

static const TArray<TArray<FVector>> Lanes={
    {{-3730,-1060,0},{-2160,-1060,0},{-1340,-1060,360},{1050,-1060,360},{1870,-1060,0},{2030,-1060,0},{2030,-1790,0}},
    {{-3730,1800,0},{-2240,1800,0},{-2240,1080,0},{830,1080,0},{830,1820,0}},
    {{-2450,-1060,0},{-2450,-2270,0},{1050,-2270,0},{1050,-2020,0},{2030,-2020,0},{2030,-1790,0}},
    {{-2240,1800,0},{-2240,2450,0},{830,2450,0},{830,1820,0}},
    {{3650,-1790,0},{2030,-1790,0}},
    {{3650,710,0},{2220,710,0},{2220,1820,0},{830,1820,0}},
    {{2030,-1790,0},{2690,-1790,0},{2690,1820,0},{830,1820,0}},
    {{0,-2270,0},{0,1080,0}}
};

void VisitRoutes(TFunctionRef<void(const TArray<FVector>&)> Connect)
{
    // Primary paths, site-to-site rotation and the two sheltered exits.
    for(int32 Index:{0,1,4,5,6}) Connect(Lanes[Index]);
    for(int32 Side:{0,1}){
        const FVector Spawn=Start(Side,0);
        const int32 Exit=Side?4:0;
        Connect({Lanes[Exit][0],FVector(Spawn.X,Spawn.Y,0),Lanes[Exit+1][0]});
        // Leave room to pass a stationary player in the first slot.
        const FVector Mate=Start(Side,1);
        const FVector Feet(Mate.X,Mate.Y,0);
        const FVector Bypass=Feet+FVector(Side?-145.:145.,0,0);
        Connect({Feet,Bypass});
        Connect({Lanes[Exit][0],Bypass,Lanes[Exit+1][0]});
    }
}

static void Probe(AArenaState* Arena)
{
    UWorld* World=Arena->GetWorld();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SaltworksCheck),false);
    // The complete collision layout lives on the state. Ignore remote runners
    // too, including simulated proxies that have no controller on this machine.
    for(TActorIterator<AActor> It(World);It;++It){
        AActor* Actor=*It;
        if(Actor!=Arena && (Actor->IsA<APawn>() || Actor->HasAnyFlags(RF_Transient) ||
            Cast<APawn>(Actor->GetOwner()))) Params.AddIgnoredActor(Actor);
    }
    int32 Checks=0,Failed=0;
    auto Check=[&](bool Ok,const TCHAR* Kind,FVector At){
        ++Checks;
        if(Ok) return;
        ++Failed;
        UE_LOG(LogTemp,Error,TEXT("SALTWORKS %s near %s"),Kind,*At.ToString());
    };
    const FCollisionShape Body=FCollisionShape::MakeCapsule(34,88);
    auto Segment=[&](FVector A,FVector B){
        FHitResult Hit;
        const FVector Up(0,0,100);
        const bool Open=!World->SweepSingleByChannel(Hit,A+Up,B+Up,FQuat::Identity,ECC_Pawn,Body,Params);
        Check(Open,TEXT("blocked"),Open?B:Hit.Location);
        const int32 Count=FMath::Max(1,FMath::CeilToInt((B-A).Size()/65.));
        for(int32 I=0;I<=Count;++I){
            const FVector At=FMath::Lerp(A,B,double(I)/Count);
            const bool Floor=World->LineTraceSingleByChannel(Hit,At+Up,At-FVector(0,0,5),ECC_Pawn,Params);
            Check(Floor && Hit.Distance>97 && Hit.ImpactNormal.Z>.78,TEXT("support"),At);
        }
    };
    for(const auto& Path:Lanes) for(int32 I=1;I<Path.Num();++I) Segment(Path[I-1],Path[I]);
    for(int32 I=0;I<2;++I){
        for(int32 J=0;J<Slots;++J){
            const FVector P=Start(I,J);
            Check(!World->OverlapBlockingTestByChannel(P,FQuat::Identity,ECC_Pawn,Body,Params),TEXT("spawn"),P);
            Segment({P.X,P.Y,0},Lanes[I?4:0][0]);
            Segment({P.X,P.Y,0},Lanes[I?5:1][0]);
            for(const FVector From:{Site(0),Site(1),FVector(0,-1060,360),FVector(0,1080,0)}){
                Check(World->LineTraceTestByChannel(From+FVector(0,0,156),P+FVector(0,0,64),ECC_Pawn,Params),
                      TEXT("exposed start"),P);
            }
        }
        for(int32 J=0;J<16;++J){
            const double Angle=J*PI/8.;
            Segment(Site(I),Site(I)+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*SiteRadius);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("SALTWORKS check total=%d failed=%d"),Checks,Failed);
}

static void Atmosphere(AArenaState* Arena)
{
    auto* Sky=NewObject<USkyAtmosphereComponent>(Arena);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetSkyLuminanceFactor({1.5f,1.6f,1.65f});
    Sky->SetMieScatteringScale(.0065f);
    Sky->RegisterComponent();
    auto* Sun=NewObject<UDirectionalLightComponent>(Arena);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-42,56,0));
    Sun->SetAtmosphereSunLight(true);
    Sun->SetLightSourceAngle(1.45f);
    Sun->SetDynamicShadowDistanceMovableLight(17400);
    Sun->SetLightColor({1.f,.882f,.719f});
    Sun->SetIntensity(6.8f);
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();
    auto* Fill=NewObject<USkyLightComponent>(Arena);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(1.48f);
    Fill->SetRealTimeCapture(false);
    Fill->RegisterComponent();
    auto* Dust=NewObject<UExponentialHeightFogComponent>(Arena);
    Dust->SetMobility(EComponentMobility::Movable);
    Dust->SetFogDensity(.022f);
    Dust->SetFogHeightFalloff(.2f);
    Dust->SetStartDistance(1230);
    Dust->SetFogInscatteringColor({.89f,.67f,.45f});
    Dust->SetFogMaxOpacity(.43f);
    Dust->RegisterComponent();
}
}

void AArenaState::BuildSaltworks()
{
    Spawn=Saltworks::Start(0,0);
    const bool Draw=GetNetMode()!=NM_DedicatedServer;
    const FLinearColor Lime(1.67f,1.50f,1.27f),Iron(.06f,.085f,.09f),Green(.16f,.50f,.49f);
    const FLinearColor Amber(.96f,.34f,.046f),Ivory(.94f,.92f,.79f),Rust(.85f,.46f,.22f);
    const FLinearColor Salt(1.86f,1.94f,1.94f),Sea(.02f,.48f,.47f);
    for(const auto& Box:Saltworks::Volumes){
        const FVector At((Box.X0+Box.X1)*.5,(Box.Y0+Box.Y1)*.5,(Box.Bottom+Box.Top)*.5);
        const FVector Size(Box.X1-Box.X0,Box.Y1-Box.Y0,Box.Top-Box.Bottom);
        const auto Color=Box.Kind==5?Green:Box.Kind==1?Rust:Lime;
        auto* Wall=Surface(At,Size,Color,Box.Kind);
        // Only upright, hollow corrugated screens. Roofs and structural walls stay solid.
        if(Wall && Box.Kind==5 && Box.Bottom==0 && FMath::Min(Size.X,Size.Y)<=190.)
            Wall->ComponentTags.AddUnique(SaltBallistics::CoverTag);
    }
    for(const auto& R:Saltworks::Rises){
        const FVector A(R.From,R.Y,0),D(R.To-R.From,0,R.Height);
        const FRotator Tilt=D.Rotation();
        Surface(A+D*.5-Tilt.RotateVector(FVector(0,0,24)),{D.Size(),R.Width,48},Lime,0)->SetWorldRotation(Tilt);
        for(int J=1;J<16;++J){
            const double H=R.Height*J/16-12;
            Surface({A.X+D.X*(J+.5)/16,A.Y,H*.5},{FMath::Abs(D.X)/16,R.Width-.5,H},Lime,0);
        }
        if(Draw) for(double S:{-1.,1.})
            Panel(A+D*.5+FVector(0,S*(R.Width*.5-19),1.1),{D.Size(),11,1},Amber,0,false)->SetWorldRotation(Tilt);
    }
    // Walkable mineral terraces. A single collision box carries each whole
    // pan, including its lip. The wet surface and salt crust sit above it.
    FRandomStream Grain(92711);
    for(const auto& P:Saltworks::Pans){
        Surface({P.X,P.Y,P.H*.5},{P.W,P.D,P.H},Salt,0);
        if(!Draw) continue;
        const FLinearColor Brine=P.Tint==0?FLinearColor(.17f,.81f,.77f):
            P.Tint==1?FLinearColor(1.5f,.65f,.5f):FLinearColor(.27f,.57f,.7f);
        auto* Water=Surface({P.X,P.Y,P.H+.6},{P.W-45,P.D-46,1},Brine,4,false);
        Water->SetCastShadow(false);
        if(auto* Mat=Cast<UMaterialInstanceDynamic>(Water->GetMaterial(0))){
            Mat->SetScalarParameterValue(TEXT("Metal"),.16f);
            Mat->SetScalarParameterValue(TEXT("Wetness"),1.16f);
        }
        for(double Side:{-1.,1.}){
            Surface({P.X+Side*(P.W*.5-12),P.Y,P.H+2},{24,P.D,4},Salt,0,false);
            Surface({P.X,P.Y+Side*(P.D*.5-12),P.H+2},{P.W-48,24,4},Salt,0,false);
            for(int J=0;J<5;++J){
                const double X=P.X+Grain.FRandRange(-179,179);
                const double Y=P.Y+Side*(P.D*.5-Grain.FRandRange(13,35));
                Boulder({X,Y,P.H+2},{Grain.FRandRange(25,80),Grain.FRandRange(13,47),Grain.FRandRange(5,15)},
                    FRotator(0,Grain.FRandRange(-20,20),0),Salt*1.7f);
            }
        }
    }
    // Contain a boosted jump above the visible walls. No interior clipping planes.
    for(double Side:{-1.,1.}){
        auto* End=Panel({Side*4250,0,1050},{100,5700,2100},Iron);
        auto* Rim=Panel({0,Side*2800,1050},{8400,100,2100},Iron);
        for(auto* Part:{End,Rim}){
            Part->SetHiddenInGame(true);
            Part->SetCastShadow(false);
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltworksCheck"))){
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
            [this](){ Saltworks::Probe(this); }));
    }
    UE_LOG(LogTemp,Display,TEXT("SALTWORKS geometry sites=2 starts=16 pans=11 lanes=8"));
    if(!Draw) return;
    Saltworks::Atmosphere(this);

    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Pipe=[&](FVector A,FVector B,double Width,FLinearColor Tone){
        const FVector Span=B-A;
        auto* Tube=Panel((A+B)*.5,{Width,Width,Span.Size()},Tone,0,false);
        if(Cylinder) Tube->SetStaticMesh(Cylinder);
        Tube->SetWorldRotation(FQuat::FindBetweenNormals(FVector::UpVector,Span.GetSafeNormal()));
    };
    auto Text=[&](FVector P,double Yaw,const TCHAR* Words,double Size,FColor Ink=FColor(251,231,188)){
        auto* Sign=NewObject<UTextRenderComponent>(this);
        Sign->SetWorldLocationAndRotation(P,FRotator(0,Yaw,0));
        Sign->SetHorizontalAlignment(EHTA_Center);
        Sign->SetVerticalAlignment(EVRTA_TextCenter);
        Sign->SetWorldSize(float(Size));
        Sign->SetText(FText::FromString(Words));
        Sign->SetTextRenderColor(Ink);
        Sign->SetCastShadow(false);
        Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Sign->RegisterComponent();
    };
    auto Fixture=[&](FVector P,FLinearColor C){
        Panel(P,{180,32,10},Iron,0,false);
        Panel(P-FVector(0,0,7),{163,21,5},C,5,false);
        auto* Lamp=NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation(P-FVector(0,0,42));
        Lamp->SetLightColor(C);
        Lamp->SetIntensity(3250);
        Lamp->SetAttenuationRadius(810);
        Lamp->SetSourceRadius(39);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    };
    // A and B are floor-level work circles with unobstructed approaches.
    for(int I=0;I<2;++I){
        const FVector O=Saltworks::Site(I);
        const auto Hue=I?Sea:Amber;
        Surface(O-FVector(0,0,1),{455,455,3},I?Salt:Lime,0,false);
        for(int J=0;J<24;++J){
            const double A=J*PI/12.;
            const FVector D(FMath::Cos(A),FMath::Sin(A),0);
            Panel(O+D*Saltworks::SiteRadius+FVector(0,0,1.5),{20,43,1.5},J%6?Hue:Ivory,.65f,false)
                ->SetWorldRotation(D.Rotation());
        }
        for(double S:{-1.,1.}) for(double T:{-1.,1.})
            Panel(O+FVector(S*199,T*199,1.5),{27,27,1.5},Hue,.3f,false);
    }
    // A paint stencil is visible from both the upper crossing and the north lane.
    Surface({2020,-2736,276},{802,24,323},Rust,1,false);
    Panel({2020,-2719,276},{764,14,284},Amber,.12f,false);
    Text({2020,-2709,304},90,TEXT("A   /   01"),169);
    Text({2020,-2709,187},90,TEXT("SALTERN"),58);
    Panel({1125,1672,424},{170,1254,74},Green,.16f,false)->SetWorldRotation(FRotator(0,90,0));
    Panel({1594,1840,322},{12,415,136},Green,.32f,false);
    Text({1603,1840,322},0,TEXT("B   /   02"),88);
    Panel({163,1080,323},{14,426,131},Green,.29f,false);
    Text({153,1080,323},180,TEXT("B   /   02"),88);
    Panel({835,2298,334},{596,16,128},Green,.27f,false);
    Text({835,2309,334},90,TEXT("B   /   02"),87);
    // A clear walking line runs beneath each of the hanging sign boards.
    for(double Y:{875.,1285.,1635.,2045.}){
        const double X=Y<1500?166.:1570.;
        Pipe({X,Y,373},{X,Y,422},8,Iron);
    }
    for(double X:{615.,1055.}) Pipe({X,2288,380},{X,2288,421},8,Iron);
    // Evaporation lines and shade louvers run along the roofs, away from gameplay.
    Surface({-1000,1080,-1},{1634,1050,3},Lime,4,false);
    Surface({880,1080,-1},{1390,793,3},Salt,0,false);
    for(double X:{-1575.,-1020.,-474.}){
        Surface({X,1080,330},{56,1050,45},Rust,1,false);
        Panel({X,491,377},{48,12,34},Green,.15f,false);
    }
    for(double X:{-1330.,-705.}) Fixture({X,1080,339},FLinearColor(.8f,1.f,.97f));
    Fixture({886,1060,397},FLinearColor(.72f,.94f,1.f));
    Fixture({830,1800,397},FLinearColor(1,.73f,.36f));
    for(double Y:{742.,1400.}){
        Pipe({-1770,Y,291},{-180,Y,291},25,Green);
        for(int J=0;J<=6;++J){
            const double X=-1720.+250*J;
            Pipe({X-6,Y,291},{X+6,Y,291},34,Iron);
            Pipe({X,Y,297},{X,Y,353},7,Iron);
        }
    }
    // The room side of each starting screen gives directions to both exits.
    for(int I=0;I<2;++I){
        const double X=I?3293.:-3383.,Y=I?-610.:430.,S=I?1.:-1.;
        for(double T:{-1.,1.}){
            const double C=Y+T*504;
            Panel({X,C,169},{9,353,119},T<0?Amber:Sea,.39f,false);
            Text({X+S*7,C,168},I?0.:180.,T<0?TEXT("A  /  01"):TEXT("B  /  02"),72);
            Panel({X,C,270},{12,322,12},Ivory,2,false);
        }
        Surface({X,Y,141},{10,439,240},Iron,5,false);
        Text({X+S*7,Y,140},I?0.:180.,I?TEXT("EAST"):TEXT("WEST"),91);
    }
    // Low work light on the sheltered glass alcove. The pane owns its own frame.
    Panel({1050,2746,115},{299,7,222},Iron,0,false);
    Panel({1050,2741,105},{258,6,131},Green,.34f,false);
    Panel({1050,2723,234},{290,61,9},Ivory,2,false);

    // Tall windcatchers pick out the south edge over the chamber roofs.
    // A repeated set of inset vents distinguishes these from the north towers.
    for(double X:{-3180.,-1140.,-390.,1040.,2380.}){
        const double H=Grain.FRandRange(1010,1630);
        Surface({X,3110,H*.5},{459,531,H},Lime,0,false);
        for(double Shift:{-181.,181.}) Surface({X+Shift,2833,H-207},{45,79,445},Salt,0,false);
        Panel({X,2834,H-202},{331,34,356},Iron,0,false);
        for(int J=0;J<9;++J)
            Surface({X,2804,H-355.+38*J},{320,84,13},Rust,1,false)
                ->SetWorldRotation(FRotator(0,0,20));
        Surface({X,3110,H+12},{537,637,34},Salt,0,false);
        Surface({X,3110,H-416},{492,587,42},Green,5,false);
    }
    // Desert rim, mineral bins and hoist lines beyond the north wall.
    for(int J=-4;J<=4;++J){
        const double X=J*1100.,H=Grain.FRandRange(750,1920);
        Boulder({X,-4360,H*.28},{2010,2250,H},{-11,J*14.,8},Lime);
    }
    for(double X:{-2300.,-1710.,-1120.}){
        Pipe({X,-3270,0},{X,-3270,1070},485,Salt);
        for(double Z:{619.,990.,1063.}) Pipe({X,-3270,Z-11},{X,-3270,Z+11},501,Rust);
        Pipe({X,-3270,1080},{X,-3270,1135},172,Iron);
        Pipe({X,-3020,631},{X,-3020,1010},24,Green);
    }
    for(double X:{-2730.,-100.,2460.}){
        Pipe({X,-2880,0},{X,-2880,1060},28,Iron);
        Pipe({X-18,-3070,1010},{X-18,-2820,1010},12,Rust);
    }
    for(double Y:{-2840.,-2980.}) for(double End:{-100.,2460.}){
        const double Begin=End<0?-2730.:-100.;
        FVector Previous(Begin,Y,1015);
        for(int J=1;J<=12;++J){
            const double T=J/12.;
            const FVector Next(Begin+(End-Begin)*T,Y,1015.-4*T*(1.-T)*(Y<-2900?142:177));
            Pipe(Previous,Next,3,Iron);
            Previous=Next;
        }
    }
}

// Follow the exact Salt Run lanes with the real movement component, including
// the bridge slopes. Teleport only between runs, never around a corner.
void AArenaMode::RunSaltCourse(float Dt)
{
    using namespace Saltworks;
    const int32 Route=Stage/Slots, Slot=Stage%Slots;
    if(Route>=6){
        UE_LOG(LogTemp,Display,TEXT("COURSE Saltworks complete arrivals=%d"),Stage);
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto* Move=Runner->GetCharacterMovement();
    if(!CourseFrames++){
        Move->StopMovementImmediately();
        Runner->SetActorLocation(Start(Route>=4,Slot),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        Leg=0; Lap=0; MaxZ=0;
        return;
    }
    const FVector At=Runner->GetActorLocation();
    const int32 Objective=Route%2;
    const bool Rim=Route==2 || Route==3;
    const auto& Path=Lanes[Route];
    const bool Ground=Move->IsMovingOnGround();
    if(Lap>24 || At.Z<-100 || (!Lap && CourseFrames>240)){
        UE_LOG(LogTemp,Error,TEXT("COURSE Saltworks stalled route=%d slot=%d leg=%d at=%s"),Route,Slot,Leg,*At.ToString());
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(!Lap && !Ground) return;
    MaxZ=FMath::Max(MaxZ,float(At.Z));
    if(Ground && FVector::Dist2D(At,Site(Objective))<=SiteRadius){
        if(Leg!=Path.Num()-1+int32(Rim) || (Route==0 && MaxZ<440) || FMath::Abs(At.Z-90)>6){
            UE_LOG(LogTemp,Error,TEXT("COURSE Saltworks incomplete route=%d slot=%d leg=%d peak=%.1f"),Route,Slot,Leg,MaxZ);
        }
        UE_LOG(LogTemp,Display,TEXT("COURSE arrival route=%d slot=%d seconds=%.3f peak=%.1f"),Route,Slot,Lap,MaxZ);
        ++Stage;
        CourseFrames=0;
        return;
    }
    auto Waypoint=[&](){return Rim && Leg==0?Lanes[Objective][0]:Path[Leg-int32(Rim)];};
    if(Leg<Path.Num()-1+int32(Rim) && FVector::Dist2D(At,Waypoint())<55) ++Leg;
    Runner->AddMovementInput((Waypoint()-At).GetSafeNormal2D(),1,true);
    Lap+=Dt;
}
