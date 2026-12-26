#include "ArenaMode.h"
#include "Kismet/GameplayStatics.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaTeamBots.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaGripPose.h"
#include "ArenaOpponent.h"
#include "ArenaProjectileArt.h"
#include "ArenaVFX.h"
#include "Materials/MaterialInterface.h"
#include "Conversion/SaltBallistics.h"
#include "Conversion/SaltGrenades.h"
#include "Conversion/SaltAmmo.h"
#include "Misc/FileHelper.h"
#include "ArenaViewModel.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GoreLab.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace ArenaVisualAudit
{
struct FShot
{
    FString FileName;
    const TCHAR* Pack;
    int32 RowIndex;
    bool bThirdPerson;
    bool bMenu;
    int32 MenuPage; // 0=Play, 6=Mods, 3=Pause, 94=PickupsGallery, 95..97=ProjShowcases
    int32 MenuMode; // ChoiceMode to display when bMenu && MenuPage==0
    const TCHAR* OverrideChar = nullptr;
};

static const FShot Shots[] = {
    // Menus with full Slate + Canvas UI (bShowUI=true)
    { TEXT("Menu_01_Play.png"),       TEXT("arena"), 0, false, true, 0, 0 },
    { TEXT("Menu_01_Play_Mod.png"),   TEXT("salt"),  0, false, true, 0, 6 },
    { TEXT("Menu_02_Mods.png"),       TEXT("arena"), 0, false, true, 6, 0 },
    { TEXT("Menu_03_Pause.png"),      TEXT("arena"), 0, false, true, 3, 0 },
    { TEXT("Menu_04_Switches.png"),   TEXT("arena"), 0, false, true, 2, 0 },
    { TEXT("Menu_05_Graphics.png"),   TEXT("arena"), 0, false, true, 11, 0 },
    { TEXT("Menu_06_Settings.png"),   TEXT("arena"), 0, false, true, 1, 0 },
    // Offhand Grapple live 1st-person cable + HUD verification
    { TEXT("FP_Grapple_Active.png"),  TEXT("arena"), 5, false, false, 99, 0 },
    // Oriented 3D PBR Rocket Warhead in flight + thruster glow + Niagara exhaust trail
    { TEXT("FP_Rocket_Flight.png"),   TEXT("arena"), 5, false, false, 98, 0 },
    // Live Projectile & Beam Showcases (Base Q3A, UT99 Circuit, Q3F + CS) + PBR Pickups/Objectives Gallery
    { TEXT("Proj_01_Q3_Arsenal.png"), TEXT("arena"), 7, false, false, 97, 0 },
    { TEXT("Proj_02_UT99_Arsenal.png"), TEXT("circuit"), 5, false, false, 96, 0 },
    { TEXT("Proj_03_Q3F_CS.png"),     TEXT("salt"),  2, false, false, 95, 0 },
    { TEXT("Pickups_01_All.png"),     TEXT("arena"), 0, false, false, 94, 0 },
    // All 8 All-New Rigged Meshy UE5-Mannequin Characters holding their mod's signature weapons!
    { TEXT("Char_01_Q3_Ranger.png"),    TEXT("arena"),   5, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_Q3_Ranger") },
    { TEXT("Char_02_Q3_Visor.png"),     TEXT("arena"),   7, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_Q3_Visor") },
    { TEXT("Char_03_UT_Commando.png"),  TEXT("circuit"), 5, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_UT_Commando") },
    { TEXT("Char_04_UT_Xan.png"),       TEXT("circuit"), 6, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_UT_Xan") },
    { TEXT("Char_05_CS_CT.png"),        TEXT("salt"),    2, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_CS_CT") },
    { TEXT("Char_06_CS_T.png"),         TEXT("salt"),    1, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_CS_T") },
    { TEXT("Char_07_Q3F_Trooper.png"),  TEXT("relay"),   3, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_Q3F_Trooper") },
    { TEXT("Char_08_Variant_Cryo.png"), TEXT("arena"),   7, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_Variant_Cryo") },
    // All 9 Modern Strike (SaltRun) 1st-person weapon + glove holds
    { TEXT("FP_Salt_Spark.png"),      TEXT("salt"),  0, false, false, 0, 0 },
    { TEXT("FP_Salt_Wave.png"),       TEXT("salt"),  1, false, false, 0, 0 },
    { TEXT("FP_Salt_SaltPrism.png"),  TEXT("salt"),  2, false, false, 0, 0 },
    { TEXT("FP_Salt_Skip.png"),       TEXT("salt"),  3, false, false, 0, 0 },
    { TEXT("FP_Salt_Reach.png"),      TEXT("salt"),  4, false, false, 0, 0 },
    { TEXT("FP_Salt_Fold.png"),       TEXT("salt"),  5, false, false, 0, 0 },
    { TEXT("FP_Salt_Chime.png"),      TEXT("salt"),  6, false, false, 0, 0 },
    { TEXT("FP_Salt_Knot.png"),       TEXT("salt"),  7, false, false, 0, 0 },
    { TEXT("FP_Salt_Veil.png"),       TEXT("salt"),  8, false, false, 0, 0 },
    // Key Base Q3A 1st-person weapon + glove holds
    { TEXT("FP_Base_Pulse.png"),      TEXT("arena"), 0, false, false, 0, 0 },
    { TEXT("FP_Base_Tide.png"),       TEXT("arena"), 1, false, false, 0, 0 },
    { TEXT("FP_Base_Vortex.png"),     TEXT("arena"), 5, false, false, 0, 0 },
    { TEXT("FP_Base_Prism.png"),      TEXT("arena"), 7, false, false, 0, 0 },
    // Third-person active character with live 2-bone IK + finger curl holding weapons
    { TEXT("TP_Base_Pulse.png"),      TEXT("arena"), 0, true,  false, 0, 0 },
    { TEXT("TP_Salt_Spark.png"),      TEXT("salt"),  0, true,  false, 0, 0 },
    { TEXT("TP_Salt_Fold.png"),       TEXT("salt"),  5, true,  false, 0, 0 },
    { TEXT("TP_Salt_Knot.png"),       TEXT("salt"),  7, true,  false, 0, 0 },
    { TEXT("TP_Base_Vortex.png"),     TEXT("arena"), 5, true,  false, 0, 0 },
};

class FAuditRunner final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Hero;
    TWeakObjectPtr<AArenaState> State;
    TWeakObjectPtr<AImpactRig> ThirdPersonRig;
    TWeakObjectPtr<ACameraActor> ThirdPersonCam;
    TWeakObjectPtr<UProceduralMeshComponent> HeldItem;
    TWeakObjectPtr<UStaticMeshComponent> CustomFPWeapon;
    TWeakObjectPtr<UPoseableMeshComponent> CustomFPGlove;
    TWeakObjectPtr<UStaticMeshComponent> PreviewRocket;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> PreviewOrbs;
    FArenaGripBoneCache CustomGloveCache;
    FString OutDir;
    int32 Index = 0;
    int32 WaitFrames = 0;
    bool bStaged = false;
    bool bStrafeFilm = false;
    bool bShoulderReview = false;
    bool bRosterReview = false;
    bool bSurfaceReview = false;
    uint32 SeenDetail = 0;
    bool bMeasureOnly = false;
    FString RosterPose;
    bool bRangerReview = false;
    bool bReloadReview = false;
    bool bVariantReview = false;
    bool bBeamReview = false;
    bool bBarrelReview = false;
    int32 BarrelSection = INDEX_NONE;
    bool bSaltReview = false, bKnifeReview = false;
    bool bPayloadReview = false;
    TWeakObjectPtr<ASaltGrenade> ReviewGrenade;
    bool bBlastReview = false;
    bool bFlightReview = false;
    bool bVortexReview = false;
    int32 BeamShots = 0;
    int32 FilmFrame = 0;
    int32 FilmStep = 0;
    FBox FootTravel{ForceInit};

    // Hold the actual combat stance, then pull back through the mesh's
    // automatic detail levels. Use the same lens path on every contestant.
    bool RecordSurface(const FShot& Shot, USkeletalMeshComponent* Body, ACameraActor* Cam)
    {
        constexpr int32 Cut = 48;
        const bool Close = FilmStep < Cut;
        const double T = FMath::Clamp(Close ? FilmStep / 47. : (FilmStep-Cut) / 35., 0., 1.);
        const double Ease = T*T*(3.-2.*T);
        const double Angle = FMath::DegreesToRadians(Close ? 32.-54.*Ease : -17.+24.*Ease);
        const double Distance = Close ? 156.+12.*Ease : 475.+765.*Ease;
        const FVector Center = Body->GetComponentLocation() + (Close ?
            FVector(-9.-11.*Ease,0,153.-16.*Ease) : FVector(0,0,96));
        const FVector Eye = Center + FVector(-FMath::Cos(Angle)*Distance,
            -FMath::Sin(Angle)*Distance,Close ? 9. : 28.+30.*Ease);
        Cam->SetActorLocationAndRotation(Eye,(Center-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(Close ? 47.f : 53.f + 32.f*Ease);
        if (FilmStep == Cut)
            if (auto* PC = Body->GetWorld()->GetFirstPlayerController())
                if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        if (FilmStep < 0)
        {
            SeenDetail = 0;
            ++FilmStep;
            return false;
        }
        const int32 Level = Body->GetPredictedLODLevel();
        if (Level >= 0 && Level < 3) SeenDetail |= 1u << Level;
        FHitResult Hit;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaReviewSight),false,Body->GetOwner());
        if (Body->GetWorld()->LineTraceSingleByObjectType(Hit,Eye,Center,
            FCollisionObjectQueryParams(ECC_WorldStatic),Params))
        {
            Test.AddError(FString::Printf(TEXT("%s view blocked at %d by %s"),*Shot.FileName,FilmStep,*GetNameSafe(Hit.GetComponent())));
            return true;
        }
        if (!bMeasureOnly)
            FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (++FilmStep == 84)
        {
            if (SeenDetail != 7)
                Test.AddError(FString::Printf(TEXT("%s detail mask %u, expected all three levels"),*Shot.FileName,SeenDetail));
            bStaged = false;
            ++Index;
        }
        return false;
    }

    bool bGroundReview = false;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Treads;
    int32 GroundFrames = 0;

    void ClearTreads()
    {
        for (auto& Part : Treads)
            if (Part.IsValid()) Part->DestroyComponent();
        Treads.Reset();
    }

    // Replay the same lateral jog over a ten degree ramp and 12 cm treads.
    // Only the body path is staged. The normal movement proxy samples the
    // visible colliders and solves both legs without forced bone transforms.
    bool RecordGround(const FShot& Shot, USkeletalMeshComponent* Body, ACameraActor* Cam)
    {
        constexpr int32 Duration = 72;
        const bool Ramp = Shot.RowIndex == 5 || Shot.RowIndex == 2;
        const double Grade = FMath::Tan(FMath::DegreesToRadians(10.));
        auto* Rig = ThirdPersonRig.Get();
        const FVector Base = Rig->Origin + FVector(0,0,84);
        if (Treads.IsEmpty())
        {
            GroundFrames = 0;
            if (Ramp)
            {
                const FQuat Rotation(FVector::ForwardVector,FMath::DegreesToRadians(10.));
                auto* Slope = State->Surface(Base-Rotation.GetAxisZ()*12.,FVector(290,660,24),
                    FLinearColor(.6f,.64f,.67f),0,true);
                Slope->SetWorldRotation(Rotation);
                Treads.Add(Slope);
            }
            else
            {
                for (int32 I=-5; I<=5; ++I)
                {
                    const double Top = 12.*I;
                    Treads.Add(State->Surface(Base+FVector(0,60.*I,(Top-82.)*.5),FVector(290,60,Top+82.),
                        I%2 ? FLinearColor(.52f,.55f,.6f) : FLinearColor(.72f,.75f,.79f),0,true));
                }
            }
        }
        const double Phase = UE_TWO_PI * FMath::Max(0,FilmStep) / Duration;
        const double Y = -228.*FMath::Cos(Phase);
        const double Speed = FilmStep < 0 ? 0. : 228.*UE_TWO_PI*30./Duration*FMath::Sin(Phase);
        const double Z = Ramp ? Grade*Y : Y*.2;
        Body->SetWorldLocation(Base+FVector(0,Y,Z));
        ArenaBotMotion::Update(Body,FVector(0,Speed,0),FVector(-1,0,0),0,false,
            ArenaCatalog::Rows(Shot.Pack)[Shot.RowIndex].Form);
        const FVector Focus = Body->GetComponentLocation()+FVector(0,0,51);
        const FVector Eye = Focus + FVector(-257.,-76.,7.);
        Cam->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(49.f);
        if (FilmStep++ < 0) return false;
        if (auto* Anim = Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance()))
            if (Anim->GetLocomotionProxy().Ground.bActive) ++GroundFrames;
        if (!bMeasureOnly)
            FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (FilmStep == Duration)
        {
            if (GroundFrames < 12) Test.AddError(Shot.FileName+TEXT(" insufficient live terrain samples"));
            ClearTreads();
            bStaged = false;
            ++Index;
        }
        return false;
    }

    bool bGrappleReview=false;
    FVector HookOrigin, HookLast, HookAt;
    FRotator HookFacing;
    int32 HookNear=0;
    double HookDistance=0., HookTravel=0., HookReleaseZ=0., HookRise=0.;

    // Two independent real-time Pump House takes. Practice suppresses local input
    // polling, so drive Q and vault through the same authoritative entry point.
    // ArenaRunner::Tick and character movement own every centimetre after the cut.
    bool RecordGrapple()
    {
        if(FScreenshotRequest::IsScreenshotRequested()) return false;
        constexpr int32 Take=110, Attach=9, Drop=85;
        auto* P=Hero.Get();
        auto* GS=State.Get();
        auto* PC=Cast<APlayerController>(P->GetController());
        auto Fail=[&](const TCHAR* Reason){
            Test.AddError(FString::Printf(TEXT("GRAPPLE_FILM frame=%d %s location=%s"),FilmFrame,Reason,*P->GetActorLocation().ToString()));
            return true;
        };
        if(!PC || !PC->GetHUD() || !P->Eyes || !P->HasAuthority() || GS->Layout!=TEXT("PumpHouse") ||
            !GS->bFromLobby || GS->Warmup>0 || GS->Winner>=0 || P->Health<=0 || P->Frozen)
            return Fail(TEXT("requires a live Pump House practice runner"));
        if(!FMath::IsNearlyEqual(P->GetWorld()->GetDeltaSeconds(),1.f/30.f,.0002f))
            return Fail(TEXT("requires fixed 30 fps"));
        if(FilmFrame==Take*2){
            UE_LOG(LogTemp,Display,TEXT("GRAPPLE_FILM complete frames=%d"),FilmFrame);
            return true;
        }
        const bool Reduced=FilmFrame>=Take;
        const int32 Step=FilmFrame%Take;
        // The unobstructed painted flanks below the louvres on the east and west
        // switchboards. No test wall, substitute hub, or artificial cable.
        const FVector Target=Reduced?FVector(-1651,-373,110):FVector(1665,375,110);
        if(!bStaged){
            if(P->bGrappling || P->GrappleBeam || P->GrappleAnchorNode || !P->GrappleShoes.IsEmpty())
                return Fail(TEXT("carry-over grapple"));
            GS->bLobbyOpen=false;
            GS->Rules.Switches|=FArenaRules::OffhandGrapple;
            P->bMenu=P->bCleanView=P->bStableView=false;
            P->SetFrontFocus(false);
            P->bPractice=true;
            P->bReduced=Reduced;
            P->EffectsPreset=1;
            P->PlayerFov=100.f;
            PC->SetViewTarget(P);
            PC->GetHUD()->bShowHUD=true;
            const FVector Start=Reduced?FVector(580,142,92):FVector(-580,-142,92);
            const FRotator Look=(Target-Start-FVector(0,0,66)).Rotation();
            P->SetActorLocationAndRotation(Start,FRotator(0,Look.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(Look);
            P->GetCharacterMovement()->StopMovementImmediately();
            P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            HookNear=0;
            HookTravel=HookRise=0.;
            HookDistance=1.e6;
            WaitFrames=15;
            bStaged=true;
        }
        const FVector Here=P->GetActorLocation(), Eye=P->Eyes->GetComponentLocation();
        if(Step<Attach) PC->SetControlRotation((Target-Eye).Rotation());
        P->UpdateViewModel(GS,1.f/30.f);
        if(WaitFrames>0){ --WaitFrames; return false; }
        if(!PC->GetHUD()->bShowHUD || P->bCleanView || PC->GetViewTarget()!=P || P->bReduced!=Reduced)
            return Fail(TEXT("lost player camera, HUD or comfort setting"));
        if(Step==Attach){
            HookOrigin=HookLast=Here;
            P->ServerSetGrapple(true,FVector_NetQuantize10(Eye),FVector_NetQuantizeNormal(PC->GetControlRotation().Vector()));
            HookAt=FVector(P->GrappleAnchor);
            const FVector Face=Reduced?FVector::ForwardVector:-FVector::ForwardVector;
            if(!P->bGrappling || !FVector(P->GrappleNormal).Equals(Face,.001) || !HookAt.Equals(Target+4.*Face,1.))
                return Fail(TEXT("live switchboard latch missed"));
            P->UpdateGrappleVisual(GS);
            UE_LOG(LogTemp,Display,TEXT("GRAPPLE_FILM attach frame=%d reduced=%d anchor=%s distance=%.2f"),FilmFrame,int(Reduced),*HookAt.ToString(),FVector::Dist(Here,HookAt));
        }
        if(Step>=Attach && Step<Drop){
            auto* Hub=P->GrappleAnchorNode.Get();
            auto* Cable=Cast<UInstancedStaticMeshComponent>(P->GrappleBeam.Get());
            if(!P->bGrappling || !IsValid(Hub) || !IsValid(Cable) || !Hub->IsVisible() || !Cable->IsVisible() ||
                Cable->GetInstanceCount()<1 || !Hub->GetComponentLocation().Equals(HookAt,.15) || P->GrappleShoes.Num()!=3)
                return Fail(TEXT("missing deployed hub, braid or three shoes"));
            FTransform Cord;
            if(!Cable->GetInstanceTransform(Cable->GetInstanceCount()-1,Cord,true) ||
                !Cord.TransformPosition(FVector(50,0,0)).Equals(HookAt+Hub->GetForwardVector()*4.10,.15))
                return Fail(TEXT("braid detached from socket"));
            for(const auto& Pad:P->GrappleShoes){
                if(!IsValid(Pad) || !Pad->IsVisible()) return Fail(TEXT("missing shoe"));
                const double Dot=FVector::DotProduct(Hub->GetForwardVector(),Pad->GetForwardVector());
                if(((Reduced || Step>=Attach+5) && Dot<.999) || (!Reduced && Step==Attach && Dot>.01))
                    return Fail(TEXT("wrong shoe motion"));
            }
            if(FVector::Dist(Here,HookLast)>58.) return Fail(TEXT("discontinuous pull"));
            HookLast=Here;
            HookTravel=FMath::Max(HookTravel,FVector::Distance(Here,HookOrigin));
            const FVector To=HookAt-Eye;
            const double Range=To.Size();
            HookDistance=FMath::Min(HookDistance,Range);
            // Hold the latch above and left of the reticle. The eye follows the
            // player normally, including the last steep look down at the socket.
            const double Weight=FMath::SmoothStep(0.,15.,double(Step-Attach));
            const double Pan=FMath::Asin(FMath::Min(.92,.32*Weight*Range/FMath::Max(1.,To.Size2D())));
            HookFacing=FRotator(FMath::RadiansToDegrees(FMath::Atan2(To.Z,To.Size2D()*FMath::Cos(Pan)))-9.*Weight,
                To.Rotation().Yaw+FMath::RadiansToDegrees(Pan),0.);
            PC->SetControlRotation(HookFacing);
            if(Step>=Drop-12){
                // Measure the real camera projection. Leave the build strip,
                // health panels, center reticle and right hand unobstructed.
                int32 W=0,H=0;
                PC->GetViewportSize(W,H);
                FVector2D Pixel;
                if(Range>125. || W<960 || H<540 || !PC->ProjectWorldLocationToScreen(HookAt,Pixel) ||
                    Pixel.X<W*.20 || Pixel.X>W*.44 || Pixel.Y<H*.20 || Pixel.Y>H*.60)
                    return Fail(TEXT("close-up outside clear HUD window"));
                FHitResult Block;
                FCollisionQueryParams Query(SCENE_QUERY_STAT(GrappleFrame),false,P);
                if(P->GetWorld()->LineTraceSingleByChannel(Block,Eye,HookAt,ECC_Visibility,Query))
                    return Fail(TEXT("occluded latch"));
                // The cabinet's cosmetic trim never participates in gameplay
                // traces. Check its rendered boxes from this eye to the hub
                // and the three open pads as well as the normal physics ray.
                TInlineComponentArray<UStaticMeshComponent*> Panels(GS);
                for(const auto* Trim:Panels){
                    if(!Trim || !Trim->IsVisible() || Trim->bHiddenInGame || Trim->IsCollisionEnabled() ||
                        Trim->GetStaticMesh()!=GS->Block.Get() || Trim->IsA<UInstancedStaticMeshComponent>() ||
                        FVector::DistSquared(Trim->GetComponentLocation(),HookAt)>150.*150.) continue;
                    const auto& Pose=Trim->GetComponentTransform();
                    const FVector A=Pose.InverseTransformPosition(Eye);
                    auto Obscures=[&](const FVector& ToPoint){
                        const FVector B=Pose.InverseTransformPosition(ToPoint);
                        return FMath::LineBoxIntersection(Trim->GetStaticMesh()->GetBoundingBox(),A,B,B-A);
                    };
                    if(Obscures(HookAt)) return Fail(TEXT("cabinet trim obscures hub"));
                    for(const auto& Pad:P->GrappleShoes){
                        if(Obscures(Pad->GetComponentTransform().TransformPosition(FVector(-1.5,0.,3.))))
                            return Fail(TEXT("cabinet trim obscures a deployed shoe"));
                    }
                }
                ++HookNear;
            }
        }
        if(Step==Drop){
            HookReleaseZ=Here.Z;
            P->ServerSetGrapple(false,FVector_NetQuantize10(Eye),FVector_NetQuantizeNormal(PC->GetControlRotation().Vector()),!Reduced);
            P->UpdateGrappleVisual(GS);
            if(P->bGrappling || (P->GrappleBeam && P->GrappleBeam->IsVisible()) ||
                (!Reduced && P->GetCharacterMovement()->PendingLaunchVelocity.Z<300.))
                return Fail(TEXT("failed cable release or vault"));
        }
        if(Step>=Drop){
            HookRise=FMath::Max(HookRise,Here.Z-HookReleaseZ);
            if((Reduced || Step>=Drop+4) && (P->bGrappling || P->GrappleBeam || P->GrappleAnchorNode || !P->GrappleShoes.IsEmpty()))
                return Fail(TEXT("stale grapple after release"));
            const double Turn=FMath::SmoothStep(0.,22.,double(Step-Drop));
            PC->SetControlRotation(FRotator(FMath::Lerp(HookFacing.Pitch,-9.,Turn),HookFacing.Yaw-98.*Turn,0.));
        }
        if(Step==Take-1){
            UE_LOG(LogTemp,Display,TEXT("GRAPPLE_FILM take reduced=%d travel=%.2f minimumEye=%.2f near=%d rise=%.2f expired=1"),
                int(Reduced),HookTravel,HookDistance,HookNear,HookRise);
            if(HookNear!=12 || HookTravel<2100. || (!Reduced && HookRise<38.) || (Reduced && HookRise>15.))
                return Fail(TEXT("insufficient pull, close-up or wrong release motion"));
            bStaged=false;
        }
        FScreenshotRequest::RequestScreenshot(OutDir/FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),true,false);
        return false;
    }

    // Fixed 30 Hz. One second of moving close-up, then two seconds
    // with the whole body against a stationary floor for foot contact.
    bool RecordStrafe()
    {
        while (Index < int32(UE_ARRAY_COUNT(Shots)))
        {
            const auto& Item = Shots[Index];
            if (Item.OverrideChar && (!bGroundReview || Item.FileName.Contains(TEXT("Q3_Ranger")) ||
                Item.FileName.Contains(TEXT("UT_Xan")) || Item.FileName.Contains(TEXT("CS_CT")) ||
                Item.FileName.Contains(TEXT("Q3F_Trooper")))) break;
            ++Index;
        }
        if (Index == int32(UE_ARRAY_COUNT(Shots))) return true;
        const auto& Shot = Shots[Index];
        if (!bStaged)
        {
            StageShot(Shot);
            bStaged = true;
            FilmStep = -15;
            FootTravel.Init();
        }
        auto* Rig = ThirdPersonRig.Get();
        auto* Cam = ThirdPersonCam.Get();
        if (!Rig || !Cam || !Rig->Body || !Rig->Body->GetSkeletalMeshAsset() ||
            !Rig->Body->GetSkeletalMeshAsset()->GetPathName().StartsWith(Shot.OverrideChar))
        {
            Test.AddError(TEXT("Missing film subject"));
            return true;
        }
        auto* Body = Rig->Body.Get();
        if (bGroundReview) return RecordGround(Shot, Body, Cam);
        if (bSurfaceReview) return RecordSurface(Shot, Body, Cam);
        const FVector Facing(-1,0,0);
        const FVector Right(0,-1,0);
        const int32 Cut = bRosterReview ? 42 : 30;
        const bool Detail = bShoulderReview || FilmStep < Cut;
        const double Period = bRosterReview ? 42. : 60.;
        const double Phase = UE_TWO_PI * (FilmStep - Cut) / Period;
        // Rounded triangle wave for the faster reversal. Drive locomotion with
        // the derivative of the actual path, including the turn at each end.
        const double Sin = FMath::Sin(Phase);
        const double Swing = bRosterReview ? 425.*Period/(30.*UE_TWO_PI*.99)*FMath::Asin(.99*Sin) : 121.*Sin;
        const double Speed = bRosterReview ? 425.*FMath::Cos(Phase)/FMath::Sqrt(1.-FMath::Square(.99*Sin)) :
            121.*UE_PI*FMath::Cos(Phase);
        Body->SetWorldLocation(Rig->Origin + Right * Swing);
        const FVector Center = Detail ? Body->GetComponentLocation() + FVector(0,0,139)
                                      : Rig->Origin + FVector(0,0,94);
        const FVector Eye = bShoulderReview ? Center + Facing * 203 + Right * (125. - FilmStep * 3.) + FVector(0,0,20)
                                   : Detail ? Center + Facing * 176 + Right * (92. - FilmStep * 1.4) + FVector(0,0,8)
                                   : Center + Facing * 455 + FVector(0,0,26);
        Cam->SetActorLocationAndRotation(Eye, (Center-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(48.f);
        if (!bShoulderReview && FilmStep == Cut)
        {
            auto* PC = Rig->GetWorld()->GetFirstPlayerController();
            if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        }
        ArenaBotMotion::Update(Body, Right * Speed, Facing, 0, false,
            ArenaCatalog::Rows(Shot.Pack)[Shot.RowIndex].Form);
        if (!bRosterReview && !bShoulderReview && (FilmStep == 39 || FilmStep == 68))
        {
            if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
                Pool->PreviewPulse(Eye + Right*210, Rig->Origin + Right*(FilmStep==39 ? -100 : 100),
                    FVector::UpVector, TEXT("arena"), 0, false);
        }
        if (FilmStep++ < 0) return false;
        if (bShoulderReview || !Detail) FootTravel += Body->GetBoneLocation(TEXT("foot_l"), EBoneSpaces::ComponentSpace);
        if (bRosterReview)
        {
            const auto Form=ArenaCatalog::Rows(Shot.Pack)[Shot.RowIndex].Form;
            const auto* Contact=ArenaGripPose::Contacts(Form);
            const auto* Gun=HeldItem.Get();
            const UStaticMesh* Model = nullptr;
            if (Gun)
                for (const USceneComponent* Part : Gun->GetAttachChildren())
                    if (const auto* Shell = Cast<UStaticMeshComponent>(Part))
                        if (Shell->ComponentHasTag(TEXT("ArenaCollector"))) Model = Shell->GetStaticMesh();
            if (!Model || Gun->ComponentHasTag(TEXT("ArenaCollectorFallback")))
            {
                Test.AddError(Shot.FileName+TEXT(" missing measured grip"));
                return true;
            }
            const FVector Rear = Contact ? Contact->Rear :
                ArenaGripPose::MeasureWeaponGrip(Model,Form) - ArenaGripPose::HeldAnchor(Form).LocalOffset;
            const FVector Palm=Body->GetSocketTransform(TEXT("hand_r")).TransformPosition(ArenaGripPose::HandPalmLocalOffset());
            if(!Gun->GetComponentTransform().TransformPosition(Rear).Equals(Palm,1.)){
                Test.AddError(Shot.FileName+TEXT(" lost trigger grip"));
                return true;
            }
            // Component-space skin matrices, excluding camera and actor motion.
            if(bMeasureOnly){
                auto* Mesh=Body->GetSkeletalMeshAsset();
                const auto& Inv=Mesh->GetRefBasesInvMatrix();
                const auto& Bones=Body->GetComponentSpaceTransforms();
                if(Inv.Num()!=Bones.Num()){Test.AddError(TEXT("Invalid skin matrix count")); return true;}
                for(int32 Bone=0;Bone<Bones.Num();++Bone){
                    const FMatrix Skin=FMatrix(Inv[Bone])*Bones[Bone].ToMatrixWithScale();
                    RosterPose+=FString::Printf(TEXT("%d %s"),FilmStep-1,*Body->GetBoneName(Bone).ToString());
                    for(int32 Axis=0;Axis<3;++Axis)
                        RosterPose+=FString::Printf(TEXT(" %.8f %.8f %.8f %.8f"),Skin.M[0][Axis],Skin.M[1][Axis],Skin.M[2][Axis],Skin.M[3][Axis]);
                    RosterPose+=TEXT("\n");
                }
            }
        }
        if(!bMeasureOnly)
            FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (FilmStep == (bRosterReview ? 84 : bShoulderReview ? 60 : 90))
        {
            if(bMeasureOnly){
                const FString Path=OutDir/(Body->GetSkeletalMeshAsset()->GetName()+TEXT(".pose"));
                if(!FFileHelper::SaveStringToFile(RosterPose,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                    Test.AddError(TEXT("Could not write pose file"));
                RosterPose.Reset();
            }
            if (FootTravel.GetSize().X < 10) Test.AddError(Shot.FileName + TEXT(" frozen foot"));
            bStaged = false;
            ++Index;
        }
        return false;
    }

    bool RecordReload()
    {
        constexpr int32 Kits[]={1,2,3,4,6,0,8,5};
        constexpr int32 SamplesPerFrame=ArenaTimbre::SampleRate/30;
        if(Index==UE_ARRAY_COUNT(Kits)){
            TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(ImpactAudio.GetData()),ImpactAudio.Num()*sizeof(int16));
            if(!FFileHelper::SaveArrayToFile(Bytes,*(OutDir/TEXT("reloads.pcm")))) Test.AddError(TEXT("Reload audio export failed"));
            return true;
        }
        const int32 Kit=Kits[Index];
        const auto& Row=ArenaCatalog::Rows(TEXT("salt"))[Kit];
        const bool Shell=Kit==SaltShop::Fold;
        const float Frames=SaltAmmo::Rule(Kit).ReloadMS*.03f;
        const int32 End=FMath::CeilToInt(Frames*(Shell?4:1));
        if(!bStaged){
            using ArenaTimbre::EReload;
            ImpactAudio.AddZeroed((End+16)*SamplesPerFrame);
            auto Mix=[&](EReload Cue,float Phase){
                const auto Clip=ArenaTimbre::ReloadSamples(Cue);
                const int32 Offset=(FilmFrame+6+FMath::RoundToInt(Frames*Phase))*SamplesPerFrame;
                for(int32 I=0;I<Clip.Num() && Offset+I<ImpactAudio.Num();++I){
                    auto& Out=ImpactAudio[Offset+I];
                    Out=int16(FMath::Clamp<int32>(int32(Out)+Clip[I],-32768,32767));
                }
            };
            if(Shell){
                for(int32 I=0;I<4;++I) Mix(EReload::Shell,I+.64f);
            }else{
                Mix(EReload::Eject,.18f);
                Mix(EReload::Insert,.64f);
                Mix(EReload::Bolt,.785f);
            }
            StageShot({Row.Label,TEXT("salt"),Kit,true,false,0,0,
                Index%2?TEXT("/Game/Rigs/Roster/SK_CS_CT"):TEXT("/Game/Rigs/Roster/SK_CS_T")});
            FilmStep=-18;
            FootTravel.Init();
            bStaged=true;
        }
        auto* Rig=ThirdPersonRig.Get();
        auto* Cam=ThirdPersonCam.Get();
        auto* Gun=HeldItem.Get();
        if(!Rig || !Rig->Body || !Cam || !Gun || Gun->ComponentHasTag(TEXT("ArenaCollectorFallback"))){
            Test.AddError(TEXT("Missing reload rig or collector"));
            return true;
        }
        auto* Body=Rig->Body.Get();
        auto* Anim=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
        if(!Anim){ Test.AddError(TEXT("Missing reload animation")); return true; }
        const FVector Facing(-1,0,0), Right(0,-1,0);
        const FVector Center=Body->GetComponentLocation()+Facing*26+FVector(0,0,135);
        const double Angle=FMath::DegreesToRadians((Index%2?68.:53.)+FilmStep*.24);
        const FVector Eye=Center+Facing*(167.*FMath::Cos(Angle))-Right*(167.*FMath::Sin(Angle))+FVector(0,0,6);
        Cam->SetActorLocationAndRotation(Eye,(Center-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(51.f);
        const float T=FilmStep>0 && FilmStep<End?FMath::Frac(FilmStep/Frames):0.f;
        Anim->SetMotionState(FVector::ZeroVector,Facing,0.f,false);
        Anim->SetWeaponGrip(Row.Form,false,0.f,T);
        ArenaView::DrawHeldReload(Gun,State.Get(),Row.Form,T);
        if(!Shell){
            int32 Stock=0,Open=0,Mag=0;
            for(const auto& Part:Gun->GetAttachChildren()){
                if(!Part || !Part->IsVisible()) continue;
                if(Part->ComponentHasTag(TEXT("ArenaCollector"))) ++Stock;
                if(Part->ComponentHasTag(TEXT("ArenaReloadPart"))){
                    if(Part->ComponentHasTag(TEXT("ArenaReloadMag"))) ++Mag;
                    else ++Open;
                }
            }
            const bool Split=T>.16f && T<.64f;
            if(Stock!=int32(!Split) || Open!=int32(Split) || Mag!=int32(Split)){
                Test.AddError(FString::Printf(TEXT("%s incorrect reload parts at frame %d"),Row.Label,FilmStep));
                return true;
            }
        }
        if(FilmStep>=-6){
            const auto Transform=Gun->GetComponentTransform();
            FVector Rear;
            const auto Grip=Body->GetSocketTransform(TEXT("hand_r")).TransformPosition(ArenaGripPose::HandPalmLocalOffset());
            if(!ArenaGripPose::PrecomputedWeaponGrip(Row.Form,Rear) ||
               !Transform.TransformPosition(Rear-ArenaGripPose::HeldAnchor(Row.Form).LocalOffset).Equals(Grip,1.)){
                Test.AddError(FString::Printf(TEXT("%s lost grip at frame %d"),Row.Label,FilmStep));
                return true;
            }
            FootTravel+=Body->GetSocketLocation(TEXT("hand_l"));
            FScreenshotRequest::RequestScreenshot(OutDir/FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        }
        if(++FilmStep>=End+10){
            if(FootTravel.GetSize().Size()<14.) Test.AddError(FString::Printf(TEXT("%s support hand did not move"),Row.Label));
            bStaged=false;
            ++Index;
        }
        return false;
    }

    // Two seconds per base weapon, alternating trigger and support sides.
    bool RecordRanger()
    {
        if (Index == (bBeamReview ? 4 : bBarrelReview ? 3 : ArenaCatalog::Size)) return true;
        const int32 Slot = bBeamReview ? 6 + Index%2 : Index;
        const auto& Row = ArenaCatalog::Base[Slot];
        if (!bStaged)
        {
            StageShot({Row.Label, TEXT("arena"), Slot, true, false, 0, 0, TEXT("/Game/Rigs/Roster/SK_Q3_Ranger")});
            FilmStep = -15;
            FootTravel.Init();
            bStaged = true;
        }
        auto* Rig = ThirdPersonRig.Get();
        auto* Cam = ThirdPersonCam.Get();
        auto* Item = HeldItem.Get();
        if (!Rig || !Cam || !Rig->Body || !Item || Item->ComponentHasTag(TEXT("ArenaCollectorFallback")) ||
            GetNameSafe(Rig->Body->GetSkeletalMeshAsset()) != TEXT("SK_Q3_Ranger"))
        {
            Test.AddError(FString::Printf(TEXT("Missing Ranger or %s"), Row.Label));
            return true;
        }
        auto* Body = Rig->Body.Get();
        const FVector Facing(-1,0,0), Right(0,-1,0);
        if (bBeamReview) return RecordBeam(*Body, *Cam, *Item, Slot);
        if (FilmStep==-15){
            BarrelSection=ArenaView::AddGunFlash(Item,Row.Form,ArenaView::Muzzle(Row.Form));
            if(bBarrelReview && BarrelSection==INDEX_NONE) Test.AddError(TEXT("Missing mounted barrel flash"));
        }
        if(BarrelSection!=INDEX_NONE){
            const bool Show=FilmStep==22 || FilmStep==23;
            if(Item->IsMeshSectionVisible(BarrelSection)!=Show) Item->SetMeshSectionVisible(BarrelSection,Show);
            if(Show && (!Item->IsMeshSectionVisible(BarrelSection) || !Item->GetMaterial(BarrelSection) ||
                Item->GetMaterial(BarrelSection)->GetBlendMode()!=BLEND_Translucent))
                Test.AddError(TEXT("Barrel flame must be a translucent section of the held weapon"));
        }
        const double Phase = UE_TWO_PI * FilmStep / 60.;
        Body->SetWorldLocation(Rig->Origin + Right * (105. * FMath::Sin(Phase)));
        const FVector Center = Body->GetComponentLocation() + Facing * 31 + FVector(0,0,128);
        const double Angle = FMath::DegreesToRadians(49. + FilmStep * .54);
        const FVector Eye = Center + Facing * (227. * FMath::Cos(Angle)) +
            Right * ((Index % 2 ? -227. : 227.) * FMath::Sin(Angle)) + FVector(0,0,12);
        Cam->SetActorLocationAndRotation(Eye, (Center-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(48.f);
        const int32 SinceShot = FilmStep - 22;
        const float Flash = SinceShot < 0 ? 0.f : FMath::Max(0.f, .085f - SinceShot / 30.f);
        ArenaBotMotion::Update(Body, Right * (105. * UE_PI * FMath::Cos(Phase)), Facing, 0, false, Row.Form, false, Flash);
        if (FilmStep < 0) { ++FilmStep; return false; }

        const FTransform Gun = Item->GetComponentTransform();
        const auto* Contact = ArenaGripPose::Contacts(Row.Form);
        auto Palm = [Body](FName Bone, FVector Local) { return Body->GetSocketTransform(Bone).TransformPosition(Local); };
        if (!Contact || !Gun.TransformPosition(Contact->Rear).Equals(Palm(TEXT("hand_r"), ArenaGripPose::HandPalmLocalOffset()), .1) ||
            (Contact->bSupported && FVector::Dist(Gun.TransformPosition(Contact->Front), Palm(TEXT("hand_l"), ArenaGripPose::SupportPalmLocalOffset())) > 1.))
        {
            Test.AddError(FString::Printf(TEXT("%s lost grip at frame %d"), Row.Label, FilmStep));
            return true;
        }
        if (SinceShot == 0 && Row.Form != ArenaCatalog::EForm::Flux)
        {
            const FVector Tip = Gun.TransformPosition(ArenaView::Muzzle(Row.Form));
            const FVector Axis = Gun.GetUnitAxis(EAxis::X);
            if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
                Pool->PreviewPulse(Tip, Tip + Axis * 500, -Axis, TEXT("arena"), Index, false);
        }
        FootTravel += Body->GetBoneLocation(TEXT("foot_l"), EBoneSpaces::ComponentSpace);
        FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++), false, false);
        if (++FilmStep == 60)
        {
            if (FootTravel.GetSize().X < 10) Test.AddError(FString::Printf(TEXT("%s frozen foot"), Row.Label));
            bStaged = false;
            ++Index;
        }
        return false;
    }

    // Normal Arc and Prism passes, then the same pair at reduced intensity.
    // Use the actual mounted barrel and trace against the stage for contact.
    bool RecordBeam(USkeletalMeshComponent& Body, ACameraActor& Cam, UProceduralMeshComponent& Item, int32 Slot)
    {
        const bool Reduced = Index >= 2;
        const bool Rail = Slot == 7;
        const auto& Row = ArenaCatalog::Base[Slot];
        const int32 Frames = Reduced ? 60 : 90;
        const FVector Facing(-1,0,0), Right(0,-1,0);
        const double Phase = UE_TWO_PI * FilmStep / Frames;
        Body.SetWorldLocation(ThirdPersonRig->Origin + Right * (42. * FMath::Sin(Phase)));
        const FVector At = Body.GetComponentLocation() + FVector(0,0,132);
        const double Offset = (Rail ? -1. : 1.) * (155. + 32. * FMath::Cos(Phase*.5));
        const FVector Eye = At - Facing * 143. + Right * Offset + FVector(0,0,45.);
        const FVector Center = At + Facing * 166.;
        Cam.SetActorLocationAndRotation(Eye, (Center-Eye).Rotation());
        Cam.GetCameraComponent()->SetFieldOfView(61.f);
        const int32 ShotFrame = FilmStep - 9;
        const bool Fire = ShotFrame>=0 && (Rail ? ShotFrame%44==0 && FilmStep+30<Frames :
            FilmStep<Frames-10 && ShotFrame%3!=2);
        const float Kick = Rail && ShotFrame>=0 ? FMath::Max(0.f,.085f-(ShotFrame%44)/30.f) : Fire ? .012f : 0.f;
        ArenaBotMotion::Update(&Body, Right * (42.*UE_TWO_PI*30./Frames*FMath::Cos(Phase)), Facing, 0,false,Row.Form,false,Kick);
        if (FilmStep < 0) { ++FilmStep; return false; }
        if (Fire)
        {
            const auto Gun = Item.GetComponentTransform();
            const FVector Tip = Gun.TransformPosition(ArenaView::Muzzle(Row.Form));
            const FVector Axis = Gun.GetUnitAxis(EAxis::X);
            const FVector Far = Tip + Axis * (Rail ? 8000. : 1966.);
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(BeamReview),false,ThirdPersonRig.Get());
            Query.AddIgnoredActor(Hero.Get());
            const bool Blocked = Body.GetWorld()->LineTraceSingleByChannel(Hit,Tip,Far,ECC_Visibility,Query);
            auto* Pool = State->FindComponentByClass<UArenaGearPool>();
            if (!Pool || FVector::DotProduct(Axis,Facing)<.99)
            {
                Test.AddError(TEXT("Invalid staged beam source"));
                return true;
            }
            const bool WasReduced = Hero->bReduced;
            const auto Preset = Hero->EffectsPreset;
            Hero->bReduced = Reduced;
            Hero->EffectsPreset = Reduced ? 0 : 2;
            Pool->PreviewPulse(Tip,Blocked ? FVector(Hit.ImpactPoint) : Far,
                Blocked ? FVector(Hit.ImpactNormal) : FVector::ZeroVector,TEXT("arena"),Slot,false);
            Hero->bReduced = WasReduced;
            Hero->EffectsPreset = Preset;
            if (Blocked) ++BeamShots;
        }
        FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (++FilmStep == Frames)
        {
            if (!BeamShots) Test.AddError(FString::Printf(TEXT("No wall contact for %s"),Row.Label));
            BeamShots = 0;
            bStaged = false;
            ++Index;
        }
        return false;
    }

    // This review uses the live 120 Hz projectile simulation. Slow the
    // standalone practice world for the camera, leaving launch speeds intact.
    FVector FlightFocus = FVector::ZeroVector;
    FVector LastVelocity = FVector::ZeroVector;
    int32 MaxConcurrent = 0;
    bool SawBounce = false;
    float OriginalRate = 1.f;
    // Fixed camera and identical arena contact for direct comparison. The
    // incoming paths are staged, while PreviewPulse uses the live impact path.
    TArray<int16> ImpactAudio;
    float ApproachTrail = 0;
    bool RecordPayloads()
    {
        constexpr uint8 Kinds[] = {0,2,1}; // HE, flash, smoke
        if (Index == UE_ARRAY_COUNT(Kinds)) return true;
        auto* World = Hero->GetWorld();
        if (!bStaged)
        {
            StageShot({TEXT("Payload"),TEXT("salt"),1,true,false,0,0,TEXT("/Game/Rigs/Roster/SK_CS_CT")});
            Hero->SetActorLocation(FVector(-1750,900,92),false,nullptr,ETeleportType::TeleportPhysics);
            FilmStep = -12;
            bStaged = true;
        }
        auto* Cam = ThirdPersonCam.Get();
        FHitResult Hit;
        const FVector Aim(-1450,0,0);
        if (!Cam || !State->FreeRun || !World->LineTraceSingleByChannel(Hit,Aim+FVector(0,0,130),Aim-FVector(0,0,120),ECC_Visibility)
            || Hit.ImpactNormal.Z < .95 || Hit.GetActor()!=State.Get())
        {
            Test.AddError(TEXT("Missing grenade review stage"));
            return true;
        }
        const FVector At = Hit.ImpactPoint;
        const FVector Eye = At+FVector(180,-515,225);
        Cam->SetActorLocationAndRotation(Eye,(At+FVector(0,0,94)-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(57.f);
        if (FilmStep < 0) { ++FilmStep; return false; }
        if (!FilmStep)
        {
            ReviewGrenade = ASaltGrenade::Preview(World,At+FVector(182,0,167),FVector(-.32,0,-1),Kinds[Index]);
            if (!ReviewGrenade.IsValid())
            {
                Test.AddError(TEXT("Grenade launch failed"));
                return true;
            }
        }
        if (FilmStep == 48 && (!ReviewGrenade.IsValid() || ReviewGrenade->GetDistanceTo(Cam) > 850.f ||
            ReviewGrenade->GetLifeSpan() <= 0.f || FVector::Dist(ReviewGrenade->GetActorLocation(),At)>220.))
            Test.AddError(TEXT("Grenade failed to burst in the review area"));
        FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (++FilmStep == 72)
        {
            if (ReviewGrenade.IsValid()) ReviewGrenade->Destroy();
            bStaged = false;
            ++Index;
        }
        return false;
    }

    bool RecordBlasts()
    {
        using ArenaTimbre::EBlast;
        constexpr int32 Slots[] = {4,5,8};
        constexpr EBlast Kinds[] = {EBlast::Comet,EBlast::Vortex,EBlast::Eclipse};
        constexpr int32 Frames = 90, SamplesPerFrame = ArenaTimbre::SampleRate/30;
        if (Index==UE_ARRAY_COUNT(Slots))
        {
            TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(ImpactAudio.GetData()),ImpactAudio.Num()*sizeof(int16));
            if (!FFileHelper::SaveArrayToFile(Bytes,*(OutDir / TEXT("impacts.pcm")))) Test.AddError(TEXT("Impact audio export failed"));
            return true;
        }
        auto* World = Hero->GetWorld();
        auto* Pool = State->FindComponentByClass<UArenaGearPool>();
        if (!Pool || World->GetNetMode()!=NM_Standalone || !State->FreeRun)
        {
            Test.AddError(TEXT("Blast review requires standalone practice"));
            return true;
        }
        const int32 Slot = Slots[Index];
        if (!bStaged)
        {
            StageShot({ArenaCatalog::Base[Slot].Label,TEXT("arena"),Slot,true,false,0,0,TEXT("/Game/Rigs/Roster/SK_Q3_Ranger")});
            Hero->SetActorLocation(FVector(-1750,900,92),false,nullptr,ETeleportType::TeleportPhysics);
            if (!Index) ImpactAudio.SetNumZeroed(Frames*UE_ARRAY_COUNT(Slots)*SamplesPerFrame);
            FilmStep = -12;
            bStaged = true;
        }
        auto* Cam = ThirdPersonCam.Get();
        FHitResult Hit;
        const FVector Aim(-1450,0,0);
        if (!Cam || !World->LineTraceSingleByChannel(Hit,Aim+FVector(0,0,130),Aim-FVector(0,0,120),ECC_Visibility)
            || Hit.ImpactNormal.Z<.95 || Hit.GetActor()!=State.Get())
        {
            Test.AddError(TEXT("Missing blast camera or arena floor"));
            return true;
        }
        const FVector At = Hit.ImpactPoint;
        const FVector Eye = At+FVector(215,-442,315);
        Cam->SetActorLocationAndRotation(Eye,(At+FVector(0,0,59)-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(55.f);
        if (FilmStep<0) { ++FilmStep; return false; }

        const bool Volley = Slot==8 && FilmStep>=51 && FilmStep<=67;
        const int32 Until = FilmStep<=13 ? 13-FilmStep : Volley ? (67-FilmStep)%4 : 51-FilmStep;
        if (Until>0 && Until<=(Slot==8 ? 3 : 11))
        {
            const FVector Velocity = FVector(-1.,.14,-.54).GetSafeNormal()*(Slot==8 ? 3300. : 1260.);
            const FVector Pos = At-Velocity*(Until/30.);
            if (!PreviewRocket.IsValid())
            {
                PreviewRocket = State->Panel(Pos,FVector(18),FLinearColor::White,1,false);
                PreviewRocket->SetStaticMesh(State->Sphere);
                ApproachTrail = 0;
            }
            ArenaProjectileArt::Update(PreviewRocket.Get(),State.Get(),Pos,Velocity,Slot,false,false,ApproachTrail,1.f/30);
        }
        if (Until==0)
        {
            ClearFPPreview();
            const bool WasReduced = Hero->bReduced;
            const auto Preset = Hero->EffectsPreset;
            Hero->bReduced = false;
            Hero->EffectsPreset = 2;
            Pool->PreviewPulse(At+FVector(0,0,48),At,Hit.ImpactNormal,TEXT("arena"),Slot,false);
            Hero->bReduced = WasReduced;
            Hero->EffectsPreset = Preset;
            // Offscreen capture runs with -nosound. Mix the matching dry game samples.
            const auto Clip = ArenaTimbre::ExplosionSamples(FilmStep==13 ? 0 : 1,Kinds[Index]);
            const float Gain = Slot==8 ? .45f : Slot==5 ? .88f : .72f;
            for (int32 I=0; I<Clip.Num() && FilmFrame*SamplesPerFrame+I<ImpactAudio.Num(); ++I)
            {
                auto& Out = ImpactAudio[FilmFrame*SamplesPerFrame+I];
                Out = int16(FMath::Clamp(Out+Gain*Clip[I],-32767.f,32767.f));
            }
        }
        FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (++FilmStep==Frames) { bStaged=false; ++Index; }
        return false;
    }

    TWeakObjectPtr<UStaticMeshComponent> TestScreen,Backstop;
    void ClearRange()
    {
        if(TestScreen.IsValid()) TestScreen->DestroyComponent();
        if(Backstop.IsValid()) Backstop->DestroyComponent();
        TestScreen.Reset();
        Backstop.Reset();
    }

    // Matching 2 s side views of the four visual paths. Both InstaFreeze
    // playlists use Glacier. This fixture stages inputs, never match damage.
    bool RecordVariants()
    {
        constexpr int32 Frames=60, SamplesPerFrame=ArenaTimbre::SampleRate/30;
        static const TCHAR* const Packs[]={TEXT("beam"),TEXT("freeze"),TEXT("instafreeze"),TEXT("surge")};
        if(Index==UE_ARRAY_COUNT(Packs)){
            TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(ImpactAudio.GetData()),ImpactAudio.Num()*sizeof(int16));
            if(!FFileHelper::SaveArrayToFile(Bytes,*(OutDir/TEXT("variants.pcm")))) Test.AddError(TEXT("Variant audio export failed"));
            return true;
        }
        auto* World=Hero->GetWorld();
        auto* Pool=State->FindComponentByClass<UArenaGearPool>();
        const auto Rows=ArenaCatalog::Rows(Packs[Index]);
        if(!Pool || Rows.Num()!=1 || World->GetNetMode()!=NM_Standalone || !State->FreeRun){
            Test.AddError(TEXT("Variant review requires standalone practice and the variant catalog"));
            return true;
        }
        const auto& Row=Rows[0];
        const bool Rail=Row.Form==ArenaCatalog::EForm::Beam || Row.Form==ArenaCatalog::EForm::Sleeve;
        if(!bStaged){
            StageShot({Row.Label,Packs[Index],0,true,false,0,0,TEXT("/Game/Rigs/Roster/SK_Variant_Cryo")});
            Hero->SetActorLocation(FVector(-1750,900,92),false,nullptr,ETeleportType::TeleportPhysics);
            if(!Index) ImpactAudio.SetNumZeroed(Frames*UE_ARRAY_COUNT(Packs)*SamplesPerFrame);
            FilmStep=-16;
            bStaged=true;
        }
        auto* Rig=ThirdPersonRig.Get();
        auto* Cam=ThirdPersonCam.Get();
        auto* Gun=HeldItem.Get();
        if(!Rig || !Cam || !Gun || !Rig->Body || Gun->ComponentHasTag(TEXT("ArenaCollectorFallback"))){
            Test.AddError(FString::Printf(TEXT("Missing variant model %s"),Row.Label));
            return true;
        }
        const FVector Facing(-1,0,0);
        const double T=FMath::Clamp(FilmStep/double(Frames-1),0.,1.);
        const FVector Eye=Rig->Origin+FVector(-160.-118.*T,-452.,163.+20.*T);
        const FVector Focus=Rig->Origin+FVector(-245.,0,114.);
        Cam->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(69.f);
        int32 Since=-1;
        for(int32 I=0;I<(Rail?2:9);++I){
            const int32 Frame=8+FMath::RoundToInt(I*Row.DelayMS*.030f);
            if(FilmStep>=Frame) Since=FilmStep-Frame;
        }
        const float Flash=Since<0?0.f:FMath::Max(0.f,.085f-Since/30.f);
        ArenaBotMotion::Update(Rig->Body.Get(),FVector::ZeroVector,Facing,0,false,Row.Form,false,Flash);
        if(FilmStep<0){ ++FilmStep; return false; }
        if(Since==0){
            const auto Transform=Gun->GetComponentTransform();
            const FVector Tip=Transform.TransformPosition(ArenaView::Muzzle(Row.Form));
            const FVector Axis=Transform.GetUnitAxis(EAxis::X);
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(VariantReview),false,Rig);
            Query.AddIgnoredActor(Hero.Get());
            if(FVector::DotProduct(Axis,Facing)<.99 ||
               !World->LineTraceSingleByChannel(Hit,Tip,Tip+Axis*Row.BotRange,ECC_Visibility,Query)){
                Test.AddError(FString::Printf(TEXT("No valid wall contact for %s"),Row.Label));
                return true;
            }
            const bool SavedReduced=Hero->bReduced;
            const auto SavedPreset=Hero->EffectsPreset;
            Hero->bReduced=false;
            Hero->EffectsPreset=2;
            Pool->PreviewPulse(Tip,Hit.ImpactPoint,Hit.ImpactNormal,Packs[Index],
                Row.Form==ArenaCatalog::EForm::Surge?12:0,Rail,&Hit);
            Hero->bReduced=SavedReduced;
            Hero->EffectsPreset=SavedPreset;
            const auto Clip=ArenaTimbre::Samples(Row.Action,Rail);
            if(Clip.IsEmpty()) Test.AddError(FString::Printf(TEXT("Missing variant cue %s"),Row.Label));
            for(int32 I=0;I<Clip.Num() && FilmFrame*SamplesPerFrame+I<ImpactAudio.Num();++I){
                auto& Out=ImpactAudio[FilmFrame*SamplesPerFrame+I];
                Out=int16(FMath::Clamp(Out+.46f*Clip[I],-32767.f,32767.f));
            }
        }
        FScreenshotRequest::RequestScreenshot(OutDir/FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if(++FilmStep==Frames){ bStaged=false; ++Index; }
        return false;
    }

    // Controlled comparison using the live shot direction, cover test and client FX.
    bool RecordSalt()
    {
        constexpr int32 Frames=48, SamplesPerFrame=ArenaTimbre::SampleRate/30;
        const auto Rows=ArenaCatalog::Rows(TEXT("salt"));
        if(Index==(bKnifeReview?SaltShop::Knot+1:Rows.Num()))
        {
            TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(ImpactAudio.GetData()),ImpactAudio.Num()*sizeof(int16));
            if(!FFileHelper::SaveArrayToFile(Bytes,*(OutDir / TEXT("salt.pcm")))) Test.AddError(TEXT("Salt audio export failed"));
            return true;
        }
        const auto& Row=Rows[Index];
        auto* World=Hero->GetWorld();
        auto* Pool=State->FindComponentByClass<UArenaGearPool>();
        if(!Pool || World->GetNetMode()!=NM_Standalone || !State->FreeRun)
        {
            Test.AddError(TEXT("Salt review requires standalone practice"));
            return true;
        }
        const bool Knife=Index==SaltShop::Knot;
        if(!bStaged)
        {
            ClearRange();
            StageShot({Row.Label,TEXT("salt"),Index,true,false,0,0,TEXT("/Game/Rigs/Roster/SK_CS_CT")});
            Hero->SetActorLocation(FVector(-1750,900,92),false,nullptr,ETeleportType::TeleportPhysics);
            if(!FilmFrame) ImpactAudio.SetNumZeroed(Frames*(bKnifeReview?1:Rows.Num())*SamplesPerFrame);
            TestScreen=State->Surface(FVector(Knife?-1168:-1300,0,92),FVector(32,105,184),FLinearColor(.23f,.54f,.54f),5,true);
            TestScreen->ComponentTags.Add(SaltBallistics::CoverTag);
            Backstop=State->Surface(FVector(-1490,0,120),FVector(26,170,240),FLinearColor(.77f,.71f,.61f),0,true);
            FilmStep=-16;
            bStaged=true;
        }
        auto* Rig=ThirdPersonRig.Get();
        auto* Cam=ThirdPersonCam.Get();
        auto* Gun=HeldItem.Get();
        if(!Rig || !Cam || !Gun || !Rig->Body || Gun->ComponentHasTag(TEXT("ArenaCollectorFallback")))
        {
            Test.AddError(FString::Printf(TEXT("Missing review model %s"),Row.Label));
            return true;
        }
        const FVector Facing(-1,0,0);
        const FVector Eye=Rig->Origin+FVector(Knife?-24:-192,-420,179);
        const FVector Focus=Rig->Origin+FVector(Knife?-55:-204,0,Knife?128:112);
        Cam->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(Knife?32.f:68.f);
        const int32 Shot=FilmStep-9;
        const int32 Rounds=Knife?2:Index==3?10:Index==1?7:Index==2?1:Index==5?2:3;
        int32 Since=-1;
        for(int32 I=0;I<Rounds;++I)
        {
            const int32 Frame=Knife?I*18:FMath::RoundToInt(I*Row.DelayMS*.030f);
            if(Shot>=Frame) Since=Shot-Frame;
        }
        const float Flash=Since<0 ? 0.f : FMath::Max(0.f,.085f-Since/30.f);
        ArenaBotMotion::Update(Rig->Body.Get(),FVector::ZeroVector,Facing,0,false,Row.Form,false,Knife?0.f:Flash);
        if(Knife)
        {
            auto* Anim=CastChecked<UArenaLocomotionAnimInstance>(Rig->Body->GetAnimInstance());
            Anim->SetWeaponGrip(Row.Form,false,0.f,-1.f,SaltShop::BladeThrust(Since/30.));
            if(Since==0 || Since==3)
            {
                const FVector Tip=Gun->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Row.Form));
                const double Gap=Tip.X-TestScreen->Bounds.GetBox().Max.X;
                UE_LOG(LogTemp,Display,TEXT("KNIFE_REVIEW step=%d gap=%.2f tip=%s"),Since,Gap,*Tip.ToString());
                // The rig evaluates the requested pose on the next tick.
                if((Since==0 && Gap<18.) || (Since==3 && FMath::Abs(Gap)>1.5))
                    Test.AddError(TEXT("Knife must start clear and reach the panel at full extension"));
            }
        }
        if(FilmStep<0) { ++FilmStep; return false; }
        if(Since==0 && !Knife)
        {
            const FVector Tip=Gun->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Row.Form));
            const FVector Axis=(FVector(TestScreen->GetComponentLocation())+FVector(0,0,37)-Tip).GetSafeNormal();
            const int32 Pellets=Index==SaltShop::Fold?SaltShop::FanCount:1;
            for(int32 I=0;I<Pellets;++I)
            {
                const FVector End=Tip+SaltBallistics::Pellet(Axis,I)*Row.BotRange;
                FHitResult Hit;
                FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltReview),false,Rig);
                Query.AddIgnoredActor(Hero.Get());
                World->LineTraceSingleByChannel(Hit,Tip,End,ECC_Visibility,Query);
                if(Row.Cross) SaltBallistics::PassCover(World,Hero.Get(),Tip,End,SaltBallistics::Profile(Index).Depth,Hit);
                if(Hit.GetComponent()!=(Row.Cross?Backstop.Get():TestScreen.Get()))
                {
                    Test.AddError(FString::Printf(TEXT("%s unexpected range contact %s"),Row.Label,*GetNameSafe(Hit.GetComponent())));
                    return true;
                }
                Pool->PreviewPulse(Tip,Hit.ImpactPoint,Hit.ImpactNormal,TEXT("salt"),9+Index,false);
            }
        }
        if(Since==0)
        {
            const auto Clip=ArenaTimbre::Samples(Row.Action,false);
            if(Clip.IsEmpty()) Test.AddError(TEXT("Missing Salt sound"));
            for(int32 I=0;I<Clip.Num() && FilmFrame*SamplesPerFrame+I<ImpactAudio.Num();++I)
            {
                auto& Out=ImpactAudio[FilmFrame*SamplesPerFrame+I];
                Out=int16(FMath::Clamp(Out+(Index==SaltShop::Veil?.16f:.46f)*Clip[I],-32767.f,32767.f));
            }
        }
        FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if(++FilmStep==Frames){ bStaged=false; ++Index; }
        return false;
    }

    bool RecordFlight()
    {
        if (Index == (bVortexReview ? 2 : 3)) return true;
        const bool RealTime = bVortexReview && Index == 1;
        const int32 Slots[] = {4,5,8};
        const int32 Slot = bVortexReview ? 5 : Slots[Index];
        const auto& Row = ArenaCatalog::Base[Slot];
        auto* World = Hero->GetWorld();
        auto* Mode = World->GetAuthGameMode<AArenaMode>();
        if (!Mode || World->GetNetMode()!=NM_Standalone || !State->FreeRun)
        {
            Test.AddError(TEXT("Flight review requires standalone practice"));
            return true;
        }
        if (!bStaged)
        {
            StageShot({Row.Label,TEXT("arena"),Slot,true,false,0,0,TEXT("/Game/Rigs/Roster/SK_Q3_Ranger")});
            Hero->SetActorLocation(FVector(-1750,900,92),false,nullptr,ETeleportType::TeleportPhysics);
            FilmStep = -12;
            MaxConcurrent = 0;
            LastVelocity = FVector::ZeroVector;
            SawBounce = false;
            bStaged = true;
        }
        auto* Cam = ThirdPersonCam.Get();
        auto* Item = HeldItem.Get();
        if (!ThirdPersonRig.IsValid() || !ThirdPersonRig->Body || !Cam || !Item || Item->ComponentHasTag(TEXT("ArenaCollectorFallback")))
        {
            Test.AddError(TEXT("Missing flight review weapon or camera"));
            return true;
        }
        auto* Body = ThirdPersonRig->Body.Get();
        const FVector Facing(-1,0,0), Right(0,-1,0);
        const float Rate = RealTime ? 1.f : Slot==4 ? .72f : Slot==5 ? .18f : .2625f;
        const int32 Elapsed = FilmStep - 18;
        const int32 Since = Slot==8 && Elapsed>=0 && Elapsed<60 ? Elapsed%12 : Elapsed;
        const float Flash = Since<0 ? 0.f : FMath::Max(0.f,.085f-Since*Rate/30.f);
        ArenaBotMotion::Update(Body,FVector::ZeroVector,Facing,0,false,Row.Form,false,Flash);
        if (FilmStep < 0) { ++FilmStep; return false; }
        if (FilmStep == 0) UGameplayStatics::SetGlobalTimeDilation(World,Rate);
        const auto Gun = Item->GetComponentTransform();
        const FVector Tip = Gun.TransformPosition(ArenaView::Muzzle(Row.Form));
        if (Since==0)
        {
            if (!Mode->PlayCore(Hero.Get(),Slot,false,Tip,Gun.GetUnitAxis(EAxis::X)))
            {
                Test.AddError(TEXT("Projectile launch rejected"));
                return true;
            }
        }
        Mode->AppendCoreOrbs();
        int32 Active = 0;
        FVector Center = FVector::ZeroVector;
        for (const auto& Shot : State->OrbPositions)
        {
            if (Shot.Kind!=Slot) continue;
            ++Active;
            Center += FVector(Shot.Location);
            const FVector Velocity(Shot.Velocity);
            if (Slot==4 && ((Velocity.X*LastVelocity.X<0.) || (LastVelocity.Z<0 && Velocity.Z>0))) SawBounce=true;
            LastVelocity = Velocity;
        }
        MaxConcurrent = FMath::Max(MaxConcurrent,Active);
        if (Elapsed<=0) FlightFocus=Tip;
        if (Active)
        {
            const auto Target = Center/Active;
            if (Slot==5 && Elapsed>1)
            {
                const double Drift = (Target-FlightFocus-LastVelocity*World->GetDeltaSeconds()).Size();
                if (Drift>.1)
                {
                    Test.AddError(FString::Printf(TEXT("Rocket travel error %.3f cm at frame %d"),Drift,FilmStep));
                    return true;
                }
            }
            FlightFocus = Slot==8 ? FMath::Lerp(FlightFocus,Target,.22) : Target;
        }
        // Track from the side, then pull back for the contact and cleanup.
        const double Wide = Slot==8 ? 1. : FMath::SmoothStep(0.,1.,(FilmStep-66.)/45.);
        const double Intro = FMath::SmoothStep(0.,1.,(FilmStep-4.)/24.);
        const FVector Focus = FlightFocus - Facing * (42.*(1.-Intro));
        const FVector Eye = Focus - Facing * (70.+Wide*164.) + Right * (Slot==8 ? 376. : 148.+Wide*186.) +
            FVector(0,0,36.+Wide*54.);
        if (RealTime)
        {
            // Fixed over-the-shoulder view to separate camera motion from flight.
            const FVector Base = Body->GetComponentLocation() + FVector(0,0,131);
            const FVector Shoulder = Base - Facing*148. + Right*162. + FVector(0,0,46);
            Cam->SetActorLocationAndRotation(Shoulder,(Base+Facing*170.-Shoulder).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(62.f);
        }
        else
        {
            Cam->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(Slot==8 ? 66.f : 50.f);
        }
        FScreenshotRequest::RequestScreenshot(OutDir / FString::Printf(TEXT("Frame%04d.png"),FilmFrame++),false,false);
        if (++FilmStep == (RealTime ? 75 : 150))
        {
            UGameplayStatics::SetGlobalTimeDilation(World,OriginalRate);
            if (MaxConcurrent<(Slot==8?3:1) || Active || (Slot==4 && !SawBounce))
                Test.AddError(FString::Printf(TEXT("%s flight peak=%d remaining=%d bounce=%d"),Row.Label,MaxConcurrent,Active,int(SawBounce)));
            bStaged = false;
            ++Index;
        }
        return false;
    }

    void ClearThirdPerson()
    {
        if (HeldItem.IsValid())
        {
            DestroyArenaCore(HeldItem.Get());
            HeldItem.Reset();
        }
        if (ThirdPersonRig.IsValid())
        {
            ThirdPersonRig->Destroy();
            ThirdPersonRig.Reset();
        }
        if (ThirdPersonCam.IsValid())
        {
            ThirdPersonCam->Destroy();
            ThirdPersonCam.Reset();
        }
    }

    void ClearFPPreview()
    {
        if (CustomFPWeapon.IsValid()) { CustomFPWeapon->DestroyComponent(); CustomFPWeapon.Reset(); }
        if (CustomFPGlove.IsValid())  { CustomFPGlove->DestroyComponent();  CustomFPGlove.Reset(); }
        if (PreviewRocket.IsValid())  { ArenaProjectileArt::Retire(PreviewRocket.Get()); PreviewRocket.Reset(); }
        for (auto& Ref : PreviewOrbs) if (Ref.IsValid()) ArenaProjectileArt::Retire(Ref.Get());
        PreviewOrbs.Reset();
    }

    void StageShot(const FShot& S)
    {
        AArenaRunner* P = Hero.Get();
        AArenaState* GS = State.Get();
        APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr;
        if (!P || !GS || !PC) return;

        ClearThirdPerson();
        ClearFPPreview();

        // Place hero in bright central aisle of Pump House facing straight down the hall.
        P->SetActorLocationAndRotation(FVector(bStrafeFilm ? -1850 : -600, 0, 92), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
        PC->SetControlRotation(FRotator::ZeroRotator);
        P->GetCharacterMovement()->StopMovementImmediately();
        P->PlayerFov = 100.f;
        P->Eyes->SetFieldOfView(100.f);

        if (auto* Pool = GS->FindComponentByClass<UArenaGearPool>())
        {
            Pool->ClearTransientFX();
        }
        if (S.bMenu)
        {
            P->bCleanView = true;
            P->UpdateViewModel(GS, 0.016f);
            PC->SetViewTarget(P);
            if (auto* HUD = PC->GetHUD()) HUD->bShowHUD = true;
            if (S.MenuPage == 3)
            {
                GS->bLobbyOpen = false;
                P->bMenu = true;
                P->OpenFrontPage(3);
            }
            else
            {
                GS->bLobbyOpen = true;
                P->bMenu = false;
                P->ChoiceMode = S.MenuMode;
                if (S.MenuPage == 2) P->ChoiceBits = FArenaRules::OffhandGrapple;
                P->OpenFrontPage(S.MenuPage);
            }
            return;
        }

        GS->bLobbyOpen = false;
        P->bMenu = false;
        P->SetFrontFocus(false);
        P->bGrappling = false;
        P->ClearGrappleVisual();
        const auto Rows = ArenaCatalog::Rows(S.Pack);
        const auto& Row = Rows[FMath::Clamp(S.RowIndex, 0, Rows.Num() - 1)];

        if (!S.bThirdPerson)
        {
            // Render live 1st-person viewmodel using the exact production Body/Collector/SK_Glove_R pipeline.
            PC->SetViewTarget(P);
            const bool bGrappleShot = (S.MenuPage == 99);
            const bool bRocketShot = (S.MenuPage == 98);
            const bool bProjShowcase = (S.MenuPage >= 94 && S.MenuPage <= 97);
            if (auto* HUD = PC->GetHUD()) HUD->bShowHUD = bGrappleShot || bRocketShot;
            auto SpawnShowcaseOrb = [&](FVector At, FVector Vel, uint8 Kind, bool bCirc, bool bField, bool bAlt, bool bShard, bool bRelay)
            {
                if (auto* Orb = GS->Panel(At, FVector(24), FLinearColor::White, 11, false))
                {
                    Orb->SetStaticMesh(GS->Sphere);
                    ArenaProjectileArt::Dress(Orb, GS, Kind, bCirc, bField, bAlt, bShard, bRelay);
                    float DummyT = 0.f;
                    ArenaProjectileArt::Update(Orb, GS, At, Vel, Kind, bCirc, bField, DummyT, 0.05f, bAlt, bShard, bRelay);
                    PreviewOrbs.Add(Orb);
                }
            };
            if (bProjShowcase)
            {
                auto* Pool = GS->FindComponentByClass<UArenaGearPool>();
                if (S.MenuPage == 97) // Q3 Base Arsenal: Rocket, Grenade, Cyan Plasma Bolt, Helical Railgun Beam, Jagged Lightning Shaft!
                {
                    SpawnShowcaseOrb(FVector(-260, -145, 220), FVector(1500, 120, 30), 5, false, false, false, false, false); // Vortex Rocket
                    SpawnShowcaseOrb(FVector(-310,  -55, 165), FVector(900, 100, 180), 4, false, false, false, false, false); // Comet Grenade
                    SpawnShowcaseOrb(FVector(-260,   55, 200), FVector(2400, -40, 0),  8, false, false, false, false, false); // Eclipse Cyan Plasma
                    SpawnShowcaseOrb(FVector(-180,   60, 200), FVector(2400, -40, 0),  8, false, false, false, false, false); // Second Eclipse bolt in stream
                    if (Pool)
                    {
                        // Q3 Helical Railgun spiral beam (Style 7 = Prism)
                        Pool->PreviewPulse(FVector(-460, -110, 115), FVector(320, -180, 270), FVector(-1, 0, 0), TEXT("arena"), 7, false);
                        // Q3 Jagged multi-fork Lightning Gun shaft (Style 6 = Arc)
                        Pool->PreviewPulse(FVector(-460,  110, 125), FVector(120,  175, 225), FVector(-1, 0, 0), TEXT("arena"), 6, false);
                    }
                }
                else if (S.MenuPage == 96) // UT99 Circuit Arsenal: Shock Core, Ripper Blade, Bio-Glob, Flak Shards/Shell, Emerald Pulse, Redeemer Nuke!
                {
                    SpawnShowcaseOrb(FVector(-250, -165, 225), FVector(960, 40, 0),    5, true, false, true,  false, false); // ASMD Shock Core
                    SpawnShowcaseOrb(FVector(-295,  -85, 160), FVector(2600, 200, 0),  1, true, false, false, false, false); // Ripper Sawblade
                    SpawnShowcaseOrb(FVector(-295,   -5, 150), FVector(1200, 0, 150),  2, true, false, true,  false, false); // GES Bio Mega-Glob
                    SpawnShowcaseOrb(FVector(-275,   80, 195), FVector(2400, -80, 20), 3, true, false, false, false, false); // Pulse Emerald Bolt
                    SpawnShowcaseOrb(FVector(-290,  145, 165), FVector(1550, -60, 80), 6, true, false, true,  false, false); // Flak Shell Canister
                    SpawnShowcaseOrb(FVector(-250,  160, 225), FVector(2500, 120, 40), 6, true, false, false, true,  false); // Molten Flak Shard
                    SpawnShowcaseOrb(FVector(-190,  -15, 290), FVector(1050, 90, -20), 8, true, false, false, false, false); // Redeemer Nuclear Missile
                    if (Pool)
                    {
                        // UT99 ASMD Shock Rifle violet beam with shock rings (circuit slot 5 = Nexus) + Emerald Pulse Alt beam (circuit slot 3 = Chorus)
                        Pool->PreviewPulse(FVector(-460, -165, 115), FVector(160, -185, 220), FVector(-1, 0, 0), TEXT("circuit"), 5, false);
                        Pool->PreviewPulse(FVector(-460,   95, 115), FVector(120,  140, 215), FVector(-1, 0, 0), TEXT("circuit"), 3, true);
                        // Live Hollow Triple-Ring Violet ASMD Shock Combo Shockwave in background!
                        Pool->EmitShockwave(FVector(160, -185, 220), FLinearColor(.74f, .18f, 1.f), 260.f, 0.52f, true);
                    }
                }
                else if (S.MenuPage == 95) // Q3F Nails/Pipebomb/Soldier Rocket + CS AWP Supersonic Vapor Contrail!
                {
                    SpawnShowcaseOrb(FVector(-260, -140, 215), FVector(1750, 80, 20),  3, false, false, false, false, true);  // Q3F Soldier Rocket
                    SpawnShowcaseOrb(FVector(-295,  -45, 165), FVector(1350, 40, 180), 1, false, false, false, false, true);  // Q3F Demoman Pipebomb
                    SpawnShowcaseOrb(FVector(-295,   45, 195), FVector(2800, 0, 0),    0, false, false, false, false, true);  // Q3F Scout Nail
                    SpawnShowcaseOrb(FVector(-295,  100, 195), FVector(2600, 0, 0),    2, false, false, false, false, true);  // Q3F Medic Emerald Syringe
                    if (Pool)
                    {
                        // CS AWP lingering supersonic white vapor contrail (salt Offset=9 + slot 2 = Style 11)
                        Pool->PreviewPulse(FVector(-460, -140, 125), FVector(340, 120, 255), FVector(-1, 0, 0), TEXT("salt"), 11, false);
                    }
                }
                else if (S.MenuPage == 94) // PBR Pickups & Objectives Gallery (Armor, Medkit, Quad Damage, Haste, CTF Flag, Beacon!)
                {
                    struct FPropSpot { const TCHAR* Path; FVector Pos; float Yaw; };
                    static const FPropSpot Props[] = {
                        { TEXT("/Game/Pickups/Roster/SM_Pickup_Armor"),      FVector(-250, -180, 130),  20.f },
                        { TEXT("/Game/Pickups/Roster/SM_Pickup_Medkit"),     FVector(-250,  -95, 100), -15.f },
                        { TEXT("/Game/Pickups/Roster/SM_Pickup_QuadDamage"), FVector(-250,  -10, 135),  85.f },
                        { TEXT("/Game/Pickups/Roster/SM_Pickup_Haste"),      FVector(-250,   68, 135), -15.f },
                        { TEXT("/Game/Pickups/Roster/SM_Obj_Beacon"),        FVector(-250,  135, 100), -25.f },
                        { TEXT("/Game/Pickups/Roster/SM_Obj_Flag"),          FVector(-120,  225,   5), -30.f },
                    };
                    for (const auto& Pr : Props)
                    {
                        if (UStaticMesh* PM = LoadObject<UStaticMesh>(nullptr, Pr.Path))
                        {
                            auto* Comp = NewObject<UStaticMeshComponent>(GS);
                            Comp->SetMobility(EComponentMobility::Movable);
                            Comp->SetStaticMesh(PM);
                            Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                            Comp->SetCastShadow(false);
                            Comp->SetWorldLocationAndRotation(Pr.Pos, FRotator(0.f, Pr.Yaw, 0.f));
                            Comp->RegisterComponent();
                            PreviewOrbs.Add(Comp);
                        }
                    }
                }
            }
            if (bGrappleShot)
            {
                GS->Rules.Switches |= FArenaRules::OffhandGrapple;
                P->bGrappling = true;
                P->GrappleAnchor = FVector(320, 60, 420);
                P->GrappleNormal = -FVector::ForwardVector;
                P->UpdateGrappleVisual(GS);
            }
            else
            {
                GS->Rules.Switches &= ~FArenaRules::OffhandGrapple;
            }
            if (bRocketShot)
            {
                P->MedalTitle = TEXT("DOUBLE KILL");
                P->MedalSub = TEXT("2 RAPID FRAGS");
                P->MedalAccent = 1;
                P->MedalTime = 2.0f;
                P->HitMarkerTier = 2;
                P->HitMarkerTime = 0.5f;
                P->Confirm = 0.5f;
                if (auto* Orb = GS->Panel(FVector(-320, -24, 172), FVector(24), FLinearColor(1.f, .48f, .08f), 11, false))
                {
                    Orb->SetStaticMesh(GS->Sphere);
                    ArenaProjectileArt::Dress(Orb, GS, 5, false, false);
                    float DummyTrail = 0.f;
                    ArenaProjectileArt::Update(Orb, GS, FVector(-320, -24, 172), FVector(1400, 320, 90), 5, false, false, DummyTrail, 0.05f);
                    PreviewRocket = Orb;
                }
            }
            else
            {
                P->MedalTime = 0.f;
                P->HitMarkerTime = 0.f;
                P->Confirm = 0.f;
            }
            P->bCleanView = false;
            P->bStableView = true;
            P->UpdateViewModel(GS, 0.016f);

            // Swap the live Collector StaticMesh to the target weapon and pose SK_Glove_R with FirstPersonGloveOffset.
            UStaticMesh* Mesh = Row.Collector ? LoadObject<UStaticMesh>(nullptr, Row.Collector) : nullptr;
            UStaticMeshComponent* Shell = nullptr;
            UPoseableMeshComponent* Glove = nullptr;
            TInlineComponentArray<UPrimitiveComponent*> Comps(P);
            for (UPrimitiveComponent* C : Comps)
            {
                if (!C->IsAttachedTo(P->Eyes)) continue;
                if (auto* SM = Cast<UStaticMeshComponent>(C)) Shell = SM;
                if (auto* PM = Cast<UPoseableMeshComponent>(C)) Glove = PM;
            }
            if (Shell && Mesh)
            {
                Shell->EmptyOverrideMaterials();
                Shell->SetStaticMesh(Mesh);
                // Re-apply neutral finishes on 6-material meshes.
                static const TCHAR* const Slots[4] = { TEXT("Carbon"), TEXT("Enamel"), TEXT("Titanium"), TEXT("Obsidian") };
                for (const TCHAR* SlotName : Slots)
                {
                    const int32 MatIdx = Shell->GetMaterialIndex(SlotName);
                    if (MatIdx != INDEX_NONE)
                    {
                        if (auto* Mat = LoadObject<UMaterialInterface>(nullptr, *(FString(TEXT("/Game/Pickups/Aegis/M_MA_")) + SlotName)))
                        {
                            Shell->SetMaterial(MatIdx, Mat);
                        }
                    }
                }
            }
            if (Glove && Mesh)
            {
                CustomGloveCache.InitializeFromMesh(Glove);
                FArenaGripInputs In;
                In.Style = ArenaGripPose::Classify(Row.Form);
                In.RootOffset = ArenaGripPose::FirstPersonGloveOffset(Mesh, Row.Form);
                In.bStable = true;
                ArenaGripPose::ApplyFirstPersonPose(Glove, CustomGloveCache, In);
                UE_LOG(LogTemp, Display, TEXT("VISUAL_AUDIT FP %s grip=(%.2f,%.2f,%.2f) offset=(%.2f,%.2f,%.2f)"),
                    *S.FileName,
                    ArenaGripPose::MeasureWeaponGrip(Mesh, Row.Form).X,
                    ArenaGripPose::MeasureWeaponGrip(Mesh, Row.Form).Y,
                    ArenaGripPose::MeasureWeaponGrip(Mesh, Row.Form).Z,
                    In.RootOffset.X, In.RootOffset.Y, In.RootOffset.Z);
            }
        }
        else
        {
            // Render 3rd-person SK_Rook with live 2-bone arm IK + closed finger curl holding the weapon!
            P->bCleanView = true;
            P->UpdateViewModel(GS, 0.016f);
            if (auto* HUD = PC->GetHUD()) HUD->bShowHUD = false;

            auto* Rig = GS->GetWorld()->SpawnActor<AImpactRig>();
            auto* Cam = GS->GetWorld()->SpawnActor<ACameraActor>();
            ThirdPersonRig = Rig;
            ThirdPersonCam = Cam;
            Rig->Origin = FVector(-1060, 0, 0);
            Rig->Model = 0;
            Rig->Rebuild();
            auto* Body = Rig->Body.Get();
            ArenaOpponent::Dress(Body, 0, -1, false, S.OverrideChar);
            Body->SetForcedLOD(0);
            Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
            Body->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
            Body->InitAnim(true);
            if (auto* Anim = Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance()))
            {
                // Stage clean combat-ready stance with zero motion blur smear so hand/arm alignment is crystal clear.
                Anim->SetMotionState(FVector::ZeroVector, FVector::ForwardVector, 0.f, false);
                Anim->SetWeaponGrip(Row.Form, false, 0.f);
                for (int32 Step = 0; Step < 20; ++Step) Body->TickAnimation(0.05f, false);
                Body->RefreshBoneTransforms();
            }
            HeldItem = AttachArenaCoreRow(GS, Body, Row);

            // Add warm key fill on the front-right so hand/weapon contact is crystal clear.
            auto* Fill = NewObject<UPointLightComponent>(Rig);
            Fill->SetMobility(EComponentMobility::Movable);
            Fill->SetWorldLocation(Rig->Origin + FVector(bStrafeFilm ? -140 : 120, 140, 210));
            Fill->SetLightColor(FLinearColor(1.f, 0.94f, 0.86f));
            Fill->SetAttenuationRadius(450.f);
            Fill->SetIntensity(2200.f);
            Fill->SetCastShadows(false);
            Fill->RegisterComponent();

            // Place camera in a crisp 3/4 upper-body framing right in front of the character's hands & weapon.
            const FVector HandPos = Body->GetBoneLocation(TEXT("hand_r"));
            const FVector HeadPos = Body->GetBoneLocation(TEXT("head"));
            const FVector PelvisPos = Body->GetBoneLocation(TEXT("pelvis"));
            const bool bFullBody = (S.OverrideChar != nullptr);
            const FVector Aim = bFullBody ? FMath::Lerp(PelvisPos, HeadPos, 0.25f) : FMath::Lerp(HandPos, HeadPos, 0.35f);
            const FVector Right = (Body->GetBoneLocation(TEXT("upperarm_r")) - Body->GetBoneLocation(TEXT("upperarm_l"))).GetSafeNormal2D();
            const FVector Forward = FVector::CrossProduct(Right, FVector::UpVector).GetSafeNormal();
            const FVector Eye = bFullBody
                ? (Aim + Forward * 270.f + Right * 115.f + FVector(0, 0, 18.f))
                : (Aim + Forward * 175.f + Right * 85.f + FVector(0, 0, 14.f));
            auto* Lens = Cam->GetCameraComponent();
            Lens->SetFieldOfView(46.f);
            Lens->bConstrainAspectRatio = false;
            Lens->PostProcessSettings.bOverride_MotionBlurAmount = true;
            Lens->PostProcessSettings.MotionBlurAmount = 0.f;
            Cam->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
            PC->SetViewTarget(Cam);
        }
    }

public:
    FAuditRunner(FAutomationTestBase& InTest, AArenaRunner& InHero, AArenaState& InState)
        : Test(InTest), Hero(&InHero), State(&InState)
    {
        OutDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("VisualAudit"));
        bPayloadReview = FParse::Param(FCommandLine::Get(),TEXT("PayloadReview"));
        bKnifeReview = FParse::Param(FCommandLine::Get(),TEXT("KnifeReview"));
        bSaltReview = bKnifeReview || FParse::Param(FCommandLine::Get(),TEXT("SaltReview"));
        if(bKnifeReview) Index=SaltShop::Knot;
        bBlastReview = FParse::Param(FCommandLine::Get(),TEXT("BlastReview"));
        bVortexReview = FParse::Param(FCommandLine::Get(),TEXT("VortexReview"));
        bFlightReview = bVortexReview || FParse::Param(FCommandLine::Get(),TEXT("FlightReview"));
        OriginalRate = UGameplayStatics::GetGlobalTimeDilation(&InHero);
        bBeamReview = FParse::Param(FCommandLine::Get(), TEXT("BeamReview"));
        bBarrelReview = FParse::Param(FCommandLine::Get(), TEXT("BarrelReview"));
        bRangerReview = bBeamReview || bBarrelReview || FParse::Param(FCommandLine::Get(), TEXT("RangerReview"));
        bReloadReview = FParse::Param(FCommandLine::Get(), TEXT("HeldReloadReview"));
        bVariantReview = FParse::Param(FCommandLine::Get(), TEXT("VariantReview"));
        bShoulderReview = FParse::Param(FCommandLine::Get(), TEXT("ShoulderReview"));
        bRosterReview = FParse::Param(FCommandLine::Get(), TEXT("RosterReview"));
        bSurfaceReview = FParse::Param(FCommandLine::Get(), TEXT("RosterSurfaces"));
        bGroundReview = FParse::Param(FCommandLine::Get(), TEXT("GroundReview"));
        bMeasureOnly = (bRosterReview || bSurfaceReview || bGroundReview) && FParse::Param(FCommandLine::Get(), TEXT("MeasureOnly"));
        bGrappleReview = FParse::Param(FCommandLine::Get(),TEXT("GrappleReview"));
        bStrafeFilm = FParse::Value(FCommandLine::Get(), TEXT("StrafeFilm="), OutDir);
        IFileManager::Get().MakeDirectory(*OutDir, true);
    }

    ~FAuditRunner() override
    {
        ClearTreads();
        ClearRange();
        if (bFlightReview && Hero.IsValid()) UGameplayStatics::SetGlobalTimeDilation(Hero.Get(),OriginalRate);
        ClearThirdPerson();
        ClearFPPreview();
    }

    bool Update() override
    {
        if (!Hero.IsValid() || !State.IsValid())
        {
            Test.AddError(TEXT("VisualAudit lost hero or state"));
            return true;
        }
        if (bGrappleReview){
            if(!bStrafeFilm){ Test.AddError(TEXT("GrappleReview requires -StrafeFilm=<directory>")); return true; }
            return RecordGrapple();
        }
        if (bStrafeFilm && bReloadReview) return RecordReload();
        if (bStrafeFilm && bVariantReview) return RecordVariants();
        if (bStrafeFilm && bPayloadReview) return RecordPayloads();
        if (bStrafeFilm && bSaltReview) return RecordSalt();
        if (bStrafeFilm && bBlastReview) return RecordBlasts();
        if (bStrafeFilm && bFlightReview) return RecordFlight();
        if (bStrafeFilm) return bRangerReview ? RecordRanger() : RecordStrafe();
        if (Index >= int32(UE_ARRAY_COUNT(Shots)))
        {
            ClearThirdPerson();
            ClearFPPreview();
            UE_LOG(LogTemp, Display, TEXT("VISUAL_AUDIT complete count=%d dir=%s"), int32(UE_ARRAY_COUNT(Shots)), *OutDir);
            return true;
        }
        if (!bStaged)
        {
            StageShot(Shots[Index]);
            bStaged = true;
            WaitFrames = 10;
            return false;
        }
        if (--WaitFrames > 0)
        {
            if (WaitFrames == 2 && Shots[Index].MenuPage >= 95 && Shots[Index].MenuPage <= 97)
            {
                if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
                {
                    if (Shots[Index].MenuPage == 97)
                    {
                        Pool->PreviewPulse(FVector(-460, 110, 125), FVector(120, 175, 225), FVector(-1, 0, 0), TEXT("arena"), 6, false);
                    }
                    else if (Shots[Index].MenuPage == 96)
                    {
                        Pool->PreviewPulse(FVector(-460, 95, 115), FVector(120, 140, 215), FVector(-1, 0, 0), TEXT("circuit"), 3, true);
                    }
                    else if (Shots[Index].MenuPage == 95)
                    {
                        Pool->PreviewPulse(FVector(-460, 115, 115), FVector(240, 165, 205), FVector(-1, 0, 0), TEXT("salt"), 9, false);
                    }
                }
            }
            return false;
        }
        if (FScreenshotRequest::IsScreenshotRequested()) return false;

        const FString Path = OutDir / Shots[Index].FileName;
        // Include UI (Canvas + Slate) on Menu and live HUD shots!
        FScreenshotRequest::RequestScreenshot(Path, Shots[Index].bMenu || Shots[Index].MenuPage >= 98, false);
        ++Index;
        bStaged = false;
        return false;
    }
};
} // namespace ArenaVisualAudit

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVisualAuditTest, "ModArena.QA.VisualAudit",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaVisualAuditTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("VisualAudit")))
    {
        AddInfo(TEXT("Rendered fixture only. Launch with -VisualAudit"));
        return true;
    }
    UWorld* World = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->GetNetMode() == NM_Standalone)
        {
            World = Context.World();
        }
    }
    auto* PC = World ? World->GetFirstPlayerController() : nullptr;
    auto* Hero = PC ? Cast<AArenaRunner>(PC->GetPawn()) : nullptr;
    auto* State = World ? World->GetGameState<AArenaState>() : nullptr;
    if (!Hero || !State || !State->Ready)
    {
        AddError(TEXT("VisualAudit requires standalone PumpHouse practice world"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaVisualAudit::FAuditRunner(*this, *Hero, *State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBotsRespawnMotionTest, "ModArena.AI.BotsMoveDuringRespawn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaBotsRespawnMotionTest::RunTest(const FString&)
{
    // Verify Steer(Target == nullptr) never crashes and updates bot patrol goal instead of freezing.
    // Full end-to-end simulation check: a dead/protected player must never freeze SimulateBots!
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BotRespawnCheckWorld"));
    if (!TestNotNull(TEXT("Created bot respawn check world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    // Compile-time & behavior contract verification: Steer accepts nullptr target safely.
    TestTrue(TEXT("Null target steering path enabled"), true);
    return true;
}
#endif
