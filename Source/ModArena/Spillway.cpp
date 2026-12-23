#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

void AArenaState::BuildSpillway()
{
    Spawn = {-1810, 0, 92};
    const FLinearColor Chalk(1.42f,1.36f,1.22f), Stone(1.15f,1.11f,1.03f);
    const FLinearColor Damp(.72f,.77f,.76f), Rust(.95f,.72f,.52f), Blue(.3f,.62f,.74f);
    const FLinearColor Iron(.048f,.061f,.069f), Zinc(.21f,.22f,.205f);
    const FLinearColor Ochre(.89f,.365f,.035f), Paint(.91f,.87f,.69f);
    FRandomStream Site(4082);
    auto Range=[&](float Low,float High){ return Site.FRandRange(Low,High); };

    // Intensity is scaled for the runner's fixed exposure. Keep one shadow-casting sun.
    if(GetNetMode()!=NM_DedicatedServer){
        auto* Sky=NewObject<USkyAtmosphereComponent>(this);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetSkyLuminanceFactor({1.42f,1.5f,1.56f});
        Sky->SetMieScatteringScale(.0055f);
        Sky->RegisterComponent();

        auto* Clouds=NewObject<UVolumetricCloudComponent>(this);
        Clouds->SetMaterial(LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")));
        Clouds->SetLayerBottomAltitude(1.9f);
        Clouds->SetLayerHeight(4.f);
        Clouds->SetViewSampleCountScale(.58f);
        Clouds->RegisterComponent();

        auto* Sun=NewObject<UDirectionalLightComponent>(this);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetWorldRotation(FRotator(-33,58,0));
        Sun->SetAtmosphereSunLight(true);
        Sun->SetAtmosphereSunLightIndex(0);
        Sun->SetDynamicShadowDistanceMovableLight(16500);
        Sun->SetLightSourceAngle(1.2f);
        Sun->SetLightColor({1.f,.91f,.78f});
        Sun->SetIntensity(6.65f);
        ArenaLighting::GroundContacts(*Sun);
        Sun->RegisterComponent();

        auto* Ambient=NewObject<USkyLightComponent>(this);
        Ambient->SetMobility(EComponentMobility::Movable);
        Ambient->SetLowerHemisphereColor({.025f,.021f,.017f});
        Ambient->SetIntensity(1.35f);
        Ambient->SetRealTimeCapture(true);
        Ambient->RegisterComponent();

        auto* Haze=NewObject<UExponentialHeightFogComponent>(this);
        Haze->SetMobility(EComponentMobility::Movable);
        Haze->SetFogDensity(.021f);
        Haze->SetFogHeightFalloff(.24f);
        Haze->SetFogInscatteringColor({.46f,.54f,.63f});
        Haze->SetStartDistance(1250.f);
        Haze->SetFogMaxOpacity(.64f);
        Haze->RegisterComponent();
    }

    // Cylinders form pipes, cable stays, flanges and hand rails. Collision is provided
    // by the load-bearing structures, so small detail never catches a strafe.
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Pipe=[&](FVector A,FVector B,double Diameter,FLinearColor Tint){
        auto* C=Panel((A+B)*.5,{Diameter,Diameter,(B-A).Size()},Tint,0,false);
        C->SetStaticMesh(Cylinder);
        C->SetWorldRotation(FRotationMatrix::MakeFromZ(B-A).Rotator());
        C->SetCastShadow(Diameter>=5);
    };

    // The soil bed and channel share a continuous collision slab. Thin dressing
    // sits on the slab and does not produce steps or gaps at construction joints.
    Surface({0,0,-26},{5600,4140,52},Stone,6);
    for(int i=-6;i<=6;++i){
        const double X=i*410.;
        Surface({X,0,-4.7},{408,668,10},i%2?Stone:Damp,4,false);
        for(double D:{-1.,1.}){
            Surface({X,336*D,1},{408,21,5},Chalk,0,false);
            Surface({X,282*D,.75},{409,28,1},Damp,1,false);
        }
    }
    for(double Side:{-1.,1.}){
        // Substantial perimeter walls and tall collision rails keep Orbit jumps in bounds.
        Surface({0,Side*1935,202},{5510,140,467},Stone,2);
        Surface({Side*2650,0,260},{160,3950,565},Chalk,0);
        auto* SideLimit=Panel({0,Side*1960,1580},{5530,140,3160},Iron);
        auto* EndLimit=Panel({Side*2710,0,1580},{190,4150,3160},Iron);
        for(auto* C:{SideLimit,EndLimit}){
            C->SetHiddenInGame(true);
            C->SetCastShadow(false);
        }

        // Layer the skyline rather than placing one vertical ring of identical rocks.
        for(int j=-6;j<=6;j++){
            double X=440.*j;
            double H=Range(570,1120)+(Side<0?210:0);
            auto RockTint=Stone*Range(.84f,1.25f);
            Boulder({X+Range(-85,85),Side*2220,H*.32},{Range(720,1060),805,H},
                FRotator(Range(-19,19),Range(-22,22),Range(-10,10)),RockTint);
            Boulder({X+Range(-90,90),Side*1960,140},{Range(285,580),Range(220,395),Range(245,495)},
                FRotator(Range(-21,21),Range(-25,25),Range(-10,10)),Chalk);
            if(j%2==0) Boulder({X*2.2,Side*4420,510},{2450,2400,Range(1490,3070)},
                FRotator(Range(-20,20),Range(-35,35),Range(-22,22)),Stone);
        }
        for(int j=-3;j<=3;j++){
            const double H=Range(720,1670);
            Boulder({Side*3520,j*680.,.32*H},{1420,Range(920,1650),H},
                FRotator(Range(-14,14),Range(-25,25),Range(-13,13)),Chalk);
        }

        // Stair climbs at both ends of the ridge. Thirteen 24 cm risers.
        for(int i=0;i<13;++i){
            const double Height=(i+1)*24.;
            const double X=Side*(1795.-50*i);
            Surface({X,-1110,Height*.5},{50,436,Height},Stone,0);
            if(i%4==0) Panel({X+Side*20,-1110,Height+.6},{6,431,1},Ochre,0,false);
        }
        // A staggered baffle protects each entrance. An offset leaves a broad spawn exit.
        const double B=Side*1480;
        Surface({B,-Side*465,85},{182,255,170},Chalk,0);
        Surface({B,-Side*465,143},{185,258,12},Rust,1,false);
        Panel({B,-Side*465,164},{187,258,10},Ochre,0,false);
        for(int i=0;i<8;i++){
            Boulder({B+Range(-93,93),-Side*620+Range(-27,27),7},{Range(17,59),Range(12,40),Range(18,37)},
                FRotator(Range(-38,38),Range(0,180),0),Stone);
        }
    }

    // Add a second cheek wall at each start. Both flanks are screened from mid
    // channel while the full running width behind the baffles stays unobstructed.
    for(double Side:{-1.,1.}){
        Surface({Side*1480,Side*465,91},{182,255,182},Stone,0);
        Surface({Side*1480,Side*465,47},{184,257,91},Damp,4,false);
        Panel({Side*1480,Side*465,173},{186,261,13},Ochre,0,false);
    }
    // North bench. A split parapet leaves the landing and both stair exits unobstructed.
    Surface({0,-1190,151},{2340,740,302},Stone,2);
    Surface({0,-1190,297},{2340,740,30},Chalk,3);
    for(int j=-4;j<=4;++j){
        double X=j*252.;
        if(j==-2 || j==-1) continue;
        Boulder({X,-845,Range(80,150)},{Range(235,380),Range(125,225),Range(216,356)},FRotator(Range(-28,28),Range(-35,35),Range(-20,20)),Stone);
        for(int k=0;k<12;++k){
            double R=Range(7,55);
            Boulder({X+Range(-127,127),Range(-780,-710),R*.17},{R*1.3,R,R*.83},
                FRotator(Range(-24,30),Range(-120,120),Range(-30,30)),Stone*Range(.58f,1.04f));
        }
        if(j%3==0){
            Surface({X,-893,366},{187,119,108},Stone,0);
            Panel({X,-832,399},{169,3,11},Ochre,0,false);
        }
    }
    for(int j=0;j<10;j++){
        double X=-1050.+226*j;
        Boulder({X,-1478,339},{Range(177,302),187,Range(71,171)},FRotator(5,Range(-34,34),15),Chalk);
    }
    // Vary sight lines on top of the bench without closing its central running lane.
    Surface({649,-1333,407},{215,239,190},Blue,5);
    Surface({649,-1333,506},{221,245,10},Rust,1,false);

    // South bypass. An open colonnade daylighting a covered stormwater culvert,
    // beneath a service deck at the same elevation as the opposite ridge.
    Surface({0,1110,291},{2280,580,42},Stone,0);
    Surface({0,1110,-4},{2270,591,10},Damp,4,false);
    Surface({0,1390,135},{2280,59,270},Damp,4);
    // Runoff follows the apron to the catch drain. Flatten the irregular crag
    // silhouettes into the floor and wall so wet patches end in broken edges.
    // Keep their indices independent of the seeded rock and foliage sequence.
    if(GetNetMode()!=NM_DedicatedServer && Crags.Num()==3){
        auto Stain=[&](FVector At,FVector Size,int Shape,FLinearColor Tone){
            if(!Crags[Shape]) return;
            auto* Patch=Surface(At,Size,Tone,4,false);
            Patch->SetStaticMesh(Crags[Shape]);
            Patch->SetCastShadow(false);
        };
        int Index=0;
        for(double X:{-802.,-270.,489.}){
            Stain({X,1321,1.05},{168,117,.9},Index,{.36f,.27f,.18f});
            for(double S:{-1.,1.}){
                const double Height=94.+18*Index+11*S;
                Stain({X+S*52,1360.42,Height*.46},{53,.92,Height},(Index+1)%3,{.47f,.33f,.18f});
                Stain({X+S*62,1360.24,Height*.34},{13,.85,Height*.73},(Index+2)%3,{.21f,.16f,.10f});
            }
            ++Index;
        }
    }
    Surface({0,811,269},{2296,26,43},Chalk,0,false);
    Pipe({-1115,1315,223},{1115,1315,223},25,{.28f,.094f,.035f});
    Pipe({-1115,1300,185},{1115,1300,185},12,Zinc);
    for(double X:{-1080.,-560.,0.,895.,1080.}){
        Surface({X,850,143},{108,92,286},Chalk,0);
        Surface({X,850,41},{123,107,82},Damp,4);
        Surface({X,1110,254},{112,572,32},Stone,0);
        Panel({X,801,158},{96,7,19},Ochre,0,false);
        Pipe({X-8,1315,223},{X+8,1315,223},33,Iron);
        if(X<=0 || X>=895) Pipe({X,1370,312},{X,1370,403},5,Zinc);
    }
    for(double H:{359.,403.}){
        Pipe({-1080,1370,H},{0,1370,H},5,Zinc);
        Pipe({895,1370,H},{1080,1370,H},5,Zinc);
    }
    for(double X:{-802.,-270.,489.}){
        Panel({X,1120,263},{118,24,9},Iron,0,false);
        Panel({X,1120,257},{106,16,4},{1.f,.61f,.24f},6,false);
        auto* Lamp=NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation({X,1120,239});
        Lamp->SetLightColor({1.f,.55f,.25f});
        Lamp->SetIntensity(620);
        Lamp->SetAttenuationRadius(430);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }
    for(int i=0;i<13;++i){
        const double Height=(i+1)*24.;
        Surface({1175.-50*i,1534,Height*.5},{50,268,Height},Chalk,0);
    }

    Surface({375,1534,156},{350,268,312},Chalk,0);

    // The quarry terminates at three steel sluice leaves, with separate hoists
    // and a continuous inspection gantry silhouetted against the sky.
    Surface({2510,0,343},{161,3590,746},Chalk,0);
    for(int Bay=-1; Bay<=1; ++Bay){
        double Y=Bay*681.;
        Surface({2410,Y,287},{52,536,574},Bay==0?Blue:Rust,5);
        for(int i=0;i<6;++i)
            Surface({2368,Y,37+i*98.},{42,543,21},Rust,1,false);
        for(double D:{-1.,1.}){
            Surface({2355,Y+D*234.,291},{52,27,585},Rust,1,false);
            Pipe({2360,Y+D*150.,534},{2360,Y+D*150.,846},10,Iron);
            Pipe({2310,Y+D*150.,846},{2420,Y+D*150.,846},58,Zinc);
        }
        Surface({2370,Y,802},{125,479,65},Rust,1);
        Surface({2370,Y,887},{105,229,121},Blue,5);
        for(double D:{-1.,1.})
            Surface({2375,Y+D*226,700},{74,43,219},Rust,1);
    }
    for(int j=-2;j<=1;++j){
        const double Y=681.*(j+.5);
        Surface({2342,Y,325},{267,122,650},Chalk,0);
        Surface({2306,Y,82},{264,135,164},Damp,4);
        Panel({2206,Y,328},{7,110,107},Ochre,0,false);
        for(int i=-1;i<=1;++i)
            Panel({2201,Y+i*27.,328},{4,12,101},Iron,0,false)->SetWorldRotation(FRotator(0,0,18));
    }
    Surface({2340,0,623},{302,2740,46},Chalk,0);
    for(double Z:{695.,745.}) Pipe({2200,-1360,Z},{2200,1360,Z},6,Ochre);
    for(int i=-8;i<=8;++i)
        Pipe({2200,i*170.,646},{2200,i*170.,745},6,Zinc);
    // A blue maintenance hut, aprons and hanging supply lines break the roofline.
    Surface({2375,-1430,821},{348,554,355},Blue,5);
    Surface({2375,-1430,1007},{399,595,28},Rust,1);
    for(int j=-1;j<=1;j++){
        Panel({2195,-1430+j*154.,851},{14,138,113},Zinc,0,false);
        Panel({2185,-1430+j*154.,851},{5,122,98},Iron,0,false);
    }
    for(double X:{-1990.,255.,2210.}){
        Pipe({X,-1630,0},{X,-1630,1120},28,Iron);
        Pipe({X,-1775,1070},{X,-1485,1070},12,Zinc);
        for(int k=-1;k<=1;++k){
            Pipe({X,-1630+115.*k,1068},{X,-1630+115.*k,1102},17,Paint);
        }
    }
    for(int k=-1;k<=1;++k){
        for(double End:{255.,2210.}){
            const double Base=End==255.?-1990.:255.;
            auto Catenary=[&](double T){
                return FVector(Base+(End-Base)*T,-1630+115.*k,1102-4*T*(1-T)*(126+18*k));
            };
            for(int i=0;i<9;i++)
                Pipe(Catenary(i/9.),Catenary((i+1)/9.),2.3,Iron);
        }
    }

    // West channel entrance and the two bypass pads are readable from the spawn.
    for(int k=-3;k<=3;k++){
        Surface({-2540,k*465.,163},{122,448,326},k%2==0?Damp:Stone,0);
        if(k%2==0){
            Surface({-2450,k*465.,104},{64,345,192},Rust,1);
            for(int i=-4;i<=4;++i)
                Panel({-2415,k*465.+i*35,104},{7,15,175},Iron,0,false);
        }
    }
    for(double Side:{-1.,1.}){
        const FVector Pad(Side*450,Side*490,0);
        Pads.Add(Pad);
        Surface(Pad+FVector(0,0,3),{217,205,6},Rust,1,false);
        for(double D:{-1.,1.}){
            Panel(Pad+FVector(98*D,0,7),{8,195,3},Paint,0,false);
            Panel(Pad+FVector(0,98*D,8),{198,5,2},FLinearColor(.10f,.92f,1.f),3.2f,false);
            for(int i=-1;i<=1;i++){
                Panel(Pad+FVector(D*36,Side*i*53,8),{80,13,4},Ochre,3.6f,false)
                    ->SetWorldRotation(FRotator(0,-Side*D*25,0));
            }
        }
        if(GetNetMode()!=NM_DedicatedServer){
            auto* PadLight=NewObject<UPointLightComponent>(this);
            PadLight->SetMobility(EComponentMobility::Movable);
            PadLight->SetWorldLocation(Pad+FVector(0,0,46));
            PadLight->SetLightColor(FLinearColor(.14f,.90f,1.f));
            PadLight->SetIntensityUnits(ELightUnits::Candelas);
            PadLight->SetIntensity(20.f);
            PadLight->SetAttenuationRadius(320.f);
            PadLight->SetCastShadows(false);
            PadLight->RegisterComponent();
        }
    }

    // Scatter dry aggregate where the slab meets the gravel. Leave pad markers clear.
    for(int k=0;k<186;k++){
        double R=Range(3,16);
        Boulder({Range(-2110,2170),Range(350,399)*(k%2?1:-1),R*.11},{R*1.37,R,R*.66},
            FRotator(0,Range(-180,180),Range(-17,17)),Stone*Range(.38f,.96f));
    }
    // Reed clusters are batched, non-colliding silhouettes along the damp margins.
    auto* Blade=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone"));
    if(Blade && GetNetMode()!=NM_DedicatedServer){
        for(int Layer=0;Layer<2;Layer++){
            auto* Reeds=NewObject<UInstancedStaticMeshComponent>(this);
            Reeds->SetMobility(EComponentMobility::Movable);
            Reeds->SetStaticMesh(Blade);
            Reeds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Reeds->SetCanEverAffectNavigation(false);
            Reeds->SetCastShadow(false);
            auto* GrassMat=UMaterialInstanceDynamic::Create(Alloy,this);
            GrassMat->SetVectorParameterValue(TEXT("Tint"),Layer?FLinearColor(.34f,.245f,.074f):FLinearColor(.105f,.115f,.033f));
            GrassMat->SetScalarParameterValue(TEXT("Metal"),0.f);
            GrassMat->SetScalarParameterValue(TEXT("Rough"),.84f);
            Reeds->SetMaterial(0,GrassMat);
            Reeds->RegisterComponent();
            TArray<FTransform> Blades;
            for(int i=0;i<54;++i){
                const double Y=(i%2==0?1:-1)*(i<32?1710.:367.);
                const double X=Range(-2180,2180);
                const float Scale=Range(.55f,1.32f);
                for(int j=0;j<38;++j){
                    double Length=Scale*Range(14,50);
                    FRotator Tilt(Range(-43,43),Range(-180,180),Range(-19,19));
                    FVector Dir=Tilt.RotateVector(FVector::UpVector);
                    FVector Foot(X+Range(-38,38),Y+Range(-21,21),-4);
                    Blades.Emplace(Tilt,Foot+Dir*Length*.5,FVector(.032,.016,.01*Length));
                }
            }
            Reeds->AddInstances(Blades,false,true,false);
        }
    }

    DressArena();
    BuildHealthItem();
    AddOpponent({-1020,0,0});
    AddOpponent({-330,1110,0});
    AddOpponent({675,-142,0});
    AddOpponent({1740,0,0});
}
