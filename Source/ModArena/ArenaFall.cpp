#include "ArenaMode.h"
#include "ArenaOpponent.h"
#include "GoreLab.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AArenaRunner::SetOutCollision(bool Out)
{
    auto* Capsule=GetCapsuleComponent();
    if(Out && !LiveCollision.IsSet()){
        LiveCollision=Capsule->GetCollisionEnabled();
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }else if(!Out && LiveCollision.IsSet()){
        Capsule->SetCollisionEnabled(LiveCollision.GetValue());
        LiveCollision.Reset();
    }
}

void AArenaRunner::ClearFall()
{
    if(IsValid(FallRig)) FallRig->Destroy();
    FallRig=nullptr;
}

void AArenaRunner::EndPlay(const EEndPlayReason::Type Reason)
{
    ClearFall();
    Super::EndPlay(Reason);
}

void AArenaRunner::UpdateFall(const AArenaState* State)
{
    // The runner remains possessed. Never turn its movement or hit capsule into
    // a physics body. An out-of-round spectator has no fall to replay.
    const bool Out=State && State->bFromLobby && State->Ready && !State->bLobbyOpen &&
        Health<=0 && !Frozen && !State->FreezeGame();
    if(!HasAuthority()) SetOutCollision(Out);
    if(Out!=bHiddenForFall){
        GetMesh()->SetHiddenInGame(Out,true);
        bHiddenForFall=Out;
    }
    if(!Out || FallExpires<=0 || State->GetServerWorldTimeSeconds()>=FallExpires){
        if(FallRig) ClearFall();
        if(!Out) PresentedFall=0;
        return;
    }
    if(PresentedFall==FallExpires) return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Viewer=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* Card=Scorecard();
    if(!Viewer || !Card || (State->TeamGame() && Card->Team<0)) return;
    ClearFall();
    // A newly relevant player may already have been out for several seconds.
    // Hide the eliminated pawn without replaying the original burst on late join.
    const double Remaining=FallExpires-State->GetServerWorldTimeSeconds();
    if(Remaining>6.25 || Remaining<5.25) return;
    auto* Rig=GetWorld()->SpawnActor<AImpactRig>();
    if(!Rig) return;
    PresentedFall=FallExpires;
    FallRig=Rig;
    Rig->Origin=GetMesh()->GetComponentLocation();
    Rig->bRelay=false;
    Rig->Rebuild();
    auto* Body=Rig->Body.Get();
    ArenaOpponent::Dress(Body,Card->RookStyle>=0?Card->RookStyle:Card->GetPlayerId(),Card->Team,true);
    Body->SetWorldTransform(GetMesh()->GetComponentTransform(),false,nullptr,ETeleportType::TeleportPhysics);
    Body->SetCanEverAffectNavigation(false);
    Body->SetGenerateOverlapEvents(false);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    if(auto* Animation=GetMesh()->GetSingleNodeInstance()){
        if(auto* Clip=Animation->GetCurrentAsset()){
            Body->PlayAnimation(Clip,true);
            Body->SetPosition(GetMesh()->GetPosition(),false);
        }
    }
    Body->TickAnimation(0,false);
    Body->RefreshBoneTransforms();

    const uint32 Seed=uint32(Card->GetPlayerId())*7919u+uint32(FallExpires*100.);
    const bool Full=Viewer->EffectsPreset==2 && !Viewer->bReduced;
    const FVector Push=FallDirection.IsNearlyZero()?-GetActorForwardVector():FVector(FallDirection);
    if(Full){
        const FName Arm=(Seed&1u)?TEXT("lowerarm_r"):TEXT("lowerarm_l");
        if(Body->GetBoneIndex(Arm)!=INDEX_NONE){
            const FVector At=Body->GetBoneLocation(Arm);
            Rig->PresentImpact({Arm,At,Push,Viewer->EffectScale(State->Rules.Spray),Seed,1,true});
        }
    }
    Rig->PresentElimination(Full,Seed);
    Rig->Collapse(Push*180+FVector(0,0,90));
}
