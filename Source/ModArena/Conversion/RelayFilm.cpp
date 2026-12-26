#include "RelayFilm.h"

#if WITH_EDITOR
#include "RelayMode.h"
#include "RelayInsignia.h"
#include "RelayGrenades.h"
#include "EngineUtils.h"
#include "RelayWard.h"
#include "../ArenaAnimInstance.h"
#include "../ArenaActionPath.h"
#include "../ArenaMechanismProof.h"
#include "../UI/ArenaBuildLabel.h"
#include "../ArenaCatalog.h"
#include "../ArenaGear.h"
#include "../ArenaTeamBots.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RelayGripProof.inl"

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
    FQuat LevelChest=FQuat::Identity;
    bool bSawMotion=false,bSawFlash=false;
    double DownPitch=0,DownAngle=0,DownBore=0;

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
           (Role!="Courier" && Role!="Warden" && Role!="Classes" && Role!="Pyro" && Role!="Roster" && Role!="Prime" && Role!="Crew" && Role!="Pipe" && Role!="Ordnance")) return false;
        // PreviewRelay uses one shared take folder. Isolated captures use the
        // caller's -UserDir so frames and validation markers stay together.
        Isolated=FParse::Param(FCommandLine::Get(),TEXT("RelayFilmUserDir"));
        Folder=FPaths::ConvertRelativePathToFull(Isolated?FPaths::ProjectSavedDir():
            FPaths::ProjectDir()/TEXT("Saved/RelayFilm")/Id);
        if((Role=="Classes" || Role=="Pyro" || Role=="Roster" || Role=="Prime" || Role=="Crew" || Role=="Pipe" || Role=="Ordnance") && !Isolated) return false;
        if(Role=="Crew" && !FParse::Value(FCommandLine::Get(),TEXT("CrewBatch="),CrewBatch)) return false;
        Warden=Role=="Warden";
        if(!Mode.Fortress || Mode.Match->Layout!=(Role=="Ordnance"?TEXT("Well"):TEXT("Sunlock")) || !Mode.Match->bFromLobby ||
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

    // Live stream, surface splash and a short burst against a moving rig.
    // Each cut uses the real class, contact, burn, material and camera paths.
    void RecordFire(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Target)
    {
        constexpr int32 Length=300,Settle=45,Period=Length+Settle;
        if(Step<0){ ++Step; return; }
        const int32 Shot=Step/Period, Beat=Step%Period-Settle;
        if(Shot==2){
            if(Step%Period==4){
                if(!FFileHelper::SaveStringToFile(FString::Printf(TEXT("jet splash ignition cooldown aim=%.2f barrel=%.2f chest=%.2f"),
                    DownPitch,DownBore,DownAngle),*(Folder/TEXT("Pyro.txt"))))
                    return Stop(TEXT("marker"));
                FPlatformMisc::RequestExit(false);
            }
            ++Step;
            return;
        }
        if(Beat==-Settle){
            Target.Scorecard()->Team=1;
            Mode.ResetRunner(&Hero);
            Mode.ResetRunner(&Target);
            Hero.SelectRole(Relay::Pyro);
            if(Hero.RelayRole!=Relay::Pyro) return Stop(TEXT("pyro role"));
            Hero.Grace=Target.Grace=0;
            Hero.SetActorLocationAndRotation(FVector(-273,0,451),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Target.SetActorLocationAndRotation(FVector(207,0,451),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
            Target.GetController()->SetControlRotation(FRotator(0,180,0));
            PC.SetViewTarget(Shot?static_cast<AActor*>(&Hero):static_cast<AActor*>(Camera.Get()));
            PC.GetHUD()->bShowHUD=false;
        }
        const FVector Victim=Target.GetActorLocation();
        const FVector Start=Hero.GetPawnViewLocation();
        const double Dip=FMath::SmoothStep(0.,1.,(Beat-8.)/36.);
        const double Lift=FMath::SmoothStep(0.,1.,(Beat-80.)/34.);
        const double Pitch=FMath::Lerp(-45.*Dip,(Victim+FVector(0,0,19)-Start).Rotation().Pitch,Lift);
        const FVector Aim=FRotator(Pitch,0,0).Vector();
        PC.SetControlRotation(Aim.Rotation());
        ArenaBotMotion::Update(Target.GetMesh(),Target.GetVelocity(),-FVector::ForwardVector);
        if(!Shot){
            const double Push=FMath::SmoothStep(0.,1.,(Beat-142.)/60.);
            const FVector Close=FVector(-199,0,452);
            const FVector Focus=FMath::Lerp(FMath::Lerp(Close,FVector(-12,0,455),Lift),Victim+FVector(0,0,19),Push);
            const FVector Eye=Focus+FMath::Lerp(FMath::Lerp(FVector(46,-379,21),FVector(-54,-773,78),Lift),FVector(-165,-228,44),Push);
            Camera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
            if(Beat==0 || Beat==74 || Beat==170){
                const auto* Gear=Hero.FindComponentByClass<UArenaGear>();
                const auto* Gun=Gear?Gear->HeldFor(uint8(ArenaCatalog::EForm::Flamethrower)):nullptr;
                if(!Gun || !Gun->IsVisible()) return Stop(TEXT("missing world weapon"));
                const auto Chest=Hero.GetMesh()->GetSocketQuaternion(TEXT("spine_03"));
                if(!Beat) LevelChest=Chest;
                const double Flex=(Chest*LevelChest.Inverse()).RotateVector(FVector::ForwardVector).Rotation().Pitch;
                const double Bore=Gun->GetForwardVector().Rotation().Pitch;
                if(Beat==74){
                    DownPitch=Pitch; DownAngle=Flex; DownBore=Bore;
                }
                if(FMath::Abs(Bore-Pitch)>1. || (Beat==74 && Flex>-22.) || (Beat==170 && Flex<-17.))
                    return Stop(*FString::Printf(TEXT("aim %.2f barrel %.2f chest %.2f"),Pitch,Bore,Flex));
            }
        }
        // Limit the burst after the sweep so the target survives the burn.
        if(Beat>=60 && Beat<=126 && Beat%6==0)
            if(!Mode.PlayConversionAction(&Hero,false,Start,Aim)) return Stop(TEXT("flame release"));
        auto Visible=[](const ARelayRunner& R){
            TInlineComponentArray<UProceduralMeshComponent*> Parts(&R);
            for(auto* Part:Parts){
                if(!Part->ComponentHasTag(TEXT("RelayFlame")) || !Part->IsVisible() || !Part->GetMaterial(0)) continue;
                const auto* Section=Part->GetProcMeshSection(0);
                if(Section && Section->ProcVertexBuffer.Num()>=48 && Part->GetMaterial(0)->GetBlendMode()==BLEND_Translucent) return true;
            }
            return false;
        };
        if(Beat==80 && (!Visible(Hero) || !Hero.FlameContactVisible() || Target.BurningUntil>0)) return Stop(TEXT("stream"));
        if(Beat==193 && (!Visible(Target) || Target.Health<=0 || !Target.BurningUntil || Visible(Hero)))
            return Stop(*FString::Printf(TEXT("independent afterburn health=%d expiry=%.2f target=%d shooter=%d"),
                int32(Target.Health),Target.BurningUntil,Visible(Target),Visible(Hero)));
        if(Beat==297 && (Target.BurningUntil>0 || Visible(Target))) return Stop(TEXT("burn expiry"));
        if(Beat>=0 && Beat%2==0){
            if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("missed flame frame"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),(Shot*Length+Beat)/2),false,false);
        }
        ++Step;
    }

    // Controlled third-person exercise. Use a live pawn and the same actions
    // as the full crew. Camera and staging exist only for this isolated take.
    void RecordRoster(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Actor)
    {
        constexpr int32 Length=150, Settle=36, Period=Length+Settle;
        if(Step<0){++Step;return;}
        const int32 I=Step/Period, Beat=Step%Period-Settle;
        if(I==Relay::Engineer){
            if(Step%Period==5){
                if(!FFileHelper::SaveStringToFile(TEXT("8 roles / 600 frames"),*(Folder/TEXT("Roster.txt"))))
                    return Stop(TEXT("marker"));
                FPlatformMisc::RequestExit(false);
            }
            ++Step;
            return;
        }
        const bool Tool=I==Relay::Mender;
        const bool SpyShot=I==Relay::Spy;
        const FRotator Facing(0,0,0);
        if(Beat==-Settle){
            bSawMotion=bSawFlash=false;
            Hero.Scorecard()->Team=Tool?1:0;
            Actor.Scorecard()->Team=1;
            Mode.ResetRunner(&Hero);
            Mode.ResetRunner(&Actor);
            Hero.SelectRole(Relay::Weaver);
            Actor.SelectRole(I);
            if(Actor.RelayRole!=I) return Stop(TEXT("role gate"));
            if(Tool) Actor.ServerSelectWeaponSlot(1);
            Hero.Grace=Actor.Grace=0;
            Actor.ReadyAt=0;
            Hero.Health=Tool?85:Hero.MaxHP();
            Hero.SetActorLocationAndRotation(FVector(Tool?154.:850.,0,451),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation(FRotator(0,180,0));
            Actor.SetActorLocationAndRotation(FVector(0,0,451),Facing,false,nullptr,ETeleportType::TeleportPhysics);
            Actor.GetController()->SetControlRotation(Facing);
            Actor.GetMesh()->SetForcedLOD(1);
            if(!I){
                auto* Fill=NewObject<UPointLightComponent>(Camera.Get());
                Fill->SetMobility(EComponentMobility::Movable);
                Fill->SetWorldLocation({-64,-152,595});
                Fill->SetLightColor(FLinearColor(1,.86f,.71f));
                Fill->SetAttenuationRadius(440);
                Fill->SetIntensity(1300);
                Fill->SetSourceRadius(66);
                Fill->SetCastShadows(false);
                Fill->RegisterComponent();
            }
        }
        const double T=FMath::SmoothStep(0.,1.,FMath::Max(0,Beat)/double(Length-1));
        const bool Demo=I==Relay::Warden;
        const double Pitch=Demo?-62.*FMath::SmoothStep(0.,1.,(Beat-12.)/34.):0.;
        Actor.GetController()->SetControlRotation(FRotator(Pitch,0,0));
        const auto& Row=ArenaCatalog::View(Mode.Match,0,ArenaCatalog::Kit(&Actor));
        ArenaBotMotion::Update(Actor.GetMesh(),Actor.GetVelocity(),Facing.Vector(),Pitch,false,Row.Form);
        const FVector At=Actor.GetActorLocation();
        const double Fall=SpyShot?FMath::SmoothStep(0.,1.,(Beat-50.)/43.):0.;
        const bool Wide=SpyShot || Tool || I==Relay::Pyro || Demo;
        const double Dip=Demo?FMath::SmoothStep(0.,1.,(Beat-20.)/54.):0.;
        const FVector Center=At+FVector(FMath::Lerp(-6.,Tool?73.:I==Relay::Pyro?72.:25.,T)+Dip*44.,0,38.-Fall*108.-Dip*55.);
        const double Angle=FMath::Lerp(-142.,Wide?-79.:-52.,T);
        const FVector Eye=Center+FVector::ForwardVector.RotateAngleAxis(Angle,FVector::UpVector)*
            FMath::Lerp(226.,Wide?370.:236.,T)+FVector(0,0,25.+Fall*92.+Dip*65.);
        Camera->SetActorLocationAndRotation(Eye,(Center-Eye).Rotation());
        if(Beat==0 || Beat==46){
            const TCHAR* Classes[]={TEXT("Courier"),TEXT("Warden"),TEXT("Mender"),TEXT("Anchor"),
                TEXT("Kite"),TEXT("Weaver"),TEXT("Pyro"),TEXT("Spy")};
            const FString PackName=FString::Printf(TEXT("SM_Crew_%sPack"),Classes[I]);
            int32 Packs=0,Stocks=0,Actions=0,Feeds=0;
            for(const auto* Piece:TInlineComponentArray<UStaticMeshComponent*>(&Actor)){
                if(!Piece->GetStaticMesh() || !Piece->IsVisible() || Piece->bOnlyOwnerSee) continue;
                if(Piece->ComponentHasTag(TEXT("ArenaCollector")) && Piece->GetStaticMesh()->GetOutermost()->GetName()==Row.Collector) ++Stocks;
                if(Piece->ComponentHasTag(TEXT("ArenaMechanism")) && Piece->GetStaticMesh()->GetName()==FPaths::GetCleanFilename(Row.Collector)+TEXT("_Action")) ++Actions;
                if(Piece->ComponentHasTag(TEXT("ArenaMenderLower")) &&
                   Piece->GetStaticMesh()->GetOutermost()->GetName()==ArenaMenderLower) ++Feeds;
            }
            if(Stocks!=1 || Actions!=1 || Feeds!=(FString(Row.Collector)==ArenaMenderStock?1:0))
                return Stop(TEXT("incomplete held assembly"));
            for(const auto* Piece:TInlineComponentArray<UStaticMeshComponent*>(&Actor))
                if(Piece->ComponentHasTag(TEXT("RelayPack")) && Piece->IsVisible() && Piece->GetStaticMesh() &&
                   Piece->GetStaticMesh()->GetName()==PackName &&
                   Piece->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                   FVector::Dist(Piece->GetComponentLocation(),Actor.GetMesh()->GetBoneLocation(TEXT("spine_05")))<22.) ++Packs;
            if(Packs!=1 || !RelayInsignia::Verify(Actor,true)) return Stop(TEXT("missing role equipment"));
            if(Mode.GetWorld()->LineTraceTestByChannel(Eye,Center,ECC_Visibility,FCollisionQueryParams(NAME_None,false,&Actor)))
                return Stop(TEXT("blocked role camera"));
        }
        if((Tool || I==Relay::Weaver) && Beat>79 && Beat<119){
            for(const auto* Piece:TInlineComponentArray<UStaticMeshComponent*>(&Actor))
                if(Piece->ComponentHasTag(TEXT("ArenaMechanism")) && Piece->IsVisible() && !Piece->bOnlyOwnerSee &&
                   (Tool?Piece->GetRelativeLocation().X<-.6:FMath::Abs(Piece->GetRelativeRotation().Roll)>15))
                    bSawMotion=true;
        }
        if(I==Relay::Weaver && Beat>75){
            const auto* Gear=Actor.FindComponentByClass<UArenaGear>();
            if(Gear && Gear->RemoteFlashTime()>0) bSawFlash=true;
            if(Beat==145 && (!bSawFlash || !Gear || Gear->RemoteFlashTime()>0)) return Stop(TEXT("rotary flash"));
        }
        if(Beat==120 && (Tool || I==Relay::Weaver) && !bSawMotion) return Stop(TEXT("no pump or rotor motion"));
        if(I==Relay::Courier && Beat==39) Actor.ServerSupport();
        if(I==Relay::Kite && Beat==16) Actor.ServerHandling(false,true);
        if(SpyShot){
            if(Beat==52) Actor.ServerToggleFeign();
            if(Beat==125 && !Actor.bFeigning) return Stop(TEXT("feign denied"));
        }else if(I==Relay::Weaver){
            if(Beat>=37 && Beat<=136 && Beat%3==0) Actor.ServerPulse(false);
            if(Beat==140 && Actor.Magazine>=100) return Stop(TEXT("no spin"));
        }else if(I==Relay::Pyro){
            if(Beat>=63 && Beat<134 && Beat%6==0) Actor.ServerPulse(false);
        }else if(I==Relay::Warden){
            if(Beat==46) Actor.ServerPulse(true);
            if(Beat==117){
                bool Framed=false;
                for(TActorIterator<ARelayDetpipe> It(Mode.GetWorld());It;++It)
                    if(It->Thrower.Get()==&Actor && It->bStuck &&
                       (It->GetActorLocation()-Eye).GetSafeNormal().Dot((Center-Eye).GetSafeNormal())>.98) Framed=true;
                if(!Framed) return Stop(TEXT("mine outside camera"));
                Actor.ServerDetonatePipes();
            }
        }else if(I==Relay::Anchor){
            if(Beat==41) Actor.ServerPulse(false);
            if(Beat==55) Actor.ServerReloadKit();
        }else if(Beat==79 || Beat==122) Actor.ServerPulse(false);
        if(Tool && Beat==138 && Hero.Health<=85) return Stop(TEXT("injector missed"));
        if(Beat>=0 && Beat%2==0){
            if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("missed roster frame"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),(I*Length+Beat)/2),false,false);
        }
        ++Step;
    }

    // This pass drives the same G binding as a player. Only the staging,
    // aim and the exterior tracking camera are directed by the fixture.
    TWeakObjectPtr<ARelayGrenade> Tracked;
    float Started=-1.f;
    uint8 Stock=0;
    int32 Covered=0,Frames=0;
    TArray<TWeakObjectPtr<ARelayGrenade>> SplitChildren;
    int32 SplitStart=INDEX_NONE,SplitVisible=0;
    bool bSplitDone=false;
    FVector ReleasePoint=FVector::ZeroVector;
    double PipeGap=145.;
    double PipeScale=.05;
    double Travel=0.;

    void RecordPrime(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero)
    {
        if(Step<0){ ++Step; return; }
        static const bool Split=FParse::Param(FCommandLine::Get(),TEXT("RelayPrimeSplit"));
        constexpr int32 Settle=42;
        const int32 Length=Split?336:288,Period=Settle+Length;
        constexpr int32 Down=16,Up=184,PrimeCut=198;
        const int32 I=Step/Period,Beat=Step%Period-Settle;
        auto* World=Mode.GetWorld();
        auto* Cam=Camera.Get();
        auto* HUD=PC.GetHUD();
        using K=ERelayGrenadeKind;
        if(I>=3){
            if(Step%Period==4){
                if(Frames!=(Split?312:288) || !FFileHelper::SaveStringToFile(
                    Split?TEXT("G Pyro Napalm Warden MIRV split=4 Weaver reduced observer 312"):
                        TEXT("G Courier Conc Engineer EMP Mender reduced observer 288"),
                    *(Folder/TEXT("Prime.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                    return Stop(TEXT("prime marker"));
                FPlatformMisc::RequestExit(false);
            }
            ++Step; return;
        }
        // A third real hold exercises comfort settings and camera privacy.
        const bool Reduced=I==2;
        const uint8 Choice=Split?(I==0?Relay::Pyro:I==1?Relay::Warden:Relay::Weaver):
            (I==0?Relay::Courier:I==1?Relay::Engineer:Relay::Mender);
        const K Kind=Split?(I==0?K::Napalm:K::MIRV):(I==1?K::EMP:K::Conc);
        const FName Expected(Split?(I==0?TEXT("SM_CrewNapalm158"):TEXT("SM_CrewMIRV158")):
            (Kind==K::Conc?TEXT("SM_CrewConc158"):TEXT("SM_CrewEMP158")));
        if(Beat==-Settle){
            Mode.ResetRunner(&Hero);
            Hero.SelectRole(Choice);
            if(Hero.RelayRole!=Choice || !Hero.GrenadeStock || Hero.PrimeStartedAt>=0.f || Hero.bLocalPriming)
                return Stop(TEXT("prime role or inventory"));
            Hero.Grace=0;
            Hero.bReduced=Reduced;
            Hero.bStableView=false;
            Hero.EffectsPreset=1;
            Hero.SetActorLocationAndRotation(FVector(-325,0,451),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Hero.GetCharacterMovement()->StopMovementImmediately();
            PC.SetViewTarget(&Hero);
            HUD->bShowHUD=true;
            Stock=Hero.GrenadeStock;
            Started=-1.f;
            SplitChildren.Reset();
            SplitStart=INDEX_NONE;
            SplitVisible=0;
            bSplitDone=false;
            Tracked.Reset();
            Covered=0;
            Travel=0.;
        }
        const double Pan=FMath::SmoothStep(0.,1.,(Beat-11.)/141.);
        PC.SetControlRotation(FRotator(-5.-4.*Pan,-12.*(1.-Pan),0.));
        if(Beat<0){ ++Step; return; }
        if(Hero.RelayRole!=Choice || Hero.bReduced!=Reduced || Hero.bMenu || Hero.bRoleMenu ||
            Hero.bCleanView || Hero.Health<=0 || Mode.Match->Warmup>0 || Mode.Match->bLobbyOpen)
            return Stop(TEXT("inactive owner"));
        if(Beat==Down || Beat==Up){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::G,
                Beat==Down?IE_Pressed:IE_Released,Beat==Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(Reduced && (Beat==62 || Beat==94)){
            Cam->SetActorLocationAndRotation(Hero.GetActorLocation()+FVector(185,-130,46),FRotator(0,145,0));
            PC.SetViewTarget(Beat==62?static_cast<AActor*>(Cam):static_cast<AActor*>(&Hero));
        }
        const float Now=float(Mode.Match->GetServerWorldTimeSeconds());
        const bool Held=Beat>=Down+6 && Beat<Up;
        UStaticMeshComponent* Prop=nullptr;
        int32 Hands=0,Supports=0;
        for(auto* Part:TInlineComponentArray<UPrimitiveComponent*>(&Hero)){
            if(!Part->IsVisible() || Part->bHiddenInGame) continue;
            if(Part->ComponentHasTag(TEXT("ArenaPrimeProp"))){
                if(Prop) return Stop(TEXT("duplicate prop"));
                Prop=Cast<UStaticMeshComponent>(Part);
            }
            if(Part->ComponentHasTag(TEXT("ArenaPrimeHand"))) ++Hands;
            if(Part->ComponentHasTag(TEXT("ArenaSupportGrip"))) ++Supports;
        }
        auto Valid=[&](UStaticMeshComponent* Mesh,bool Owner,float ChildEnd=-1.f){
            if(!Mesh || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->bHiddenInGame ||
               !Mesh->GetStaticMesh() || Mesh->GetStaticMesh()->GetFName()!=Expected ||
               bool(Mesh->bOnlyOwnerSee)!=Owner || Mesh->IsCollisionEnabled()) return false;
            const int32 Slot=Mesh->GetMaterialIndex(TEXT("Ion"));
            auto* Light=Slot!=INDEX_NONE?Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot)):nullptr;
            if(!Light) return false;
            const auto Value=Light->K2_GetVectorParameterValue(TEXT("Signal"));
            if(ChildEnd<0.f) return Value.Equals(RelayBlast::PrimeSignal(Kind,Now-Started,Reduced),.045f);
            // Child fuses last one second. The actor's material update can
            // precede this game-mode tick or follow it by one fixed step.
            const float Age=4.f*(1.f+Now-ChildEnd);
            return Value.R+Value.G+Value.B>0.f &&
                (Value.Equals(RelayBlast::PrimeSignal(Kind,Age,Reduced),.045f) ||
                 Value.Equals(RelayBlast::PrimeSignal(Kind,Age-4.f/60.f,Reduced),.045f));
        };
        if(Held){
            if(Started<0.f) Started=Hero.PrimeStartedAt;
            if(!Hero.bLocalPriming || Started<0.f || Started!=Hero.PrimeStartedAt || Hero.GrenadeStock!=Stock)
                return Stop(TEXT("unconfirmed G hold"));
            if(Reduced && Beat>=68 && Beat<94){
                if(PC.GetViewTarget()!=Cam || Prop || Hands) return Stop(TEXT("private hand on exterior camera"));
            }else if(!Reduced || Beat<62 || Beat>=100){
                if(PC.GetViewTarget()!=&Hero || !HUD->bShowHUD || !Valid(Prop,true) ||
                    Hands!=1 || Supports || !Prop->IsAttachedTo(Hero.Eyes)) return Stop(TEXT("owner grasp or signal"));
            }
        }else if((Beat<Down || Beat>=Up+6) && (Prop || Hands || Hero.bLocalPriming || Hero.PrimeStartedAt>=0.f)){
            return Stop(TEXT("leftover grasp"));
        }
        ARelayGrenade* Live=nullptr;
        TArray<ARelayGrenade*,TInlineAllocator<4>> Children;
        for(TActorIterator<ARelayGrenade> It(World);It;++It){
            if(It->Thrower.Get()!=&Hero) continue;
            if(It->Kind!=Kind || Beat<Up) return Stop(TEXT("unexpected projectile"));
            if(It->bSubmunition){
                if(Kind!=K::MIRV || bSplitDone) return Stop(TEXT("unexpected split"));
                Children.Add(*It);
                continue;
            }
            if(Live || SplitStart!=INDEX_NONE) return Stop(TEXT("duplicate projectile"));
            Live=*It;
        }
        if(Children.Num()){
            if(Live || Tracked.IsValid() || Children.Num()!=4 || Beat<Down+234 || Beat>Down+305)
                return Stop(TEXT("MIRV overlap, timing or child count"));
            const bool First=SplitStart==INDEX_NONE;
            if(First){
                if(Beat>Down+245 || Covered<13) return Stop(TEXT("MIRV split without visible parent"));
                SplitStart=Beat;
            }
            FVector Mean=FVector::ZeroVector;
            for(auto* Child:Children){
                if(First) SplitChildren.Add(Child);
                else if(!SplitChildren.ContainsByPredicate([Child](const auto& Ref){return Ref.Get()==Child;}))
                    return Stop(TEXT("MIRV child replaced"));
                if(Child->FuseRemaining<=0.f || Child->FuseRemaining>1.001f ||
                   FMath::Abs(Child->SignalEnd-Started-5.f)>.06f ||
                   FMath::Abs(Child->SignalEnd-Now-Child->FuseRemaining)>.04f)
                    return Stop(TEXT("MIRV child clock"));
                Mean+=Child->GetActorLocation()*.25;
            }
            const int32 Elapsed=Beat-SplitStart;
            // The game owns all four paths. Follow their centroid and widen
            // the exterior view as the real children fan out across the lane.
            const FVector Eye=Mean+FVector(0.,-.43,.903)*(188.+Elapsed*27.);
            Cam->SetActorLocationAndRotation(Eye,(Mean-Eye).Rotation());
            if(Elapsed>=4){
                int32 W=0,H=0,Visible=0;
                PC.GetViewportSize(W,H);
                TArray<FVector2D,TInlineAllocator<4>> Points;
                for(auto* Child:Children){
                    auto* Shell=Child->FindComponentByClass<UStaticMeshComponent>();
                    if(!Valid(Shell,false,Child->SignalEnd) ||
                       !Shell->GetRelativeScale3D().Equals(FVector(.68),.001)) return Stop(TEXT("MIRV child mesh or signal"));
                    if(Beat%2) continue;
                    const FVector At=Child->GetActorLocation();
                    FVector2D Pixel;
                    if(PC.GetViewTarget()==Cam && Shell->WasRecentlyRendered(.12f) &&
                       PC.ProjectWorldLocationToScreen(At,Pixel) && Pixel.X>.04*W && Pixel.X<.96*W &&
                       Pixel.Y>.04*H && Pixel.Y<.96*H &&
                       !Points.ContainsByPredicate([&](const FVector2D& P){return (Pixel-P).Size()<12.;}) &&
                       !World->LineTraceTestByChannel(Eye,At,ECC_Visibility,FCollisionQueryParams(NAME_None,false,Child))){
                        Points.Add(Pixel);
                        ++Visible;
                    }
                }
                if(Visible==4) ++SplitVisible;
            }
        }else if(SplitStart!=INDEX_NONE && !bSplitDone){
            if(Beat-SplitStart<58 || Beat-SplitStart>62 || SplitVisible<9 ||
               SplitChildren.ContainsByPredicate([](const auto& Ref){return Ref.IsValid();}))
                return Stop(*FString::Printf(TEXT("MIRV expiry ticks=%d allVisible=%d"),Beat-SplitStart,SplitVisible));
            bSplitDone=true;
            UE_LOG(LogTemp,Display,TEXT("RELAYFILM MIRV role=%d split=4 ticks=%d allVisible=%d expired=4"),
                int32(Choice),Beat-SplitStart,SplitVisible);
        }
        if(Beat==Up) ReleasePoint=Hero.GetActorLocation();
        if(Beat>=Up+6 && Hero.GrenadeStock+1!=Stock) return Stop(TEXT("stock change"));
        if(Live && Beat>=Up+6){
            if(Beat==Up+6) Tracked=Live;
            auto* Shell=Live->FindComponentByClass<UStaticMeshComponent>();
            if(Tracked.Get()!=Live || FMath::Abs(Live->SignalEnd-Started-4.f)>.035f ||
               Live->FuseRemaining<=0.f || !Valid(Shell,false)) return Stop(TEXT("flight identity or signal"));
            const FVector At=Live->GetActorLocation();
            Travel=FMath::Max(Travel,FVector::Dist2D(ReleasePoint,At));
            if(Beat>=PrimeCut){
                // Lock to the live actor, including bounces. No change to the
                // projectile, its remaining fuse, velocity or impact.
                const double Arc=FMath::SmoothStep(0.,1.,(Beat-PrimeCut)/52.);
                const FVector Eye=At+FVector(-52.+85.*Arc,-151.+32.*Arc,32.+9.*Arc);
                const FVector Look=At+Live->Velocity*(1./120.);
                Cam->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
                if(Beat==PrimeCut){
                    PC.SetViewTarget(Cam);
                    HUD->bShowHUD=false;
                }
                if(Beat>PrimeCut+4 && Beat%2==0){
                    int32 W=0,H=0;
                    PC.GetViewportSize(W,H);
                    FVector2D Pixel;
                    const bool Framed=PC.ProjectWorldLocationToScreen(At,Pixel) &&
                        Pixel.X>.19*W && Pixel.X<.81*W && Pixel.Y>.13*H && Pixel.Y<.87*H;
                    if(PC.GetViewTarget()==Cam && Framed && Shell->WasRecentlyRendered(.12f) &&
                       !World->LineTraceTestByChannel(Eye,At,ECC_Visibility,FCollisionQueryParams(NAME_None,false,Live)))
                        ++Covered;
                }
            }
        }else if(Beat>=Up+6 && Beat<=Down+233) return Stop(TEXT("early loss of released prop"));
        if(Beat==Length-1){
            if(Kind==K::MIRV && !bSplitDone) return Stop(TEXT("missing four-child MIRV proof"));
            if(Live || Tracked.IsValid() || Travel<240. || Covered<13 || PC.GetViewTarget()!=Cam)
                return Stop(*FString::Printf(TEXT("flight or expiry frames=%d distance=%.1f"),Covered,Travel));
            UE_LOG(LogTemp,Display,TEXT("RELAYFILM prime role=%d mesh=%s comfort=%d handoff=1 visible=%d travel=%.1f expired=1"),
                int32(Choice),*Expected.ToString(),int32(Reduced),Covered,Travel);
        }
        if(!Reduced && Beat%2==0 && (Kind==K::MIRV || Beat<288)){
            if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("missed prime frame"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frames++),false,false);
        }
        ++Step;
    }

    // Three independent owner shots per standard batch, six for shared backups.
    // All attacks, including the contact tools, pass through ordinary input.
    FString CrewBatch;
    struct FCrewProof
    {
        FTransform Rest[2];
        FVector Location=FVector::ZeroVector;
        float Accepted=-1.f;
        int32 Ammo=0,Health=0,Armor=0,Replies=0,Shots=0,Motion=0,Signals=0,Charge=0,Status=0;
        int32 VerifiedFeeds=0,ExpectedFeed=0;
        int32 First=INDEX_NONE;
    } Crew;

    // Shared backups are reached from the normal class primary through Q.
    // A Weaver's full 150 health and 100 armor separate six 9-point pellets
    // (30/24) from a single 54-point hit (27/27), and a stab from a backstab.
    struct FSharedProof
    {
        int32 SlotAt=-1,MaskAt=-1,RevealAt=-1,ReloadAt=-1,FilledAt=-1,Deaths=0,Primary=0,Reserve=0;
        double RestX=0.,Peak=0.,Action=0.,Rack=0.;
    } SharedProof;
    uint8 BeforeChatStock=0;
    int32 BeforeHookRules=0;
    uint16 BeforeHookRequest=0;

    void RecordShared(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Target,
        int32 Beat,uint8 Job,const TCHAR* Item,bool FromBehind)
    {
        const bool Knife=Job==Relay::Spy;
        const int32 Down=Knife?120:40;
        auto& Read=SharedProof;
        auto Fail=[&](const TCHAR* Why){
            Stop(*FString::Printf(TEXT("shared %s %s beat=%d slot=%d first=%d health=%d armor=%d load=%d spare=%d peak=%.2f action=%.2f rack=%.2f"),
                Item,Why,Beat,int32(Hero.RelayWeaponSlot),Crew.First,int32(Target.Health),Target.RelayArmor,
                Hero.Loaded(),Hero.Spare(),Read.Peak,Read.Action,Read.Rack));
        };
        if(PC.GetViewTarget()!=&Hero || !PC.GetHUD()->bShowHUD || Hero.bCleanView || Hero.bMenu || Hero.bRoleMenu ||
           Hero.SettingsTimer>0 || Hero.Health<=0 || Hero.Frozen || Hero.bReduced || Hero.bStableView ||
           Hero.RelayRole!=Job || !Hero.HasSecondaryWeapon() || Target.RelayRole!=Relay::Weaver || Target.Frozen ||
           Mode.Match->bLobbyOpen || Mode.Match->Warmup>0 || Hero.Scorecard()->Team==Target.Scorecard()->Team)
            return Fail(TEXT("inactive owner or target"));
        if(!Beat){
            Read=FSharedProof{};
            Read.Deaths=Target.Scorecard()->Deaths;
            Read.Primary=Hero.Magazine;
            Read.Reserve=Hero.Reserve;
            Crew.Location=Hero.GetActorLocation();
            Crew.Accepted=Hero.LastAccepted;
            Crew.Health=Target.Health;
            Crew.Armor=Target.RelayArmor;
            if(Crew.Health!=150 || Crew.Armor!=100 || Target.Barrier || Target.ProtectedNow() ||
               Hero.RelayWeaponSlot || ArenaCatalog::Kit(&Hero)!=Job || Hero.DisguiseTeam>=0 ||
               Read.Primary!=Hero.ClipSize()) return Fail(TEXT("initial state"));
        }
        if(!Hero.GetActorLocation().Equals(Crew.Location,2.) || Hero.Magazine!=Read.Primary || Hero.Reserve!=Read.Reserve)
            return Fail(TEXT("movement or primary cost"));
        auto Tap=[&](FKey Key,int32 At){
            if(Beat==At || Beat==At+3)
                PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
                    Beat==At?IE_Pressed:IE_Released,Beat==At?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        // Warden is the one take with the optional grapple enabled. The
        // hook key must leave the primary alone and the wheel must swap.
        const bool HookCase=Job==Relay::Warden;
        if(HookCase && !Hero.GrappleTakesSwapKey(*Mode.Match)) return Fail(TEXT("grapple key not reserved"));
        Tap(HookCase?EKeys::MouseScrollUp:Hero.Bindings.Key(EKeys::Q),8);
        if(Knife) Tap(EKeys::Z,48);
        else Tap(Hero.Bindings.Key(EKeys::R),76);
        Tap(Hero.Bindings.Key(EKeys::LeftMouseButton),Down);
        if(Hero.RelayWeaponSlot && Read.SlotAt<0){
            Read.SlotAt=Beat;
            if(Beat<=8 || Hero.ClipSize()!=(Knife?0:8) || Hero.Loaded()!=Hero.ClipSize() ||
               Hero.Spare()!=(Knife?0:32)) return Fail(TEXT("backup load"));
        }
        if((Beat>=14 || Read.SlotAt>=0) && (Hero.RelayWeaponSlot!=1 ||
           ArenaCatalog::Kit(&Hero)!=Relay::Count+(Knife?2:3))) return Fail(TEXT("Q switch"));
        if(Hero.LastAccepted>Crew.Accepted){
            if(Crew.First>=0 || Beat<=Down || Beat>Down+6) return Fail(TEXT("extra or mistimed acceptance"));
            Crew.First=Beat;
            Crew.Accepted=Hero.LastAccepted;
        }
        const int32 Loss=Crew.Health-int32(Target.Health),Plate=Crew.Armor-Target.RelayArmor;
        if(Crew.First<0){
            if(Loss || Plate || Target.ProtectedNow() || Beat>Down+6) return Fail(TEXT("pre-hit or missing acceptance"));
            if(Beat==Down && (Target.GetActorForwardVector().X*(FromBehind?1.:-1.)<.9 ||
               (Knife && (Hero.DisguiseTeam!=1 || Hero.DisguiseRole!=Relay::Anchor))))
                return Fail(TEXT("facing or mask"));
        }else if(Loss!=(FromBehind?150:Knife?28:30) || Plate!=(FromBehind?100:Knife?27:24) ||
            Target.Scorecard()->Deaths!=Read.Deaths+int32(FromBehind) || Hero.DisguiseTeam>=0 || Hero.DisguiseRole!=255)
            return Fail(TEXT("damage, armor, death or reveal"));
        if(Knife){
            if(Crew.First>=0 && Read.RevealAt<0) Read.RevealAt=Beat;
            if(Hero.Flash>0.f || Hero.ReloadEnd || Hero.Backup || Hero.BackupReserve) return Fail(TEXT("firearm leak"));
            if(Hero.DisguiseTeam==1 && Hero.DisguiseRole==Relay::Anchor && Read.MaskAt<0) Read.MaskAt=Beat;
            if(Beat>=54 && Crew.First<0 && (Read.MaskAt<=48 || Hero.DisguiseTeam!=1 || Hero.DisguiseRole!=Relay::Anchor))
                return Fail(TEXT("Z disguise"));
        }else{
            if(Hero.ReloadEnd>0.f){
                if(Beat<=76 || Read.FilledAt>=0) return Fail(TEXT("unexpected reload"));
                if(Read.ReloadAt<0) Read.ReloadAt=Beat;
            }else if(Read.ReloadAt>=0 && Read.FilledAt<0) Read.FilledAt=Beat;
            const bool Filled=Read.FilledAt>=0;
            if((Beat>=82 && Read.ReloadAt<0) || Hero.Backup!=8-int32(Crew.First>=0 && !Filled) ||
               Hero.BackupReserve!=32-int32(Filled)) return Fail(TEXT("R reload or backup cost"));
        }
        if(Beat%2==0){
            if(Beat>=24){
                UStaticMeshComponent *SharedStock=nullptr,*Action=nullptr;
                for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&Hero)){
                    if(!Part->IsVisible() || Part->bHiddenInGame || !Part->IsAttachedTo(Hero.Eyes)) continue;
                    if(Part->ComponentHasTag(TEXT("ArenaCollector"))){
                        if(SharedStock) return Fail(TEXT("duplicate owner stock"));
                        SharedStock=Part;
                    }else if(Part->ComponentHasTag(TEXT("ArenaMechanism"))){
                        if(Action) return Fail(TEXT("duplicate action"));
                        Action=Part;
                    }
                }
                auto* Body=SharedStock?SharedStock->GetAttachParent():nullptr;
                if(!Body || !Body->IsVisible() || Body->GetAttachParent()!=Hero.Eyes || !SharedStock->bOnlyOwnerSee ||
                   SharedStock->bOwnerNoSee || !SharedStock->GetStaticMesh() || !Action || Action->GetAttachParent()!=Body ||
                   !ArenaMechanismProof::Complete(Body) || SharedStock->GetStaticMesh()->GetOutermost()->GetName()!=
                   (Knife?TEXT("/Game/Pickups/Armory/SM_Knot158"):TEXT("/Game/Pickups/Armory/SM_Tide")))
                    return Fail(TEXT("owner assembly"));
                int32 Main=0,Support=0;
                for(USceneComponent* Child:Body->GetAttachChildren()){
                    auto* Hand=Cast<UPoseableMeshComponent>(Child);
                    if(!Hand || !Hand->IsRegistered() || !Hand->GetSkinnedAsset() || !Hand->IsVisible() ||
                       Hand->bHiddenInGame || !Hand->bOnlyOwnerSee) continue;
                    Main+=int32(Hand->ComponentHasTag(TEXT("ArenaGrip")));
                    Support+=int32(Hand->ComponentHasTag(TEXT("ArenaSupportGrip")));
                }
                if(Main!=1 || Support!=int32(!Knife)) return Fail(TEXT("owner hands"));
                const auto Motion=Action->GetRelativeTransform();
                if(Beat==Down) Read.RestX=Body->GetRelativeLocation().X;
                if(Crew.First>=0 && Beat<Down+34){
                    if(Knife){
                        Read.Peak=FMath::Max(Read.Peak,Body->GetRelativeLocation().X-Read.RestX);
                        Read.Action=FMath::Max(Read.Action,FMath::RadiansToDegrees(Motion.GetRotation().AngularDistance(FQuat::Identity)));
                    }else Read.Action=FMath::Max(Read.Action,-Motion.GetLocation().X);
                }
                if(!Knife && Hero.LoadProgress()>.7f) Read.Rack=FMath::Max(Read.Rack,-Motion.GetLocation().X);
                if(Beat==178 && (!Motion.Equals(FTransform::Identity,.01) ||
                   (Knife && (Hero.ContactWeight(true)>0.f || FMath::Abs(Body->GetRelativeLocation().X-Read.RestX)>2.))))
                    return Fail(TEXT("recovery"));
            }
            if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("missed shared frame"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frames++),false,false);
        }
        if(Beat==179){
            if(HookCase){
                Mode.Match->Rules.Switches=BeforeHookRules;
                UE_LOG(LogTemp,Display,TEXT("RELAY_HOOK heldChat=0 freshRequests=1 released=1 swap=wheel"));
            }
            if(Knife?(Read.Peak<10. || Read.Action<8.):
                (Read.Action<4. || Read.Rack<4. || Read.FilledAt-Read.ReloadAt<89 || Read.FilledAt-Read.ReloadAt>92))
                return Fail(TEXT("action or reload timing"));
            UE_LOG(LogTemp,Display,TEXT("RELAYSHARED item=%s role=%d switch=%d first=%d clip=%d spare=%d loss=%d armor=%d deaths=%d mask=%d reveal=%d reload=%d filled=%d action10=%d rack10=%d reach10=%d frames=90"),
                Item,int32(Job),Read.SlotAt,Crew.First,Hero.Backup,Hero.BackupReserve,Loss,Plate,Target.Scorecard()->Deaths-Read.Deaths,
                Read.MaskAt,Read.RevealAt,Read.ReloadAt,Read.FilledAt,FMath::RoundToInt32(10.*Read.Action),FMath::RoundToInt32(10.*Read.Rack),
                FMath::RoundToInt32(10.*Read.Peak));
        }
        ++Step;
    }

    TWeakObjectPtr<ARelayDetpipe> Mine;
    FVector Seat=FVector::ZeroVector;
    int32 PipeDamage=0;

    void RecordPipe(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Target)
    {
        const int32 Beat=Step++;
        if(Beat<0) return;
        constexpr int32 Fire=48,Remote=116;
        auto* World=Mode.GetWorld();
        auto* Cam=Camera.Get();
        if(Beat==0){
            Target.Scorecard()->Team=1;
            Mode.ResetRunner(&Hero);
            Mode.ResetRunner(&Target);
            Hero.SelectRole(Relay::Warden);
            Target.SelectRole(Relay::Weaver);
            Hero.ServerSelectWeaponSlot(0);
            Hero.Grace=Target.Grace=0;
            Hero.bReduced=Hero.bStableView=Hero.bCleanView=false;
            Hero.EffectsPreset=1;
            Hero.SetActorLocationAndRotation(FVector(-450,0,451),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Target.SetActorLocationAndRotation(FVector(185,0,451),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
            Hero.GetCharacterMovement()->StopMovementImmediately();
            Target.GetCharacterMovement()->StopMovementImmediately();
            Target.GetController()->SetControlRotation(FRotator(0,180,0));
            PC.SetViewTarget(&Hero);
            PC.GetHUD()->bShowHUD=true;
            Crew.Ammo=Hero.Loaded();
            Crew.Accepted=Hero.LastAccepted;
        }
        ArenaBotMotion::Update(Target.GetMesh(),Target.GetVelocity(),-FVector::ForwardVector);
        if(Beat<=Fire+3) PC.SetControlRotation(FRotator(-17,0,0));
        if(Beat<36) return;
        if(Hero.RelayRole!=Relay::Warden || Hero.RelayWeaponSlot || Hero.Health<=0 ||
           Hero.bMenu || Hero.bRoleMenu || Hero.Scorecard()->Team!=0 || Target.RelayRole!=Relay::Weaver ||
           Target.Scorecard()->Team!=1 || Target.ProtectedNow() || Target.Barrier ||
           Mode.Match->bLobbyOpen || Mode.Match->Warmup>0 || FScreenshotRequest::IsScreenshotRequested())
            return Stop(TEXT("pipe match or capture"));
        const bool Motion=FParse::Param(FCommandLine::Get(),TEXT("RelayPipeMotion"));
        if(Motion && Beat<=Remote+88){
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Beat-36),false,false);
        }
        auto Shot=[&](const TCHAR* Name){
            if(!Motion) FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("%s.png"),Name),false,false);
        };
        if(Beat==Fire || Beat==Fire+3 || Beat==Remote || Beat==Remote+3){
            if(PC.GetViewTarget()!=&Hero || !PC.GetHUD()->bShowHUD) return Stop(TEXT("pipe owner camera"));
            const bool Press=Beat==Fire || Beat==Remote;
            const FKey Key=Beat<Remote?Hero.Bindings.Key(EKeys::RightMouseButton):EKeys::Z;
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
                Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        const int32 Count=ARelayDetpipe::CountFor(&Hero);
        if(Beat<=Remote && (Target.Health!=150 || Target.RelayArmor!=100)) return Stop(TEXT("premature pipe damage"));
        if(Beat<=Fire && (Count || Hero.Loaded()!=Hero.ClipSize() || Hero.LastAccepted!=Crew.Accepted))
            return Stop(TEXT("stale pipe"));
        if(Beat==Fire-4) Shot(TEXT("Ready"));
        if(Beat<Fire+6) return;
        if(Hero.Loaded()!=Crew.Ammo-1 || Hero.LastAccepted<=Crew.Accepted) return Stop(TEXT("RMB round"));
        if(Beat==Fire+6){
            for(TActorIterator<ARelayDetpipe> It(World);It;++It) Mine=*It;
            Shot(TEXT("Launch"));
        }
        if(Beat<=Remote){
            auto* Pipe=Mine.Get();
            auto* Shell=Pipe?Pipe->FindComponentByClass<UStaticMeshComponent>():nullptr;
            if(Count!=1 || !Shell || Pipe->Thrower.Get()!=&Hero || Pipe->Team!=0 || Pipe->OwnerPlayerId!=Hero.Scorecard()->GetPlayerId() ||
               !Shell->IsVisible() || Shell->IsCollisionEnabled() || !Shell->GetStaticMesh() ||
               Shell->GetStaticMesh()->GetName()!=TEXT("SM_CrewDetpipe158")) return Stop(TEXT("detpipe owner or art"));
            const int32 Slot=Shell->GetMaterialIndex(TEXT("Ion"));
            auto* MID=Slot<0?nullptr:Cast<UMaterialInstanceDynamic>(Shell->GetMaterial(Slot));
            const float Gain=Pipe->bStuck?.78f:2.5f;
            if(!MID || !MID->K2_GetVectorParameterValue(TEXT("Signal")).Equals(FLinearColor(1,.18f,.06f)*Gain,.001f))
                return Stop(TEXT("detpipe signal"));
            // A flying shell converges from the barrel to the shootable actor.
            // Require a closing gap and full scale again before it seats.
            const double Gap=Shell->GetRelativeLocation().Size();
            const double Scale=Shell->GetRelativeScale3D().X;
            if(!Pipe->bStuck){
                if(Gap>PipeGap+.001 || Scale<PipeScale-.001 || Scale>1.001 ||
                   (Beat==Fire+6 && (Gap<.01 || Scale>=1.)) ||
                   (Beat>=Fire+26 && (Gap>.001 || Scale<.999)))
                    return Stop(TEXT("detpipe muzzle transition"));
                PipeGap=Gap;
                PipeScale=Scale;
            }else if(!Shell->GetRelativeLocation().Equals(FVector(0,0,-.34),.001) ||
                     !Shell->GetRelativeScale3D().Equals(FVector::OneVector,.001))
                return Stop(TEXT("detpipe foot"));
            const FVector At=Pipe->GetActorLocation();
            if(Beat==Fire+6) ReleasePoint=At;
            if(Beat>=Fire+7 && Beat<=100){
                const FVector Eye=At+FVector(53,-135,79);
                Cam->SetActorLocationAndRotation(Eye,(At+Pipe->Velocity/120.-Eye).Rotation());
                if(Beat==Fire+7){ PC.SetViewTarget(Cam); PC.GetHUD()->bShowHUD=false; }
            }
            if(Beat==Fire+16 || Beat==94){
                const bool Stuck=Beat==94;
                if(PC.GetViewTarget()!=Cam || Pipe->bStuck!=Stuck || !Shell->WasRecentlyRendered(.12f) ||
                   FVector::Dist2D(ReleasePoint,At)<(Stuck?250.:110.) ||
                   World->LineTraceTestByChannel(Cam->GetActorLocation(),At,ECC_Visibility,FCollisionQueryParams(NAME_None,false,Pipe)))
                    return Stop(TEXT("detpipe flight or coverage"));
                if(Stuck){
                    Seat=At;
                    FHitResult Hit;
                    if(!World->LineTraceSingleByChannel(Hit,At,At-FVector(0,0,12),ECC_Visibility,FCollisionQueryParams(NAME_None,false,Pipe)) ||
                       !Hit.ImpactNormal.Equals(Pipe->GetActorUpVector(),.01) ||
                       FMath::Abs(FVector::Dist(Shell->GetComponentLocation(),Hit.ImpactPoint)-4.66)>.15)
                        return Stop(TEXT("detpipe floor contact"));
                }
                Shot(Stuck?TEXT("Seated"):TEXT("Flight"));
            }
            if(Beat>=94 && (!Pipe->bStuck || !At.Equals(Seat,.01))) return Stop(TEXT("sliding trap"));
            if(Beat==101){ PC.SetViewTarget(&Hero); PC.GetHUD()->bShowHUD=true; }
            if(Beat>=101) PC.SetControlRotation((At-Hero.GetPawnViewLocation()).Rotation());
            if(Beat==112) Shot(TEXT("Armed"));
            if(Beat==Remote){
                const double Range=FVector::Dist(At,Target.GetActorLocation());
                if(Range>=320.) return Stop(TEXT("outside blast radius"));
                PipeDamage=FMath::RoundToInt(115.*(1.-.65*Range/320.));
            }
        }
        if(Beat<Remote+5) return;
        if(Count || Mine.IsValid() || PipeDamage<=0 || 100-Target.RelayArmor!=PipeDamage/2 ||
           150-Target.Health!=PipeDamage-PipeDamage/2) return Stop(TEXT("Z cleanup or damage"));
        if(Beat==Remote+5) Shot(TEXT("Burst"));
        if(Beat==Remote+24){ PC.SetViewTarget(Cam); PC.GetHUD()->bShowHUD=false; }
        if(Beat==Remote+88) Shot(TEXT("Empty"));
        if(Beat==Remote+92){
            UE_LOG(LogTemp,Display,TEXT("RELAYFILM pipe RMB=1 flight=1 stuck=1 Z=1 cleared=1 damage=%d"),PipeDamage);
            FPlatformMisc::RequestExit(false);
        }
    }


    void RecordCrew(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Target)
    {
        if(Step<0){ ++Step; return; }
        constexpr int32 Settle=48,Length=180,Period=Settle+Length,Down=30;
        struct FCut { const TCHAR* Name; uint8 Job,Slot; int32 Hold,Minimum; };
        static constexpr FCut Cuts[]={
            {TEXT("Wrench"),Relay::Engineer,1,4,2}, {TEXT("Injector"),Relay::Mender,1,4,2},
            {TEXT("RailPistol"),Relay::Engineer,0,4,2},
            {TEXT("Mender"),Relay::Mender,0,24,3}, {TEXT("Bastion"),Relay::Warden,0,5,1},
            {TEXT("Anchor"),Relay::Anchor,0,5,1},
            {TEXT("Swift"),Relay::Courier,0,24,3}, {TEXT("Kite"),Relay::Kite,0,42,1},
            {TEXT("Tranquilizer"),Relay::Spy,0,4,2},
            {TEXT("Weaver"),Relay::Weaver,0,56,4}, {TEXT("Flamethrower"),Relay::Pyro,0,25,4},
            {TEXT("Incendiary"),Relay::Pyro,1,4,1},
            {TEXT("TideCourier"),Relay::Courier,1,3,1}, {TEXT("TideWarden"),Relay::Warden,1,3,1},
            {TEXT("TideAnchor"),Relay::Anchor,1,3,1}, {TEXT("TideWeaver"),Relay::Weaver,1,3,1},
            {TEXT("KnotFront"),Relay::Spy,1,3,1}, {TEXT("KnotRear"),Relay::Spy,1,3,1}
        };
        const int32 Batch=CrewBatch=="Service"?0:CrewBatch=="Launch"?1:CrewBatch=="Precision"?2:
            CrewBatch=="Fire"?3:CrewBatch=="Shared"?4:INDEX_NONE;
        const bool Shared=Batch==4;
        const int32 Takes=Shared?6:3;
        if(Batch<0) return Stop(TEXT("unknown crew batch"));
        const int32 I=Step/Period,Beat=Step%Period-Settle;
        if(I>=Takes){
            if(Step%Period==4){
                UE_LOG(LogTemp,Display,TEXT("RELAYCREW_COMPLETE batch=%s version=%s iteration=%s frames=%d"),
                    *CrewBatch,*ArenaBuildLabel::Version(),*ArenaBuildLabel::Iteration(),Frames);
                if(Frames!=Takes*90 || FScreenshotRequest::IsScreenshotRequested() ||
                   !FFileHelper::SaveStringToFile(TEXT("owner ")+CrewBatch+(Shared?TEXT(" 6x90 HUD Q WHEEL LMB R Z"):TEXT(" 3x90 HUD LMB")),
                       *(Folder/TEXT("Crew.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                    return Stop(TEXT("crew completion marker"));
                FPlatformMisc::RequestExit(false);
            }
            ++Step; return;
        }
        const FCut& CutPlan=Cuts[3*Batch+I];
        const bool FromBehind=Shared && I==5;
        const FRotator TargetFacing(0,FromBehind?0.:180.,0);
        const bool Tool=Batch==0 && I<2;
        const bool Twice=Batch==0 || CutPlan.Job==Relay::Spy;
        const bool DualFeed=CutPlan.Job==Relay::Courier || (CutPlan.Job==Relay::Mender && !Tool);
        const bool Heal=Tool && CutPlan.Job==Relay::Mender;
        const auto Outcome=Heal?Relay::EToolOutcome::Heal:Relay::EToolOutcome::Barrier;
        auto Fail=[&](const TCHAR* Why){
            Stop(*FString::Printf(TEXT("crew %s %s beat=%d accepted=%d ammo=%d health=%d armor=%d barrier=%d motion=%d signals=%d charge=%d status=%d"),
                CutPlan.Name,Why,Beat,Crew.Shots,Hero.Loaded(),int32(Target.Health),Target.RelayArmor,
                int32(Target.Barrier),Crew.Motion,Crew.Signals,Crew.Charge,Crew.Status));
        };
        if(Beat==-Settle){
            Crew=FCrewProof{};
            Hero.Scorecard()->Team=0;
            Target.Scorecard()->Team=Tool?0:1;
            Mode.ResetRunner(&Hero);
            Mode.ResetRunner(&Target);
            Hero.SelectRole(CutPlan.Job);
            if(!Shared) Hero.ServerSelectWeaponSlot(CutPlan.Slot);
            Target.SelectRole(Relay::Weaver);
            Target.ServerSelectWeaponSlot(0);
            if(Target.RelayRole!=Relay::Weaver) return Fail(TEXT("target class"));
            Hero.Grace=Target.Grace=0;
            if(Heal) Target.Health=65;
            Hero.bReduced=Hero.bStableView=false;
            Hero.EffectsPreset=1;
            const double Half=Shared?(CutPlan.Job==Relay::Spy?51.:102.):Tool?78.:228.;
            Hero.SetActorLocationAndRotation(FVector(-Half,0,451),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Target.SetActorLocationAndRotation(FVector(Half,0,451),TargetFacing,false,nullptr,ETeleportType::TeleportPhysics);
            Target.GetController()->SetControlRotation(TargetFacing);
            Target.GetCharacterMovement()->StopMovementImmediately();
            Hero.GetCharacterMovement()->StopMovementImmediately();
            PC.SetViewTarget(&Hero);
            PC.GetHUD()->bShowHUD=true;
        }
        if(Target.Health>0) ArenaBotMotion::Update(Target.GetMesh(),Target.GetVelocity(),FromBehind?FVector::ForwardVector:-FVector::ForwardVector);
        if(Beat<0){
            // Compensate the pipe's upward launch at this range. Aim once,
            // preserving the player's own recoil and all post-impact motion.
            if(Shared && I==1){
                if(Beat==-44){
                    BeforeHookRules=Mode.Match->Rules.Switches;
                    BeforeHookRequest=Hero.GrappleRequest;
                    Mode.Match->Rules.Switches|=FArenaRules::OffhandGrapple;
                }
                auto Press=[&](FKey K,int32 DownFrame,int32 UpFrame){
                    if(Beat==DownFrame || Beat==UpFrame)
                        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                            Beat==DownFrame?IE_Pressed:IE_Released,Beat==DownFrame?1.f:0.f,false,FPlatformTime::Cycles64()));
                };
                Press(EKeys::T,-42,-41);
                Press(EKeys::Q,-38,-30);
                Press(EKeys::Escape,-35,-34);
                if(Beat==-36 && !Hero.bTypingChat) return Fail(TEXT("grapple chat missing"));
                if(Beat==-28 && (Hero.bTypingChat || Hero.GrappleRequest!=BeforeHookRequest || Hero.RelayWeaponSlot))
                    return Fail(TEXT("held Q escaped chat"));
                if(Beat==-26 || Beat==-24)
                    PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Q,
                        Beat==-26?IE_Pressed:IE_Released,Beat==-26?1.f:0.f,false,FPlatformTime::Cycles64()));
                if(Beat==-10 && (Hero.RelayWeaponSlot || Hero.bGrappling || Hero.bLocalGrappleWanted ||
                    Hero.GrappleRequest!=uint16(BeforeHookRequest+1)))
                    return Fail(TEXT("hook switched weapons or stayed attached"));
            }
            if(Shared && !I){
                // Chat text must not switch slots, prime a grenade or open
                // the role menu. Cancel the draft locally before the take.
                auto Type=[&](FKey K,int32 At){
                    if(Beat==At || Beat==At+1)
                        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                            Beat==At?IE_Pressed:IE_Released,Beat==At?1.f:0.f,false,FPlatformTime::Cycles64()));
                };
                if(Beat==-34) BeforeChatStock=Hero.GrenadeStock;
                Type(EKeys::T,-34);
                Type(EKeys::Q,-30);
                Type(EKeys::R,-26);
                Type(EKeys::G,-22);
                Type(EKeys::C,-18);
                Type(EKeys::Escape,-10);
                if(Beat==-14 && (!Hero.bTypingChat || Hero.ChatDraft.ToLower()!=TEXT("qrgc") ||
                   Hero.RelayWeaponSlot || Hero.PrimeStartedAt>=0.f || Hero.bLocalPriming ||
                   Hero.GrenadeStock!=BeforeChatStock || Hero.bRoleMenu))
                    return Fail(TEXT("chat consumed class input"));
                if(Beat==-4){
                    if(Hero.bTypingChat || !Hero.ChatDraft.IsEmpty() || Hero.bMenu || Hero.bRoleMenu || Hero.RelayWeaponSlot)
                        return Fail(TEXT("chat cancel"));
                    UE_LOG(LogTemp,Display,TEXT("RELAY_CHAT draft cancelled without class action"));
                }
            }
            const double Height=Shared?(CutPlan.Job==Relay::Spy?32.:18.):Tool?34.:CutPlan.Job==Relay::Warden?-18.:16.;
            PC.SetControlRotation((Target.GetActorLocation()+FVector(0,0,Height)-Hero.GetPawnViewLocation()).Rotation());
            ++Step; return;
        }
        if(Shared) return RecordShared(Mode,PC,Hero,Target,Beat,CutPlan.Job,CutPlan.Name,FromBehind);
        if(PC.GetViewTarget()!=&Hero || !PC.GetHUD()->bShowHUD || Hero.bCleanView || Hero.bMenu ||
            Hero.bRoleMenu || Hero.SettingsTimer>0 || Hero.RelayRole!=CutPlan.Job || Hero.RelayWeaponSlot!=CutPlan.Slot ||
            Hero.Health<=0 || Target.Health<=0 || Hero.Frozen || Target.Frozen || Mode.Match->bLobbyOpen ||
            Mode.Match->Warmup>0 || Hero.bReduced || Hero.bStableView || Target.ProtectedNow() ||
            (Hero.Scorecard()->Team==Target.Scorecard()->Team)!=Tool) return Fail(TEXT("inactive owner or target"));
        if(!Beat){
            Crew.Location=Hero.GetActorLocation();
            Crew.Accepted=Hero.LastAccepted;
            Crew.Ammo=Hero.Loaded();
            Crew.Health=Target.Health;
            Crew.Armor=Target.RelayArmor;
            Crew.Replies=Hero.ProofToolReplies;
            if(Target.Barrier || Target.BurningUntil>0 || Target.SlowUntil>0 ||
               (!Tool && Crew.Ammo!=Hero.ClipSize()) || (Heal && Crew.Health!=65))
                return Fail(TEXT("stale target or load"));
        }
        if(!Hero.GetActorLocation().Equals(Crew.Location,2.)) return Fail(TEXT("owner moved"));
        const bool Press=Beat==Down || (Twice && Beat==90);
        const bool Release=Beat==Down+CutPlan.Hold || (Twice && Beat==94);
        if(Press || Release){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::LeftMouseButton,
                Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(Hero.LastAccepted>Crew.Accepted){
            if(Crew.First<0) Crew.First=Beat;
            Crew.Accepted=Hero.LastAccepted;
            ++Crew.Shots;
            const int32 Start=Twice && Crew.Shots==2?90:Down;
            if(Beat<=Start || Beat>=Start+CutPlan.Hold+7) return Fail(TEXT("input window"));
            if(DualFeed){
                if(Crew.VerifiedFeeds!=Crew.Shots-1) return Fail(TEXT("previous feed never moved"));
                const auto* Gear=Hero.FindComponentByClass<UArenaGear>();
                if(!Gear) return Fail(TEXT("no feed controller"));
                Crew.ExpectedFeed=CutPlan.Job==Relay::Courier?int32(Gear->LastSwiftRight()):(Crew.Shots-1)%2;
            }
        }
        if(Beat%2==0){
            UStaticMeshComponent* Body=nullptr;
            UStaticMeshComponent* Parts[2]={};
            for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&Hero)){
                if(!Part->IsVisible() || Part->bHiddenInGame || !Part->IsAttachedTo(Hero.Eyes)) continue;
                if(Part->ComponentHasTag(TEXT("ArenaCollector"))){
                    if(Body) return Fail(TEXT("duplicate owner"));
                    Body=Part;
                }else if(Part->ComponentHasTag(TEXT("ArenaMechanism"))){
                    const int32 Index=Part->ComponentHasTag(TEXT("ArenaSwiftRight")) || Part->ComponentHasTag(TEXT("ArenaMenderLower"));
                    if(Parts[Index]) return Fail(TEXT("duplicate action"));
                    Parts[Index]=Part;
                }
            }
            const FString Expected=FString::Printf(TEXT("/Game/Pickups/Armory/SM_%s158"),CutPlan.Name);
            if(!Body || Body->bOwnerNoSee || !Body->bOnlyOwnerSee || !Body->GetStaticMesh() ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Expected ||
               !ArenaMechanismProof::Complete(Body->GetAttachParent()) || !Parts[0] ||
               bool(Parts[1])!=DualFeed) return Fail(TEXT("incomplete owner mechanism"));
            for(int32 J=0;J<(DualFeed?2:1);++J){
                const auto& Pose=Parts[J]->GetRelativeTransform();
                if(!Beat) Crew.Rest[J]=Pose;
                if(Beat>Down && !Pose.Equals(Crew.Rest[J],.01)){
                    Crew.Motion|=1<<J;
                    if(DualFeed && Crew.Shots>Crew.VerifiedFeeds && J==Crew.ExpectedFeed &&
                       Parts[1-J]->GetRelativeTransform().Equals(Crew.Rest[1-J],.01)) ++Crew.VerifiedFeeds;
                }
            }
            if(Tool || CutPlan.Job==Relay::Kite){
                const int32 Slot=Body->GetMaterialIndex(TEXT("Ion"));
                auto* Lamp=Slot<0?nullptr:Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Slot));
                if(!Lamp) return Fail(TEXT("missing live panel"));
                const auto Signal=Lamp->K2_GetVectorParameterValue(TEXT("Signal"));
                if(Tool){
                    Relay::EToolOutcome Result;
                    if(Hero.ToolPulse(Result)>.25f && Result==Outcome && Hero.ProofToolEcho>0 &&
                       Hero.ProofToolEcho==Hero.ProofToolSequence() &&
                       (Heal?Signal.G>.75f && Signal.R<.05f:Signal.B>.85f)) Crew.Signals|=Beat<90?1:2;
                }else if(!Crew.Shots && Beat>Down && Hero.LocalKiteCharge.Active() && Signal.R>=6.f) ++Crew.Charge;
            }
            if(CutPlan.Job==Relay::Weaver && !Crew.Shots && Beat>Down && Hero.SpinFraction()>.55f) ++Crew.Charge;
            const double Now=Mode.Match->GetServerWorldTimeSeconds();
            if((CutPlan.Job==Relay::Spy && Target.SlowUntil>Now) ||
               (CutPlan.Job==Relay::Pyro && Target.BurningUntil>Now && Target.Igniter.Get()==&Hero)) ++Crew.Status;
            if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("missed owner frame"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frames++),false,false);
        }
        if(Beat==Length-1){
            const int32 Loss=Crew.Health-int32(Target.Health);
            if(Crew.Shots<CutPlan.Minimum || ((Twice || CutPlan.Minimum==1) && Crew.Shots!=CutPlan.Minimum) ||
                Crew.Motion!=(DualFeed?3:1) || (DualFeed && Crew.VerifiedFeeds!=Crew.Shots))
                return Fail(TEXT("accepted fire or motion"));
            if(Tool){
                if(Crew.Signals!=3 || Hero.ProofToolReplies-Crew.Replies!=2 ||
                    (Heal?Loss!=-60:Target.Barrier!=25 || Loss!=0)) return Fail(TEXT("tool outcome"));
            }else if(Crew.Ammo-Hero.Loaded()!=Crew.Shots || Loss<=0 || Target.RelayArmor>=Crew.Armor)
                return Fail(TEXT("funded hostile contact"));
            if((CutPlan.Job==Relay::Kite || CutPlan.Job==Relay::Weaver) && (Crew.Charge<2 || Crew.First<Down+28))
                return Fail(TEXT("charge before discharge"));
            if((CutPlan.Job==Relay::Pyro || CutPlan.Job==Relay::Spy) && !Crew.Status)
                return Fail(TEXT("missing burn or slow"));
            UE_LOG(LogTemp,Display,TEXT("RELAYCREW batch=%s item=%s slot=%d first=%d accepted=%d spent=%d loss=%d armor=%d barrier=%d motion=%d signals=%d charge=%d status=%d frames=90"),
                *CrewBatch,CutPlan.Name,int32(CutPlan.Slot),Crew.First,Crew.Shots,Crew.Ammo-Hero.Loaded(),
                Loss,Crew.Armor-Target.RelayArmor,int32(Target.Barrier),Crew.Motion,Crew.Signals,Crew.Charge,Crew.Status);
        }
        ++Step;
    }

    #include "RelayOrdnanceProof.inl"

    void Record(ARelayMode& Mode,float Dt)
    {
        auto* World=Mode.GetWorld();
        auto* PC=World->GetFirstPlayerController();
        auto* Hero=PC?Cast<ARelayRunner>(PC->GetPawn()):nullptr;
        if(!Hero || !Hero->Scorecard() || !Cast<ARelayHUD>(PC->GetHUD()) ||
           !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f)) return Stop(TEXT("local Relay HUD or clock"));
        if(Step==-108 && !Stage(Mode,*PC,*Hero)) return Stop(TEXT("Relay staging"));
        auto* Mate=Partner.Get();
        auto* Cam=Camera.Get();
        if(!Mate || !Mate->GetController() || !Cam || !Mode.Match || Mode.Match->Winner>=0)
            return Stop(TEXT("lost team or camera"));

        if(Role=="Ordnance") return CheckOrdnance(Mode,*PC,*Hero,*Mate);
        if(Role=="Pipe") return RecordPipe(Mode,*PC,*Hero,*Mate);
        if(Role=="Crew") return RecordCrew(Mode,*PC,*Hero,*Mate);
        if(Role=="Prime") return RecordPrime(Mode,*PC,*Hero);
        if(Role=="Roster") return RecordRoster(Mode,*PC,*Hero,*Mate);
        if(Role=="Pyro") return RecordFire(Mode,*PC,*Hero,*Mate);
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
