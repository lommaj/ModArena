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

void FArenaHeldFlash::Advance(UProceduralMeshComponent* Part,float Dt,bool Visible,bool Right)
{
    if(!Part || Section==INDEX_NONE) return;
    const bool Show=Remaining>0.f && Visible;
    const bool UseRight=Right && RightSection!=INDEX_NONE;
    if(Part->IsMeshSectionVisible(Section)!=(Show && !UseRight))
        Part->SetMeshSectionVisible(Section,Show && !UseRight);
    if(RightSection!=INDEX_NONE && Part->IsMeshSectionVisible(RightSection)!=(Show && UseRight))
        Part->SetMeshSectionVisible(RightSection,Show && UseRight);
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
    bLastDuetLeft=false;
}

const UProceduralMeshComponent* UArenaGearPool::BotMount(int32 Index) const
{
    return BotItems.IsValidIndex(Index)?BotItems[Index].Get():nullptr;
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
        // Sample the launch after the replicated pose and mechanisms settle.
        if(State->GetNetMode()==NM_Client && !Hero->IsLocallyControlled()){
            if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()){
                Pool->AddTickPrerequisiteComponent(this);
                Pool->AddTickPrerequisiteComponent(Rig);
            }
        }
    }
    const bool Pair=Row.Form==ArenaCatalog::EForm::Duet && IsDualWielding() && Attachment.IsValid();
    if(DuetLeft.IsValid() && (!Pair || DuetLeft->GetAttachParent()!=Rig)) RemoveDuetLeft();
    if(Pair && !DuetLeft.IsValid()){
        DuetLeft=AttachArenaCoreRow(State,Rig,Row,true);
        bLastDuetLeft=false;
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
    HeldAction.Advance(Dt,Progress,(!HeldAction.Rotary && !HeldAction.Weaver && !HeldAction.SecondFeed.IsValid() && !HeldAction.HeatShield && !HeldAction.Rime &&
        !HeldAction.GlacierWindow.IsValid() && HeldAction.MeterSize!=3) ||
        ArenaWear::MechanismMotion(PC));
    if(Visual==uint8(ArenaCatalog::EForm::Translocator))
        HeldAction.SyncCradle(State->HasDeployedBeacon(Hero->Scorecard()->GetPlayerId()));
    const bool Carbine=Row.Form==ArenaCatalog::EForm::M4A1S;
    const bool Quiet=Carbine && SaltPresentation::QuietCarbine(Hero);
    if(Carbine && HeldAction.Emitter.IsValid())
        HeldAction.Emitter->SetVectorParameterValue(TEXT("Signal"),SaltPresentation::Selector(Quiet));
    // Retain the shot clock for the spectator's recoil even without light.
    HeldFlash.Advance(Attachment.Get(),Dt,!Viewed && !Quiet,LastSwiftRight());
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
        // Snapshots and the authority move Body directly. The rig actor
        // need not have a root component and can still report the origin.
        if(Conduit) BotActions[I].SyncMeter(Surge::Multiplier(Rig->GetComponentLocation()));
        BotActions[I].Advance(Dt,0.,(!BotActions[I].Rotary && !BotActions[I].SecondFeed.IsValid() && !BotActions[I].HeatShield && !BotActions[I].Rime &&
            !BotActions[I].GlacierWindow.IsValid() && !Conduit) ||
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
#include "ArenaMechanismProof.h"

// Exercise the registered camera, runner and snapshot bot. No armory override
// or direct meter assignment is allowed to stand in for a live position.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaWorldMeterTest,"ModArena.Gear.WorldMeters",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaWorldMeterTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Other=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Remote=World->SpawnActor<AArenaPlayer>();
    auto* Bot=World->SpawnActor<AImpactRig>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    auto* Gear=Other?Other->FindComponentByClass<UArenaGear>():nullptr;
    if(!TestTrue(TEXT("World meter fixture"),PC && Viewer && Local && Remote && Bot &&
        Pool && Gear && Pool->IsRegistered() && Gear->IsRegistered() && State->Alloy)) return false;
    World->SetGameState(State);
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Warmup=0;
    State->Playlist=TEXT("DM");
    State->Rules.Title=TEXT("SURGE");
    State->Layout=TEXT("Conduit");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Remote->SetPlayerId(2);
    Other->SetPlayerState(Remote);
    State->AddPlayerState(Remote);
    Viewer->Health=Other->Health=100;
    Viewer->Volume=0.f;
    Viewer->EffectsPreset=1;
    Viewer->bStableView=Viewer->bReduced=false;
    Bot->bRelay=false;
    Bot->Model=0;
    Bot->Origin=FVector(-620,0,220);
    Bot->Rebuild();
    if(!Bot->Body) return false;
    State->RemoteBots.Add(Bot);
    State->Snapshot.SetNum(1);
    auto Tick=[&](float Dt){
        Viewer->UpdateViewModel(State,Dt);
        Gear->TickComponent(Dt,LEVELTICK_All,nullptr);
        Pool->TickComponent(Dt,LEVELTICK_All,nullptr);
    };
    struct FMeter
    {
        UMaterialInstanceDynamic* Lamp=nullptr;
        UStaticMeshComponent* Plate=nullptr;
        bool Reads(float Red) const
        {
            return IsValid(Lamp) && IsValid(Plate) && Plate->IsRegistered() && Plate->IsVisible() &&
                FMath::IsNearlyEqual(Lamp->K2_GetVectorParameterValue(TEXT("Signal")).R,Red,.001f);
        }
    };
    auto Read=[](AActor* Source,const TCHAR* Expected,bool Camera=false){
        FMeter Result;
        for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Source)){
            if(!Part->IsVisible() || Part->bHiddenInGame || Part->bOnlyOwnerSee!=Camera ||
               Part->bOwnerNoSee==Camera || !Part->GetStaticMesh()) continue;
            if(Part->ComponentHasTag(TEXT("ArenaMechanism"))) Result.Plate=Part;
            if(!Part->ComponentHasTag(TEXT("ArenaCollector")) ||
                Part->GetStaticMesh()->GetFName()!=FName(Expected) ||
                !ArenaMechanismProof::Complete(Part->GetAttachParent())) continue;
            const int32 Slot=Part->GetMaterialIndex(TEXT("Ion"));
            if(Slot!=INDEX_NONE) Result.Lamp=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Slot));
        }
        return Result;
    };
    Tick(.02f);
    const auto Eye=Read(Viewer,TEXT("SM_Surge158"),true);
    const auto Hand=Read(Other,TEXT("SM_Surge158"));
    const auto Replica=Read(Bot,TEXT("SM_Surge158"));
    if(!TestTrue(TEXT("Owner inside, both independent public displays outside"),
        Eye.Reads(3) && Hand.Reads(1) && Replica.Reads(1) && Hand.Lamp!=Replica.Lamp)) return false;
    Viewer->SetActorLocation(FVector(300,300,300));
    Other->SetActorLocation(FVector(405,0,500));
    Bot->Body->SetWorldLocation(FVector(0,-405,700));
    Tick(.02f);
    TestTrue(TEXT("Airborne edge is inclusive, independent of viewer and height"),
        Eye.Reads(1) && Hand.Reads(3) && Replica.Reads(3));
    auto Fire=[&](){
        Pool->PresentAction(Other->GetActorLocation(),2,0,false);
        Pool->PresentAction(Bot->Body->GetComponentLocation(),AArenaState::BotId(0),0,false);
    };
    // Two shots, the second at Haste cadence. Neither changes the scoring LEDs.
    const FVector Axis(0,0,-1.18);
    for(int32 I=0;I<2;++I){
        Other->HasteTime=I?1.f:0.f;
        Fire();
        Tick(I?.111f:.15f);
        const FQuat Turn(FVector::ForwardVector,FMath::DegreesToRadians(45.*(I+1)));
        TestTrue(TEXT("Each accepted Surge turn completes around the bore by the next trigger"),
            Hand.Plate->GetRelativeTransform().GetRotation().Equals(Turn,.001) &&
            Hand.Plate->GetRelativeTransform().TransformPosition(Axis).Equals(Axis,.001) && Hand.Reads(3));
        if(I) Tick(.04f);
        TestTrue(TEXT("Snapshot action completes a full index at stock cadence"),
            Replica.Plate->GetRelativeTransform().GetRotation().Equals(Turn,.001) && Replica.Reads(3));
    }
    Other->HasteTime=0.f;
    Viewer->bReduced=true;
    Other->SetActorLocation(FVector(406,0,500));
    Bot->Body->SetWorldLocation(FVector(0,-406,700));
    const auto Rest=Replica.Plate->GetRelativeTransform();
    Fire();
    Tick(.05f);
    TestTrue(TEXT("Reduced motion retains the outside reading and holds the drum"),
        Hand.Reads(1) && Replica.Reads(1) && Replica.Plate->GetRelativeTransform().Equals(Rest,.001));

    // Retire the old snapshot before changing playlists.
    State->Snapshot[0].Down=true;
    Tick(.01f);
    State->Snapshot[0].Down=false;
    State->Playlist=TEXT("FREEZE");
    State->Rules.Title=TEXT("STANDARD");
    Viewer->bReduced=false;
    Tick(.01f);
    const auto Cold=Read(Other,TEXT("SM_Rime158"));
    const auto Ice=Read(Bot,TEXT("SM_Rime158"));
    auto Ready=[](const FMeter& M,float Level){
        return M.Reads(.16827f*Level) && FMath::IsNearlyEqual(
            M.Lamp->K2_GetVectorParameterValue(TEXT("Signal")).B,Level,.001f);
    };
    if(!TestTrue(TEXT("Freshly attached Rime starts at full charge"),
        Ready(Cold,2.9f) && Ready(Ice,2.9f))) return false;
    for(bool Still:{false,true}){
        Viewer->bStableView=Still;
        Fire();
        Tick(.075f);
        TestTrue(TEXT("Half recharge is visible on both public Rime emitters even without movement"),
            Ready(Cold,.86f) && Ready(Ice,.86f) &&
            (Cold.Plate->GetRelativeLocation().X<-.1)==!Still &&
            (Ice.Plate->GetRelativeLocation().X<-.1)==!Still);
        Tick(.075f);
        TestTrue(TEXT("150 ms refill precedes the end of the vent stroke"),
            Ready(Cold,2.9f) && Ready(Ice,2.9f) && (Ice.Plate->GetRelativeLocation().X< -3.)==!Still);
        Tick(.41f);
        TestTrue(TEXT("Ready signal holds after the fins seat"),
            Ready(Cold,2.9f) && Ready(Ice,2.9f) && Ice.Plate->GetRelativeLocation().IsNearlyZero());
    }
    return !HasAnyErrors();
}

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
    // Predict one trigger but reject it without committing on the server.
    Gear->PredictDuetShot();
    Gear->ReconcileDuet(Gear->DuetAttemptOdd());
    Gear->ReceiveInventory();
    Gear->PredictDuetShot();
    TestTrue(TEXT("Rejected opener leaves next prediction on the right"),
        Gear->Local.bDuetFlip && !Gear->PredictedDuetSide().Get(true));
    // Simulate a server with no mounted offhand or observers. The bank advances
    // on casts alone. Lose the first action and deliver the next left first.
    Gear->CommitDuetShot();
    Gear->ReconcileDuet(Gear->DuetAttemptOdd());
    Gear->ReceiveInventory();
    Gear->PredictDuetShot();
    TestTrue(TEXT("Correction survives a later accepted request"),Gear->PredictedDuetSide().Get(false));
    TestTrue(TEXT("First paired cast commits right without art"),
        Gear->HasCommittedDuetShot() && !Gear->CommittedDuetLeft() && !Gear->HeldDuetLeft());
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
        Gear->CommitDuetShot();
        TestTrue(TEXT("Committed hand independent of cue delivery"),Gear->CommittedDuetLeft()==Offhand);
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,Offhand,false,Gear->CommittedDuetLeft());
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
    CheckShot(true,false,false);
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
    // Two cues in one render interval must leave only the final flash lit.
    const uint32 Sequence=Gear->ShotSequence();
    for(int32 I=0;I<2;++I){
        Gear->CommitDuetShot();
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,false,false,Gear->CommittedDuetLeft());
    }
    TestTrue(TEXT("Back-to-back primary actions preserve both shots and final left flash"),
        Gear->ShotSequence()==Sequence+2 && Gear->LastDuetLeft() && Gear->CommittedDuetLeft() &&
        Gear->HeldFlash.Remaining==0.f && Gear->DuetFlash.Remaining>0.f);
    TWeakObjectPtr<UProceduralMeshComponent> PriorLeft=Left;
    const auto PriorSlide=Gear->DuetAction.Part;
    Gear->Inventory.Selected=CircuitPlay::Chorus;
    Gear->SyncEquipped();
    TestFalse(TEXT("Switch clears committed side"),Gear->HasCommittedDuetShot() || Gear->CommittedDuetLeft());
    Gear->UpdatePresentation(Shooter,State,.01f);
    const uint32 Before=Gear->ShotSequence();
    Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,false);
    TestTrue(TEXT("Swap removes left descendants and ignores stale paired event"),!PriorLeft.IsValid() &&
        !PriorSlide.IsValid() && !Gear->HeldDuetLeft() && Gear->ShotSequence()==Before && !Gear->LastDuetLeft());
    Gear->Inventory.Selected=Slot;
    Gear->SyncEquipped();
    Pose();
    CheckShot(false,true,false);
    Shooter->Health=0;
    Gear->UpdatePresentation(Shooter,State,.01f);
    TestTrue(TEXT("Death clears both hands"),!Gear->Attachment.IsValid() && !Gear->HeldDuetLeft() &&
        !Gear->DuetAction.Part.IsValid() && Gear->DuetFlash.Section==INDEX_NONE);
    UArenaGear::ResetFor(Shooter);
    Shooter->Health=100;
    Pose();
    TestTrue(TEXT("Fresh life restores solo guard"),!Gear->IsDualWielding() && !Gear->HasCommittedDuetShot() && Gear->Attachment.IsValid() &&
        !Gear->HeldDuetLeft() && !Anim->GetLocomotionProxy().bPairedDuet);
    return !HasAnyErrors();
}
#endif
