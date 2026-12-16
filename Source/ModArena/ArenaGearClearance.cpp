#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshResources.h"
#include "UnrealClient.h"
#include "UObject/Package.h"

namespace ArenaClearance
{
// Each eye is 36 cm from a real blocking surface (34 cm capsule radius).
// At the corner the right-hand side is also 36 cm from a second wall.
struct FSite { const TCHAR* Name; FVector At; double Yaw; };
static const FSite Sites[]={
    {TEXT("shutter"),{2172.5,0,90},0}, {TEXT("corner"),{2214,1664,90},0},
    {TEXT("sun"),{0,768,90},90}, {TEXT("shade"),{360,1324.5,90},90}
};

// In-memory LDR comparisons, in display code values. All three shots share
// camera, exposure, spin, pose and disabled HUD. Hold the real rig at the two
// endpoints of its normal recharge curve, then ask clean view to hide it.
struct FReadback
{
    TArray<FColor> Shot[3];
    int32 W=0,H=0,Pending=INDEX_NONE;
    FVector2D Center;
    double Gap=DBL_MAX,Near=DBL_MAX;
    int32 Coverage=0,Core=0,Charge=0,Reticle=0,Spread=0;
    bool BadSize=false;

    void Receive(int32 Width,int32 Height,const TArray<FColor>& Pixels)
    {
        if(Pending==INDEX_NONE) return;
        if((W && (W!=Width || H!=Height)) || Width<1 || Height<1 || Pixels.Num()!=Width*Height) BadSize=true;
        else { W=Width;H=Height;Shot[Pending]=Pixels; }
        Pending=INDEX_NONE;
    }
    bool Compare()
    {
        if(BadSize || H!=540 || (W!=960 && W!=1280) || Center.X<W*.5+.14*H ||
           Center.Y<H*.70 || Center.Y>H*.91) return false;
        auto Diff=[](FColor A,FColor B){
            return FMath::Max3(FMath::Abs(A.R-B.R),FMath::Abs(A.G-B.G),FMath::Abs(A.B-B.B));
        };
        int32 Histogram[256]={};
        for(int32 Y=H/2-14;Y<H;++Y) for(int32 X=W/2-14;X<W;++X){
            const int32 I=Y*W+X;
            const auto A=Shot[0][I],B=Shot[1][I],Background=Shot[2][I];
            if(FMath::Abs(X-W/2)<=14 && FMath::Abs(Y-H/2)<=14 && Diff(A,Background)>44) ++Reticle;
            if(FMath::Abs(X-Center.X)>.35*H || FMath::Abs(Y-Center.Y)>.26*H || Diff(A,Background)<30) continue;
            ++Coverage;
            ++Histogram[(54*A.R+183*A.G+19*A.B)>>8];
            if(FMath::Square(X-Center.X)+FMath::Square(Y-Center.Y)<FMath::Square(.065*H)){
                ++Core;
                if(Diff(A,B)>=16) ++Charge;
            }
        }
        auto Percentile=[&](int32 Percent){
            int32 N=0;
            for(int32 I=0;I<256;++I) if((N+=Histogram[I])*100>=Percent*Coverage) return I;
            return 255;
        };
        Spread=Percentile(90)-Percentile(10);
        return Coverage>=3000 && Core>=480 && Charge>=100 && Spread>=35 && Reticle<=25;
    }
};

class FRun final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Subject;
    FReadback Pixels;
    FDelegateHandle Capture;
    int32 Case=0,Phase=0,Wait=0,PickFrames=0,Failures=0;
    TArray<uint8> Slots;
    FKey Held;
    bool Outside=false;
    // No mask = the original exhaustive Pulse run. Explicit batches pair
    // both FOV endpoints with both sites and both visual presets per item.
    int32 Pose() const {
        constexpr int32 Selected[]={0,8,17,21};
        return Slots.IsEmpty()?Case:Selected[Case%4];
    }
    uint8 Slot() const {return Slots.IsEmpty()?0:Slots[Case/4];}
    const FSite& Site() const {return Sites[(Outside?2:0)+(Pose()/6)%2];}
    int32 Fov() const {constexpr int32 Fovs[]={80,106,125};return Fovs[Pose()%3];}
    bool Reduced() const {return (Pose()/3)%2!=0;}
    bool Competitive() const {return Pose()>=12;}
    bool Fail(const TCHAR* Message){
        Test.AddError(FString::Printf(TEXT("Gear clearance %s slot %d case %d shot %d: %s"),Site().Name,Slot()+1,Case,Phase,Message));
        return true;
    }

    // Only move the player. The practice pickup pool grants ownership, and
    // the controller sends the same selection through the normal input path.
    void Select(AArenaRunner& P,APlayerController& PC,AArenaState& S,UArenaGear& Gear)
    {
        auto Key=[&PC](FKey K,bool Down){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid()){Key(Held,false);Held=FKey();}
        if(Gear.DisplaySlot()==Slot() && Gear.ConfirmedSlot()==Slot()){
            P.SetActorTickEnabled(false);
            PickFrames=0;
            return;
        }
        if(++PickFrames==1){
            P.SetActorTickEnabled(true);
            P.bCleanView=false;
            P.GetCharacterMovement()->StopMovementImmediately();
            if(Slot() && Gear.Charges(Slot())==0)
                P.SetActorLocation(ArenaGear::Point(S.Layout,Slot()-1)+FVector(0,0,14),false,nullptr,ETeleportType::TeleportPhysics);
            return;
        }
        if(Gear.Charges(Slot())==0 || PickFrames%8!=2) return;
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
            EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        static_assert(UE_ARRAY_COUNT(Keys)==ArenaCatalog::Size);
        Held=P.Bindings.Key(Keys[Slot()]);
        Key(Held,true);
    }

    const TCHAR* Check(AArenaRunner& P,APlayerController& PC,AArenaState& S)
    {
        if(!PC.PlayerCameraManager || PC.GetViewTarget()!=&P) return TEXT("camera target");
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        if(!View.bUseFirstPersonParameters || !FMath::IsNearlyEqual(View.FOV,float(Fov()),.1f) ||
           !View.Location.Equals(P.Eyes->GetComponentLocation(),.2) || P.bReduced!=Reduced() ||
           P.bCompetitive!=Competitive() || P.GetVelocity().Size()>1.) return TEXT("camera, profile or motion");
        const auto Origin=View.Location;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(GearClearance),false,&P);
        auto Distance=[&](const FVector& Direction){
            FHitResult Hit;
            return P.GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Direction*2000.,ECC_Visibility,Params)
                ?double(Hit.Distance):DBL_MAX;
        };
        const FVector Front=View.Rotation.Vector(),Side=View.Rotation.RotateVector(FVector::RightVector);
        const double Wall=Distance(Front),Ceiling=Distance(FVector::UpVector);
        const bool Corner=!Outside && (Pose()/6)%2;
        const double Right=Corner?Distance(Side):DBL_MAX;
        if(FMath::Abs(Wall-36.)>1. || (Corner && FMath::Abs(Right-36.)>1.)) return TEXT("missing nearby wall");
        const bool Sun=Outside && (Pose()/6)%2==0;
        if(!Sun && (Ceiling<90. || Ceiling>130.)) return TEXT("missing low ceiling");
        if(Outside){
            const auto* Light=S.FindComponentByClass<UDirectionalLightComponent>();
            if(!Light || !Light->CastShadows || Light->Intensity<=0 ||
               (Distance(-Light->GetForwardVector())==DBL_MAX)!=Sun) return TEXT("unexpected sun occlusion");
        }
        const bool Shown=Phase!=2;
        int32 Shells=0,Surfaces=0,Fill=0,Parts=0;
        auto Vertex=[&](const FTransform& Transform,const FVector& V){
            const FVector Q=View.TransformWorldToFirstPerson(Transform.TransformPosition(V),false)-Origin;
            const double Depth=Q.Dot(Front);
            Pixels.Near=FMath::Min(Pixels.Near,Depth-View.GetFinalPerspectiveNearClipPlane());
            Pixels.Gap=FMath::Min(Pixels.Gap,FMath::Min3(Wall-Depth,Right-Q.Dot(Side),Ceiling-Q.Z));
        };
        TInlineComponentArray<USceneComponent*> All(&P);
        for(auto* C:All){
            // The editor attaches a hidden preview camera and frustum to the same eyes.
            if(!C->IsAttachedTo(P.Eyes) || C->IsVisualizationComponent()) continue;
            if(auto* Light=Cast<ULightComponent>(C)){
                const auto& L=Light->LightingChannels;
                if(!Light->IsA<UPointLightComponent>() || !Light->IsRegistered() || Light->IsVisible()!=Shown ||
                   L.bChannel0 || L.bChannel1 || !L.bChannel2 || Light->CastShadows ||
                   Light->bAffectReflection || Light->bAffectGlobalIllumination) return TEXT("unsafe fill");
                ++Fill;
            }
            auto* Part=Cast<UPrimitiveComponent>(C);
            if(!Part) continue;
            ++Parts;
            if(!Part->IsRegistered() || Part->IsVisible()!=Shown || !Part->bOnlyOwnerSee ||
               Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->GetGenerateOverlapEvents() ||
               Part->CanEverAffectNavigation() || Part->bVisibleInRayTracing ||
               Part->bAffectDynamicIndirectLighting){
                UE_LOG(LogTemp,Error,TEXT("GEAR_CLEAR part=%s registered=%d visible=%d expected=%d own=%d fp=%d collision=%d overlap=%d nav=%d ray=%d indirect=%d"),
                    *Part->GetName(),int(Part->IsRegistered()),int(Part->IsVisible()),int(Shown),int(Part->bOnlyOwnerSee),
                    int(Part->FirstPersonPrimitiveType),int(Part->GetCollisionEnabled()),int(Part->GetGenerateOverlapEvents()),
                    int(Part->CanEverAffectNavigation()),int(Part->bVisibleInRayTracing),int(Part->bAffectDynamicIndirectLighting));
                return TEXT("unsafe or stale first-person part");
            }
            const auto& Transform=Part->GetComponentTransform();
            if(auto* Shell=Cast<UStaticMeshComponent>(Part)){
                UStaticMesh* Mesh=Shell->GetStaticMesh();
                if(!Mesh || Mesh->GetOutermost()->GetName()!=ArenaCatalog::Base[Slot()].Collector ||
                   Shell->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE || !Mesh->GetRenderData() ||
                   Mesh->GetRenderData()->LODResources.IsEmpty()) return TEXT("missing or incorrect collector shell");
                ++Shells;
                const auto& Positions=Mesh->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
                if(!Positions.GetVertexData() || !Positions.GetNumVertices()) return TEXT("missing shell vertices");
                for(uint32 I=0;I<Positions.GetNumVertices();++I) Vertex(Transform,FVector(Positions.VertexPosition(I)));
                const auto Pivot=View.TransformWorldToFirstPerson(Transform.GetLocation(),false);
                if(!PC.ProjectWorldLocationToScreen(Pivot,Pixels.Center)) return TEXT("unprojectable core");
            }else if(auto* Procedural=Cast<UProceduralMeshComponent>(Part)){
                bool Populated=false;
                for(int32 I=0;I<Procedural->GetNumSections();++I){
                    const auto* Section=Procedural->GetProcMeshSection(I);
                    if(!Section || !Section->bSectionVisible || Section->ProcIndexBuffer.IsEmpty()) continue;
                    for(const auto& V:Section->ProcVertexBuffer) Vertex(Transform,V.Position);
                    Populated=true;
                }
                if(Populated) ++Surfaces;
            }
        }
        if(Parts!=4 || Shells!=1 || Surfaces!=2 || Fill!=1) return TEXT("incomplete model");
        if(Pixels.Near<=0 || Pixels.Gap<=0) return TEXT("plane intersection");
        return nullptr;
    }

public:
    FRun(FAutomationTestBase& InTest,AArenaRunner& P,bool Outdoor,int32 Mask):Test(InTest),Subject(&P),Outside(Outdoor){
        for(uint8 I=0;I<ArenaCatalog::Size;++I) if(Mask&(1<<I)) Slots.Add(I);
    }
    ~FRun() override{
        if(Capture.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
    }
    bool Update() override
    {
        auto* P=Subject.Get();
        auto* S=P?P->GetWorld()->GetGameState<AArenaState>():nullptr;
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        if(!S || !PC || !PC->GetHUD() || !P->Eyes || S->Winner>=0 || !S->Ready) return Fail(TEXT("lost practice camera"));
        if(!Capture.IsValid()){
            Capture=UGameViewportClient::OnScreenshotCaptured().AddRaw(&Pixels,&FReadback::Receive);
            PC->GetHUD()->bShowHUD=false;
            // This isolated process exits after the test. Freeze presentation
            // time so ring motion cannot be mistaken for the recharge cue.
            P->SetActorTickEnabled(false);
        }
        if(Pixels.Pending!=INDEX_NONE) return false;
        if(Pixels.BadSize) return Fail(TEXT("invalid viewport dimensions"));
        if(!Pixels.Shot[Phase].IsEmpty()){
            if(++Phase==3){
                const bool Pass=Pixels.Compare();
                const FString Item=Slots.IsEmpty()?FString():FString::Printf(TEXT(" slot=%d item=%s"),Slot()+1,ArenaCatalog::Base[Slot()].Label);
                UE_LOG(LogTemp,Display,TEXT("GEAR_CLEAR site=%s size=%dx%d fov=%d competitive=%d reduced=%d near=%.2f gap=%.2f coverage=%d core=%d charge=%d spread=%d reticle=%d pass=%d%s"),
                    Site().Name,Pixels.W,Pixels.H,Fov(),int32(Competitive()),int32(Reduced()),Pixels.Near,Pixels.Gap,
                    Pixels.Coverage,Pixels.Core,Pixels.Charge,Pixels.Spread,Pixels.Reticle,int32(Pass),*Item);
                if(!Pass){
                    if(Slots.IsEmpty()) return Fail(TEXT("surface, recharge or reticle comparison"));
                    ++Failures;
                }
                if(++Case==(Slots.IsEmpty()?24:Slots.Num()*4)){
                    if(Failures) Test.AddError(FString::Printf(TEXT("Failed %d rendered gear comparisons. See GEAR_CLEAR pass=0."),Failures));
                    return true;
                }
                Pixels=FReadback{};
                Phase=0;
            }
            Wait=0;
        }
        if(!Slots.IsEmpty()){
            auto* Gear=P->FindComponentByClass<UArenaGear>();
            if(!Gear || !S->Rules.AllowsSlot(Slot())) return Fail(TEXT("unavailable inventory"));
            if(!Wait && !Phase && Case%4==0){
                Select(*P,*PC,*S,*Gear);
                if(PickFrames>=120) return Fail(TEXT("pickup or equipped slot timed out"));
                if(PickFrames) return false;
            }
            const int32 Max=ArenaCatalog::Base[Slot()].MaxCharge;
            if(Gear->DisplaySlot()!=Slot() || Gear->ConfirmedSlot()!=Slot() || Gear->Charges(Slot())!=(Max?Max:-1))
                return Fail(TEXT("inventory or selected slot changed"));
        }
        if(!Wait){
            if(!Phase){
                if(Slots.IsEmpty()?(Case==0 || Case==12):Case%2==0) P->ApplyGraphics(Competitive());
                P->bCompetitive=Competitive();
                P->bReduced=Reduced();
                P->EffectsPreset=Reduced()?0:1;
                P->PlayerFov=Fov();
                P->Eyes->SetFieldOfView(P->PlayerFov);
                const FRotator Facing(0,Site().Yaw,0);
                P->SetActorLocationAndRotation(Site().At,Facing,false,nullptr,ETeleportType::TeleportPhysics);
                PC->SetControlRotation(Facing);
                P->GetCharacterMovement()->StopMovementImmediately();
            }
            P->bCleanView=Phase==2;
            P->NextPulse=Phase==1?.67f:0.f;
            P->UpdateViewModel(S,Phase==0?.5f:0.f);
        }
        if(++Wait<(Phase==0?16:8)) return false;
        if(const auto* Reason=Check(*P,*PC,*S)) return Fail(Reason);
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("unexpected screenshot request"));
        Pixels.Pending=Phase;
        FScreenshotRequest::RequestScreenshot(false);
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGearClearance,"ModArena.Gear.Clearance",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaGearClearance::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("GearClearance"))){
        AddInfo(TEXT("Standalone fixture only. Run Tools/TestGearClearance.ps1"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone)
            World=Context.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* S=World?World->GetGameState<AArenaState>():nullptr;
    if(!P || !S || !S->FreeRun || !S->bFromLobby || (S->Layout!="PumpHouse" && S->Layout!="Spillway") ||
       !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){
        AddError(TEXT("Expected isolated offscreen Pump House or Spillway practice"));
        return false;
    }
    int32 Mask=0;
    if(FParse::Value(FCommandLine::Get(),TEXT("ClearanceMask="),Mask) &&
       (Mask<=0 || Mask>=(1<<ArenaCatalog::Size))){
        AddError(TEXT("Invalid clearance item mask"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaClearance::FRun(*this,*P,S->Layout=="Spillway",Mask));
    return true;
}
#endif
