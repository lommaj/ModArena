#include "ArenaMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace ArenaDetail
{
// Run against the actual loaded components, including capsule clearance, support
// and sight lines. The checks only run in a survey or automated route run.
void ProbeCourse(AArenaState* Arena)
{
    UWorld* World=Arena->GetWorld();
    const bool Outside=Arena->Layout==TEXT("Spillway");
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaClearance),false);
    for(FConstPlayerControllerIterator It=World->GetPlayerControllerIterator();It;++It){
        if(const auto* Controller=It->Get()) Query.AddIgnoredActor(Controller->GetPawn());
    }
    const auto Capsule=FCollisionShape::MakeCapsule(34,88);
    int32 Checks=0,Failed=0;
    auto Check=[&](bool Pass,const TCHAR* What,FVector At){
        ++Checks;
        if(!Pass){
            ++Failed;
            UE_LOG(LogTemp,Error,TEXT("COURSE clearance %s %s at %s"),*Arena->Layout,What,*At.ToString());
        }
    };
    auto Lane=[&](FVector A,FVector B){
        FHitResult Hit;
        bool Clear=!World->SweepSingleByChannel(Hit,A,B,FQuat::Identity,ECC_Pawn,Capsule,Query);
        Check(Clear,TEXT("blocked capsule"),Clear?B:Hit.Location);
        // A clear sweep over an opening would look like a pass. Also sample the floor.
        for(int i=0;i<=8;++i){
            FVector At=FMath::Lerp(A,B,i/8.);
            const bool Floor=World->LineTraceSingleByChannel(Hit,At,At-FVector(0,0,101),ECC_Pawn,Query);
            Check(Floor && Hit.ImpactNormal.Z>.7 && Hit.Distance>85,TEXT("missing or uneven support"),At);
        }
    };
    for(double X:{Arena->Spawn.X,Outside?2040.0:1970.0}){
        const FVector Start(X,0,92);
        for(double S:{-1.,1.}){
            const FVector Retreat(X,S*550,92);
            Lane(Start,Retreat);
            const bool Covered=World->LineTraceTestByChannel({0,0,146},Retreat+FVector(0,0,54),ECC_Visibility,Query);
            Check(Covered,TEXT("exposed side exit"),Retreat);
        }
    }
    if(Outside){
        Lane({-2040,0,92},{2040,0,92});
        Lane({-1150,-1110,404},{1150,-1110,404});
        Lane({-1360,1110,92},{1360,1110,92});
        for(double S:{-1.,1.}){
            Lane({-1940,S*1740,92},{1940,S*1740,92});
            Lane({S*2040,-1610,92},{S*2040,1610,92});
            // Sample all four high rails with a player-sized shape. Require a
            // clear start and a contact at the rail, not an earlier prop.
            for(double Z:{1450.,2920.}){
                for(double T:{-1.,-.5,0.,.5,1.}){
                    for(bool End:{false,true}){
                        const FVector Edge=End?FVector(S*2615,T*1700,Z):FVector(T*2400,S*1890,Z);
                        const FVector Out=End?FVector(S,0,0):FVector(0,S,0);
                        FHitResult Hit;
                        const bool Blocked=World->SweepSingleByChannel(Hit,Edge-170.*Out,Edge+170.*Out,FQuat::Identity,ECC_Pawn,Capsule,Query);
                        Check(Blocked && !Hit.bStartPenetrating && FMath::Abs(Hit.Distance-136.)<4.,
                            TEXT("jump boundary"),Edge);
                    }
                }
            }
            const bool Wall=World->LineTraceTestByChannel({0,S*1740,118},{0,S*2010,118},ECC_Pawn,Query);
            Check(Wall,TEXT("open cliff edge"),{0,S*1740,118});
        }
    }else{
        for(double S:{-1.,1.}){
            Lane({-1970,S*1390,92},{1970,S*1390,92});
            Lane({-1970,S*1390,392},{1970,S*1390,392});
        }
    }
    UE_LOG(LogTemp,Display,TEXT("MAPCHECK %s total=%d failed=%d"),*Arena->Layout,Checks,Failed);
}

// Match Survey's simulation clock. The player-height camera leaves shelter and
// turns toward the court. Capture a fixed triplet from this continuous movement.
void PanStudy(AArenaState* Arena,float Age)
{
    UWorld* World=Arena->GetWorld();
    Age+=FMath::Min(World->GetDeltaSeconds(),.035f);
    if(auto* PC=World->GetFirstPlayerController()){
        if(auto* Player=Cast<AArenaRunner>(PC->GetPawn())){
            const bool Outside=Arena->Layout==TEXT("Spillway");
            const double T=FMath::Clamp((Age-1.5)/4.35,0.,1.);
            const double Yaw=Outside?(-10.-42.*T):(-75.+69.*T);
            const FVector At=Outside?FVector(16+1770*T,1110,92):FVector(280,1510-1410*T,92);
            Player->GetCharacterMovement()->StopMovementImmediately();
            Player->SetActorLocation(At);
            PC->SetControlRotation(FRotator(-4,Yaw,0));
        }
    }
    if(Age<6.5f) World->GetTimerManager().SetTimerForNextTick(
        FTimerDelegate::CreateWeakLambda(Arena,[Arena,Age](){PanStudy(Arena,Age);}));
}

void PrepareSurvey(AArenaState* Arena)
{
    const TCHAR* Cmd=FCommandLine::Get();
    const bool Survey=FParse::Param(Cmd,TEXT("Survey"));
    if(!Survey && !FParse::Param(Cmd,TEXT("CourseTest")) && !FParse::Param(Cmd,TEXT("ArenaTest"))) return;
    UWorld* World=Arena->GetWorld();
    World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Arena,[Arena](){ProbeCourse(Arena);}));
    if(!Survey) return;
    if(FParse::Param(Cmd,TEXT("PanStudy"))){
        World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Arena,[Arena](){PanStudy(Arena,0);}));
        UE_LOG(LogTemp,Display,TEXT("MAPSTUDY %s shade-to-daylight pan"),*Arena->Layout);
    }

    if(FParse::Param(Cmd,TEXT("NeutralStudy"))){
        // Preserve viewpoint, fixture placement, material and luminance settings.
        // Remove colored illumination and haze for an A/B material comparison.
        TInlineComponentArray<ULightComponent*> Lights(Arena);
        for(auto* Light:Lights) Light->SetLightColor(FLinearColor::White);
        TInlineComponentArray<UExponentialHeightFogComponent*> Fogs(Arena);
        for(auto* Mist:Fogs) Mist->SetVisibility(false);
        TInlineComponentArray<UStaticMeshComponent*> Parts(Arena);
        for(auto* Part:Parts){
            auto* Material=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
            if(Material && Material->K2_GetScalarParameterValue(TEXT("Glow"))>0)
                Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor::White);
        }
        UE_LOG(LogTemp,Display,TEXT("MAPSTUDY %s neutral lights=%d"),*Arena->Layout,Lights.Num());
    }
    auto* View=World->GetGameViewport();
    if(View && FParse::Param(Cmd,TEXT("NaniteStudy"))){
        View->SetCurrentNaniteVisualizationMode(TEXT("Triangles"));
        View->SetViewMode(VMI_VisualizeNanite);
        UE_LOG(LogTemp,Display,TEXT("MAPSTUDY %s Nanite triangles"),*Arena->Layout);
    }
    if(View && FParse::Param(Cmd,TEXT("LumenStudy"))){
        View->SetCurrentLumenVisualizationMode(TEXT("Overview"));
        View->SetViewMode(VMI_VisualizeLumen);
        UE_LOG(LogTemp,Display,TEXT("MAPSTUDY %s Lumen overview"),*Arena->Layout);
    }
}

enum Finish { Tar, Steel, Zinc, Brass, Red, White, Amber, Glass, Signal, Enamel, Count };
struct FFinish { FLinearColor Color; float Roughness, Metal, Light; };
const FFinish Paint[]={
    {{.012f,.016f,.018f},.77f,.06f,0},
    {{.055f,.07f,.074f},.49f,.66f,0},
    {{.40f,.43f,.42f},.37f,.72f,0},
    {{.66f,.36f,.10f},.37f,.63f,0},
    {{.66f,.037f,.017f},.44f,.17f,0},
    {{.81f,.79f,.68f},.64f,.03f,0},
    {{.95f,.40f,.036f},.53f,.20f,0},
    {{.83f,.93f,1.f},.22f,.05f,7},
    {{1.f,.077f,.008f},.24f,.02f,5},
    {{.03f,.17f,.16f},.55f,.31f,0}
};

// Each finish and shape share one component. All of these parts are cosmetic.
struct FKit
{
    TArray<FTransform> Parts[2][Count];

    void Box(FVector Center,FVector Size,Finish Tint,FRotator Rot=FRotator::ZeroRotator)
    {
        Parts[0][Tint].Emplace(Rot,Center,Size/100.);
    }

    void Tube(FVector A,FVector B,double Width,Finish Tint)
    {
        const FVector Axis=B-A;
        Parts[1][Tint].Emplace(FQuat::FindBetweenNormals(FVector::UpVector,Axis.GetSafeNormal()),
            (A+B)*.5,FVector(Width,Width,Axis.Size())/100.);
    }

    void Cable(FVector A,FVector B,double Sag,double Width,Finish Tint)
    {
        FVector Last=A;
        for(int I=1;I<=16;I++){
            const double T=I/16.;
            FVector P=FMath::Lerp(A,B,T)-FVector(0,0,4*Sag*T*(1-T));
            Tube(Last,P,Width,Tint);
            Last=P;
        }
    }

    void Wheel(FVector Center,FVector Axis,double R)
    {
        const FVector Right=FVector::CrossProduct(FVector::UpVector,Axis);
        auto Point=[&](int I){
            const double A=2*PI*I/24;
            return Center+R*(FMath::Cos(A)*Right+FMath::Sin(A)*FVector::UpVector);
        };
        for(int I=0;I<24;I++){
            const FVector A=Point(I),B=Point(I+1);
            Tube(A-.08*(B-A),B+.08*(B-A),R*.155,Red);
            if(I%6==0) Tube(Center,A,R*.12,Red);
        }
        Tube(Center-12*Axis,Center+4*Axis,R*.38,Red);
        Tube(Center+4*Axis,Center+7*Axis,R*.21,Zinc);
    }

    // Gauge faces point west, with a cast rim, printed scale and individual needle.
    void Gauge(FVector Face,double Angle)
    {
        const FVector X=FVector::ForwardVector;
        Tube(Face+X*19,Face+X*5,20,Brass);
        Tube(Face+X*9,Face,42,Steel);
        Tube(Face+X,Face-X,40,Zinc);
        Tube(Face,Face-X*1.3,36,White);
        for(int I=-10;I<=10;I++){
            const double A=I*.22;
            const FVector D(0,FMath::Sin(A),FMath::Cos(A));
            Tube(Face-1.5*X+D*(I%5==0?12:14),Face-1.5*X+D*17,1.1,I<-6?Red:Tar);
        }
        Tube(Face-2*X,Face-2*X+FVector(0,14*FMath::Sin(Angle),14*FMath::Cos(Angle)),2,Red);
        Tube(Face-2*X,Face-4*X,5,Steel);
    }

    void Build(AArenaState* Owner,UStaticMesh* Block,UMaterialInterface* Material)
    {
        auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        int32 Total=0,Batches=0;
        for(int I=0;I<Count;I++){
            auto* Mat=UMaterialInstanceDynamic::Create(Material,Owner);
            Mat->SetVectorParameterValue(TEXT("Tint"),Paint[I].Color);
            Mat->SetScalarParameterValue(TEXT("Metal"),Paint[I].Metal);
            Mat->SetScalarParameterValue(TEXT("Rough"),Paint[I].Roughness);
            Mat->SetScalarParameterValue(TEXT("Glow"),Paint[I].Light);
            for(int Shape=0;Shape<2;Shape++){
                auto& Batch=Parts[Shape][I];
                if(Batch.IsEmpty()) continue;
                auto* Mesh=NewObject<UInstancedStaticMeshComponent>(Owner);
                Mesh->SetStaticMesh(Shape?Cylinder:Block);
                Mesh->SetMaterial(0,Mat);
                Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Mesh->SetCanEverAffectNavigation(false);
                Mesh->SetCastShadow(Paint[I].Light==0);
                Mesh->RegisterComponent();
                Mesh->AddInstances(Batch,false,true,false);
                Total+=Batch.Num();
                Batches++;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("DRESSING %d instances across %d batches"),Total,Batches);
    }
};

// Flush grates run beside the pipes. Recesses, crossbars and anchor tabs all
// share existing material batches and leave the smooth capsule floor intact.
void Drain(FKit& K,FVector Center,int Bays)
{
    K.Box(Center,{100.*Bays,27,.4},Tar);
    for(double S:{-1.,1.})
        K.Box(Center+FVector(0,S*14,.24),{100.*Bays,2,.6},Steel);
    for(int I=0;I<Bays;I++){
        const FVector Start=Center+FVector(100.*I-50.*Bays,0,.43);
        for(int J=0;J<10;J++)
            K.Box(Start+FVector(5.+10*J,0,0),{J?3.:6.,26,.4},J?Steel:Zinc);
    }
}

void PumpDetails(FKit& K)
{
    const FVector X(1,0,0), Z(0,0,1);
    for(double S:{-1.,1.}){
        Drain(K,{0,S*1540,.36},42);
        // Below the gallery the return lines sit on braced wall brackets.
        for(double PX:{-1560.,-775.,0.,775.,1560.}){
            const FVector P(PX,S*1694,0);
            const FVector In(0,-S,0);
            K.Box(P+132*Z,{14,9,208},Steel);
            K.Box(P+47*In+54*Z,{16,100,7},Steel);
            K.Tube(P+19*Z,P+85*In+53*Z,6,Zinc);
            K.Box(P+91*In+136*Z,{8,6,164},Zinc);
            K.Box(P+47*In+220*Z,{14,100,7},Steel);
            for(double Height:{54.,220.})
                K.Tube(P+91*In+Height*Z,P+97*In+Height*Z,8,Amber);
        }
        for(double PX:{-1120.,1120.}){
            const FVector Hub(PX,S*1578,93);
            const FVector In(0,-S,0);
            K.Tube(Hub-69*In,Hub-12*In,26,Steel);
            K.Tube(Hub-35*In,Hub-26*In,43,Brass);
            K.Wheel(Hub,In,32);
        }
        // Cross bars and fasteners bridge each recessed trench.
        for(int I=-200;I<=200;I++)
            K.Box({10.*I,S*327,.67},{2,17,.6},Steel);
        for(int I=-9;I<=9;I++)
            K.Box({210.*I+103,S*327,.77},{4,19,1},Zinc);
        for(double PX:{-661.,661.}){
            const FVector O(PX,550*S,0);
            const FVector In(0,-S,0);
            K.Gauge(O-X*144+Z*270,S*.56+PX*.0005);
            for(double U:{-1.,1.}) for(double V:{-1.,1.}){
                const FVector Bolt=O+X*(U*154)+In*(V*149);
                K.Tube(Bolt+73*Z,Bolt+77*Z,16,Zinc);
                K.Tube(Bolt+77*Z,Bolt+84*Z,10,Steel);
                K.Tube(O-148*X+In*(V*53)+(124+U*24)*Z,O-151*X+In*(V*53)+(124+U*24)*Z,5,Zinc);
            }
            // Bypass and hand wheel sit inside the plinth footprint.
            const FVector Hub=O+In*158+Z*140;
            K.Tube(Hub-48*In,Hub,29,Steel);
            K.Tube(Hub-14*In,Hub-7*In,44,Brass);
            K.Wheel(Hub,In,36);
            const FVector Stem=O+In*130;
            K.Tube(Stem+152*Z,Stem+432*Z,12,Brass);
            K.Tube(Stem+432*Z,O+432*Z,12,Brass);
            for(double H:{204.,299.,382.,432.})
                K.Tube(Stem+(H-6)*Z,Stem+(H+6)*Z,19,Steel);
            // Flange studs and the motor's cast cooling vents.
            for(int I=0;I<24;I++){
                const double A=I*PI/12;
                const FVector D(FMath::Cos(A),FMath::Sin(A),0);
                K.Tube(O+D*126+348*Z,O+D*126+359*Z,7,Zinc);
                K.Tube(O+D*53+410*Z,O+D*53+418*Z,5,Zinc);
                K.Box(O+D*111+365*Z,{8,16,17},Steel,FRotator(0,15.*I,0));
            }
            const FVector Port=O-108*X+In*87;
            K.Box(Port+249*Z,{39,49,85},Steel);
            K.Box(Port-21*X+249*Z,{4,41,76},Enamel);
            K.Box(Port-24*X+262*Z,{2,28,14},Amber);
            for(int I=0;I<4;I++) K.Box(Port-24*X+(223+6*I)*Z,{3,31,2},Tar);
            K.Tube(Port+212*Z,Port+83*Z,7,Tar);
            K.Tube(Port+94*Z,Port+74*Z,14,Zinc);
        }

        // Suspended power feeds and hoist hardware.
        for(double Y:{829.,850.,876.}){
            K.Cable({-1740,S*Y,815},{380,S*Y,770},Y*.12,4,Tar);
            K.Cable({380,S*Y,770},{1740,S*Y,815},Y*.09,4,Tar);
        }
        for(double PX:{-1740.,380.,1740.}){
            K.Box({PX,S*905,821},{19,227,21},Steel);
            K.Box({PX,S*814,850},{13,14,83},Steel);
        }
        if(S>0) for(int I=-9;I<=9;I++)
            if(FMath::Abs(I)>2) K.Box({380,94.*I,790},{85,12,74},I%2?Steel:Amber,FRotator(0,0,-27));
        // Conduit runs along both rear walls above the gallery floor.
        for(int I=0;I<3;I++)
            K.Tube({-2220,S*1634,365.+28*I},{2220,S*1634,365.+28*I},15,I?Steel:Red);
        for(int I=-5;I<=5;I++){
            K.Box({I*433.,S*1640,397},{12,95,9},Steel);
            K.Box({I*433.,S*1620,395},{10,8,95},Zinc);
        }
        for(double PX:{-1290.,1290.}){
            K.Box({PX,S*1640,540},{108,94,158},Steel);
            K.Box({PX,S*1590,540},{98,9,148},Enamel);
            K.Box({PX,S*1584,561},{76,5,48},Tar);
            for(int I=-1;I<=1;I++)
                K.Tube({PX+21*I,S*1584,562},{PX+21*I,S*1577,562},10,I==1?Signal:White);
            K.Box({PX,S*1582,505},{42,7,17},Amber);
        }
    }
}

void SpillwayDetails(FKit& K,AArenaState* Owner)
{
    const FVector X(1,0,0), Y(0,1,0), Z(0,0,1);
    Drain(K,{0,1270,1.34},22);
    // Each inspection outlet has a splash apron and graduated depth board.
    for(double PX:{-802.,-270.,489.}){
        const FVector Out(PX,1359,64);
        K.Box(Out,{108,8,122},Steel);
        K.Box(Out-6*Y,{93,5,107},Tar);
        for(int J=-4;J<=4;J++)
            K.Box(Out-12*Y+11*J*Z,{94,11,4},Zinc,FRotator(0,0,24));
        K.Box(Out-31*Y-54*Z,{113,61,4},Steel,FRotator(0,0,-9));
        const FVector Scale=Out-86*X-4*Y;
        K.Box(Scale+19*Z,{27,5,156},White);
        for(int J=0;J<15;J++)
            K.Box(Scale-4*Y+4*X+(J*10.-50)*Z,{J%5?10.:20.,3,4},J%5?Tar:Red);
    }
    for(double PX:{-1080.,-560.,0.,895.,1080.}){
        K.Box({PX,1290,203},{6,7,76},Zinc);
        K.Box({PX,1326,173},{9,74,7},Steel);
        K.Tube({PX,1280,173},{PX,1299,173},9,Amber);
    }
    // Gate leaves, marker plates, hoist cables and survey scales.
    for(int I=-1;I<=1;I++){
        const FVector O(2330,681.*I,0);
        const FVector Sign=O+518*Z;
        K.Box(Sign,{13,214,104},Steel);
        K.Box(Sign-8*X,{4,202,92},I?Enamel:Amber);
        auto* Label=NewObject<UTextRenderComponent>(Owner);
        Label->SetWorldLocationAndRotation(Sign-12*X,FRotator(0,180,0));
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetVerticalAlignment(EVRTA_TextCenter);
        Label->SetWorldSize(77);
        Label->SetText(FText::FromString(FString::Printf(TEXT("0%d"),I+2)));
        Label->SetTextRenderColor(I?FColor(245,241,213):FColor(15,18,19));
        Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Label->SetCastShadow(false);
        Label->RegisterComponent();
        for(double S:{-1.,1.}){
            for(double H:{38.,234.}){
                const FVector Base=O+H*Z+15*X;
                K.Tube(Base,Base+S*216*Y+195*Z,18,Steel);
            }
            for(int J=0;J<10;J++){
                const FVector P=O+S*234*Y+(38.+J*56)*Z;
                K.Tube(P+4*X,P-7*X,12,Zinc);
            }
            const FVector Motor=O+S*100*Y+887*Z;
            K.Tube(Motor,Motor+S*109*Y,70,Steel);
            for(int J=0;J<6;J++)
                K.Tube(Motor+S*(21+J*14)*Y,Motor+S*(26+J*14)*Y,83,Zinc);
        }
        K.Box(O+956*Z+40*X,{145,253,18},Steel);
        K.Tube(O+965*Z+40*X,O+987*Z+40*X,21,Signal);
    }
    for(double S:{-1.,1.}){
        const FVector Base(2198,S*340.5,0);
        K.Box(Base+142*Z,{16,34,268},White);
        for(int J=0;J<26;J++)
            K.Box(Base-10*X+(J*10+18)*Z+6*Y,{5,J%5?11.:22.,4},J%5?Tar:Red);
        // Maintenance ladders are outside the east cross-lane.
        for(double D:{-1.,1.})
            K.Tube({2170,S*1021+D*32,14},{2170,S*1021+D*32,737},7,Amber);
        for(int J=0;J<24;J++){
            const FVector Rung(2170,S*1021,27.+J*30.);
            K.Tube(Rung-32*Y,Rung+32*Y,5,Zinc);
            if(J%4==0) for(double D:{-1.,1.})
                K.Tube(Rung+D*32*Y,Rung+D*32*Y+59*X,8,Steel);
        }
        // Twin floodlight masts above the quarry rim.
        const FVector Foot(2020*S,1790,0);
        K.Tube(Foot,Foot+1370*Z,27,Steel);
        K.Tube(Foot,Foot+340*Z,50,Zinc);
        for(int J=0;J<2;J++){
            const FVector Rack=Foot+(1240+J*103)*Z;
            K.Tube(Rack-210*X,Rack+210*X,13,Steel);
            for(int L=-2;L<=2;L++){
                const FVector Lamp=Rack+L*81*X-33*Y;
                K.Box(Lamp,{75,58,78},Steel,{0,0,-24});
                K.Box(Lamp-28*Y-12*Z,{64,7,64},Glass,{0,0,-24});
            }
        }
        K.Tube(Foot+1370*Z,Foot+1393*Z,18,Signal);
    }
    // Service feed above the colonnade, leaving the cross-deck path unobstructed.
    K.Tube({-1650,1774,499},{1730,1774,499},88,Enamel);
    K.Tube({-1650,1774,580},{1730,1774,580},38,Steel);
    for(double A:{-1650.,-1100.,-550.,0.,550.,1100.,1730.}){
        K.Tube({A,1774,0},{A,1774,500},42,Steel);
        K.Tube({A-10,1774,499},{A+10,1774,499},112,Zinc);
        K.Tube({A-7,1774,580},{A+7,1774,580},57,Amber);
        K.Tube({A,1774,499},{A,1774,580},17,Steel);
    }
    for(double A:{-780.,940.}){
        K.Tube({A,1774,499},{A,1689,499},35,Brass);
        K.Wheel({A,1689,499},-Y,51);
    }
    for(double A:{-1080.,-560.,0.,895.,1080.}){
        const FVector Post(A,799,0);
        K.Box(Post+31*Z,{111,9,58},Steel);
        for(double D:{-1.,1.}){
            K.Tube(Post+D*40*X+31*Z,Post+D*40*X+31*Z-9*Y,12,Zinc);
            K.Tube(Post+219*Z,Post+281*Z+D*108*X,11,Steel);
        }
        K.Box(Post+269*Z,{196,11,24},Steel);
        K.Box(Post-8*Y+269*Z,{132,5,9},Amber);
    }
    for(int J=0;J<2;J++){
        const double P=J?575.:-940.;
        K.Tube({P,836,319},{P+356,836,319},11,Steel);
        for(double H:{362.,413.})
            K.Tube({P,836,H},{P+356,836,H},6,Amber);
        for(int I=0;I<=2;I++)
            K.Tube({P+178*I,836,312},{P+178*I,836,413},7,Zinc);
    }
    // Return lines and insulators above the gates.
    for(double S:{-1.,1.}){
        K.Tube({2400,S*1250,646},{2400,S*1250,1250},15,Steel);
        K.Tube({2320,S*1250,1220},{2480,S*1250,1220},10,Steel);
    }
    for(double A:{2330.,2400.,2470.}){
        K.Cable({A,-1250,1220},{A,1250,1220},130+(A-2400)*.47,4,Tar);
    }
}
}

void AArenaState::DressArena()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    ArenaDetail::FKit Kit;
    if(Layout==TEXT("PumpHouse")) ArenaDetail::PumpDetails(Kit);
    else if(Layout==TEXT("Spillway")) ArenaDetail::SpillwayDetails(Kit,this);
    else return;
    Kit.Build(this,Block,Alloy);
    ArenaDetail::PrepareSurvey(this);
}
