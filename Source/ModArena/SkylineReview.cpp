#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaMode.h"
#include "Conversion/SaltRun.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"

namespace SkylineReview
{
static const TCHAR* const Layouts[]={TEXT("LongestYard"),TEXT("CampingGrounds"),TEXT("SpaceCTF"),TEXT("Deck16"),
    TEXT("FacingWorlds"),TEXT("Morpheus"),TEXT("DustII"),TEXT("Inferno"),TEXT("Nuke"),TEXT("Office"),
    TEXT("2Fort"),TEXT("Well"),TEXT("Badlands"),TEXT("Dustbowl"),TEXT("Orbital")};

static AArenaState* Spawn(UWorld* World,int32 I)
{
    AArenaState* S=I>=6 && I<10?static_cast<AArenaState*>(World->SpawnActor<ASaltRunState>()):World->SpawnActor<AArenaState>();
    S->Layout=Layouts[I];
    S->SetActorHiddenInGame(false);
    S->BuildGeometry();
    return S;
}
static FString Export(const AArenaState& S)
{
    FString Data;
    auto Row=[&](FString Name,int32 Solid,FTransform T,FLinearColor Color,float Glow){
        const auto P=T.GetTranslation(),D=T.GetScale3D()*100.;
        const auto Q=T.GetRotation();
        Data+=FString::Printf(TEXT("%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.7f,%.7f,%.7f,%.7f,%.4f,%.4f,%.4f,%.4f\n"),
            *Name,Solid,P.X,P.Y,P.Z,D.X,D.Y,D.Z,Q.X,Q.Y,Q.Z,Q.W,Color.R,Color.G,Color.B,Glow);
    };
    Row(TEXT("Spawn"),0,FTransform(S.Spawn),FLinearColor::White,0);
    for(const auto& P:S.PadLaunches)
        Row(TEXT("Lift"),0,FTransform(FRotator(0,(P.Target-P.Position).Rotation().Yaw,0),P.Position,FVector(P.Radius/100.)),FLinearColor::White,0);
    TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
    for(auto* C:Parts){
        if(!C->GetStaticMesh() || !C->IsVisible() || C->ComponentHasTag(TEXT("SkylineArt"))) continue;
        const FString Name=C->GetStaticMesh()->GetName();
        auto* Mat=Cast<UMaterialInstanceDynamic>(C->GetMaterial(0));
        const FLinearColor Color=Mat?Mat->K2_GetVectorParameterValue(TEXT("Tint")):FLinearColor::White;
        const float Glow=Mat?Mat->K2_GetScalarParameterValue(TEXT("Glow")):0;
        if(auto* Batch=Cast<UInstancedStaticMeshComponent>(C)){
            for(int32 J=0;J<Batch->GetInstanceCount();++J){
                FTransform X;
                if(Batch->GetInstanceTransform(J,X,true)) Row(Name,0,X,Color,Glow);
            }
        }else Row(Name,C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision,C->GetComponentTransform(),Color,Glow);
    }
    TInlineComponentArray<UPointLightComponent*> Lamps(&S);
    for(auto* Lamp:Lamps) Row(TEXT("Lamp"),0,Lamp->GetComponentTransform(),Lamp->GetLightColor(),Lamp->Intensity);
    return Data;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkylineExchange,"ModArena.Maps.Exchange",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSkylineExchange::RunTest(const FString&)
{
    FString Folder;
    const bool bExport=FParse::Value(FCommandLine::Get(),TEXT("MapExchange="),Folder) && !Folder.IsEmpty();
    if(bExport) IFileManager::Get().MakeDirectory(*Folder,true);
    int32 Count=0;
    for(int32 I=0;I<UE_ARRAY_COUNT(SkylineReview::Layouts);++I){
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT{GEngine->DestroyWorldContext(World); World->DestroyWorld(false);};
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        const auto* S=SkylineReview::Spawn(World,I);
        int32 Art=0,Launches=0;
        TInlineComponentArray<UStaticMeshComponent*> Components(S);
        for(const auto* Part:Components){
            if(!Part->ComponentHasTag(TEXT("SkylineArt"))) continue;
            ++Art;
            TestTrue(S->Layout+TEXT(" decoration has no collision"),Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            if(Part->GetStaticMesh()->GetName()==TEXT("SM_SC_Launch")) ++Launches;
        }
        TestTrue(S->Layout+TEXT(" has environment geometry"),Art>Launches);
        TestEqual(S->Layout+TEXT(" visible launch count"),Launches,S->PadLaunches.Num());
        Count+=Launches;
        for(const auto& Pad:S->PadLaunches){
            TestFalse(TEXT("Passing high above pad"),Pad.Touches(Pad.Position+FVector(0,0,70)));
            for(float Gravity:{-980.f*2.05f,-980.f*2.05f*.55f})
            for(int J=-1;J<8;++J){
                const FVector Feet=Pad.Position+FVector(0,0,2)+(J==-1?FVector::ZeroVector:FVector(99,0,0).RotateAngleAxis(J*45.,FVector::UpVector));
                TestTrue(TEXT("Touches launch ring"),Pad.Touches(Feet));
                const FVector Launch=Pad.Velocity(Feet,Gravity);
                const double Time=Pad.Duration(Gravity);
                TestTrue(TEXT("Trajectory ends at target"),(Feet+Launch*Time+FVector(0,0,.5*Gravity*Time*Time)).Equals(Pad.Target,.1));
                FVector From=Feet+FVector(0,0,88);
                for(int Step=1;Step<=60;++Step){
                    double T=Pad.Duration(Gravity)*Step/60.;
                    const FVector To=Feet+Launch*T+FVector(0,0,88.+.5*Gravity*T*T);
                    FHitResult Hit;
                    if(World->SweepSingleByChannel(Hit,From,To,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88)) && Step<60){
                        AddError(S->Layout+TEXT(" blocked ")+Pad.Position.ToString()+FString::Printf(TEXT(" edge %d step %d at "),J,Step)+Hit.ImpactPoint.ToString());
                        break;
                    }
                    From=To;
                }
            }
            TestTrue(S->Layout+TEXT(" landing support ")+Pad.Target.ToString(),World->LineTraceTestByChannel(Pad.Target+FVector(0,0,5),Pad.Target-FVector(0,0,5),ECC_Pawn));
        }
        if(!bExport) continue;
        const FString Data=SkylineReview::Export(*S);
        TestTrue(S->Layout,Data.Len()>512 && FFileHelper::SaveStringToFile(Data,*(Folder/(S->Layout+TEXT(".csv"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    }
    TestEqual(TEXT("Aimed launch routes"),Count,30);
    return !HasAnyErrors();
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#include "AssetCompilingManager.h"
#include "PreviewScene.h"

// Use only the map's own lights. A fixed exposure lets us compare different environments.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkylineCamera,"ModArena.Maps.Camera",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSkylineCamera::RunTest(const FString&)
{
    FString Folder;
    if(!FParse::Value(FCommandLine::Get(),TEXT("SkylineCamera="),Folder)) return true;
    IFileManager::Get().MakeDirectory(*Folder,true);
    struct FView { int I; FVector A,B,At; };
    static const FView Views[]={
        {0,{-129,-1070,209},{116,-1015,126},{0,-775,8}},
        {0,{-1730,-2090,975},{-1210,-2240,676},{44,306,245}},
        {1,{-675,-1080,688},{-330,-1060,653},{250,440,441}},
        {2,{-2510,-1540,820},{-2640,-985,655},{350,120,337}},
        {3,{742,1112,709},{204,1160,619},{-633,-329,236}},
        {4,{-476,-1580,762},{-211,-972,586},{2070,0,432}},
        {5,{-1965,-1700,877},{-1480,-1740,578},{565,25,180}},
        {6,{-781,-1551,686},{-480,-1590,620},{1090,-101,312}},
        {7,{-1650,1150,819},{-1250,1380,728},{640,-260,380}},
        {8,{-1750,-1320,1000},{-1260,-1160,949},{993,400,313}},
        {9,{-1630,-1160,702},{-1330,-1220,590},{851,332,295}},
        {10,{-2270,-1510,873},{-2020,-1250,712},{526,0,260}},
        {11,{-1650,1570,833},{-1240,1460,681},{898,0,246}},
        {12,{1970,1650,948},{1810,1250,818},{-800,0,290}},
        {13,{-2730,-1650,990},{-2390,-1550,833},{500,0,245}},
        {14,{-1840,1090,809},{-1770,640,621},{66,0,317}}
    };
    // For the optical check pan from 29 degrees off-axis to the lens center.
    // The following four shots use the arena lighting and playable sightlines.
    static const FView SkyViews[]={
        {0,{0,0,2100},{0,0,2100},{}},
        {4,{-1020,-905,472},{-824,-789,418},{}},
        {5,{834,301,484},{643,374,543},{}},
        {2,{522,-628,692},{775,-421,619},{}},
        {14,{-1041,284,573},{-811,113,438},{}}
    };
    const bool SkyOnly=FParse::Param(FCommandLine::Get(),TEXT("SkylineSky"));
    const int32 W=SkyOnly?1920:960,H=SkyOnly?1080:540;
    int32 Count=48;
    FParse::Value(FCommandLine::Get(),TEXT("SkylineFrames="),Count);
    Count=FMath::Clamp(Count,1,120);
    FString Report=TEXT("shot,map,mean,black_percent,white_percent\n");
    int32 Shot=0;
    FString Optics=TEXT("angle,width,height,peak,edge_pixels\n");
    auto Shots=SkyOnly?MakeArrayView(SkyViews):MakeArrayView(Views);
    // Render one discarded scene first. Within this synchronous automation
    // call the first scene can still show a placeholder during PSO setup.
    for(int Pass=SkyOnly?-1:0;Pass<Shots.Num();++Pass){
        const bool Warmup=Pass<0;
        const auto& View=Shots[Shot];
        FPreviewScene Stage(FPreviewScene::ConstructionValues()
            .SetEditor(false).SetTransactional(false).SetCreateDefaultLighting(false).SetForceMipsResident(true));
        auto* World=Stage.GetWorld();
        auto* S=SkylineReview::Spawn(World,View.I);
        FAssetCompilingManager::Get().FinishAllCompilation();
        if(GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
        World->SendAllEndOfFrameUpdates();
        USkyLightComponent::UpdateSkyCaptureContents(World);
        FlushRenderingCommands();
        auto* Target=NewObject<UTextureRenderTarget2D>();
        Target->RenderTargetFormat=RTF_RGBA8_SRGB;
        Target->InitAutoFormat(W,H);
        Target->UpdateResourceImmediate(true);
        auto* Cap=NewObject<USceneCaptureComponent2D>();
        Cap->TextureTarget=Target;
        if(SkyOnly){
            TInlineComponentArray<UStaticMeshComponent*> Tiles(S);
            bool bFound=false;
            for(auto* C:Tiles){
                if(!C->GetStaticMesh() || C->GetStaticMesh()->GetName()!=TEXT("SM_SC_Horizon")) continue;
                bFound=true;
                auto* Material=C->GetMaterial(0);
                TestTrue(TEXT("Camera-facing sky material"),Material && Material->GetMaterial()->GetName()==TEXT("M_SC_Celestial"));
            }
            TestTrue(TEXT("Sky present"),bFound);
        }
        Cap->CaptureSource=SCS_FinalColorLDR;
        Cap->bCaptureEveryFrame=false;
        Cap->bCaptureOnMovement=false;
        Cap->bAlwaysPersistRenderingState=false;
        Cap->ShowFlags.SetTemporalAA(false);
        Cap->ShowFlags.SetMotionBlur(false);
        Cap->FOVAngle=SkyOnly?83:(Shot==0?68:83);
        Cap->PostProcessBlendWeight=1;
        auto& PP=Cap->PostProcessSettings;
        PP.bOverride_AutoExposureMethod=true;
        PP.AutoExposureMethod=AEM_Manual;
        PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        PP.AutoExposureApplyPhysicalCameraExposure=false;
        PP.bOverride_AutoExposureBias=true;
        PP.AutoExposureBias=0;
        Stage.AddComponent(Cap,FTransform((View.At-View.A).Rotation(),View.A));
        const FString Path=Folder/FString::Printf(TEXT("Shot%02d.bgra"),Shot);
        TUniquePtr<FArchive> Stream;
        if(!Warmup && Count>1){
            Stream.Reset(IFileManager::Get().CreateFileWriter(*Path));
            if(!Stream) return false;
        }
        double Sum=0,Dark=0,Bright=0;
        for(int Frame=-4;Frame<(Warmup?0:Count);++Frame){
            const float U=Count>1?FMath::Max(Frame,0)/float(Count-1):.5f;
            FVector Eye=FMath::Lerp(View.A,View.B,U);
            FRotator Angle=(View.At-Eye).Rotation();
            if(SkyOnly){
                static const double Bearings[]={81.,24.,-127.69,128.53,-32.};
                const double Offset=Shot==0?29.*(1.-U):11.-22.*U;
                const double Pitch=Shot==0?FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(.215)/FMath::Cos(FMath::DegreesToRadians(Offset)))):6.;
                Angle=FRotator(Pitch,Bearings[Shot]-Offset,0);
            }
            Cap->SetWorldLocationAndRotation(Eye,Angle);
            World->SendAllEndOfFrameUpdates();
            Cap->CaptureScene();
            FlushRenderingCommands();
            if(Frame<0) continue;
            TArray<FColor> Pixels;
            auto* Res=Target->GameThread_GetRenderTargetResource();
            if(!Res || !Res->ReadPixels(Pixels) || Pixels.Num()!=W*H) return false;
            if(Stream) Stream->Serialize(Pixels.GetData(),W*H*4);
            if(SkyOnly && Shot==0 && (Frame==0 || Frame==Count-1)){
                const double Focal=W*.5/FMath::Tan(FMath::DegreesToRadians(Cap->FOVAngle*.5));
                const FVector Axis=Angle.UnrotateVector(FRotator(FMath::RadiansToDegrees(.215),81.,0).Vector());
                const double X=(W-1)*.5+Focal*Axis.Y/Axis.X,Y=(H-1)*.5-Focal*Axis.Z/Axis.X;
                const double R=Focal*.1479;
                // The disk can be brighter than the ring along any single ray.
                // Median-filter each arc at constant radius, then measure the
                // position and inner edge of that arc's brightest feature.
                TArray<double> Peaks,Edges;
                auto Locate=[&](double Bearing){
                    const int Start=int(.70*R),End=int(R*1.35);
                    TArray<double> Profile;
                    for(int I=Start;I<=End;++I){
                        TArray<double,TInlineAllocator<41>> Sector;
                        for(int Ray=-20;Ray<=20;++Ray){
                            const double A=FMath::DegreesToRadians(Bearing+Ray*1.8);
                            const int32 PX=FMath::Clamp(FMath::RoundToInt(X+I*FMath::Cos(A)),0,W-1);
                            const int32 PY=FMath::Clamp(FMath::RoundToInt(Y+I*FMath::Sin(A)),0,H-1);
                            const FColor C=Pixels[PY*W+PX];
                            Sector.Add((C.G*183+C.R*54+C.B*19)/256.);
                        }
                        Sector.Sort();
                        Profile.Add(Sector[Sector.Num()/2]);
                    }
                    int Index=0;
                    for(int I=1;I<Profile.Num();++I) if(Profile[I]>Profile[Index]) Index=I;
                    Peaks.Add(Profile[Index]);
                    auto Cross=[&](double Threshold){
                        int I=Index;
                        while(I>0 && Profile[I]>Profile[Index]*Threshold) --I;
                        return I;
                    };
                    Edges.Add(Cross(.8)-Cross(.2));
                    return Start+Index;
                };
                const int Width=Locate(0)+Locate(180);
                const int Height=Locate(90)+Locate(270);
                Peaks.Sort();
                Edges.Sort();
                const double Peak=(Peaks[1]+Peaks[2])*.5,Edge=(Edges[1]+Edges[2])*.5;
                Optics+=FString::Printf(TEXT("%.1f,%d,%d,%.2f,%.2f\n"),81.-Angle.Yaw,Width,Height,Peak,Edge);
                TestTrue(TEXT("Round photon ring"),FMath::Abs(Width-Height)<.06*R);
                TestTrue(TEXT("Resolved bright edge"),Peak>130 && Edge<=5 && FMath::Abs(Width-2*R)<.12*R);
            }
            for(const auto P:Pixels){
                const double L=(P.R*54+P.G*183+P.B*19)/256.;
                Sum+=L;
                Dark+=L<15;
                Bright+=L>246;
            }
        }
        if(Warmup){
            S->Destroy();
            continue;
        }
        if(Stream && !Stream->Close()) return false;
        const double N=double(W)*H*Count;
        Report+=FString::Printf(TEXT("%d,%s,%.2f,%.2f,%.2f\n"),Shot,*S->Layout,Sum/N,100.*Dark/N,100.*Bright/N);
        TestTrue(S->Layout+TEXT(" exposes visible geometry"),Dark/N<.98 && Bright/N<.90);
        S->Destroy();
        ++Shot;
    }
    if(SkyOnly) FFileHelper::SaveStringToFile(Optics,*(Folder/TEXT("Optics.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    return FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Meter.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
#endif
