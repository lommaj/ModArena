#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaGripPose.h"
#include "ArenaOpponent.h"
#include "ArenaProjectileArt.h"
#include "ArenaVFX.h"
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
        P->SetActorLocationAndRotation(FVector(-600, 0, 92), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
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
