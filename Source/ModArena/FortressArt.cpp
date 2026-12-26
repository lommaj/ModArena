#include "FortressArt.h"
#include "Fortress.h"
#include "ArenaMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FortressArt
{
namespace
{
const FVector X(1,0,0),Y(0,1,0),Z(0,0,1);
enum EFinish : uint8
{
    Iron, Black, Zinc, Enamel, Copper, Petrol, Ochre, Chalk, Glass,
    Red, Blue, Ruby, Ice, Amber, Frost, FinishCount
};
struct FPaint
{
    FLinearColor Tint;
    float Metal,Rough,Glow;
};
const FPaint Palette[FinishCount]={
    {{.080f,.113f,.129f},.58f,.51f,0}, {{.013f,.021f,.027f},.14f,.81f,0},
    {{.42f,.48f,.49f},.71f,.41f,0}, {{.65f,.67f,.58f},.27f,.62f,0},
    {{.42f,.143f,.047f},.47f,.66f,0}, {{.037f,.214f,.22f},.43f,.46f,0},
    {{.94f,.43f,.031f},.21f,.53f,0}, {{.87f,.89f,.74f},.08f,.66f,.20f},
    {{.03f,.102f,.148f},.58f,.20f,.11f}, {{.64f,.056f,.019f},.35f,.51f,0},
    {{.025f,.25f,.58f},.35f,.51f,0}, {{1,.084f,.019f},0,.52f,1.65f},
    {{.028f,.52f,1},0,.52f,1.75f}, {{1,.50f,.075f},0,.48f,1.85f},
    {{.91f,.98f,1},0,.37f,2.5f}
};

// Services beyond the boundary, and flush trim on existing collision shapes.
// Reuse the project's instancing-enabled alloy. Scanned cladding stays on
// individual surface components with the original triplanar materials.
struct FSite
{
    AArenaState& Owner;
    const FFortressMap& Data;
    const FVector Bounds;
    const bool Cable;
    TArray<FTransform> Pieces[2][FinishCount];

    FSite(AArenaState& Arena,const FFortressMap& Map)
        :Owner(Arena),Data(Map),Bounds(Map.Bounds),Cable(!Map.Pads.IsEmpty()){}

    void Box(FVector P,FVector Size,EFinish Paint,FQuat Rotation=FQuat::Identity)
    {
        Pieces[0][Paint].Emplace(Rotation,P,Size*.01);
    }

    void Bar(FVector A,FVector B,double Width,EFinish Paint,double Depth=0)
    {
        const FVector D=B-A;
        Box((A+B)*.5,{D.Size(),Width,Depth>0?Depth:Width},Paint,D.Rotation().Quaternion());
    }

    void Pipe(FVector A,FVector B,double Width,EFinish Paint)
    {
        const FVector D=B-A;
        const FQuat R=FQuat::FindBetweenNormals(Z,D.GetSafeNormal());
        Pieces[1][Paint].Emplace(R,(A+B)*.5,FVector(Width,Width,D.Size())*.01);
    }

    void Sheet(FVector P,FVector Size,FLinearColor Tint,int32 Kind)
    {
        auto* Part=Owner.Surface(P,Size,Tint,Kind,false);
        Part->SetCanEverAffectNavigation(false);
    }

    void Sign(FVector P,FVector Face,const FString& Caption,double Height)
    {
        auto* T=NewObject<UTextRenderComponent>(&Owner);
        T->SetWorldLocationAndRotation(P,Face.Rotation());
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetVerticalAlignment(EVRTA_TextCenter);
        T->SetWorldSize(float(Height));
        T->SetText(FText::FromString(Caption));
        T->SetTextRenderColor(FColor(247,242,213));
        T->SetCastShadow(false);
        T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        T->SetCanEverAffectNavigation(false);
        T->RegisterComponent();
    }

    void Flush()
    {
        auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        int32 Instances=0,Batches=0;
        for(int32 I=0;I<FinishCount;++I){
            auto* Mat=UMaterialInstanceDynamic::Create(Owner.Alloy,&Owner);
            const auto& Paint=Palette[I];
            Mat->SetVectorParameterValue(TEXT("Tint"),Paint.Tint);
            Mat->SetScalarParameterValue(TEXT("Metal"),Paint.Metal);
            Mat->SetScalarParameterValue(TEXT("Rough"),Paint.Rough);
            Mat->SetScalarParameterValue(TEXT("Glow"),Paint.Glow);
            for(int32 Shape=0;Shape<2;++Shape){
                const auto& Batch=Pieces[Shape][I];
                if(Batch.IsEmpty()) continue;
                auto* Inst=NewObject<UInstancedStaticMeshComponent>(&Owner);
                Inst->SetMobility(EComponentMobility::Movable);
                Inst->SetStaticMesh(Shape && Cylinder?Cylinder:Owner.Block.Get());
                Inst->SetMaterial(0,Mat);
                Inst->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Inst->SetCanEverAffectNavigation(false);
                Inst->SetGenerateOverlapEvents(false);
                Inst->SetCastShadow(Paint.Glow==0);
                Inst->RegisterComponent();
                Inst->AddInstances(Batch,false,true,false);
                Instances+=Batch.Num();
                ++Batches;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("FORTRESS art %s instances=%d batches=%d"),*Owner.Layout,Instances,Batches);
    }

    void CableSpan(FVector A,FVector B,double Sag,double Width,EFinish Finish)
    {
        FVector Previous=A;
        for(int32 I=1;I<=14;++I){
            const double T=I/14.;
            const FVector P=FMath::Lerp(A,B,T)-Z*(4*Sag*T*(1-T));
            Pipe(Previous,P,Width,Finish);
            Previous=P;
        }
    }

    // The rim is open steelwork. Axles, spokes and perimeter bands read even
    // against the bright sky, unlike a painted circle on the rear wall.
    void Sheave(FVector Center,double R,EFinish Paint)
    {
        for(int32 I=0;I<24;++I){
            const double A=PI*I/12., B=PI*(I+1)/12.;
            const FVector U=Y*FMath::Cos(A)+Z*FMath::Sin(A);
            const FVector V=Y*FMath::Cos(B)+Z*FMath::Sin(B);
            for(double F:{-1.,1.}) Bar(Center+X*(F*25)+U*R,Center+X*(F*25)+V*R,28,Paint);
            Bar(Center+U*(R-19),Center+V*(R-19),56,Black,24);
            if(I%3==0) Bar(Center,Center+U*(R-19),30,Zinc,17);
        }
        Pipe(Center-X*101,Center+X*101,99,Iron);
        Pipe(Center-X*108,Center+X*108,65,Ochre);
    }

    void CableStation(double S)
    {
        const FVector Base=X*(S*(Bounds.X+450));
        const EFinish Team=S>0?Blue:Red;
        const EFinish Signal=S>0?Ice:Ruby;
        // The west station has two vertical drums. The eastern station
        // supports one much larger winding wheel on a splayed headframe.
        const double Height=S>0?1910.:1660.;
        for(double J:{-1.,1.}){
            const FVector Foot=Base+Y*(J*975);
            const FVector Head=Base+Y*(J*(S>0?392.:762.))+Z*Height;
            for(double D:{-1.,1.}){
                const FVector Offset=X*(D*150);
                Bar(Foot+Offset,Head+Offset,88,Iron);
                Bar(Foot+Offset-X*(S*49),Head+Offset-X*(S*49),32,Team);
            }
            for(int32 K=3;K<8;++K){
                const FVector A=FMath::Lerp(Foot,Head,K/8.);
                const FVector B=FMath::Lerp(Foot,Head,(K+1)/8.);
                Bar(A-X*144,A+X*144,24,Zinc);
                Bar(A-X*144,B+X*144,19,Iron);
                Bar(A+X*144,B-X*144,19,Iron);
            }
            const FVector Beacon=Head+Z*105;
            Bar(Head,Beacon,10,Iron);
            Pipe(Beacon,Beacon+Z*30,20,Ruby);
            const FVector Anchor=Base+Y*(J*1770)+Z*805;
            CableSpan(Head,Anchor,36,12,Black);
            Box(Anchor,{235,125,94},Iron);
            Pipe(Anchor-Z*37,Anchor-Z*355,66,Iron);
        }
        Box(Base+Z*Height,{470,S>0?1180.:1940.,82},Team);
        Box(Base+Z*(Height-52),{498,S>0?1240.:1990.,19},Zinc);
        const double Axle=Height-342;
        Box(Base+Z*(Axle-25)+X*(S*115),{138,S>0?1170.:1750.,72},Iron);
        if(S>0) Sheave(Base+Z*Axle,276,Ochre);
        else for(double J:{-1.,1.}) Sheave(Base+Y*(J*317)+Z*Axle,241,Copper);
        for(int32 I=-2;I<=2;++I){
            const FVector P=Base+Y*(I*170)+Z*Height;
            Box(P-X*(S*240),{16,125,19},Signal);
        }
        // Operator's gallery below the winding gear.
        Sheet(Base+Z*950,{600,1530,420},{.54f,.63f,.68f},5);
        Box(Base+Z*1167,{712,1620,43},Iron);
        for(int32 I=-4;I<=4;++I){
            const FVector P=Base-X*(S*306)+Y*(I*156)+Z*1022;
            Box(P,{17,150,159},Iron);
            Box(P-X*(S*12),{11,127,127},I==-2 || I==3?Amber:Glass);
            Box(P-X*(S*21),{7,127,7},Zinc);
        }
        Box(Base-X*(S*331)+Z*877,{72,1550,55},Team);
    }


    void Reservoir(FVector Base,double Radius,double Height,double Shell,EFinish Body,EFinish Team)
    {
        // Individually braced feet and ring walkway. Keep the shaft open
        // underneath so the tank silhouette is readable over the wall.
        const double Floor=Height-Shell;
        auto Radial=[](int32 N){return X*FMath::Cos(PI*N/10.)+Y*FMath::Sin(PI*N/10.);};
        for(int32 I=0;I<20;++I){
            const FVector A=Radial(I),B=Radial(I+1);
            if(I%4==0){
                const FVector P=Base+A*Radius*.83, Q=Base+Radial(I+4)*Radius*.83;
                Pipe(P,P+Z*Floor,49,Iron);
                Bar(P+Z*440,Q+Z*(Floor-16),13,Zinc);
                Bar(Q+Z*440,P+Z*(Floor-16),13,Zinc);
            }
            const FVector L=Base+A*(Radius+60)+Z*Floor;
            const FVector R=Base+B*(Radius+60)+Z*Floor;
            Bar(L,R,22,Iron);
            Pipe(L,L+Z*104,6,Ochre);
            for(double H:{54.,104.}) Pipe(L+Z*H,R+Z*H,6,Ochre);
            if(I%2==0) Bar(Base+A*Radius+Z*Height,Base+Z*(Height+66),10,Zinc);
        }
        auto Drum=[&](double Low,double High,double R,EFinish Paint){
            Pipe(Base+Z*Low,Base+Z*High,2*R,Paint);
        };
        Drum(Floor-25,Floor,Radius+69,Iron);
        Drum(Floor,Height,Radius,Body);
        Drum(Floor+Shell*.41,Floor+Shell*.69,Radius+5,Team);
        for(double H:{.08,.37,.73,.94}) Drum(Floor+H*Shell,Floor+H*Shell+10,Radius+11,Zinc);
        Drum(Height,Height+18,Radius+14,Enamel);
        Drum(Height+16,Height+88,Radius*.13,Iron);
        Drum(Height+84,Height+104,Radius*.17,Ochre);
        const FVector Feed=Base-Y*(Radius+28);
        Pipe(Feed,Feed+Z*(Height+10),46,Copper);
        for(double H:{Floor+62,Height-100,Height}) Pipe(Feed+Z*H,Feed+Z*(H+16),66,Iron);
        Pipe(Feed+Z*(Height+10),Feed+Y*102+Z*(Height+10),46,Copper);
    }

    void WaterStation(double S)
    {
        const FVector Base=X*(S*(Bounds.X+780));
        if(S>0){
            Reservoir(Base,542,1780,608,Petrol,Blue);
            // Pressure relief column and a service ladder beside the tank.
            Pipe(Base+Y*921,Base+Y*921+Z*1530,188,Zinc);
            for(int32 I=0;I<4;++I){
                const FVector P=Base+Y*921+Z*(782+I*176);
                Pipe(P,P+Z*24,218,Iron);
            }
            Pipe(Base+Y*920+Z*1370,Base+Y*490+Z*1370,88,Copper);
            for(double D:{-1.,1.})
                Pipe(Base-X*116+Y*(921+D*35)+Z*700,Base-X*116+Y*(921+D*35)+Z*1580,9,Iron);
            for(int32 K=0;K<21;++K)
                Bar(Base-X*118+Y*886+Z*(747+K*38),Base-X*118+Y*956+Z*(747+K*38),7,Ochre);
        }else{
            for(double J:{-1.,1.}) Reservoir(Base+Y*(J*523),357,1480+J*110,516,Enamel,Red);
            Box(Base+Z*1020,{190,980,38},Iron);
            for(double D:{-1.,1.}) Pipe(Base+X*(D*90)+Z*1140-Y*470,Base+X*(D*90)+Z*1140+Y*470,14,Ochre);
        }
        // Long bank of sectional water mains feeding the pump house.
        for(double J:{-1.,1.}){
            const FVector A=Base+Y*(J*1260);
            Pipe(A,A+Z*1070,92,Petrol);
            Pipe(A+Z*1070,A+X*475*S+Z*1070,92,Petrol);
            Pipe(A+X*475*S+Z*1070,A+X*475*S+Z*650,92,Petrol);
            for(int32 I=0;I<3;++I) Pipe(A+Z*(783+I*120),A+Z*(801+I*120),133,Iron);
        }
    }

    void ControlBay(double S,double Side)
    {
        const FVector Face=-S*X;
        const EFinish Team=S>0?Blue:Red;
        const EFinish Signal=S>0?Ice:Ruby;
        const FVector Wall=X*(S*Bounds.X)+Y*(Side*(Cable?1340.:1560.));
        const FVector House=Wall-Face*340;
        const double Roof=Cable?1280.:1030.;
        const double Floor=710.;
        Sheet(House+Z*((Roof+Floor)*.5),{576,973,Roof-Floor},
            S>0?FLinearColor(.32f,.47f,.55f):FLinearColor(.64f,.38f,.26f),5);
        Box(House+Z*Roof,{643,1025,30},Iron);
        Box(House+Z*(Roof+19),{602,994,12},Zinc);
        Box(House+Face*314+Z*(Roof-23),{23,1025,12},Signal);
        for(int32 I=-2;I<=2;++I){
            const FVector P=House+Face*292+Y*(I*167)+Z*(Roof-106);
            Box(P,{32,159,124},Iron);
            Box(P+Face*19,{11,141,104},I==2*Side?Amber:Glass);
            Box(P+Face*26,{9,6,104},Zinc);
        }
        const FVector P=Wall+Face*10+Z*545;
        Box(P,{26,931,267},Iron);
        Box(P+Face*16,{13,896,233},Black);
        Box(P+Face*26,{14,846,193},Team);
        Sign(P+Face*38,Face,S>0?(Cable?TEXT("B   /   HOIST  02"):TEXT("B   /   LOCK  02")):
            (Cable?TEXT("A   /   HOIST  01"):TEXT("A   /   LOCK  01")),81);
        for(double J:{-1.,1.}){
            const FVector Column=Wall+Y*(J*517);
            Box(Column+Z*392,{27,53,784},Iron);
            Box(Column+Face*16+Z*575,{11,28,246},Signal);
            Box(Column+Face*17+Z*89,{14,38,160},Ochre);
            for(int32 K=0;K<3;++K) Box(Column+Face*26+Z*(43+K*47),{6,38,21},Black);
        }
    }

    void Perimeter(double Side)
    {
        const FVector Wall=Y*(Side*Bounds.Y);
        const FVector Inside=-Y*Side;
        const double Pitch=Bounds.X/4.;
        const double Width=Pitch-146;
        Box(Wall+Z*586,{Bounds.X*2,58,24},Iron);
        Box(Wall+Inside*5+Z*42,{Bounds.X*2,18,83},Black);
        // Recessed intake grilles alternate with rusted service trunks.
        for(int32 I=-3;I<=3;++I){
            const FVector P=Wall+X*(Pitch*I);
            const EFinish Team=I>0?Blue:I<0?Red:Ochre;
            const double H=222;
            if(I%2==0){
                const FVector Tray=P+Z*H;
                Box(Tray+Inside*4,{Width,12,192},Iron);
                Box(Tray+Inside*11,{Width-22,9,174},Black);
                for(int32 K=-3;K<=3;++K) Box(Tray+Inside*16+Z*(K*23),{Width-40,12,8},Zinc);
                for(int32 K=-1;K<=1;++K) Box(Tray+Inside*21+X*(Width*.28*K),{12,12,192},Iron);
                Box(P+Z*466+Inside*4,{Width*.87,15,116},Team);
                Sign(P+Z*466+Inside*15,Inside,I==0?(Cable?TEXT("RELAY  /  00"):TEXT("DRAIN  /  00")):
                    (I>0?TEXT("B    /    EAST"):TEXT("A    /    WEST")),59);
            }else{
                for(double D:{-1.,1.}){
                    const FVector Tray=P+Inside*12+Z*(H+D*43);
                    Pipe(Tray-X*Width*.52,Tray+X*Width*.52,58,Cable?Iron:Petrol);
                    for(int32 K=-2;K<=2;++K){
                        const FVector Q=Tray+X*(Width*.21*K);
                        Pipe(Q-X*8,Q+X*8,78,K==0?Ochre:Zinc);
                    }
                }
                for(double D:{-1.,1.})
                    Box(P+Z*479+X*(D*Width*.245),{Width*.465,10,143},Iron);
                Box(P+Z*482+Inside*9,{Width*.72,15,12},Zinc);
            }
            // Behind the physical wall, a raised service spine with unequal
            // verticals breaks the repeated boundary line in the existing maps.
            const FVector Rack=P-Inside*155;
            const double Top=(Cable?835.:770.)+(I==0?172.:0.);
            Box(Rack+Z*Top,{Pitch+4,128,32},Iron);
            if(I==0) Box(Rack+Z*(Top-160),{Pitch,120,280},Iron);
            for(double D:{-1.,1.}){
                const FVector Post=Rack+X*(D*Pitch*.39);
                Bar(Post+Z*501,Post+Z*Top,31,Zinc);
                Bar(Post+Z*604,Rack+Z*(Top-20),22,Iron);
                const FVector Axis=Rack+Z*(Top+60+D*36)+Inside*22;
                Pipe(Axis-X*Pitch*.5,Axis+X*Pitch*.5,56,Cable?Iron:Copper);
                Pipe(Axis+X*(Pitch*.32-7),Axis+X*(Pitch*.32+7),79,Ochre);
                if(I==0) for(double End:{-1.,1.}){
                    const FVector Turn=Axis+X*(End*Pitch*.5);
                    Pipe(Turn,Turn-Z*189,56,Cable?Iron:Copper);
                }
                if(I==-3 || I==3){
                    const FVector Turn=Axis+X*(I*Pitch/6.);
                    Pipe(Turn,Turn-Z*388,56,Cable?Iron:Copper);
                }
            }
            if(I==0) Sign(Rack+Inside*68+Z*(Top-127),Inside,*Owner.Layout.ToUpper(),94);
        }
        // Linear grate and painted margins at the edge of the service lane.
        const FVector Drain=Wall+Inside*119+Z*1;
        const double Half=Bounds.X*.64;
        Box(Drain,{Half*2,52,1.5},Black);
        for(int32 K=-44;K<=44;++K) Box(Drain+X*(Half*K/45.)+Z,{9,51,1.4},Iron);
        Box(Drain+Inside*61,{Half*2,7,1},Ochre);
        for(int32 K=-5;K<=5;++K) Box(Drain+X*(K*Half/6.)+Inside*108,{130,7,1},Chalk);
    }


    void Cabinet(const FFortressMap::FBlock& Block)
    {
        const FVector C=Block.Center, E=Block.Size*.5;
        if(Owner.Layout==TEXT("Dustbowl") && C.Z-E.Z>40. && E.Z<75. && E.X>=80. && E.Y>=80.){
            const double Bottom=C.Z-E.Z;
            for(double SX:{-1.,1.}) for(double SY:{-1.,1.}){
                Box({C.X+SX*(E.X-24.),C.Y+SY*(E.Y-24.),Bottom*.5},{28.,28.,Bottom},Iron);
                Box({C.X+SX*(E.X-24.),C.Y+SY*(E.Y-24.),12.},{40.,40.,24.},Zinc);
            }
            return;
        }
        if(C.Z<=0 || E.Z<75 || E.X<54 || E.Y<54) return;
        const EFinish Team=C.X>0?Blue:C.X<0?Red:Petrol;
        const bool Unit=Cable && Block.Kind==1;
        // Preserve the original cover silhouette. Corner iron, service faces
        // and seams are thin skins on the existing solid block.
        for(double S:{-1.,1.}){
            for(double J:{-1.,1.}){
                Box(C+X*(S*(E.X-5))+Y*(J*(E.Y-5)),{18,18,2*E.Z+2},Iron);
                const FVector A=C+X*(S*(E.X-5))+Z*(J*(E.Z-7));
                const FVector B=C+Y*(S*(E.Y-5))+Z*(J*(E.Z-7));
                Box(A,{18,E.Y*2,18},Iron);
                Box(B,{E.X*2,18,18},Iron);
            }
            const FVector Face=X*S;
            const FVector P=C+Face*(E.X+2.5);
            if(Unit){
                // Recessed radiator banks, meter cabinet and painted bus bars.
                Box(P,{7,E.Y*1.73,E.Z*1.55},Black);
                for(int32 I=-7;I<=7;++I)
                    Box(P+Face*5+Y*(I*E.Y*.105),{8,8,E.Z*1.48},I%4==0?Iron:Zinc);
                Box(P+Face*13+Z*(E.Z*.18),{8,E.Y*.83,63},Iron);
                Box(P+Face*18+Z*(E.Z*.18),{6,E.Y*.77,51},Ochre);
                for(int32 I=-2;I<=2;++I)
                    Box(P+Face*22+Z*(E.Z*.18)+Y*(I*23),{4,12,47},Black,FQuat(X,.36));
                const FVector Side=C+Y*(S*(E.Y+3));
                Box(Side,{E.X*1.79,10,E.Z*1.61},Iron);
                for(int32 I=-4;I<=4;++I)
                    Box(Side+Y*(S*6)+Z*(I*E.Z*.16),{E.X*1.65,11,10},Copper);
                for(double D:{-1.,1.}){
                    const FVector Rail=Side+X*(E.X*D*.62)+Y*(S*14);
                    Pipe(Rail-Z*(E.Z*.75),Rail+Z*(E.Z*.75),13,Ochre);
                }
            }else if(Block.Kind==0 && E.Y>350){
                for(int32 I=-2;I<=2;++I){
                    const FVector Pile=P+Y*(I*E.Y*.37);
                    Box(Pile,{13,17,E.Z*2},Iron);
                    Box(Pile+Face*8+Z*42,{6,11,72},Chalk);
                }
                Box(P+Face*10,{9,E.Y*1.24,96},Iron);
                Sign(P+Face*18,Face,C.X<0?TEXT("A    /    01"):TEXT("B    /    02"),63);
            }else{
                const double W=E.Y*1.62;
                Box(P,{7,W,E.Z*1.51},Iron);
                Box(P+Face*4,{7,W-14,E.Z*1.42},Team);
                for(double D:{-1.,1.}){
                    const FVector Rail=P+Face*10+Y*(D*W*.375);
                    Pipe(Rail-Z*(E.Z*.73),Rail+Z*(E.Z*.73),9,Zinc);
                    for(double H:{-.58,0.,.58}) Box(Rail+Z*(E.Z*H),{12,29,9},Black);
                }
                if(E.Y>91 && FMath::Abs(C.X)>10){
                    const bool FlagLocker=FMath::Abs(C.Y)<5;
                    Sign(P+Face*15,Face,C.X<0?TEXT("A"):TEXT("B"),FMath::Min(135.,E.Z*.89));
                    Box(P+Face*8-Z*(E.Z*.82),{7,W,9},FlagLocker?Chalk:Ochre);
                }
            }
        }
        if(!Unit && E.X>300){
            // Long screens on the Sunlock bypasses become separate service
            // sections with frames, alternating louvers and local bay numbers.
            for(double S:{-1.,1.}){
                const FVector Face=Y*S;
                const int32 Bays=E.X>800?6:4;
                const double Pitch=E.X*2/Bays;
                for(int32 I=0;I<Bays;++I){
                    const FVector P=C+Face*(E.Y+3)+X*((I+.5)*Pitch-E.X);
                    Box(P-X*(Pitch*.46),{14,15,2*E.Z-12},Iron);
                    Box(P+Face*4-Z*(E.Z*.65),{Pitch*.85,7,12},Ochre);
                    if(I%2==0){
                        Box(P+Face*3,{Pitch*.77,8,E.Z},Black);
                        for(int32 N=-3;N<=3;++N)
                            Box(P+Face*9+Z*(N*E.Z*.12),{Pitch*.74,12,7},Iron);
                    }else{
                        Box(P+Face*4,{Pitch*.53,8,E.Z*.73},Petrol);
                        Sign(P+Face*12,Face,FString::Printf(TEXT("%02d"),I+1),65);
                    }
                }
            }
        }
    }

    void Walkway()
    {
        const double Half=Cable?1180.:900.;
        const double Edge=Cable?260.:240.;
        const double Floor=Cable?420.:360.;
        const double Soffit=Cable?380.:312.;
        // Raised crossing. Wear bands, transverse joints and bolted
        // stiffeners remain below the runner's view and outside the pads.
        for(double S:{-1.,1.}){
            const EFinish Team=S>0?Blue:Red;
            const EFinish Signal=S>0?Ice:Ruby;
            const FVector Center=Z*(Floor+1)+Y*(S*(Edge-30));
            Box(Center,{Half*2,59,1.5},Iron);
            Box(Center-Y*(S*33),{Half*2,7,1},Ochre);
            Box(Center+Y*(S*18)+Z,{Half*2,8,1.4},Zinc);
            for(int32 J=-8;J<=8;++J){
                const FVector P=Center+X*(J*Half/9.);
                Box(P+Z,{18,41,1.3},Black);
                for(double D:{-1.,1.}) Pipe(P+Y*(D*12)+Z,P+Y*(D*12)+Z*2.8,6,Zinc);
            }
            // Continuous utility pipes run under the slab, clear of the
            // headroom under the bridge and the two existing soffit lamps.
            for(int32 I=0;I<2;++I){
                const FVector P=Y*(S*(145+I*34))+Z*(Soffit-19);
                Pipe(P-X*Half,P+X*Half,27,I==0?Petrol:Copper);
                for(int32 K=-3;K<=3;++K){
                    const FVector Q=P+X*(K*Half*.26);
                    Pipe(Q-X*9,Q+X*9,35,Zinc);
                }
            }
            Box(Y*(S*Edge)+Z*(Soffit+8),{Half*2,12,17},Iron);
            Box(Y*(S*Edge)+Z*(Floor-5),{Half*2,16,11},Zinc);

            for(int32 K=0;K<4;++K){
                const double Axis=(K+.5)*Half*.25;
                Box({Axis*S,0,Floor+.62},{3,2*Edge-124,1.1},Iron);
                for(double D:{-1.,1.}){
                    Box({Axis*S,D*(Edge-87),Floor+.78},{Half*.24,19,1.1},Team);
                    Box({Axis*S,D*(Edge-87),Floor+1.54},{54,7,1.2},Signal);
                }
            }
            for(double D:{-1.,1.}) for(double Gap:{0.,36.}){
                const FVector A(S*(Half*.68+Gap),0,Floor+1.6);
                Bar(A,A+FVector(-S*39,D*65,0),11,Chalk,1.5);
            }
            if(Cable){
                const FVector P=Data.Captures[S>0?1:0];
                for(double D:{-1.,1.}){
                    const FVector Border=P+X*(D*327)+Z;
                    Box(Border,{62,2930,1.7},Iron);
                    Box(Border-X*(D*37),{8,2920,1},Ochre);
                    for(int32 I=-5;I<=5;++I) Box(Border+Y*(I*241)+Z,{50,48,1},Team);
                }
                // Both approaches see the lift designer's stripe and team
                // letter on the two load-bearing piers at balcony height.
                for(double D:{-1.,1.}){
                    const FVector Mark(S*1280,D*665,276);
                    Box(Mark,{18,208,131},Iron);
                    Box(Mark-X*(S*12),{8,195,105},Team);
                    Sign(Mark-X*(S*18),-S*X,S<0?TEXT("A  ^"):TEXT("B  ^"),71);
                    Box(Mark-X*(S*12)+Z*66,{12,192,8},Signal);
                    for(double L:{-1.,1.}) Box({S*1540+L*312,D*902,373},{29,1120,22},Iron);
                    Box({S*1540,D*1480,391},{718,11,14},Team);
                }
            }
        }
        for(const auto& Ramp:Data.Ramps){
            const FVector D=Ramp.End-Ramp.Start;
            const FQuat Tilt=D.Rotation().Quaternion();
            const FVector Up=Tilt.RotateVector(Z);
            const FVector Across=D.GetSafeNormal();
            for(double Side:{-1.,1.}){
                const FVector EdgeLine=(Ramp.Start+Ramp.End)*.5+Y*(Side*(Ramp.Width*.5-38))+Up*1.2;
                Box(EdgeLine,{D.Size(),30,1.7},Iron,Tilt);
                for(int32 I=-4;I<=4;++I)
                    Box(EdgeLine+D*(I*.108)+Up*1.1,{29,22,1.5},Ochre,Tilt);
                for(double T:{.24,.33}){
                    const FVector Tip=Ramp.Start+D*T+Up*1.8;
                    const FVector Tail=Tip-Across*34+Y*Side*58;
                    const FVector LocalAim=Tilt.UnrotateVector(Tail-Tip);
                    Box((Tip+Tail)*.5,{LocalAim.Size(),12,1.4},Chalk,Tilt*LocalAim.Rotation().Quaternion());
                }
            }
        }
    }

    void Finish()
    {
        for(double Side:{-1.,1.}){
            if(Cable) CableStation(Side);
            else WaterStation(Side);
            for(double J:{-1.,1.}) ControlBay(Side,J);
            Perimeter(Side);
            if(Cable){
                // Suspended runs between headframes clear the height limit.
                const FVector A(-Bounds.X-450,Side*681,1664);
                const FVector B(Bounds.X+450,Side*402,1915);
                CableSpan(A,B,248,13,Black);
                CableSpan(A+Y*(Side*65),B+Y*(Side*65),238,8,Iron);
                for(double T:{2./14.,5./14.,9./14.,12./14.}){
                    const FVector P=FMath::Lerp(A,B,T)-Z*(4*248*T*(1-T));
                    Bar(P,P+Y*(Side*65)+Z*(40*T*(1-T)),16,Ochre);
                }
            }
        }
        for(const auto& Block:Data.Blocks) Cabinet(Block);
        if(Owner.Layout!=TEXT("Well") && Owner.Layout!=TEXT("Badlands") && Owner.Layout!=TEXT("Dustbowl"))
            Walkway();
        Flush();
    }
};
} // namespace

void Dress(AArenaState& Arena,const FFortressMap& Map)
{
    if(Arena.GetNetMode()==NM_DedicatedServer) return;
    FSite Site(Arena,Map);
    Site.Finish();
}
} // namespace FortressArt
