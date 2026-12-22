#include "ArenaMode.h"

#if WITH_EDITOR
#include "GoreLab.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// The normal DM tick remains in charge of the bots, damage, scores and pickup.
// Only the local player's input is scripted. Run at 60 simulated Hz, record at 30.
void AArenaMode::ReviewCombat(float Dt)
{
    AArenaRunner* P=Players[0].Get();
    if(Match->Warmup>0) return;
    if(Bots.Num()!=4 || !HealthItem || !P->Scorecard() || !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f)){
        UE_LOG(LogTemp,Error,TEXT("CUES expected four bots, a pickup and a 60 Hz clock"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    const int32 Frame=Stage++;
    const bool Capture=FApp::CanEverRender() && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("CuePreviewFrames");
    if(Frame>=480){
        if(Frame==482){
            if(CueSeen!=63 || P->Scorecard()->Frags<1 || P->Scorecard()->Deaths>0){
                UE_LOG(LogTemp,Error,TEXT("CUES incomplete mask=%d frags=%d deaths=%d x=%.1f"),CueSeen,
                    P->Scorecard()->Frags,P->Scorecard()->Deaths,P->GetActorLocation().X);
            }
            if(Capture){
                const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(CueAudio.GetData()),CueAudio.Num()*2);
                if(!FFileHelper::SaveArrayToFile(Bytes,*(Folder/TEXT("Cues.pcm")))){
                    UE_LOG(LogTemp,Error,TEXT("CUES failed to save cue track"));
                }
            }
            UE_LOG(LogTemp,Display,TEXT("CUES complete mask=%d frames=%d"),CueSeen,Capture?240:0);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }

    const FVector Eye=P->Eyes->GetComponentLocation();
    FRotator Look;
    if(Frame<210){
        Look=(Bots[0]->Body->GetBoneLocation(TEXT("spine_03"))-Eye).Rotation();
        // After one hit move just past the target and miss on the next legal input.
        Look.Yaw+=9.*FMath::Clamp(FMath::Min((Frame-24)/9.,(76-Frame)/22.),0.,1.);
    }else{
        const double T=FMath::Clamp((Frame-210)/55.,0.,1.);
        Look=FRotator(-4.-6.*T,0,0);
        if(P->GetActorLocation().X<0) P->AddMovementInput(FVector::ForwardVector,1,true);
        else if(Frame>380){
            P->AddMovementInput(FVector::RightVector,Frame<425?1:-1,true);
            Look.Yaw=-22.*FMath::Sin((Frame-380)*PI/100.);
        }
    }
    P->GetController()->SetControlRotation(Look);
    if(Frame==33 && (P->Cue!=1 || P->Confirm<=0)){
        UE_LOG(LogTemp,Error,TEXT("CUES expected the first hit to remain active before the 150 ms follow-up"));
    }
    // Finish the tracked bot with normal legal inputs, even if a moving
    // torso shot no longer receives the former bonus damage.
    const bool FollowUp = (Frame==116 || Frame==144 || Frame==172) && !P->Scorecard()->Frags;
    if(Frame==24 || Frame==33 || Frame==88 || FollowUp || Frame==205){
        P->Flash=.085f;
        P->ServerPulse(Frame==205);
    }
    if(Frame==33 && (P->Cue!=8 || P->Confirm!=0)){
        UE_LOG(LogTemp,Error,TEXT("CUES miss conflict cue=%d marker=%.3f"),P->Cue,P->Confirm);
    }
    if(Frame%2==0){
        if(P->CueTime>0 && P->Cue==1 && P->Confirm>0) CueSeen|=1;
        if(P->CueTime>0 && P->Cue==8 && !P->Confirm) CueSeen|=2;
        if(P->FragCue>0 && P->Scorecard()->Frags>0) CueSeen|=4;
        if(P->DamageCue>0 && P->Health<100) CueSeen|=8;
        const FVector Supply=HealthItem->GetComponentLocation();
        if(Match->PickupAvailable && HealthItem->IsVisible() && P->Health<100 &&
            (Supply-Eye).Size()<600 && FVector::DotProduct((Supply-Eye).GetSafeNormal(),Look.Vector())>.93 &&
            !GetWorld()->LineTraceTestByChannel(Eye,Supply,ECC_Visibility,FCollisionQueryParams(NAME_None,false,P))) CueSeen|=16;
        if(P->SupplyCue>0 && !Match->PickupAvailable && !HealthItem->IsVisible()) CueSeen|=32;
        if(Capture) FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frame/2),false,false);
    }
}
#endif
