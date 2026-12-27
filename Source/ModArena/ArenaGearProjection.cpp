#include "ArenaActionPath.h"
#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "ArenaGripPose.h"
#include "ArenaMechanismProof.h"
#include "ArenaMechanism.h"
#include "ArenaViewFit.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "Conversion/RelayMode.h"
#include "Conversion/SaltRun.h"
#include "Engine/LocalPlayer.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "SceneView.h"
#include "StaticMeshCompiler.h"
#include "StaticMeshResources.h"

namespace ArenaProjectionProof
{
struct FPose
{
    FString Name;
    FTransform Body;
};

// Drive the actual camera rig in a disposable standalone practice process. Every
// catalog shell is mounted at identity on this same moving transform. Let the
// intentional offscreen equip transition finish before measuring visibility.
static TArray<FPose> Sample(AArenaRunner& Hero,APlayerController& PC,const AArenaState& State,USceneComponent& Mount)
{
    // Sample the underlying 1.4.1 animation once. Apply each catalog's own
    // first-person transform below, rather than baking the Pulse offset twice.
    TGuardValue<ArenaView::FReviewMount> Override(ArenaView::Review,{&Hero,&ArenaCatalog::Base[0],true});
    TArray<FPose> Poses;
    auto* Move=Hero.GetCharacterMovement();
    TGuardValue<FVector> Velocity(Move->Velocity,FVector::ZeroVector);
    TGuardValue<TEnumAsByte<EMovementMode>> Mode(Move->MovementMode,MOVE_Walking);
    TGuardValue<float> Flash(Hero.Flash,0),Confirm(Hero.Confirm,0),Hurt(Hero.Hurt,0),Recovery(Hero.NextPulse,0);
    TGuardValue<bool> Reduced(Hero.bReduced,false);
    TGuardValue<int32> Effects(Hero.EffectsPreset,1);
    const FRotator Facing=PC.GetControlRotation();
    const bool AllRates=FParse::Param(FCommandLine::Get(),TEXT("ProjectionAllRates"));
    for(const int32 Hz:{30,60,144,1000}) for(const bool LowMotion:{false,true}){
        if(!AllRates && Hz!=(LowMotion?144:60)) continue;
        Hero.bReduced=LowMotion;
        const float Dt=1.f/Hz;
        auto Step=[&](const TCHAR* Label,float Duration,FVector VelocityInput,float Turn,bool Airborne=false){
            Move->Velocity=VelocityInput;
            Move->MovementMode=Airborne?MOVE_Falling:MOVE_Walking;
            for(int32 I=0;I<FMath::RoundToInt(Duration/Dt);++I){
                PC.SetControlRotation(PC.GetControlRotation()+FRotator(0,Turn*Dt,0));
                Hero.UpdateViewModel(&State,Dt);
            }
            Poses.Add({FString::Printf(TEXT("%s%d/%s"),LowMotion?TEXT("reduced"):TEXT("full"),Hz,Label),
                       Mount.GetRelativeTransform()});
        };
        const double Speed=State.Rules.Speed*1.3;
        Step(TEXT("rest"),1.1f,FVector::ZeroVector,0);
        Step(TEXT("sprint"),.39f,{Speed,0,0},0);
        Hero.Flash=.085f;
        Hero.NextPulse=.67f;
        Step(TEXT("strafe-pulse"),.27f,{0,Speed,0},500);
        Hero.Flash=0;
        Hero.Hurt=.32f;
        Step(TEXT("rise"),.28f,{Speed,0,670},-500,true);
        Hero.Hurt=0;
        Hero.Confirm=.17f;
        Hero.NextPulse=.18f;
        Step(TEXT("drop"),.37f,{Speed,0,-850},500,true);
        Hero.Confirm=Hero.NextPulse=0;
        Step(TEXT("land"),.08f,{0,-Speed,0},-500);
    }
    PC.SetControlRotation(Facing);
    return Poses;
}

// Use Unreal's first-person transform and the same perspective matrix as
// ULocalPlayer. In camera-local coordinates +X points forward, +Z points up.
static FMatrix Lens(FMinimalViewInfo View,TEnumAsByte<EAspectRatioAxisConstraint> Axis,FIntPoint Size,float Fov)
{
    View.Location=FVector::ZeroVector;
    View.Rotation=FRotator::ZeroRotator;
    View.FOV=Fov;
    FSceneViewProjectionData Data;
    const FIntRect Rect(FIntPoint::ZeroValue,Size);
    Data.SetViewRectangle(Rect);
    FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(View,Axis,Rect,Data);
    auto Basis=[&](FVector V){
        const FVector P=View.TransformWorldToFirstPerson(V,false);
        return FVector(P.Y,P.Z,P.X);
    };
    return FMatrix(Basis(FVector::ForwardVector),Basis(FVector::RightVector),
                   Basis(FVector::UpVector),FVector::ZeroVector)*Data.ProjectionMatrix;
}

// The largest orbit trim in ArenaView::FShape::Orbit is 5.27 cm off-axis.
// Enclose its sweep and the charged crystal, including motion, in a 5.4 cm
// sphere. Test its support against each frustum plane even between spin phases.
static bool CoreFits(const FMatrix& Clip,double Ratio,double Near)
{
    const FVector4 Center=Clip.TransformFVector4(FVector4(0,0,0,1));
    if(!(Center.W>Near)) return false;
    const double X=.5*Ratio*Center.X/Center.W,Y=-.5*Center.Y/Center.W;
    if(!(X>.14 && Y>.20 && Y<.40)) return false;
    for(int32 Axis=0;Axis<2;++Axis) for(int32 Sign:{-1,1}){
        double LengthSq=0;
        for(int32 I=0;I<3;++I) LengthSq+=FMath::Square(Clip.M[I][3]+Sign*Clip.M[I][Axis]);
        if(Clip.M[3][3]+Sign*Clip.M[3][Axis]<=5.4*FMath::Sqrt(LengthSq)) return false;
    }
    return true;
}

struct FMargins
{
    double Nearest=DBL_MAX,Visible=1,Right=1;
    int32 Cases=0;
};

static bool CheckShell(const FStaticMeshLODResources& Receiver,const FStaticMeshLODResources& Action,
                       const FMatrix& Clip,double Ratio,double Near,FMargins& Stats,
                       const FStaticMeshLODResources* Dial=nullptr,double Load=0.,
                       const FStaticMeshLODResources* Feed=nullptr,double Stroke=3.3)
{
    int32 Inside=0,Total=0;
    double MinDepth=DBL_MAX,Right=1;
    FBox2D Bounds(ForceInit);
    bool ClearAim=true;
    // Count each equipped weapon once, including the separate working end.
    for(int32 Piece=0;Piece<(Dial?4:Feed?3:2);++Piece){
        const auto& LOD=Piece==0?Receiver:(Piece==3?*Dial:Piece==2 && Feed?*Feed:Action);
        FMatrix PartClip=Clip;
        if(Dial && Piece>0)
            PartClip=ArenaView::FMechanism::ArcPose(Piece-1,Load).ToMatrixWithScale()*Clip;
        if(Feed && ((Piece==1 && Load>0.) || (Piece==2 && Load<0.)))
            PartClip=FTransform(FVector(-Stroke*FMath::Abs(Load),0.,0.)).ToMatrixWithScale()*Clip;
        const auto& Points=LOD.VertexBuffers.PositionVertexBuffer;
        const int32 Count=int32(Points.GetNumVertices());
        const FIndexArrayView Faces=LOD.IndexBuffer.GetArrayView();
        TArray<uint8> Outside;
        Outside.SetNumUninitialized(Count);
        // All coordinates below are fractions of viewport height, relative to center.
        constexpr double Clear=.025;
        for(int32 I=0;I<Count;++I){
            const FVector4 P=PartClip.TransformFVector4(FVector4(FVector(Points.VertexPosition(I)),1.));
            if(!(P.W>0) || P.ContainsNaN()) return false;
            MinDepth=FMath::Min(MinDepth,P.W);
            const double X=.5*Ratio*P.X/P.W,Y=-.5*P.Y/P.W;
            Outside[I]=(X>Clear?1:0)|(X<-Clear?2:0)|(Y>Clear?4:0)|(Y<-Clear?8:0);
            if(Y<.5) Right=FMath::Min(Right,Ratio*.5-X);
            if(FMath::Abs(X)<=.5*Ratio && FMath::Abs(Y)<=.5){
                ++Inside;
                Bounds+=FVector2D(X,Y);
            }
        }
        // A triangle is clear only if a single side of the reticle box separates
        // all three vertices. This is conservative even for long diagonal facets.
        for(int32 I=0;I<Faces.Num();I+=3){
            if(!(Outside[Faces[I]] & Outside[Faces[I+1]] & Outside[Faces[I+2]])){ ClearAim=false; break; }
        }
        Total+=Count;
    }
    const double Visible=double(Inside)/Total;
    Stats.Nearest=FMath::Min(Stats.Nearest,MinDepth);
    Stats.Visible=FMath::Min(Stats.Visible,Visible);
    Stats.Right=FMath::Min(Stats.Right,Right);
    ++Stats.Cases;
    // The handle can continue below the screen. Keep at least half the LOD0
    // vertices, a readable span, and the outer silhouette clear of the right edge.
    if(MinDepth<=Near || Visible<.5 || Right<0 || Bounds.GetSize().X<.20 || Bounds.GetSize().Y<.13) return false;
    return ClearAim;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGearProjection,"ModArena.Gear.Projection",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaGearProjection::RunTest(const FString&)
{
    using namespace ArenaProjectionProof;
    if(!FParse::Param(FCommandLine::Get(),TEXT("GearProjection"))){
        AddInfo(TEXT("Standalone fixture only. Run Tools/TestGearProjection.ps1"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone)
            World=Context.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const auto* State=World?World->GetGameState<AArenaState>():nullptr;
    if(!Hero || !Hero->Eyes || !PC->GetLocalPlayer() || !State || !State->FreeRun || !State->Ready){
        AddError(TEXT("Expected a local practice pawn in a ready standalone world"));
        return false;
    }
    Hero->UpdateViewModel(State,1.f/60);
    UStaticMeshComponent* Shell=nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Parts(Hero);
    for(auto* Part:Parts) if(Part->GetAttachParent() && Part->GetAttachParent()->GetAttachParent()==Hero->Eyes &&
        Part->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson && Part->IsVisible()){
        if(Part->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
        if(Shell){ AddError(TEXT("Multiple first-person shells"));return false; }
        Shell=Part;
    }
    if(!Shell || !Shell->GetStaticMesh() || !Shell->GetRelativeTransform().Equals(FTransform::Identity)){
        AddError(TEXT("Missing or displaced mounted collector"));return false;
    }
    UPoseableMeshComponent* Glove=nullptr;
    TInlineComponentArray<UPoseableMeshComponent*> Hands(Hero);
    for(auto* Hand:Hands) if(Hand->ComponentHasTag(TEXT("ArenaGrip"))) Glove=Hand;
    if(!Glove || Glove->GetAttachParent()!=Shell->GetAttachParent() || !Glove->IsVisible() ||
       !Glove->GetRelativeTransform().Equals(FTransform::Identity) || !Glove->GetSkeletalMeshRenderData() ||
       Glove->GetSkeletalMeshRenderData()->LODRenderData.IsEmpty()){
        AddError(TEXT("Missing or displaced glove"));return false;
    }
    const auto& Points=Glove->GetSkeletalMeshRenderData()->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
    if(!Points.GetVertexData() || Points.GetNumVertices()<1000){AddError(TEXT("Missing glove geometry"));return false;}
    FMinimalViewInfo Camera;
    Hero->CalcCamera(0,Camera);
    if(!TestTrue(TEXT("Independent first-person projection"),Camera.bUseFirstPersonParameters &&
        Camera.FirstPersonScale>0 && Camera.FirstPersonScale<1 && !Camera.bConstrainAspectRatio)) return false;
    const auto Axis=PC->GetLocalPlayer()->AspectRatioAxisConstraint;
    const auto Effective=Camera.AspectRatioAxisConstraint.Get(Axis.GetValue());
    const bool MaintainX=Effective==AspectRatio_MaintainXFOV || Effective==AspectRatio_MajorAxisFOV;
    const auto Poses=Sample(*Hero,*PC,*State,*Shell->GetAttachParent());
    for(int32 I=0;I<Poses.Num();I+=6){
        if(!TestFalse(*FString::Printf(TEXT("Sway and airtime after %s"),*Poses[I].Name),
            Poses[I].Body.Equals(Poses[I+3].Body,.01))) return false;
    }
    const double Near=Camera.GetFinalPerspectiveNearClipPlane();
    TArray<UStaticMesh*> Meshes;
    TArray<const ArenaCatalog::FRow*> Items;
    TSet<ArenaCatalog::EForm> Forms;
    for(const TCHAR* Pack:{TEXT("arena"),TEXT("circuit"),TEXT("beam"),TEXT("freeze"),
                            TEXT("instafreeze"),TEXT("surge"),TEXT("salt"),TEXT("relay")}){
        for(const auto& Row:ArenaCatalog::Rows(Pack)){
            auto* Mesh=Row.Collector?LoadObject<UStaticMesh>(nullptr,Row.Collector):nullptr;
            if(!Mesh || Mesh->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE){
                AddError(FString::Printf(TEXT("Missing collector or Ion trim %s/%s"),Pack,Row.Action));return false;
            }
            Forms.Add(Row.Form);
            Meshes.Add(Mesh);
            Items.Add(&Row);
        }
    }
    for(const auto& Row:ArenaCatalog::RelaySidearms()){
        auto* Mesh=Row.Collector?LoadObject<UStaticMesh>(nullptr,Row.Collector):nullptr;
        if(!Mesh || Mesh->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE){
            AddError(FString::Printf(TEXT("Missing collector or Ion trim relay_sidearm/%s"),Row.Action));return false;
        }
        Forms.Add(Row.Form);
        Meshes.Add(Mesh);
        Items.Add(&Row);
    }
    if(!TestEqual(TEXT("Catalog form coverage"),Forms.Num(),int32(ArenaCatalog::EForm::Count))) return false;
    TArray<UStaticMesh*> Actions;
    for(const auto* Mesh:Meshes){
        const FString Path=ArenaActionPath(Mesh->GetName());
        auto* Action=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!TestNotNull(*Path,Action)) return false;
        Actions.Add(Action);
    }
    TArray<UStaticMesh*> Assembly=Meshes;
    Assembly.Append(Actions);
    UStaticMesh* LowerTab=nullptr;
    UStaticMesh* RightTab=nullptr;
    if(Meshes.ContainsByPredicate([](const UStaticMesh* M){return M->GetOutermost()->GetName()==ArenaSwiftStock;})){
        RightTab=LoadObject<UStaticMesh>(nullptr,ArenaSwiftRight);
        if(!TestNotNull(ArenaSwiftRight,RightTab)) return false;
        Assembly.Add(RightTab);
    }
    if(Meshes.ContainsByPredicate([](const UStaticMesh* M){return M->GetOutermost()->GetName()==ArenaMenderStock;})){
        LowerTab=LoadObject<UStaticMesh>(nullptr,ArenaMenderLower);
        if(!TestNotNull(ArenaMenderLower,LowerTab)) return false;
        Assembly.Add(LowerTab);
    }
    UStaticMesh* Pointer=nullptr;
    if(Meshes.ContainsByPredicate([](const UStaticMesh* M){return M->GetOutermost()->GetName()==ArenaArcStock;})){
        Pointer=LoadObject<UStaticMesh>(nullptr,ArenaArcNeedle);
        if(!TestNotNull(ArenaArcNeedle,Pointer)) return false;
        Assembly.Add(Pointer);
    }
    const FString ArmPath=ArenaView::CharacterArmPath(Hero);
    auto* Arm=ArmPath.IsEmpty()?nullptr:LoadObject<UStaticMesh>(nullptr,*ArmPath);
    if(!TestNotNull(TEXT("Active outfit forearm ")+ArmPath,Arm)) return false;
    TArray<UStaticMesh*> RosterArms;
    for(const TCHAR* Name:{TEXT("CS_CT"),TEXT("CS_T"),TEXT("UT_Xan"),TEXT("UT_Commando"),
        TEXT("Q3F_Trooper"),TEXT("Q3_Ranger"),TEXT("Q3_Visor"),TEXT("Variant_Cryo")}){
        const FString Path=FString(ArenaView::ArmRoot)+Name;
        auto* Part=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!TestNotNull(Path,Part)) return false;
        RosterArms.Add(Part);
    }
    RosterArms.AddUnique(Arm);
    Assembly.Append(RosterArms);
    FStaticMeshCompilingManager::Get().FinishCompilation(Assembly);
    for(const auto* Mesh:Assembly){
        const auto* Data=Mesh->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty()){ AddError(Mesh->GetName()+TEXT(" missing LOD0"));return false; }
        const auto& LOD=Data->LODResources[0];
        if(!LOD.VertexBuffers.PositionVertexBuffer.GetVertexData() || !LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices() ||
            !LOD.IndexBuffer.GetIndexDataSize() || LOD.IndexBuffer.GetNumIndices()%3){
            AddError(Mesh->GetName()+TEXT(" missing CPU triangle data"));return false;
        }
    }
    for(const auto* Outfit:RosterArms){
        const auto& PointsArm=Outfit->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
        float MinX=MAX_flt;
        for(uint32 J=0;J<PointsArm.GetNumVertices();++J) MinX=FMath::Min(MinX,PointsArm.VertexPosition(J).X);
        if(!FMath::IsNearlyEqual(MinX,-42.f,.05f)){AddError(Outfit->GetName()+TEXT(" incomplete sleeve hem"));return false;}
    }
    // Check the player-facing bars on both displays, excluding the mirrored
    // set concealed behind the housing. Use imported Ion faces, not bounds.
    TArray<FVector> Gauges,GlacierSlit,PulseMeter;
    bool ReceiverBars=false,CuffBars=false;
    for(int32 K=0;K<Items.Num();++K){
        const bool Glacier=Items[K]->Form==ArenaCatalog::EForm::Beam;
        const bool Pulse=Items[K]->Form==ArenaCatalog::EForm::Pulse;
        const bool Vault=Items[K]->Form==ArenaCatalog::EForm::Vault;
        const bool Wisp=Items[K]->Form==ArenaCatalog::EForm::Wisp;
        const int32 Sectors=Vault?5:Wisp?6:0;
        if(!Pulse && !Glacier && !Sectors && Items[K]->Form!=ArenaCatalog::EForm::Sleeve) continue;
        const auto& LOD=Meshes[K]->GetRenderData()->LODResources[0];
        const auto Indices=LOD.IndexBuffer.GetArrayView();
        const int32 Ion=Meshes[K]->GetMaterialIndex(TEXT("Ion"));
        const auto& Vertices=LOD.VertexBuffers.StaticMeshVertexBuffer;
        if(Pulse && (Meshes[K]->GetName()!=TEXT("SM_Pulse158") || !Vertices.GetTexCoordData() ||
           Vertices.GetNumTexCoords()<2 || Vertices.GetNumVertices()!=LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices())){
            AddError(TEXT("Missing Pulse cassette or UV1 data"));return false;
        }
        if(Sectors && ((Vault && Meshes[K]->GetName()!=TEXT("SM_Vault158")) ||
           !Vertices.GetTexCoordData() || Vertices.GetNumTexCoords()<2 ||
           Vertices.GetNumVertices()!=LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices() ||
           Actions[K]->GetMaterialIndex(TEXT("Ion"))!=INDEX_NONE)){
            AddError(FString::Printf(TEXT("Missing fixed charge display or UV1 on %s"),Items[K]->Label));return false;
        }
        bool Occupied[9][7]={};
        int32 Cells=0;
        for(const auto& Section:LOD.Sections){
            if(Section.MaterialIndex!=Ion) continue;
            if(uint64(Section.FirstIndex)+3ull*Section.NumTriangles>uint64(Indices.Num())){
                AddError(TEXT("Invalid gauge section"));return false;
            }
            int32 TriangleCell=INDEX_NONE;
            for(uint32 I=0;I<Section.NumTriangles*3;++I){
                const uint32 J=Indices[Section.FirstIndex+I];
                if(J>=LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices()){AddError(TEXT("Invalid gauge index"));return false;}
                const FVector V(LOD.VertexBuffers.PositionVertexBuffer.VertexPosition(J));
                if(Sectors){
                    // Clockwise from twelve, after FBX mirrors Blender Y into UE.
                    const auto UV=Vertices.GetVertexUV(J,1);
                    if(V.ContainsNaN() || UV.ContainsNaN()){AddError(TEXT("Nonfinite charge sector"));return false;}
                    const double Z=V.Z-(Vault?.55:-.59);
                    const double Position=FMath::Atan2(V.Y,Z)*Sectors/UE_TWO_PI;
                    const int32 Nearest=FMath::RoundToInt32(Position);
                    const int32 Cell=(Nearest+Sectors)%Sectors;
                    if(V.X>=0. || V.Y*V.Y+Z*Z<1. || FMath::Abs(Position-Nearest)>.40 ||
                       FMath::Abs(UV.X-(Cell+.5)/Sectors)>.001 || FMath::Abs(UV.Y-.5)>.001){
                        AddError(FString::Printf(TEXT("Bad %s charge sector %d UV1 %.4f,%.4f"),
                            Items[K]->Label,Cell,UV.X,UV.Y));return false;
                    }
                    if(I%3==0) TriangleCell=Cell;
                    else if(TriangleCell!=Cell){AddError(TEXT("Face bridges two charge sectors"));return false;}
                    if(!Occupied[0][Cell]){Occupied[0][Cell]=true;++Cells;}
                    continue;
                }
                if(Pulse){
                    // Match Pulse158.py's sheared cassette in UE space. Every
                    // corner must tag its own physical row, including bevels.
                    constexpr int32 Heights[]={1,2,3,5,7,4,3,2,1};
                    const auto UV=Vertices.GetVertexUV(J,1);
                    if(V.ContainsNaN() || UV.ContainsNaN()){AddError(TEXT("Nonfinite Pulse meter data"));return false;}
                    const int32 Col=FMath::RoundToInt32((V.X-27.99)/1.32)+4;
                    const int32 Row=FMath::RoundToInt32((V.Z+.30)/.435);
                    if(Col<0 || Col>=9 || Row<0 || Row>=Heights[Col] ||
                       FMath::Abs(V.X-(27.99+1.32*(Col-4)))>.406 || FMath::Abs(V.Z-(.435*Row-.30))>.161 ||
                       FMath::Abs(V.Y+5.208+.107*(V.X-20.))>.038 ||
                       FMath::Abs(UV.X-(Row+.5)/7.)>.001 || FMath::Abs(UV.Y-.5)>.001){
                        AddError(FString::Printf(TEXT("Bad Pulse cell %d,%d UV1 %.4f,%.4f"),Col,Row,UV.X,UV.Y));return false;
                    }
                    const int32 Cell=Col*7+Row;
                    if(I%3==0) TriangleCell=Cell;
                    else if(TriangleCell!=Cell){AddError(TEXT("Pulse face bridges meter cells"));return false;}
                    if(!Occupied[Col][Row]){Occupied[Col][Row]=true;++Cells;}
                    PulseMeter.Add(V);
                    continue;
                }
                if(Glacier){GlacierSlit.Add(V);continue;}
                if(V.Y>=0.) continue;
                Gauges.Add(V);
                ReceiverBars|=V.X>0.;
                CuffBars|=V.X<0.;
            }
        }
        if(Pulse && !TestEqual(TEXT("Pulse cassette cells with UV1 row tags"),Cells,28)) return false;
        if(Sectors && !TestEqual(*FString::Printf(TEXT("%s independently tagged charge sectors"),Items[K]->Label),
                                Cells,Sectors)) return false;
    }
    if(!TestTrue(TEXT("Both Lance displays have visible Ion faces"),ReceiverBars && CuffBars)) return false;
    if(!TestTrue(TEXT("Glacier has a rear charge slit"),!GlacierSlit.IsEmpty())) return false;
    // Exercise equip and unequip through the live local view. No lens change
    // may move the controller ray or expose the gun when clean view is enabled.
    const FVector Eye=Hero->Eyes->GetComponentLocation();
    const FRotator Aim=PC->GetControlRotation();
    const float WorldFOV=Hero->Eyes->FieldOfView;
    int32 Width=0,Height=0;
    PC->GetViewportSize(Width,Height);
    const double Aspect=Width>0 && Height>0?double(Width)/Height:16./9.;
    const double MountedFit=ArenaView::ViewFit(Aspect,MaintainX);
    for(const auto* Entry:Items){
        TGuardValue<ArenaView::FReviewMount> Override(ArenaView::Review,{Hero,Entry,false});
        TGuardValue<bool> Stable(Hero->bStableView,true);
        TGuardValue<bool> Hidden(Hero->bCleanView,false);
        Hero->UpdateViewModel(State,0);
        const auto Frame=ArenaView::Framing(Entry->Form,Aspect,ArenaView::IsInjector(Entry->Collector));
        const auto* Mount=Shell->GetAttachParent();
        const auto Ref=ArenaView::FViewMotion{}.Advance(0,MountedFit,0,0,0,true,true,false,0,0,0,0);
        if(!Mount || !Mount->IsVisible() || !Shell->IsVisible() || !ArenaMechanismProof::Complete(Mount) ||
           !Mount->GetRelativeTransform().Equals(Frame.Apply(Ref.Body,MountedFit),.001) ||
           Hero->Eyes->FirstPersonFieldOfView!=Frame.Lens || Hero->Eyes->FirstPersonScale!=Frame.Depth ||
           Hero->Eyes->FieldOfView!=WorldFOV || !Eye.Equals(Hero->Eyes->GetComponentLocation(),.001) ||
           !PC->GetControlRotation().Equals(Aim,.001)){
            AddError(FString::Printf(TEXT("Mount or world aim changed for %s"),Entry->Label));return false;
        }
        const bool Sleeve=Entry->Form==ArenaCatalog::EForm::Sleeve;
        const UStaticMeshComponent* Forearm=nullptr;
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            if(Child->ComponentHasTag(TEXT("ArenaLanceArm"))){
                const auto* Part=Cast<UStaticMeshComponent>(Child);
                if(Forearm || !Part || !Part->IsVisible() || Part->bHiddenInGame || !Part->bOnlyOwnerSee ||
                   Part->GetStaticMesh()!=Arm || !ArenaView::MatchesCharacter(Part) ||
                   !Part->GetRelativeTransform().Equals(FTransform::Identity) ||
                   Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
                   Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->CanEverAffectNavigation()){
                    AddError(TEXT("Invalid Lance forearm mount"));return false;
                }
                Forearm=Part;
            }
            if(Sleeve && Child->IsA<UPoseableMeshComponent>() && Child->IsVisible() && !Child->bHiddenInGame){
                AddError(TEXT("Extra glove on integrated Lance"));return false;
            }
        }
        if(Sleeve!=(Forearm!=nullptr) || Sleeve!=bool(Glove->bHiddenInGame) || (Sleeve && !Frame.Support.IsZero())){
            AddError(FString::Printf(TEXT("Incorrect forearm selection for %s"),Entry->Label));return false;
        }
        if(!Frame.Support.IsZero()){
            bool Contact=false;
            for(const USceneComponent* Child:Mount->GetAttachChildren()){
                if(Child!=Glove && Child->IsA<UPoseableMeshComponent>() && Child->IsVisible()){
                    // Inspect calibrated glove points on the fitted palms. The
                    // imported left glove mirrors the authored Y coordinate.
                    const bool Centered=Entry->Form==ArenaCatalog::EForm::Chorus || Entry->Form==ArenaCatalog::EForm::Wisp ||
                        Entry->Form==ArenaCatalog::EForm::Mender || Entry->Form==ArenaCatalog::EForm::Surge || Entry->Form==ArenaCatalog::EForm::Anchor ||
                        Entry->Form==ArenaCatalog::EForm::Kite || Entry->Form==ArenaCatalog::EForm::Flamethrower ||
                        Entry->Form==ArenaCatalog::EForm::Incendiary || Entry->Form==ArenaCatalog::EForm::Frost;
                    const bool Plasma=Entry->Form==ArenaCatalog::EForm::Eclipse;
                    const bool Glacier=Entry->Form==ArenaCatalog::EForm::Beam;
                    const bool Fork=Entry->Form==ArenaCatalog::EForm::Pulse || Entry->Form==ArenaCatalog::EForm::Arc || Entry->Form==ArenaCatalog::EForm::Vortex ||
                        Entry->Form==ArenaCatalog::EForm::ImpactHammer || Entry->Form==ArenaCatalog::EForm::Vault ||
                        Entry->Form==ArenaCatalog::EForm::Warden || Entry->Form==ArenaCatalog::EForm::Weaver;
                    const bool Drum=Entry->Form==ArenaCatalog::EForm::Comet;
                    const bool Diamond=Entry->Form==ArenaCatalog::EForm::Prism;
                    const FVector Palm=Centered?FVector(0.,0.,-12.6):
                        Glacier?FVector(-.8,-.8,-13.):
                        Plasma?FVector(.74,1.32,-8.08):
                        Drum?FVector(-2.6773,-1.8451,-14.4203):
                        Diamond?FVector(-2.95,-.35,-13.92):
                        Fork?FVector(-.8,-.5,-12.6):FVector(-1,0,-14.8);
                    const FVector ContactPoint=Child->GetRelativeTransform().TransformPosition(Palm);
                    Contact=ContactPoint.Equals(Frame.Support,(Glacier || Centered || Plasma || Fork || Diamond || Drum)?.05:3.2);
                }
            }
            if(!Contact){AddError(FString::Printf(TEXT("Missing support contact %s"),Entry->Label));return false;}
        }
        const bool Sniper=Entry->Form==ArenaCatalog::EForm::SaltPrism;
        if(Sniper || Entry->Form==ArenaCatalog::EForm::Reach){
            TGuardValue<ArenaAim::FFocus> Focus(Hero->WeaponFocus,ArenaAim::FFocus{});
            const float Zoom=Hero->WeaponFocus.Step(ArenaAim::EMode::Sights,Sniper?2:4,true,true,.2f,WorldFOV,true);
            Hero->Eyes->SetFieldOfView(Zoom);
            Hero->UpdateViewModel(State,0);
            const bool Aligned=Hero->Eyes->FieldOfView==(Sniper?24.f:42.f) &&
                Mount->GetRelativeTransform().Equals(Frame.RaisedScope(Entry->Form,MountedFit),.001) &&
                Eye.Equals(Hero->Eyes->GetComponentLocation(),.001) && PC->GetControlRotation().Equals(Aim,.001);
            Hero->Eyes->SetFieldOfView(WorldFOV);
            if(!Aligned){AddError(FString::Printf(TEXT("Scope or aim changed for %s"),Entry->Label));return false;}
        }
        Hero->bCleanView=true;
        Hero->UpdateViewModel(State,0);
        if(Mount->IsVisible() || Shell->IsVisible() || Glove->IsVisible() || (Forearm && Forearm->IsVisible()) ||
           !ArenaMechanismProof::Complete(Mount)){
            AddError(TEXT("Clean view left an equipped part visible"));return false;
        }
    }
    int32 Total=0;
    for(const auto Size:{FIntPoint(1440,1080),FIntPoint(1920,1080),FIntPoint(3440,1440),FIntPoint(5120,1440)}){
        const double Ratio=double(Size.X)/Size.Y,Fit=ArenaView::ViewFit(Ratio,MaintainX);
        // Both zoom lenses, with the actual shell and glove reference
        // vertices. Check the complete raise against the same 36 cm wall as
        // the rendered Pump House fixture and preserve the old sight ray.
        for(int32 K=0;K<Items.Num();++K){
            const auto Form=Items[K]->Form;
            const bool Sniper=Form==ArenaCatalog::EForm::SaltPrism;
            if(!Sniper && Form!=ArenaCatalog::EForm::Reach) continue;
            const auto Profile=ArenaView::Framing(Form,Ratio,ArenaView::IsInjector(Items[K]->Collector));
            auto ScopeCamera=Camera;
            ScopeCamera.FirstPersonFOV=Profile.Lens;
            ScopeCamera.FirstPersonScale=Profile.Depth;
            const float Zoom=Sniper?24.f:42.f;
            const FMatrix Projection=Lens(ScopeCamera,Axis,Size,Zoom);
            const auto Raised=Profile.RaisedScope(Form,Fit);
            const FVector Sight=Sniper?FVector(6.82,0,7.02):FVector(6.42,0,6.68);
            auto Pixel=[&](FVector Point){
                const auto V=Projection.TransformFVector4(FVector4(Point,1.));
                return FVector2D(V.X*Size.X,V.Y*Size.Y)*(.5/V.W);
            };
            const double ErrorPx=(Pixel(Raised.TransformPosition(Sight))-Pixel({54.+Sight.X*Fit,0,-2.9*Fit})).Size();
            const auto Ref=ArenaView::FViewMotion{}.Advance(0,Fit,0,0,0,true,true,false,0,0,0,0);
            const auto Hip=Profile.Apply(Ref.Body,Fit);
            const auto& Vertices=Meshes[K]->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
            double Closest=DBL_MAX,Farthest=0;
            for(int32 I=0;I<=8;++I){
                FTransform Rig;
                Rig.Blend(Hip,Raised,float(I)/8.f);
                const FMatrix Clip=Rig.ToMatrixWithScale()*Projection;
                auto Depth=[&](FVector Point){
                    const auto V=Clip.TransformFVector4(FVector4(Point,1.));
                    Closest=FMath::Min(Closest,V.W);
                    Farthest=FMath::Max(Farthest,V.W);
                };
                for(uint32 J=0;J<Vertices.GetNumVertices();++J) Depth(FVector(Vertices.VertexPosition(J)));
                for(uint32 J=0;J<Points.GetNumVertices();++J) Depth(FVector(Points.VertexPosition(J)));
                Depth(ArenaView::Muzzle(Form));
            }
            UE_LOG(LogTemp,Display,TEXT("SCOPE_PROJECTION viewport=%dx%d fov=%.0f nearGap=%.3f wallGap=%.3f errorPx=%.4f"),
                Size.X,Size.Y,Zoom,Closest-Near,36.-Farthest,ErrorPx);
            if(!(Closest>Near && Farthest<36. && ErrorPx<.01))
                AddError(FString::Printf(TEXT("Scope clearance or sight projection %s %dx%d"),Items[K]->Label,Size.X,Size.Y));
        }
        FMargins Stats;
        int32 CoreFailures=0,ShellFailures=0;
        int32 MinGlove=MAX_int32;
        uint32 HandVertices=0;
        double LowestBar=0.;
        double LowestSlit=0.;
        double LowestMeter=0.;
        double SleeveExit=DBL_MAX;
        double GripDepth=DBL_MAX;
        FString MinHand,NearestHand;
        for(float Fov:{80.f,106.f,125.f}){
            TArray<FMatrix> Lenses;
            for(const auto* Entry:Items){
                const auto Profile=ArenaView::Framing(Entry->Form,Ratio,ArenaView::IsInjector(Entry->Collector));
                auto LensView=Camera;
                LensView.FirstPersonFOV=Profile.Lens;
                LensView.FirstPersonScale=Profile.Depth;
                Lenses.Add(Lens(LensView,Axis,Size,Fov));
                if(Entry->Form==ArenaCatalog::EForm::Sleeve){
                    // The garment starts behind the cuff. Validate the moving
                    // garment itself, including the low initial reveal, turn
                    // and firing kick, separately from the seated grip below.
                    for(const auto* Outfit: RosterArms){
                        const auto& Cloth=Outfit->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
                        const auto Samples=ArenaView::SleeveEntrySamples(Fit,Ratio);
                        double VisibleDepth=DBL_MAX;
                        for(int32 I=0;I<Samples.Num();++I){
                            const float Time=I/60.f;
                            const auto ToScreen=Samples[I].ToMatrixWithScale()*Lenses.Last();
                            for(uint32 J=0;J<Cloth.GetNumVertices();++J){
                                const FVector V(Cloth.VertexPosition(J));
                                const auto P=ToScreen.TransformFVector4(FVector4(V,1.));
                                if(P.ContainsNaN() || P.Y>-.12*P.W || (V.X< -41.9 && P.Y>=-P.W)){
                                    AddError(FString::Printf(TEXT("Sleeve entry in aim or cut end exposed %dx%d t=%.3f arm=%s"),Size.X,Size.Y,Time,*Outfit->GetName()));
                                    return false;
                                }
                                if(P.Y>=-P.W && FMath::Abs(P.X)<=P.W) VisibleDepth=FMath::Min(VisibleDepth,P.W);
                            }
                        }
                        UE_LOG(LogTemp,Display,TEXT("LANCE_ENTRY viewport=%dx%d fov=%.0f samples=31 visibleDepth=%.2f near=%.2f"),
                            Size.X,Size.Y,Fov,VisibleDepth,Near);
                        TestTrue(TEXT("Sleeve entry clear of near plane"),VisibleDepth>Near && VisibleDepth<DBL_MAX);
                    }
                }
                // At 16:9 record the original and proposed composition in
                // percentages of the active image. Bounds include the handle
                // below frame. A sight is separate from the effect socket.
                using ArenaCatalog::EForm;
                const auto Form=Entry->Form;
                if(Size.X==1920 && Fov==106.f && (Form==EForm::Wave || Form==EForm::Vortex || Form==EForm::Vault || Form==EForm::Chorus || Form==EForm::Wisp || Form==EForm::Sleeve)){
                    const auto Ref=ArenaView::FViewMotion{}.Advance(0,Fit,0,0,0,true,true,false,0,0,0,0);
                    const auto& Vertices=Meshes[Lenses.Num()-1]->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
                    for(bool Old:{true,false}){
                        const FMatrix Clip=Old?Ref.Body.ToMatrixWithScale()*Lens(Camera,Axis,Size,Fov):
                            Profile.Apply(Ref.Body,Fit).ToMatrixWithScale()*Lenses.Last();
                        auto Screen=[&](const FVector& V){
                            const auto P=Clip.TransformFVector4(FVector4(V,1.));
                            return FVector2D(50.+50.*P.X/P.W,50.-50.*P.Y/P.W);
                        };
                        const auto Tip=Screen(ArenaView::Muzzle(Form));
                        if(!Old && Form==EForm::Sleeve){
                            const auto Cuff=Screen(ArenaGripPose::LanceCuff);
                            if(!Tip.Equals(FVector2D(55.,63.),2.) || !Cuff.Equals(FVector2D(81.,90.),3.))
                                AddError(FString::Printf(TEXT("Lance idle framing tip=%s cuff=%s"),*Tip.ToString(),*Cuff.ToString()));
                        }
                        const auto Anchor=Form==EForm::Wave?Screen({41.73,0,5.7}):Tip;
                        FBox2D Bounds(ForceInit);
                        for(uint32 I=0;I<Vertices.GetNumVertices();++I) Bounds+=Screen(FVector(Vertices.VertexPosition(I)));
                        UE_LOG(LogTemp,Display,TEXT("VIEW_FRAMING item=%s old=%d anchor=%.2f,%.2f muzzle=%.2f,%.2f bounds=%.2f,%.2f,%.2f,%.2f"),
                            Entry->Label,int32(Old),Anchor.X,Anchor.Y,Tip.X,Tip.Y,Bounds.Min.X,Bounds.Min.Y,Bounds.Max.X,Bounds.Max.Y);
                    }
                }
            }
            for(const FPose& Pose:Poses){
                // Undo only the original viewport fit, preserving the sampled
                // turn, bob, vertical movement, pulse and feedback offsets.
                const FVector& Pivot=ArenaView::MountPivot;
                const double Scale=Fit/Pose.Body.GetScale3D().X;
                const FVector Offset=Pivot+(Pose.Body.GetLocation()-Pivot)*Scale;
                const FTransform Animated(Pose.Body.GetRotation(),Offset,FVector(Fit));
                for(int32 K=0;K<Items.Num();++K){
                    const auto* Mesh=Meshes[K];
                    const auto Profile=ArenaView::Framing(Items[K]->Form,Ratio,ArenaView::IsInjector(Items[K]->Collector));
                    const auto Rig=Profile.Apply(Animated,Fit);
                    const FMatrix Clip=Rig.ToMatrixWithScale()*Lenses[K];
                    const bool Sleeve=Items[K]->Form==ArenaCatalog::EForm::Sleeve;
                    const bool Pulse=Items[K]->Form==ArenaCatalog::EForm::Pulse;
                    if(Pulse || Sleeve || Items[K]->Form==ArenaCatalog::EForm::Beam){
                        double& Lowest=Pulse?LowestMeter:Sleeve?LowestBar:LowestSlit;
                        for(const auto& V:(Pulse?PulseMeter:Sleeve?Gauges:GlacierSlit)){
                            const auto P=Clip.TransformFVector4(FVector4(V,1.));
                            if(P.ContainsNaN() || P.W<=0. || FMath::Abs(P.X)>=P.W || (Pulse && FMath::Abs(P.Y)>=P.W)){
                                AddError(FString::Printf(TEXT("Gauge outside viewport %s %dx%d %.0f %s"),
                                    Items[K]->Label,Size.X,Size.Y,Fov,*Pose.Name));return false;
                            }
                            Lowest=FMath::Max(Lowest,360.*(1.-P.Y/P.W));
                        }
                    }
                    for(int32 Index=0;Index<(Sleeve?RosterArms.Num():1);++Index){
                        int32 Inside=0;
                        const auto& GripPoints=Sleeve?
                            RosterArms[Index]->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer:Points;
                        for(uint32 J=0;J<GripPoints.GetNumVertices();++J){
                            const FVector Point(GripPoints.VertexPosition(J));
                            const auto V=Clip.TransformFVector4(FVector4(Point,1.));
                            if(V.W<GripDepth){GripDepth=V.W;NearestHand=Sleeve?RosterArms[Index]->GetName():FString(Items[K]->Label);}
                            if(V.ContainsNaN() || V.W<=0 || V.Y>-.12*V.W){
                                AddError(TEXT("Glove crosses aiming area"));return false;
                            }
                            // The final ring is at X=-42 cm. Even during a fall
                            // its nearest edge must continue below the viewport.
                            if(Sleeve && Point.X< -41.9) SleeveExit=FMath::Min(SleeveExit,360.*(1.-V.Y/V.W));
                            if(V.Y>=-V.W && FMath::Abs(V.X)<=V.W) ++Inside;
                        }
                        // Report the vertical correction needed at a failing pose.
                        // The first-person lens is linear in camera-space Z.
                        if(Inside<100){
                            const double Unit=Lenses[K].TransformFVector4(FVector4(0.,0.,Fit,0.)).Y;
                            TArray<double> Lifts;
                            for(uint32 J=0;J<GripPoints.GetNumVertices();++J){
                                const auto V=Clip.TransformFVector4(FVector4(FVector(GripPoints.VertexPosition(J)),1.));
                                if(FMath::Abs(V.X)<=V.W) Lifts.Add((-V.W-V.Y)/Unit);
                            }
                            Lifts.Sort();
                            UE_LOG(LogTemp,Display,TEXT("GRIP_CROP item=%s viewport=%dx%d fov=%.0f pose=%s inFrame=%d liftCm=%.4f"),
                                Items[K]->Label,Size.X,Size.Y,Fov,*Pose.Name,Inside,Lifts.Num()>=100?Lifts[99]:-1.);
                        }
                        if(Inside<MinGlove){MinGlove=Inside;MinHand=Sleeve?RosterArms[Index]->GetName():FString(Items[K]->Label);HandVertices=GripPoints.GetNumVertices();}
                    }
                    if(!CoreFits(Clip,Ratio,Near) && ++CoreFailures<=3)
                        AddError(FString::Printf(TEXT("Core outside usable area %s %dx%d %.0f %s"),Items[K]->Label,Size.X,Size.Y,Fov,*Pose.Name));
                    const auto* Meter=Pointer && Items[K]->Form==ArenaCatalog::EForm::Arc?
                        &Pointer->GetRenderData()->LODResources[0]:nullptr;
                    const auto& Receiver=Mesh->GetRenderData()->LODResources[0];
                    const auto& Action=Actions[K]->GetRenderData()->LODResources[0];
                    const bool Swift=RightTab && Mesh->GetOutermost()->GetName()==ArenaSwiftStock;
                    const auto* Feed=Swift?&RightTab->GetRenderData()->LODResources[0]:
                        LowerTab && Mesh->GetOutermost()->GetName()==ArenaMenderStock?
                        &LowerTab->GetRenderData()->LODResources[0]:nullptr;
                    if(Meter || Feed){
                        // Negative load selects the second cassette or port.
                        // Count each catalog entry once, including both feeds.
                        for(double Load:{-1.,-.5,.5,1.}){
                            if(!Feed && Load<0.) continue;
                            FMargins Moving;
                            if(!CheckShell(Receiver,Action,Clip,Ratio,Near,Moving,Meter,Load,Feed,Swift?2.:3.3) && ++ShellFailures<=6)
                                AddError(FString::Printf(TEXT("%s moving parts %.2f %dx%d %.0f %s"),*Mesh->GetName(),Load,Size.X,Size.Y,Fov,*Pose.Name));
                            Stats.Nearest=FMath::Min(Stats.Nearest,Moving.Nearest);
                            Stats.Visible=FMath::Min(Stats.Visible,Moving.Visible);
                            Stats.Right=FMath::Min(Stats.Right,Moving.Right);
                        }
                    }
                    if(!CheckShell(Receiver,Action,Clip,Ratio,Near,Stats,Meter,0.,Feed) && ++ShellFailures<=6)
                        AddError(FString::Printf(TEXT("Shell framing or reticle %s %dx%d %.0f %s"),*Mesh->GetName(),Size.X,Size.Y,Fov,*Pose.Name));
                }
            }
        }
        Total+=Stats.Cases;
        UE_LOG(LogTemp,Display,TEXT("LANCE_GAUGE viewport=%dx%d lowest720=%.2f sleeveExit720=%.2f"),
            Size.X,Size.Y,LowestBar,SleeveExit);
        TestTrue(TEXT("Lance charge displays clear ammo HUD"),LowestBar>0. && LowestBar<624.);
        UE_LOG(LogTemp,Display,TEXT("GLACIER_GAUGE viewport=%dx%d lowest720=%.2f"),Size.X,Size.Y,LowestSlit);
        TestTrue(TEXT("Glacier slit clears ammo HUD"),LowestSlit>0. && LowestSlit<624.);
        UE_LOG(LogTemp,Display,TEXT("PULSE_GAUGE viewport=%dx%d lowest720=%.2f"),Size.X,Size.Y,LowestMeter);
        TestTrue(TEXT("Pulse meter clears ammo HUD"),LowestMeter>0. && LowestMeter<624.);
        TestTrue(TEXT("Lance forearm continues beyond bottom edge"),SleeveExit>720. && SleeveExit<DBL_MAX);
        UE_LOG(LogTemp,Display,TEXT("GRIP_PROJECTION viewport=%dx%d depth=%.2f near=%.2f inFrame=%d/%u"),
            Size.X,Size.Y,GripDepth,Near,MinGlove,HandVertices);
        if(GripDepth<=Near || MinGlove<100) AddError(FString::Printf(TEXT("Grip clipped or offscreen depth %s visibility %s"),*NearestHand,*MinHand));
        UE_LOG(LogTemp,Display,TEXT("GEAR_PROJECTION viewport=%dx%d fit=%.3f depth=%.2f visible=%.3f right=%.3f coreFailures=%d shellFailures=%d cases=%d"),
            Size.X,Size.Y,Fit,Stats.Nearest,Stats.Visible,Stats.Right,CoreFailures,ShellFailures,Stats.Cases);
    }
    UE_LOG(LogTemp,Display,TEXT("GEAR_PROJECTION rows=%d forms=%d poses=%d cases=%d"),Meshes.Num(),Forms.Num(),Poses.Num(),Total);
    return !HasAnyErrors();
}

namespace ArenaProjectionProof
{
// Find the authored terminal disc in reference space. Import may duplicate
// vertices at seams, so use the cuff axis and depth rather than FBX indices.
static bool HemGap(UPoseableMeshComponent& Glove,const FMatrix& Clip,FIntPoint Size,double& Gap)
{
    FArenaGripBoneCache Bones;
    Bones.InitializeFromMesh(&Glove);
    const auto* Data=Glove.GetSkeletalMeshRenderData();
    if(!Bones.bValid[0] || !Bones.bValid[1] || !Data || Data->LODRenderData.IsEmpty() ||
       Data->CurrentFirstLODIdx!=0) return false;
    const FVector Origin=Bones.RefCS[0].GetLocation();
    const FVector Out=(Origin-Bones.RefCS[1].GetLocation()).GetSafeNormal();
    const auto& LOD=Data->LODRenderData[0];
    const auto& Ref=LOD.StaticVertexBuffers.PositionVertexBuffer;
    const auto* Weights=Glove.GetSkinWeightBuffer(0);
    if(!Ref.GetVertexData() || !Weights || !Weights->GetNeedsCPUAccess() ||
       Weights->GetNumVertices()!=Ref.GetNumVertices()) return false;

    // Read the matrices that would render now. Refreshing the changed wrist
    // here would mask a stale pose on the fast return from a slide or tab.
    TArray<FMatrix44f> Matrices;
    Glove.CacheRefToLocalMatrices(Matrices);
    if(Matrices.IsEmpty()) return false;
    TArray<FVector3f> Skin;
    USkinnedMeshComponent::ComputeSkinnedPositions(&Glove,Skin,Matrices,LOD,*Weights);
    if(uint32(Skin.Num())!=Ref.GetNumVertices()) return false;
    TArray<FVector2D,TInlineAllocator<64>> Cap;
    for(int32 I=0;I<Skin.Num();++I){
        const double Axial=FVector::DotProduct(FVector(Ref.VertexPosition(I))-Origin,Out);
        if(FMath::Abs(Axial-2.6)>.025) continue;
        const FVector4 P=Clip.TransformFVector4(FVector4(FVector(Skin[I]),1.));
        if(P.ContainsNaN() || P.W<=0.) return false;
        Cap.Emplace(.5*Size.X*P.X/P.W,.5*Size.Y*P.Y/P.W);
    }
    if(Cap.Num()<24) return false;
    // All points must separate from the screen on ONE common axis. Testing
    // each point against its nearest edge misses a disc crossing a corner.
    Gap=-DBL_MAX;
    for(int32 I=0;I<32;++I){
        const double A=UE_DOUBLE_PI*I/16.;
        const FVector2D Axis(FMath::Cos(A),FMath::Sin(A));
        double Edge=DBL_MAX;
        for(const FVector2D& V:Cap) Edge=FMath::Min(Edge,FVector2D::DotProduct(Axis,V));
        Gap=FMath::Max(Gap,Edge-.5*(Size.X*FMath::Abs(Axis.X)+Size.Y*FMath::Abs(Axis.Y)));
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaHemClearance,"ModArena.Gear.HemClearance",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaHemClearance::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Hem world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Field=World->SpawnActor<ARelayRunner>();
    auto* Salt=World->SpawnActor<ASaltRunner>(FVector(500,0,0),FRotator::ZeroRotator);
    if(!TestTrue(TEXT("Owner rigs"),State && State->Alloy && PC && Field && Salt)) return false;
    World->SetGameState(State);
    State->bFromLobby=State->Ready=true;
    State->Warmup=0.f;
    State->bLobbyOpen=false;
    State->Winner=-1;
    State->Playlist=TEXT("CTF");
    PC->SetAsLocalPlayerController();
    TGuardValue<ArenaView::FReviewMount> Review(ArenaView::Review,ArenaView::FReviewMount{});
    auto Possess=[&](AArenaRunner* Owner){
        PC->Possess(Owner);
        PC->SetViewTarget(Owner);
        Owner->bStableView=Owner->bReduced=false;
        Owner->EffectsPreset=1;
        ArenaView::Review.Subject=Owner;
    };

    // Advance the prior bone tick, then pose the actual owner against its
    // action clock. Only the viewport dimensions are supplied by the test.
    auto Step=[&](AArenaRunner& Owner,float Dt){
        TInlineComponentArray<UPoseableMeshComponent*> Hands(&Owner);
        for(auto* Hand:Hands) if(Hand->ComponentHasTag(TEXT("ArenaGrip")) ||
            Hand->ComponentHasTag(TEXT("ArenaSupportGrip"))) Hand->RefreshBoneTransforms();
        Owner.UpdateViewModel(State,Dt);
    };
    auto Exercise=[&](AArenaRunner& Owner,const ArenaCatalog::FRow& Entry,bool Swing,bool Support,
                      TFunctionRef<bool(float)> SetPhase){
        int32 Samples=0;
        double Minimum=DBL_MAX;
        FString Worst;
        // Include the lower-left corner transition and the full 21:9 tuck.
        for(int32 Width:{720,960,1080,1260,1920}){
            const FIntPoint Size(Width,540);
            ArenaView::Review.Viewport=Size;
            if(!SetPhase(0)) return false;
            Step(Owner,.25f);
            Step(Owner,.016f);
            UStaticMeshComponent* Shell=nullptr;
            TInlineComponentArray<UStaticMeshComponent*> Parts(&Owner);
            for(auto* Part:Parts) if(Part->ComponentHasTag(TEXT("ArenaCollector")) &&
                Part->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson &&
                Part->IsVisible() && !Part->bHiddenInGame) Shell=Part;
            if(!Shell || !Shell->GetStaticMesh() || Shell->GetStaticMesh()->GetOutermost()->GetName()!=Entry.Collector ||
               !Shell->GetAttachParent() || Shell->GetAttachParent()->GetAttachParent()!=Owner.Eyes) return false;
            const auto* Mount=Shell->GetAttachParent();
            const FTransform Rest=Mount->GetRelativeTransform();
            FMinimalViewInfo Eye;
            Owner.Eyes->GetCameraView(0.f,Eye);
            if(!Eye.bUseFirstPersonParameters || Eye.FirstPersonScale<=0.f) return false;
            const auto Axis=Eye.AspectRatioAxisConstraint.Get(GetDefault<ULocalPlayer>()->AspectRatioAxisConstraint.GetValue());
            const FMatrix Camera=ArenaProjectionProof::Lens(Eye,Axis,Size,106.f);
            bool Moved=false;
            auto Sample=[&](float Phase){
                if(!SetPhase(Phase)) return false;
                Step(Owner,1.f/60.f);
                Moved|=!Rest.Equals(Mount->GetRelativeTransform(),.1);
                int32 Right=0,Left=0;
                TInlineComponentArray<UPoseableMeshComponent*> Hands(&Owner);
                for(auto* Hand:Hands){
                    const bool Side=Hand->ComponentHasTag(TEXT("ArenaSupportGrip"));
                    if((!Side && !Hand->ComponentHasTag(TEXT("ArenaGrip"))) ||
                        !Hand->IsVisible() || Hand->bHiddenInGame) continue;
                    if(!Hand->IsRegistered() || Hand->GetAttachParent()!=Mount) return false;
                    Side?++Left:++Right;
                    double Gap=0.;
                    const FMatrix Clip=(Hand->GetRelativeTransform()*Mount->GetRelativeTransform()).ToMatrixWithScale()*Camera;
                    if(!ArenaProjectionProof::HemGap(*Hand,Clip,Size,Gap)){
                        AddError(FString::Printf(TEXT("Cannot project %s %s at %dx540 phase=%.4f"),
                            Entry.Label,Side?TEXT("left"):TEXT("right"),Width,Phase));
                        return false;
                    }
                    if(Gap<Minimum){
                        Minimum=Gap;
                        Worst=FString::Printf(TEXT("%dx540 %s phase=%.4f"),Width,Side?TEXT("left"):TEXT("right"),Phase);
                    }
                }
                ++Samples;
                return Right==1 && Left==int32(Support);
            };
            if(Swing){
                for(float Phase:{.01f,.15f,.32f,.36f,.40f,.55f,.74f,.94f})
                    if(!Sample(Phase)) return false;
            }else{
                for(float Phase:{.08f,.16f,.25f,.40f,.57f,.615f,.64f,.67f,.69f,.71f,.725f,.755f,
                    .795f,.81f,.85f,.875f,.89333f,.9045f,.916f,.93f,.945f})
                    if(!Sample(Phase)) return false;
            }
            if(!Moved) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("HEM_CLEAR item=%s samples=%d minPx=%.2f worst=%s"),Entry.Label,Samples,Minimum,*Worst);
        if(Minimum<2.) AddError(FString::Printf(TEXT("Exposed sleeve %s %s gap=%.2fpx"),Entry.Label,*Worst,Minimum));
        return true;
    };

    Possess(Field);
    State->GameModeClass=ARelayMode::StaticClass();
    for(bool Backup:{false,true}) for(uint8 Role=0;Role<Relay::Count;++Role){
        if(Backup && Role!=Relay::Mender && Role!=Relay::Engineer && Role!=Relay::Spy && Role!=Relay::Pyro) continue;
        Field->RelayRole=Role;
        Field->RelayWeaponSlot=Backup?1:0;
        Field->ResetKit();
        Field->LocalContactAt=-1.;
        const bool Swing=Field->HasContactTool();
        const auto& Entry=ArenaCatalog::View(State,0,ArenaCatalog::Kit(Field));
        const bool Support=!ArenaView::Framing(Entry.Form,16./9.,ArenaView::IsInjector(Entry.Collector)).Support.IsZero();
        const float Now=float(State->GetServerWorldTimeSeconds());
        if(!Swing){
            if(Backup) --Field->Backup;
            else --Field->Magazine;
            Field->ServerReloadKit();
            if(!TestTrue(TEXT("Accepted Relay reload"),Field->ReloadEnd>Now)) return false;
        }
        const float Duration=Field->ReloadEnd-Now;
        if(!Exercise(*Field,Entry,Swing,Support,[&](float Phase){
            if(Swing){
                const double Seconds=Role==Relay::Spy?.22:Role==Relay::Engineer?.30:.38;
                Field->LocalContactAt=World->GetTimeSeconds()-Phase*Seconds;
                return Phase!=.36f || Field->ContactWeight(true)>.99f;
            }
            Field->ReloadEnd=Now+(1.f-Phase)*Duration;
            return FMath::Abs(Field->LoadProgress()-Phase)<.001f;
        })){
            AddError(FString::Printf(TEXT("Missing Relay hem pose %s"),Entry.Label));return false;
        }
    }

    Possess(Salt);
    State->GameModeClass=ASaltRunMode::StaticClass();
    State->Playlist=TEXT("SALTRUN");
    for(int32 Kit:{SaltShop::Skip,SaltShop::Reach,SaltShop::Fold,SaltShop::Chime,SaltShop::Veil,
                   SaltShop::M4A1S,SaltShop::Deagle}){
        Salt->Kit=Kit;
        Salt->Ammo.Equip(Kit);
        const double Now=State->GetServerWorldTimeSeconds();
        if(!TestTrue(TEXT("Accepted magazine or shell"),Salt->Ammo.Spend(Now) && Salt->Ammo.StartReload(Now))) return false;
        const double Duration=Salt->Ammo.ReloadEnd-Salt->Ammo.ReloadStart;
        const auto& Entry=ArenaCatalog::Rows(TEXT("salt"))[Kit];
        if(!Exercise(*Salt,Entry,false,true,[&](float Phase){
            Salt->Ammo.ReloadStart=Now-Phase*Duration;
            Salt->Ammo.ReloadEnd=Salt->Ammo.ReloadStart+Duration;
            return FMath::Abs(Salt->Ammo.Progress(Now)-Phase)<.001f;
        })){
            AddError(FString::Printf(TEXT("Missing Salt hem pose %s"),Entry.Label));return false;
        }
    }
    return !HasAnyErrors();
}
#endif
