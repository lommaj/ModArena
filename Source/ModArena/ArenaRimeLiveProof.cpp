#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Core/ArenaGameMode.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaRunner.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "ArenaMechanismProof.h"
#include "ArenaTeamBots.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"


// Use the IceFilm firing lane, with the owner's real camera and primary input.
namespace ArenaRimeLive
{
struct FTake
{
    FDelegateHandle Tick;
    TWeakObjectPtr<AArenaRunner> Victim;
    int32 Frame=-1,Fired=INDEX_NONE;
    float Last=-1.f;
    bool Done=false;

    void Stop(const TCHAR* Why=nullptr)
    {
        Done=true;
        if(Why){
            UE_LOG(LogTemp,Error,TEXT("RIME_LIVE failure frame=%d %s"),Frame,Why);
        }else{
            UE_LOG(LogTemp,Display,TEXT("RIME_LIVE complete accepted=1 damage=36 recovered=1 seated=1"));
        }
        FPlatformMisc::RequestExit(false);
    }

    void Record(UWorld* World,ELevelTick,float Dt)
    {
        if(Done || !World || World->WorldType!=EWorldType::Game) return;
        auto* S=World->GetGameState<AArenaState>();
        if(!S || !S->Ready || S->Warmup>0.f) return;
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        auto* PC=World->GetFirstPlayerController();
        auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!Hero || !Mode || !Hero->Scorecard() || !PC->PlayerCameraManager || PC->GetViewTarget()!=Hero ||
           !FApp::CanEverRender() || GUsingNullRHI || World->GetNetMode()!=NM_Standalone ||
           !S->bFromLobby || S->bLobbyOpen || S->Winner>=0 || S->Playlist!="FREEZE" || S->Layout!="Foundry" ||
           !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f) || FScreenshotRequest::IsScreenshotRequested())
            return Stop(TEXT("requires a standalone rendered Foundry freeze round"));
        if(++Frame==0){
            auto* Bot=World->SpawnActor<AArenaTeamController>();
            if(Mode->Players.Num()!=1 || Mode->Players[0]!=Hero || !Bot || !Bot->Prepare(14501,0,TEXT("Frost")))
                return Stop(TEXT("initial roster"));
            Hero->Scorecard()->Team=1;
            Hero->bReduced=Hero->bStableView=Hero->bCleanView=Hero->bMenu=false;
            Hero->EffectsPreset=1;
            Hero->PlayerFov=98.f;
            Last=Hero->LastAccepted;
            Hero->GetCharacterMovement()->StopMovementImmediately();
            Hero->SetActorLocation(FVector(-1310,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Target=World->SpawnActor<AArenaRunner>(Mode->RunnerClass,Mode->Spawn,FRotator::ZeroRotator,Params);
            if(!Target) return Stop(TEXT("opposing runner"));
            Bot->Possess(Target);
            if(Bot->GetPawn()!=Target || !Target->Scorecard()) return Stop(TEXT("possession"));
            Target->Slot=1;
            Mode->Players.Add(Target);
            Mode->ResetRunner(Target);
            Target->Grace=Target->Shield=0;
            Target->SetActorLocationAndRotation(FVector(-470,0,92),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
            Bot->SetControlRotation(FRotator(0,180,0));
            Victim=Target;
        }
        auto* Enemy=Victim.Get();
        if(!Enemy || !Enemy->Scorecard() || Enemy->Scorecard()->Team!=0 || Hero->Scorecard()->Team!=1 ||
           Hero->Health<=0 || Hero->Frozen || Enemy->Frozen) return Stop(TEXT("participants"));
        constexpr int32 Fire=70;
        if(Frame<=Fire) PC->SetControlRotation((Enemy->GetActorLocation()+FVector(0,0,20)-Hero->Eyes->GetComponentLocation()).Rotation());
        if(Frame==Fire || Frame==Fire+3){
            const bool Press=Frame==Fire;
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                Hero->Bindings.Key(EKeys::LeftMouseButton),Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(Hero->LastAccepted!=Last){
            if(Frame<=Fire || Frame>Fire+5 || Fired!=INDEX_NONE || Hero->LastAccepted<=Last ||
               !FMath::IsNearlyEqual(Hero->LocalPulsePeriod,.15f,.0001f)) return Stop(TEXT("shot timing"));
            Last=Hero->LastAccepted;
            Fired=Frame;
        }
        if((Frame>Fire+5 && Fired==INDEX_NONE) || Enemy->Health!=(Fired==INDEX_NONE?100:64))
            return Stop(TEXT("expected exactly one primary hit"));
        const int32 Age=Fired==INDEX_NONE?-1:Frame-Fired;
        if(Age==41) return Stop();
        const TCHAR* Label=Frame==Fire-5?TEXT("Ready"):Age==0?TEXT("Shot"):Age==2?TEXT("Spent"):
            Age==5?TEXT("Refill"):Age==10?TEXT("Recovered"):Age==38?TEXT("Settled"):nullptr;
        const bool Motion=FParse::Param(FCommandLine::Get(),TEXT("RimeMotion"));
        if(Motion && Frame>=Fire-19){
            if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("overlapping capture"));
            const int32 Index=Frame-(Fire-19);
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
                FPaths::ProjectSavedDir()/FString::Printf(TEXT("Frame%04d.png"),Index)),false,false);
            if(Label){
                UE_LOG(LogTemp,Display,TEXT("RIME_LIVE image=%s index=%d"),Label,Index);
            }
        }
        if(!Label) return;
        UStaticMeshComponent *Stock=nullptr,*Fins=nullptr;
        for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Hero)){
            if(!Part->bOnlyOwnerSee || !Part->IsVisible() || Part->bHiddenInGame || !Part->GetStaticMesh()) continue;
            if(Part->ComponentHasTag(TEXT("ArenaCollector"))) Stock=Part;
            if(Part->ComponentHasTag(TEXT("ArenaMechanism"))) Fins=Part;
        }
        if(!Stock || !Fins || Stock->GetAttachParent()!=Fins->GetAttachParent() ||
           Stock->GetStaticMesh()->GetName()!=TEXT("SM_Rime158") || !ArenaMechanismProof::Complete(Stock->GetAttachParent()) ||
           !Stock->WasRecentlyRendered(.12f) || !Fins->WasRecentlyRendered(.12f)) return Stop(TEXT("owner assembly"));
        const int32 Slot=Stock->GetMaterialIndex(TEXT("Ion"));
        auto* Lamp=Slot<0?nullptr:Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Slot));
        const float Charge=Age<0?1.f:FMath::Min(1.f,Age/9.f);
        const float Gain=.18f+2.72f*Charge*Charge;
        const double Slide=Fins->GetRelativeLocation().X;
        if(!Lamp || !Lamp->K2_GetVectorParameterValue(TEXT("Signal")).Equals(FLinearColor(.16827f,.79130f,1.f)*Gain,.01f) ||
           (Age==10 && (Slide> -3. || Slide< -3.801)) || ((Age<0 || Age==38) && FMath::Abs(Slide)>.01))
            return Stop(TEXT("owner recharge or fin travel"));
        const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
        if(!View.bUseFirstPersonParameters) return Stop(TEXT("owner projection"));
        for(int32 Row=0;Row<3;++Row){
            // Centers of the three sloped top inlays in Rime158.py.
            const double X=-1.328+1.453*Row;
            const FVector Point=Stock->GetComponentTransform().TransformPosition(FVector(X-.062,0,4.221+.6*X));
            FVector2D P;
            if(!PC->ProjectWorldLocationToScreen(View.TransformWorldToFirstPerson(Point,false),P) ||
               P.X<646 || P.X>1273 || P.Y<366 || P.Y>713) return Stop(TEXT("missing strip"));
            UE_LOG(LogTemp,Display,TEXT("RIME_LIVE %s row=%d x=%d y=%d gain=%.3f slide=%.3f age=%d"),
                Label,Row,FMath::RoundToInt32(P.X),FMath::RoundToInt32(P.Y),Gain,Slide,Age);
        }
        if(!Motion) FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
            FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s.png"),Label)),false,false);
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("RimeLive")) || !FParse::Param(Args,TEXT("game")) ||
       !FParse::Param(Args,TEXT("RenderOffscreen")) || !FParse::Param(Args,TEXT("NoTeamBots"))) return;
    static FTake Take;
    Take.Tick=FWorldDelegates::OnWorldPostActorTick.AddRaw(&Take,&FTake::Record);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{FWorldDelegates::OnWorldPostActorTick.Remove(Take.Tick);});
});
}
#endif
