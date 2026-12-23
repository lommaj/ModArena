#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// Facing east from the west maintenance bridge. All route dimensions are in cm.
// A single continuous slab carries the runners. Painted lines, drains and bolts
// are cosmetic so a fast strafe never catches a lip on the walking surface.
void AArenaState::BuildPumpHouse()
{
    Spawn={-1850,0,92};
    const FLinearColor Chalk(1.34f,1.30f,1.20f), Damp(.96f,1.03f,1.05f);
    const FLinearColor Oxide(1.08f,.70f,.46f), Enamel(.28f,.74f,.76f);
    const FLinearColor Iron(.054f,.066f,.072f), Coal(.016f,.021f,.026f);
    const FLinearColor Galv(.34f,.37f,.35f), Safety(.86f,.40f,.034f);
    const FLinearColor Day(.74f,.86f,1), Lamp(1,.65f,.30f), Tube(.80f,1,.90f);
    auto* CylinderAsset=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Pipe=[&](FVector A,FVector B,double Diameter,FLinearColor Paint,bool Solid=false,int32 Kind=-1){
        const FVector Span=B-A;
        const FVector Dims(Diameter,Diameter,Span.Size());
        auto* C=Kind<0 ? Panel((A+B)*.5,Dims,Paint,0,Solid) : Surface((A+B)*.5,Dims,Paint,Kind,Solid);
        if(CylinderAsset) C->SetStaticMesh(CylinderAsset);
        C->SetWorldRotation(FQuat::FindBetweenNormals(FVector::UpVector,Span.GetSafeNormal()));
        return C;
    };
    auto Brace=[&](FVector A,FVector B,double Width,FLinearColor Color){
        BatchStatic((A+B)*.5,{(A-B).Size(),Width,Width},Color,0,(B-A).Rotation());
    };
    auto Label=[&](FVector At,double Yaw,const FString& Words,float Height,FColor Color){
        auto* T=NewObject<UTextRenderComponent>(this);
        T->SetMobility(EComponentMobility::Movable);
        T->SetWorldLocationAndRotation(At,FRotator(0,Yaw,0));
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetVerticalAlignment(EVRTA_TextCenter);
        T->SetWorldSize(Height);
        T->SetTextRenderColor(Color);
        T->SetText(FText::FromString(Words));
        T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        T->SetCastShadow(false);
        T->RegisterComponent();
    };
    auto Light=[&](FVector At,FLinearColor Hue,float Power,float Radius,bool Shadows=false){
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(At);
        L->SetLightColor(Hue);
        L->SetIntensity(Power);
        L->SetAttenuationRadius(Radius);
        L->SetSourceRadius(34);
        L->SetCastShadows(Shadows);
        L->SetVolumetricScatteringIntensity(.22f);
        L->RegisterComponent();
    };

    // The nave is 45 x 34 metres with an eleven-metre clear ridge.
    Surface({0,0,-24},{4620,3520,48},Damp,4);
    Surface({0,0,1130},{4630,3530,60},FLinearColor(.47f,.51f,.50f),5);
    // Worn longitudinal traffic lines and inset drainage slots.
    for(double Sign : {-1.,1.}){
        BatchStatic({0,Sign*307,.25},{4030,6,.4},Safety);
        BatchStatic({0,Sign*327,.25},{4040,19,.4},Coal);
        for(int i=-9;i<=9;i++){
            const double X=210.*i;
            BatchStatic({X,Sign*327,.6},{202,3,.5},Galv);
            BatchStatic({X,Sign*211,.31},{92,4,.35},FLinearColor(.62f,.59f,.47f));
        }
    }

    // Skylight baffles, milky roof glass, steel roof chords and the service crane.
    for(double S : {-1.,1.}){
        BatchStatic({0,S*370,1089},{4070,516,13},Day,7.5f);
        for(double Offset : {115.,370.,625.})
            BatchStatic({0,S*Offset,1064},{4170,12,40},Iron);
        for(int i=-8;i<=8;i++)
            BatchStatic({i*243.,S*370,1061},{9,525,20},Iron);
        Surface({0,S*975,842},{4480,46,72},Oxide,1,false);
        BatchStatic({0,S*975,805},{4490,77,13},Iron);
    }
    for(int i=-2;i<=2;i++){
        const double X=i*870.;
        BatchStatic({X,0,882},{20,3400,20},Iron);
        BatchStatic({X,0,1040},{25,3400,16},Iron);
        for(int k=-5;k<5;k++){
            double Y=k*340.;
            Brace({X,Y,(k%2)?1035.:890.},{X,Y+340,(k%2)?890.:1035.},14,Iron);
        }
    }
    Surface({380,0,788},{82,2010,92},{1.6f,.98f,.26f},1,false);
    Panel({380,0,739},{106,2040,14},Iron,0,false);
    Surface({380,300,701},{133,165,73},Oxide,1,false);
    for(double X : {357.,403.}) Pipe({X,300,675},{X,300,569},3,Coal);
    Panel({380,300,556},{66,53,33},Safety,0,false);
    Label({337,0,790},180,TEXT("SWL    12 T"),39,FColor(245,235,202));

    // The upper deck forms a complete ring. Ends stop at the edges of the
    // side decks instead of overlapping them. The lower service loop stays open.
    for(double S : {-1.,1.}){
        const FLinearColor Paint=S<0 ? Enamel : Oxide;
        Surface({0,S*1730,565},{4630,60,1170},Chalk,0);
        Surface({S*2280,0,565},{60,3400,1170},Chalk,0);
        Surface({0,S*1390,284},{4500,620,32},Chalk,0);
        Surface({S*2005,0,284},{490,2160,32},Chalk,0);
        Surface({0,S*1072,271},{4480,14,46},Paint,1,false);
        Panel({0,S*1063,294},{4460,5,8},Safety,0,false);
        Surface({S*1750,0,274},{16,2140,42},Oxide,1,false);
        Panel({S*1738,0,293},{5,2100,7},Safety,0,false);

        // Corrugated cladding, column shoes and clerestory windows.
        for(int i=-2;i<=2;i++){
            const double X=868.*i;
            Surface({X,S*1689,532},{848,16,415},Paint,5,false);
            BatchStatic({X,S*1675,843},{807,18,229},Day,3.6f);
            for(int j=-2;j<=2;j++)
                BatchStatic({X+j*158.,S*1655,844},{13,21,245},Iron);
            BatchStatic({X,S*1652,842},{824,22,8},Iron);
            Panel({X,S*1652,716},{837,28,17},Galv,0,false);
            Surface({X+426,S*1666,641},{34,40,660},Damp,0);
        }
        // Turbine aisle has open center landings opposite both pads. Rails are
        // above the machines only. Empty spans are real drop routes.
        for(double Side : {-1.,1.}){
            const double X=Side*674, Y=S*1103;
            Surface({X,Y,135},{66,80,270},Damp,0);
            Surface({X,Y,37},{95,99,74},Paint,1);
            for(double Offset : {-245.,0.,245.})
                Pipe({X+Offset,Y,299},{X+Offset,Y,401},7,Safety);
            for(double H : {354.,400.})
                Pipe({X-245,Y,H},{X+245,Y,H},6,Safety);
            Panel({X,Y,349},{490,7,102},Iron,0,true)->SetVisibility(false);
            Panel({X,Y,308},{490,14,15},Iron,0,false);
        }

        // The west service bay shelters the spawn on both flanks, leaving a
        // straight center sightline and an exit behind each switchboard.
        Surface({-1715,S*425,105},{128,172,210},Paint,5);
        Panel({-1647,S*425,168},{9,136,48},Iron,0,false);
        for(int j=0;j<4;j++)
            Panel({-1640,S*425,153+j*9.},{6,112,3},Galv,0,false);
        Panel({-1640,S*425,116},{8,38,24},Safety,0,false);
        // Mirrored refuge for the second start. Stay clear of the outer circuit.
        Surface({1725,S*425,105},{120,180,210},Paint,5);
        Surface({1725,S*425,29},{124,185,58},Damp,4,false);
        Panel({1659,S*425,156},{10,143,63},Iron,0,false);
        for(int j=0;j<5;j++) Panel({1651,S*425,134+j*10.},{7,130,4},Galv,0,false);
        Panel({1656,S*425,93},{12,41,20},Safety,0,false);

        // Eighteen shallow treads from the west pump aisle to the end bridge.
        // Their outer faces are flush with the gallery and clear of the machines.
        for(int i=0;i<18;i++){
            const double H=300.*(i+1)/18., X=-1147.-35.*i;
            Surface({X,S*911,H*.5},{35.3,284,H},Damp,0);
            Panel({X+14,S*911,H+.25},{6,282,.5},i%3==0?Safety:Galv,0,false);
        }
        Brace({-1132,S*773,10},{-1760,S*773,298},12,Iron);
        // Service conduits below the gallery on the outside wall.
        for(int i=0;i<3;i++){
            const double H=93.+i*51;
            Pipe({-2190,S*1643,H},{2190,S*1643,H},i==0?59.:29.,i==0?Oxide:Paint,true,1);
            for(double X : {-1560.,-775.,0.,775.,1560.})
                Pipe({X-8,S*1643,H},{X+8,S*1643,H},i==0?72.:39.,Iron);
        }
        for(double X : {-1480.,0.,1480.}){
            Panel({X,S*1385,258},{136,36,17},Iron,0,false);
            Panel({X,S*1385,248},{116,22,6},Lamp,6,false);
            Light({X,S*1385,207},Lamp,1820,574);
        }

        // A closed roller door marks each end of the lower corridor. The
        // lettering is above head height and points back into the hall.
        Surface({S*2226,0,130},{35,527,257},Paint,5);
        for(int i=0;i<12;i++) Panel({S*2206,0,12.+i*20},{6,525,3},Iron,0,false);
        for(double Edge : {-280.,280.})
            Panel({S*2202,Edge,132},{32,26,264},Safety,0,false);
        Panel({S*2010,0,254},{57,236,16},Iron,0,false);
        Panel({S*2010,0,244},{36,209,5},Tube,8,false);
        Light({S*1990,0,205},Tube,2600,640);
        // Far-wall industrial lettering and a bank of glazed control-room windows.
        const double Face=S>0?180.:0.;
        Surface({S*2224,0,580},{36,1195,529},FLinearColor(.43f,.55f,.56f),5,false);
        Label({S*2198,0,674},Face,S>0?TEXT("PUMP HOUSE   02"):TEXT("PUMP HOUSE   01"),119,FColor(231,226,201));
        Panel({S*2202,0,495},{21,1050,158},Iron,0,false);
        for(int j=-3;j<=3;j++){
            Panel({S*2187,j*146.,494},{11,134,133},j%3?Lamp:Tube,j%3?1.85f:.42f,false);
            Panel({S*2177,j*146.,523},{7,141,7},Iron,0,false);
        }
        for(double Y : {-826.,826.}){
            Surface({S*2217,Y,595},{59,290,610},Damp,0);
            Panel({S*2178,Y,528},{24,209,302},Iron,0,false);
            for(int j=-5;j<=5;j++)
                Panel({S*2160,Y,524+j*25.},{19,195,11},Galv,0,false);
        }
        Light({S*1730,0,603},S>0?Lamp:Day,15600,1090);
    }

    // Each pump is one solid concrete plinth and a round motor body. Narrow
    // flanges, cooling fins, identification plates and overhead feeds are visual.
    int32 Number=0;
    for(double X : {-661.,661.}) for(double S : {-1.,1.}){
        const double Y=S*550.;
        const FLinearColor Paint=S<0?Enamel:Oxide;
        Surface({X,Y,34},{350,337,68},Chalk,0);
        Panel({X,Y,69},{331,320,10},Iron,0,false);
        auto Drum=[&](double Bottom,double Top,double Diameter,FLinearColor Tint,bool Solid=false,int Kind=-1){
            return Pipe({X,Y,Bottom},{X,Y,Top},Diameter,Tint,Solid,Kind);
        };
        Drum(66,166,286,Paint,true,1);
        Drum(161,185,300,Iron);
        Drum(177,337,244,Paint,true,1);
        Drum(332,352,267,Iron);
        Drum(351,378,226,Paint,false,1);
        Drum(377,387,164,Coal);
        for(int i=0;i<16;i++){
            const double A=2*PI*i/16;
            const FVector D(FMath::Cos(A),FMath::Sin(A),0);
            const FVector O(X,Y,0);
            Pipe(O+D*138+FVector(0,0,183),O+D*138+FVector(0,0,193),10,Galv);
            Panel(O+D*123+FVector(0,0,256),{13,7,139},Iron,0,false)->SetWorldRotation(FRotator(0,22.5*i,0));
        }
        Panel({X-144,Y,124},{9,122,63},Coal,0,false);
        Label({X-150,Y,124},180,FString::Printf(TEXT("P-0%d"),++Number),42,FColor(242,219,161));
        Pipe({X,Y,380},{X,Y,602},91,Paint,false,1);
        Pipe({X,Y,588},{X,S*969,588},92,Paint,false,1);
        for(double H:{406.,516.,581.})
            Drum(H-7,H+7,118,Iron);
        for(double Offset:{655.,898.})
            Pipe({X,S*(Offset-9),588},{X,S*(Offset+9),588},117,Iron);
        Pipe({X,S*965,540},{X,S*965,815},95,Paint,false,1);
        Pipe({X,S*965,648},{X,S*965,668},122,Iron);
    }
    for(double S : {-1.,1.}){
        const double Y=S*840;
        Pads.Add({0,Y,0});
        Surface({0,Y,1},{216,205,2},Damp,1,false);
        Panel({0,Y,2.5},{189,181,1.5},Coal,0,false);
        for(double D : {-1.,1.}){
            Panel({D*97,Y,3},{5,188,2},Safety,1.8f,false);
            Panel({0,Y+D*94,3},{198,5,2},FLinearColor(.08f,.92f,1.f),3.2f,false);
            for(int j=-1;j<=1;j++)
                Panel({D*37,Y+j*50,4},{81,13,2},Lamp,4.2f,false)->SetWorldRotation(FRotator(0,-D*S*24.,0));
        }
        // Subtle upward glow aura marking the pneumatic jump pad
        Light({0,Y,42},FLinearColor(.12f,.90f,1.f),2400.f,320.f);
        // Wash the upper concourse, avoiding direct glare on players in the pit.
        for(double X : {-1190.,1190.})
            Light({X,S*1250,637},S<0?Day:Tube,11900,1020);
        for(double X : {-1045.,1045.}){
            Panel({X,S*422,607},{192,53,18},Iron,0,false);
            for(double Offset : {-16.,16.})
                Panel({X,S*422+Offset,597},{172,10,4},Tube,11,false);
            for(double Offset : {-70.,70.})
                Pipe({X+Offset,S*422,617},{X+Offset,S*422,1060},3,Iron);
            Light({X,S*422,540},Tube,13900,990);
        }
    }
    // Broad daylight across the court, crossed by narrower angled roof shafts.
    Light({0,0,693},Day,35500,1570,true);
    for(double X : {-1130.,936.}){
        auto* Key=NewObject<USpotLightComponent>(this);
        Key->SetMobility(EComponentMobility::Movable);
        Key->SetWorldLocationAndRotation({X,-427,1017},FRotator(-61,62,0));
        Key->SetIntensity(118000);
        Key->SetLightColor(FLinearColor(1,.92f,.78f));
        Key->SetAttenuationRadius(1980);
        Key->SetSourceRadius(47);
        Key->SetInnerConeAngle(16);
        Key->SetOuterConeAngle(29);
        Key->SetCastShadows(true);
        Key->SetCastVolumetricShadow(true);
        Key->SetVolumetricScatteringIntensity(1.2f);
        ArenaLighting::GroundContacts(*Key);
        Key->RegisterComponent();
    }
    auto* Fog=NewObject<UExponentialHeightFogComponent>(this);
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(.016f);
    Fog->SetFogMaxOpacity(.22f);
    Fog->SetFogInscatteringColor(FLinearColor(.16f,.18f,.19f));
    Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogDistance(5400);
    Fog->SetVolumetricFogExtinctionScale(.62f);
    Fog->RegisterComponent();

    DressArena();
    BuildHealthItem();
    AddOpponent({-1060,0,0});
    AddOpponent({1130,-561,0});
    AddOpponent({-1260,475,0});
    AddOpponent({1570,0,0});
}
