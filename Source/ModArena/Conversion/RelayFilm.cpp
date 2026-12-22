#include "RelayFilm.h"

#if WITH_EDITOR
#include "RelayMode.h"
#include "RelayInsignia.h"
#include "RelayWard.h"
#include "../ArenaAnimInstance.h"
#include "../ArenaTeamBots.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace RelayFilm
{
namespace
{
// Each pass starts a fresh match. The class input, support, ally effect and
// cooldown all use the normal game code. The fixture controls only staging.
struct FTake
{
    static constexpr int32 Cut=120,FirstPerson=Cut+18,End=FirstPerson+180;
    int32 Step=-108;
    TWeakObjectPtr<ARelayRunner> Partner;
    TWeakObjectPtr<ACameraActor> Camera;
    FString Folder,Role;
    bool Warden=false,Isolated=false;
    float LastPoseTime=-1.f;
    int32 HeldPoseSteps=0;
    FVector Rear=FVector::ZeroVector;

    void Stop(const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("RELAYFILM failed step=%d reason=%s"),Step,Why);
        FPlatformMisc::RequestExit(false);
    }

    bool Stage(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero)
    {
        FString Id;
        if(!FParse::Value(FCommandLine::Get(),TEXT("RelayTake="),Id) || Id.IsEmpty() || Id.Len()>32) return false;
        for(TCHAR C:Id) if(!FChar::IsDigit(C)) return false;
        if(!FParse::Value(FCommandLine::Get(),TEXT("RelayPass="),Role) ||
           (Role!="Courier" && Role!="Warden" && Role!="Classes")) return false;
        // PreviewRelay uses one shared take folder. Isolated captures use the
        // caller's -UserDir so frames and validation markers stay together.
        Isolated=FParse::Param(FCommandLine::Get(),TEXT("RelayFilmUserDir"));
        Folder=FPaths::ConvertRelativePathToFull(Isolated?FPaths::ProjectSavedDir():
            FPaths::ProjectDir()/TEXT("Saved/RelayFilm")/Id);
        if(Role=="Classes" && !Isolated) return false;
        Warden=Role=="Warden";
        if(!Mode.Fortress || Mode.Match->Layout!="Sunlock" || !Mode.Match->bFromLobby ||
           Mode.Match->Playlist!="CTF" || Mode.Players.Num()!=1 || Mode.Players[0]!=&Hero ||
           !FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots")) || !FApp::CanEverRender()) return false;

        const int32 Team=Warden?1:0;
        Hero.Scorecard()->Team=Team;
        Mode.ResetRunner(&Hero);

        // Use the same bot controller, runner, spawn and role selection as a
        // Relay match. Stage one partner on the Sunwalk instead of a full squad.
        auto* World=Mode.GetWorld();
        auto* Bot=World->SpawnActor<AArenaTeamController>();
        if(!Bot || !Bot->Prepare(10002,Team,TEXT("Rook"))) return false;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Mate=World->SpawnActor<ARelayRunner>(Mode.RunnerClass,Mode.Spawn,FRotator::ZeroRotator,Params);
        if(!Mate) return false;
        Bot->Possess(Mate);
        if(Bot->GetPawn()!=Mate || !Mate->Scorecard() || !Mate->Scorecard()->IsABot()) return false;
        Mate->Slot=2;
        Mate->Scorecard()->RookStyle=Warden?1:0;
        Mode.Players.Add(Mate);
        Mode.ResetRunner(Mate);
        Mate->SelectRole(Warden);
        Partner=Mate;
        auto* Cam=World->SpawnActor<ACameraActor>();
        if(!Cam) return false;
        Camera=Cam;
        auto* Lens=Cam->GetCameraComponent();
        Lens->SetFieldOfView(46.f);
        Lens->bConstrainAspectRatio=false;
        Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
        Lens->PostProcessSettings.MotionBlurAmount=0;
        PC.bAutoManageActiveCameraTarget=false;
        PC.SetViewTarget(Cam);
        PC.GetHUD()->bShowHUD=false;
        return true;
    }

    // Review each support cast and its weapon against an opposing Trooper.
    // Reset the pair between cuts, including the normally shared cooldown.
    void RecordClasses(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Target)
    {
        constexpr int32 Settle=24, Length=90, Period=Settle+Length;
        if(Step<0){ ++Step; return; }
        const int32 Choice=Step/Period, Beat=Step%Period-Settle;
        if(Choice==Relay::Count){
            if(Step%Period==4) FPlatformMisc::RequestExit(false);
            ++Step;
            return;
        }
        if(Beat==-Settle){
            Target.Scorecard()->Team=1;
            Mode.ResetRunner(&Hero);
            Mode.ResetRunner(&Target);
            Hero.SelectRole(Choice);
            if(Hero.RelayRole!=Choice) return Stop(TEXT("role selection"));
            Hero.ReadyAt=0;
            Hero.Grace=Target.Grace=0;
            if(Choice==Relay::Mender) Hero.Health=65;
            Hero.SetActorLocation(FVector(-240,0,451),false,nullptr,ETeleportType::TeleportPhysics);
            Target.SetActorLocationAndRotation(FVector(200,0,451),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
            Target.GetController()->SetControlRotation(FRotator(0,180,0));
            PC.SetViewTarget(&Hero);
            PC.GetHUD()->bShowHUD=true;
        }
        ArenaBotMotion::Update(Target.GetMesh(),Target.GetVelocity(),-FVector::ForwardVector);
        PC.SetControlRotation(FRotator(-5,0,0));
        if(Beat==8) Hero.ServerSupport();
        if(Beat==20 && (Hero.SupportReady() || Hero.Health<100))
            return Stop(TEXT("support cast"));
        // Use the same server action as the crew test. This stages the shots
        // independently of player input, including the charged Kite release.
        const int32 Interval=Choice==Relay::Weaver?5:6;
        const int32 Count=Choice==Relay::Weaver?5:Choice==Relay::Courier || Choice==Relay::Mender?3:1;
        if(Beat>=34 && Beat<34+Interval*Count && (Beat-34)%Interval==0){
            const FVector Start=Hero.GetPawnViewLocation();
            const FVector Aim=(Target.GetActorLocation()-Start).GetSafeNormal();
            if(!Mode.PlayConversionAction(&Hero,false,Start,Aim)) return Stop(TEXT("class fire"));
        }
        if(Beat==Length-1){
            if(Target.Health>=100 || Target.Health<=0) return Stop(TEXT("expected nonlethal hostile hit"));
            UE_LOG(LogTemp,Display,TEXT("RELAYFILM class=%d support=1 target_health=%d"),Choice,int32(Target.Health));
        }
        if(Beat>=0 && Beat%2==0){
            if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("missed class frame"));
            const int32 Index=(Choice*Length+Beat)/2;
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Index),false,false);
        }
        ++Step;
    }

    void Record(ARelayMode& Mode,float Dt)
    {
        auto* World=Mode.GetWorld();
        auto* PC=World->GetFirstPlayerController();
        auto* Hero=PC?Cast<ARelayRunner>(PC->GetPawn()):nullptr;
        if(!Hero || !Hero->Scorecard() || !Cast<ARelayHUD>(PC->GetHUD()) ||
           !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f)) return Stop(TEXT("local Relay HUD or clock"));
        if(Step==-108 && !Stage(Mode,*PC,*Hero)) return Stop(TEXT("Sunlock staging"));
        auto* Mate=Partner.Get();
        auto* Cam=Camera.Get();
        if(!Mate || !Mate->GetController() || !Cam || !Mode.Match || Mode.Match->Winner>=0)
            return Stop(TEXT("lost team or camera"));

        if(Role=="Classes") return RecordClasses(Mode,*PC,*Hero,*Mate);
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Step==-99 || Step==-97) Key(Warden?EKeys::Two:EKeys::One,Step==-99);
        auto* Body=Mate->GetMesh();
        const double Direction=Warden?-1.:1.;
        const FRotator Facing(0,Warden?180.:0.,0);
        const FVector Start=FVector(0,Direction*84.,451);
        if(Step==-83){
            if(!Body || !Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Q3F_Trooper") ||
               Hero->RelayRole!=uint8(Warden) || Mate->RelayRole!=uint8(Warden)) return Stop(TEXT("class or Trooper"));
            Mate->GetController()->SetControlRotation(Facing);
            Mate->SetActorLocationAndRotation(Start,Facing,false,nullptr,ETeleportType::TeleportPhysics);
            Body->SetForcedLOD(1);
            auto* Fill=NewObject<UPointLightComponent>(Cam);
            Fill->SetMobility(EComponentMobility::Movable);
            Fill->SetWorldLocation(Start+FVector(-Direction*175.,-Direction*94.,132));
            Fill->SetLightColor(FLinearColor(1,.89f,.78f));
            Fill->SetAttenuationRadius(410);
            Fill->SetIntensity(1450);
            Fill->SetSourceRadius(65);
            Fill->SetCastShadows(false);
            Fill->RegisterComponent();
        }
        if(Step>=-83 && Step<End){
            ArenaBotMotion::Update(Body,Mate->GetVelocity(),Facing.Vector());
            if(Step>=0 && (!RelayInsignia::Verify(*Mate,true) || !RelayInsignia::Verify(*Hero,false) ||
                Hero->RelayRole!=uint8(Warden) || Mate->RelayRole!=uint8(Warden) || Hero->bMenu || Hero->bCleanView))
                return Stop(TEXT("role visibility"));
        }
        if(Step>=-83 && Step<Cut){
            // Lock the orbit axis once the posed skeleton has settled. Keep the
            // shoulder line steady as the actual idle clip moves underneath it.
            if(Step==-83) Rear=-Facing.Vector();
            if(Step==-40){
                const FVector Left=(Body->GetBoneLocation(TEXT("upperarm_l"))-
                    Body->GetBoneLocation(TEXT("upperarm_r"))).GetSafeNormal2D();
                if(!Left.IsNearlyZero()) Rear=Left^FVector::UpVector;
            }
            const double T=FMath::SmoothStep(0.,1.,FMath::Max(0,Step)/double(Cut-1));
            const double Angle=(Warden?-1.:1.)*(37.-58.*T);
            const FVector Aim=Start+FVector(0,0,43.+6.*T);
            const FVector Eye=Aim+Rear.RotateAngleAxis(Angle,FVector::UpVector)*(246.-48.*T)+FVector(0,0,17.-14.*T);
            Cam->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
            // IsPlaying() only supports single-node assets. The roster uses
            // the locomotion graph, so check that its pose clock advances.
            if(Step>=0){
                const auto* Anim=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
                float PoseTime=0;
                if(!Anim || !Anim->GetActiveClipAndTime(PoseTime) || !FMath::IsFinite(PoseTime))
                    return Stop(TEXT("missing Trooper pose"));
                HeldPoseSteps=PoseTime==LastPoseTime?HeldPoseSteps+1:0;
                if(HeldPoseSteps>=6) return Stop(TEXT("frozen Trooper pose"));
                LastPoseTime=PoseTime;
            }
            if(Step>=0 && (PC->GetViewTarget()!=Cam ||
                World->LineTraceTestByChannel(Eye,Aim,ECC_Visibility,FCollisionQueryParams(NAME_None,false,Mate))))
                return Stop(TEXT("obscured Trooper"));
        }
        if(Step==Cut){
            Hero->SetActorLocation(FVector(-Direction*254.,-Direction*21.,451),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-5.,Facing.Yaw,0.));
            PC->SetViewTarget(Hero);
            PC->GetHUD()->bShowHUD=true;
        }
        if(Step==180 || Step==182) Key(EKeys::E,Step==180);
        if(Step>=208 && Step<249) Mate->AddMovementInput(Facing.Vector(),1.f,true);
        if(Step==224 || Step==263) Key(EKeys::W,Step==224);
        if(Step>=FirstPerson && Step<End){
            if(PC->GetViewTarget()!=Hero || !PC->GetHUD()->bShowHUD || Hero->SettingsTimer>0)
                return Stop(TEXT("missing first-person HUD"));
            if(Step<180 && !Hero->SupportReady()) return Stop(TEXT("ability unavailable"));
            if(Step>=188){
                const float Now=Mode.Match->Elapsed;
                for(const auto* P:{Hero,Mate}){
                    if(Warden?(P->Barrier!=25 || P->BarrierUntil<=Now):P->HasteUntil<=Now)
                        return Stop(TEXT("missing player or teammate effect"));
                }
                if(Hero->ReadyAt<=Now) return Stop(TEXT("missing cooldown"));
                if(!RelayWard::Verify(*Mate,Warden,!Warden) || !RelayWard::Verify(*Hero,false,false))
                    return Stop(TEXT("missing teammate status or leaked owner mark"));
                if(Step==188) UE_LOG(LogTemp,Display,TEXT("RELAYFILM status=%s ally=1 own=0"),
                    Warden?TEXT("barrier"):TEXT("haste"));
            }
        }
        if(Step>=0 && (Step<Cut || Step>=FirstPerson) && Step<End && Step%2==0){
            const int32 Index=(Warden?150:0)+(Step<Cut?Step:Step-(FirstPerson-Cut))/2;
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Index),false,false);
        }
        if(Step==End+3){
            if(Hero->GetActorLocation().X*Direction<0 || Mate->GetActorLocation().X*Direction<180)
                return Stop(TEXT("no bridge movement"));
            // The original PreviewRelay completion marker names the bot Rook.
            const FString Summary=Role+(Isolated?TEXT(" SK_Q3F_Trooper E ally cooldown 150"):TEXT(" Rook E ally cooldown 150"));
            if(!FFileHelper::SaveStringToFile(Summary,*(Folder/(Role+TEXT(".txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                return Stop(TEXT("write completion marker"));
            FPlatformMisc::RequestExit(false);
        }
        ++Step;
    }
};
}

void Tick(ARelayMode& Mode,float Dt)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("RelayFilm")) || Mode.GetNetMode()!=NM_Standalone) return;
    static FTake Take;
    Take.Record(Mode,Dt);
}
}
#endif
