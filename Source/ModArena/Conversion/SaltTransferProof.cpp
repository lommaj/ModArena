#include "SaltRun.h"
#include "../ArenaMechanismProof.h"

#if WITH_EDITOR
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "ProceduralMeshComponent.h"

namespace SaltTransferProof
{
// One isolated dedicated server and two separate editor client processes.
// Each client acknowledges the observed state on its own reliable pawn
// channel. The server never advances a step just because time has passed.
enum EStep : int32 {
    Buy,Armor,KitBuy,KitRetry,Early,Live,Spend,Drop,Far,Wall,OldPhase,Swap,Stale,EquipSkip,DropSkip,Pair,Closer,Nearest,Exhausted,Reclaim,Done
};
struct FExpected { const TCHAR* Name; int32 Attack,Guard,Floor; int32 AttackPrimary,AttackSidearm,GuardPrimary,GuardSidearm; uint8 AttackSlot,GuardSlot; };
static constexpr FExpected Stages[]={
    {TEXT("buy"),8,3,0,        -1,8,  3,0, 1,0},
    {TEXT("armor"),8,3,0,      -1,8,  3,0, 1,0},
    {TEXT("kitbuy"),8,3,0,     -1,8,  3,0, 1,0},
    {TEXT("kitretry"),8,3,0,   -1,8,  3,0, 1,0},
    {TEXT("early"),8,3,0,      -1,8,  3,0, 1,0},
    {TEXT("live"),8,3,0,       -1,8,  3,0, 1,0},
    {TEXT("spent"),8,3,0,      -1,8,  3,0, 1,0},
    {TEXT("drop"),0,3,1,       -1,0,  3,0, 1,0},
    {TEXT("far"),0,3,1,        -1,0,  3,0, 1,0},
    {TEXT("wall"),0,3,1,       -1,0,  3,0, 1,0},
    {TEXT("oldphase"),0,3,1,   -1,0,  3,0, 1,0},
    // Step 9 ("swap"): CS multi-slot collects sidearm Veil (8) into slot 1
    // while retaining primary Skip (3) in slot 0 (no forced floor drop).
    {TEXT("swap"),0,8,0,       -1,0,  3,8, 1,1},
    {TEXT("stale"),0,8,0,      -1,0,  3,8, 1,1},
    {TEXT("equipskip"),0,3,0,  -1,0,  3,8, 1,0},
    {TEXT("dropskip"),0,8,1,   -1,0, -1,8, 1,1},
    {TEXT("pair"),0,0,2,       -1,0, -1,0, 1,1},
    {TEXT("closer"),0,0,2,     -1,0, -1,0, 1,1},
    {TEXT("nearest"),8,0,1,    -1,8, -1,0, 1,1},
    {TEXT("exhausted"),8,0,1,  -1,8, -1,0, 1,1},
    {TEXT("reclaim"),8,3,0,    -1,8,  3,0, 1,0}
};
static_assert(UE_ARRAY_COUNT(Stages)==Done);
// Opposite faces of the unloading shed's (-3380,-510) corner. Both
// capsules clear the wall, but a straight segment between them crosses it.
static const FVector First(-3418,-460,92),Blocked(-3330,-548,92),Second(-3520,-460,92);
static const FVector Away(-3750,-460,92);

static const TCHAR* Path(int32 Kit)
{
    return Kit==8?TEXT("/Game/Pickups/Armory/SM_Veil158"):
           Kit==3?TEXT("/Game/Pickups/Armory/SM_Skip158"):TEXT("/Game/Pickups/Armory/SM_Spark");
}

static bool Models(ASaltRunner* Player,bool Owner)
{
    const TCHAR* Action=Player->Kit==8?TEXT("veil"):Player->Kit==3?TEXT("skip"):TEXT("spark");
    UProceduralMeshComponent* Hand=nullptr;
    TInlineComponentArray<UProceduralMeshComponent*> Parts(Player);
    for(auto* Part:Parts){
        if(!Part->IsRegistered() || Part->GetAttachSocketName()!=TEXT("hand_r")) continue;
        if(Hand || Part->GetAttachParent()!=Player->GetMesh() || !Part->IsVisible() || !Part->bOwnerNoSee ||
           !Part->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Action)))) return false;
        Hand=Part;
    }
    if(!Hand) return false;
    int32 Held=0,View=0;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Player);
    for(auto* Shell:Meshes){
        if(!Shell->IsRegistered() || !Shell->GetStaticMesh()) continue;
        const bool Tagged=Shell->ComponentHasTag(TEXT("ArenaCollector"));
        const FString Asset=Shell->GetStaticMesh()->GetOutermost()->GetName();
        const bool Eye=Shell->IsAttachedTo(Player->Eyes);
        if(Shell->ComponentHasTag(TEXT("ArenaReloadPart"))){
            if(Tagged || Shell->IsVisible() || !Asset.StartsWith(TEXT("/Game/Pickups/Armory/Reloads/")) ||
               Shell->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Shell->GetGenerateOverlapEvents() ||
               Shell->bOnlyOwnerSee!=Eye || Shell->bOwnerNoSee==Eye ||
               (Eye?!Owner:Shell->GetAttachParent()!=Hand)) return false;
            continue;
        }
        if(!Tagged && !Asset.StartsWith(TEXT("/Game/Pickups/"))) continue;
        if(!ArenaMechanismProof::Complete(Shell->GetAttachParent())) return false;
        if(Shell->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
        if(!Tagged || Asset!=Path(Player->Kit) || !Shell->IsVisible() ||
           Shell->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
        if(!Eye){
            if(Shell->GetAttachParent()!=Hand || !Shell->bOwnerNoSee || Shell->bOnlyOwnerSee) return false;
            ++Held;
        }else{
            if(!Owner || Shell->bOwnerNoSee || !Shell->bOnlyOwnerSee) return false;
            ++View;
        }
    }
    return Held==1 && View==int32(Owner);
}

static bool FloorModels(ASaltRunState& State)
{
    TSet<int32> Visible;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(&State);
    for(auto* Mesh:Meshes){
        if(!Mesh->IsRegistered() || !Mesh->ComponentHasTag(TEXT("SaltDrop"))) continue;
        if(!Mesh->IsVisible() || Mesh->bOnlyOwnerSee || Mesh->bOwnerNoSee || !Mesh->GetStaticMesh() ||
           Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
           !Mesh->GetComponentScale().Equals(FVector(1.75),.01)) return false;
        const auto* Item=State.Drops.FindByPredicate([&](const FSaltDrop& D){
            return Mesh->GetStaticMesh()->GetOutermost()->GetName()==Path(D.Kit) &&
                FVector::Dist(Mesh->GetComponentLocation(),D.Location)<4.;
        });
        if(!Item || Visible.Contains(Item->Id)) return false;
        Visible.Add(Item->Id);
    }
    return Visible.Num()==State.Drops.Num();
}

struct FRun
{
    int32 Step=Buy,BuySerial=0,Original=0,Replacement=0,Returned=0;
    float Age=0;
    double BuyStart=0;
    bool Started=false,Voted=false,Active=false,Finished=false;
    FKey Held;
    bool KitShotRequested=false;

    bool Snapshot(ASaltRunState& State,ASaltRunner* A,ASaltRunner* B,ASaltRunner* Owner)
    {
        const auto& Expected=Stages[Step];
        if(A->Kit!=Expected.Attack || B->Kit!=Expected.Guard || State.Drops.Num()!=Expected.Floor) return false;
        // Verify CS multi-slot ownership on authority and owning client (COND_OwnerOnly).
        auto SlotsMatch=[&](ASaltRunner* P,int32 Prim,int32 Side,uint8 Slot){
            if(Owner && P!=Owner) return true;
            return P->PrimaryKit==Prim && P->SidearmKit==Side && P->ActiveSlot==Slot;
        };
        if(!SlotsMatch(A,Expected.AttackPrimary,Expected.AttackSidearm,Expected.AttackSlot) ||
           !SlotsMatch(B,Expected.GuardPrimary,Expected.GuardSidearm,Expected.GuardSlot)) return false;
        // Credits replicate publicly. Require both wallets to have caught up
        // before checking the kit flag, which only the defender may receive.
        const int32 Plate=Step==Buy?0:SaltShop::ArmorCapacity;
        const int32 AfterArmor=4000-(Step==Buy?0:SaltShop::ArmorCost);
        if(A->Credits!=AfterArmor-SaltShop::DollarCost(SaltShop::Veil) ||
           B->Credits!=AfterArmor-SaltShop::DollarCost(SaltShop::Skip)-(Step>=KitBuy?SaltShop::DefuseKitCost:0) ||
           A->bHasDefuseKit || B->bHasDefuseKit!=(Step>=KitBuy && Owner!=A)) return false;
        auto Wallet=[&](ASaltRunner* P,bool Attacker){
            if(Owner && P!=Owner) return !P->Armor && !P->bUtilitySpent;
            return P->Armor==Plate &&
                P->bUtilitySpent==(Attacker && Step>=Spend);
        };
        if(!Wallet(A,true) || !Wallet(B,false)) return false;
        bool SawFirst=false,SawSecond=false;
        for(const auto& Item:State.Drops){
            if(Item.Id<=0 || FMath::Abs(Item.Location.Z-24.)>4.) return false;
            if(FVector::Dist2D(Item.Location,First)<5.){
                if(SawFirst || Item.Kit!=(Step<DropSkip?8:3)) return false;
                SawFirst=true;
                int32& Token=Step<DropSkip?Original:Replacement;
                if(!Token) Token=Item.Id;
                if(Token!=Item.Id || (Step>=DropSkip && Token==Original)) return false;
            }else if(FVector::Dist2D(Item.Location,Second)<5.){
                if(SawSecond || Item.Kit!=8 || Item.Id==Original || Item.Id==Replacement) return false;
                SawSecond=true;
                if(!Returned) Returned=Item.Id;
                if(Item.Id!=Returned) return false;
            }else return false;
        }
        if(SawFirst!=(Expected.Floor>0) || SawSecond!=(Expected.Floor==2)) return false;
        return !Owner || (Models(A,A==Owner) && Models(B,B==Owner) && FloorModels(State));
    }

    static void Move(ASaltRunner* Player,FVector At)
    {
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        Player->ForceNetUpdate();
    }

    void Tick(ASaltRunMode* Mode,ASaltRunState& State,float Dt)
    {
        if(Finished || !State.Ready) return;
        auto* World=State.GetWorld();
        auto* PC=Mode?nullptr:World->GetFirstPlayerController();
        auto* Me=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid() && PC){Key(Held,false);Held=FKey();}
        if(Mode && !Started && Mode->Players.Num()==1){
            Started=true;
            UE_LOG(LogTemp,Display,TEXT("SALT_TRANSFER first connected"));
        }
        if(State.bLobbyOpen){
            if(!Mode && !Voted && Me && Me->bFrontFocus && Me->FrontPage==4 && Me->Scorecard() &&
               State.PlayerArray.Num()==2 && !Me->Scorecard()->bLobbyReady){
                Me->FrontAction(0,1);
                Voted=true;
            }
            return;
        }
        if(!State.Flow.Serial || State.Warmup>0) return;
        ASaltRunner* A=nullptr;
        ASaltRunner* B=nullptr;
        for(auto& Base:State.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator() || Card->Team<0 || Card->Team>1) continue;
            auto* Player=Cast<ASaltRunner>(Card->GetPawn());
            if(!Player || Player->Scorecard()!=Card) continue;
            (Card->Team==State.Attacking?A:B)=Player;
        }
        auto Fail=[&](const TCHAR* Reason){
            UE_LOG(LogTemp,Error,TEXT("SALT_TRANSFER failed reason=%s step=%d phase=%s notice=%s a=%d d=%d drops=%d reply=%s"),
                Reason,Step,*State.Flow.Phase.ToString(),*State.Notice,A?A->Kit:-1,B?B->Kit:-1,State.Drops.Num(),
                Me?*Me->ShopNotice:TEXT("-"));
            Finished=true;
        };
        Age+=Dt;
        if(Age>(Step==Live?29.f:10.f)) return Fail(TEXT("timeout"));
        if(!A || !B || State.PlayerArray.Num()!=2 || (!Mode && Me!=A && Me!=B)) return;
        if(A->bHasDefuseKit || (Me==A && B->bHasDefuseKit)) return Fail(TEXT("attacker saw defuse kit"));
        if(Mode && Step==Done){
            State.Notice=TEXT("salt-xfer-done");
            State.ForceNetUpdate();
        }
        const TCHAR* Role=Mode?TEXT("server"):Me==A?TEXT("attack"):TEXT("guard");
        if(Step==Done){
            if(State.Notice!=TEXT("salt-xfer-done")) return;
            UE_LOG(LogTemp,Display,TEXT("SALT_TRANSFER passed role=%s attacker=%d defender=%d ids=%d,%d,%d"),
                Role,A->Scorecard()->GetPlayerId(),B->Scorecard()->GetPlayerId(),Original,Replacement,Returned);
            Finished=true;
            return;
        }
        if(State.Flow.Phase!=(Step<Live?FName("Buy"):FName("Live"))){
            if(Step==Live && State.Flow.Phase=="Buy") return;
            return Fail(TEXT("wrong phase"));
        }
        const auto& Expected=Stages[Step];
        const FString Notice=FString(TEXT("salt-xfer-"))+Expected.Name;
        if(!Active && Step==Buy){
            BuySerial=State.Flow.Serial;
            if(Mode){
                BuyStart=World->GetTimeSeconds();
                // Round-1 economy starts at $800; seed transfer-proof wallets so Buy can purchase Skip/Veil + armor.
                A->Credits=4000;
                B->Credits=4000;
                A->ForceNetUpdate();
                B->ForceNetUpdate();
            }
        }
        if(Mode && !Active){
            if(Step==Live){
                const double Seconds=World->GetTimeSeconds()-BuyStart;
                if(Seconds<19.8 || State.Flow.Serial==BuySerial) return Fail(TEXT("short Buy"));
                UE_LOG(LogTemp,Display,TEXT("SALT_TRANSFER Buy seconds=%.3f"),Seconds);
                Move(A,{-3540,430,92});
            }
            if(Step==Drop) Move(A,First);
            if(Step==Far && FVector::Dist2D(B->GetActorLocation(),First)<500.) return Fail(TEXT("distance setup"));
            if(Step==Wall){
                if(State.Drops.Num()!=1) return Fail(TEXT("missing drop before occlusion probe"));
                Move(A,Away);Move(B,Blocked);
                const FVector Point=State.Drops[0].Location;
                if(FVector::Dist(Point,B->GetActorLocation())>=155. ||
                   !World->LineTraceTestByChannel(B->GetActorLocation(),Point,ECC_Visibility,
                       FCollisionQueryParams(SCENE_QUERY_STAT(SaltTransferCorner),false,B)))
                    return Fail(TEXT("occluded setup"));
            }
            if(Step==OldPhase) Move(B,Second);
            if(Step==EquipSkip) Move(B,First);
            if(Step==Pair) Move(B,Second);
            if(Step==Closer){Move(B,Away);Move(A,Second);}
            if(Step==Reclaim){Move(A,Away);Move(B,First);}
            A->bProofAck=B->bProofAck=false;
            State.Notice=Notice;State.ForceNetUpdate();Active=true;
            return;
        }
        if(State.Notice!=Notice) return;
        if(!Mode && !Active){
            if((Step==Drop && Me==A && FVector::Dist2D(Me->GetActorLocation(),First)>4.) ||
               (Step==Swap && Me==B && FVector::Dist2D(Me->GetActorLocation(),Second)>4.) ||
               (Step==EquipSkip && Me==B && FVector::Dist2D(Me->GetActorLocation(),First)>4.) ||
               (Step==DropSkip && Me==B && FVector::Dist2D(Me->GetActorLocation(),First)>4.) ||
               (Step==Pair && Me==B && FVector::Dist2D(Me->GetActorLocation(),Second)>4.) ||
               (Step==Nearest && Me==A && FVector::Dist2D(Me->GetActorLocation(),Second)>4.) ||
               (Step==Reclaim && Me==B && FVector::Dist2D(Me->GetActorLocation(),First)>4.)) return;
            auto Tap=[&](FKey K){Key(K,true);Held=K;};
            // Only invalid requests bypass the local selection helper.
            // All accepted transfers must pass through the ordinary G/E input.
            if(Step==Buy){ Me->bBuyMenuOpen=true; Tap(Me==A?EKeys::Eight:EKeys::Four); }
            if(Step==Armor){ Me->bBuyMenuOpen=true; Tap(EKeys::Nine); }
            // Card 10 has no number shortcut. Activate the selected card via
            // PlayerInput on both sides, then repeat on the defender only.
            if(Step==KitBuy || (Step==KitRetry && Me==B)){
                Me->bBuyMenuOpen=true;
                Me->SelectedCard=SaltShop::CardDefuseKit;
                Tap(EKeys::Enter);
            }
            if(Step==Early && Me==A) Me->ServerTransfer(0,BuySerial-1);
            if((Step==Spend || Step==Exhausted) && Me==A) Tap(EKeys::V);
            if((Step==Drop && Me==A) || (Step==DropSkip && Me==B) || (Step==Pair && Me==B)) Tap(EKeys::G);
            if(Step==EquipSkip && Me==B) Tap(EKeys::One);
            if((Step==Swap && Me==B) || (Step==Nearest && Me==A) || (Step==Reclaim && Me==B)) Tap(EKeys::E);
            if((Step==Far || Step==Wall || Step==OldPhase || Step==Stale) && Me==B)
                Me->ServerTransfer(Original,Step==OldPhase?BuySerial:State.Flow.Serial);
            if(Step==Closer && Me==A) Me->ServerTransfer(Replacement,State.Flow.Serial);
            Active=true;
            return;
        }
        if(Mode){
            if(!A->bProofAck || !B->bProofAck) return;
            if(!Snapshot(State,A,B,nullptr)) return Fail(TEXT("authority mismatch"));
        }else{
            const TCHAR* Reply=nullptr;
            if(Me==B){
                if(Step==Far) Reply=TEXT("Too far away");
                if(Step==Wall) Reply=TEXT("Path blocked");
                if(Step==OldPhase) Reply=TEXT("Round changed");
                if(Step==Swap) Reply=TEXT("Collected");
                if(Step==Stale) Reply=TEXT("Item gone");
                if(Step==DropSkip) Reply=TEXT("Dropped");
                if(Step==Pair) Reply=TEXT("Dropped");
                if(Step==Reclaim) Reply=TEXT("Collected");
            }else{
                if(Step==Early) Reply=TEXT("Round changed");
                if(Step==Spend) Reply=TEXT("Returned to spawn");
                if(Step==Drop) Reply=TEXT("Dropped");
                if(Step==Closer) Reply=TEXT("Closer item first");
                if(Step==Nearest) Reply=TEXT("Collected");
                if(Step==Exhausted) Reply=TEXT("Utility spent until next round");
            }
            if(Step==KitBuy && Me==A) Reply=TEXT("Defenders only");
            if(Step==KitRetry && Me==B) Reply=TEXT("Defuse kit equipped");
            if(Reply && Me->ShopNotice!=Reply) return;
            if(!Snapshot(State,A,B,Me)) return;
            if(Step==KitBuy || Step==KitRetry){
                if(Me->SelectedCard!=SaltShop::CardDefuseKit || Me->bBuyMenuOpen!=(Me==A || Step==KitRetry))
                    return Fail(TEXT("defuse card selection or menu focus"));
                if(Step==KitRetry){
                    if(FParse::Param(FCommandLine::Get(),TEXT("SaltKitCapture"))){
                        if(FScreenshotRequest::IsScreenshotRequested()) return;
                        if(!KitShotRequested){
                            FScreenshotRequest::RequestScreenshot(
                                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Kit.png")),false,false);
                            KitShotRequested=true;
                            return;
                        }
                    }
                    Me->DismissBuyMenu(*PC);
                }
            }
            Me->ServerProofAck();
        }
        if(Step==KitBuy || Step==KitRetry){
            UE_LOG(LogTemp,Display,TEXT("SALT_KIT step=%s role=%s cash=%d,%d held=%d,%d reply=%s"),
                Expected.Name,Role,A->Credits,B->Credits,int32(A->bHasDefuseKit),int32(B->bHasDefuseKit),
                Me && !Me->ShopNotice.IsEmpty()?*Me->ShopNotice:TEXT("-"));
        }
        UE_LOG(LogTemp,Display,TEXT("SALT_TRANSFER step=%s role=%s a=%d d=%d drops=%d"),Expected.Name,Role,
            A->Kit,B->Kit,State.Drops.Num());
        ++Step;Active=false;Age=0;
    }
};

void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt)
{
    if(State.GetNetMode()!=(Mode?NM_DedicatedServer:NM_Client)) return;
    static FRun Run;
    Run.Tick(Mode,State,Dt);
}
}
#endif
