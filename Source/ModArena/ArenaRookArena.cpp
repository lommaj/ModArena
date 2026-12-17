#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCrest.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "LabRigProfile.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ArenaRookArena
{
constexpr int32 Width=1280,Height=720;
constexpr int32 Samples[]={10,25,40};

#include "ArenaRookShape.inl"

struct FChest
{
    FIntRect Rect;
    TArray<int8> Hues;
    int32 Good=0,Other=0;

    bool Project(APlayerController& PC,USkeletalMeshComponent& Body)
    {
        const FVector Center=Body.GetBoneLocation(TEXT("spine_03"))+FVector(0,0,4);
        const FVector Extent(0,19,16);
        FVector2D A,B;
        if(!PC.ProjectWorldLocationToScreen(Center+Extent,A) || !PC.ProjectWorldLocationToScreen(Center-Extent,B)) return false;
        Rect=FIntRect(FMath::RoundToInt(A.X),FMath::RoundToInt(A.Y),FMath::RoundToInt(B.X),FMath::RoundToInt(B.Y));
        return Rect.Min.X>0 && Rect.Min.Y>0 && Rect.Max.X<Width && Rect.Max.Y<Height &&
            Rect.Width()>=18 && Rect.Height()>=16 && Rect.Width()<64 && Rect.Height()<64;
    }

    void Measure(const TArray<FColor>& Pixels,int32 Team)
    {
        Hues.Reset();
        Good=Other=0;
        for(int32 Y=Rect.Min.Y;Y<Rect.Max.Y;++Y) for(int32 X=Rect.Min.X;X<Rect.Max.X;++X){
            const FColor C=Pixels[Y*Width+X];
            const int8 Hue=C.R>=48 && C.R-C.B>=20 && C.R-C.G>=8?1:
                C.B>=48 && C.B-C.R>=20 && C.B-C.G>=6?-1:0;
            Hues.Add(Hue);
            if(Hue==(Team?-1:1)) ++Good;
            else if(Hue) ++Other;
        }
    }
};

class FRun final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Player;
    TWeakObjectPtr<USkeletalMeshComponent> Bodies[2];
    FDelegateHandle Capture;
    FChest Before[2][3],Current[2];
    TUniquePtr<FShapeSeries> Shapes;
    FVector FirstFoot[2];
    double Swing[2]={};
    int32 Pass=0,Frame=-24,Sample=0,Failures=0;
    bool Pending=false,Received=false,BadSize=false;

    int32 PerPreset() const {return Shapes?6:8;}
    int32 Angle() const {return Shapes?(Pass/2)%3:0;}
    int32 Facing() const {return Angle()==1?180:Angle()==2?(Pass<6?90:-90):0;}

    bool Fail(const TCHAR* Reason)
    {
        Test.AddError(FString::Printf(TEXT("Rook arena pass %d frame %d: %s"),Pass,Frame,Reason));
        return true;
    }

    void Receive(int32 W,int32 H,const TArray<FColor>& Pixels)
    {
        if(!Pending) return;
        Pending=false;
        BadSize=W!=Width || H!=Height || Pixels.Num()!=Width*Height;
        if(BadSize) return;
        for(int32 Lane=0;Lane<2;++Lane){
            if(Shapes) Shapes->Patch[Lane].Measure(Pixels);
            else Current[Lane].Measure(Pixels,Lane^(Pass&1));
        }
        if(Shapes && !(Pass&1) && FParse::Param(FCommandLine::Get(),TEXT("RookReel")))
            Shapes->Crop(Pixels);
        Received=true;
    }

    bool Open(AArenaRunner& P,APlayerController& PC,AArenaState& S)
    {
        auto* Template=LoadObject<USkeletalMesh>(nullptr,RelayRig::Primary);
        if(!Template || !P.Eyes || !PC.GetHUD() || PC.GetViewTarget()!=&P) return false;
        // Keep the normal player camera, post processing and all map lighting.
        // The practice process exits after this single test.
        PC.GetHUD()->bShowHUD=false;
        P.SetActorTickEnabled(false);
        P.bCleanView=true;
        P.UpdateViewModel(&S,.5f);
        P.PlayerFov=90;
        P.Eyes->SetFieldOfView(90);
        const FRotator Look(0,180,0);
        P.SetActorLocationAndRotation(FVector(610,0,90),Look,false,nullptr,ETeleportType::TeleportPhysics);
        P.GetCharacterMovement()->StopMovementImmediately();
        PC.SetControlRotation(Look);
        for(auto& Item:Bodies){
            auto* Actor=P.GetWorld()->SpawnActor<AActor>();
            if(!Actor) return false;
            auto* Body=NewObject<USkeletalMeshComponent>(Actor,NAME_None,RF_Transient);
            Actor->SetRootComponent(Body);
            Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Body->SetGenerateOverlapEvents(false);
            Body->SetCanEverAffectNavigation(false);
            Body->SetSkeletalMesh(Template);
            Body->SetWorldRotation(FRotator(0,-90,0));
            Body->RegisterComponent();
            Item=Body;
        }
        Capture=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FRun::Receive);
        return Capture.IsValid();
    }

    bool Dress()
    {
        if(Pass%PerPreset()==0) AArenaRunner::ApplyGraphics(Pass>=PerPreset());
        auto* Run=LoadObject<UAnimSequence>(nullptr,RelayRig::Clips[1].Path);
        if(!Run || Run->GetPlayLength()<=0) return false;
        for(int32 Lane=0;Lane<2;++Lane){
            auto* Body=Bodies[Lane].Get();
            if(Shapes) Body->SetWorldRotation(FRotator(0,Facing()-90,0));
            ArenaOpponent::Dress(Body,Shapes?Lane+2*(Pass/6):(Pass/2)%4,Lane^(Pass&1));
            if(!Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Rook") ||
               Body->GetBoneIndex(TEXT("spine_03"))<0 || Body->GetBoneIndex(TEXT("foot_r"))<0 ||
               Body->GetMaterialIndex(TEXT("Jacket"))<0) return false;
            ArenaBotMotion::Update(Body,FVector(425,0,0),FVector::ForwardVector);
            auto* Node=Body->GetSingleNodeInstance();
            if(!Node || Node->GetCurrentAsset()!=Run) return false;
            // Sample the same jog trajectory on both passes, independent
            // of streaming hitches or the duration of a viewport readback.
            Body->SetComponentTickEnabled(false);
            Body->SetPlayRate(0);
            Swing[Lane]=0;
        }
        return true;
    }

    void Advance()
    {
        const double Time=FMath::Max(0,Frame)/60.;
        for(int32 Lane=0;Lane<2;++Lane){
            auto* Body=Bodies[Lane].Get();
            FVector Position(-445+425*Time,Lane?117:-117,1);
            if(Shapes){
                Position=FVector(-410+425*Time,Lane?160:-160,1);
                if(Angle()==1) Position.X=-80-425*Time;
                if(Angle()==2) Position=FVector(-205,(Lane?130:-130)+(425*Time-142)*(Pass<6?1:-1),1);
            }
            Body->SetWorldLocation(Position);
            Body->SetPosition(FMath::Fmod(float(Time),Body->GetSingleNodeInstance()->GetLength()),false);
            Body->TickAnimation(0,false);
            Body->RefreshBoneTransforms();
            const FVector Foot=Body->GetBoneLocation(TEXT("foot_r"))-Body->GetComponentLocation();
            if(Frame<=0) FirstFoot[Lane]=Foot;
            else Swing[Lane]=FMath::Max(Swing[Lane],FVector::Dist(Foot,FirstFoot[Lane]));
        }
    }

    bool Compare(const FString& Layout)
    {
        auto Value=[](const TCHAR* Name){
            auto* C=IConsoleManager::Get().FindConsoleVariable(Name);
            return C?C->GetInt():-1;
        };
        const int32 GI=Value(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"));
        const int32 Reflections=Value(TEXT("r.Lumen.Reflections.DownsampleFactor"));
        const int32 Shadows=Value(TEXT("r.ShadowQuality"));
        if(GI<=0 || Reflections<=0 || Shadows<0 || (GI==32 && Reflections==2 && Shadows==2)!=(Pass>=PerPreset())) return false;
        if(Shapes){
            if(!Shapes->Compare(Layout,Pass,Sample,Frame)) ++Failures;
            return true;
        }
        for(int32 Lane=0;Lane<2;++Lane){
            auto& A=Before[Lane][Sample];
            auto& B=Current[Lane];
            if(!(Pass&1)){ A=B; continue; }
            if(A.Rect!=B.Rect || A.Hues.Num()!=B.Hues.Num()) return false;
            const auto& Red=Lane?B:A;
            const auto& Blue=Lane?A:B;
            const int32 Pixels=A.Hues.Num();
            int32 Paired=0;
            for(int32 I=0;I<Pixels;++I) if(Red.Hues[I]==1 && Blue.Hues[I]==-1) ++Paired;
            const bool Ok=Red.Good*8>=Pixels && Blue.Good*8>=Pixels &&
                Red.Good>2*Red.Other && Blue.Good>2*Blue.Other && Paired*16>=Pixels;
            UE_LOG(LogTemp,Display,TEXT("ROOK_ARENA map=%s style=%d competitive=%d lane=%d frame=%d x=%d y=%d w=%d h=%d red=%d redOther=%d blue=%d blueOther=%d paired=%d gi=%d reflections=%d shadows=%d pass=%d"),
                *Layout,(Pass/2)%4,int32(Pass>=8),Lane,Frame,A.Rect.Min.X,A.Rect.Min.Y,A.Rect.Width(),A.Rect.Height(),
                Red.Good,Red.Other,Blue.Good,Blue.Other,Paired,GI,Reflections,Shadows,int32(Ok));
            if(!Ok) ++Failures;
        }
        return true;
    }

public:
    FRun(FAutomationTestBase& In,AArenaRunner& P):Test(In),Player(&P)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("RookShape"))) Shapes=MakeUnique<FShapeSeries>();
    }
    ~FRun() override
    {
        if(Capture.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
        for(auto& Item:Bodies) if(auto* Body=Item.Get()) if(auto* Owner=Body->GetOwner()) Owner->Destroy();
        if(auto* P=Player.Get()) AArenaRunner::ApplyGraphics(P->bCompetitive);
    }
    bool Update() override
    {
        auto* P=Player.Get();
        auto* S=P && P->GetWorld()?P->GetWorld()->GetGameState<AArenaState>():nullptr;
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        if(!PC || !S || !S->Ready || !S->FreeRun || S->Winner>=0) return Fail(TEXT("practice unavailable"));
        if(!Capture.IsValid() && !Open(*P,*PC,*S)) return Fail(TEXT("camera or actors"));
        if(Pending) return false;
        if(BadSize || PC->GetViewTarget()!=P || !Bodies[0].IsValid() || !Bodies[1].IsValid()) return Fail(TEXT("lost viewport or subject"));
        if(Received){
            Received=false;
            if(!Compare(S->Layout)) return Fail(TEXT("preset or mismatched projected chest"));
            ++Sample;
            if(Sample==3){
                const double Movement=FMath::Min(Swing[0],Swing[1]);
                UE_LOG(LogTemp,Display,TEXT("ROOK_JOG map=%s run=%d footCM=%.1f"),*S->Layout,Pass,Movement);
                if(Movement<10) return Fail(TEXT("missing jog pose movement"));
                if(++Pass==2*PerPreset()){
                    if(Failures) Test.AddError(FString::Printf(TEXT("%d failed %s comparisons"),Failures,
                        Shapes?TEXT("ROOK_SHAPE"):TEXT("ROOK_ARENA")));
                    else if(Shapes && FParse::Param(FCommandLine::Get(),TEXT("RookReel")) && !Shapes->Save())
                        return Fail(TEXT("unable to write local preview"));
                    return true;
                }
                Sample=0;
                Frame=-24;
            }else ++Frame;
        }
        if(Frame==-24 && !Dress()) return Fail(TEXT("Rook mesh or jog fallback"));
        Advance();
        if(Frame!=Samples[Sample]){ ++Frame; return false; }
        for(int32 Lane=0;Lane<2;++Lane){
            if(Shapes){
                using EPanel=ArenaCrest::EPanel;
                const EPanel Panel=Angle()==0?EPanel::Chest:Angle()==1?EPanel::Back:Pass<6?EPanel::Left:EPanel::Right;
                if(!Shapes->Patch[Lane].Project(*PC,*Bodies[Lane].Get(),Panel)) return Fail(TEXT("crest projection lost"));
            }else if(!Current[Lane].Project(*PC,*Bodies[Lane].Get())) return Fail(TEXT("chest projection out of bounds"));
        }
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("unexpected screenshot request"));
        Pending=true;
        FScreenshotRequest::RequestScreenshot(false);
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRookArenaTest,"ModArena.Cast.RookArena",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaRookArenaTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("RookArena"))){
        AddInfo(TEXT("Standalone fixture only. Run Tools/TestRookArena.ps1"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone) World=Context.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* S=World?World->GetGameState<AArenaState>():nullptr;
    if(!P || !S || !S->bFromLobby || !S->FreeRun || (S->Layout!="PumpHouse" && S->Layout!="Spillway") ||
       !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){
        AddError(TEXT("Expected isolated offscreen Pump House or Spillway practice"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaRookArena::FRun(*this,*P));
    return true;
}
#endif
