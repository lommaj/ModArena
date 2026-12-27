#include "ArenaMode.h"
#include "ArenaMechanismProof.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "Conversion/RelayMode.h"
#include "ArenaGear.h"
#include "ArenaGripPose.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "SceneView.h"
#include "StaticMeshResources.h"
#include "UnrealClient.h"
#include "UObject/Package.h"

namespace ArenaClearance
{
// The two rails, Circuit rows and Relay weapons are presentation-only references.
// Never route their mask positions through the base DM inventory.
constexpr int32 CircuitStart=ArenaCatalog::Size+2;
constexpr int32 AnchorSlot=CircuitStart+ArenaCatalog::CircuitSize;
constexpr int32 SwiftSlot=AnchorSlot+1;
constexpr int32 WrenchSlot=SwiftSlot+1;
constexpr int32 InjectorSlot=WrenchSlot+1;
constexpr int32 RailPistolSlot=InjectorSlot+1;
constexpr int32 ModelCount=RailPistolSlot+1;
static_assert(ModelCount<31);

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
    enum EShot { Ready,Recovery,Clean,Rest,Count };
    TArray<FColor> Shot[Count];
    int32 W=0,H=0,Pending=INDEX_NONE;
    FVector2D Center,Origin,Gauge;
    FBox2D MeterBounds{ForceInit};
    FBox2D Banks[2]={FBox2D(ForceInit),FBox2D(ForceInit)};
    // A box around the whole ring or both pods includes unlit chassis.
    // Rasterize the projected LOD0 Ion faces for these separated displays.
    TArray<uint8> Lit;
    int32 Regions=0;
    double Gap=DBL_MAX,Near=DBL_MAX,Right=DBL_MAX,Shift=0;
    int32 Coverage=0,Core=0,Charge=0,Reticle=0,Spread=0,Moved=0;
    bool BadSize=false,JawLamp=false;

    void MarkLight(const FVector2D& A,const FVector2D& B,const FVector2D& C,int32 Region)
    {
        const double Area=FVector2D::CrossProduct(B-A,C-A);
        if(Area==0.) return;
        // Vertices are already checked against the viewport. A pixel can
        // contribute only once even where several bevel faces project onto it.
        const int32 X0=int32(FMath::Min3(A.X,B.X,C.X)),X1=int32(FMath::Max3(A.X,B.X,C.X));
        const int32 Y0=int32(FMath::Min3(A.Y,B.Y,C.Y)),Y1=int32(FMath::Max3(A.Y,B.Y,C.Y));
        for(int32 Y=Y0;Y<=Y1;++Y) for(int32 X=X0;X<=X1;++X){
            const FVector2D P(X+.5,Y+.5);
            if(FVector2D::CrossProduct(B-A,P-A)*Area>=0. &&
               FVector2D::CrossProduct(C-B,P-B)*Area>=0. &&
               FVector2D::CrossProduct(A-C,P-C)*Area>=0.) Lit[Y*W+X]|=uint8(1<<Region);
        }
    }

    void Receive(int32 Width,int32 Height,const TArray<FColor>& Pixels)
    {
        if(Pending==INDEX_NONE) return;
        if((W && (W!=Width || H!=Height)) || Width<1 || Height<1 || Pixels.Num()!=Width*Height) BadSize=true;
        else { W=Width;H=Height;Shot[Pending]=Pixels; }
        Pending=INDEX_NONE;
    }
    bool Compare(bool Motion)
    {
        if(BadSize || H!=540 || (W!=720 && W!=960 && W!=1280 && W!=1920) || Center.X<W*.5+.14*H ||
           Center.Y<H*.70 || Center.Y>H*.91) return false;
        auto Diff=[](FColor A,FColor B){
            return FMath::Max3(FMath::Abs(A.R-B.R),FMath::Abs(A.G-B.G),FMath::Abs(A.B-B.B));
        };
        int32 Changed[6]={},Area[6]={};
        const bool Cells=Regions==6;
        int32 Histogram[256]={};
        for(int32 Y=H/2-14;Y<H;++Y) for(int32 X=W/2-14;X<W;++X){
            const int32 I=Y*W+X;
            const auto A=Shot[Ready][I],B=Shot[Recovery][I],Background=Shot[Clean][I];
            if(FMath::Abs(X-W/2)<=14 && FMath::Abs(Y-H/2)<=14 &&
                (Diff(A,Background)>44 || (Motion && (Diff(B,Background)>44 || Diff(Shot[Rest][I],Background)>44)))) ++Reticle;
            // Projected status lights may extend beyond the stock window.
            // Restrict measured changes to the actual display footprint.
            const bool Meter=Regions ? Lit[I]!=0 :
                MeterBounds.bIsValid && MeterBounds.IsInsideOrOn(FVector2D(X+.5,Y+.5));
            if(Cells && Meter){
                for(int32 Cell=0;Cell<6;++Cell) if(Lit[I]==(1<<Cell)) ++Area[Cell];
            }
            // A bright lamp can match sunlit sand behind the opaque housing.
            // Use either endpoint for foreground separation inside a Swift
            // cell only. Both must still differ from each other to count.
            const bool Foreground=Diff(A,Background)>=30 || (Cells && Meter && Diff(B,Background)>=30);
            if((!Meter && (FMath::Abs(X-Center.X)>.35*H || FMath::Abs(Y-Center.Y)>.26*H)) || !Foreground) continue;
            if(Motion && Diff(A,Shot[Rest][I])>=32) ++Moved;
            ++Coverage;
            ++Histogram[(54*A.R+183*A.G+19*A.B)>>8];
            const bool InCore=FMath::Square(X-Gauge.X)+FMath::Square(Y-Gauge.Y)<FMath::Square(.065*H);
            if(InCore) ++Core;
            if((Regions ? Meter : InCore && (!MeterBounds.bIsValid || Meter)) && Diff(A,B)>=16 &&
               (!Cells || (A.R>B.R && A.R>A.G && A.G>A.B))){
                ++Charge;
                for(int32 Region=0;Region<Regions;++Region)
                    if(Lit[I]==(1<<Region)) ++Changed[Region];
                if(Banks[0].bIsValid){
                    const FVector2D Point(X+.5,Y+.5);
                    for(int32 Bank=0;Bank<2;++Bank)
                        if(Banks[Bank].IsInsideOrOn(Point) && !Banks[1-Bank].IsInsideOrOn(Point)) ++Changed[Bank];
                }
            }
        }
        auto Percentile=[&](int32 Percent){
            int32 N=0;
            for(int32 I=0;I<256;++I) if((N+=Histogram[I])*100>=Percent*Coverage) return I;
            return 255;
        };
        Spread=Percentile(90)-Percentile(10);
        if(Cells){
            // At 540p the six Swift lamps can project to fewer than 100 pixels
            // total. Require an amber response on each visible face separately.
            bool Responding=true;
            for(int32 Cell=0;Cell<6;++Cell){
                UE_LOG(LogTemp,Display,TEXT("SWIFT_CELL index=%d changed=%d area=%d"),Cell,Changed[Cell],Area[Cell]);
                Responding&=Changed[Cell]>=4 && 2*Changed[Cell]>=Area[Cell];
            }
            if(!Responding) return false;
        }else if(Regions){
            UE_LOG(LogTemp,Display,TEXT("GEAR_CLEAR light changes left=%d right=%d strip=%d"),Changed[0],Changed[1],Changed[2]);
            for(int32 Region=0;Region<Regions;++Region) if(Changed[Region]<12) return false;
        }
        if(Banks[0].bIsValid && (Changed[0]<12 || Changed[1]<12)){
            UE_LOG(LogTemp,Display,TEXT("GEAR_CLEAR bank changes upper=%d lower=%d"),Changed[0],Changed[1]);
            return false;
        }
        return Coverage>=3000 && Core>=480 && (Cells || Charge>=(JawLamp?32:100)) && Spread>=35 && Reticle<=25 &&
            (!Motion || (Shift>=.5 && Moved>=300 && Right>=1.));
    }
};

// The handle can exit through the bottom edge. Clip each crossing edge at
// the bottom before testing its right margin so an oblique fin cannot escape
// through the right side between vertices.
struct FEdgeCheck
{
    FMatrix Projection;
    FIntRect Screen;
    TArray<FVector2D> Points;

    bool Open(APlayerController& PC)
    {
        auto* Local=PC.GetLocalPlayer();
        FSceneViewProjectionData Data;
        if(!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport ||
           !Local->GetProjectionData(Local->ViewportClient->Viewport,Data)) return false;
        Projection=Data.ComputeViewProjectionMatrix();
        Screen=Data.GetConstrainedViewRect();
        return Screen.Min==FIntPoint::ZeroValue && Screen.Height()==540;
    }
    void Add(const FVector& Position)
    {
        FVector2D Pixel;
        if(!FSceneView::ProjectWorldToScreen(Position,Screen,Projection,Pixel)) Pixel=FVector2D(Screen.Max.X,0);
        Points.Add(Pixel);
    }
    template<typename Indices>
    bool Measure(const Indices& Faces,double& Margin,bool StraightSleeve=false)
    {
        if(!Faces.Num() || Faces.Num()%3) return false;
        // Only the Lance garment enters through the lower right corner.
        // Keep the full-height margin for its hard cuff, receiver and rails.
        // The projection test also checks the cut end throughout insertion.
        const double Width=Screen.Width(),Height=Screen.Height()*(StraightSleeve?.75:1.);
        for(const auto& V:Points) if(V.Y<=Height) Margin=FMath::Min(Margin,Width-V.X);
        for(int32 I=0;I<Faces.Num();I+=3){
            for(int32 J=0;J<3;++J){
                const int32 A=Faces[I+J],B=Faces[I+(J+1)%3];
                if(!Points.IsValidIndex(A) || !Points.IsValidIndex(B)) return false;
                const auto& P=Points[A];
                const auto& Q=Points[B];
                if((P.Y>Height)==(Q.Y>Height)) continue;
                const double X=FMath::Lerp(P.X,Q.X,(Height-P.Y)/(Q.Y-P.Y));
                Margin=FMath::Min(Margin,Width-X);
            }
        }
        Points.Reset();
        return true;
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
    bool Outside=false,Motion=false;
    // Keep the original Pulse and four-sample static batches intact.
    // Motion cycles all four activities at each of the three world FOVs.
    int32 CasesPerSlot() const {return Motion?12:4;}
    int32 Pose() const {
        constexpr int32 Selected[]={0,8,17,21};
        constexpr int32 Moving[]={0,9,12,21};
        if(Motion) return Moving[Case%4]+(Case%CasesPerSlot())/4;
        return Slots.IsEmpty()?Case:Selected[Case%4];
    }
    int32 Shot() const {return Motion?(Phase+3)%4:Phase;}
    const TCHAR* Activity() const {
        constexpr const TCHAR* Names[]={TEXT("sprint"),TEXT("rise"),TEXT("drop"),TEXT("land")};
        return Names[Case%4];
    }
    uint8 Slot() const {return Slots.IsEmpty()?0:Slots[Case/CasesPerSlot()];}
    const ArenaCatalog::FRow& Model() const {
        if(Slot()<ArenaCatalog::Size) return ArenaCatalog::Base[Slot()];
        if(Slot()==WrenchSlot) return ArenaCatalog::RelaySidearms()[1];
        if(Slot()==InjectorSlot) return ArenaCatalog::RelaySidearms()[2];
        if(Slot()==RailPistolSlot) return ArenaCatalog::Rows(TEXT("relay"))[Relay::Engineer];
        if(Slot()==SwiftSlot) return ArenaCatalog::Rows(TEXT("relay"))[Relay::Courier];
        if(Slot()==AnchorSlot) return ArenaCatalog::Rows(TEXT("relay"))[Relay::Anchor];
        if(Slot()>=CircuitStart) return ArenaCatalog::Circuit[Slot()-CircuitStart];
        return ArenaCatalog::Rows(Slot()==ArenaCatalog::Size?TEXT("beam"):TEXT("instafreeze"))[0];
    }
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

    // Play real first-person motion at a fixed step. Only the presenter sees
    // the synthetic movement inputs. Restore every input before the next world
    // tick, keeping the camera and geometry identical across the four frames.
    bool Drive(AArenaRunner& P,APlayerController& PC,AArenaState& S)
    {
        const auto Aim=PC.GetControlRotation();
        const auto Eye=P.Eyes->GetRelativeTransform();
        auto* Move=P.GetCharacterMovement();
        TGuardValue<FVector> Velocity(Move->Velocity,FVector::ZeroVector);
        TGuardValue<TEnumAsByte<EMovementMode>> Mode(Move->MovementMode,MOVE_Walking);
        TGuardValue<float> Flash(P.Flash,0),Confirm(P.Confirm,0),Hurt(P.Hurt,0);
        TGuardValue<bool> Stable(P.bStableView,false);
        constexpr float Dt=1.f/60.f;
        if(Shot()==FReadback::Rest){
            // Clear accumulated selection, spin, stride and turn state.
            P.bStableView=true;
            P.UpdateViewModel(&S,0);
            P.bStableView=false;
            for(int32 I=0;I<36;++I) P.UpdateViewModel(&S,Dt);
        }else if(Shot()==FReadback::Ready){
            const int32 Kind=Case%4;
            const int32 Steps=Kind==0?14:22;
            const float Pan=(Kind==0 || Kind==3?-425.f:425.f)*Dt;
            for(int32 I=0;I<Steps;++I){
                const bool Airborne=Kind==1 || Kind==2 || (Kind==3 && I<Steps-4);
                Move->MovementMode=Airborne?MOVE_Falling:MOVE_Walking;
                Move->Velocity=FVector(0,1.3*S.Rules.Speed,Airborne?(Kind==1?670.:-850.):0.);
                const auto Requested=Aim+FRotator(0,(I+1-Steps)*Pan,0);
                PC.SetControlRotation(Requested);
                P.UpdateViewModel(&S,Dt);
                if(!PC.GetControlRotation().Equals(Requested,.001)) return false;
            }
        }else P.UpdateViewModel(&S,0);
        return PC.GetControlRotation().Equals(Aim,.001) && Eye.Equals(P.Eyes->GetRelativeTransform(),.001);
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
        const bool Shown=Shot()!=FReadback::Clean;
        FEdgeCheck Edge;
        const bool CheckEdges=Motion && Shown;
        if(Motion && !View.Rotation.Equals(FRotator(0,Site().Yaw,0),.01)) return TEXT("aim changed");
        const auto& Entry=Model();
        using ArenaCatalog::EForm;
        const bool Service=Slot()==WrenchSlot || Slot()==InjectorSlot || Slot()==RailPistolSlot;
        const bool Banks=Entry.Form==EForm::Chorus;
        const bool CheckMeter=Shot()==FReadback::Ready && (Service || Entry.Form==EForm::Pulse || Banks ||
            Entry.Form==EForm::Vault || Entry.Form==EForm::Wisp || Entry.Form==EForm::Minigun ||
            Entry.Form==EForm::Duet || Entry.Form==EForm::Translocator || Entry.Form==EForm::ImpactHammer ||
            Entry.Form==EForm::Anchor || Entry.Form==EForm::Courier);
        if((CheckEdges || CheckMeter) && !Edge.Open(PC)) return TEXT("viewport projection");
        const bool Sleeve=Entry.Form==ArenaCatalog::EForm::Sleeve;
        const bool TwoHands=!Sleeve && Slot()!=WrenchSlot && Slot()!=RailPistolSlot && Entry.Form!=ArenaCatalog::EForm::Flux &&
            Entry.Form!=ArenaCatalog::EForm::Translocator && Entry.Form!=ArenaCatalog::EForm::Duet;
        int32 Shells=0,Actions=0,Arms=0,Surfaces=0,Fill=0,Parts=0,Gloves=0,Supports=0;
        auto Vertex=[&](const FTransform& Transform,const FVector& V){
            const FVector Q=View.TransformWorldToFirstPerson(Transform.TransformPosition(V),false)-Origin;
            const double Depth=Q.Dot(Front);
            Pixels.Near=FMath::Min(Pixels.Near,Depth-View.GetFinalPerspectiveNearClipPlane());
            Pixels.Gap=FMath::Min(Pixels.Gap,FMath::Min3(Wall-Depth,Right-Q.Dot(Side),Ceiling-Q.Z));
            if(CheckEdges) Edge.Add(Q+Origin);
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
            const bool Support=Part->ComponentHasTag(TEXT("ArenaSupportGrip"));
            const bool HiddenGrip=Sleeve && Part->ComponentHasTag(TEXT("ArenaGrip"));
            const bool Expected=Shown && !HiddenGrip && (!Support || TwoHands);
            ++Parts;
            if(!Part->IsRegistered() || Part->IsVisible()!=Expected || !Part->bOnlyOwnerSee ||
               Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->GetGenerateOverlapEvents() ||
               Part->CanEverAffectNavigation() || Part->bVisibleInRayTracing ||
               Part->bAffectDynamicIndirectLighting){
                UE_LOG(LogTemp,Error,TEXT("GEAR_CLEAR part=%s registered=%d visible=%d expected=%d own=%d fp=%d collision=%d overlap=%d nav=%d ray=%d indirect=%d"),
                    *Part->GetName(),int(Part->IsRegistered()),int(Part->IsVisible()),int(Expected),int(Part->bOnlyOwnerSee),
                    int(Part->FirstPersonPrimitiveType),int(Part->GetCollisionEnabled()),int(Part->GetGenerateOverlapEvents()),
                    int(Part->CanEverAffectNavigation()),int(Part->bVisibleInRayTracing),int(Part->bAffectDynamicIndirectLighting));
                return TEXT("unsafe or stale first-person part");
            }
            const auto& Transform=Part->GetComponentTransform();
            if(auto* Shell=Cast<UStaticMeshComponent>(Part)){
                UStaticMesh* Mesh=Shell->GetStaticMesh();
                const bool Action=Shell->ComponentHasTag(TEXT("ArenaMechanism"));
                const bool Arm=Shell->ComponentHasTag(TEXT("ArenaLanceArm"));
                if(!Mesh || Shell->bHiddenInGame || !ArenaMechanismProof::Complete(Shell->GetAttachParent()) || !Mesh->GetRenderData() ||
                   Mesh->GetRenderData()->LODResources.IsEmpty()) return TEXT("missing or incorrect collector assembly");
                if(Arm){
                    if(!Sleeve || !ArenaView::MatchesCharacter(Shell) ||
                       !Shell->GetRelativeTransform().Equals(FTransform::Identity)) return TEXT("incorrect private arm");
                    ++Arms;
                }else if(Action) ++Actions;
                else{
                    if(!Shell->ComponentHasTag(TEXT("ArenaCollector")) || Mesh->GetOutermost()->GetName()!=Entry.Collector ||
                       Shell->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE) return TEXT("incorrect receiver");
                    ++Shells;
                }
                const auto& LOD=Mesh->GetRenderData()->LODResources[0];
                const auto& Positions=LOD.VertexBuffers.PositionVertexBuffer;
                if(!Positions.GetVertexData() || !Positions.GetNumVertices()) return TEXT("missing shell vertices");
                for(uint32 I=0;I<Positions.GetNumVertices();++I) Vertex(Transform,FVector(Positions.VertexPosition(I)));
                if(CheckEdges && Arm){
                    bool HasHem=false;
                    for(uint32 I=0;I<Positions.GetNumVertices();++I){
                        if(Positions.VertexPosition(I).X>=-41.9f) continue;
                        HasHem=true;
                        if(Edge.Points[I].Y<=Edge.Screen.Height()) return TEXT("exposed sleeve hem");
                    }
                    if(!HasHem) return TEXT("missing sleeve hem");
                }
                if(CheckEdges && !Edge.Measure(LOD.IndexBuffer.GetArrayView(),Pixels.Right,Arm)) return TEXT("bad shell indices");
                if(Action || Arm) continue;
                const auto Pivot=View.TransformWorldToFirstPerson(Transform.GetLocation(),false);
                FVector2D At;
                if(!PC.ProjectWorldLocationToScreen(Pivot,At)) return TEXT("unprojectable core");
                if(Shot()==FReadback::Rest) Pixels.Origin=At;
                if(Shot()==FReadback::Ready){
                    Pixels.Center=At;
                    Pixels.Gauge=At;
                    if(Entry.Form==ArenaCatalog::EForm::Vortex || Entry.Form==ArenaCatalog::EForm::Comet){
                        const FVector Pane=Entry.Form==ArenaCatalog::EForm::Vortex?FVector(18.8,0.,8.3):FVector(-6.06,0.,-1.46);
                        const auto Screen=View.TransformWorldToFirstPerson(Transform.TransformPosition(Pane),false);
                        if(!PC.ProjectWorldLocationToScreen(Screen,Pixels.Gauge)) return TEXT("unprojectable launcher indicator");
                    }
                    if(Entry.Form==ArenaCatalog::EForm::Prism || Entry.Form==ArenaCatalog::EForm::Flux){
                        const FVector Pane=Entry.Form==ArenaCatalog::EForm::Prism?FVector(-9.9,0.,3.74):FVector(-7.29,0.,-1.983);
                        const auto Screen=View.TransformWorldToFirstPerson(Transform.TransformPosition(Pane),false);
                        if(!PC.ProjectWorldLocationToScreen(Screen,Pixels.Gauge)) return TEXT("unprojectable rear gauge");
                    }
                    if(Entry.Form==ArenaCatalog::EForm::Eclipse){
                        const auto Moon=View.TransformWorldToFirstPerson(Transform.TransformPosition(FVector(-11.93,-2.72,2.69)),false);
                        if(!PC.ProjectWorldLocationToScreen(Moon,Pixels.Gauge)) return TEXT("unprojectable Eclipse inlay");
                    }
                    if(Entry.Form==ArenaCatalog::EForm::Arc){
                        const auto Dial=View.TransformWorldToFirstPerson(Transform.TransformPosition(FVector(-6.1,0.,.2)),false);
                        if(!PC.ProjectWorldLocationToScreen(Dial,Pixels.Gauge)) return TEXT("unprojectable Arc dial");
                    }
                    // Sample each rail's visible charge bars, keeping clearance
                    // and movement checks centered on the unmodified receiver.
                    if(Sleeve || Entry.Form==ArenaCatalog::EForm::Beam){
                        const FVector Bars=Sleeve?FVector(7.85,-8.157,.8):FVector(-11.01,0,0);
                        const auto Gauge=View.TransformWorldToFirstPerson(Transform.TransformPosition(Bars),false);
                        if(!PC.ProjectWorldLocationToScreen(Gauge,Pixels.Gauge)) return TEXT("unprojectable charge bars");
                    }
                    if(CheckMeter){
                        if(Pixels.W && (Pixels.W!=Edge.Screen.Width() || Pixels.H!=Edge.Screen.Height()))
                            return TEXT("meter viewport changed");
                        Pixels.W=Edge.Screen.Width();
                        Pixels.H=Edge.Screen.Height();
                        const auto Indices=LOD.IndexBuffer.GetArrayView();
                        const int32 Ion=Shell->GetMaterialIndex(TEXT("Ion"));
                        const int32 Lower=Banks?Shell->GetMaterialIndex(TEXT("IonLower")):INDEX_NONE;
                        if(Banks && (Lower==INDEX_NONE || Lower==Ion)) return TEXT("missing separate Chorus bank");
                        const bool Duet=Entry.Form==EForm::Duet;
                        const bool Swift=Entry.Form==EForm::Courier;
                        Pixels.JawLamp=Slot()==WrenchSlot;
                        Pixels.Regions=Swift?6:Service?1:Duet?3:Entry.Form==EForm::Minigun?2:0;
                        if(Pixels.Regions) Pixels.Lit.SetNumZeroed(Pixels.W*Pixels.H);
                        FBox2D Focus(ForceInit);
                        FVector2D Face[3];
                        FVector CellFace[3];
                        bool TraceTriangle=false;
                        // The field lens separates the red channel by roughly a pixel
                        // here. Invert UE 5.9's radial red sample in PostProcessTonemap
                        // for the amber test only. All geometry remains unshifted.
                        double RedScale=1.;
                        if(Swift){
                            const auto& Lens=P.Eyes->PostProcessSettings;
                            const auto* Quality=IConsoleManager::Get().FindConsoleVariable(TEXT("r.SceneColorFringeQuality"));
                            if(!Quality || Lens.ChromaticAberrationStartOffset!=0.f) return TEXT("unsupported Swift lens");
                            if(Quality->GetInt()>0 && Lens.bOverride_SceneFringeIntensity){
                                const double Fringe=Lens.SceneFringeIntensity*P.Eyes->PostProcessBlendWeight;
                                RedScale=1./(1.-Fringe*.01*.007*(611.3-464.3));
                            }
                        }
                        const FVector2D ScreenCenter(.5*Pixels.W,.5*Pixels.H);
                        for(const auto& Section:LOD.Sections){
                            if(Section.MaterialIndex!=Ion && (!Banks || Section.MaterialIndex!=Lower)) continue;
                            if(uint64(Section.FirstIndex)+3ull*Section.NumTriangles>uint64(Indices.Num()))
                                return TEXT("bad meter section");
                            for(uint32 I=0;I<Section.NumTriangles*3;++I){
                                const uint32 J=Indices[Section.FirstIndex+I];
                                if(J>=Positions.GetNumVertices()) return TEXT("bad meter index");
                                const FVector V(Positions.VertexPosition(J));
                                // Only the rear treatment trace changes. Exclude reservoir and bezel lights.
                                if(Slot()==InjectorSlot){
                                    const bool Trace=V.X<=-8.8 && V.Z>=1.;
                                    if(I%3==0) TraceTriangle=Trace;
                                    else if(Trace!=TraceTriangle) return TEXT("mixed Injector trace triangle");
                                    if(!TraceTriangle) continue;
                                }
                                const auto World=View.TransformWorldToFirstPerson(Transform.TransformPosition(V),false);
                                FVector2D Pixel;
                                if(!FSceneView::ProjectWorldToScreen(World,Edge.Screen,Edge.Projection,Pixel) ||
                                   Pixel.ContainsNaN() || Pixel.X<0. || Pixel.X>=Edge.Screen.Width() ||
                                   Pixel.Y<0. || Pixel.Y>=Edge.Screen.Height()) return TEXT("meter outside viewport");
                                if(Service){
                                    Pixels.MeterBounds+=Pixel;
                                    Focus+=Pixel;
                                    Face[I%3]=Pixel;
                                    if(I%3==2) Pixels.MarkLight(Face[0],Face[1],Face[2],0);
                                    continue;
                                }
                                if(Swift){
                                    // Exclude the far side and the dot above the row.
                                    if(V.Y>0. || V.Z>1.25) continue;
                                    // Clip at the front of the recessed black plate before
                                    // projection. Its hidden back and side walls cannot glow
                                    // through the receiver, particularly in oblique views.
                                    CellFace[I%3]=V;
                                    if(I%3==2){
                                        const int32 Cell=FMath::RoundToInt((7.486-V.X)/.81);
                                        if(Cell<0 || Cell>=6) return TEXT("unexpected Swift lamp");
                                        constexpr double PanelY=-3.8705;
                                        FVector Clipped[4];
                                        int32 Count=0;
                                        for(int32 K=0;K<3;++K){
                                            const FVector A=CellFace[K],B=CellFace[(K+1)%3];
                                            if(A.Y<=PanelY) Clipped[Count++]=A;
                                            if((A.Y<PanelY && B.Y>PanelY) || (B.Y<PanelY && A.Y>PanelY))
                                                Clipped[Count++]=FMath::Lerp(A,B,(PanelY-A.Y)/(B.Y-A.Y));
                                        }
                                        FVector2D Surface[4];
                                        for(int32 K=0;K<Count;++K){
                                            const FVector Point=View.TransformWorldToFirstPerson(Transform.TransformPosition(Clipped[K]),false);
                                            if(!FSceneView::ProjectWorldToScreen(Point,Edge.Screen,Edge.Projection,Surface[K]) ||
                                               Surface[K].ContainsNaN()) return TEXT("invalid Swift projection");
                                            Surface[K]=ScreenCenter+(Surface[K]-ScreenCenter)*RedScale;
                                            if(Surface[K].ContainsNaN() || Surface[K].X<0. || Surface[K].X>=Pixels.W ||
                                               Surface[K].Y<0. || Surface[K].Y>=Pixels.H) return TEXT("Swift lamp outside viewport");
                                            Focus+=Surface[K];
                                        }
                                        for(int32 K=2;K<Count;++K)
                                            Pixels.MarkLight(Surface[0],Surface[K-1],Surface[K],Cell);
                                    }
                                    Pixels.MeterBounds+=Pixel;
                                    continue;
                                }
                                Pixels.MeterBounds+=Pixel;
                                if(Banks) Pixels.Banks[Section.MaterialIndex==Lower?1:0]+=Pixel;
                                if(Pixels.Regions){
                                    // Duet has two rear lamps and a near-side strip. The
                                    // far strip is occluded. Minigun has 24 separate tiles.
                                    // Assign each axial tile wholly to the right arc.
                                    const bool Rear=V.X<0.;
                                    if(Duet ? Rear : V.Z>0. && FMath::Abs(V.Y)<.5) Focus+=Pixel;
                                    Face[I%3]=Pixel;
                                    if(I%3==2){
                                        if(Duet && !Rear && V.Y>0.) continue;
                                        const int32 Region=Duet ? (Rear?int32(V.Y>0.):2) : int32(V.Y>=-.5);
                                        Pixels.MarkLight(Face[0],Face[1],Face[2],Region);
                                    }
                                }
                            }
                        }
                        if(!Pixels.MeterBounds.bIsValid || Pixels.MeterBounds.GetArea()<=0.) return TEXT("empty meter");
                        if(Banks && (!Pixels.Banks[0].bIsValid || !Pixels.Banks[1].bIsValid))
                            return TEXT("unprojectable Chorus bank");
                        if(Pixels.Regions && !Focus.bIsValid) return TEXT("missing indicator focus");
                        Pixels.Gauge=Pixels.Regions?Focus.GetCenter():Pixels.MeterBounds.GetCenter();
                    }
                    if(Motion) Pixels.Shift=(At-Pixels.Origin).Size();
                }
                if(Motion && Shot()==FReadback::Recovery && !At.Equals(Pixels.Center,.01)) return TEXT("recovery changed pose");
            }else if(auto* Glove=Cast<UPoseableMeshComponent>(Part)){
                const auto* Data=Glove->GetSkeletalMeshRenderData();
                if((!Support && !Glove->ComponentHasTag(TEXT("ArenaGrip"))) || bool(Glove->bHiddenInGame)!=HiddenGrip ||
                   !Data || Data->LODRenderData.IsEmpty()) return TEXT("missing grip");
                if(Support){
                    ++Supports;
                    if(!TwoHands) continue;
                }else{
                    ++Gloves;
                    if(Sleeve) continue;
                }
                if(!ArenaView::MatchesCharacterGrip(Glove,Support || Glove->ComponentHasTag(TEXT("ArenaDuetOffhand")))) return TEXT("grip and outfit differ");
                const auto& LOD=Data->LODRenderData[0];
                const auto& Points=LOD.StaticVertexBuffers.PositionVertexBuffer;
                if(!Points.GetVertexData() || !Points.GetNumVertices()) return TEXT("missing glove vertices");
                // The reference glove omits the fitted wrist, finger pose
                // and cuff extension. Measure the drawn LOD0 skin instead.
                const auto* Weights=Glove->GetSkinWeightBuffer(0);
                if(Data->CurrentFirstLODIdx!=0 || !Weights || !Weights->GetNeedsCPUAccess() ||
                   Weights->GetNumVertices()!=Points.GetNumVertices()) return TEXT("missing glove weights");
                TArray<FMatrix44f> Matrices;
                Glove->CacheRefToLocalMatrices(Matrices);
                if(Matrices.IsEmpty()) return TEXT("missing glove matrices");
                TArray<FVector3f> Skin;
                USkinnedMeshComponent::ComputeSkinnedPositions(Glove,Skin,Matrices,LOD,*Weights);
                if(uint32(Skin.Num())!=Points.GetNumVertices()) return TEXT("incomplete glove pose");
                for(const FVector3f& Point:Skin){
                    if(Point.ContainsNaN()) return TEXT("nonfinite glove vertex");
                    Vertex(Transform,FVector(Point));
                }
                if(CheckEdges){
                    if(Service || Entry.Form==EForm::Pulse || Entry.Form==EForm::Beam || Entry.Form==EForm::Anchor ||
                       Entry.Form==EForm::Courier || (Entry.Form==EForm::Minigun && Support)){
                        // These cuffs must exit through the bottom. Measure the
                        // actual skinned end ring, including wrist stretch.
                        FArenaGripBoneCache Bones;
                        Bones.InitializeFromMesh(Glove);
                        if(!Bones.bValid[0] || !Bones.bValid[1] || Edge.Points.Num()!=Skin.Num()) return TEXT("missing wrist");
                        const FVector Cuff=Bones.RefCS[0].GetLocation();
                        const FVector Axis=(Cuff-Bones.RefCS[1].GetLocation()).GetSafeNormal();
                        double Margin=DBL_MAX;
                        int32 Cap=0;
                        for(int32 I=0;I<Skin.Num();++I){
                            const double Along=FVector::DotProduct(FVector(Points.VertexPosition(I))-Cuff,Axis);
                            if(FMath::Abs(Along-2.6)>.025) continue;
                            Margin=FMath::Min(Margin,Edge.Points[I].Y-Edge.Screen.Height());
                            ++Cap;
                        }
                        UE_LOG(LogTemp,Display,TEXT("GRIP_HEM item=%s side=%s size=%dx%d vertices=%d bottomPx=%.3f"),
                            Entry.Label,Support?TEXT("left"):TEXT("right"),Edge.Screen.Width(),Edge.Screen.Height(),Cap,Margin);
                        if(Cap<24 || Margin<2.) return TEXT("exposed glove hem");
                    }
                    TArray<uint32> Triangles;
                    LOD.MultiSizeIndexContainer.GetIndexBuffer(Triangles);
                    if(!Edge.Measure(Triangles,Pixels.Right)) return TEXT("bad glove indices");
                }
            }else if(auto* Procedural=Cast<UProceduralMeshComponent>(Part)){
                bool Populated=false;
                for(int32 I=0;I<Procedural->GetNumSections();++I){
                    const auto* Section=Procedural->GetProcMeshSection(I);
                    if(!Section || !Section->bSectionVisible || Section->ProcIndexBuffer.IsEmpty()) continue;
                    for(const auto& V:Section->ProcVertexBuffer) Vertex(Transform,V.Position);
                    if(CheckEdges && !Edge.Measure(Section->ProcIndexBuffer,Pixels.Right)) return TEXT("bad core indices");
                    Populated=true;
                }
                if(Populated) ++Surfaces;
            }
        }
        if(Parts!=5+Actions+Supports+Arms || Gloves!=1 || Supports>1 || (TwoHands && Supports!=1) ||
           Arms!=int32(Sleeve) || Shells!=1 || Actions!=ArenaActionCount(Entry.Collector) ||
           Surfaces!=int32(!Sleeve && Slot()!=WrenchSlot && Slot()!=InjectorSlot && Entry.Form!=ArenaCatalog::EForm::Flux &&
               Entry.Form!=ArenaCatalog::EForm::ImpactHammer && Entry.Form!=ArenaCatalog::EForm::Translocator) ||
           Fill!=1) return TEXT("incomplete model");
        if(Pixels.Near<=0 || Pixels.Gap<=0){
            UE_LOG(LogTemp,Display,TEXT("GEAR_CLIP item=%s near=%.3f wall=%.3f"),Entry.Label,Pixels.Near,Pixels.Gap);
            return TEXT("plane intersection");
        }
        return nullptr;
    }

public:
    FRun(FAutomationTestBase& InTest,AArenaRunner& P,bool Outdoor,int32 Mask,bool Moving):Test(InTest),Subject(&P),Outside(Outdoor),Motion(Moving){
        for(uint8 I=0;I<ModelCount;++I) if(Mask&(1<<I)) Slots.Add(I);
    }
    ~FRun() override{
        ArenaView::Review={};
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
        if(!Pixels.Shot[Shot()].IsEmpty()){
            if(++Phase==(Motion?4:3)){
                const bool Pass=Pixels.Compare(Motion);
                const FString Item=Slots.IsEmpty()?FString():FString::Printf(TEXT(" slot=%d item=%s"),Slot()+1,Model().Label);
                const FString Travel=Motion?FString::Printf(TEXT(" pose=%s shift=%.2f moved=%d right=%.2f"),Activity(),Pixels.Shift,Pixels.Moved,Pixels.Right):FString();
                UE_LOG(LogTemp,Display,TEXT("GEAR_CLEAR site=%s size=%dx%d fov=%d competitive=%d reduced=%d near=%.2f gap=%.2f coverage=%d core=%d charge=%d spread=%d reticle=%d pass=%d%s%s"),
                    Site().Name,Pixels.W,Pixels.H,Fov(),int32(Competitive()),int32(Reduced()),Pixels.Near,Pixels.Gap,
                    Pixels.Coverage,Pixels.Core,Pixels.Charge,Pixels.Spread,Pixels.Reticle,int32(Pass),*Item,*Travel);
                if(!Pass){
                    UE_LOG(LogTemp,Display,TEXT("GEAR_CLEAR projection item=%s center=%.2f,%.2f gauge=%.2f,%.2f"),
                        Model().Label,Pixels.Center.X,Pixels.Center.Y,Pixels.Gauge.X,Pixels.Gauge.Y);
                    if(Slots.IsEmpty()) return Fail(TEXT("surface, recharge or reticle comparison"));
                    ++Failures;
                }
                if(++Case==(Slots.IsEmpty()?24:Slots.Num()*CasesPerSlot())){
                    if(Failures) Test.AddError(FString::Printf(TEXT("Failed %d rendered gear comparisons. See GEAR_CLEAR pass=0."),Failures));
                    return true;
                }
                Pixels=FReadback{};
                Phase=0;
            }
            Wait=0;
        }
        if(Slot()>=ArenaCatalog::Size){
            ArenaView::Review={P,&Model(),false,Slot()>=CircuitStart};
            P->LocalPulsePeriod=Model().DelayMS*.001f;
        }else if(!Slots.IsEmpty()){
            auto* Gear=P->FindComponentByClass<UArenaGear>();
            if(!Gear || !S->Rules.AllowsSlot(Slot())) return Fail(TEXT("unavailable inventory"));
            if(!Wait && !Phase && Case%CasesPerSlot()==0){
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
            P->bCleanView=Shot()==FReadback::Clean;
            P->NextPulse=Shot()==FReadback::Recovery?(Slot()>=ArenaCatalog::Size?P->LocalPulsePeriod:.67f):0.f;
            if(Motion){
                if(!Drive(*P,*PC,*S)) return Fail(TEXT("motion changed aim"));
            }else P->UpdateViewModel(S,Phase==0?.5f:0.f);
        }
        // When the lighting profile flips, let the new shadow and exposure
        // history settle before measuring a panel only a few pixels across.
        const bool SmallPanel=Slot()>=SwiftSlot;
        const int32 Settle=SmallPanel?(Phase==0?48:16):(Phase==0?16:8);
        if(++Wait<Settle) return false;
        if(const auto* Reason=Check(*P,*PC,*S)) return Fail(Reason);
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("unexpected screenshot request"));
        Pixels.Pending=Shot();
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
       (Mask<=0 || Mask>=(1<<ArenaClearance::ModelCount))){
        AddError(TEXT("Invalid clearance item mask"));
        return false;
    }
    const bool Motion=FParse::Param(FCommandLine::Get(),TEXT("ClearanceMotion"));
    if(Motion && !Mask){AddError(TEXT("Motion sweep requires explicit model slots"));return false;}
    ADD_LATENT_AUTOMATION_COMMAND(ArenaClearance::FRun(*this,*P,S->Layout=="Spillway",Mask,Motion));
    return true;
}
#endif
