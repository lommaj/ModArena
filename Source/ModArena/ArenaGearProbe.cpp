#include "ArenaGear.h"

#if WITH_EDITOR
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "ProceduralMeshComponent.h"

struct FArenaGearProbe
{
    int32 Step=0;
    float Age=0;
    uint32 Life=0;
    FKey Held;
};

void UArenaGearPool::CheckGear(AArenaState* State,float Dt)
{
    if(!Probe){
        Probe=MakeShared<FArenaGearProbe>();
        UE_LOG(LogTemp,Display,TEXT("GEAR ready"));
    }
    auto& Step=Probe->Step;
    if(Step<0) return;
    Probe->Age+=Dt;
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("GEAR failed step=%d available=%d reason=%s"),Step,Available,Reason);
        Step=-1;
    };
    if(State->HasAuthority()){
        auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        if(!Mode || Mode->Players.IsEmpty()) return;
        if(!Step && Mode->Players.Num()==1){
            UE_LOG(LogTemp,Display,TEXT("GEAR first connected"));
            Step=1;
        }
        if(Mode->Players.Num()!=2) return;
        auto* A=Mode->Players[0].Get();
        auto* B=Mode->Players[1].Get();
        auto* GA=A->FindComponentByClass<UArenaGear>();
        auto* GB=B->FindComponentByClass<UArenaGear>();
        if(!GA || !GB || GA->Attachment.IsValid() || GB->Attachment.IsValid() || Items.Num()){
            Fail(TEXT("dedicated presentation or missing gear"));return;
        }
        const auto& First=GA->Inventory;
        const auto& Second=GB->Inventory;
        auto Move=[](AArenaRunner* P,FVector At){P->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);};
        switch(Step){
        case 1:
            if(!A->Scorecard() || !B->Scorecard()) return;
            Probe->Life=First.Life;
            Move(A,{-52,-525,92}); Move(B,{52,-525,92});
            Step=2;
            break;
        case 2:
            if(First.Owned!=3 || Second.Owned!=1 || (Available&6)!=4 || First.Selected!=0){
                Fail(TEXT("contention or auto equip")); return;
            }
            // Leave the observer outside Prism's new 106 cm collection radius.
            Move(B,{510,0,92});
            UE_LOG(LogTemp,Display,TEXT("GEAR contention resolved"));
            Step=3;
            break;
        case 3:
            if(First.Selected!=1 || First.Ack<1) return;
            Move(A,{0,525,92});
            Step=4;
            break;
        case 4:
            // The observer sends the denied request only after seeing Nova on
            // the other rig. Hold the owner's selection until that round trip
            // completes, even if the observer is still streaming its meshes.
            if(First.Owned!=7 || !Second.Ack) return;
            if(First.Selected==2 && State->Notice!=TEXT("gear-observed")){
                State->Notice=TEXT("gear-observed");
                State->ForceNetUpdate();
                UE_LOG(LogTemp,Display,TEXT("GEAR observer confirmed Nova"));
            }
            if(First.Ack<3) return;
            if(First.Selected!=1 || First.Previous!=2 || Second.Selected!=0 || Second.Owned!=1){
                Fail(TEXT("selection or denial")); return;
            }
            Move(A,{-52,-525,92});
            State->Notice.Reset();
            UE_LOG(LogTemp,Display,TEXT("GEAR switch accepted invalid rejected"));
            Step=5;
            break;
        case 5:
            if(!(Available&2)) return;
            Probe->Age=0;Step=6;
            break;
        case 6:
            if(!(Available&2)){Fail(TEXT("duplicate consumed"));return;}
            if(Probe->Age<.5f) return;
            Move(B,{52,-525,92});
            Step=7;
            break;
        case 7:
            if(Second.Owned!=3 || (Available&2)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR refill verified"));
            Mode->HurtPlayer(A,100);
            if(A->Health || First.Owned!=1 || First.Selected || First.Life==Probe->Life){
                Fail(TEXT("death reset"));return;
            }
            Step=8;
            break;
        case 8:
            if(A->Health<=0) return;
            if(First.Owned!=1 || First.Selected || First.Previous || First.Ack || Second.Owned!=3){
                Fail(TEXT("respawn inventory"));return;
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR server passed"));
            Step=-1;
            break;
        }
        return;
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Hero || !Hero->Scorecard()) return;
    auto* Mine=Hero->FindComponentByClass<UArenaGear>();
    if(!Mine || !Mine->Inventory.Life) return;
    UArenaGear* Peer=nullptr;
    for(const auto& PS:State->PlayerArray){
        auto* Pawn=PS?Cast<AArenaRunner>(PS->GetPawn()):nullptr;
        if(Pawn && Pawn!=Hero) Peer=Pawn->FindComponentByClass<UArenaGear>();
    }
    if(!Peer) return;
    auto Wears=[Peer](ArenaCatalog::EForm Form,FName Tag){
        const auto* Part=Peer->Attachment.Get();
        return Peer->Worn==uint8(Form) && Part && Part->IsRegistered() && Part->IsVisible() &&
            Part->GetNumSections()>0 && Part->ComponentHasTag(Tag) && Part->bOwnerNoSee &&
            Part->GetAttachSocketName()==TEXT("hand_r") && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
    };
    if(Peer->Inventory.Owned!=1 || Peer->Inventory.Life!=0){Fail(TEXT("private inventory leaked"));return;}
    auto Key=[PC](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Probe->Held.IsValid()){Key(Probe->Held,false);Probe->Held=FKey();}
    auto Tap=[&](FKey K){Key(K,true);Probe->Held=K;Probe->Age=0;++Step;};
    const auto& Bag=Mine->Inventory;
    if(FParse::Param(FCommandLine::Get(),TEXT("GearFirst"))){
        switch(Step){
        case 0:
            if(Bag.Owned!=3 || (Available&2) || !Mine->Attachment.IsValid() || !Peer->Attachment.IsValid()) return;
            if(Mine->CueLeft<=0 || Mine->Recent!=1){Fail(TEXT("pickup cue"));return;}
            Probe->Life=Bag.Life;
            Tap(EKeys::Two);
            break;
        case 1:
            if(Bag.Selected!=1 || Bag.Owned!=7 || Mine->DisplaySlot()!=1 || (Available&6)!=0) return;
            Tap(EKeys::MouseScrollUp);
            break;
        case 2:
            if(Bag.Selected!=2 || Mine->DisplaySlot()!=2 || State->Notice!=TEXT("gear-observed")) return;
            Tap(EKeys::Q);
            break;
        case 3:
            if(Bag.Selected!=1 || Bag.Previous!=2 || Mine->DisplaySlot()!=1 || Bag.Ack<3) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR input direct wheel previous verified"));
            Step=4;
            break;
        case 4:
            if(Hero->Health>0 || Bag.Life==Probe->Life || Mine->Attachment.IsValid()) return;
            if(Bag.Owned!=1 || Mine->DisplaySlot()!=0){Fail(TEXT("death display"));return;}
            Mine->ServerSelect(1,Probe->Life,99);
            Step=5;
            break;
        case 5:
            if(Hero->Health<=0 || !Mine->Attachment.IsValid()) return;
            if(Bag.Owned!=1 || Bag.Ack || Mine->DisplaySlot()!=0){Fail(TEXT("respawn display"));return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR owner passed"));
            Step=-1;
            break;
        }
    }else{
        switch(Step){
        case 0:
            if(Peer->Equipped!=2 || !Wears(ArenaCatalog::EForm::Nova,TEXT("ArenaForm.burst"))) return;
            if(Bag.Owned!=1 || (Available&6)){Fail(TEXT("rejected client inventory"));return;}
            Mine->ServerSelect(2,Bag.Life,++Mine->RequestId);
            Step=1;
            break;
        case 1:
            if(!Bag.Ack || Peer->Equipped!=1 || !Wears(ArenaCatalog::EForm::Tide,TEXT("ArenaForm.fan"))) return;
            if(Bag.Selected || Mine->DisplaySlot() || Mine->Equipped){Fail(TEXT("unauthorized equip"));return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR public selection verified"));
            Step=2;
            break;
        case 2:
            if(Bag.Owned!=3 || Peer->Attachment.IsValid() || Peer->Equipped) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR observer passed"));
            Step=-1;
            break;
        }
    }
}
#endif
