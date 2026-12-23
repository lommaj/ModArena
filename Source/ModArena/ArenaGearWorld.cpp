#include "ArenaGear.h"
#include "ArenaViewModel.h"
#include "Conversion/SaltRun.h"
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

void UArenaGear::UpdatePresentation(AArenaRunner* Hero,AArenaState* State,float Dt)
{
    if(!State || (!State->bFromLobby && !Attachment.IsValid() && !Watching)) return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Viewed=PC && PC->IsLocalController() && PC->GetPawn()!=Hero && PC->GetViewTarget()==Hero;
    if(Viewed || Watching) Hero->UpdateViewModel(State,Dt);
    Watching=Viewed;
    auto* Rig=Hero->GetMesh();
    if(!ArenaWear::Visible(State) || !Hero->Scorecard() || (!Hero->Frozen && Hero->Health<=0) ||
       !Rig || !Rig->GetSkeletalMeshAsset() || Rig->IsSimulatingPhysics()){
        ArenaWear::Remove(Attachment);
        FlashLeft=0.f;
        return;
    }
    const int32 Kit=ArenaCatalog::Kit(Hero);
    const uint8 Visual=uint8(ArenaCatalog::View(State,Equipped,Kit).Form);
    if(Attachment.IsValid() && (Attachment->GetAttachParent()!=Rig || Worn!=Visual))
        ArenaWear::Remove(Attachment);
    if(!Attachment.IsValid()){
        Attachment=AttachArenaCore(State,Rig,Equipped,Kit);
        Worn=Visual;
        HeldAction.Bind(Attachment.Get(),ArenaCatalog::EForm(Visual));
        BuildHeldFlash();
    }
    float Progress=0;
    if(auto* Salt=Cast<ASaltRunner>(Hero); Salt && Attachment.IsValid()){
        Progress=!Viewed && Salt->Ammo.Kit==Kit ?
            Salt->Ammo.Progress(State->GetServerWorldTimeSeconds()):0.f;
        ArenaView::DrawHeldReload(Attachment.Get(),State,ArenaCatalog::EForm(Visual),Progress);
    }
    HeldAction.Advance(Dt,Progress);
    if(Attachment.IsValid() && FlashSection!=INDEX_NONE){
        const bool Show=FlashLeft>0.f && !Viewed;
        if(Attachment->IsMeshSectionVisible(FlashSection)!=Show)
            Attachment->SetMeshSectionVisible(FlashSection,Show);
        FlashLeft=FMath::Max(0.f,FlashLeft-Dt);
    }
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
            BotActions[I].Bind(Part.Get(),ArenaCatalog::View(State,Style,0).Form);
        }
        BotActions[I].Advance(Dt);
    }
}
