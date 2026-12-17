#include "ArenaMode.h"

#if WITH_EDITOR
#include "ArenaTeamBots.h"
#include "GoreLab.h"
#include "EngineUtils.h"
namespace ArenaIce { bool WritePop(const FString& Path,int32 Seed); }
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace ArenaIceFilm
{
// Staged participants and camera only. Contact, immobilization, visibility,
// ally proximity, the three-second thaw and return to movement use game code.
struct FTake
{
    FDelegateHandle Tick;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<AArenaRunner> Target,Partner;
    FString Folder;
    int32 Step=-100,PeakThaw=0,Thawed=0;
    bool Done=false;
    static constexpr int32 Contact=60,Approach=115,End=540;
    FVector Returned=FVector::ZeroVector;

    void Stop(const TCHAR* Error=nullptr)
    {
        Done=true;
        if(Error) UE_LOG(LogTemp,Error,TEXT("ICEFILM failed step=%d peak=%d thaw=%d reason=%s"),Step,PeakThaw,Thawed,Error);
        FPlatformMisc::RequestExit(false);
    }

    AArenaRunner* Add(AArenaMode& Mode,int32 Id,int32 Team)
    {
        auto* World=Mode.GetWorld();
        auto* Bot=World->SpawnActor<AArenaTeamController>();
        if(!Bot || !Bot->Prepare(10000+Id,Team,Id==1?TEXT("Frost"):TEXT("Rescue"))) return nullptr;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* P=World->SpawnActor<AArenaRunner>(Mode.RunnerClass,Mode.Spawn,FRotator::ZeroRotator,Params);
        if(!P) return nullptr;
        Bot->Possess(P);
        if(Bot->GetPawn()!=P || !P->Scorecard() || !P->Scorecard()->IsABot()) return nullptr;
        P->Slot=Id;
        P->Scorecard()->RookStyle=Id;
        Mode.Players.Add(P);
        Mode.Record(TEXT("participant.join"),P,Team);
        Mode.ResetRunner(P);
        const FRotator Face(0,Id==1?180.:-90.,0);
        Bot->SetControlRotation(Face);
        P->SetActorLocationAndRotation({-470.,Id==1?0.:420.,92.},Face,false,nullptr,ETeleportType::TeleportPhysics);
        return P;
    }

    bool Stage(AArenaMode& Mode,APlayerController& PC,AArenaRunner& Hero)
    {
        FString Id;
        if(!FParse::Value(FCommandLine::Get(),TEXT("IceTake="),Id) || Id.IsEmpty() || Id.Len()>32) return false;
        for(TCHAR C:Id) if(!FChar::IsDigit(C)) return false;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/IceFilm")/Id);
        if(!PC.GetHUD() || Mode.Players.Num()!=1 || !Hero.Scorecard() || Mode.Players[0]!=&Hero) return false;
        const int32 Team=Mode.Match->BeamGame()?1:0;
        Hero.Scorecard()->Team=1-Team;
        Hero.SetActorLocation({-1310,0,92},false,nullptr,ETeleportType::TeleportPhysics);
        Target=Add(Mode,1,Team);
        Partner=Add(Mode,2,Team);
        auto* Cam=Mode.GetWorld()->SpawnActor<ACameraActor>();
        if(!Cam || !Target.IsValid() || !Partner.IsValid()) return false;
        Camera=Cam;
        auto* Lens=Cam->GetCameraComponent();
        Lens->SetFieldOfView(49.f);
        Lens->bConstrainAspectRatio=false;
        Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
        Lens->PostProcessSettings.MotionBlurAmount=0;
        PC.bAutoManageActiveCameraTarget=false;
        PC.SetViewTarget(Cam);
        PC.GetHUD()->bShowHUD=false;
        return true;
    }

    bool Check(AArenaRunner& P)
    {
        const auto* Body=P.GetMesh();
        if(!Body || !Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Rook") ||
           !Body->IsVisible() || P.IsHidden() || bool(Body->bPauseAnims)!=P.Frozen || P.Frost.Num()!=9) return false;
        for(const auto& C:P.Frost){
            if(!IsValid(C.Get()) || !C->IsRegistered() || C->GetOwner()!=&P || C->GetAttachParent()!=P.GetRootComponent() ||
               C->IsVisible()!=(P.Frozen && !P.IceBroken) || C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               !C->GetMaterial(0) || C->GetMaterial(0)->GetBlendMode()!=BLEND_Translucent) return false;
        }
        auto* Core=P.Frost[0].Get();
        const FVector Extent=Core->Bounds.BoxExtent;
        if(Extent.X<61 || Extent.Y<61 || Extent.Z<95) return false;
        int32 Count=0;
        for(USceneComponent* C:Core->GetAttachChildren()){
            auto* Detail=Cast<UProceduralMeshComponent>(C);
            if(!Detail || !Detail->ComponentHasTag(TEXT("IceDetail"))) continue;
            if(!Detail->IsRegistered() || Detail->IsVisible()!=(P.Frozen && !P.IceBroken) || Detail->GetOwner()!=&P ||
               Detail->GetNumSections()!=2 || Detail->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               !Detail->bOwnerNoSee) return false;
            ++Count;
        }
        return Count==1;
    }

    void Direct(UWorld* World,ELevelTick,float Dt)
    {
        if(Done || !World || World->WorldType!=EWorldType::Game) return;
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        auto* S=World->GetGameState<AArenaState>();
        if(!Mode || !S || !S->Ready || S->Warmup>0) return;
        auto* PC=World->GetFirstPlayerController();
        auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(Mode->GetNetMode()!=NM_Standalone || !S->FreezeGame() || S->Layout!="Foundry" || S->Winner>=0 ||
            !Hero || !S->bFromLobby || S->bLobbyOpen || !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f))
            return Stop(TEXT("match or fixed clock"));
        if(Step==-100 && !Stage(*Mode,*PC,*Hero)) return Stop(TEXT("staging"));
        auto* P=Target.Get();
        auto* Ally=Partner.Get();
        auto* Cam=Camera.Get();
        if(!P || !Ally || !Cam || PC->GetViewTarget()!=Cam) return Stop(TEXT("participants or camera"));
        const FVector Center(-470,0,102);
        const double T=FMath::SmoothStep(0.,double(End),double(Step));
        const double Follow=FMath::SmoothStep(166.,258.,double(Step));
        const double Angle=FMath::DegreesToRadians(36.-60.*T);
        const double Open=FMath::SmoothStep(252.,318.,double(Step));
        const double Distance=580.-50.*FMath::Sin(T*PI)+55.*Follow+Open*180.;
        const FVector Focus=Center+FVector(0,Follow*60.,0);
        const FVector Eye=Focus+FVector(-Distance*FMath::Cos(Angle),Distance*FMath::Sin(Angle),42.+53.*T);
        const double Landing=Thawed?FMath::SmoothStep(9.,108.,double(Step-Thawed)):0.;
        if(Thawed && Step>=Thawed+138){
            // Cut to the live pawn at the server-selected team start.
            const FVector Aim=P->GetActorLocation()+FVector(0,0,5);
            const FVector Inward=(-Aim).GetSafeNormal2D();
            const FVector ReturnEye=Aim+Inward*425.+FVector(0,0,146);
            Cam->SetActorLocationAndRotation(ReturnEye,(Aim-ReturnEye).Rotation());
        }else{
            const FVector Over=Eye+FVector(220,0,420)*Landing;
            const FVector Aim=Focus-FVector(0,22,81)*Landing;
            Cam->SetActorLocationAndRotation(Over,(Aim-Over).Rotation());
        }
        if(Step==Contact){
            if(P->Frozen || P->ProtectedNow() || !P->Frost.IsEmpty()) return Stop(TEXT("unexpected start state"));
            PC->SetControlRotation((P->GetActorLocation()+FVector(0,0,16)-Hero->Eyes->GetComponentLocation()).Rotation());
            for(int I=0;I<(S->BeamGame()?1:3);++I) Mode->Pulse(Hero,false);
            if(!P->Frozen) return Stop(TEXT("contact"));
        }
        if(Step==180){
            PC->SetControlRotation((P->GetActorLocation()-Hero->Eyes->GetComponentLocation()).Rotation());
            Mode->Pulse(Hero,false);
            if(!P->Frozen || P->LocalShatters) return Stop(TEXT("enemy shot broke ice"));
        }
        if(Thawed && Step==Thawed+6){
            int32 Moving=0;
            for(TActorIterator<AActor> It(World);It;++It) if(It->ActorHasTag(TEXT("IceBurst"))){
                TInlineComponentArray<UProceduralMeshComponent*> Parts(*It);
                for(auto* Part:Parts) if(Part->IsSimulatingPhysics() && Part->GetPhysicsLinearVelocity().Size()>80.)
                    ++Moving;
            }
            if(Moving<25) return Stop(TEXT("missing moving ice"));
        }
        if(Step>=Contact){
            if(!Check(*P)) return Stop(TEXT("Rook pose, ice, material, ownership or cleanup"));
            if(P->Frozen){
                if(Thawed) return Stop(TEXT("unexpected refreeze"));
                PeakThaw=FMath::Max(PeakThaw,int32(P->Thaw));
            }else if(!Thawed){
                if(PeakThaw<95 || P->Thaw!=0 || P->Health!=100 || Step<Approach+179 ||
                   P->GetCharacterMovement()->MovementMode==MOVE_None) return Stop(TEXT("invalid thaw"));
                auto* Rig=P->LastIceRig.Get();
                if(!Rig || Rig->Flying.Num()<5 || Rig->SoftPieces.Num()<14 || P->LocalShatters!=1)
                    return Stop(TEXT("missing thaw shatter or dismemberment"));
                if(!ArenaIce::WritePop(Folder/TEXT("Break.wav"),P->LastIceSeed)) return Stop(TEXT("missing audio"));
                Returned=P->GetActorLocation();
                if(FVector::Dist2D(Returned,Center)<500. || (P->Scorecard()->Team==1)!=(Returned.X>0) ||
                   FVector::Dist2D(Rig->Origin,Center)>55.) return Stop(TEXT("burst and spawn positions"));
                Thawed=Step;
            }
        }
        if(Step>=Approach){
            if(Ally->GetActorLocation().Y>146.) Ally->AddMovementInput(FVector(0,-1,0),1.f,true);
            else Ally->GetCharacterMovement()->StopMovementImmediately();
        }
        if(Thawed && Step>=Thawed+151 && Step<Thawed+165)
            P->AddMovementInput((-Returned).GetSafeNormal2D(),1.f,true);
        // The fixture owns these bot controllers outside the normal AI roster.
        // Route their movement through the same locomotion clip selector.
        for(auto* Runner:{P,Ally}) if(!Runner->Frozen)
            ArenaBotMotion::Update(Runner->GetMesh(),Runner->GetVelocity(),Runner->GetActorForwardVector());
        if(Step>=0 && Step<End && Step%2==0){
            if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("concurrent capture"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Step/2),false,false);
        }
        if(Step==End+3){
            if(!Thawed || FVector::Dist2D(P->GetActorLocation(),Returned)<20.) return Stop(TEXT("missing thaw or movement"));
            auto* Rig=P->LastIceRig.Get();
            auto* Marks=Hero->ArenaStains.Get();
            if(!Rig || !Rig->GibBloodHits || Rig->LimbBloodHits<=Rig->GibBloodHits || !Rig->SoftBloodHits ||
               !Marks || Marks->Stains.IsEmpty() || Marks->Stains.Num()>AImpactRig::StainLimit){
                UE_LOG(LogTemp,Error,TEXT("ICEFILM rigid=%d gibs=%d soft=%d marks=%d"),Rig?Rig->LimbBloodHits:0,
                    Rig?Rig->GibBloodHits:0,Rig?Rig->SoftBloodHits:0,Marks?Marks->Stains.Num():0);
                return Stop(TEXT("missing blood at rigid or soft impact"));
            }
            if(P->LocalShatters!=1 || P->IceBroken || P->GetMesh()->bHiddenInGame)
                return Stop(TEXT("broken player did not recover"));
            FString Result=FString::Printf(TEXT("%s Foundry frames=270 panels=9 thaw=%d peak=%d resumed=1"),
                *S->Playlist,Thawed,PeakThaw);
            Result+=TEXT(" shatter=thaw relocated=1 landing=1");
            UE_LOG(LogTemp,Display,TEXT("ICEFILM %s"),*Result);
            if(!FFileHelper::SaveStringToFile(Result,*(Folder/TEXT("Complete.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                return Stop(TEXT("completion marker"));
            return Stop();
        }
        ++Step;
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("IceFilm")) || !FParse::Param(Args,TEXT("game")) ||
       !FParse::Param(Args,TEXT("RenderOffscreen")) || !FParse::Param(Args,TEXT("NoTeamBots"))) return;
    static FTake Take;
    Take.Tick=FWorldDelegates::OnWorldPreActorTick.AddRaw(&Take,&FTake::Direct);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{FWorldDelegates::OnWorldPreActorTick.Remove(Take.Tick);});
});
}
#endif
