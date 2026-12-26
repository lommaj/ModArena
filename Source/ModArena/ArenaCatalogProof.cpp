#include "ArenaMode.h"
#include "ArenaMechanismProof.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Conversion/SaltRun.h"
#include "Conversion/RelayMode.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

namespace ArenaCatalogProof
{
// Follow ordinary commands in one process, including a shop replacement,
// a class change and a return from a conversion to the original catalog.
struct FCase { int32 Mode; const TCHAR* Pack; const TCHAR* First; const TCHAR* Second; };
static const FCase Route[]={
    {6,TEXT("salt"),TEXT("spark"),TEXT("wave")},
    {8,TEXT("relay"),TEXT("swift"),TEXT("bastion")},
    {3,TEXT("beam"),TEXT("lance"),nullptr},
    {4,TEXT("freeze"),TEXT("rime"),nullptr},
    {5,TEXT("instafreeze"),TEXT("glacier"),nullptr},
    {7,TEXT("surge"),TEXT("surge"),nullptr},
    {9,TEXT("circuit"),TEXT("duet"),nullptr},
    {0,TEXT("arena"),TEXT("pulse"),nullptr}
};
// Independent expectations for the CS-style buy menu ($800-$16,000, multi-slot).
// Keys match SaltShop card indices 0..7 (1..8). Knot (Kit 7) is always owned free in
// slot 2 (equipped via EKeys::Three outside the buy menu).
struct FOrder { FKey Key; const TCHAR* Action; const TCHAR* Mesh; int32 Cost; };
static const FOrder Orders[]={
    {EKeys::Two,TEXT("spark"),TEXT("Spark"),0},
    {EKeys::Two,TEXT("wave"),TEXT("Wave"),2700},
    {EKeys::Three,TEXT("saltprism"),TEXT("SaltPrism"),4750},
    {EKeys::Four,TEXT("skip"),TEXT("Skip158"),1250},
    {EKeys::Five,TEXT("reach"),TEXT("Reach158"),3300},
    {EKeys::Six,TEXT("fold"),TEXT("Fold158"),1800},
    {EKeys::Seven,TEXT("chime"),TEXT("Chime158"),3100},
    {EKeys::Three,TEXT("knot"),TEXT("Knot158"),0},
    {EKeys::Eight,TEXT("veil"),TEXT("Veil158"),700}
};
enum class EStep { Setup, Browse, Activate, Launch, Inspect, Cycle, Switch, Upgrade, Support, LiveSalt,
    PrepOrder, CheckOrder, CheckArmor, ClosedShop, ReopenBuy, Primary, Alternate, Raised, Lowered, ConfirmAlternate, Pause, Leave, Return, Done, LiveSlot };

void Tick(AArenaState& S,float Dt)
{
    static EStep Step=EStep::Setup;
    static int32 Index=0,ShopIndex=0;
    static FString ExpectedMap;
    static const bool SoundRun=FParse::Param(FCommandLine::Get(),TEXT("ActionJourney"));
    static const bool Inventory=FParse::Param(FCommandLine::Get(),TEXT("SaltInventory"));
    static float PriorAction=-1,HipFov=0;
    static FVector Home;
    static TWeakObjectPtr<AArenaRunner> Patient;
    static float Age=0,Delay=0;
    static FKey Held,PendingBuyKey;
    static EStep AfterReopen=EStep::Setup;
    static TWeakObjectPtr<AArenaState> Previous;
    static TWeakObjectPtr<UProceduralMeshComponent> Last;
    if(Step==EStep::Done) return;
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const FCase& Item=Route[Index];
    auto* Salt=Cast<ASaltRunner>(P);
    auto* Board=Cast<ASaltRunState>(&S);
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("PACK failed reason=%s index=%d step=%d age=%.2f mode=%d page=%d row=%d state=%s"),
            Why,Index,int(Step),Age,P?P->ChoiceMode:-1,P?P->FrontPage:-1,P?P->FrontRow:-1,*ArenaCatalog::Profile(&S));
        if(Inventory && Salt)
            UE_LOG(LogTemp,Error,TEXT("INVENTORY requested=%d phase=%s kit=%d credits=%d armor=%d notice=%s"),
                ShopIndex,*S.Flow.Phase.ToString(),Salt->Kit,Salt->Credits,Salt->Armor,*Salt->ShopNotice);
        Step=EStep::Done;
        FPlatformMisc::RequestExit(false);
    };
    const bool ActionStep=Step==EStep::Primary || Step==EStep::Alternate || Step==EStep::ConfirmAlternate;
    if((Age+=Dt)>((Step==EStep::LiveSalt || Step==EStep::LiveSlot)?28.f:ActionStep?4.f:14.f)) return Fail(TEXT("timeout"));
    if(!P || P->bFrontTravel || !P->Scorecard()) return;
    auto Input=[&](FKey Key,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Input(Held,false);Held=FKey();}
    if((Delay-=Dt)>0) return;
    auto Go=[&](EStep Next){Step=Next;Age=0;};
    auto Press=[&](FKey Key){Input(Key,true);Held=Key;Delay=.1f;};
    auto BuyAgain=[&](FKey Key,EStep Next){
        if(Salt && !Salt->bBuyMenuOpen){PendingBuyKey=Key; AfterReopen=Next; Press(EKeys::B); Go(EStep::ReopenBuy);}
        else{Press(Key); Go(Next);}
    };
    auto CheckItem=[&](const TCHAR* Action,bool Changed=true){
        const auto* Gear=P->FindComponentByClass<UArenaGear>();
        if(!Gear || Gear->ConfirmedSlot()!=0 || Gear->DisplaySlot()!=0) return false;
        TInlineComponentArray<UProceduralMeshComponent*> Parts(P);
        UProceduralMeshComponent* Hand=nullptr;
        for(auto* Part:Parts){
            if(Part->GetAttachSocketName()!=TEXT("hand_r")) continue;
            if(Hand || !Part->IsRegistered() || !ArenaMechanismProof::Complete(Part) || !Part->bOwnerNoSee ||
                Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
            Hand=Part;
        }
        if(!Hand || !Hand->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Action)))) return false;
        const auto& Entry=ArenaCatalog::View(&S,0,ArenaCatalog::Kit(P));
        if(Inventory && Salt){
            if(Salt->Kit<0 || Salt->Kit>=UE_ARRAY_COUNT(Orders) || !Entry.Collector) return false;
            const auto& Expected=Orders[Salt->Kit];
            if(FCString::Strcmp(Expected.Action,Action)!=0 || SaltShop::DollarCost(Salt->Kit)!=Expected.Cost ||
               !FString(Entry.Collector).Equals(FString(TEXT("/Game/Pickups/Armory/SM_"))+Expected.Mesh,ESearchCase::CaseSensitive)) return false;
        }
        TInlineComponentArray<UStaticMeshComponent*> Shells(P);
        int32 HeldCount=0,ViewCount=0;
        for(auto* Shell:Shells){
            if(!Shell->IsRegistered() || !Shell->GetStaticMesh()) continue;
            const bool Tagged=Shell->ComponentHasTag(TEXT("ArenaCollector"));
            const bool Eye=Shell->IsAttachedTo(P->Eyes);
            const FString Asset=Shell->GetStaticMesh()->GetOutermost()->GetName();
            // Both views preload a receiver and magazine. The inventory
            // checks run outside a reload, so neither piece may be visible.
            if(Shell->ComponentHasTag(TEXT("ArenaReloadPart"))){
                if(Tagged || Shell->IsVisible() || !Asset.StartsWith(TEXT("/Game/Pickups/Armory/Reloads/")) ||
                   Shell->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Shell->GetGenerateOverlapEvents() ||
                   Shell->bOnlyOwnerSee!=Eye || Shell->bOwnerNoSee==Eye || (!Eye && Shell->GetAttachParent()!=Hand)) return false;
                continue;
            }
            // Unreal also attaches a hidden editor camera mesh to Eyes.
            if(!Tagged && !Asset.StartsWith(TEXT("/Game/Pickups/"))) continue;
            if(!ArenaMechanismProof::Complete(Shell->GetAttachParent())) return false;
            if(Shell->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
            if(!Tagged || !Entry.Collector || Asset!=Entry.Collector ||
               !Shell->IsVisible() || Shell->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               Shell->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE) return false;
            if(!Eye){
                if(Shell->GetAttachParent()!=Hand || !Shell->bOwnerNoSee || Shell->bOnlyOwnerSee) return false;
                ++HeldCount;
            }else{
                if(!Shell->bOnlyOwnerSee || Shell->bOwnerNoSee) return false;
                ++ViewCount;
            }
        }
        if(HeldCount!=int32(Entry.Collector!=nullptr) || HeldCount!=ViewCount) return false;
        if(Last.IsValid() && Last->IsRegistered() && (Changed || Last.Get()!=Hand)) return false;
        Last=Hand;
        UE_LOG(LogTemp,Display,TEXT("PACK checked id=%s action=%s form=1 private=1"),Item.Pack,Action);
        return true;
    };
    auto ActivateSound=[&](){
        // The server must reject another action on the very same tick.
        PC->SetControlRotation(FRotator(80,0,0));
        const float Prior=P->LastAccepted;
        P->ServerPulse(false);
        const float Stamp=P->LastAccepted;
        P->ServerPulse(false);
        return Stamp>Prior && P->LastAccepted==Stamp;
    };
    switch(Step){
    case EStep::Setup:
        if(!S.bLobbyOpen || !P->bFrontFocus || Age<.45f) return;
        if(P->FrontPage || P->FrontRow || S.GetNetMode()!=NM_Standalone) return Fail(TEXT("setup"));
        Press(EKeys::M);Go(EStep::Browse);break;
    case EStep::Browse:
        if(P->FrontPage!=6 || P->FrontRow) return Fail(TEXT("mods menu"));
        if(Item.Mode && P->ModIndex!=Item.Mode-3){Press(EKeys::Right);break;}
        Press(EKeys::Down);Go(EStep::Activate);break;
    case EStep::Activate:
        if(!Item.Mode && P->FrontRow==1){Press(EKeys::Down);break;}
        if(P->FrontRow!=(Item.Mode?1:2)) return Fail(TEXT("activate row"));
        Press(EKeys::Enter);Go(EStep::Launch);break;
    case EStep::Launch:
        if(P->FrontPage || P->FrontRow || P->ChoiceMode!=Item.Mode) return Fail(TEXT("mode"));
        Previous=&S;Press(EKeys::Enter);Go(EStep::Inspect);break;
    case EStep::Inspect:
        if(Previous.Get()==&S || S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.18f) return;
        if(!S.bFromLobby || S.Winner>=0 || ArenaCatalog::Profile(&S)!=Item.Pack || !CheckItem(Item.First))
            return Fail(TEXT("first form"));
        if(Inventory){
            if(Index!=0){
                if(Salt || Board || S.Playlist!="DM" || ArenaCatalog::Kit(P)) return Fail(TEXT("base not restored"));
                Go(EStep::Primary);break;
            }
            if(!Salt || !Board || S.Flow.Phase!="Buy" || Board->Round!=1 || Salt->Kit || Salt->Armor ||
               Salt->Credits!=SaltShop::StartingCash || Salt->bUtilitySpent || Salt->bCarriedKit || ActivateSound())
                return Fail(TEXT("fresh shop or premature action"));
            Salt->Credits=6000;
            // Editor fixture: choose the role of this team in round one.
            // Both players and bots are repositioned normally at Live.
            if(ShopIndex==6 || ShopIndex==8){
                Board->Attacking=ShopIndex==6?1-P->Scorecard()->Team:P->Scorecard()->Team;
                // On Defender (ShopIndex==6), try attacker-only Veil (card 7 -> 8).
                // On Attacker (ShopIndex==8), try defender-only Chime (card 6 -> 7).
                BuyAgain(ShopIndex==6?EKeys::Eight:EKeys::Seven,EStep::PrepOrder);
                break;
            }
            // Knot is permanently owned. Slot commands are only accepted in Live.
            if(ShopIndex==7){
                if(Salt->bBuyMenuOpen) Press(EKeys::B);
                Go(EStep::LiveSlot);
                break;
            }
            // Ensure slot 1 (key 2 outside buy menu) selects Spark while keeping Wave in primary slot 0.
            if(!ShopIndex){BuyAgain(EKeys::Two,EStep::PrepOrder);break;}
            BuyAgain(Orders[ShopIndex].Key,EStep::CheckOrder);break;
        }
        if(SoundRun){
            if(Cast<ASaltRunner>(P)){
                if(S.Flow.Phase!="Buy" || ActivateSound()) return Fail(TEXT("audio during shop"));
                if(ShopIndex==0){Go(EStep::LiveSalt);break;}
            }else if(!ActivateSound()) return Fail(TEXT("first activation"));
        }
        if(Salt){
            // Seed wallet so the CS buy menu can purchase Wave ($2,700) and SaltPrism ($4,750).
            if(S.Flow.Phase!="Buy") return Fail(TEXT("salt buy phase"));
            Salt->Credits=6000;
            BuyAgain(EKeys::Two,EStep::Switch);break;
        }
        if(Item.Mode==9 && !SoundRun){
            ExpectedMap=S.Layout=="Foundry"?TEXT("PumpHouse"):S.Layout=="PumpHouse"?TEXT("Spillway"):TEXT("Foundry");
            Previous=&S;
            Press(EKeys::F4);
            Go(EStep::Cycle);
            break;
        }
        if(Item.Second){Press(EKeys::Two);Go(EStep::Switch);break;}
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Cycle:
        if(Previous.Get()==&S || S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.18f) return;
        if(S.Layout!=ExpectedMap || !S.bFromLobby || ArenaCatalog::Profile(&S)!="circuit" || !CheckItem(TEXT("duet")))
            return Fail(TEXT("Circuit F4 travel"));
        UE_LOG(LogTemp,Display,TEXT("PACK Circuit F4 retained Duet on %s"),*S.Layout);
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Switch:
        if(Age<.22f) return;
        if(ArenaCatalog::Kit(P)!=1 || !CheckItem(Item.Second)) return Fail(TEXT("replacement form"));
        if(Salt){
            if(Salt->Credits!=6000-SaltShop::DollarCost(1)) return Fail(TEXT("trade balance"));
            if(SoundRun && ShopIndex==1){Go(EStep::LiveSalt);break;}
            // Valid buy auto-closes the buy menu; reopen with [B] before pressing 3 for SaltPrism.
            BuyAgain(EKeys::Three,EStep::Upgrade);break;
        }
        if(Cast<ARelayRunner>(P)){Press(EKeys::E);Go(EStep::Support);break;}
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::ReopenBuy:
        if(Age<.15f) return;
        if(!Salt || S.Flow.Phase!="Buy") return Fail(TEXT("reopen buy phase"));
        Press(PendingBuyKey);
        Go(AfterReopen);
        break;
    case EStep::Support:{
        if(Age<.20f) return;
        auto* Ward=CastChecked<ARelayRunner>(P);
        if(Ward->RelayRole!=Relay::Warden || Ward->Barrier!=25 || Ward->BarrierUntil<S.Elapsed+4.f ||
           Ward->ReadyAt<S.Elapsed+13.f || Ward->SupportReady()) return Fail(TEXT("warden support input"));
        if(SoundRun && !ActivateSound()) return Fail(TEXT("warden activation"));
        UE_LOG(LogTemp,Display,TEXT("PACK relay key E confirmed barrier=25"));
        Press(EKeys::Escape);Go(EStep::Pause);break;
    }
    case EStep::Upgrade:
        if(Age<.22f) return;
        if(ArenaCatalog::Kit(P)!=2 || CastChecked<ASaltRunner>(P)->Credits!=6000-SaltShop::DollarCost(2) || !CheckItem(TEXT("saltprism")))
            return Fail(TEXT("final trade"));
        if(SoundRun){Go(EStep::LiveSalt);break;}
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::PrepOrder:
        if(!Salt || S.Flow.Phase!="Buy") return Fail(TEXT("pre-order phase"));
        if(!ShopIndex){
            if(Salt->Kit!=1 || Salt->Credits!=6000-SaltShop::DollarCost(1) || Salt->Armor || !CheckItem(TEXT("wave")))
                return Fail(TEXT("pre-order Wave"));
            Go(EStep::LiveSlot);break;
        }else{
            const TCHAR* Reason=ShopIndex==6?TEXT("Attackers only"):TEXT("Defenders only");
            if(Salt->Kit || Salt->Credits!=6000 || Salt->Armor || Salt->ShopNotice!=Reason || !CheckItem(TEXT("spark"),false))
                return Fail(TEXT("opposing role restriction"));
            UE_LOG(LogTemp,Display,TEXT("INVENTORY denied key=%d reason=%s credits=6000 kit=0"),ShopIndex==6?8:7,Reason);
        }
        BuyAgain(Orders[ShopIndex].Key,EStep::CheckOrder);break;
    case EStep::LiveSlot:
        if(!Salt || S.Flow.Phase!="Live" || Salt->bBuyMenuOpen || PC->bShowMouseCursor || PC->GetViewTarget()!=P) return;
        Press(Orders[ShopIndex].Key);Go(EStep::CheckOrder);break;
    case EStep::CheckOrder:{
        if(Age<.22f) return;
        const auto& Order=Orders[ShopIndex];
        const int32 ExpectedCredits=ShopIndex==0?6000-SaltShop::DollarCost(1):6000-SaltShop::DollarCost(ShopIndex);
        const FName ExpectedPhase=ShopIndex==0 || ShopIndex==7?TEXT("Live"):TEXT("Buy");
        if(!Salt || S.Flow.Phase!=ExpectedPhase || Salt->Kit!=ShopIndex || Salt->Credits!=ExpectedCredits ||
           Salt->Armor || !Salt->ShopNotice.IsEmpty() || !CheckItem(Order.Action)) return Fail(TEXT("purchase or model"));
        if(ShopIndex==0 && (Salt->ActiveSlot!=1 || Salt->PrimaryKit!=1)) return Fail(TEXT("spark slot switch"));
        if(ShopIndex==7 && Salt->ActiveSlot!=2) return Fail(TEXT("knot slot switch"));
        UE_LOG(LogTemp,Display,TEXT("INVENTORY buy key=%s kit=%d action=%s credits=%d hands=1 view=1"),
            *Order.Key.GetFName().ToString(),ShopIndex,Order.Action,Salt->Credits);
        if(ShopIndex==1){BuyAgain(EKeys::Nine,EStep::CheckArmor);}
        else Go(EStep::LiveSalt);
        break;}
    case EStep::CheckArmor:
        if(!Salt || S.Flow.Phase!="Buy" || Salt->Kit!=1 || Salt->Armor!=SaltShop::ArmorCapacity ||
           Salt->Credits!=6000-SaltShop::DollarCost(1)-SaltShop::ArmorCost ||
           !CheckItem(TEXT("wave"),false)) return Fail(TEXT("armor card displaced Wave"));
        UE_LOG(LogTemp,Display,TEXT("INVENTORY armor key=9 kit=1 credits=%d armor=%d"),Salt->Credits,Salt->Armor);
        Go(EStep::LiveSalt);break;
    case EStep::LiveSalt:
        if(S.Flow.Phase!="Live") return;
        if(Inventory){
            // Expire the 15s live spawn buy window so late orders must be rejected cleanly.
            if(Board) Board->LiveStartedAt=S.GetServerWorldTimeSeconds()-double(SaltShop::BuyWindowLiveSec)-1.;
            // Keys 1–3 now equip carried weapons outside the shop. Use a
            // non-slot card for the closed-window feedback check.
            Press(EKeys::Nine);Go(EStep::ClosedShop);break;
        }
        if(ArenaCatalog::Kit(P)!=ShopIndex || !ActivateSound()) return Fail(TEXT("live shop kit"));
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::ClosedShop:{
        const int32 ExpectedCredits=ShopIndex==0?6000-SaltShop::DollarCost(1):
            ShopIndex==1?6000-SaltShop::DollarCost(1)-SaltShop::ArmorCost:6000-SaltShop::DollarCost(ShopIndex);
        if(!Salt || S.Flow.Phase!="Live" || Salt->Kit!=ShopIndex || Salt->bUtilitySpent ||
           Salt->Armor!=(ShopIndex==1?SaltShop::ArmorCapacity:0) || Salt->Credits!=ExpectedCredits ||
           !Salt->ShopNotice.StartsWith(TEXT("Shop closed")) || !CheckItem(Orders[ShopIndex].Action,false))
            return Fail(TEXT("live kit or closed shop"));
        Go(EStep::Primary);break;}
    case EStep::Primary:
        if(P->NextPulse>0 || P->LastAccepted>S.GetWorld()->GetTimeSeconds()) return;
        // Fire along the sheds into their roofs. The old vertical shot
        // ended inside the 200 cm clearance once rebased to the real bore.
        // Give the restored Arena glint room under the spawn bridge too.
        PC->SetControlRotation(Salt?FRotator(22,90,0):FRotator(22,0,0));
        PriorAction=P->LastAccepted;
        Press(EKeys::LeftMouseButton);Go(EStep::Alternate);break;
    case EStep::Alternate:{
        if(P->LastAccepted<=PriorAction) return;
        if(!Salt){
            if(!Index || !CheckItem(TEXT("pulse"),false)) return Fail(TEXT("base action"));
            UE_LOG(LogTemp,Display,TEXT("INVENTORY restored action=pulse"));
            Press(EKeys::Escape);Go(EStep::Pause);break;
        }
        if(P->NextPulse>0 || P->LastAccepted>S.GetWorld()->GetTimeSeconds()) return;
        auto* Mode=S.GetWorld()->GetAuthGameMode<ASaltRunMode>();
        if(!Mode || S.Flow.Phase!="Live" || Salt->Kit!=ShopIndex || Salt->bUtilitySpent) return Fail(TEXT("primary state"));
        if(ShopIndex==6){
            // Fixture: give a nearby ally and the user 28 missing health.
            // Recovery and the public sound both require the real utility action.
            Patient.Reset();
            for(auto& Other:Mode->Players){
                if(Other && Other!=P && Other->Scorecard() && Other->Scorecard()->Team==P->Scorecard()->Team &&
                   Other->Health>0 && FVector::DistSquared(Other->GetActorLocation(),P->GetActorLocation())<500.*500.){
                    Patient=Other.Get();break;
                }
            }
            if(!Patient.IsValid()) return Fail(TEXT("no nearby teammate for Chime"));
            Patient->Health=72;
            Salt->Health=72;
        }else if(ShopIndex==8){
            // Begin away from home so a successful return must move the pawn.
            if(!Mode->UseAlternateStart(P,Home) ||
               !P->TeleportTo(Home+FVector(180,0,0),P->GetActorRotation()) ||
               FVector::Dist2D(Home,P->GetActorLocation())<100.) return Fail(TEXT("Veil fixture"));
        }
        PriorAction=P->LastAccepted;
        HipFov=P->Eyes->FieldOfView;
        if(HipFov<80 || HipFov>125 || P->WeaponFocus.Sights()!=0) return Fail(TEXT("initial hip lens"));
        Press(EKeys::RightMouseButton);Go(EStep::Raised);break;}
    case EStep::Raised:{
        if(Age<.23f) return;
        // Knot raises the blade without zoom. The two optics use fixed
        // magnification and the remaining firearms scale the player's FOV.
        const float RaisedFov=ShopIndex==7?HipFov:ShopIndex==2?24.f:ShopIndex==4?42.f:
            FMath::Clamp(.74f*HipFov,52.f,76.f);
        if(!Salt || P->LastAccepted!=PriorAction || Salt->bUtilitySpent || P->WeaponFocus.Sights()<.999f ||
           !FMath::IsNearlyEqual(P->Eyes->FieldOfView,RaisedFov,.01f)) return Fail(TEXT("raising sights fired or failed"));
        Press(EKeys::RightMouseButton);Go(EStep::Lowered);break;}
    case EStep::Lowered:
        if(Age<.23f) return;
        if(!Salt || P->LastAccepted!=PriorAction || Salt->bUtilitySpent || P->WeaponFocus.Sights()!=0 ||
           !FMath::IsNearlyEqual(P->Eyes->FieldOfView,HipFov,.01f)) return Fail(TEXT("lowering sights fired or failed"));
        Press(ArenaAim::HasUtility(P)?EKeys::V:EKeys::LeftMouseButton);
        Go(EStep::ConfirmAlternate);break;
    case EStep::ConfirmAlternate:
        if(P->LastAccepted<=PriorAction) return;
        if(!Salt || S.Flow.Phase!="Live" || Salt->Kit!=ShopIndex ||
           Salt->bUtilitySpent!=(ShopIndex==6 || ShopIndex==8) || !CheckItem(Orders[ShopIndex].Action,false))
            return Fail(TEXT("alternate state"));
        if(ArenaAim::HasUtility(P) && (P->Flash>0.f || Salt->LocalShotFrame==GFrameCounter))
            return Fail(TEXT("V produced a local firearm cue"));
        if(ShopIndex==6 && (!Patient.IsValid() || Patient->Health!=100 || P->Health!=100))
            return Fail(TEXT("Chime did not heal both players"));
        if(ShopIndex==8 && FVector::Dist2D(Home,P->GetActorLocation())>10.) return Fail(TEXT("Veil did not return"));
        UE_LOG(LogTemp,Display,TEXT("INVENTORY live kit=%d action=%s primary=1 toggle=1 spent=%d"),
            ShopIndex,Orders[ShopIndex].Action,int32(Salt->bUtilitySpent));
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Pause:
        if(!P->bMenu || P->FrontPage!=3) return Fail(TEXT("pause"));
        Press(EKeys::Down);Go(EStep::Leave);break;
    case EStep::Leave:
        if(P->FrontRow==1){Press(EKeys::Down);break;}
        if(P->FrontRow!=2) return Fail(TEXT("leave"));
        Previous=&S;Press(EKeys::Enter);Go(EStep::Return);break;
    case EStep::Return:
        if(Previous.Get()==&S || !S.bLobbyOpen || !P->bFrontFocus) return;
        if((Last.IsValid() && Last->IsRegistered()) || S.PlayerArray.Num()!=1 || S.Winner>=0 ||
           !S.BotCards.IsEmpty() || !S.Snapshot.IsEmpty() || !S.OrbPositions.IsEmpty()) return Fail(TEXT("old room"));
        if(Inventory){
            if(!Index){
                if(++ShopIndex==UE_ARRAY_COUNT(Orders)){Index=UE_ARRAY_COUNT(Route)-1;ShopIndex=0;}
                Go(EStep::Setup);break;
            }
            UE_LOG(LogTemp,Display,TEXT("INVENTORY passed kits=9 live=18 base=1"));
            Go(EStep::Done);FPlatformMisc::RequestExit(false);break;
        }
        if(SoundRun && !Index && ShopIndex++<2){Go(EStep::Setup);break;}
        if(++Index<UE_ARRAY_COUNT(Route)){Go(EStep::Setup);break;}
        UE_LOG(LogTemp,Display,TEXT("PACK passed rooms=8 forms=11"));
        Go(EStep::Done);
        FPlatformMisc::RequestExit(false);
        break;
    default: break;
    }
}
}
#endif
