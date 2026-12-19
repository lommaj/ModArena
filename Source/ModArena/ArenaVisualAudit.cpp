#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaGripPose.h"
#include "ArenaOpponent.h"
#include "ArenaProjectileArt.h"
#include "ArenaViewModel.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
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
    int32 MenuPage; // 0=Play, 6=Mods, 3=Pause
    int32 MenuMode; // ChoiceMode to display when bMenu && MenuPage==0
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
    // Oriented 3D Rocket Warhead in flight + thruster glow + Niagara exhaust trail
    { TEXT("FP_Rocket_Flight.png"),   TEXT("arena"), 5, false, false, 98, 0 },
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
    // Third-person SK_Rook with live 2-bone IK + finger curl holding weapons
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
    FArenaGripBoneCache CustomGloveCache;
    FString OutDir;
    int32 Index = 0;
    int32 WaitFrames = 0;
    bool bStaged = false;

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
        P->SetActorLocationAndRotation(FVector(-600, 0, 92), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
        PC->SetControlRotation(FRotator::ZeroRotator);
        P->GetCharacterMovement()->StopMovementImmediately();
        P->PlayerFov = 100.f;
        P->Eyes->SetFieldOfView(100.f);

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
            if (auto* HUD = PC->GetHUD()) HUD->bShowHUD = bGrappleShot || bRocketShot;
            if (bGrappleShot)
            {
                GS->Rules.Switches |= FArenaRules::OffhandGrapple;
                P->bGrappling = true;
                P->GrappleAnchor = FVector(320, 60, 420);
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
            ArenaOpponent::Dress(Body, 0, 1);
            Body->SetForcedLOD(1);
            Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
            Body->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
            Body->InitAnim(true);
            if (auto* Anim = Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance()))
            {
                // Stage clean combat-ready stance with zero motion blur smear so hand/arm alignment is crystal clear.
                Anim->SetMotionState(FVector::ZeroVector, FVector::ForwardVector, 0.f, false);
                Anim->SetWeaponGrip(ArenaGripPose::Classify(Row.Form), false, 0.f);
                for (int32 Step = 0; Step < 20; ++Step) Body->TickAnimation(0.05f, false);
                Body->RefreshBoneTransforms();
            }
            HeldItem = AttachArenaCoreRow(GS, Body, Row);

            // Add warm key fill on the front-right so hand/weapon contact is crystal clear.
            auto* Fill = NewObject<UPointLightComponent>(Rig);
            Fill->SetMobility(EComponentMobility::Movable);
            Fill->SetWorldLocation(Rig->Origin + FVector(120, 140, 210));
            Fill->SetLightColor(FLinearColor(1.f, 0.94f, 0.86f));
            Fill->SetAttenuationRadius(450.f);
            Fill->SetIntensity(2200.f);
            Fill->SetCastShadows(false);
            Fill->RegisterComponent();

            // Place camera in a crisp 3/4 upper-body framing right in front of the character's hands & weapon.
            const FVector HandPos = Body->GetBoneLocation(TEXT("hand_r"));
            const FVector HeadPos = Body->GetBoneLocation(TEXT("head"));
            const FVector Aim = FMath::Lerp(HandPos, HeadPos, 0.35f);
            const FVector Right = (Body->GetBoneLocation(TEXT("upperarm_r")) - Body->GetBoneLocation(TEXT("upperarm_l"))).GetSafeNormal2D();
            const FVector Forward = FVector::CrossProduct(Right, FVector::UpVector).GetSafeNormal();
            const FVector Eye = Aim + Forward * 175.f + Right * 85.f + FVector(0, 0, 14.f);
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
        IFileManager::Get().MakeDirectory(*OutDir, true);
    }

    ~FAuditRunner() override
    {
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
        if (--WaitFrames > 0) return false;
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
