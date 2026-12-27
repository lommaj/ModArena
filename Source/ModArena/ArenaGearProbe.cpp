#include "ArenaGear.h"
#include "ArenaMechanismProof.h"
#include "Misc/PackageName.h"

#if WITH_EDITOR
#include "ArenaMode.h"
#include "ArenaOpponent.h"
#include "ArenaViewModel.h"
#include "ArenaCatalog.h"
#include "Conversion/CircuitPlay.h"
#include "GoreLab.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"

namespace ArenaGearProbe
{
constexpr int32 Count=ArenaCatalog::Size;
constexpr int32 LateSlot=Count-2;
static_assert(Count==9);
static FString Prompt(int32 Slot){return FString::Printf(TEXT("gear-key-%d"),Slot+1);}

// Search the pawn, not just the active subtree. Destroying a procedural
// component can leave a registered child attached elsewhere on the pawn.
static bool CheckHand(AArenaRunner* Pawn,UProceduralMeshComponent* Root,int32 Slot,const ArenaCatalog::FRow* Catalog,bool Watching=false)
{
    const bool Alive=Slot!=INDEX_NONE;
    if(!Pawn || Alive!=(Root!=nullptr)) return false;
    int32 Hands=0,Collectors=0,Cameras=0,Actions=0,ViewActions=0;
    TInlineComponentArray<UProceduralMeshComponent*> Parts(Pawn);
    for(const auto* Part:Parts){
        if(!Part->IsRegistered()) continue;
        if(Part->GetAttachSocketName()!=TEXT("hand_r") &&
           !Part->ComponentTags.ContainsByPredicate([](const FName& Tag){return Tag.ToString().StartsWith(TEXT("ArenaForm."));})) continue;
        if(Part!=Root) return false;
        ++Hands;
    }
    TInlineComponentArray<UStaticMeshComponent*> Models(Pawn);
    for(const auto* Model:Models){
        if(!Model->IsRegistered()) continue;
        const UStaticMesh* Mesh=Model->GetStaticMesh();
        const bool Tagged=Model->ComponentHasTag(TEXT("ArenaCollector"));
        const FString Path=Mesh?Mesh->GetOutermost()->GetName():FString();
        if(!Tagged && !Path.StartsWith(TEXT("/Game/Pickups/"))) continue;
        if(Model->ComponentHasTag(TEXT("ArenaMechanism"))){
            const bool Camera=Model->IsAttachedTo(Pawn->Eyes);
            if(Camera && !Model->IsVisible()) continue;
            if(!Alive || !Model->IsVisible() || bool(Model->bOnlyOwnerSee)!=Camera || bool(Model->bOwnerNoSee)==Camera ||
               (!Camera && Model->GetAttachParent()!=Root) || Model->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               !ArenaMechanismProof::Complete(Model->GetAttachParent())) return false;
            if(Camera) ++ViewActions; else ++Actions;
            continue;
        }
        // Camera and hand collectors now share the tag for detachable
        // magazines. Their attachment tree identifies the intended view.
        if(Model->IsAttachedTo(Pawn->Eyes)){
            // The first-person body is cached while dead and must be hidden.
            if(!Model->IsVisible()) continue;
            if(!Alive || !Tagged || !Model->bOnlyOwnerSee || Model->bOwnerNoSee ||
               Model->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Path!=Catalog[Slot].Collector) return false;
            ++Cameras;
            continue;
        }
        if(!Alive || !Tagged || Model->GetAttachParent()!=Root || !Model->IsVisible() ||
           !Model->bOwnerNoSee || Model->bOnlyOwnerSee || Model->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
           Path!=Catalog[Slot].Collector) return false;
        ++Collectors;
    }
    const int32 MovingParts=Alive?ArenaActionCount(Catalog[Slot].Collector):0;
    if(Actions!=Collectors*MovingParts || ViewActions!=Cameras*MovingParts) return false;
    if(Hands!=int32(Alive) || Collectors!=int32(Alive) || Cameras!=int32(Alive && (Watching || Pawn->IsLocallyControlled()))) return false;
    if(!Alive) return true;
    const FName Tag(*(FString(TEXT("ArenaForm."))+Catalog[Slot].Action));
    return Root->GetAttachParent()==Pawn->GetMesh() && Root->GetAttachSocketName()==TEXT("hand_r") &&
        Root->ComponentHasTag(Tag) && Root->IsVisible() && Root->bOwnerNoSee &&
        Root->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
}
}

#include "ArenaGearFollowProof.inl"
#include "ArenaGearBeacon.inl"
#include "ArenaGearExhaustion.inl"

struct FArenaGearProbe
{
    int32 Step=0;
    int32 Slot=0;
    bool AwaitLate=false;
    int32 LateOwner=INDEX_NONE;
    TWeakObjectPtr<UArenaGear> Peer;
    float Age=0;
    uint32 Life=0;
    FKey Held;
    TWeakObjectPtr<AImpactRig> SeenFall;
    TWeakObjectPtr<USkeletalMesh> LiveMesh;
    FString LiveRoster;
    bool Staged=false;
    int32 FilmFrames[3]={};
    FString PendingFrame;
    FDelegateHandle Capture;
    ~FArenaGearProbe(){
        if(Capture.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
    }
    void FilmFrame(const FString& Path){
        if(!Capture.IsValid()){
            // Skip PNG compression on the game thread. The real server clock
            // keeps advancing throughout the 1.2 second camera handoff.
            Capture=UGameViewportClient::OnScreenshotCaptured().AddLambda(
                [this](int32 Width,int32 Height,const TArray<FColor>& Pixels){
                    if(PendingFrame.IsEmpty()) return;
                    if(Width!=1280 || Height!=720 || Pixels.Num()!=1280*720 ||
                       !FFileHelper::SaveArrayToFile(MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()),
                            Pixels.Num()*int32(sizeof(FColor))),*PendingFrame)){
                        UE_LOG(LogTemp,Error,TEXT("GEAR failed recording viewport"));
                    }
                    PendingFrame.Reset();
                });
        }
        PendingFrame=Path;
        FScreenshotRequest::RequestScreenshot(false);
    }
};

void UArenaGearPool::CheckGear(AArenaState* State,float Dt)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("GearBeacon"))){
        static ArenaBeaconProof::FTrial Trial;
        Trial.Tick(*State,Dt,[](UArenaGear* Gear){return Gear->Inventory.Ack;},
            [](UArenaGear* Gear){Gear->ServerSelect(255,Gear->Inventory.Life,++Gear->RequestId);});
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("GearExhaustion")) || FParse::Param(FCommandLine::Get(),TEXT("GearDuet"))){
        static ArenaGearExhaustion::FTrial Trial;
        Trial.Tick(*State,Dt,Available,Items.IsEmpty() && !ArmorItem,
            [](UArenaGear* Gear)->ArenaGearExhaustion::FView{
                return {Gear->Inventory,Gear->Local,Gear->Attachment.Get()};
            },
            [](UArenaGear* Gear){Gear->ServerSelect(255,Gear->Inventory.Life,++Gear->RequestId);});
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("GearFollow"))){
        // The proof needs read-only access to the private owner bag and the
        // cached attachment. Keep it here, inside the editor-only friend.
        static ArenaGearFollow::FJourney Journey;
        Journey.Tick(*State,Dt,[this](AArenaRunner* Pawn,int32 Slot,bool Watch){
            const auto* Gear=Pawn->FindComponentByClass<UArenaGear>();
            if(!Gear || Gear->Equipped!=FMath::Max(Slot,0)) return false;
            if(Pawn->HasAuthority()) return !Gear->Attachment.IsValid() && Items.IsEmpty() && !ArmorItem;
            if(Pawn->IsLocallyControlled()){
                if(!Gear->Inventory.Life || Gear->Local.Selected!=Gear->Equipped || Gear->Inventory.Selected!=Gear->Equipped) return false;
            }else{
                const auto& Bag=Gear->Inventory;
                if(Bag.Owned!=1 || Bag.Life || Bag.Ack || Bag.Selected || Bag.Previous || Bag.Armor) return false;
                for(uint8 N:Bag.Charge) if(N) return false;
            }
            return ArenaGearProbe::CheckHand(Pawn,Gear->Attachment.Get(),Slot,ArenaCatalog::Base,Watch);
        });
        return;
    }
    const bool Circuit=ArenaCatalog::IsCircuit(State);
    const uint16 ExtraStarters=Circuit?uint16((1u<<CircuitPlay::ImpactHammer)|(1u<<CircuitPlay::Translocator)):0u;
    auto BaseOwned=[ExtraStarters](uint16 Mask)->uint16{return Mask&~ExtraStarters;};
    const bool Film=Circuit && FParse::Param(FCommandLine::Get(),TEXT("FallFilm"));
    const auto* Catalog=Circuit?ArenaCatalog::Circuit:ArenaCatalog::Base;
    if(!Probe){
        Probe=MakeShared<FArenaGearProbe>();
        FParse::Value(FCommandLine::Get(),TEXT("GearLateOwner="),Probe->LateOwner);
        if(Probe->LateOwner!=INDEX_NONE) Probe->Slot=ArenaGearProbe::LateSlot;
        if(Circuit!=FParse::Param(FCommandLine::Get(),TEXT("GearCircuit")) ||
           State->Playlist!=(Circuit?TEXT("DM"):TEXT("TDM"))){
            UE_LOG(LogTemp,Error,TEXT("GEAR failed unexpected catalog or playlist"));
            Probe->Step=-1;
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("GEAR ready catalog=%s"),*ArenaCatalog::Profile(State));
    }
    auto& Step=Probe->Step;
    auto& Slot=Probe->Slot;
    if(Step<0) return;
    Probe->Age+=Dt;
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("GEAR failed step=%d key=%d available=%d notice=%s reason=%s"),Step,Slot+1,Available,*State->Notice,Reason);
        Step=-1;
    };
    auto Pickup=[State](int32 Index){return ArenaGear::Point(State->Layout,Index-1)+FVector(0,0,16);};
    if(State->HasAuthority()){
        auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        if(!Mode || Mode->Players.IsEmpty()) return;
        if(!Step && Mode->Players.Num()==1){
            UE_LOG(LogTemp,Display,TEXT("GEAR first connected"));
            Step=1;
        }
        if(Mode->Players.Num()<2) return;
        const bool LateJoin=FParse::Param(FCommandLine::Get(),TEXT("GearLateJoin"));
        if(Mode->Players.Num()>(Probe->AwaitLate?3:2)) return Fail(TEXT("unexpected early join"));
        auto* A=Mode->Players[0].Get();
        auto* B=Mode->Players[1].Get();
        auto* C=Mode->Players.Num()==3?Mode->Players[2].Get():nullptr;
        auto* GA=A->FindComponentByClass<UArenaGear>();
        auto* GB=B->FindComponentByClass<UArenaGear>();
        auto* GC=C?C->FindComponentByClass<UArenaGear>():nullptr;
        if(C && (!GC || GC->Attachment.IsValid() || BaseOwned(GC->Inventory.Owned)!=1 || (GC->Inventory.Owned&ExtraStarters)!=ExtraStarters || GC->Inventory.Selected || GC->Equipped))
            return Fail(TEXT("late observer gear"));
        if(Probe->AwaitLate && Slot>ArenaGearProbe::LateSlot && !GC) return Fail(TEXT("late observer left"));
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
            Move(A,Pickup(1)-FVector(52,0,0)); Move(B,Pickup(1)+FVector(52,0,0));
            Step=2;
            break;
        case 2:
            if(BaseOwned(First.Owned)!=3 || BaseOwned(Second.Owned)!=1 || (First.Owned&ExtraStarters)!=ExtraStarters || (Second.Owned&ExtraStarters)!=ExtraStarters || (Available&6)!=4 || First.Selected!=0){
                Fail(TEXT("contention or auto equip")); return;
            }
            // Leave the observer outside the key 8 pickup radius.
            Move(B,{510,0,92});
            UE_LOG(LogTemp,Display,TEXT("GEAR contention resolved"));
            Step=3;
            break;
        case 3:
            if(First.Selected!=1 || First.Ack<1) return;
            Move(A,Pickup(2));
            Step=4;
            break;
        case 4:
            // The observer sends the denied request only after seeing key 3 on
            // the other rig. Hold the owner's selection until that round trip
            // completes, even if the observer is still streaming its meshes.
            if(BaseOwned(First.Owned)!=7 || !Second.Ack) return;
            if(First.Selected==2 && State->Notice!=TEXT("gear-observed")){
                State->Notice=TEXT("gear-observed");
                State->ForceNetUpdate();
                UE_LOG(LogTemp,Display,TEXT("GEAR observer confirmed %s"),Circuit?TEXT("Vault"):TEXT("Nova"));
            }
            if(First.Ack<3 || Second.Ack<2) return;
            if(First.Selected!=1 || First.Previous!=2 || Second.Selected!=0 || BaseOwned(Second.Owned)!=1){
                Fail(TEXT("selection or denial")); return;
            }
            Move(A,Pickup(1)-FVector(52,0,0));
            State->Notice.Reset();
            UE_LOG(LogTemp,Display,TEXT("GEAR switch accepted invalid rejected"));
            if(FParse::Param(FCommandLine::Get(),TEXT("PulseBurst"))){
                // Synthetic presentation only. Do not touch cooldowns, scores,
                // loadouts or the actual actions exercised after this step.
                const FVector Here=A->GetActorLocation();
                for(int32 I=0;I<52;++I){
                    const FVector P=Here+FVector(0,I*2,0);
                    PresentPulse(A,P,P+FVector(100+I,0,0),FVector::ZeroVector,false,0);
                }
                for(int32 I=0;I<8;++I) PresentAction(Here,90001+I,I,false);
                UE_LOG(LogTemp,Display,TEXT("GEAR simultaneous paths=52 sounds=8"));
            }
            Step=5;
            break;
        case 5:
            if(!(Available&2)) return;
            Probe->Age=0;Step=6;
            break;
        case 6:
            if(!(Available&2)){Fail(TEXT("duplicate consumed"));return;}
            if(Probe->Age<.5f) return;
            Move(B,Pickup(1)+FVector(52,0,0));
            Step=7;
            break;
        case 7:
            if(BaseOwned(Second.Owned)!=3 || (Available&2)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR refill verified"));
            State->Notice=ArenaGearProbe::Prompt(Slot);
            State->ForceNetUpdate();
            Probe->Age=0;
            Step=8;
            break;
        case 8:{
            // The first three keys select already owned items. Every subsequent
            // key needs a real grant from this map's normal pickup loop.
            const uint16 Expected=(1u<<FMath::Max(3,Slot+1))-1;
            const bool Holding=Probe->AwaitLate && Slot==ArenaGearProbe::LateSlot;
            if(Probe->Age>(Holding?65.f:10.f)){
                UE_LOG(LogTemp,Error,TEXT("GEAR sync owned=%d expected=%d selected=%d ownerAck=%u observerAck=%u"),
                    First.Owned,Expected,First.Selected,First.Ack,Second.Ack);
                return Fail(TEXT("grant, input or observer timeout"));
            }
            if(BaseOwned(First.Owned)!=Expected) return;
            // The pickup may have legitimately replenished while a cold editor
            // client loads. Its consumption was verified before opening the gate.
            if(Slot>=3 && !Holding && (Available&(1<<Slot))) return Fail(TEXT("grant without consumption"));
            if(First.Charge[Slot]!=Catalog[Slot].MaxCharge || GA->Charges(Slot)!=(Catalog[Slot].MaxCharge?int32(Catalog[Slot].MaxCharge):-1))
                return Fail(TEXT("incorrect initial charge"));
            // B requests an unowned slot only after seeing the selected hand.
            // Its owner-only Ack serves as a network barrier for each change.
            if(First.Ack<uint32(4+Slot) || Second.Ack<uint32(3+Slot)) return;
            if(First.Ack!=uint32(4+Slot) || Second.Ack!=uint32(3+Slot) || First.Selected!=Slot ||
               First.Previous!=(Slot?Slot-1:1) || GA->Equipped!=Slot ||
               BaseOwned(Second.Owned)!=3 || Second.Selected || GB->Equipped) return Fail(TEXT("network selection"));
            const bool CheckAudio=FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof"));
            if(CheckAudio && GetWorld()->GetTimeSeconds()<A->LastAccepted+.05f) return;
            if(LateJoin && Slot>=ArenaGearProbe::LateSlot){
                // Do not re-equip or replay the switch. C must receive the
                // already-equipped item in the initial actor replication.
                if(!Probe->AwaitLate){
                    Probe->AwaitLate=true;
                    Probe->Age=0;
                    UE_LOG(LogTemp,Display,TEXT("GEAR late window owner=%d key=%d"),A->Scorecard()->GetPlayerId(),Slot+1);
                    return;
                }
                const uint32 ExpectedAck=Slot-ArenaGearProbe::LateSlot+1;
                if(!GC || !C->Scorecard() || GC->Inventory.Ack<ExpectedAck) return;
                if(GC->Inventory.Ack!=ExpectedAck) return Fail(TEXT("unexpected late acknowledgement"));
                UE_LOG(LogTemp,Display,TEXT("GEAR late ack client=%d owner=%d key=%d"),
                    C->Scorecard()->GetPlayerId(),A->Scorecard()->GetPlayerId(),Slot+1);
            }
            if(CheckAudio){
                const bool Alternate=Circuit && (Slot&1)!=0;
                A->GetController()->SetControlRotation(FRotator(85,0,0));
                const float Before=A->LastAccepted;
                A->ServerPulse(Alternate);
                const float Accepted=A->LastAccepted;
                A->ServerPulse(Alternate);
                if(Accepted<=Before || A->LastAccepted!=Accepted) return Fail(TEXT("action approval or cooldown"));
                if(Circuit){
                    // Chorus (slot 3) has a finite reserve, unlike base Flux.
                    const int Cost=CircuitPlay::Rule(Slot,Alternate).Cost;
                    if(First.Charge[Slot]!=Catalog[Slot].MaxCharge-Cost)
                        return Fail(TEXT("Circuit spent the wrong charge"));
                    UE_LOG(LogTemp,Display,TEXT("GEAR Circuit key=%d remaining=%d"),Slot+1,int32(First.Charge[Slot]));
                }
                UE_LOG(LogTemp,Display,TEXT("ACTION_APPROVED source=%d action=%s alt=%d"),
                    A->Scorecard()->GetPlayerId(),Catalog[Slot].Action,int32(Alternate));
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR server key=%d action=%s ownerAck=%u observerAck=%u"),
                Slot+1,Catalog[Slot].Action,First.Ack,Second.Ack);
            Probe->Age=0;
            if(Slot==ArenaGearProbe::Count-1){
                State->Notice=TEXT("gear-complete");
                Step=9;
            }else{
                ++Slot;
                if(Slot>=3) Move(A,Pickup(Slot));
                State->Notice=ArenaGearProbe::Prompt(Slot);
            }
            State->ForceNetUpdate();
            break;}
        case 9:{
            const uint32 FinalAck=Circuit?15u:13u;
            const uint8 FinalSlot=Circuit?uint8(CircuitPlay::Translocator):Slot;
            if(First.Ack<FinalAck) return;
            if(First.Ack!=FinalAck || First.Selected!=FinalSlot || GA->Equipped!=FinalSlot) return Fail(TEXT("invalid slot accepted"));
            if(Circuit){
                if(Second.Ack<12) return;
                if(Second.Selected!=1 || GB->Equipped!=1) return Fail(TEXT("observer missing Loop"));
                if(Film){
                    if(!Probe->Staged){
                        Probe->Staged=true;
                        State->Notice.Reset();
                        State->ForceNetUpdate();
                        A->Scorecard()->SetPlayerName(TEXT("Lyra"));
                        B->Scorecard()->SetPlayerName(TEXT("Orion"));
                        auto Face=[&](AArenaRunner* P,FVector At,double Yaw){
                            Move(P,At);
                            auto* PC=CastChecked<APlayerController>(P->GetController());
                            FRotator Angle(-16.,Yaw,0.);
                            PC->SetControlRotation(Angle);
                            PC->ClientSetRotation(Angle,true);
                            P->ForceNetUpdate();
                        };
                        Face(A,{-710,0,92},0);
                        Face(B,{-400,0,92},180);
                        Probe->Age=0;
                    }
                    if(Probe->Age<2.2f) return;
                }
                A->LastAccepted=State->GetWorld()->GetTimeSeconds()+5;
            }
            State->Notice.Reset();
            // The pickup route may grant armor or overheal. Exercise an
            // actual lethal hit without bypassing absorption or death handling.
            UE_LOG(LogTemp,Display,TEXT("GEAR lethal fixture health=%d armor=%d"),A->Health,int(First.Armor));
            Mode->HurtPlayer(A,A->Health+First.Armor,Circuit?B:nullptr);
            if(A->Health>0) return Fail(TEXT("lethal fixture survived"));
            if(A->GetCapsuleComponent()->IsCollisionEnabled()) return Fail(TEXT("dedicated body blocks after death"));
            if(A->FallRig || A->FallExpires<=0) return Fail(TEXT("dedicated fall marker"));
            if(A->Health || BaseOwned(First.Owned)!=1 || (First.Owned&ExtraStarters)!=ExtraStarters || First.Selected || First.Life==Probe->Life){
                Fail(TEXT("death reset"));return;
            }
            Step=10;
            break;}
        case 10:
            if(A->FallRig || (A->Health>0 && A->FallExpires!=0)) return Fail(TEXT("dedicated fall renderer"));
            if(First.Ack>(Circuit?1u:0u)) return Fail(TEXT("prior-life request accepted"));
            if(A->Health<=0) return;
            if(!A->GetCapsuleComponent()->IsCollisionEnabled()) return Fail(TEXT("dedicated spawn collision"));
            if(Circuit && A->LastAccepted>State->GetWorld()->GetTimeSeconds()) return Fail(TEXT("cooldown crossed lives"));
            if(BaseOwned(First.Owned)!=1 || (First.Owned&ExtraStarters)!=ExtraStarters || First.Selected || First.Previous || BaseOwned(Second.Owned)!=3){
                Fail(TEXT("respawn inventory"));return;
            }
            if(Circuit){
                // Wait for every client to see the clean starter before moving
                // the owner onto the replenished Vault. Each peer acknowledges
                // by requesting an unavailable slot on its own inventory.
                if(First.Ack!=1 || Second.Ack!=13 || (GC && GC->Inventory.Ack!=3)) return;
                if(Film && Probe->Age<5.2f) return;
                Move(A,Pickup(2));
                Step=11;
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR server passed"));
            Step=-1;
            break;
        case 11:
            if(First.Ack<2) return;
            if(First.Ack!=2 || BaseOwned(First.Owned)!=5 || First.Selected!=2 || GA->Equipped!=2 ||
               First.Charge[2]!=Catalog[2].MaxCharge || BaseOwned(Second.Owned)!=3 || Second.Selected!=1)
                return Fail(TEXT("switch after respawn"));
            UE_LOG(LogTemp,Display,TEXT("GEAR server reacquired key=3 action=%s"),Catalog[2].Action);
            UE_LOG(LogTemp,Display,TEXT("GEAR server passed"));
            Step=-1;
            break;
        }
        return;
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Hero || !Hero->Scorecard()) return;
    const bool Reduced=Probe->LateOwner!=INDEX_NONE;
    Hero->bReduced=Reduced;
    Hero->EffectsPreset=Reduced?0:2;
    auto Fell=[&](AArenaRunner* Pawn){
        if(!Pawn || Pawn->Health>0 || Pawn->GetCapsuleComponent()->IsCollisionEnabled() || !Pawn->bHiddenForFall || !Pawn->GetMesh()->bHiddenInGame ||
           !IsValid(Pawn->FallRig) || !Pawn->FallRig->Fallen) return false;
        auto* Rig=Pawn->FallRig.Get();
        auto* Body=Rig->Body.Get();
        auto* Fallen=Body?Body->GetSkeletalMeshAsset():nullptr;
        if(!Fallen || Probe->LiveRoster!=Fallen->GetOutermost()->GetName() ||
           Fallen!=Probe->LiveMesh.Get()){
            Fail(TEXT("fallen body differs from live roster"));
            return false;
        }
        if(!Body->IsSimulatingPhysics() || Body->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Ignore ||
           Body->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Ignore ||
           !Rig->bIntactFall || Rig->SoftPieces.Num()!=0 || Rig->Removed.Num()!=0 || Rig->Flying.Num()!=2) return false;
        int32 Branches=0;
        for(const auto& Motion:Rig->Flying){
            if(const auto* Part=Cast<ULabFragment>(Motion.Part.Get())){
                if(!Part->IsRegistered() || Part->GetSkinnedAsset()!=Fallen){
                    Fail(TEXT("detached branch differs from fallen roster"));
                    return false;
                }
                ++Branches;
            }
        }
        if(Branches!=Rig->Removed.Num()){
            Fail(TEXT("missing detached roster branches"));
            return false;
        }
        Pawn->UpdateFall(State);
        if(Pawn->FallRig!=Rig) return false;
        if(!Probe->SeenFall.IsValid()){
            Probe->SeenFall=Rig;
            UE_LOG(LogTemp,Display,TEXT("GEAR fall rig=%s reduced=%d soft=%d detached=%d branches=%d"),
                *Fallen->GetOutermost()->GetName(),int32(Reduced),Rig->SoftPieces.Num(),Rig->Removed.Num(),Branches);
        }
        return Probe->SeenFall.Get()==Rig;
    };
    auto Restored=[&](AArenaRunner* Pawn){
        if(!Pawn || Pawn->Health<=0 || !Pawn->GetCapsuleComponent()->IsCollisionEnabled() || Pawn->bHiddenForFall ||
           Pawn->GetMesh()->bHiddenInGame || Pawn->FallRig || Pawn->FallExpires!=0) return false;
        // Respawn releases the old rig to the viewer's debris queue. Check
        // both lives together instead of waiting for that queue to expire.
        auto* Former=Probe->SeenFall.Get();
        auto* Live=Pawn->GetMesh()->GetSkeletalMeshAsset();
        if(!Former || !Former->Body || !State->Remains.Contains(Probe->SeenFall) || !Live ||
           Live!=Probe->LiveMesh.Get() || Former->Body->GetSkeletalMeshAsset()!=Live ||
           Former->Body->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Ignore ||
           Former->Body->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Ignore){
            Fail(TEXT("respawn roster or retired fall mismatch"));
            return false;
        }
        return true;
    };
    auto* Mine=Hero->FindComponentByClass<UArenaGear>();
    if(!Mine || !Mine->Inventory.Life) return;
    // Preserve the existing peer when PlayerArray grows. A joining observer
    // is given the owner's authoritative ID, never an array position or mesh.
    if(!Probe->Peer.IsValid()) for(const auto& PS:State->PlayerArray){
        if(!PS || (Probe->LateOwner!=INDEX_NONE && PS->GetPlayerId()!=Probe->LateOwner)) continue;
        auto* Pawn=Cast<AArenaRunner>(PS->GetPawn());
        if(!Pawn || Pawn==Hero) continue;
        Probe->Peer=Pawn->FindComponentByClass<UArenaGear>();
        if(Probe->Peer.IsValid()) break;
    }
    auto* Peer=Probe->Peer.Get();
    if(!Peer) return;
    auto Wears=[&](UArenaGear* Gear,int32 Index){
        auto* Pawn=Cast<AArenaRunner>(Gear->GetOwner());
        if(Gear->Equipped!=Index || Gear->Worn!=uint8(Catalog[Index].Form) ||
           !ArenaGearProbe::CheckHand(Pawn,Gear->Attachment.Get(),Index,Catalog)) return false;
        // Capture each client's actual mesh while the owner is still alive,
        // before acknowledging the final weapon and allowing the lethal hit.
        if(Index==ArenaGearProbe::Count-1 && Probe->LiveRoster.IsEmpty()){
            const auto* Card=Pawn->Scorecard();
            if(!Card || Pawn->Health<=0) return false;
            const int32 Style=Card->RookStyle>=0?Card->RookStyle:Card->GetPlayerId();
            const auto* Expected=ArenaOpponent::RosterPath(State,Style,Card->Team);
            if(!Expected) return false;
            auto* Live=Pawn->GetMesh()->GetSkeletalMeshAsset();
            if(!Live || Live->GetOutermost()->GetName()!=Expected){
                Fail(TEXT("live pawn missing expected roster"));
                return false;
            }
            Probe->LiveMesh=Live;
            Probe->LiveRoster=Live->GetOutermost()->GetName();
            UE_LOG(LogTemp,Display,TEXT("GEAR live rig=%s source=mesh"),*Probe->LiveRoster);
        }
        return true;
    };
    if(Peer->Inventory.Owned!=1 || Peer->Inventory.Life || Peer->Inventory.Ack ||
       Peer->Inventory.Selected || Peer->Inventory.Previous || Peer->Inventory.Armor){
        return Fail(TEXT("private inventory leaked"));
    }
    for(uint8 Charge:Peer->Inventory.Charge) if(Charge) return Fail(TEXT("private charges leaked"));
    auto Key=[PC](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Probe->Held.IsValid()){Key(Probe->Held,false);Probe->Held=FKey();}
    auto Tap=[&](FKey K){Key(K,true);Probe->Held=K;Probe->Age=0;++Step;};
    const auto& Bag=Mine->Inventory;
    if(Probe->LateOwner!=INDEX_NONE){
        auto* Other=CastChecked<AArenaRunner>(Peer->GetOwner());
        if(!Other->Scorecard()) return;
        if(Other->Scorecard()->GetPlayerId()!=Probe->LateOwner || Hero->Scorecard()->GetPlayerId()==Probe->LateOwner ||
           BaseOwned(Bag.Owned)!=1 || Bag.Selected || Mine->DisplaySlot() || Mine->Equipped) return Fail(TEXT("late observer identity or inventory"));
        switch(Step){
        case 0:
        case 1:
            if(State->Notice!=ArenaGearProbe::Prompt(Slot) || Bag.Ack!=uint32(Step) || !Wears(Peer,Slot)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR late key=%d action=%s mesh=%s client=%d owner=%d"),Slot+1,
                Catalog[Slot].Action,Catalog[Slot].Collector,Hero->Scorecard()->GetPlayerId(),Probe->LateOwner);
            // Like the original observer, request an unavailable item only
            // once the remote hand and the absence of stale shells are verified.
            Mine->ServerSelect(2,Bag.Life,++Mine->RequestId);
            if(!Step) ++Slot;
            ++Step;
            break;
        case 2:
            if(!Fell(Other) || Peer->Equipped ||
               !ArenaGearProbe::CheckHand(Other,Peer->Attachment.Get(),INDEX_NONE,Catalog)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR late death hand=0 collectors=0"));
            Step=3;
            break;
        case 3:
            if(!Restored(Other) || Bag.Ack!=2 || !Wears(Peer,0)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR late respawn hand=1 collectors=1 slot=0"));
            if(Circuit){Mine->ServerSelect(2,Bag.Life,++Mine->RequestId); Step=4; return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR late passed"));
            Step=-1;
            break;
        case 4:
            if(Bag.Ack!=3 || !Wears(Peer,2)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR late reacquired key=3 action=%s mesh=%s"),Catalog[2].Action,Catalog[2].Collector);
            UE_LOG(LogTemp,Display,TEXT("GEAR late passed"));
            Step=-1;
            break;
        }
    }else if(FParse::Param(FCommandLine::Get(),TEXT("GearFirst"))){
        if(Film && Step>=7 && Step<=9 && State->Notice.IsEmpty() && (Step!=9 || BaseOwned(Bag.Owned)!=5)){
            FString Id;
            FGuid Token;
            if(!FParse::Value(FCommandLine::Get(),TEXT("FallTake="),Id) || Id.Len()!=32 ||
               !FGuid::ParseExact(Id,EGuidFormats::Digits,Token)) return Fail(TEXT("film identifier"));
            const int32 Part=Hero->Health<=0?1:Step<=7?0:2;
            if(Part!=1 || PC->GetViewTarget()==Peer->GetOwner()){
                const int32 N=Probe->FilmFrames[Part]++;
                if(N>300) return Fail(TEXT("film overrun"));
                auto Name=FString::Printf(TEXT("Take%d-%04d.bgra"),Part,N);
                Probe->FilmFrame(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/Gear")/Id/Name));
            }
        }
        switch(Step){
        case 0:
            if(BaseOwned(Bag.Owned)!=3 || (Available&2) || !Mine->Attachment.IsValid() || !Peer->Attachment.IsValid()) return;
            if(Mine->CueLeft<=0 || Mine->Recent!=1){Fail(TEXT("pickup cue"));return;}
            Probe->Life=Bag.Life;
            Tap(EKeys::Two);
            break;
        case 1:
            if(Bag.Selected!=1 || BaseOwned(Bag.Owned)!=7 || Mine->DisplaySlot()!=1 || (Available&6)!=0) return;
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
        case 4:{
            if(State->Notice!=ArenaGearProbe::Prompt(Slot)) return;
            const uint16 Expected=(1u<<FMath::Max(3,Slot+1))-1;
            if(BaseOwned(Bag.Owned)!=Expected || BaseOwned(Mine->Local.Owned)!=Expected) return;
            if(Bag.Ack!=uint32(3+Slot) || Bag.Selected!=(Slot?Slot-1:1) || Mine->DisplaySlot()!=Bag.Selected ||
               Mine->Charges(Slot)==0) return Fail(TEXT("unexpected grant or automatic equip"));
            const FKey Keys[ArenaGearProbe::Count]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
                EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
            Tap(Keys[Slot]);
            break;}
        case 5:
            if(Bag.Ack!=uint32(4+Slot) || Bag.Selected!=Slot || Mine->DisplaySlot()!=Slot || !Wears(Mine,Slot)){
                if(Probe->Age>4) return Fail(TEXT("owner camera, hand or selection"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR owner key=%d action=%s mesh=%s"),Slot+1,
                Catalog[Slot].Action,Catalog[Slot].Collector);
            if(Slot==ArenaGearProbe::Count-1) Step=6;
            else {++Slot; Step=4;}
            break;
        case 6:
            if(State->Notice!=TEXT("gear-complete")) return;
            // In Circuit mode verify the 3 expansion slots (ImpactHammer=9, Minigun=10, Translocator=11)
            // on the live owner pawn before running the final invalid-slot & death/respawn proofs.
            if(Circuit){
                for(uint8 ExtraSlot:{uint8(CircuitPlay::ImpactHammer),uint8(CircuitPlay::Minigun),uint8(CircuitPlay::Translocator)}){
                    const auto& ExtraRow=Catalog[ExtraSlot];
                    if(ExtraRow.Form==ArenaCatalog::EForm::Pulse || !ExtraRow.Collector || !ExtraRow.Collector[0]){
                        Fail(TEXT("circuit expansion catalog entry"));
                        return;
                    }
                    if(ExtraSlot!=CircuitPlay::Minigun && !(Bag.Owned&(1u<<ExtraSlot))){
                        Fail(TEXT("circuit expansion starter missing"));
                        return;
                    }
                }
                // Exercise switching onto ImpactHammer (0 / slot 9) & Translocator (= / slot 11) cleanly.
                Tap(EKeys::Zero);
                Step=11;
                break;
            }
            // Hold the last item until both processes verified it. This final
            // invalid request must leave the selected equipment unchanged.
            Mine->ServerSelect(255,Bag.Life,++Mine->RequestId);
            Step=7;
            break;
        case 11:
            if(Bag.Selected!=CircuitPlay::ImpactHammer || Mine->DisplaySlot()!=CircuitPlay::ImpactHammer || !Wears(Mine,CircuitPlay::ImpactHammer)){
                if(Probe->Age>4) return Fail(TEXT("circuit ImpactHammer switch failed"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR owner key=0 action=%s mesh=%s"),Catalog[CircuitPlay::ImpactHammer].Action,Catalog[CircuitPlay::ImpactHammer].Collector);
            Tap(EKeys::Equals);
            Step=12;
            break;
        case 12:
            if(Bag.Selected!=CircuitPlay::Translocator || Mine->DisplaySlot()!=CircuitPlay::Translocator || !Wears(Mine,CircuitPlay::Translocator)){
                if(Probe->Age>4) return Fail(TEXT("circuit Translocator switch failed"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR owner key== action=%s mesh=%s"),Catalog[CircuitPlay::Translocator].Action,Catalog[CircuitPlay::Translocator].Collector);
            Mine->ServerSelect(255,Bag.Life,++Mine->RequestId);
            Step=7;
            break;
        case 7:
            if(!Fell(Hero) || Bag.Life==Probe->Life ||
               !ArenaGearProbe::CheckHand(Hero,Mine->Attachment.Get(),INDEX_NONE,Catalog)) return;
            if(BaseOwned(Bag.Owned)!=1 || Mine->DisplaySlot()!=0){Fail(TEXT("death display"));return;}
            if(Circuit){
                auto* Rival=CastChecked<AArenaRunner>(Peer->GetOwner());
                if(PC->GetViewTarget()!=Rival || !Hero->CanFollowFrag(Rival,State) ||
                   Peer->Equipped!=1 || !ArenaGearProbe::CheckHand(Rival,Peer->Attachment.Get(),1,Catalog,true) ||
                   !PC->PlayerCameraManager || !PC->PlayerCameraManager->GetCameraLocation().Equals(Rival->Eyes->GetComponentLocation(),1.) ||
                   !FMath::IsNearlyEqual(PC->PlayerCameraManager->GetFOVAngle(),Hero->Eyes->FieldOfView,.1f)) return;
                UE_LOG(LogTemp,Display,TEXT("GEAR following player=%d key=2 action=loop private=0"),Rival->Scorecard()->GetPlayerId());
            }
            UE_LOG(LogTemp,Display,TEXT("GEAR owner death hand=0 collectors=0"));
            Mine->ServerSelect(1,Probe->Life,99);
            Step=8;
            break;
        case 8:
            if(!Restored(Hero) || !Wears(Mine,0)) return;
            // Health and inventory can replicate on different frames. Wait
            // for both resets (death and spawn) before acknowledging this life.
            if(Circuit && (Bag.Life!=Probe->Life+2 || Hero->RespawnFocus || PC->GetViewTarget()!=Hero ||
               !Wears(Peer,1) || !PC->PlayerCameraManager ||
               !PC->PlayerCameraManager->GetCameraLocation().Equals(Hero->Eyes->GetComponentLocation(),6.))) return;
            if(BaseOwned(Bag.Owned)!=1 || Bag.Ack || Mine->DisplaySlot()!=0){Fail(TEXT("respawn display"));return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR owner respawn hand=1 collectors=1 slot=0"));
            if(Circuit){Mine->ServerSelect(1,Bag.Life,++Mine->RequestId); Step=9; return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR owner passed"));
            Step=-1;
            break;
        case 9:
            if(Bag.Ack!=1 || BaseOwned(Bag.Owned)!=5) return;
            if(Bag.Selected || Mine->DisplaySlot() || Mine->Charges(2)!=Catalog[2].MaxCharge)
                return Fail(TEXT("reacquisition auto-equipped or lost charge"));
            Tap(EKeys::Three);
            break;
        case 10:
            if(Bag.Ack!=2 || Bag.Selected!=2 || Mine->DisplaySlot()!=2 || !Wears(Mine,2)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR owner reacquired key=3 action=%s mesh=%s"),Catalog[2].Action,Catalog[2].Collector);
            UE_LOG(LogTemp,Display,TEXT("GEAR owner passed"));
            Step=-1;
            break;
        }
    }else{
        switch(Step){
        case 0:
            if(!Wears(Peer,2)) return;
            if(BaseOwned(Bag.Owned)!=1 || (Available&6)){Fail(TEXT("rejected client inventory"));return;}
            Mine->ServerSelect(2,Bag.Life,++Mine->RequestId);
            Step=1;
            break;
        case 1:
            if(!Bag.Ack || !Wears(Peer,1)) return;
            if(Bag.Selected || Mine->DisplaySlot() || Mine->Equipped){Fail(TEXT("unauthorized equip"));return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR public selection verified"));
            Mine->ServerSelect(2,Bag.Life,++Mine->RequestId);
            Step=2;
            break;
        case 2:
            if(State->Notice!=ArenaGearProbe::Prompt(Slot) || Bag.Ack!=uint32(2+Slot) || BaseOwned(Bag.Owned)!=3) return;
            if(Bag.Selected || Mine->DisplaySlot() || Mine->Equipped) return Fail(TEXT("observer selection changed"));
            if(!Wears(Peer,Slot)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR observer key=%d action=%s mesh=%s"),Slot+1,
                Catalog[Slot].Action,Catalog[Slot].Collector);
            Mine->ServerSelect(2,Bag.Life,++Mine->RequestId);
            if(Slot==ArenaGearProbe::Count-1) Step=3;
            else ++Slot;
            break;
        case 3:{
            if(Circuit && Bag.Ack==11){
                if(State->Notice==TEXT("gear-complete") && Mine->RequestId==11)
                    Mine->ServerSelect(1,Bag.Life,++Mine->RequestId);
                return;
            }
            auto* Other=CastChecked<AArenaRunner>(Peer->GetOwner());
            if(!Fell(Other) || BaseOwned(Bag.Owned)!=3 || Peer->Equipped ||
               !ArenaGearProbe::CheckHand(Other,Peer->Attachment.Get(),INDEX_NONE,Catalog)) return;
            UE_LOG(LogTemp,Display,TEXT("GEAR observer death hand=0 collectors=0"));
            Step=4;
            break;}
        case 4:
            if(!Restored(CastChecked<AArenaRunner>(Peer->GetOwner())) || !Wears(Peer,0)) return;
            if(BaseOwned(Bag.Owned)!=3 || Bag.Selected!=int32(Circuit) || Mine->Equipped!=int32(Circuit) ||
               Bag.Ack!=(Circuit?12u:11u)) return Fail(TEXT("observer inventory after respawn"));
            UE_LOG(LogTemp,Display,TEXT("GEAR observer respawn hand=1 collectors=1 slot=0"));
            if(Circuit){Mine->ServerSelect(2,Bag.Life,++Mine->RequestId); Step=5; return;}
            UE_LOG(LogTemp,Display,TEXT("GEAR observer passed"));
            Step=-1;
            break;
        case 5:
            if(Bag.Ack!=13 || !Wears(Peer,2)) return;
            if(BaseOwned(Bag.Owned)!=3 || Bag.Selected!=1 || Mine->Equipped!=1) return Fail(TEXT("observer received owner gear"));
            UE_LOG(LogTemp,Display,TEXT("GEAR observer reacquired key=3 action=%s mesh=%s"),Catalog[2].Action,Catalog[2].Collector);
            UE_LOG(LogTemp,Display,TEXT("GEAR observer passed"));
            Step=-1;
            break;
        }
    }
}
#endif
