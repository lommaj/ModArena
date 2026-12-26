#include "ArenaGear.h"
#include "Conversion/SurgeRing.h"
#include "ArenaGripPose.h"
#include "Conversion/CircuitPlay.h"
#include "ArenaViewModel.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltPresentation.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Conversion/RelayMode.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

namespace ArenaWear
{
void Remove(TWeakObjectPtr<UProceduralMeshComponent>& Existing)
{
    DestroyArenaCore(Existing.Get());
    Existing.Reset();
}

static bool MechanismMotion(const APlayerController* PC)
{
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    return Viewer && !Viewer->bStableView && !Viewer->bReduced && Viewer->EffectsPreset!=0;
}

bool Visible(const AArenaState* S)
{
    return S && S->bFromLobby && S->Ready && !S->bLobbyOpen && S->Winner<0 && S->Alloy;
}
}

void FArenaHeldFlash::Advance(UProceduralMeshComponent* Part,float Dt,bool Visible)
{
    if(!Part || Section==INDEX_NONE) return;
    const bool Show=Remaining>0.f && Visible;
    if(Part->IsMeshSectionVisible(Section)!=Show)
        Part->SetMeshSectionVisible(Section,Show);
    Remaining=FMath::Max(0.f,Remaining-Dt);
}

FQuat ArenaGear::DuetLeftRotation()
{
    // The left wrist has opposite local palm axes. Reflect the gun's Y
    // direction too so the resulting transform remains a proper rotation.
    return (ArenaGripPose::WeaponInHandRotation(EArenaGripStyle::PairedDual)*
        FQuat(FVector::RightVector,UE_DOUBLE_PI)).GetNormalized();
}

float UArenaGear::WeaverDrive() const
{
    const auto* Heavy=Cast<ARelayRunner>(GetOwner());
    if(!Heavy || Heavy->RelayRole!=Relay::Weaver || Heavy->RelayWeaponSlot || Heavy->ReloadEnd>0 ||
       Heavy->Health<=0 || Heavy->Frozen) return 0.f;
    // Read the replicated start clock on the observed pawn, never the viewer.
    if(Heavy->SpinStart>=0.f) return Heavy->SpinFraction();
    return GetWorld()->GetTimeSeconds()<WeaverPulseEnd?1.f:0.f;
}

void UArenaGear::RemoveDuetLeft()
{
    ArenaWear::Remove(DuetLeft);
    DuetAction={};
    DuetFlash={};
    bNextDuetLeft=bLastDuetLeft=false;
}

void UArenaGear::UpdatePresentation(AArenaRunner* Hero,AArenaState* State,float Dt)
{
    if(!State || (!State->bFromLobby && !Attachment.IsValid() && !DuetLeft.IsValid() && !Watching)) return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Viewed=PC && PC->IsLocalController() && PC->GetPawn()!=Hero && PC->GetViewTarget()==Hero;
    if(Viewed || Watching) Hero->UpdateViewModel(State,Dt);
    Watching=Viewed;
    auto* Rig=Hero->GetMesh();
    auto* Field=Cast<ARelayRunner>(Hero);
    if((Field && Field->bFeigning) || !ArenaWear::Visible(State) || !Hero->Scorecard() || (!Hero->Frozen && Hero->Health<=0) ||
       !Rig || !Rig->GetSkeletalMeshAsset() || Rig->IsSimulatingPhysics()){
        ArenaWear::Remove(Attachment);
        RemoveDuetLeft();
        HeldFlash={};
        return;
    }
    const bool Mask=Field && Field->RelayRole==Relay::Spy && Field->DisguiseTeam>=0 && Field->DisguiseRole<Relay::Count;
    const int32 Kit=Mask?Field->DisguiseRole:ArenaCatalog::Kit(Hero);
    const auto& Row=ArenaCatalog::View(State,Equipped,Kit);
    const uint8 Visual=uint8(Row.Form);
    const bool SwapTool=Attachment.IsValid() && Visual==uint8(ArenaCatalog::EForm::Mender) &&
        (Attachment->ComponentHasTag(TEXT("ArenaForm.injector"))!=(Kit==Relay::Count+4));
    if(Attachment.IsValid() && (Attachment->GetAttachParent()!=Rig || Worn!=Visual || SwapTool))
        ArenaWear::Remove(Attachment);
    if(!Attachment.IsValid()){
        RemoveDuetLeft();
        Attachment=AttachArenaCore(State,Rig,Equipped,Kit);
        Worn=Visual;
        HeldAction.Bind(Attachment.Get(),ArenaCatalog::EForm(Visual));
        HeldFlash.Bind(Attachment.Get(),ArenaCatalog::EForm(Visual));
    }
    const bool Pair=Row.Form==ArenaCatalog::EForm::Duet && IsDualWielding() && Attachment.IsValid();
    if(DuetLeft.IsValid() && (!Pair || DuetLeft->GetAttachParent()!=Rig)) RemoveDuetLeft();
    if(Pair && !DuetLeft.IsValid()){
        DuetLeft=AttachArenaCoreRow(State,Rig,Row,true);
        bNextDuetLeft=bLastDuetLeft=false;
        DuetAction.Bind(DuetLeft.Get(),Row.Form);
        DuetFlash.Bind(DuetLeft.Get(),Row.Form);
    }
    if(DuetLeft.IsValid()){
        DuetAction.Advance(Dt);
        DuetFlash.Advance(DuetLeft.Get(),Dt,!Viewed);
    }
    float Progress=0;
    if(auto* Salt=Cast<ASaltRunner>(Hero); Salt && Attachment.IsValid()){
        Progress=!Viewed && Salt->Ammo.Kit==Kit ?
            Salt->Ammo.Progress(State->GetServerWorldTimeSeconds()):0.f;
        ArenaView::DrawHeldReload(Attachment.Get(),State,ArenaCatalog::EForm(Visual),Progress);
    }
    if(Field && !Mask) Progress=Field->LoadProgress();
    if(HeldAction.MeterSize && Visual==uint8(ArenaCatalog::EForm::Surge)){
        HeldAction.SyncMeter(Surge::Multiplier(Hero->GetActorLocation()));
    }else if(HeldAction.MeterSize){
        const auto Load=LoadCue();
        HeldAction.SyncMeter(Load.Count);
        if(HeldAction.MeterSize==6){
            const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
            const bool Animate=Viewer && !Viewer->bStableView && !Viewer->bReduced && Viewer->EffectsPreset!=0;
            HeldAction.IndexWisp(Load,Animate,CircuitPlay::FTriggerState::RocketLoadIntervalSec*(Hero->HasteTime>0.f?.74f:1.f));
        }
    }
    if(HeldAction.Weaver) HeldAction.SpinDemand=Mask?0.f:WeaverDrive();
    HeldAction.Advance(Dt,Progress,(!HeldAction.Rotary && !HeldAction.Weaver && !HeldAction.SecondFeed.IsValid() && !HeldAction.HeatShield && !HeldAction.Rime && HeldAction.MeterSize!=3) ||
        ArenaWear::MechanismMotion(PC));
    if(Visual==uint8(ArenaCatalog::EForm::Translocator))
        HeldAction.SyncCradle(State->HasDeployedBeacon(Hero->Scorecard()->GetPlayerId()));
    const bool Carbine=Row.Form==ArenaCatalog::EForm::M4A1S;
    const bool Quiet=Carbine && SaltPresentation::QuietCarbine(Hero);
    if(Carbine && HeldAction.Emitter.IsValid())
        HeldAction.Emitter->SetVectorParameterValue(TEXT("Signal"),SaltPresentation::Selector(Quiet));
    // Retain the shot clock for the spectator's recoil even without light.
    HeldFlash.Advance(Attachment.Get(),Dt,!Viewed && !Quiet);
}

void UArenaGearPool::UpdateBotGear(AArenaState* State,float Dt)
{
    // Snapshot-based arena opponents own impact rigs instead of runner pawns.
    const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    const auto& Rigs=Mode?Mode->Bots:State->RemoteBots;
    const int32 Num=ArenaWear::Visible(State)?Rigs.Num():0;
    for(int32 I=Num;I<BotItems.Num();++I) ArenaWear::Remove(BotItems[I]);
    BotItems.SetNum(Num);
    BotActions.SetNum(Num);
    BotFlashes.SetNum(Num);
    BotStyles.SetNumZeroed(Num);
    for(int32 I=0;I<Num;++I){
        auto* Bot=Rigs[I].Get();
        auto* Rig=IsValid(Bot)?Bot->Body.Get():nullptr;
        const bool Down=!Mode && State->Snapshot.IsValidIndex(I) && State->Snapshot[I].Down;
        auto& Part=BotItems[I];
        if(Down || !IsValid(Rig) || Bot->Fallen || Rig->IsSimulatingPhysics()){
            ArenaWear::Remove(Part);
            continue;
        }
        const uint8 Style=Mode?Mode->Stats[I].Bag.Selected:
            State->Snapshot.IsValidIndex(I)?State->Snapshot[I].Equipped:0;
        if(Part.IsValid() && (Part->GetAttachParent()!=Rig || BotStyles[I]!=Style)) ArenaWear::Remove(Part);
        if(!Part.IsValid()){
            Part=AttachArenaCore(State,Rig,Style,0);
            BotStyles[I]=Style;
            const auto Form=ArenaCatalog::View(State,Style,0).Form;
            BotActions[I].Bind(Part.Get(),Form);
            BotFlashes[I].Bind(Part.Get(),Form);
        }
        const bool Conduit=BotActions[I].MeterSize==3;
        if(Conduit) BotActions[I].SyncMeter(Surge::Multiplier(Bot->GetActorLocation()));
        BotActions[I].Advance(Dt,0.,(!BotActions[I].Rotary && !BotActions[I].SecondFeed.IsValid() && !BotActions[I].HeatShield && !BotActions[I].Rime && !Conduit) ||
            ArenaWear::MechanismMotion(GetWorld()->GetFirstPlayerController()));
        if(Style==CircuitPlay::Translocator && ArenaCatalog::IsCircuit(State))
            BotActions[I].SyncCradle(State->HasDeployedBeacon(AArenaState::BotId(I)));
        BotFlashes[I].Advance(Part.Get(),Dt,true);
    }
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "Conversion/CircuitMode.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDuetCueTest,"ModArena.Gear.DuetCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaDuetCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Remote=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!Pool || !PC || !Viewer || !Local || !Remote || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ACircuitMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    State->Layout=TEXT("PumpHouse");
    State->Warmup=0;
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Remote->SetPlayerId(2);
    Shooter->SetPlayerState(Remote);
    State->AddPlayerState(Remote);
    Shooter->Health=Viewer->Health=100;
    Shooter->HasteTime=0.f;
    Viewer->Volume=0.f;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    constexpr uint8 Slot=CircuitPlay::Duet;
    constexpr auto Form=ArenaCatalog::EForm::Duet;
    Gear->Inventory.Selected=Gear->Equipped=Slot;
    auto* Rig=Shooter->GetMesh();
    if(!Rig || !Rig->GetSkeletalMeshAsset()) return false;
    Rig->SetAnimationMode(EAnimationMode::AnimationBlueprint);
    Rig->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
    Rig->InitAnim(true);
    auto* Anim=Cast<UArenaLocomotionAnimInstance>(Rig->GetAnimInstance());
    if(!TestNotNull(TEXT("Duet locomotion rig"),Anim)) return false;
    auto Pose=[&](){
        Anim->SetMotionState(FVector::ZeroVector,FVector::ForwardVector,0.f,false);
        Anim->SetWeaponGrip(Form);
        for(int32 I=0;I<12;++I) Rig->TickAnimation(.05f,false);
        Rig->RefreshBoneTransforms();
        Gear->UpdatePresentation(Shooter,State,.01f);
    };
    Pose();
    auto* Right=Gear->Attachment.Get();
    if(!TestTrue(TEXT("Starter uses its solo grip"),Right && !Gear->HeldDuetLeft() &&
        !Anim->GetLocomotionProxy().bPairedDuet && Gear->GrantDualDuet())) return false;
    Pose();
    auto* Left=Gear->DuetLeft.Get();
    if(!TestTrue(TEXT("Pair mounts both working slides and both independent emitters"),
        Anim->GetLocomotionProxy().bPairedDuet && Left && Right==Gear->Attachment.Get() &&
        Left->GetAttachSocketName()==TEXT("hand_l") && Right->GetAttachSocketName()==TEXT("hand_r") &&
        Gear->HeldAction.Part.IsValid() && Gear->DuetAction.Part.IsValid() &&
        Gear->HeldAction.Emitter.IsValid() && Gear->DuetAction.Emitter.IsValid() &&
        Gear->DuetAction.Emitter!=Gear->HeldAction.Emitter &&
        Gear->HeldFlash.Section!=INDEX_NONE && Gear->DuetFlash.Section!=INDEX_NONE)) return false;
    const auto* Contacts=ArenaGripPose::Contacts(Form);
    if(!Contacts) return false;
    const auto R=Right->GetRelativeTransform()*Rig->GetSocketTransform(TEXT("hand_r"));
    const auto L=Left->GetRelativeTransform()*Rig->GetSocketTransform(TEXT("hand_l"));
    TestTrue(TEXT("Both hands aim forward with one rear grip in each palm"),
        R.TransformPosition(Contacts->Rear).Equals(Rig->GetSocketTransform(TEXT("hand_r")).TransformPosition(ArenaGripPose::HandPalmLocalOffset()),.02) &&
        L.TransformPosition(Contacts->Rear).Equals(Rig->GetSocketTransform(TEXT("hand_l")).TransformPosition(ArenaGripPose::SupportPalmLocalOffset()),.02) &&
        FVector::Dist(R.GetLocation(),L.GetLocation())>20. &&
        (R.GetRotation().GetForwardVector()|L.GetRotation().GetForwardVector())>.98);
    const auto Signal=[](const ArenaView::FMechanism& M){
        return M.Emitter->K2_GetVectorParameterValue(TEXT("Signal")).G;
    };
    auto CheckShot=[&](bool Offhand,bool Follow,bool Quiet){
        const uint32 Before=Gear->ShotSequence();
        auto& Active=Offhand?Gear->DuetAction:Gear->HeldAction;
        auto& Idle=Offhand?Gear->HeldAction:Gear->DuetAction;
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,Offhand);
        Gear->UpdatePresentation(Shooter,State,.016f);
        const auto& Grip=Anim->GetLocomotionProxy();
        TestTrue(TEXT("Muted accepted event has the correct side and per-hand clock"),
            Gear->ShotSequence()==Before+1 && Gear->LastDuetLeft()==Offhand && Gear->Watching==Follow &&
            FMath::IsNearlyEqual(Gear->RemoteShotPeriod(),(Offhand?.125f:.24f)*1.1f*(Shooter->HasteTime>0?.74f:1.f),.0001f));
        TestTrue(TEXT("One mounted impulse and emitter, no second world flash during follow"),
            !Idle.Active && Idle.Part->GetRelativeTransform().Equals(FTransform::Identity,.001) &&
            Active.Active==!Quiet && (Active.Part->GetRelativeLocation().X<-.01)==!Quiet &&
            (Signal(Active)>Signal(Idle)+.1f)==!Quiet &&
            Right->IsMeshSectionVisible(Gear->HeldFlash.Section)==(!Offhand && !Follow && !Quiet) &&
            Left->IsMeshSectionVisible(Gear->DuetFlash.Section)==(Offhand && !Follow && !Quiet) &&
            (Gear->RemoteFlashTime()>0.f)==!Quiet);
        TestTrue(TEXT("Separate wrist springs, shared stock response"),
            Grip.Stock.Settle>0.f && (Grip.DuetLeftWrist.Settle>0.f)==(Offhand && !Quiet) &&
            (Grip.DuetRightWrist.Settle>0.f)==(!Offhand && !Quiet));
        Gear->UpdatePresentation(Shooter,State,.25f);
        Pose();
    };
    CheckShot(false,false,false);
    CheckShot(true,false,false);
    Shooter->HasteTime=1.f;
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    CheckShot(false,true,false);
    CheckShot(true,true,false);
    Viewer->bReduced=true;
    CheckShot(false,true,true);
    CheckShot(true,true,true);
    Viewer->bReduced=false;
    TWeakObjectPtr<UProceduralMeshComponent> PriorLeft=Left;
    const auto PriorSlide=Gear->DuetAction.Part;
    Gear->Equipped=CircuitPlay::Chorus;
    Gear->UpdatePresentation(Shooter,State,.01f);
    const uint32 Before=Gear->ShotSequence();
    Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,false);
    TestTrue(TEXT("Swap removes left descendants and ignores stale paired event"),!PriorLeft.IsValid() &&
        !PriorSlide.IsValid() && !Gear->HeldDuetLeft() && Gear->ShotSequence()==Before && !Gear->LastDuetLeft());
    Gear->Equipped=Slot;
    Pose();
    CheckShot(false,true,false);
    Shooter->Health=0;
    Gear->UpdatePresentation(Shooter,State,.01f);
    TestTrue(TEXT("Death clears both hands"),!Gear->Attachment.IsValid() && !Gear->HeldDuetLeft() &&
        !Gear->DuetAction.Part.IsValid() && Gear->DuetFlash.Section==INDEX_NONE);
    UArenaGear::ResetFor(Shooter);
    Shooter->Health=100;
    Pose();
    TestTrue(TEXT("Fresh life restores solo guard"),!Gear->IsDualWielding() && Gear->Attachment.IsValid() &&
        !Gear->HeldDuetLeft() && !Anim->GetLocomotionProxy().bPairedDuet);
    return !HasAnyErrors();
}
#endif
