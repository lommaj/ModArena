#if WITH_DEV_AUTOMATION_TESTS
#include "Maps/BlockPlan.h"
#include "ArenaMode.h"
#include "FacingWorlds.h"
#include "StreetMarket.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltBallistics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Engine/World.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "CanalPlay.h"
#include "Conversion/RelayBuildables.h"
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
    if(S.Layout==TEXT("FacingWorlds")){
        int32 RingId=0;
        FacingWorlds::Ribbons([&](const TArray<FVector>& Ring){
            for(const auto& V:Ring) Row(FString::Printf(TEXT("Shelf%d"),RingId),1,FTransform(V),FLinearColor::White,0);
            ++RingId;
        });
    }
    for(const auto& P:S.PadLaunches)
        Row(TEXT("Lift"),0,FTransform(FRotator(0,(P.Target-P.Position).Rotation().Yaw,0),P.Position,FVector(P.Radius/100.)),FLinearColor::White,0);
    TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
    for(auto* C:Parts){
        if(!C->GetStaticMesh() || C->ComponentHasTag(TEXT("SkylineArt"))) continue;
        if(!C->IsVisible() && C->GetCollisionEnabled()==ECollisionEnabled::NoCollision) continue;
        FString Name=C->GetStaticMesh()->GetName();
        if(Name.StartsWith(TEXT("SM_SC_Loose"))) continue;
        for(const auto& Tag:C->ComponentTags)
            if(Tag.ToString().StartsWith(TEXT("Fort"))) Name=Tag.ToString();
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
        TestFalse(TEXT("Survey routes clear"),S->ActorHasTag(TEXT("CanalPathFailed")));
        if(S->Layout==TEXT("FacingWorlds")){
            TSet<FString> Belts;
            for(auto* Motion:TInlineComponentArray<URotatingMovementComponent*>(S)){
                if(!Motion->ComponentHasTag(TEXT("FaceOrbit"))) continue;
                auto* Debris=Cast<UStaticMeshComponent>(Motion->UpdatedComponent);
                if(!Debris || !Debris->GetStaticMesh()) return false;
                const auto Name=Debris->GetStaticMesh()->GetName();
                Belts.Add(Name);
                TestTrue(TEXT("Debris is decorative"),Debris->Mobility==EComponentMobility::Movable &&
                    Debris->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Motion->IsComponentTickEnabled());
                const auto Before=Debris->GetComponentRotation();
                Motion->TickComponent(.25f,LEVELTICK_All,&Motion->PrimaryComponentTick);
                const double Expected=Name==TEXT("SM_SC_FaceBelt")?-.43:-1.38;
                TestTrue(Name+TEXT(" spins at its own rate"),
                    FMath::Abs((Debris->GetComponentRotation()-Before).Roll-.25*Expected)<.001);
            }
            TestTrue(TEXT("Both independent orbit layers"),Belts.Num()==2 &&
                Belts.Contains(TEXT("SM_SC_FaceDust")) && Belts.Contains(TEXT("SM_SC_FaceBelt")));
            const auto Body=FCollisionShape::MakeCapsule(34,88);
            auto Clear=[&](FVector A,FVector B){
                FHitResult Hit;
                const FVector Lift(0,0,96);
                TestFalse(FString::Printf(TEXT("Facing Worlds clearance %s to %s"),*A.ToString(),*B.ToString()),
                    World->SweepSingleByChannel(Hit,A+Lift,B+Lift,FQuat::Identity,ECC_Pawn,Body));
            };
            FacingWorlds::Paths([&](const TArray<FVector>& Lane){
                for(int32 J=1;J<Lane.Num();++J){
                    const auto A=Lane[J-1], B=Lane[J];
                    Clear(A,B);
                    const int32 Steps=FMath::CeilToInt((A-B).Size()/80.);
                    for(int32 K=0;K<=Steps;++K){
                        const auto At=FMath::Lerp(A,B,double(K)/Steps);
                        TestTrue(TEXT("Supported route"),World->LineTraceTestByChannel(
                            At+FVector(0,0,4),At-FVector(0,0,4),ECC_Pawn));
                    }
                }
            });
            TestEqual(TEXT("Two portals per base"),S->Teleporters.Num(),4);
            for(const auto& Portal:S->Teleporters){
                const auto Forward=FRotator(0,Portal.ExitYaw,0).Vector();
                Clear(Portal.Entry+Forward*220,Portal.Entry);
                Clear(Portal.Exit,Portal.Exit+Forward*665);
                TestTrue(TEXT("Portal lands on stone"),World->LineTraceTestByChannel(
                    Portal.Exit+FVector(0,0,6),Portal.Exit-FVector(0,0,6),ECC_Pawn));
            }
            FVector Unsupported(1530,0,460),Apron(3070,650,3170),Ramp(1530,760,570);
            FCollisionQueryParams DropQuery;
            TestFalse(TEXT("Drop over a fissure returns home"),FacingWorlds::FindDrop(*World,DropQuery,Unsupported));
            TestTrue(TEXT("Long fall lands on the apron"),FacingWorlds::FindDrop(*World,DropQuery,Apron) && FMath::Abs(Apron.Z)<1.);
            TestTrue(TEXT("Ramp catches flag"),FacingWorlds::FindDrop(*World,DropQuery,Ramp) && FMath::Abs(Ramp.Z-340)<1.);
            for(auto Channel:{ECC_Pawn,ECC_Visibility}){
                for(double Z:{FacingWorlds::Mid,FacingWorlds::Roof})
                    TestFalse(TEXT("Sniper window sightline"),World->LineTraceTestByChannel(
                        {-3810,0,Z+156},{3810,0,Z+156},Channel));
                for(double D:{-1.,1.}){
                    for(double Y:{-400.,400.}) TestTrue(TEXT("Window cheeks block fire"),World->LineTraceTestByChannel(
                        {D*3810,Y,1396},{D*3100,Y,1396},Channel));
                    // Test the actual standing perch against both crossing lanes, not
                    // just a horizontal trace between the two towers.
                    for(double Y:{-FacingWorlds::Lane,FacingWorlds::Lane}){
                        for(double Height:{105.,156.})
                            TestFalse(TEXT("Crown sees crest at head and chest height"),World->LineTraceTestByChannel(
                                {D*3630,0,FacingWorlds::Roof+156},{0,Y,FacingWorlds::Crest+Height},Channel));
                        TestTrue(TEXT("Crown retains raised side cover"),World->LineTraceTestByChannel(
                            {D*3630,Y*.5,FacingWorlds::Roof+156},{0,Y,FacingWorlds::Crest+105},Channel));
                    }
                    TestFalse(TEXT("Open fissure"),World->LineTraceTestByChannel(
                        {D*1510,0,1200},{D*1510,0,-300},Channel));
                    TestTrue(TEXT("Crest hides opposite entrance"),World->LineTraceTestByChannel(
                        {-D*3160,760,160},{D*3400,0,230},Channel));
                }
            }
        }
        int32 Art=0,Launches=0;
        TInlineComponentArray<UStaticMeshComponent*> Components(S);
        for(const auto* Part:Components){
            if(!Part->ComponentHasTag(TEXT("SkylineArt"))) continue;
            ++Art;
            TestTrue(S->Layout+TEXT(" decoration has no collision"),Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            if(Part->GetStaticMesh()->GetName()==TEXT("SM_SC_Launch")) ++Launches;
        }
        TestTrue(S->Layout+TEXT(" has environment geometry"),Art>Launches || BlockPlan::Find(S->Layout));      // block maps are their own shape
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
        if(S->Layout==TEXT("2Fort")){
            int32 Fans=0,Water=0,Steam=0;
            for(auto* Motion:TInlineComponentArray<URotatingMovementComponent*>(S)){
                if(!Motion->ComponentHasTag(TEXT("FortFan"))) continue;
                auto* Fan=Cast<UStaticMeshComponent>(Motion->UpdatedComponent);
                if(!Fan || !Motion->IsComponentTickEnabled()) return false;
                const auto Before=Fan->GetComponentRotation();
                Motion->TickComponent(.25f,LEVELTICK_All,&Motion->PrimaryComponentTick);
                TestTrue(TEXT("Fan rotates without blocking the vault"),
                    FMath::Abs((Fan->GetComponentRotation()-Before).Roll) > 23 &&
                    Fan->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                ++Fans;
            }
            for(auto* Part:Components){
                if(Part->ComponentHasTag(TEXT("FortWater")) && Part->GetMaterial(0) &&
                    Part->GetMaterial(0)->GetFName()==TEXT("M_SC_Brine")) ++Water;
                if(Part->ComponentHasTag(TEXT("FortSteam"))) ++Steam;
            }
            TestEqual(TEXT("Two fans per vault"),Fans,4);
            TestEqual(TEXT("One continuous water sheet"),Water,1);
            // Water may only end against something solid. Walk its whole outline, and at
            // several depths look for a wall, step or sill between the wet and the dry side.
            // Tilted steps are measured in their own frame, exactly as they are drawn.
            TArray<UStaticMeshComponent*> Solids;
            for(auto* Part:Components)
                if(Part->GetStaticMesh() && Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision &&
                   Part->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block && Part->Bounds.Origin.Z-Part->Bounds.BoxExtent.Z<214) Solids.Add(Part);
            int32 Edges=0,Open=0;
            auto Held=[&](FVector A,FVector B){
                if((Canal::Surface(A)>0)==(Canal::Surface(B)>0)) return;
                ++Edges;
                for(double Z:{4.,60.,120.,180.,208.}){
                    bool Solid=false;
                    for(int32 I=0;I<=20 && !Solid;++I){
                        const FVector At=FMath::Lerp(A,B,I/20.)+FVector(0,0,Z);
                        for(auto* Part:Solids){
                            const FBox Box=Part->GetStaticMesh()->GetBoundingBox();
                            if(Box.IsInsideOrOn(Part->GetComponentTransform().InverseTransformPosition(At))){ Solid=true; break; }
                        }
                    }
                    if(!Solid && ++Open<=12) AddError(FString::Printf(TEXT("Water has an open side between %.0f %.0f and %.0f %.0f at height %.0f"),A.X,A.Y,B.X,B.Y,Z));
                }
            };
            for(double X=-3400;X<=3400;X+=20) for(double Y=-1650;Y<=1650;Y+=20){
                Held({X,Y,0},{X+20,Y,0});
                Held({X,Y,0},{X,Y+20,0});
            }
            TestTrue(TEXT("Water outline was walked"),Edges>400);
            TestEqual(TEXT("Every side of the water is held by something solid"),Open,0);
            TestEqual(TEXT("One steam assembly"),Steam,1);
            for(double D:{-1.,1.}){
                TestTrue(TEXT("Bridge deck is dry"),!Canal::Underwater({0,0,360}));
                TestTrue(TEXT("Dive below deck"),Canal::Underwater({0,0,166}));
                for(double K:{-1.,1.}){
                    TestTrue(TEXT("Water is level up to the pool steps"),Canal::Surface({D*1600,K*880,0})==214 && Canal::Surface({D*2270,K*880,0})==214);
                    TestTrue(TEXT("Landing and lower hall are dry"),!Canal::Underwater({D*2400,K*880,227}) && Canal::Surface({D*2700,K*880,0})==0 && Canal::Surface({D*3000,K*880,0})==0);
                    TestTrue(TEXT("Swim in the pool, wade on the steps"),Canal::Swims({D*2000,K*880,161}) && !Canal::Swims({D*2200,K*880,200}));
                    // The door ramps rise over the tunnel. Neither side may be open under their edge.
                    for(double Y:{580.,1180.}) for(double X=1850;X<=2115;X+=5) for(double Z=318;Z<=440;Z+=3){
                        const double In=Y<880?640.:1120.;
                        if(World->LineTraceTestByChannel({D*X,K*Y,Z},{D*X,K*In,Z},ECC_Visibility) ||
                           World->LineTraceTestByChannel({D*X,K*In,Z},{D*X,K*Y,Z},ECC_Visibility)) continue;
                        if(Z<360+(X-1840)*88/280) AddError(FString::Printf(TEXT("Gap under a door ramp at %.0f %.0f %.0f"),D*X,K*Y,Z));
                    }
                    auto Splashes=[&](double X,double From=320){
                        FHitResult Floor;
                        return World->LineTraceSingleByChannel(Floor,{D*X,K*880,From},{D*X,K*880,-20},ECC_Visibility) && Floor.GetComponent() &&
                            Floor.GetComponent()->GetMaterial(0) && Floor.GetComponent()->GetMaterial(0)->GetName().Contains(TEXT("Wet"));
                    };
                    TestTrue(TEXT("Wading splashes, the landing and the hall do not"),Splashes(2100) && Splashes(2260) && !Splashes(1980,560) && !Splashes(2445) && !Splashes(2750) && !Splashes(3000));
                }
                for(double K:{-270.,270.}){
                    const FVector Post(D*2260,K,1006);
                    TestFalse(TEXT("Battlements cover bridge"),World->LineTraceTestByChannel(Post,{0,0,490},ECC_Visibility));
                    TestFalse(TEXT("Battlements cover opposite post"),World->LineTraceTestByChannel(Post,{-Post.X,K,1006},ECC_Visibility));
                }
            }
        }
        if(S->Layout==TEXT("2Fort") || S->Layout==TEXT("FacingWorlds")){
            int32 Shells=0;
            for(const auto* Part:Components){
                if(!Part->GetStaticMesh()) continue;
                if(Part->ComponentHasTag(TEXT("Nightshift"))){
                    ++Shells;
                    TestTrue(TEXT("Replacement is visible"),!Part->bHiddenInGame);
                }
                const FString Name=Part->GetStaticMesh()->GetName();
                if(Name==TEXT("SM_Panel") || Name.StartsWith(TEXT("SM_Crag"))){
                    TestTrue(TEXT("Blockout hidden without changing collision"),Part->bHiddenInGame && !Part->CastShadow);
                }
            }
            TInlineComponentArray<UTextRenderComponent*> Labels(S);
            for(const auto* Label:Labels) TestTrue(TEXT("Legacy labels hidden"),Label->bHiddenInGame);
            TestEqual(S->Layout+TEXT(" has exactly one replacement"),Shells,1);
        }
        if(!bExport) continue;
        const FString Data=SkylineReview::Export(*S);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("WallAudit"))){
            for(const auto* Part:Components){
                if(!Part->ComponentHasTag(TEXT("Nightshift")) &&
                   !(S->Layout==TEXT("DustII") && Part->ComponentHasTag(TEXT("SkylineArt")) &&
                     !Part->ComponentHasTag(TEXT("VaultDust")))) continue;
                // Read the actual Unreal render buffers, including the Nanite fallback.
                const UStaticMesh* Mesh=Part->GetStaticMesh();
                const auto* RenderData=Mesh->GetRenderData();
                if(!RenderData || !RenderData->LODResources.Num()) return false;
                const auto& LOD=RenderData->LODResources[0];
                const auto& Positions=LOD.VertexBuffers.PositionVertexBuffer;
                const auto Indices=LOD.IndexBuffer.GetArrayView();
                if(Part->ComponentHasTag(TEXT("Nightshift"))){
                    const auto& Basis=LOD.VertexBuffers.StaticMeshVertexBuffer;
                    int32 Invalid=0;
                    for(uint32 IVertex=0;IVertex<Basis.GetNumVertices();++IVertex){
                        const auto X=Basis.VertexTangentX(IVertex);
                        const auto Y=Basis.VertexTangentY(IVertex);
                        if(X.X*X.X+X.Y*X.Y+X.Z*X.Z<.25f || Y.SizeSquared()<.25f) ++Invalid;
                    }
                    TestEqual(S->Layout+TEXT(" invalid render tangents"),Invalid,0);
                }
                if(!TestTrue(TEXT("Wall audit requires CPU indices"),Indices.Num()>0)) return false;
                TArray<FVector3f> Vertices;
                Vertices.Reserve(Indices.Num());
                for(int32 K=0;K<Indices.Num();++K) Vertices.Add(Positions.VertexPosition(Indices[K]));
                const auto File=Folder/(Mesh->GetName()+TEXT(".xyz"));
                TestTrue(TEXT("Export imported triangles"),FFileHelper::SaveArrayToFile(
                    MakeArrayView(reinterpret_cast<const uint8*>(Vertices.GetData()),Vertices.Num()*int32(sizeof(FVector3f))),*File));
            }
        }
#endif
        if(S->Layout==TEXT("DustII")){
            TestTrue(TEXT("Long Doors cover in artist exchange"),Data.Contains(TEXT("FortKeyCrate,1,")));
            int32 Old=0,Areas=0,Volumes=0;
            for(const auto* Part:Components){
                for(const auto& Tag:Part->ComponentTags){
                    if(Tag.ToString().StartsWith(TEXT("Fort"))){
                        TestTrue(TEXT("Gameplay shell is hidden and casts no shadow"),Part->bHiddenInGame && !Part->CastShadow);
                        break;
                    }
                }
                if(!Part->ComponentHasTag(TEXT("SkylineArt"))) continue;

                const FString Piece=Part->GetStaticMesh()->GetName();
                Old+=Piece==TEXT("SM_SC_Riad") || Piece==TEXT("SM_SC_DustII");
                Areas+=Piece.StartsWith(TEXT("SM_SC_Outpost"));
                if(Part->ComponentHasTag(TEXT("VaultDust"))){
                    ++Volumes;
                    const auto* Medium=Part->GetMaterial(0);
                    TestTrue(TEXT("Dust uses a volume, never an opaque box"),Medium && Medium->GetMaterial()->MaterialDomain==MD_Volume);
                }
            }
            TestEqual(TEXT("No older street or district mesh"),Old,0);
            TestEqual(TEXT("Outpost pieces"),Areas,12);
            TestEqual(TEXT("Vault volume"),Volumes,1);
            // Twelve outpost pieces and the vault dust.
            TestEqual(TEXT("No duplicate street decorations"),Art,13);
            TestFalse(TEXT("No duplicate proxy cubes for market props"),Data.Contains(TEXT("SM_SC_Loose")));
        }
        TestTrue(S->Layout,Data.Len()>512 && FFileHelper::SaveStringToFile(Data,*(Folder/(S->Layout+TEXT(".csv"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    }
    TestEqual(TEXT("Aimed launch routes"),Count,33);
    return !HasAnyErrors();
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneCaptureComponent2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "ContentStreaming.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#include "MaterialShared.h"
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
        {0,{1520,-1120,880},{1280,-1320,760},{-120,120,240}},
        {1,{-740,-960,640},{-380,-920,560},{240,220,260}},
        {2,{-2510,-1540,820},{-2640,-985,655},{350,120,337}},
        {3,{140,1280,740},{-80,1220,680},{0,-240,200}},
        {4,{-1200,-1680,1080},{-800,-1380,860},{1800,0,580}},
        {5,{-1965,-1700,877},{-1480,-1740,578},{565,25,180}},
        {6,{3199,5240,788},{3700,5100,752},{4185,2850,485}},
        {7,{-1780,1220,560},{-1360,1320,480},{960,-280,180}},
        {8,{-1480,2180,760},{-1080,2060,680},{680,-120,260}},
        {9,{-720,-1180,285},{-720,-1160,275},{-1180,220,185}},
        {10,{-1640,-90,720},{-1520,-20,690},{1200,0,460}},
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
    auto Fort=[](FVector P){return FVector((512-P.Y)*13.5,(P.X-512)*13.5,P.Z);};
    auto Street=[&](FVector A,FVector B,FVector At){return FView{6,Fort(A),Fort(B),Fort(At)};};
    const FView CisternViews[]={
        Street({512,531,19300},{512,528,17800},{512,510,0}),
        Street({731.6,548.8,375},{731.6,548.8,375},{762.1,509.2,375}),
        Street({814,529,375},{781,537,375},{738,526,371}),
        Street({903,407,375},{895,305,375},{863,169,605}),
        Street({913,227,662},{893,209,691},{745,219,441}),
        Street({643,326,655},{640,234,655},{742,189,570}),
        Street({529,574,505},{529,469,505},{474,388,186}),
        Street({532,257,110},{623,257,110},{839,258,300}),
        Street({226,509,380},{147,508,380},{113,479,395}),
        Street({221,342,380},{198,241,380},{171,134,375})
    };
    const FView GardenViews[]={
        Street({721,169,609},{726,159,578},{710,141,554}),
        Street({715,156,575},{703,156,576},{710,141,553}),
        Street({822,115,666},{840,100,641},{861,67,629}),
        Street({878,87,621},{859,88,613},{861,67,595}),
        Street({153,297,585},{125,256,465},{56,240,465}),
        Street({98,252,391},{86,231,367},{48,238,361}),
        Street({80,327,339},{71,307,305},{54,307,280}),
        Street({864,405,377},{872,430,372},{906,434,346}),
        Street({890,420,345},{891,442,324},{906,434,308}),
        Street({751,157,594},{734,155,586},{740,141,540})
    };
    const FView MarketViews[]={
        Street({852,84,638},{858,83,628},{861,67,613}),
        Street({854,76,659},{858,75,650},{858,68,623}),
        Street({865,90,640},{859,89,635},{861,67,654}),
        Street({694,161,592},{697,159,589},{695,139,566}),
        Street({687,159,605},{691,158,594},{681,139,567}),
        Street({733,543,375},{765,535,375},{814,517,420}),
        Street({770,522,357},{781,520,350},{777,490,329}),
        Street({877,448,367},{880,415,366},{852,402,445}),
        Street({747,161,586},{737,159,581},{740,141,584}),
        Street({895,422,371},{892,436,365},{906,434,370})
    };
    // Continuous eye height above each surveyed route, no extra capture lights.
    const FView MedinaViews[]={
        Street({886,466,375},{883,442,375},{882,340,455}),
        Street({879,409,375},{880,378,375},{891,250,482}),
        Street({882,222,404},{880,193,489},{873,70,687}),
        Street({837,99,655},{854,95,655},{885,57,792}),
        Street({165,263,380},{138,264,380},{48,249,432}),
        Street({691,550,375},{683,549,375},{661,525,490}),
        Street({731,539,375},{756,537,375},{820,525,455}),
        Street({799,525,375},{779,527,375},{719,534,469}),
        Street({902,523,375},{889,523,375},{845,526,552}),
        Street({878,385,375},{878,420,375},{894,558,482})
    };
    const FView KilnViews[]={
        Street({674,151,577},{683,150,569},{681,138,540}),
        Street({682,154,569},{684,154,571},{679,138,566}),
        Street({747,154,577},{752,152,571},{750,137,551}),
        Street({754,158,589},{760,157,575},{755,138,569}),
        Street({687,152,565},{691,152,569},{694,139,533}),
        Street({854,77,669},{857,76,661},{860,68,618}),
        Street({780,518,332},{789,513,320},{784,491,288}),
        Street({737,157,583},{745,156,579},{740,141,548}),
        Street({871,452,381},{867,421,367},{846,413,389}),
        Street({680,160,579},{682,159,577},{683,138,569})
    };
    const FView ReliefViews[]={
        Street({729,539,375},{747,537,375},{815,519,473}),
        Street({796,531,375},{777,533,375},{725,513,409}),
        Street({758,528,375},{763,519,375},{786,498,307}),
        Street({887,458,375},{883,429,375},{872,352,403}),
        Street({876,201,465},{878,179,530},{881,155,438}),
        Street({867,252,375},{856,241,375},{844,213,391}),
        Street({809,111,655},{827,115,655},{851,72,568}),
        Street({685,548,375},{678,543,375},{661,529,454}),
        Street({883,522,375},{872,522,375},{845,521,538}),
        Street({807,527,375},{793,519,375},{734,529,550})
    };
    const FView CaravanViews[]={
        Street({729,539,375},{747,537,375},{815,519,473}),
        Street({731,529,375},{745,529,375},{819,526,396}),
        Street({885,468,375},{883,440,375},{878,351,439}),
        Street({878,379,375},{881,411,375},{889,557,450}),
        Street({882,264,375},{885,237,375},{886,112,604}),
        Street({882,194,486},{883,167,565},{888,130,665}),
        Street({807,168,655},{782,175,655},{696,191,701}),
        Street({172,284,380},{159,276,380},{90,191,475}),
        Street({824,679,375},{801,668,375},{731,586,442}),
        Street({896,522,375},{883,522,375},{845,526,558})
    };
    // The first five views track a fixed surface point while strafing.
    const FView WallViews[]={
        Street({469,504,198},{469,560,332},{437,535,451}),
        Street({479,446,110},{454,455,110},{425,466,190}),
        Street({164,498,380},{212,504,380},{203,530,478}),
        Street({465,817,595},{473,867,595},{420,845,650}),
        Street({807,164,655},{776,175,655},{775,135,747}),
        Street({731,529,375},{764,529,375},{819,526,396}),
        Street({888,434,375},{888,365,375},{846,389,520}),
        Street({878,379,375},{881,416,375},{889,557,450}),
        Street({127,264,380},{117,218,380},{48,246,572}),
        Street({882,194,486},{883,157,598},{888,130,665})
    };
    const FView ArcadeViews[]={
        Street({729,539,375},{747,537,375},{815,519,473}),
        Street({773,520,375},{783,524,375},{792,543,486}),
        Street({775,527,375},{762,522,375},{770,552,389}),
        Street({885,468,375},{883,440,375},{878,351,439}),
        Street({870,436,345},{873,423,345},{862,416,234}),
        Street({878,379,375},{881,411,375},{889,557,450}),
        Street({825,679,375},{802,674,375},{727,558,445}),
        Street({812,651,375},{789,650,375},{790,600,528}),
        Street({807,168,655},{782,175,655},{696,191,701}),
        Street({882,194,486},{883,158,595},{888,130,665})
    };
    const FView TextileViews[]={
        Street({872,404,375},{872,415,375},{852,412,380}),
        Street({864,420,357},{862,416,357},{852,412,351}),
        Street({766,526,375},{775,527,375},{769,552,382}),
        Street({771,521,375},{780,522,375},{777,496,385}),
        Street({908,84,655},{917,83,655},{915,63,662}),
        Street({885,468,375},{881,438,375},{864,391,404})
    };
    const FView NightViews[]={
        {10,{-2410,-236,1012},{-2228,62,1010},{1000,0,508}},
        {10,{-1450,-49,517},{-680,31,518},{2100,0,655}},
        {10,{610,901,257},{610,901,257},{1840,870,248}},
        {10,{640,901,248},{1470,884,139},{2360,880,152}},
        {10,{1650,-850,525},{2142,-862,612},{3040,-922,614}},
        {4,{-1820,-7420,4510},{-360,-8400,4160},{0,0,845}},
        {4,{-2640,-876,208},{-920,-962,744},{4100,0,1760}},
        {4,{820,-3550,-890},{2410,-3300,-410},{3050,-600,110}},
        {4,{3910,-176,1398},{3840,132,1398},{-3600,0,1665}}
    };
    const FView OrbitViews[]={
        {4,{-1820,-7420,4510},{-360,-8400,4160},{0,0,845}},
        {4,{-3040,-1000,162},{-3040,-1000,162},{4200,630,1750}},
        {4,{-2640,-876,208},{-920,-962,744},{4100,0,1760}},
        {4,{-490,-952,852},{179,-700,849},{4060,0,1550}},
        {4,{820,-3550,-890},{2410,-3300,-410},{3050,-600,110}},
        {4,{3580,136,189},{4040,244,196},{4890,482,359}},
        {4,{3910,-176,1398},{3840,132,1398},{-3600,0,1665}},
        {4,{-3630,0,3146},{-3630,0,3146},{0,760,785}}
    };
    // At the 2Fort vault. The camera visits each mechanical pivot in turn.
    const FView WorkshopViews[]={
        {10,{4800,-672,102},{4830,-596,82},{4970,-470,49}},
        {10,{4880,-614,94},{4802,-492,77},{4960,-470,63}},
        {10,{4868,-380,89},{4890,-327,107},{4960,-470,69}},
        {10,{4810,-598,124},{4854,-640,92},{4960,-470,71}},
        {10,{4844,-560,65},{4835,-386,84},{4960,-470,65}},
        {10,{4821,-382,107},{4864,-336,80},{4970,-470,44}},
        {10,{4790,-503,205},{4840,-440,180},{4970,-470,6}},
        {10,{4680,-655,160},{4630,-546,111},{4970,-450,43}}
    };
    const FView CanalViews[]={
        {10,{-2410,-236,1012},{-2228,62,1010},{1000,0,508}},
        {10,{-1450,-49,517},{-680,31,518},{2100,0,655}},
        {10,{720,-570,874},{960,-711,772},{2135,0,736}},
        {10,{610,901,257},{610,901,257},{1840,870,248}},
        {10,{640,901,248},{1470,884,139},{2360,880,152}},
        {10,{1650,-850,525},{2142,-862,612},{3040,-922,614}},
        {10,{2760,-642,611},{3100,-754,608},{4290,-879,305}},
        {10,{4730,0,1012},{4630,0,1012},{5500,0,1030}},
        {10,{4490,-80,158},{4690,-200,158},{5470,-870,200}},
        {10,{2940,642,1008},{2640,358,1009},{2250,0,969}}
    };
    const FView NightProbeViews[]={
        {10,{-820,-105,530},{-820,105,530},{-2120,368,573}},
        {10,{966,914,179},{1180,850,179},{1540,360,193}},
        {4,{2500,-280,256},{2500,-120,256},{3308,696,443}},
        // Aim at the actual relief surface, clear of the wheel rim and raised letters.
        {4,{-3900,132,185},{-3900,-132,185},{-4502,0,420}},
        {4,{-5100,390,168},{-5100,-390,168},{-5640,43,328}}
    };
    // Five Blade Runner 2027 Morpheus showcase views (index 5 = Morpheus in Layouts[]):
    // 0: Establishing sweep across all 3 towers, Tyrell pyramid & cosmic sky
    // 1: Mid-height south ramp & helipad combat approach
    // 2: Close-up helipad wet puddles, crimson strobes & spinning exhaust fan
    // 3: Tower 2 lobby holographic billboards & damp concrete reflections
    // 4: Tower 3 stepped canopy, glowing crimson spire & abyss megacity sweep
    const FView MorpheusViews[]={
        {5,{-1965,-1700,877},{-1520,-1680,640},{565,25,180}},
        {5,{-1480,-1740,578},{-980,-1420,440},{620,-180,240}},
        {5,{220,-1220,520},{540,-1080,440},{960,-680,275}},
        {5,{-420,-120,420},{-620,-280,385},{-1280,-440,380}},
        {5,{-760,460,1180},{-220,340,1080},{240,1020,1080}}
    };
    const bool MorpheusTour=FParse::Param(FCommandLine::Get(),TEXT("MorpheusTour"));
    const bool NightProbes=FParse::Param(FCommandLine::Get(),TEXT("NightProbes"));
    const bool Canal=FParse::Param(FCommandLine::Get(),TEXT("CanalTour"));
    const bool Orbit=FParse::Param(FCommandLine::Get(),TEXT("OrbitTour"));
    const bool Workshop=FParse::Param(FCommandLine::Get(),TEXT("WorkshopTour"));
    const bool Night=Workshop || Orbit || Canal || NightProbes || FParse::Param(FCommandLine::Get(),TEXT("NightTour"));
    const bool Textiles=FParse::Param(FCommandLine::Get(),TEXT("TextileTour"));
    const bool Arcade=FParse::Param(FCommandLine::Get(),TEXT("ArcadeTour"));
    const bool Walls=FParse::Param(FCommandLine::Get(),TEXT("WallTour"));
    const bool ProbesOnly=Walls && FParse::Param(FCommandLine::Get(),TEXT("WallProbesOnly"));
    const bool Caravan=FParse::Param(FCommandLine::Get(),TEXT("CaravanTour"));
    const bool Relief=Arcade || Caravan || FParse::Param(FCommandLine::Get(),TEXT("ReliefTour"));
    const bool Medina=Textiles || Walls || Relief || FParse::Param(FCommandLine::Get(),TEXT("MedinaTour"));
    const bool Kiln=FParse::Param(FCommandLine::Get(),TEXT("KilnTour"));
    const bool MarketTour=Kiln || FParse::Param(FCommandLine::Get(),TEXT("MarketTour"));
    const bool Gardens=MarketTour || FParse::Param(FCommandLine::Get(),TEXT("GardenTour"));
    const bool Cistern=Medina || Gardens || FParse::Param(FCommandLine::Get(),TEXT("CisternTour"));
    const bool SkyOnly=FParse::Param(FCommandLine::Get(),TEXT("SkylineSky"));
    const int32 W=SkyOnly?1920:(Cistern || Night || MorpheusTour)?1280:960,H=SkyOnly?1080:(Cistern || Night || MorpheusTour)?720:540;
    int32 Count=48;
    FParse::Value(FCommandLine::Get(),TEXT("SkylineFrames="),Count);
    Count=FMath::Clamp(Count,1,120);
    FString Report=TEXT("shot,map,mean,black_percent,white_percent\n");
    FString Detail=TEXT("shot,color_px,normal_px,mean_gradient,edge_percent\n");
    UTexture2D* Dye=nullptr;
    UTexture2D* Yarn=nullptr;
    if(Textiles){
        Dye=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Foundry/Skyline/T_SC_Wool"));
        Yarn=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Foundry/Skyline/T_SC_Wool_N"));
        if(!TestNotNull(TEXT("Dye map"),Dye) || !TestNotNull(TEXT("Yarn map"),Yarn)) return false;
    }
    auto Loaded=[](const UTexture2D* Tex){
        return Tex->GetSizeX() >> FMath::Max(0,Tex->GetNumMips()-Tex->GetNumResidentMips());
    };
    auto CheckTextiles=[&](){
        return TestEqual(TEXT("Dye fully resident"),Loaded(Dye),4096)
            && TestEqual(TEXT("Yarn fully resident"),Loaded(Yarn),4096);
    };
    int32 Shot=0;
    FString Optics=TEXT("angle,width,height,peak,edge_pixels\n");
    auto Shots=MorpheusTour?MakeArrayView(MorpheusViews):Workshop?MakeArrayView(WorkshopViews):Orbit?MakeArrayView(OrbitViews):Canal?MakeArrayView(CanalViews):NightProbes?MakeArrayView(NightProbeViews):Night?MakeArrayView(NightViews):Textiles?MakeArrayView(TextileViews):Arcade?MakeArrayView(ArcadeViews):Walls?MakeArrayView(WallViews):Caravan?MakeArrayView(CaravanViews):Relief?MakeArrayView(ReliefViews):Medina?MakeArrayView(MedinaViews):Kiln?MakeArrayView(KilnViews):MarketTour?MakeArrayView(MarketViews):Gardens?MakeArrayView(GardenViews):Cistern?MakeArrayView(CisternViews):SkyOnly?MakeArrayView(SkyViews):MakeArrayView(Views);
    // Render one discarded scene first. Within this synchronous automation
    // call the first scene can still show a placeholder during PSO setup.
    bool Warmup=true;
    while(Shot<(ProbesOnly?5:Shots.Num())){
        const auto& View=Shots[Shot];
        FPreviewScene Stage(FPreviewScene::ConstructionValues()
            .SetEditor(false).SetTransactional(false).SetCreateDefaultLighting(false).SetForceMipsResident(true));
        auto* World=Stage.GetWorld();
        auto* S=SkylineReview::Spawn(World,View.I);
        TArray<ARelayBuildable*> Equipment;
        if(Workshop){
            auto Machine=[&](ERelayBuildKind Type,double Y,int32 Rank){
                const double Z=Type>=ERelayBuildKind::TeleEntrance?10.:44.;
                auto* Unit=World->SpawnActor<ARelayBuildable>(FVector(4970,Y,Z),FRotator(0,180,0));
                Unit->Kind=Type;
                Unit->Team=Shot%2;
                Unit->Level=Rank;
                Unit->Rockets=Rank==3?12:0;
                Unit->TurretYaw=180;
                Unit->MaxHealth=Unit->Health=Rank==3?216:Rank==2?180:150;
                Unit->Present(*S,0);
                Equipment.Add(Unit);
                for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Unit)){
                    TestTrue(TEXT("Deployed mesh present"),Part->GetStaticMesh()!=nullptr);
                    TestTrue(TEXT("Team finish bound"),Part->GetMaterialIndex(TEXT("Signal"))==INDEX_NONE ||
                        Part->GetMaterial(Part->GetMaterialIndex(TEXT("Signal")))->IsA<UMaterialInstanceDynamic>());
                }
            };
            if(Shot<5 || Shot==7) Machine(ERelayBuildKind::Sentry,-470,Shot<2?1:Shot==2?2:3);
            if(Shot==5 || Shot==7) Machine(ERelayBuildKind::Dispenser,Shot==7?-340:-470,1);
            if(Shot>=6){
                Machine(ERelayBuildKind::TeleEntrance,Shot==7?-600:-529,1);
                Machine(ERelayBuildKind::TeleExit,Shot==7?-224:-411,1);
            }
            // Local softbox illuminates moving machined parts in the vault.
            auto* Key=NewObject<UPointLightComponent>(S);
            Key->SetWorldLocation({4830,-580,234});
            Key->SetMobility(EComponentMobility::Movable);
            Key->SetIntensityUnits(ELightUnits::Candelas);
            Key->SetIntensity(760);
            Key->SetAttenuationRadius(460);
            Key->SetSourceRadius(65);
            Key->SetCastShadows(true);
            Key->RegisterComponent();
        }
        FAssetCompilingManager::Get().FinishAllCompilation();
        if(GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
        // This synchronous camera loop never runs the normal per-frame streamer.
        // Spawned actors are outside FPreviewScene's AddComponent residency path.
        UMaterialInstanceDynamic* OrbitSky=nullptr;
        if(Night || MorpheusTour || (Warmup && S->Layout==TEXT("DustII"))){
            TSet<UTexture2D*> Surfaces;
            TSet<UMaterialInterface*> Materials;
            TInlineComponentArray<UStaticMeshComponent*> Meshes(S);
            for(auto* Machine:Equipment)
                for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Machine)) Meshes.Add(Part);
            for(auto* Mesh:Meshes){
                if(Mesh->ComponentHasTag(TEXT("OrbitalSky"))) OrbitSky=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                for(int32 Slot=0;Slot<Mesh->GetNumMaterials();++Slot){
                    if(auto* Material=Mesh->GetMaterial(Slot)) Materials.Add(Material);
                }
            }
            for(auto* Material:Materials){
                TArray<UTexture*> Used;
                Material->GetUsedTextures(Used);
                for(auto* Texture:Used){
                    auto* Map=Cast<UTexture2D>(Texture);
                    if(Map && (Map->GetPathName().StartsWith(TEXT("/Game/Foundry/Skyline/")) ||
                       (Workshop && Map->GetPathName().StartsWith(TEXT("/Game/Pickups/Armory/Atelier/"))))) Surfaces.Add(Map);
                }
            }
            if(Textiles && !TestTrue(TEXT("Both textile maps are bound to the scene"),
                                    Surfaces.Contains(Dye) && Surfaces.Contains(Yarn))) return false;
            if(Warmup || Workshop){
                for(auto* Texture:Surfaces) Texture->SetForceMipLevelsToBeResident(120.f);
                IStreamingManager::Get().StreamAllResources(15.f);
                for(auto* Texture:Surfaces) Texture->WaitForStreaming();
            }
            if(Workshop){
                int32 Finishes=0;
                for(auto* Surface:Surfaces) if(Surface->GetPathName().StartsWith(TEXT("/Game/Pickups/Armory/Atelier/"))){
                    TestTrue(TEXT("Workshop material at full resolution"),Loaded(Surface)==Surface->GetSizeX());
                    ++Finishes;
                }
                TestTrue(TEXT("Machined surfaces and normal maps"),Finishes>=4);
            }
            if(Night){
                if(View.I==4){
                    auto* Atlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Foundry/Skyline/T_SC_OrbitalSky"));
                    if(!TestTrue(TEXT("Facing Worlds orbital sky resident"),OrbitSky && Atlas && Surfaces.Contains(Atlas) && Loaded(Atlas)==8192)) return false;
                }
                for(const TCHAR* Key:{TEXT("T_SC_Ceramica"),TEXT("T_SC_Keel"),TEXT("T_SC_Rainstone"),TEXT("T_SC_Brine"),TEXT("T_SC_Regolith"),TEXT("T_SC_Talus"),TEXT("T_SC_Crust")}){
                    if(View.I==4 && FStringView(Key)==TEXT("T_SC_Brine")) continue;
                    if(View.I!=4 && (FStringView(Key)==TEXT("T_SC_Regolith") || FStringView(Key)==TEXT("T_SC_Talus") || FStringView(Key)==TEXT("T_SC_Crust"))) continue;
                    for(const TCHAR* Suffix:{TEXT(""),TEXT("_N")}){
                        const FString Id=FString(Key)+Suffix;
                        auto* T=LoadObject<UTexture2D>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/"))+Id));
                        if(!TestTrue(Id+TEXT(" bound and resident"),T && Surfaces.Contains(T) && Loaded(T)==2048)) return false;
                    }
                }
            }
        }
        if(Textiles && !Warmup && !CheckTextiles()) return false;
        if(Medina && !Warmup && Shot==0){
            for(const TCHAR* Name:{TEXT("M_Riad"),TEXT("M_Riad_Dust"),TEXT("M_SC_Wool")}){
                auto* Parent=LoadObject<UMaterial>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/"))+Name));
                auto* Resource=Parent?Parent->GetMaterialResource(GMaxRHIShaderPlatform):nullptr;
                if(!TestNotNull(TEXT("Riad material resource"),Resource)) return false;
                if(FStringView(Name)==TEXT("M_SC_Wool")){
                    TestTrue(TEXT("Wool is visible on the folded return"),Parent->IsTwoSided());
                }
                // UE may defer unused permutations. Check the active shader map after the first draw.
                Resource->FinishCompilation();
                for(const auto& Error:Resource->GetCompileErrors()) AddError(Error);
                auto* Shaders=Resource->GetGameThreadShaderMap();
                if(!TestTrue(FString(Name)+TEXT(" shader map is renderable"),Shaders && Shaders->IsValidForRendering())) return false;
            }
            for(const TCHAR* Tile:{TEXT("Ashlar"),TEXT("Pavers"),TEXT("Cobbles"),TEXT("Calcine"),
                                   TEXT("Indigo"),TEXT("Rosewash"),TEXT("Terra"),TEXT("Planks")}){
                auto* MI=LoadObject<UMaterialInterface>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/MI_Riad_"))+Tile));
                if(!TestNotNull(TEXT("Street surface"),MI)) return false;
                for(const TCHAR* Pin:{TEXT("Height"),TEXT("Normal"),TEXT("Albedo"),TEXT("ARM")}){
                    UTexture* Tex=nullptr;
                    const bool Bound=MI->GetTextureParameterValue(FMaterialParameterInfo(FName(Pin)),Tex);
                    TestTrue(FString(Tile)+TEXT(" ")+Pin,Bound && Tex && Tex->GetName().StartsWith(FString(TEXT("T_Riad_"))+Tile+TEXT("_")));
                }
            }
        }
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
                TestTrue(TEXT("Camera-facing sky material"),Material && Material->GetMaterial()->GetName()==(View.I==4?TEXT("M_SC_Precession"):TEXT("M_SC_Celestial")));
            }
            TestTrue(TEXT("Sky present"),bFound);
        }
        Cap->CaptureSource=SCS_FinalColorLDR;
        Cap->bCaptureEveryFrame=false;
        Cap->bCaptureOnMovement=false;
        Cap->bAlwaysPersistRenderingState=false;
        Cap->ShowFlags.SetTemporalAA(false);
        Cap->ShowFlags.SetMotionBlur(false);
        Cap->FOVAngle=Workshop?(Shot==7?68:54):SkyOnly || Night?83:(Shot==0?68:83);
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
        if(!Warmup && Count>1 && !ProbesOnly && !NightProbes){
            Stream.Reset(IFileManager::Get().CreateFileWriter(*Path));
            if(!Stream) return false;
        }
        UStaticMeshComponent* Dust=nullptr;
        UDirectionalLightComponent* Key=nullptr;
        float Strength=0.f;
        TArray<FColor> ClearAir,NoSunScatter;
        if(Relief && !Warmup && Shot==0){
            TInlineComponentArray<UStaticMeshComponent*> Parts(S);
            for(auto* Part:Parts) if(Part->ComponentHasTag(TEXT("VaultDust"))) Dust=Part;
            if(!TestNotNull(TEXT("Local dust in Long Doors"),Dust)) return false;
            TInlineComponentArray<UDirectionalLightComponent*> Lights(S);
            for(auto* Light:Lights) if(Light->IsUsedAsAtmosphereSunLight()){
                TestNull(TEXT("Only the sun drives the sky"),Key);
                Key=Light;
            }
            if(!TestNotNull(TEXT("Atmospheric sun"),Key)) return false;
            Strength=Key->VolumetricScatteringIntensity;
            TestTrue(TEXT("Sun casts volumetric shadows"),Strength>0.f && Key->bCastVolumetricShadow);
            Dust->SetVisibility(false);
        }
        TArray<FColor> SkyStart;
        double Sum=0,Dark=0,Bright=0;
        double Previous=0,MaxChange=0,MinLight=255,MaxLight=0;
        double StrongEdges=0,Gradient=0,SampleCount=0;
        for(int Frame=Dust?-9:-4;Frame<(Warmup?0:Count);++Frame){
            const float U=Count>1?FMath::Max(Frame,0)/float(Count-1):.5f;
            if(OrbitSky){
                // Preview worlds don't advance game time. Scrub the actual material
                // clock at 24 fps and show a different orbital phase at each cut.
                constexpr float Phases[]={0,11,20,36,49,67,91,113};
                const float Seconds=(Orbit?Phases[Shot]:0.f)+FMath::Max(Frame,0)/24.f;
                OrbitSky->SetScalarParameterValue(TEXT("PreviewSeconds"),Seconds);
                for(auto* Motion:TInlineComponentArray<URotatingMovementComponent*>(S))
                    if(Motion->ComponentHasTag(TEXT("FaceOrbit")) && Motion->UpdatedComponent)
                        Motion->UpdatedComponent->SetWorldRotation(Motion->RotationRate*Seconds);
            }
            FVector Eye=FMath::Lerp(View.A,View.B,U);
            if(Workshop){
                const float Seconds=FMath::Max(Frame,0)/24.f;
                World->TimeSeconds=World->UnpausedTimeSeconds=World->RealTimeSeconds=Seconds;
                for(auto* Unit:Equipment){
                    if(!Shot) Unit->ReadyAt=ARelayBuildable::AssemblyTime;
                    Unit->TurretYaw=180+35*FMath::Sin(Seconds*2.3f);
                    Unit->TurretPitch=15*FMath::Sin(Seconds*2.f);
                    if((Shot==2 || Shot==3 || Shot==7) && Frame>4 && Frame%4==0) ++Unit->FiringSerial;
                    if(Shot==4) Unit->Health=FMath::Max(14,int32(216-255*U));
                    Unit->Present(*S,1.f/24);
                }
            }
            if(MorpheusTour){
                const float Seconds=(Shot*Count+FMath::Max(Frame,0))/24.f;
                World->TimeSeconds=World->UnpausedTimeSeconds=World->RealTimeSeconds=Seconds;
                World->DeltaTimeSeconds=World->DeltaRealTimeSeconds=1.f/24;
                for(auto* Motion:TInlineComponentArray<URotatingMovementComponent*>(S))
                    if((Motion->ComponentHasTag(TEXT("MorpheusFan")) || Motion->ComponentHasTag(TEXT("MorpheusTraffic"))) && Motion->UpdatedComponent)
                        Motion->UpdatedComponent->SetWorldRotation(Motion->RotationRate*Seconds);
            }
            if(Canal){
                // SceneCapture reads the preview world's time for the water
                // panners and steam. Advance only their clock, without ticking AI.
                S->Elapsed=(Shot*Count+FMath::Max(Frame,0))/24.f;
                World->TimeSeconds=World->UnpausedTimeSeconds=World->RealTimeSeconds=S->Elapsed;
                World->DeltaTimeSeconds=World->DeltaRealTimeSeconds=1.f/24;
                S->Flags.SetNum(2);
                S->Flags[1].Carrier=(Shot==8 && U>.2f)?7:-1;
                auto* Effects=S->FindComponentByClass<UCanalEffects>();
                if(!Effects) return false;
                Effects->Present(*S,1.f/24);
                PP.bOverride_SceneColorTint=false;
                PP.bOverride_VignetteIntensity=false;
                PP.bOverride_ColorContrast=false;
                if(Canal::Underwater(Eye)) Canal::Grade(PP);
                for(auto* Motion:TInlineComponentArray<URotatingMovementComponent*>(S))
                    if(Motion->ComponentHasTag(TEXT("FortFan")) && Motion->UpdatedComponent)
                        Motion->UpdatedComponent->SetWorldRotation(Motion->RotationRate*S->Elapsed);
            }
            FRotator Angle=(View.At-Eye).Rotation();
            if(SkyOnly){
                static const double Bearings[]={81.,24.,-127.69,128.53,-32.};
                const double Offset=Shot==0?29.*(1.-U):11.-22.*U;
                const double Pitch=Shot==0?FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(.215)/FMath::Cos(FMath::DegreesToRadians(Offset)))):6.;
                Angle=FRotator(Pitch,Bearings[Shot]-Offset,0);
            }
            if(!Medina && MarketTour && Frame>=0){
                auto* Market=S->FindComponentByClass<UStreetMarket>();
                if(!Market) return false;
                // Script the same hit segments used by ShowPulse. Each scene
                // starts stocked, with no projectile crossing a solid wall.
                auto ShotAt=[&](int When,FVector At){
                    if(Frame!=When) return;
                    const FVector End=At+(At-Eye).GetSafeNormal()*40;
                    FHitResult Block;
                    World->LineTraceSingleByChannel(Block,Eye,End,ECC_Visibility);
                    TestTrue(TEXT("Market target reachable ")+At.ToString(),
                        Market->Strike(Eye,Block.bBlockingHit?FVector(Block.ImpactPoint):End));
                };
                if(Kiln){
                    switch(Shot){
                        case 1:ShotAt(10,{5047.5,2254.5,530});break;
                        case 2:ShotAt(12,{5054.5,3213,524});break;
                        case 3:ShotAt(8,{5045.5,3325,517});ShotAt(24,{5054.5,3213,524});break;
                        case 4:ShotAt(8,{5030.8,2426.6,534.8});ShotAt(21,{5041.5,2508,506});break;
                        case 5:ShotAt(9,{5986.5,4647,623});ShotAt(17,{5986.5,4690,596});break;
                        case 6:ShotAt(13,{248,3688.5,244});break;
                        case 7:ShotAt(12,{5008.5,3078,521});break;
                        case 9:
                            ShotAt(7,{5038.5,2372,524});
                            ShotAt(16,{5045.5,2312.5,517});
                            ShotAt(24,{5047.5,2254.5,530});break;
                    }
                }else switch(Shot){
                    case 1:
                        ShotAt(9,{5986.5,4647,623}); ShotAt(18,{5986.5,4690,623});
                        ShotAt(26,{5986.5,4733,623});break;
                    case 2:
                        ShotAt(9,{5986.5,4690,596}); ShotAt(20,{5986.5,4776,596});break;
                    case 3:
                        ShotAt(9,{5036.5,2432,506});ShotAt(18,{5041.5,2508,506});break;
                    case 4:
                        ShotAt(9,{5047.5,2254.5,530});ShotAt(20,{5045.5,2312.5,517});break;
                    case 6:
                        ShotAt(9,{240,3455.5,242});ShotAt(17,{240,3561.5,246});
                        ShotAt(23,{248,3688.5,244});break;
                    case 8:ShotAt(10,{5008.5,3078,521});break;
                    case 9:
                        ShotAt(9,{1117.5,5298,343}); ShotAt(14,{1074.5,5298,316});
                        ShotAt(20,{1031.5,5298,316});ShotAt(26,{988.5,5298,316});break;
                }
                const float Rate=Kiln?(Shot==1?.31f:Shot==2?.55f:1.f):(Shot==1?.38f:.82f);
                Market->Simulate(Rate/24.f);
            }
            Cap->SetWorldLocationAndRotation(Eye,Angle);
            World->SendAllEndOfFrameUpdates();
            Cap->CaptureScene();
            FlushRenderingCommands();
            // Only the discarded warm-up changes lighting. Compare the same
            // stationary view with no dust, no sun scattering and both on.
            if(Dust && (Frame==-6 || Frame==-3)){
                auto* Buffer=Target->GameThread_GetRenderTargetResource();
                auto& Sample=Frame==-6?ClearAir:NoSunScatter;
                if(!Buffer || !Buffer->ReadPixels(Sample) || Sample.Num()!=W*H) return false;
                Dust->SetVisibility(true);
                Key->SetVolumetricScatteringIntensity(Frame==-6?0.f:Strength);
            }
            if(Frame<0) continue;
            TArray<FColor> Pixels;
            auto* Res=Target->GameThread_GetRenderTargetResource();
            if(!Res || !Res->ReadPixels(Pixels) || Pixels.Num()!=W*H) return false;
            if(Canal && Shot==3 && Count>=36){
                // Stationary camera. Compare the lower third of the water with
                // the stationary entrance and grate above the surface.
                if(Frame==0) SkyStart=Pixels;
                if(Frame==Count-1){
                    auto Change=[&](int Top){
                        double Total=0.;
                        for(int Y=Top;Y<Top+128;++Y) for(int X=W/4;X<3*W/4;++X){
                            const int I=Y*W+X;
                            Total+=FMath::Abs(int(Pixels[I].G)-int(SkyStart[I].G));
                        }
                        return Total/(128.*(W/2));
                    };
                    const double Water=Change(H-154),Wall=Change(H/4);
                    Report+=FString::Printf(TEXT("# fixed camera water delta %.3f, wall %.3f\n"),Water,Wall);
                    TestTrue(TEXT("Canal moves against a stationary shoreline"),Water>Wall+.5);
                }
            }
            if(Orbit && Shot==1 && Count>=36){
                // Fixed view of the approach. Sample the exposed sky beside the tower.
                if(Frame==0) SkyStart=Pixels;
                if(Frame==Count-1){
                    double Difference=0;
                    for(int Y=15;Y<175;++Y) for(int X=W-260;X<W-20;++X){
                        const int I=Y*W+X;
                        Difference+=FMath::Abs(int(Pixels[I].B)-int(SkyStart[I].B));
                    }
                    Difference/=160.*240.;
                    Report+=FString::Printf(TEXT("# fixed camera sky delta %.3f\n"),Difference);
                    TestTrue(TEXT("Sky rotates behind a stationary tower"),Difference>1.);
                }
            }
            if(Textiles && Shot<5){
                // Compare the same two fabric patches in the 720p views.
                // Skip the gap between the rugs, fringe and supporting rail.
                auto Luma=[](FColor C){return (54*C.R+183*C.G+19*C.B)/256.;};
                for(int32 Y=H/2-65;Y<H/2+65;++Y){
                    for(int32 Center:{W/2-112,W/2+112}){
                        for(int32 X=Center-45;X<Center+45;++X){
                            const int32 K=Y*W+X;
                            const double L=Luma(Pixels[K]);
                            const double G=FMath::Max(FMath::Abs(L-Luma(Pixels[K+1])),FMath::Abs(L-Luma(Pixels[K+W])));
                            StrongEdges+=G>15;
                            Gradient+=G;
                            SampleCount++;
                        }
                    }
                }
            }
            if(NightProbes || (Walls && Shot<5)){
                // Average a small patch at the aim point to suppress texel noise.
                double Light=0;
                for(int32 Y=H/2-6;Y<H/2+6;++Y){
                    for(int32 X=W/2-6;X<W/2+6;++X){
                        const auto C=Pixels[Y*W+X];
                        Light+=(54*C.R+183*C.G+19*C.B)/(256.*144.);
                    }
                }
                if(Frame>0) MaxChange=FMath::Max(MaxChange,FMath::Abs(Previous-Light));
                MinLight=FMath::Min(MinLight,Light);
                MaxLight=FMath::Max(MaxLight,Light);
                Previous=Light;
            }
            if(Dust && Frame==0){
                int32 Lifted=0,Deep=0,Peak=0,Sunlit=0,Shade=0;
                double Total=0.;
                for(int32 K=0;K<W*H;++K){
                    const int32 Delta=int32(Pixels[K].G)-int32(ClearAir[K].G);
                    Lifted+=Delta>8;
                    Deep+=Delta>22;
                    Peak=FMath::Max(Peak,Delta);
                    Total+=Delta;
                    const int32 Ray=int32(Pixels[K].G)-int32(NoSunScatter[K].G);
                    Sunlit+=Ray>18;
                    Shade+=Ray<4;
                }
                const FString Stats=FString::Printf(TEXT("pixels_above_8,pixels_above_22,peak,mean,sunlit,shade\n%d,%d,%d,%.3f,%d,%d\n"),Lifted,Deep,Peak,Total/(W*H),Sunlit,Shade);
                FFileHelper::SaveStringToFile(Stats,*(Folder/TEXT("Vault.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
                TestTrue(TEXT("Sunlight has bright shafts and shaded gaps"),Sunlit>W*H/100 && Shade>W*H/10);
                TestTrue(TEXT("Vault dust lights part of the view"),Lifted>W*H/100 && Deep>100 && Lifted<W*H*.85);
            }
            if(Kiln && !Warmup && Shot==0 && Frame==0){
                // Cold pigment cannot be confused with sand or a grey fallback.
                int32 Blue=0,Turquoise=0;
                for(const auto& Pixel:Pixels){
                    Blue+=Pixel.B>Pixel.R+28 && Pixel.B>Pixel.G+12;
                    Turquoise+=Pixel.G>Pixel.R+20 && Pixel.B>Pixel.R+14;
                }
                TestTrue(TEXT("Cobalt glaze in scene color"),Blue>500);
                TestTrue(TEXT("Turquoise glaze in scene color"),Turquoise>250);
                Optics=FString::Printf(TEXT("blue_pixels,turquoise_pixels\n%d,%d\n"),Blue,Turquoise);
            }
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
            Warmup=false;
            continue;
        }
        if(Stream && !Stream->Close()) return false;
        if(Textiles && SampleCount>0){
            if(!CheckTextiles()) return false;
            // The unloaded 64px fallback measured below 9% on every pose.
            // This is a blur regression check, not an artistic quality score.
            TestTrue(FString::Printf(TEXT("Textile view %d retains edge contrast"),Shot),
                     StrongEdges/SampleCount>.15);
            Detail+=FString::Printf(TEXT("%d,%d,%d,%.3f,%.3f\n"),Shot,Loaded(Dye),Loaded(Yarn),Gradient/SampleCount,100.*StrongEdges/SampleCount);
        }
        if((NightProbes || (Walls && Shot<5)) && Count>=24){
            const FString Stats=FString::Printf(TEXT("wall %d, max step %.2f, range %.2f"),Shot,MaxChange,MaxLight-MinLight);
            TestTrue(Stats, MaxChange<12. && MaxLight-MinLight<28.);
            Report+=TEXT("# ")+Stats+TEXT("\n");
        }
        const double N=double(W)*H*Count;
        if(Night) TestTrue(TEXT("Night exposure retains midtones"),Dark/N<.55 && Bright/N<.06);
        Report+=FString::Printf(TEXT("%d,%s,%.2f,%.2f,%.2f\n"),Shot,*S->Layout,Sum/N,100.*Dark/N,100.*Bright/N);
        TestTrue(S->Layout+TEXT(" exposes visible geometry"),Dark/N<.98 && Bright/N<.90);
        S->Destroy();
        ++Shot;
        Warmup=Shot<Shots.Num() && View.I!=Shots[Shot].I;
    }
    if(Textiles && !FFileHelper::SaveStringToFile(Detail,*(Folder/TEXT("Detail.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
    if(Kiln) FFileHelper::SaveStringToFile(Optics,*(Folder/TEXT("Colour.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if(SkyOnly) FFileHelper::SaveStringToFile(Optics,*(Folder/TEXT("Optics.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    return FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Meter.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFacePortals,"ModArena.Maps.FacePortals",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FFacePortals::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>();
    auto* State=World->SpawnActor<AArenaState>();
    if(!Mode || !State) return false;
    Mode->Match=State;
    State->Layout=TEXT("FacingWorlds");
    State->Playlist=TEXT("CTF");
    State->Winner=-1;
    State->Warmup=0;
    State->Rules.Goal=3;
    State->BuildGeometry();
    State->Flags.SetNum(2);
    if(!TestEqual(TEXT("Four gates"),State->Teleporters.Num(),4)) return false;
    int32 Id=0;
    for(const auto& Gate:State->Teleporters){
        const auto Entry=Gate.Entry+FVector(0,0,88);
        const auto Exit=Gate.Exit+FVector(0,0,92);
        Mode->Players.Reset();
        for(double Offset:{-40.,40.}){
            auto* P=World->SpawnActor<AArenaRunner>(Entry+FVector(Offset,0,0),FRotator::ZeroRotator);
            auto* Card=World->SpawnActor<AArenaPlayer>();
            if(!P || !Card) return false;
            Card->SetPlayerId(++Id);
            Card->Team=0;
            P->SetPlayerState(Card);
            P->Health=100;
            P->Grace=0;
            Mode->Players.Add(P);
        }
        auto* First=Mode->Players[0].Get();
        auto* Second=Mode->Players[1].Get();
        auto& Flag=State->Flags[1];
        Flag.Carrier=First->Scorecard()->GetPlayerId();
        Flag.Position=First->GetActorLocation();
        Flag.ReturnAt=0;
        Mode->UpdateHazardsAndTeleporters(1.f/60);
        TestTrue(TEXT("First entrant and flag arrive together"),First->GetActorLocation().Equals(Exit) && Flag.Position.Equals(Exit));
        TestTrue(TEXT("Second ally waits without damage or cooldown"),Second->TeleportCooldown==0 &&
            First->Health==100 && Second->Health==100 && FVector::Dist(Second->GetActorLocation(),Entry)<50);
        First->SetActorLocation(Exit+FVector(0,0,120));
        Mode->UpdateHazardsAndTeleporters(1.f/60);
        TestEqual(TEXT("Jumping ally still overlaps"),Second->TeleportCooldown,0.f);
        First->SetActorLocation(Exit+FVector(0,150,0));
        Mode->UpdateHazardsAndTeleporters(1.f/60);
        TestTrue(TEXT("Waiting player enters as exit clears"),Second->GetActorLocation().Equals(Exit));
        First->SetActorLocation(Entry-FVector(40,0,0));
        Second->SetActorLocation(Entry+FVector(40,0,0));
        First->TeleportCooldown=Second->TeleportCooldown=0;
        Second->Scorecard()->Team=1;
        Flag.Position=First->GetActorLocation();
        Mode->UpdateHazardsAndTeleporters(1.f/60);
        TestTrue(TEXT("Back-to-back enemy telefrag"),!First->Health && Second->GetActorLocation().Equals(Exit));
        TestTrue(TEXT("Flag drops on receiving deck"),Flag.Carrier<0 && Flag.ReturnAt>0 && Flag.Position.Equals(Gate.Exit,1.));
        First->Destroy();
        Second->Destroy();
    }
    return true;
}
#endif
