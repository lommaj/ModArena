#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "ArenaViewFit.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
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

static bool CheckShell(const FStaticMeshLODResources& LOD,const FMatrix& Clip,double Ratio,double Near,FMargins& Stats)
{
    const auto& Points=LOD.VertexBuffers.PositionVertexBuffer;
    const int32 Count=int32(Points.GetNumVertices());
    const FIndexArrayView Faces=LOD.IndexBuffer.GetArrayView();
    TArray<uint8> Outside;
    Outside.SetNumUninitialized(Count);
    int32 Inside=0;
    double MinDepth=DBL_MAX,Right=1;
    FBox2D Bounds(ForceInit);
    // All coordinates below are fractions of viewport height, relative to center.
    constexpr double Clear=.025;
    for(int32 I=0;I<Count;++I){
        const FVector4 P=Clip.TransformFVector4(FVector4(FVector(Points.VertexPosition(I)),1.));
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
    const double Visible=double(Inside)/Count;
    Stats.Nearest=FMath::Min(Stats.Nearest,MinDepth);
    Stats.Visible=FMath::Min(Stats.Visible,Visible);
    Stats.Right=FMath::Min(Stats.Right,Right);
    ++Stats.Cases;
    // The handle can continue below the screen. Keep at least half the LOD0
    // vertices, a readable span, and the outer silhouette clear of the right edge.
    if(MinDepth<=Near || Visible<.5 || Right<0 || Bounds.GetSize().X<.20 || Bounds.GetSize().Y<.13) return false;
    // A triangle is clear only if a single side of the reticle box separates
    // all three vertices. This is conservative even for long diagonal facets.
    for(int32 I=0;I<Faces.Num();I+=3){
        if(!(Outside[Faces[I]] & Outside[Faces[I+1]] & Outside[Faces[I+2]])) return false;
    }
    return true;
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
        if(Shell){ AddError(TEXT("Multiple first-person shells"));return false; }
        Shell=Part;
    }
    if(!Shell || !Shell->GetStaticMesh() || !Shell->GetRelativeTransform().Equals(FTransform::Identity)){
        AddError(TEXT("Missing or displaced mounted collector"));return false;
    }
    auto* Glove=Hero->FindComponentByClass<UPoseableMeshComponent>();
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
        }
    }
    if(!TestEqual(TEXT("Catalog form coverage"),Forms.Num(),int32(ArenaCatalog::EForm::Count))) return false;
    FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
    for(const auto* Mesh:Meshes){
        const auto* Data=Mesh->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty()){ AddError(Mesh->GetName()+TEXT(" missing LOD0"));return false; }
        const auto& LOD=Data->LODResources[0];
        if(!LOD.VertexBuffers.PositionVertexBuffer.GetVertexData() || !LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices() ||
            !LOD.IndexBuffer.GetIndexDataSize() || LOD.IndexBuffer.GetNumIndices()%3){
            AddError(Mesh->GetName()+TEXT(" missing CPU triangle data"));return false;
        }
    }
    int32 Total=0;
    for(const auto Size:{FIntPoint(1440,1080),FIntPoint(1920,1080),FIntPoint(3440,1440),FIntPoint(5120,1440)}){
        const double Ratio=double(Size.X)/Size.Y,Fit=ArenaView::ViewFit(Ratio,MaintainX);
        FMargins Stats;
        int32 CoreFailures=0,ShellFailures=0;
        int32 MinGlove=MAX_int32;
        double GripDepth=DBL_MAX;
        for(float Fov:{80.f,106.f,125.f}){
            const FMatrix Projection=Lens(Camera,Axis,Size,Fov);
            for(const FPose& Pose:Poses){
                // Undo only the original viewport fit, preserving the sampled
                // turn, bob, vertical movement, pulse and feedback offsets.
                const FVector& Pivot=ArenaView::MountPivot;
                const double Scale=Fit/Pose.Body.GetScale3D().X;
                const FVector Offset=Pivot+(Pose.Body.GetLocation()-Pivot)*Scale;
                const FMatrix Clip=FTransform(Pose.Body.GetRotation(),Offset,FVector(Fit)).ToMatrixWithScale()*Projection;
                int32 Inside=0;
                for(uint32 J=0;J<Points.GetNumVertices();++J){
                    const auto V=Clip.TransformFVector4(FVector4(FVector(Points.VertexPosition(J)),1.));
                    GripDepth=FMath::Min(GripDepth,V.W);
                    if(V.ContainsNaN() || V.W<=0 || V.Y>-.12*V.W){
                        AddError(TEXT("Glove crosses aiming area"));return false;
                    }
                    if(V.Y>=-V.W && FMath::Abs(V.X)<=V.W) ++Inside;
                }
                MinGlove=FMath::Min(MinGlove,Inside);
                if(!CoreFits(Clip,Ratio,Near) && ++CoreFailures==1)
                    AddError(FString::Printf(TEXT("Core outside usable area %dx%d %.0f %s"),Size.X,Size.Y,Fov,*Pose.Name));
                for(const auto* Mesh:Meshes){
                    if(!CheckShell(Mesh->GetRenderData()->LODResources[0],Clip,Ratio,Near,Stats) && ++ShellFailures<=3)
                        AddError(FString::Printf(TEXT("Shell framing or reticle %s %dx%d %.0f %s"),*Mesh->GetName(),Size.X,Size.Y,Fov,*Pose.Name));
                }
            }
        }
        Total+=Stats.Cases;
        UE_LOG(LogTemp,Display,TEXT("GRIP_PROJECTION viewport=%dx%d depth=%.2f near=%.2f inFrame=%d/%u"),
            Size.X,Size.Y,GripDepth,Near,MinGlove,Points.GetNumVertices());
        if(GripDepth<=Near || MinGlove<100) AddError(TEXT("Grip clipped or offscreen"));
        UE_LOG(LogTemp,Display,TEXT("GEAR_PROJECTION viewport=%dx%d fit=%.3f depth=%.2f visible=%.3f right=%.3f coreFailures=%d shellFailures=%d cases=%d"),
            Size.X,Size.Y,Fit,Stats.Nearest,Stats.Visible,Stats.Right,CoreFailures,ShellFailures,Stats.Cases);
    }
    UE_LOG(LogTemp,Display,TEXT("GEAR_PROJECTION rows=%d forms=%d poses=%d cases=%d"),Meshes.Num(),Forms.Num(),Poses.Num(),Total);
    return !HasAnyErrors();
}
#endif
