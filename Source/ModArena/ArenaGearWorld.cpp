#include "ArenaGear.h"
#include "Conversion/CircuitPlay.h"
#include "ArenaViewModel.h"
#include "Conversion/SaltRun.h"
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

void UArenaGear::UpdatePresentation(AArenaRunner* Hero,AArenaState* State,float Dt)
{
    if(!State || (!State->bFromLobby && !Attachment.IsValid() && !Watching)) return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Viewed=PC && PC->IsLocalController() && PC->GetPawn()!=Hero && PC->GetViewTarget()==Hero;
    if(Viewed || Watching) Hero->UpdateViewModel(State,Dt);
    Watching=Viewed;
    auto* Rig=Hero->GetMesh();
    auto* Field=Cast<ARelayRunner>(Hero);
    if((Field && Field->bFeigning) || !ArenaWear::Visible(State) || !Hero->Scorecard() || (!Hero->Frozen && Hero->Health<=0) ||
       !Rig || !Rig->GetSkeletalMeshAsset() || Rig->IsSimulatingPhysics()){
        ArenaWear::Remove(Attachment);
        HeldFlash={};
        return;
    }
    const bool Mask=Field && Field->RelayRole==Relay::Spy && Field->DisguiseTeam>=0 && Field->DisguiseRole<Relay::Count;
    const int32 Kit=Mask?Field->DisguiseRole:ArenaCatalog::Kit(Hero);
    const uint8 Visual=uint8(ArenaCatalog::View(State,Equipped,Kit).Form);
    const bool SwapTool=Attachment.IsValid() && Visual==uint8(ArenaCatalog::EForm::Mender) &&
        (Attachment->ComponentHasTag(TEXT("ArenaForm.injector"))!=(Kit==Relay::Count+4));
    if(Attachment.IsValid() && (Attachment->GetAttachParent()!=Rig || Worn!=Visual || SwapTool))
        ArenaWear::Remove(Attachment);
    if(!Attachment.IsValid()){
        Attachment=AttachArenaCore(State,Rig,Equipped,Kit);
        Worn=Visual;
        HeldAction.Bind(Attachment.Get(),ArenaCatalog::EForm(Visual));
        HeldFlash.Bind(Attachment.Get(),ArenaCatalog::EForm(Visual));
    }
    float Progress=0;
    if(auto* Salt=Cast<ASaltRunner>(Hero); Salt && Attachment.IsValid()){
        Progress=!Viewed && Salt->Ammo.Kit==Kit ?
            Salt->Ammo.Progress(State->GetServerWorldTimeSeconds()):0.f;
        ArenaView::DrawHeldReload(Attachment.Get(),State,ArenaCatalog::EForm(Visual),Progress);
    }
    if(Field && !Mask) Progress=Field->LoadProgress();
    if(HeldAction.MeterSize){
        const auto Load=LoadCue();
        HeldAction.SyncMeter(Load.Count);
        if(HeldAction.MeterSize==6){
            const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
            const bool Animate=Viewer && !Viewer->bStableView && !Viewer->bReduced && Viewer->EffectsPreset!=0;
            HeldAction.IndexWisp(Load,Animate,CircuitPlay::FTriggerState::RocketLoadIntervalSec*(Hero->HasteTime>0.f?.74f:1.f));
        }
    }
    HeldAction.Advance(Dt,Progress);
    if(Visual==uint8(ArenaCatalog::EForm::Translocator))
        HeldAction.SyncCradle(State->HasDeployedBeacon(Hero->Scorecard()->GetPlayerId()));
    if(Field && !Mask && Visual==uint8(ArenaCatalog::EForm::Weaver))
        HeldAction.Spin(Dt,Field->SpinFraction());
    HeldFlash.Advance(Attachment.Get(),Dt,!Viewed);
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
        BotActions[I].Advance(Dt);
        if(Style==CircuitPlay::Translocator && ArenaCatalog::IsCircuit(State))
            BotActions[I].SyncCradle(State->HasDeployedBeacon(AArenaState::BotId(I)));
        BotFlashes[I].Advance(Part.Get(),Dt,true);
    }
}
