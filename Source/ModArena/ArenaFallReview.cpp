#include "ArenaMode.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "Conversion/SaltRun.h"
#include "GoreLab.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"
#include "UnrealClient.h"

// A private standalone review. Use different outfits on the same two teams
// so that picking another mesh from a team or style index fails the check.
namespace ArenaFallReview
{
static const TCHAR* Skins[]={
    TEXT("SK_CS_T"),TEXT("SK_CS_CT"),TEXT("SK_Q3_Ranger"),TEXT("SK_Q3_Visor"),
    TEXT("SK_UT_Commando"),TEXT("SK_UT_Xan"),TEXT("SK_Q3F_Trooper"),TEXT("SK_Variant_Cryo")
};
constexpr int32 Segment=84;

struct FSubject
{
    TWeakObjectPtr<AArenaRunner> Pawn;
    TWeakObjectPtr<AArenaPlayer> Card;
    TWeakObjectPtr<USkeletalMesh> Original;
    TWeakObjectPtr<AImpactRig> Fall;
    ECollisionEnabled::Type LiveCollision=ECollisionEnabled::NoCollision;

    void Clear()
    {
        if(auto* P=Pawn.Get()){
            P->FallRig=nullptr;
            P->SetPlayerState(nullptr);
            P->Destroy();
        }
        if(auto* R=Fall.Get()) R->Destroy();
        if(auto* C=Card.Get()) C->Destroy();
        *this={};
    }

    bool Spawn(UWorld* World,int32 Index)
    {
        const int32 Side=Index%2;
        const FVector At(1300,-2150+(Side?93:-93),90);
        auto* P=World->SpawnActor<AArenaRunner>(At,FRotator(0,Side?-168:168,0));
        auto* C=World->SpawnActor<AArenaPlayer>();
        Pawn=P;
        Card=C;
        if(!P || !C) return false;
        C->Team=P->DressedTeam=Side;
        C->RookStyle=P->DressedStyle=Side;
        C->SetPlayerId(1500+Index);
        P->SetPlayerState(C);
        LiveCollision=P->GetCapsuleComponent()->GetCollisionEnabled();
        if(LiveCollision==ECollisionEnabled::NoCollision) return false;
        P->GetCharacterMovement()->DisableMovement();
        P->SetActorTickEnabled(false);
        const FString Path=FString(TEXT("/Game/Rigs/Roster/"))+Skins[Index];
        auto* Mesh=P->GetMesh();
        ArenaOpponent::Dress(Mesh,Side,Side,false,*Path);
        Original=Mesh->GetSkeletalMeshAsset();
        if(!Original.IsValid() || Original->GetOutermost()->GetName()!=Path) return false;
        // A unique material parameter must outlive the original instance.
        auto* Tint=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
        if(!Tint) return false;
        Tint->SetScalarParameterValue(TEXT("TeamMix"),.04f);
        return true;
    }

    bool Check(AArenaState* State,int32 Age,int32 Side,bool bRespawn)
    {
        auto* P=Pawn.Get();
        if(!P || P->GetMesh()->GetSkeletalMeshAsset()!=Original.Get()) return false;
        if(Age<0){
            ArenaBotMotion::Update(P->GetMesh(),FVector::ZeroVector,P->GetActorForwardVector(),0,false,ArenaCatalog::EForm::Spark);
            return !P->GetMesh()->bHiddenInGame && !P->FallRig;
        }
        if(Age==0){
            P->Health=0;
            P->SetOutCollision(true);
            // This fixture specifically reviews detached branch assets.
            P->Wounds.bShatter=true;
            P->Wounds.Energy=1;
            P->FallExpires=State->GetServerWorldTimeSeconds()+6.;
            P->FallDirection=FVector(1.,Side?.26:-.26,.1).GetSafeNormal();
            P->UpdateFall(State);
            Fall=P->FallRig.Get();
            // Reusing the original material on respawn must not recolor remains.
            auto* Live=Cast<UMaterialInstanceDynamic>(P->GetMesh()->GetMaterial(0));
            if(!Live) return false;
            Live->SetScalarParameterValue(TEXT("TeamMix"),.73f);
        }
        P->UpdateFall(State);
        auto* Rig=Fall.Get();
        if(!Rig || !Rig->Fallen || P->FallRig!=Rig || !P->GetMesh()->bHiddenInGame ||
           P->GetCapsuleComponent()->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
           !Rig->Body || !Rig->Body->IsSimulatingPhysics() || Rig->Body->GetSkeletalMeshAsset()!=Original.Get()) return false;
        // Exercise the same pawn reset as a live match. Keep checking the old
        // body and its detached pieces after the new life changes the tint.
        if(bRespawn){
            auto* Mode=State->GetWorld()->GetAuthGameMode<AArenaMode>();
            if(!Mode) return false;
            Mode->ResetRunner(P);
            P->UpdateFall(State);
            auto* Mesh=P->GetMesh();
            auto* Live=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
            if(P->Health!=100 || P->FallRig || P->FallExpires || P->PresentedFall || P->bHiddenForFall ||
               P->GetCapsuleComponent()->GetCollisionEnabled()!=LiveCollision || Mesh->bHiddenInGame ||
               Mesh->GetSkeletalMeshAsset()!=Original.Get() || !Live || !Fall.IsValid() ||
               !FMath::IsNearlyEqual(Live->K2_GetScalarParameterValue(TEXT("TeamMix")),.73f)) return false;
            Live->SetScalarParameterValue(TEXT("TeamMix"),.32f);
        }
        auto Matches=[&](const USkinnedMeshComponent* Part){
            auto* Mat=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
            return Part->IsRegistered() && Part->GetSkinnedAsset()==Original.Get() && Mat && Mat->GetOuter()==Part &&
                   FMath::IsNearlyEqual(Mat->K2_GetScalarParameterValue(TEXT("TeamMix")),.04f);
        };
        if(!Matches(Rig->Body)) return false;
        int32 Count=0,Gibs=0;
        uint8 Models=0;
        for(const auto& Piece:Rig->Flying){
            if(auto* Part=Cast<ULabFragment>(Piece.Part.Get())){
                if(!Matches(Part)) return false;
                ++Count;
            }else if(Age==0){
                // A missing cooked mesh falls back to procedural geometry.
                // Test the spawned components, not just the source packages.
                auto* Chunk=Cast<UStaticMeshComponent>(Piece.Part.Get());
                if(!Chunk || !Chunk->IsRegistered() || !Chunk->GetStaticMesh() || !Chunk->GetMaterial(0)) return false;
                const FName Name=Chunk->GetStaticMesh()->GetFName();
                if(Name==TEXT("SM_GibFlesh")) Models|=1;
                else if(Name==TEXT("SM_GibBone")) Models|=2;
                else if(Name==TEXT("SM_GibArmor")) Models|=4;
                else return false;
                ++Gibs;
            }
        }
        return Count==3 && (Age!=0 || (Gibs==17 && Models==7));
    }
};

class FReview : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> Scene;
    TWeakObjectPtr<ACameraActor> Camera;
    FSubject Pair[2];
    FString Folder;
    int32 Frame=-20,Wait=0;
    bool bTick=false,bClean=false;
    int32 Gore=0;
public:
    FReview(FAutomationTestBase& InTest,UWorld* World):Test(InTest),Scene(World)
    {
        if(FParse::Value(FCommandLine::Get(),TEXT("FallReviewDir="),Folder))
            IFileManager::Get().MakeDirectory(*Folder,true);
    }
    bool Update() override
    {
        auto* World=Scene.Get();
        auto* State=World?World->GetGameState<AArenaState>():nullptr;
        auto* PC=World?World->GetFirstPlayerController():nullptr;
        auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        auto Finish=[&](const FString& Error){
            if(Error.Len()) Test.AddError(FString::Printf(TEXT("Fall review frame %d %s"),Frame,*Error));
            else Test.AddInfo(TEXT("Fall review verified 8 bodies and 24 detached branches with independent materials and 136 authored gibs through 8 respawns"));
            for(auto& Actor:Pair) Actor.Clear();
            if(PC && Viewer && Camera.IsValid()){
                PC->SetViewTarget(Viewer);
                Viewer->SetActorTickEnabled(bTick);
                Viewer->bCleanView=bClean;
                Viewer->GorePreset=Gore;
            }
            if(Camera.IsValid()) Camera->Destroy();
            return true;
        };
        if(!State || !Viewer || !State->bFromLobby || World->GetNetMode()!=NM_Standalone)
            return Finish(TEXT("needs standalone lobby"));
        if(!Camera.IsValid()){
            if(++Wait>360) return Finish(TEXT("warmup timeout"));
            if(!State->Ready || State->Warmup>0) return false;
            Camera=World->SpawnActor<ACameraActor>();
            if(!Camera.IsValid()) return Finish(TEXT("camera"));
            // Salt's local pawn otherwise restores its play camera every tick.
            bTick=Viewer->IsActorTickEnabled();
            bClean=Viewer->bCleanView;
            Gore=Viewer->GorePreset;
            Viewer->SetActorTickEnabled(false);
            Viewer->bCleanView=true;
            Viewer->GorePreset=2;
            auto* Lens=Camera->GetCameraComponent();
            Lens->SetFieldOfView(54);
            Lens->bConstrainAspectRatio=false;
            Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
            Lens->PostProcessSettings.MotionBlurAmount=0;
            const FVector Eye(875,-2150,135);
            Camera->SetActorLocationAndRotation(Eye,(FVector(1300,-2150,86)-Eye).Rotation());
        }
        if(Frame>=0 && !Folder.IsEmpty() &&
           (PC->GetViewTarget()!=Camera.Get() || !PC->PlayerCameraManager ||
            !PC->PlayerCameraManager->GetCameraLocation().Equals(Camera->GetActorLocation(),1.)))
            return Finish(TEXT("review camera lost"));
        PC->SetViewTarget(Camera.Get());
        if(Frame==Segment*UE_ARRAY_COUNT(Skins)/2) return Finish(TEXT(""));
        const int32 PairStart=Frame<0?0:Frame/Segment*2;
        for(int32 I=0;I<2;++I){
            auto& Subject=Pair[I];
            if(Frame==-20 || (Frame>0 && Frame%Segment==0)){
                Subject.Clear();
                if(!Subject.Spawn(World,PairStart+I)) return Finish(FString(TEXT("spawn "))+Skins[PairStart+I]);
            }
            const bool bRespawn=Frame%Segment==Segment-1;
            if(!Subject.Check(State,Frame%Segment-(I?44:23),I,bRespawn))
                return Finish(FString(bRespawn?TEXT("respawn continuity "):TEXT("mesh, material or physics "))+Skins[PairStart+I]);
        }
        if(Frame>=0 && !Folder.IsEmpty())
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frame),false,false);
        ++Frame;
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFallReviewTest,"ModArena.QA.FallReview",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFallReviewTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("StrikeDrill"))){
        AddInfo(TEXT("Use -StrikeDrill for an isolated Saltworks game at 30 Hz"));
        return true;
    }
    for(const auto& C:GEngine->GetWorldContexts()){
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetAuthGameMode<ASaltRunMode>()){
            ADD_LATENT_AUTOMATION_COMMAND(ArenaFallReview::FReview(*this,C.World()));
            return true;
        }
    }
    AddError(TEXT("No standalone Saltworks game"));
    return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBracePersistenceTest,"ModArena.Reaction.BracePersistence",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaBracePersistenceTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Brace world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    if(!TestNotNull(TEXT("Brace state"),State)) return false;
    State->bLobbyOpen=false;

    auto SpawnFall=[&](const FVector& Origin)->AImpactRig*
    {
        auto* Rig=World->SpawnActor<AImpactRig>();
        if(!Rig) return nullptr;
        Rig->Origin=Origin;
        Rig->LabMode=Rig->bLocomotionLab=true;
        Rig->bRelay=false;
        Rig->Rebuild();
        Rig->SetMotion(1);
        Rig->Body->TickAnimation(1.f/60.f,false);
        Rig->Body->RefreshBoneTransforms();
        FHitResult Hit;
        Hit.BoneName=TEXT("upperarm_l");
        Hit.ImpactPoint=Rig->Body->GetBoneLocation(Hit.BoneName);
        Hit.ImpactNormal=-FVector::ForwardVector;
        Rig->ImpactAt(Hit,false,FVector::ForwardVector,.9f,true,true);
        Rig->FallStartedAt=World->GetTimeSeconds()-0.1;
        State->ActiveFalls.AddDefaulted_GetRef().Rig=Rig;
        return Rig;
    };

    AImpactRig* Rig=SpawnFall(FVector::ZeroVector);
    AImpactRig* RigB=SpawnFall(FVector(800.,0.,0.));
    if(!TestNotNull(TEXT("Primary rig"),Rig) || !TestNotNull(TEXT("Secondary rig"),RigB)) return false;
    TestTrue(TEXT("Primary intact fall starts with bracing drives"),
        Rig->bIntactFall && Rig->Fallen && Rig->FallControl.IsValid() && Rig->BraceDrives>=3);
    TestTrue(TEXT("Secondary intact fall starts with bracing drives"),
        RigB->bIntactFall && RigB->Fallen && RigB->FallControl.IsValid() && RigB->BraceDrives>=3);

    const int32 DrivesInitial=Rig->BraceDrives;
    const int32 DrivesB=RigB->BraceDrives;

    // 100 ms Pulse follow-up on intact torso through TraceRemains keeps all drives.
    const FVector Chest=Rig->Body->GetBoneLocation(TEXT("spine_03"));
    State->TraceRemains(Chest-FVector(120.,0.,0.),Chest+FVector(120.,0.,0.),nullptr,.5f);
    TestTrue(TEXT("100 ms intact torso Pulse follow-up via TraceRemains preserves all drives"),
        Rig->RemainsHits==1 && Rig->FallControl.IsValid() && Rig->BraceDrives==DrivesInitial);

    // 100 ms Pulse follow-up on intact limb with non-detaching gore keeps all drives.
    Rig->RemainsGore=1;
    Rig->HitRemains(TEXT("lowerarm_r"),Rig->Body->GetBoneLocation(TEXT("lowerarm_r")),FVector::ForwardVector,.5f,INDEX_NONE);
    TestTrue(TEXT("100 ms non-detaching limb follow-up preserves all drives"),
        Rig->RemainsHits==2 && Rig->FallControl.IsValid() && Rig->BraceDrives==DrivesInitial);

    // Severing one arm releases only that branch while unaffected limbs keep bracing.
    Rig->RemainsGore=2;
    Rig->HitRemains(TEXT("lowerarm_l"),Rig->Body->GetBoneLocation(TEXT("lowerarm_l")),FVector::ForwardVector,.5f,INDEX_NONE);
    const int32 DrivesAfterCut=Rig->BraceDrives;
    TestTrue(TEXT("Severing left forearm removes only its branch drive"),
        Rig->Removed.Contains(TEXT("lowerarm_l")) && Rig->FallControl.IsValid() &&
        DrivesAfterCut>0 && DrivesAfterCut<DrivesInitial);

    // Find the detached loose fragment and verify follow-up hits preserve surviving drives.
    int32 LooseIdx=INDEX_NONE;
    for(int32 I=0;I<Rig->Flying.Num();++I){
        if(Cast<ULabFragment>(Rig->Flying[I].Part.Get()) && Rig->Flying[I].Rigid.IsValid()){
            LooseIdx=I;
            break;
        }
    }
    if(!TestTrue(TEXT("Detached loose limb fragment created"),LooseIdx!=INDEX_NONE)) return false;
    auto* LooseShape=Rig->Flying[LooseIdx].Rigid.Get();
    const int32 HitsBeforeLoose=Rig->RemainsHits;
    Rig->HitRemains(TEXT("lowerarm_l"),LooseShape->Bounds.Origin,FVector::ForwardVector,.5f,LooseIdx);
    TestTrue(TEXT("Loose-limb hit preserves surviving body drives"),
        Rig->RemainsHits==HitsBeforeLoose+1 && Rig->FallControl.IsValid() && Rig->BraceDrives==DrivesAfterCut);

    // Cross-rig TraceRemains: RigB (visited first) has a farther body hit while Rig has
    // a closer loose fragment hit. Only Rig's loose fragment may be hit.
    const FVector ChestB=RigB->Body->GetBoneLocation(TEXT("spine_03"));
    LooseShape->SetWorldLocation(ChestB-FVector(120.,0.,0.),false,nullptr,ETeleportType::TeleportPhysics);
    LooseShape->UpdateBounds();
    const int32 HitsBeforeCross=Rig->RemainsHits;
    State->TraceRemains(ChestB-FVector(240.,0.,0.),ChestB+FVector(120.,0.,0.),nullptr,.5f);
    TestTrue(TEXT("Closer loose-limb trace does not disturb farther victim drives"),
        Rig->RemainsHits==HitsBeforeCross+1 && Rig->FallControl.IsValid() && Rig->BraceDrives==DrivesAfterCut &&
        RigB->RemainsHits==0 && RigB->FallControl.IsValid() && RigB->BraceDrives==DrivesB);

    // Unknown bone name must not drop surviving drives.
    Rig->ReleaseFallControlForBranch(TEXT("not_a_real_bone"));
    TestTrue(TEXT("Invalid branch name preserves surviving drives"),
        Rig->FallControl.IsValid() && Rig->BraceDrives==DrivesAfterCut);

    // Preserve the four-second interactive aftermath window.
    Rig->FallStartedAt=World->GetTimeSeconds()-3.99;
    TestTrue(TEXT("Interactive window active at 3.99 s"),AImpactRig::AcceptsContact(World->GetTimeSeconds()-Rig->FallStartedAt));
    Rig->FallStartedAt=World->GetTimeSeconds()-4.00;
    TestFalse(TEXT("Interactive window closed at 4.00 s"),AImpactRig::AcceptsContact(World->GetTimeSeconds()-Rig->FallStartedAt));
    const int32 HitsAtExpiry=Rig->RemainsHits;
    State->TraceRemains(ChestB-FVector(240.,0.,0.),ChestB+FVector(120.,0.,0.),nullptr,.5f);
    TestTrue(TEXT("Expired fall is pruned without modifying hits"),
        Rig->RemainsHits==HitsAtExpiry && !State->ActiveFalls.ContainsByPredicate([Rig](const auto& F){return F.Rig.Get()==Rig;}));

    // Passive Chaos release on control expiry clears both FallControl and BraceDrives.
    Rig->FallStartedAt=World->GetTimeSeconds()-1.5;
    Rig->AdvanceFallControl();
    TestTrue(TEXT("Passive Chaos release zeroes BraceDrives"),!Rig->FallControl && Rig->BraceDrives==0);

    // Respawn / rebuild cleanup clears FallControl and BraceDrives.
    RigB->Rebuild();
    TestTrue(TEXT("Rebuild cleanup clears FallControl and BraceDrives"),
        !RigB->FallControl && RigB->BraceDrives==0 && !RigB->Fallen && RigB->Health==100);
    return !HasAnyErrors();
}
#endif
