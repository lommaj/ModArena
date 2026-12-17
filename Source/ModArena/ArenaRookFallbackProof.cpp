#include "ArenaRookFallbackProof.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCrest.h"
#include "ArenaOpponent.h"
#include "ArenaRookHair.h"
#include "LabRigProfile.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/PhysicsAsset.h"

namespace ArenaRookFallbackProof
{
    struct FSubstitution
    {
        const USkeletalMeshComponent* Body;
        USkeletalMesh* Base;
        USkeletalMesh* Sleeves;
    };
    static thread_local const FSubstitution* Active=nullptr;

    USkeletalMesh* Candidate(const USkeletalMeshComponent* Body,const TCHAR* Package,USkeletalMesh* Loaded)
    {
        if(!Active || Active->Body!=Body) return Loaded;
        if(!FCString::Strcmp(Package,TEXT("/Game/Rigs/Rook/SK_Rook"))) return Active->Base;
        if(!FCString::Strcmp(Package,TEXT("/Game/Rigs/Rook/SK_RookSleeves"))) return Active->Sleeves;
        return Loaded;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRookFallbackProof,"ModArena.Cast.RookFallback",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaRookFallbackProof::RunTest(const FString&)
{
    using namespace ArenaRookFallbackProof;
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts()){
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone){
            World=Context.World();
            break;
        }
    }
    auto* Original=LoadObject<USkeletalMesh>(nullptr,RelayRig::Primary);
    auto* Rook=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Rook/SK_Rook"));
    auto* Sleeves=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Rook/SK_RookSleeves"));
    auto* Run=LoadObject<UAnimSequence>(nullptr,RelayRig::Clips[1].Path);
    auto* Idle=LoadObject<UAnimSequence>(nullptr,RelayRig::Clips[0].Path);
    if(!TestNotNull(TEXT("standalone game"),World) || !TestNotNull(TEXT("template"),Original) ||
       !TestNotNull(TEXT("normal outfit"),Rook) || !TestNotNull(TEXT("fallen outfit"),Sleeves) ||
       !TestNotNull(TEXT("run clip"),Run) || !TestNotNull(TEXT("idle clip"),Idle) ||
       !TestNotNull(TEXT("template skeleton"),Original->GetSkeleton()) ||
       !TestNotNull(TEXT("template physics"),Original->GetPhysicsAsset())) return false;

    // Each transient candidate violates only one compatibility check. Nothing
    // is written to a package or to the real mannequin, Rook or sleeves.
    auto* WrongSkeleton=NewObject<USkeletalMesh>(GetTransientPackage(),NAME_None,RF_Transient);
    WrongSkeleton->SetSkeleton(NewObject<USkeleton>(WrongSkeleton,NAME_None,RF_Transient));
    WrongSkeleton->SetPhysicsAsset(Original->GetPhysicsAsset());
    auto* WrongPhysics=NewObject<USkeletalMesh>(GetTransientPackage(),NAME_None,RF_Transient);
    WrongPhysics->SetSkeleton(Original->GetSkeleton());
    WrongPhysics->SetPhysicsAsset(NewObject<UPhysicsAsset>(WrongPhysics,NAME_None,RF_Transient));

    auto* Body=NewObject<USkeletalMeshComponent>();
    Body->SetSkeletalMesh(Original);
    Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->SetGenerateOverlapEvents(false);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Body->SetWorldLocation(FVector(50,10,24000));
    Body->RegisterComponentWithWorld(World);
    Body->PlayAnimation(Run,true);
    Body->SetPosition(.2f*Run->GetPlayLength(),false);
    Body->RefreshBoneTransforms();
    auto* Paint=Body->CreateDynamicMaterialInstance(0);
    const int32 Hand=Body->GetBoneIndex(TEXT("hand_r"));
    const int32 Head=Body->GetBoneIndex(TEXT("head"));
    const FTransform Pose=Body->GetComponentTransform();
    const FName Profile=Body->GetCollisionProfileName();
    const auto Position=Body->GetPosition();
    const auto* Player=Body->GetSingleNodeInstance();
    TestNotNull(TEXT("template material override"),Paint);
    TestNotNull(TEXT("running animation player"),Player);
    TestTrue(TEXT("template hand and head joints"),Hand!=INDEX_NONE && Head!=INDEX_NONE);

    auto Try=[Body](USkeletalMesh* Base,USkeletalMesh* Fallen,bool UseFallen){
        const FSubstitution Override{Body,Base,Fallen};
        TGuardValue<const FSubstitution*> Guard(ArenaRookFallbackProof::Active,&Override);
        ArenaOpponent::Dress(Body,1,0,UseFallen);
    };
    AddExpectedMessagePlain(FString::Printf(TEXT("ROOK skipped unavailable or incompatible rig on %s"),
        *Original->GetName()),ELogVerbosity::Warning,EAutomationExpectedMessageFlags::Contains,4);
    auto RetainsTemplate=[&](const TCHAR* Reason,USkeletalMesh* Candidate,bool Fallen){
        Try(Candidate,nullptr,Fallen);
        auto* Current=Body->GetSingleNodeInstance();
        TestTrue(Reason,Body->IsRegistered() && Body->GetSkeletalMeshAsset()==Original &&
            Body->GetPhysicsAsset()==Original->GetPhysicsAsset() && Body->GetCollisionProfileName()==Profile &&
            Body->GetCollisionEnabled()==ECollisionEnabled::QueryOnly && Body->GetComponentTransform().Equals(Pose) &&
            Body->GetBoneIndex(TEXT("hand_r"))==Hand && Body->GetBoneIndex(TEXT("head"))==Head &&
            Current && Current==Player && Current->GetCurrentAsset()==Run && Body->IsPlaying() &&
            FMath::IsNearlyEqual(Body->GetPosition(),Position) && Body->GetMaterial(0)==Paint &&
            Body->GetAttachChildren().IsEmpty());
    };
    RetainsTemplate(TEXT("missing base"),nullptr,false);
    RetainsTemplate(TEXT("wrong skeleton with correct physics"),WrongSkeleton,false);
    RetainsTemplate(TEXT("wrong physics with correct skeleton"),WrongPhysics,false);
    RetainsTemplate(TEXT("missing sleeves and base"),nullptr,true);
    Body->TickAnimation(.02f,false);
    Body->RefreshBoneTransforms();
    TestTrue(TEXT("template animation can advance after fallback"),Body->GetPosition()>Position);

    Try(Rook,nullptr,true);
    TestTrue(TEXT("missing sleeves use base and idle"),Body->GetSkeletalMeshAsset()==Rook &&
        Body->GetSingleNodeInstance() && Body->GetSingleNodeInstance()->GetCurrentAsset()==Idle && Body->IsPlaying());
    // A successful lookup after the override must still see the cached real rig.
    ArenaOpponent::Dress(Body,1,0,true);
    TestTrue(TEXT("normal fallen rig restored"),Body->GetSkeletalMeshAsset()==Sleeves);
    Try(Rook,WrongSkeleton,true);
    TestTrue(TEXT("incompatible sleeves use base"),Body->GetSkeletalMeshAsset()==Rook);
    ArenaOpponent::Dress(Body,1,0,true);
    Try(Rook,WrongPhysics,true);
    TestTrue(TEXT("wrong sleeve physics use base"),Body->GetSkeletalMeshAsset()==Rook);
    ArenaOpponent::Dress(Body,1,0,true);
    ArenaOpponent::Dress(Body,1,0,false);
    TestTrue(TEXT("respawn outfit and joints recovered"),Body->GetSkeletalMeshAsset()==Rook &&
        Body->GetNumMaterials()==10 && Body->GetBoneIndex(TEXT("head"))!=INDEX_NONE &&
        Body->GetBoneIndex(TEXT("hand_r"))!=INDEX_NONE && Body->IsPlaying());

    ArenaCrest::Clear(Body);
    ArenaRookHair::Clear(Body);
    Body->DestroyComponent();
    if(!HasAnyErrors()) UE_LOG(LogTemp,Display,TEXT("ROOK_FALLBACK passed preserved=4 sleeves=3 recovery=1"));
    return !HasAnyErrors();
}
#endif
