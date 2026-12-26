#include "ArenaViewModel.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaMode.h"
#include "ArenaMechanismProof.h"
#include "ArenaViewFit.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaStableMotionTest,"ModArena.Gear.StableView",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaStableMotionTest::RunTest(const FString&)
{
    for(const int32 Rate:{30,60,144,1000}) for(const bool Reduced:{false,true})
    for(const double Ratio:{4./3.,16./9.,32./9.}) for(const bool Horizontal:{false,true}){
        const double Fit=ArenaView::ViewFit(Ratio,Horizontal);
        const float Dt=1.f/Rate;
        ArenaView::FViewMotion Motion;
        auto Step=[&](bool Stable,float Yaw,float Z,float Flash=0,float Confirm=0,float Hurt=0,float Recovery=0){
            return Motion.Advance(Dt,Fit,Yaw,1.3f,Z,Z==0,Stable,Reduced,Flash,Confirm,Hurt,Recovery);
        };
        const auto Ready=Step(true,0,0);
        auto Fixed=[&](const ArenaView::FViewPose& P){
            return P.Body.Equals(Ready.Body,1.e-6) && P.Ring.Equals(Ready.Ring,1.e-6) && P.Core.Equals(Ready.Core,1.e-6);
        };
        if(!TestTrue(TEXT("first update mounted without entrance"),Ready.Body.GetLocation().Equals(
            ArenaView::MountPivot+FVector(0,0,-12.25)*Fit,1.e-6) && Ready.Core.GetScale3D().Equals(FVector::OneVector))) return false;
        for(int32 I=0;I<Rate*2;++I){
            const float Z=I<Rate/2?670.f:I<Rate?-840.f:0.f;
            // Include a fresh equipment selection halfway through each sweep.
            if(I==Rate) Motion.Reveal=0;
            const auto P=Step(true,FRotator::NormalizeAxis(630.f*I*Dt),Z,0,0,.32f);
            if(!Fixed(P) || P.Glow!=Ready.Glow){
                AddError(FString::Printf(TEXT("Stable drift at %d Hz, frame %d"),Rate,I));
                return false;
            }
        }
        const auto Spent=Step(true,45,0,0,0,0,.67f);
        const auto Charging=Step(true,45,0,0,0,0,.335f);
        const auto Used=Step(true,45,0,.085f);
        const auto Hit=Step(true,45,0,0,.17f);
        if(!TestTrue(TEXT("feedback is light only"),Fixed(Spent) && Fixed(Charging) && Fixed(Used) && Fixed(Hit) &&
            Spent.Glow<Charging.Glow && Charging.Glow<Ready.Glow && Ready.Glow<Hit.Glow &&
            Hit.Glow<Used.Glow && Used.Glow<Ready.Glow+.6f)) return false;
        const auto Leaving=Motion.Advance(0,Fit,45,0,0,true,false,Reduced,0,0,0,0);
        if(!TestTrue(TEXT("no release jump or stale selection"),Fixed(Leaving) && Motion.Reveal==1 && Motion.Turn==0)) return false;
        const auto Moving=Step(false,-60,670,.085f,.17f,.32f,.67f);
        if(!TestTrue(TEXT("normal movement restored and interrupted immediately"),
            !Fixed(Moving) && Fixed(Step(true,-120,-840)))) return false;
    }
    return true;
}

namespace ArenaStableGear
{
// Only first-person presentation components are compared. The third-person
// rig, its hand attachment and the player's camera have independent purposes.
struct FMount
{
    TMap<UPrimitiveComponent*,FTransform> Parts;
    bool Inspect(AArenaRunner& Pawn,bool Shown,bool Remember=false,bool ExpectMotion=false)
    {
        int32 Count=0,Shells=0,Actions=0,Gloves=0,Supports=0;
        bool Moved=false;
        TInlineComponentArray<UPrimitiveComponent*> All(&Pawn);
        for(auto* Part:All){
            if(!Part->IsAttachedTo(Pawn.Eyes) || Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson) continue;
            if(Part->IsVisible()!=Shown || Part->bHiddenInGame || !Part->IsRegistered() || !Part->bOnlyOwnerSee ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
            if(auto* Shell=Cast<UStaticMeshComponent>(Part)){
                if(!ArenaMechanismProof::Complete(Shell->GetAttachParent())) return false;
                if(Shell->ComponentHasTag(TEXT("ArenaMechanism")) && Shell->GetNumMaterials()==1 &&
                   Shell->GetMaterialIndex(TEXT("Chassis_Pulse158"))==0) ++Actions;
                else if(Shell->ComponentHasTag(TEXT("ArenaCollector")) && Shell->GetStaticMesh() &&
                        Shell->GetStaticMesh()->GetName()==TEXT("SM_Pulse158") && Shell->GetNumMaterials()==2 &&
                        Shell->GetMaterialIndex(TEXT("Chassis_Pulse158"))!=INDEX_NONE &&
                        Shell->GetMaterialIndex(TEXT("Ion"))!=INDEX_NONE) ++Shells;
                else return false;
            }
            if(Part->ComponentHasTag(TEXT("ArenaGrip"))) ++Gloves;
            if(Part->ComponentHasTag(TEXT("ArenaSupportGrip"))) ++Supports;
            const auto& Current=Part->GetRelativeTransform();
            if(Remember) Parts.Add(Part,Current);
            const auto* Reference=Parts.Find(Part);
            if(!Reference) return false;
            if(!Current.Equals(*Reference,1.e-5)) Moved=true;
            ++Count;
        }
        // Three presentation parents, a receiver and action, and both hands.
        return Count==7 && Shells==1 && Actions==1 && Gloves==1 && Supports==1 && Moved==ExpectMotion;
    }
};

// One synchronous swap in an isolated practice world. Neither runner enters
// the rules update while the temporary follow target exists.
static bool Follow(AArenaRunner& Viewer,APlayerController& PC,AArenaState& S,FMount& Own)
{
    auto* World=Viewer.GetWorld();
    auto* Focus=World->SpawnActor<AArenaRunner>(FVector(0,0,600),FRotator::ZeroRotator);
    if(!Focus) return false;
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!Card){ Focus->Destroy(); return false; }
    Focus->SetPlayerState(Card);
    FMount Remote;
    bool Ok=false;
    {
        TGuardValue<int32> Health(Viewer.Health,0);
        TGuardValue<TObjectPtr<AArenaRunner>> Target(Viewer.RespawnFocus,Focus);
        TGuardValue<bool> Preference(Viewer.bStableView,true);
        Viewer.UpdateRespawnView(&PC,&S);
        Viewer.UpdateViewModel(&S,.016f);
        Focus->bStableView=false;
        Focus->UpdateViewModel(&S,.016f);
        Ok=PC.GetViewTarget()==Focus && Own.Inspect(Viewer,false) && Remote.Inspect(*Focus,true,true);
        Focus->GetCharacterMovement()->Velocity=FVector(600,0,700);
        Focus->Flash=.085f;
        Focus->NextPulse=.67f;
        Focus->UpdateViewModel(&S,.15f);
        Ok=Ok && Remote.Inspect(*Focus,true);
        // A followed pawn with the opposite preference cannot override us.
        Viewer.bStableView=false;
        Focus->bStableView=true;
        Focus->UpdateViewModel(&S,.15f);
        Ok=Ok && Remote.Inspect(*Focus,true,false,true);
        Viewer.bStableView=true;
        Focus->UpdateViewModel(&S,.016f);
        Ok=Ok && Remote.Inspect(*Focus,true);
    }
    Viewer.UpdateRespawnView(&PC,&S);
    Focus->UpdateViewModel(&S,.016f);
    Viewer.UpdateViewModel(&S,.016f);
    Ok=Ok && PC.GetViewTarget()==&Viewer && Remote.Inspect(*Focus,false) && Own.Inspect(Viewer,true);
    Focus->SetPlayerState(nullptr);
    Focus->Destroy();
    Card->Destroy();
    return Ok;
}

class FFrames final : public IAutomationLatentCommand
{
    enum EShot { Ready,Driven,Charging,Clean,Restored,Normal,Total };
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Player;
    FDelegateHandle Capture;
    FMount Mount;
    TArray<FColor> Images[Total];
    int32 Stage=0,Wait=0;
    bool Pending=false,BadSize=false;

    void Receive(int32 W,int32 H,const TArray<FColor>& Pixels)
    {
        if(!Pending) return;
        BadSize=W!=960 || H!=540 || Pixels.Num()!=W*H;
        if(!BadSize) Images[Stage]=Pixels;
        Pending=false;
    }
    bool Fail(const TCHAR* Why)
    {
        Test.AddError(FString::Printf(TEXT("Stable equipment stage %d: %s"),Stage,Why));
        return true;
    }
    bool Compare()
    {
        auto Diff=[](FColor A,FColor B){
            return FMath::Max3(FMath::Abs(A.R-B.R),FMath::Abs(A.G-B.G),FMath::Abs(A.B-B.B));
        };
        int32 Area=0,Drift=0,Restore=0,Recharge=0,Motion=0,Reticle=0;
        for(int32 Y=256;Y<540;++Y) for(int32 X=466;X<960;++X){
            const int32 I=960*Y+X;
            const auto A=Images[Ready][I];
            if(Diff(A,Images[Clean][I])<32) continue;
            if(X<=494 && Y<=284) ++Reticle;
            ++Area;
            if(Diff(A,Images[Driven][I])>=32) ++Drift;
            if(Diff(A,Images[Restored][I])>=32) ++Restore;
            if(Diff(A,Images[Charging][I])>=16) ++Recharge;
            if(Diff(A,Images[Normal][I])>=32) ++Motion;
        }
        const bool Pass=Area>=3000 && Reticle<=25 && Drift*20<Area && Restore*20<Area &&
            Recharge>=80 && Motion>=300 && Motion>3*Drift;
        UE_LOG(LogTemp,Display,TEXT("STABLE_GEAR frames=6 follow=1 aim=1 area=%d drift=%d restored=%d recharge=%d motion=%d reticle=%d pass=%d"),
            Area,Drift,Restore,Recharge,Motion,Reticle,int32(Pass));
        return Pass?true:Fail(TEXT("rendered silhouette, charge cue or motion control"));
    }
public:
    FFrames(FAutomationTestBase& In,AArenaRunner& P):Test(In),Player(&P){}
    ~FFrames() override
    {
        if(Capture.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
    }
    bool Update() override
    {
        auto* P=Player.Get();
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        auto* S=P && P->GetWorld()?P->GetWorld()->GetGameState<AArenaState>():nullptr;
        if(!S || !PC || !PC->GetHUD() || !PC->PlayerCameraManager || !P->Eyes || !S->Ready ||
            !S->FreeRun || PC->GetViewTarget()!=P) return Fail(TEXT("lost practice camera"));
        if(Pending) return false;
        if(BadSize) return Fail(TEXT("expected 960x540"));
        if(!Images[Stage].IsEmpty()){
            if(++Stage==Total) return Compare();
            Wait=0;
        }
        if(!Capture.IsValid()){
            Capture=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FFrames::Receive);
            PC->GetHUD()->bShowHUD=false;
            P->SetActorTickEnabled(false);
            P->SetActorLocationAndRotation(FVector(2172.5,0,90),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            P->GetCharacterMovement()->StopMovementImmediately();
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->PlayerFov=106;
            P->Eyes->SetFieldOfView(106);
            P->bCleanView=false;
            P->bStableView=true;
            P->bReduced=false;
            P->EffectsPreset=1;
            P->UpdateViewModel(S,0);
            if(!Mount.Inspect(*P,true,true) || !Follow(*P,*PC,*S,Mount)) return Fail(TEXT("follow preference, visibility or restoration"));
        }
        if(!Wait){
            P->bStableView=Stage!=Normal;
            P->bCleanView=Stage==Clean;
            const bool Drive=Stage==Driven || Stage==Normal;
            auto* Move=P->GetCharacterMovement();
            TGuardValue<FVector> Speed(Move->Velocity,Drive?FVector(720,400,800):FVector::ZeroVector);
            TGuardValue<TEnumAsByte<EMovementMode>> Ground(Move->MovementMode,Drive?MOVE_Falling:MOVE_Walking);
            TGuardValue<float> Cooldown(P->NextPulse,Stage==Charging?.67f:0.f);
            TGuardValue<float> Hurt(P->Hurt,Drive?.32f:0.f);
            const FRotator Aim=PC->GetControlRotation();
            if(Drive) PC->SetControlRotation(FRotator(0,70,0));
            const FRotator Requested=PC->GetControlRotation();
            const auto Eye=P->Eyes->GetRelativeTransform();
            P->UpdateViewModel(S,Stage==Restored?0.f:.18f);
            const bool Kept=Requested.Equals(PC->GetControlRotation(),1.e-6) &&
                Eye.Equals(P->Eyes->GetRelativeTransform(),1.e-6) && P->Eyes->FieldOfView==106.f;
            PC->SetControlRotation(Aim);
            if(!Kept || !Mount.Inspect(*P,Stage!=Clean,false,Stage==Normal)) return Fail(TEXT("pose or control rotation"));
        }
        if(++Wait<(Stage==Ready?32:16)) return false;
        const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
        if(!View.bUseFirstPersonParameters || !View.Rotation.Equals(FRotator::ZeroRotator,.01) ||
            !View.Location.Equals(P->Eyes->GetComponentLocation(),.2) || FMath::Abs(View.FOV-106.f)>.1f)
            return Fail(TEXT("world camera changed"));
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("unexpected screenshot request"));
        Pending=true;
        FScreenshotRequest::RequestScreenshot(false);
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaStableFrameTest,"ModArena.Gear.StableFrames",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaStableFrameTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("StableGearProof"))){
        AddInfo(TEXT("Requires the isolated -StableGearProof rendered practice process"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone)
            World=Context.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* S=World?World->GetGameState<AArenaState>():nullptr;
    if(!P || !S || !S->FreeRun || !S->bFromLobby || S->Layout!="PumpHouse" || S->Playlist!="DM" ||
       !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){
        AddError(TEXT("Expected standalone offscreen Pump House DM practice"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaStableGear::FFrames(*this,*P));
    return true;
}
#endif
