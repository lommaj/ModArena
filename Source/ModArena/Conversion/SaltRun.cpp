#include "SaltRun.h"
#include "../ArenaFinisher.h"
#include "UI/ArenaUIStyle.h"
#include "SaltBallistics.h"
#include "../ArenaLagComp.h"
#include "Components/StaticMeshComponent.h"
#include "SaltShopLayout.h"
#include "SaltGrenades.h"
#include "../ArenaGear.h"
#include "../ArenaCatalog.h"
#include "../Saltworks.h"
#include "../SaltClassicMaps.h"
#include "../GoreLab.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "../ArenaPointer.h"
#include "GameFramework/GameSession.h"
#include "Net/UnrealNetwork.h"
#if WITH_EDITOR
#include "UnrealClient.h"
#include "Components/CapsuleComponent.h"
#if WITH_EDITOR
namespace ArenaReactionReel { void ObserveKnife(AArenaRunner* Source,AArenaRunner* Victim,double Range,int32 Value); }
#endif
#endif

ASaltRunMode::ASaltRunMode()
{
    GameStateClass=ASaltRunState::StaticClass();
    PlayerControllerClass=ASaltSeatController::StaticClass();
    HUDClass=ASaltHUD::StaticClass();
    RunnerClass=ASaltRunner::StaticClass();
    Lifecycle={
        { "Lobby",0,{{"StartGame","Buy"}} },
        { "Buy",20,{{"Timeout","Live"},{"RosterLost","Lobby"}} },
        { "Live",80,{{"RoundWon","RoundEnd"},{"Timeout","RoundEnd"},{"RosterLost","Lobby"}} },
        { "RoundEnd",4,{{"Timeout","Buy"},{"MatchWon","Results"},{"RosterLost","Lobby"}} },
        { "Results",0,{} }
    };
}

void ASaltRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASaltRunner,Credits);
    DOREPLIFETIME_CONDITION(ASaltRunner,Armor,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,bHasHelmet,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,bHasDefuseKit,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,bCarriedKit,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,PrimaryKit,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,SidearmKit,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,ActiveSlot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,PreviousSlot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,RoundLedger,COND_OwnerOnly);
    DOREPLIFETIME(ASaltRunner,Kit);
    DOREPLIFETIME(ASaltRunner,Ammo);
    DOREPLIFETIME_CONDITION(ASaltRunner,GrenadeMask,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,GrenadeReadyAt,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,bUtilitySpent,COND_OwnerOnly);
    DOREPLIFETIME(ASaltRunner,bSilentWalk);
    DOREPLIFETIME(ASaltRunner,bSaltCrouched);
    DOREPLIFETIME(ASaltRunner,bSuppressed);
}

void ASaltRunState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASaltRunState,Round);
    DOREPLIFETIME(ASaltRunState,ReconnectUntil);
    DOREPLIFETIME(ASaltRunState,Attacking);
    DOREPLIFETIME(ASaltRunState,Progress);
    DOREPLIFETIME(ASaltRunState,Site);
    DOREPLIFETIME(ASaltRunState,Drops);
    DOREPLIFETIME(ASaltRunState,DefusalNet);
    DOREPLIFETIME(ASaltRunState,HostageNet);
    DOREPLIFETIME(ASaltRunState,RadarBlips);
    DOREPLIFETIME(ASaltRunState,LiveStartedAt);
}

void ASaltRunner::AddLedgerEntry(const FString& Entry)
{
    if(!HasAuthority() || Entry.IsEmpty()) return;
    if(LedgerEntries.Num()>=6) LedgerEntries.RemoveAt(0);
    LedgerEntries.Add(Entry);
    PublishLedger();
}

void ASaltRunner::PublishLedger()
{
    RoundLedger=FString::Join(LedgerEntries,TEXT("   |   "));
    ForceNetUpdate();
}

void ASaltRunner::SaveActiveSlotAmmo()
{
    Ammo.Cancel();
    if(ActiveSlot==0 && PrimaryKit!=INDEX_NONE){
        PrimaryAmmo=Ammo;
    }else if(ActiveSlot==1){
        SidearmAmmo=Ammo;
        if(SidearmKit==0) StowedStarter=SidearmAmmo;
    }
}

bool ASaltRunner::EquipSlot(uint8 NewSlot)
{
    if(NewSlot>2) return false;
    if(NewSlot==0 && PrimaryKit==INDEX_NONE) return false;
    const int32 TargetKit=NewSlot==0?PrimaryKit:NewSlot==1?SidearmKit:SaltShop::Knot;
    if(TargetKit<0 || TargetKit>=ArenaCatalog::SaltSize) return false;
    if(ActiveSlot==NewSlot && Kit==TargetKit) return true;
    SaveActiveSlotAmmo();
    PreviousSlot=ActiveSlot;
    ActiveSlot=NewSlot;
    Kit=TargetKit;
    if(NewSlot==0){
        if(PrimaryAmmo.Kit!=PrimaryKit) PrimaryAmmo.Equip(PrimaryKit);
        Ammo=PrimaryAmmo;
    }else if(NewSlot==1){
        if(SidearmAmmo.Kit!=SidearmKit) SidearmAmmo.Equip(SidearmKit);
        Ammo=SidearmAmmo;
    }else{
        Ammo.Equip(SaltShop::Knot);
    }
    if(HasAuthority()) ForceNetUpdate();
    return true;
}

void ASaltRunner::ServerSelectSlot_Implementation(uint8 NewSlot)
{
    if(!HasAuthority() || Health<=0 || ThrowingGrenade()) return;
    EquipSlot(NewSlot);
}

void ASaltRunner::ServerSetInteract_Implementation(bool bHeld)
{
    if(!HasAuthority()) return;
    bHoldingInteract=bHeld && Health>0;
}

void ASaltRunner::ServerSetStance_Implementation(bool bWalk,bool bCrouch)
{
    if(!HasAuthority()) return;
    bSilentWalk=bWalk && Health>0;
    bSaltCrouched=bCrouch && Health>0;
}

void ASaltRunner::ServerToggleSuppressor_Implementation()
{
    if(!HasAuthority() || Health<=0 || Kit!=SaltShop::M4A1S) return;
    bSuppressed=!bSuppressed;
    ForceNetUpdate();
}

float ASaltRunner::MovementScale() const
{
    float Scale=bSaltCrouched?0.42f:bSilentWalk?0.56f:1.f;
    if(const auto* State=GetWorld()?GetWorld()->GetGameState<ASaltRunState>():nullptr;
       State && State->HostageNet.bEnabled && Scorecard()){
        const int32 Id=Scorecard()->GetPlayerId();
        if(State->HostageNet.Carrier0==Id || State->HostageNet.Carrier1==Id) Scale*=0.80f;
    }
    return Scale;
}

float ASaltRunner::CurrentMoveSpreadRad() const
{
    if(Kit==SaltShop::Knot) return 0.f;
    const auto* Move=GetCharacterMovement();
    if(Move && Move->IsFalling()) return 0.068f;
    const float Speed2D=float(GetVelocity().Size2D());
    if(Speed2D<=25.f) return 0.f;
    if(bSilentWalk && Speed2D<260.f) return 0.004f;
    const float GunFactor=(Kit==SaltShop::Skip || Kit==SaltShop::Fold)?0.45f:1.f;
    return FMath::Clamp((Speed2D-25.f)/580.f,0.f,1.f)*0.032f*GunFactor;
}

bool ASaltRunner::CanBuyNow(const ASaltRunState& State) const
{
    const auto* Card=Scorecard();
    if(!Card || Health<=0 || Card->IsOnlyASpectator() || !FMath::IsWithinInclusive(Card->Team,0,1)) return false;
    if(State.ReconnectUntil>0 || State.bLobbyOpen || State.Winner>=0) return false;
    if(State.Flow.Phase=="Buy" && !State.Flow.Expired(State.GetServerWorldTimeSeconds())) return true;
    if(State.Flow.Phase=="Live" && State.LiveStartedAt>0 &&
       (State.GetServerWorldTimeSeconds()-State.LiveStartedAt)<=double(SaltShop::BuyWindowLiveSec)){
        const int32 Side=Card->Team==State.Attacking?0:1;
        return FVector::Dist2D(GetActorLocation(),SaltMap::Start(State.Layout,Side,0))<=SaltShop::BuyZoneRadiusCm;
    }
    return false;
}

namespace SaltShop
{
static const TCHAR* KitQuote(const ASaltRunner& P,int32 Index,int32& Balance,int32& PaidOut)
{
    PaidOut=0;
    const auto Kits=ArenaCatalog::Rows(TEXT("salt"));
    if(!Kits.IsValidIndex(Index) || IsKnifeKit(Index)) return TEXT("Kit unavailable");
    const bool bPrimary=IsPrimaryKit(Index);
    const int32 Current=bPrimary?P.PrimaryKit:P.SidearmKit;
    if(Current==Index) return TEXT("Already equipped");
    const auto* State=P.GetWorld()->GetGameState<ASaltRunState>();
    if(!P.Scorecard() || !State) return TEXT("Waiting for team");
    if(const auto* Locked=Restriction(Index,P.Scorecard()->Team==State->Attacking)) return Locked;
    // Same-round purchases get a 100% refund when swapped inside the buy window.
    // Carried weapons from earlier rounds have $0 resale (and replacing drops them).
    const int32 Refund=bPrimary?P.PrimaryPaidThisRound:P.SidearmPaidThisRound;
    if(Index==0 && P.SidearmKit!=0 && P.SidearmPaidThisRound==0) return TEXT("No resale on carried pistol");
    const int32 NewCost=DollarCost(Index);
    const int32 Net=NewCost-Refund;
    if(P.Credits<Net) return TEXT("Not enough cash");
    if(P.Credits-Net>MaxCash) return TEXT("Cash limit reached");
    Balance=P.Credits-Net;
    PaidOut=NewCost;
    return nullptr;
}

static const TCHAR* GearQuote(const ASaltRunner& P,EOrderKind Kind,int32& Balance,int32& CostOut)
{
    CostOut=0;
    const auto* State=P.GetWorld()->GetGameState<ASaltRunState>();
    if(!P.Scorecard() || !State) return TEXT("Waiting for team");
    const bool bDefending=P.Scorecard()->Team!=State->Attacking;
    switch(Kind){
    case EOrderKind::Kevlar:
        if(P.Armor>=ArmorCapacity) return TEXT("Armor already full");
        CostOut=ArmorCost;
        break;
    case EOrderKind::VestHelmet:
        if(P.Armor>=ArmorCapacity && P.bHasHelmet) return TEXT("Vest + Helmet equipped");
        CostOut=(P.Armor>=ArmorCapacity && !P.bHasHelmet)?HelmetUpgradeCost:HelmetCost;
        break;
    case EOrderKind::DefuseKit:
        if(!bDefending) return TEXT("Defenders only");
        if(P.bHasDefuseKit) return TEXT("Defuse kit equipped");
        CostOut=DefuseKitCost;
        break;
    case EOrderKind::GrenadeHE:
        if(P.GrenadeMask&1) return TEXT("HE already carried");
        CostOut=HECost;
        break;
    case EOrderKind::GrenadeSmoke:
        if(P.GrenadeMask&2) return TEXT("Smoke already carried");
        CostOut=SmokeCost;
        break;
    case EOrderKind::GrenadeFlash:
        if(P.GrenadeMask&4) return TEXT("Flash already carried");
        CostOut=FlashCost;
        break;
    case EOrderKind::GrenadeMolotov:
        if(P.GrenadeMask&8) return TEXT("Molotov already carried");
        CostOut=MolotovCost;
        break;
    default: return TEXT("Unavailable");
    }
    if(P.Credits<CostOut) return TEXT("Not enough cash");
    Balance=P.Credits-CostOut;
    return nullptr;
}

static const TCHAR* ArmorQuote(const ASaltRunner& P,int32& Balance)
{
    int32 Cost=0;
    return GearQuote(P,EOrderKind::Kevlar,Balance,Cost);
}

static void Reply(ASaltRunner& P,const TCHAR* Message)
{
    if(P.Scorecard() && !P.Scorecard()->IsABot()) P.ShopReply(Message);
}

static ASaltRunMode* OpenShop(ASaltRunner& P,int32 Index,int32 Phase)
{
    auto* Mode=P.GetWorld()->GetAuthGameMode<ASaltRunMode>();
    auto* State=P.GetWorld()->GetGameState<ASaltRunState>();
    if(!Mode || !State || !P.HasAuthority() || !Mode->Players.Contains(&P) || !P.Scorecard()) return nullptr;
    if(Phase!=State->Flow.Serial || !P.CanBuyNow(*State)){
#if WITH_EDITOR
        if(State->Flow.Phase=="Live" && FParse::Param(FCommandLine::Get(),TEXT("ShopProof"))){
            UE_LOG(LogTemp,Display,TEXT("SHOP denied index=%d phase=Live kit=%d credits=%d armor=%d"),Index,P.Kit,P.Credits,P.Armor);
        }
#endif
        Reply(P,TEXT("Shop closed. Buy in spawn during the buy window."));
        return nullptr;
    }
    if(P.Health<=0 || P.Scorecard()->IsOnlyASpectator() || !FMath::IsWithinInclusive(P.Scorecard()->Team,0,1)){
        Reply(P,TEXT("Only active players can buy."));
        return nullptr;
    }
    return Mode;
}
}

void ASaltRunner::ShopReply_Implementation(const FString& Message)
{
    ShopNotice=Message;
    ShopNoticeUntil=GetWorld()->GetTimeSeconds()+2.5;
}

void ASaltRunner::ChooseKit(int32 Index)
{
    SubmitPurchase(uint8(SaltShop::EOrderKind::Weapon),Index);
}

void ASaltRunner::BuyArmor()
{
    SubmitPurchase(uint8(SaltShop::EOrderKind::Kevlar),INDEX_NONE);
}

void ASaltRunner::BuyVestHelmet()
{
    SubmitPurchase(uint8(SaltShop::EOrderKind::VestHelmet),INDEX_NONE);
}

void ASaltRunner::BuyDefuseKit()
{
    SubmitPurchase(uint8(SaltShop::EOrderKind::DefuseKit),INDEX_NONE);
}

void ASaltRunner::BuyGrenade(uint8 Kind)
{
    const SaltShop::EOrderKind Order=Kind==0?SaltShop::EOrderKind::GrenadeHE:
        Kind==1?SaltShop::EOrderKind::GrenadeSmoke:Kind==2?SaltShop::EOrderKind::GrenadeFlash:SaltShop::EOrderKind::GrenadeMolotov;
    SubmitPurchase(uint8(Order),INDEX_NONE);
}

void ASaltRunner::BuyMolotov()
{
    SubmitPurchase(uint8(SaltShop::EOrderKind::GrenadeMolotov),INDEX_NONE);
}

void ASaltRunner::SubmitPurchase(uint8 Kind,int32 Index)
{
    if(const auto* State=GetWorld()->GetGameState<ASaltRunState>()) ServerPurchase(Kind,Index,State->Flow.Serial);
}

void ASaltRunner::ServerOrder_Implementation(int32 Index,bool bArmor,int32 Phase)
{
    ServerPurchase_Implementation(uint8(bArmor?SaltShop::EOrderKind::Kevlar:SaltShop::EOrderKind::Weapon),Index,Phase);
}

void ASaltRunner::ServerPurchase_Implementation(uint8 RawKind,int32 Index,int32 Phase)
{
    using SaltShop::EOrderKind;
    const EOrderKind Kind=static_cast<EOrderKind>(RawKind);
    auto* Mode=SaltShop::OpenShop(*this,Index,Phase);
    if(!Mode) return;
    int32 Balance=0;
    if(Kind!=EOrderKind::Weapon){
        int32 Cost=0;
        if(const TCHAR* Denied=SaltShop::GearQuote(*this,Kind,Balance,Cost)) return SaltShop::Reply(*this,Denied);
        Credits=Balance;
        switch(Kind){
        case EOrderKind::Kevlar:
            Armor=SaltShop::ArmorCapacity;
            Mode->Record(TEXT("salt.armor"),this,Armor);
            break;
        case EOrderKind::VestHelmet:
            Armor=SaltShop::ArmorCapacity;
            bHasHelmet=true;
            Mode->Record(TEXT("salt.helmet"),this,Armor);
            break;
        case EOrderKind::DefuseKit:
            bHasDefuseKit=true;
            Mode->Record(TEXT("salt.defusekit"),this,1);
            break;
        case EOrderKind::GrenadeHE:
            GrenadeMask|=1u;
            Mode->Record(TEXT("salt.grenade"),this,0);
            break;
        case EOrderKind::GrenadeSmoke:
            GrenadeMask|=2u;
            Mode->Record(TEXT("salt.grenade"),this,1);
            break;
        case EOrderKind::GrenadeFlash:
            GrenadeMask|=4u;
            Mode->Record(TEXT("salt.grenade"),this,2);
            break;
        case EOrderKind::GrenadeMolotov:
            GrenadeMask|=8u;
            Mode->Record(TEXT("salt.grenade"),this,3);
            break;
        default: break;
        }
        Mode->Record(TEXT("salt.credits"),this,Credits);
        SaltShop::Reply(*this,TEXT(""));
        ForceNetUpdate();
        return;
    }
    int32 PaidOut=0;
    if(const TCHAR* Denied=SaltShop::KitQuote(*this,Index,Balance,PaidOut)) return SaltShop::Reply(*this,Denied);
    const bool bPrimary=SaltShop::IsPrimaryKit(Index);
    // If replacing a carried primary from a previous round, drop it cleanly on the floor for teammates.
    if(bPrimary && PrimaryKit!=INDEX_NONE && PrimaryPaidThisRound==0 && PrimaryKit!=Index){
        if(auto* State=GetWorld()->GetGameState<ASaltRunState>()){
            EquipSlot(0);
            State->Publish(*this);
        }
    }
    Credits=Balance;
    SaveActiveSlotAmmo();
    if(bPrimary){
        if(ActiveSlot!=0) PreviousSlot=ActiveSlot;
        PrimaryKit=Index;
        PrimaryPaidThisRound=PaidOut;
        PrimaryAmmo.Equip(Index);
        ActiveSlot=0;
        Kit=Index;
        Ammo=PrimaryAmmo;
    }else{
        if(ActiveSlot!=1) PreviousSlot=ActiveSlot;
        SidearmKit=Index;
        SidearmPaidThisRound=PaidOut;
        SidearmAmmo.Equip(Index);
        if(SidearmKit==0) StowedStarter=SidearmAmmo;
        ActiveSlot=1;
        Kit=Index;
        Ammo=SidearmAmmo;
    }
    bCarriedKit=(PrimaryKit!=INDEX_NONE) || (SidearmKit!=0);
    Mode->Record(TEXT("salt.kit"),this,Kit);
    Mode->Record(TEXT("salt.credits"),this,Credits);
    if(Mode->Match->bHumansOnly && GetNetMode()==NM_DedicatedServer)
        UE_LOG(LogTemp,Display,TEXT("SALT trade id=%d kit=%d credits=%d"),Scorecard()->GetPlayerId(),Kit,Credits);
    SaltShop::Reply(*this,TEXT(""));
    ForceNetUpdate();
}

int32 ASaltRunner::AbsorbArmor(int32 Damage,bool bHeadshot)
{
    if(!HasAuthority() || Damage<=0 || Armor<=0 || Health<=0) return Damage;
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    if(!Mode || !Mode->AllowContact(this) || Mode->Match->Winner>=0) return Damage;
    // CS-style helmet rule: headshots bypass unhelmeted Kevlar completely.
    if(bHeadshot && !bHasHelmet) return Damage;
    const int32 Share=FMath::CeilToInt(Damage*0.5f);
    const int32 Used=FMath::Min(Share,Armor);
    Armor-=Used;
    Mode->Record(TEXT("impact.armor"),this,Used);
    ForceNetUpdate();
    return Damage-Used;
}

namespace SaltShop
{
static const FKey& CardKey(int32 Card)
{
    static const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
        EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
    static_assert(UE_ARRAY_COUNT(Keys)==10);
    return Keys[Card];
}

static bool Active(const ASaltRunner& Player)
{
    const auto* Card=Player.Scorecard();
    return Card && Player.Health>0 && !Card->IsOnlyASpectator() && FMath::IsWithinInclusive(Card->Team,0,1);
}
}

void ASaltRunner::CloseShopCursor(APlayerController& PC)
{
    if(!bShopCursor) return;
    bShopCursor=false;
    HoveredCard=INDEX_NONE;
    // A newly opened pause menu, lobby or results screen owns its own focus.
    if(bMenu || bFrontFocus || bResultsFocus || bFrontTravel) return;
    if(auto* ArenaPC=Cast<AArenaPlayerController>(&PC)) ArenaPC->SetInputLayer(EArenaInputLayer::Gameplay);
    PC.bShowMouseCursor=false;
    PC.SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
}

bool ASaltRunner::ConsumePlayInput(APlayerController* PC,AArenaState* Base)
{
    auto* State=Cast<ASaltRunState>(Base);
    if(!State) return false;
    auto Held=[&]{
        return PC->IsInputKeyDown(EKeys::LeftMouseButton) ||
            PC->IsInputKeyDown(Bindings.Key(EKeys::LeftMouseButton)) ||
            PC->IsInputKeyDown(Bindings.Key(EKeys::RightMouseButton));
    };
    const bool bInBuyWindow=CanBuyNow(*State);
    if(!bInBuyWindow){
        bBuyMenuOpen=false;
        const bool Closing=bShopCursor;
        if(Closing || bWaitForShopRelease) bWaitForShopRelease=Held();
        CloseShopCursor(*PC);
        return Closing || bWaitForShopRelease || State->ReconnectUntil>0;
    }
    // Auto-open the buy menu once at the start of each Buy round.
    if(State->Flow.Phase=="Buy" && State->Flow.Serial!=LastBuySerial){
        LastBuySerial=State->Flow.Serial;
        bBuyMenuOpen=true;
        SelectedCard=0;
    }else if(State->Flow.Phase=="Live" && bBuyMenuOpen && LastBuySerial!=State->Flow.Serial){
        // When transitioning from Buy -> Live, close the auto-opened menu so players aren't
        // stuck with a cursor at round start; they can still press [B] anytime inside the 15s buy zone.
        LastBuySerial=State->Flow.Serial;
        bBuyMenuOpen=false;
    }
    if(ArenaPointer::Standings(PC,Bindings.Key(EKeys::Tab))) return true;
    const bool bToggleBuy=PC->WasInputKeyJustPressed(EKeys::B);
    if(!bBuyMenuOpen){
        const bool Closing=bShopCursor;
        if(Closing || bWaitForShopRelease) bWaitForShopRelease=Held();
        CloseShopCursor(*PC);
        if(bToggleBuy){
            bBuyMenuOpen=true;
            SelectedCard=FMath::Clamp(SelectedCard,0,SaltShop::FLayout::CloseCard);
            return true;
        }
        return Closing || bWaitForShopRelease;
    }
    const bool Opening=!bShopCursor;
    if(Opening){
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        bShopCursor=true;
    }
    bWaitForShopRelease=Held();
    if(bToggleBuy || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::RightMouseButton)){
        bBuyMenuOpen=false;
        CloseShopCursor(*PC);
        return true;
    }
    HoveredCard=INDEX_NONE;

    int32 W=0,H=0;
    float X=0,Y=0;
    PC->GetViewportSize(W,H);
    bool Pointer=PC->GetMousePosition(X,Y);
#if WITH_EDITOR
    if(TestShopPointer.IsSet()){
        if(W<=0 || H<=0){W=1440;H=810;}
        X=TestShopPointer->X; Y=TestShopPointer->Y;
        Pointer=true;
    }
#endif
    const SaltShop::FLayout Layout(W>0?W:1440,H>0?H:810,SettingsTimer>0,bListingMissing || !State->Notice.IsEmpty());
    if(Pointer){
        HoveredCard=Layout.Hit(FVector2D(X,Y));
        if(HoveredCard!=INDEX_NONE) SelectedCard=HoveredCard;
    }
    // Left/Right/Up/Down + WASD + Gamepad D-Pad navigation across the 14 cards + Close button.
    const int32 Total=SaltShop::FLayout::TotalCells;
    const int32 Cols=FMath::Max(1,Layout.Columns);
    if(PC->WasInputKeyJustPressed(EKeys::Left) || PC->WasInputKeyJustPressed(EKeys::A) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))
        SelectedCard=(SelectedCard+Total-1)%Total;
    else if(PC->WasInputKeyJustPressed(EKeys::Right) || PC->WasInputKeyJustPressed(EKeys::D) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right))
        SelectedCard=(SelectedCard+1)%Total;
    else if(PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::W) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up))
        SelectedCard=(SelectedCard+Total-Cols)%Total;
    else if(PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::S) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down))
        SelectedCard=(SelectedCard+Cols)%Total;

    int32 Order=INDEX_NONE;
    if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        if(!Opening) Order=HoveredCard;
    }else if(PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)){
        Order=SelectedCard;
    }else{
        for(int32 I=0;I<10;++I){
            if(PC->WasInputKeyJustPressed(Bindings.Key(SaltShop::CardKey(I)))){Order=I; break;}
        }
    }
    if(Order==SaltShop::FLayout::CloseCard){
        bBuyMenuOpen=false;
        CloseShopCursor(*PC);
        return true;
    }
    // Pro Arsenal quick-buy shortcuts while buy menu is open: M=M4A1-S, X=Deagle, V=Molotov.
    if(Order==INDEX_NONE){
        const bool bKeepOpen=PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        if(PC->WasInputKeyJustPressed(EKeys::M)){
            int32 Bal=0,Paid=0;
            const bool bOk=SaltShop::KitQuote(*this,SaltShop::M4A1S,Bal,Paid)==nullptr;
            ChooseKit(SaltShop::M4A1S);
            if(bOk && !bKeepOpen){ bBuyMenuOpen=false; CloseShopCursor(*PC); }
            return true;
        }
        if(PC->WasInputKeyJustPressed(EKeys::X)){
            int32 Bal=0,Paid=0;
            const bool bOk=SaltShop::KitQuote(*this,SaltShop::Deagle,Bal,Paid)==nullptr;
            ChooseKit(SaltShop::Deagle);
            if(bOk && !bKeepOpen){ bBuyMenuOpen=false; CloseShopCursor(*PC); }
            return true;
        }
        if(PC->WasInputKeyJustPressed(EKeys::V)){
            int32 Bal=0,Cost=0;
            const bool bOk=SaltShop::GearQuote(*this,SaltShop::EOrderKind::GrenadeMolotov,Bal,Cost)==nullptr;
            BuyMolotov();
            if(bOk && !bKeepOpen){ bBuyMenuOpen=false; CloseShopCursor(*PC); }
            return true;
        }
    }
    if(Order>=0 && Order<SaltShop::FLayout::Count){
        const bool bKeepOpen=PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        int32 Bal=0,Extra=0;
        const auto Kind=SaltShop::KindForCard(Order);
        const bool bValid=(Kind==SaltShop::EOrderKind::Weapon)
            ?(SaltShop::KitQuote(*this,SaltShop::ItemForCard(Order),Bal,Extra)==nullptr)
            :(SaltShop::GearQuote(*this,Kind,Bal,Extra)==nullptr);
        SubmitPurchase(uint8(Kind),Kind==SaltShop::EOrderKind::Weapon?SaltShop::ItemForCard(Order):INDEX_NONE);
        // Auto-close the buy menu on a valid purchase so player immediately returns to action!
        if(bValid && !bKeepOpen){
            bBuyMenuOpen=false;
            CloseShopCursor(*PC);
        }
    }
    return true;
}

bool ASaltRunner::CanFollowSalt(const AArenaRunner* Target,const AArenaState* State) const
{
    if(!IsValid(State) || !IsValid(Target) || Target==this || !Target->IsA<ASaltRunner>() ||
       Target->IsActorBeingDestroyed() || Target->GetWorld()!=GetWorld() || State!=GetWorld()->GetGameState<AArenaState>() ||
       State->Playlist!="SALTRUN" || State->bLobbyOpen || State->Winner>=0 || !State->Ready ||
       (State->Flow.Phase!="Live" && State->Flow.Phase!="RoundEnd") || Health>0 || Target->Health<=0) return false;
    // PlayerState, pawn and team can arrive or disappear in different frames.
    // Never infer team permission from two default (-1) values or a stale card.
    auto* Viewer=Scorecard();
    auto* Mate=Target->Scorecard();
    return IsValid(Viewer) && IsValid(Mate) && Viewer!=Mate && Viewer->GetPawn()==this && Mate->GetPawn()==Target &&
        FMath::IsWithinInclusive(Viewer->Team,0,1) && Viewer->Team==Mate->Team &&
        !Viewer->IsInactive() && !Mate->IsInactive() && !Viewer->IsOnlyASpectator() && !Mate->IsOnlyASpectator() &&
        State->PlayerArray.Contains(Viewer) && State->PlayerArray.Contains(Mate);
}

uint8 ASaltRunner::AvailableGrenade(bool Cycle) const
{
    // After a throw the HUD already selects the next available type.
    // Cycle from that visible type even before the old selection is refreshed.
    const uint8 Start=Cycle?AvailableGrenade(false):SelectedGrenade;
    for(int32 I=0;I<4;++I){
        const uint8 Kind=(Start+int32(Cycle)+I)%4;
        if(GrenadeMask & (1<<Kind)) return Kind;
    }
    return 4;
}

void ASaltRunner::StartBladeThrust()
{
    Flash=0.f;
    BladeStartedAt=GetWorld()->GetTimeSeconds();
}

void ASaltRunner::Tick(float Dt)
{
    if(!HasAuthority() && Ammo.Reloading()){
        if(const auto* Board=GetWorld()->GetGameState<ASaltRunState>())
            Ammo.ObserveReload(GetWorld()->GetTimeSeconds(),Board->GetServerWorldTimeSeconds());
    }
    if(HasAuthority() && (Ammo.Reloading() || (Ammo.Loaded==0 && Ammo.CanReload()))){
        const auto* Board=GetWorld()->GetGameState<ASaltRunState>();
        if(!Board || !CanHandleAmmo(*Board)){
            if(Ammo.Reloading()){
                Ammo.Cancel();
                ForceNetUpdate();
            }
        }else if(Ammo.Advance(Board->GetServerWorldTimeSeconds())) ForceNetUpdate();
    }
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    // Ownership and view changes can arrive separately from the core update.
    if(bHasDefuseKit || DefuseKitSite.IsSet()) UpdateDefuseKit(State);
#if !UE_BUILD_SHIPPING
    if(State && State->Ready && PC && PC->IsLocalController() && GetNetMode()==NM_Client && FParse::Param(FCommandLine::Get(),TEXT("NetProof")) &&
       FParse::Param(FCommandLine::Get(),TEXT("SaltReloadProof"))) ObserveReloadProof(State,Dt);
#endif
    if(!PC || !PC->IsLocalController()) return;
    UpdateReloadSound(State);
    if(!State || State->bLobbyOpen || bMenu || bFrontTravel || State->Winner>=0 || !bBuyMenuOpen || !CanBuyNow(*State))
        CloseShopCursor(*PC);
#if WITH_EDITOR
    if(State && FParse::Param(FCommandLine::Get(),TEXT("SaltShopPointer"))) CheckShopPointer(*State,*PC,Dt);
#endif
    if(!State || State->bLobbyOpen || bMenu){
        // Honor a disconnect or a lost permission even while the menu is up.
        auto* Prior=Cast<AArenaRunner>(PC->GetViewTarget());
        if(Prior && Prior!=this && !CanFollowSalt(Prior,State)) PC->SetViewTarget(this);
        return;
    }
    // Edge-replicate held Interact key (E) for Defusal / Hostage Rescue.
    const bool bWantInteract=(State->DefusalNet.bEnabled || State->HostageNet.bEnabled) && State->Flow.Phase=="Live" && Health>0 &&
        !bBuyMenuOpen && PC->IsInputKeyDown(Bindings.Key(EKeys::E));
    if(bWantInteract!=bLastSentInteract){
        bLastSentInteract=bWantInteract;
        ServerSetInteract(bWantInteract);
    }
    // Edge-replicate CS silent walk (Shift) and crouch (Ctrl).
    const bool bWantWalk=Health>0 && !bBuyMenuOpen && State->Flow.Phase=="Live" && PC->IsInputKeyDown(EKeys::LeftShift);
    const bool bWantCrouch=Health>0 && !bBuyMenuOpen && State->Flow.Phase=="Live" && PC->IsInputKeyDown(EKeys::LeftControl);
    if(bWantWalk!=bLastSentWalk || bWantCrouch!=bLastSentCrouch){
        bLastSentWalk=bWantWalk;
        bLastSentCrouch=bWantCrouch;
        bSilentWalk=bWantWalk;
        bSaltCrouched=bWantCrouch;
        ServerSetStance(bWantWalk,bWantCrouch);
    }
    if(!bBuyMenuOpen && State->ReconnectUntil<=0 && State->Winner<0 && !bFrontTravel &&
       !bWaitForShopRelease && !PC->IsInputKeyDown(Bindings.Key(EKeys::Tab))){
        if((State->Flow.Phase=="Live" || State->Flow.Phase=="Buy") && Health>0){
            if(PC->WasInputKeyJustPressed(Bindings.Key(EKeys::G))) ServerTransfer(0,State->Flow.Serial);
            else if(PC->WasInputKeyJustPressed(Bindings.Key(EKeys::E))){
                if(const auto* D=State->Nearest(*this)) ServerTransfer(D->Id,State->Flow.Serial);
                else if(!State->DefusalNet.bEnabled) ShopReply(TEXT("No item within reach"));
            }
        }
        if(!CanBuyNow(*State)){
            for(int32 I=0;I<10;++I){
                if(PC->WasInputKeyJustPressed(Bindings.Key(SaltShop::CardKey(I)))){
                    ShopReply(TEXT("Shop closed. Buy in spawn during the buy window.")); break;
                }
            }
        }
    }
    AArenaRunner* Focus=this;
    if(Health<=0 && Scorecard()){
        TArray<AArenaRunner*,TInlineAllocator<8>> Mates;
        for(auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            auto* Mate=Card?Cast<AArenaRunner>(Card->GetPawn()):nullptr;
            if(CanFollowSalt(Mate,State)) Mates.Add(Mate);
        }
        if(!Mates.IsEmpty()){
            if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) ++SpectateIndex;
            else if(PC->WasInputKeyJustPressed(EKeys::RightMouseButton)) SpectateIndex+=Mates.Num()-1;
            if(PC->WasInputKeyJustPressed(EKeys::SpaceBar)) bSpectateThirdPerson=!bSpectateThirdPerson;
            SpectateIndex=SpectateIndex%Mates.Num();
            Focus=Mates[SpectateIndex];
        }
    }else{
        bSpectateThirdPerson=false;
    }
    if(PC->GetViewTarget()!=Focus) PC->SetViewTarget(Focus);
    if(GetNetMode()==NM_Client && FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && Scorecard()){
#if WITH_EDITOR
        // NetProof bypasses the normal local input and first-person presentation path.
        const bool CheckGear=FParse::Param(FCommandLine::Get(),TEXT("SpectatorGear"));
        if(CheckGear) UpdateViewModel(State,Dt);
        const bool Inspect=(Health<=0 && !bProofAck && (State->Notice=="salt-watch" || State->Notice=="salt-return")) ||
            (Health>0 && bProofAck && State->Notice=="salt-resume");
        if(CheckGear && Inspect){
            if(Health<=0 && (!bHiddenForFall || GetCapsuleComponent()->IsCollisionEnabled())) return;
            if(Health>0 && (bHiddenForFall || FallRig || !GetCapsuleComponent()->IsCollisionEnabled())) return;
            if(State->Notice=="salt-watch" && (!FallRig || !FallRig->Fallen)) return;
            if(State->Notice=="salt-return" && (FallRig || FallExpires!=0)) return;
            if(!VerifySpectatorGear(Focus,State)) return;
            UE_LOG(LogTemp,Display,TEXT("SESSION salt body %s hidden=%d collision=%d rig=%d"),
                *State->Notice,int32(bHiddenForFall),int32(GetCapsuleComponent()->IsCollisionEnabled()),int32(FallRig!=nullptr));
        }
        if(CheckGear && State->Notice=="salt-leave" && Health<=0 && bProofAck){
            if(FallRig || State->GetServerWorldTimeSeconds()<FallExpires || !bHiddenForFall || !FallExpires) return;
            UE_LOG(LogTemp,Display,TEXT("SESSION salt body expired before departure"));
        }
#endif
        const bool Replacement=FParse::Param(FCommandLine::Get(),TEXT("ReturnProof"));
        if(State->Notice=="salt-watch" && Health<=0 && PC->GetViewTarget()!=this && !bProofAck){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt spectating teammate"));
            ServerProofAck(); bProofAck=true;
        }
        if(State->Notice=="salt-leave" && Health<=0 && !Replacement){
            UE_LOG(LogTemp,Display,TEXT("SESSION handoff leaving"));
            PC->ConsoleCommand(TEXT("quit"));
        }
        if(State->Notice=="salt-return" && Replacement && !bProofAck && Health<=0 &&
            PC->GetViewTarget()!=this && Credits==4 && Kit==0 && !Scorecard()->Frags){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt replacement spectating"));
            ServerProofAck(); bProofAck=true;
        }
        if(State->Notice=="salt-resume" && Replacement && bProofAck && Health==100 && Credits==4 &&
           State->Round==2 && Kit==0 && PC->GetViewTarget()==this){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt player camera restored"));
            ServerProofAck(); bProofAck=false;
        }
    }
}

int32 ASaltRunMode::DefaultSwitches() const
{
    return UGameplayStatics::ParseOption(OptionsString,TEXT("Arena"))==TEXT("DustII")
        ? FArenaRules::Penetration : Super::DefaultSwitches();
}

void ASaltRunMode::ConfigureMatch()
{
    if(GameSession && UsesReservedSeats()){
        // Login checks this again after simultaneous PreLogin requests.
        if(GameSession->MaxPlayers<=0 || GameSession->MaxPlayers>2) GameSession->MaxPlayers=2;
    }
    const FString ReqArena=UGameplayStatics::ParseOption(OptionsString,TEXT("Arena"));
    Match->Layout=SaltMap::IsSaltLayout(ReqArena)?ReqArena:TEXT("Saltworks");
    Match->Playlist=TEXT("SALTRUN");
    Match->FreeRun=false;
    bHostageRules=SaltMap::IsHostageMap(Match->Layout) || UGameplayStatics::ParseOption(OptionsString,TEXT("Objective")).Equals(TEXT("Hostage"),ESearchCase::IgnoreCase);
    bDefusalRules=!bHostageRules && (UGameplayStatics::GetIntOption(OptionsString,TEXT("Defusal"),0)!=0 || Match->Layout!=TEXT("Saltworks"));
    Match->Rules.Speed*=.73f;
    // Support short (2), overtime (3), MR6 (7), and MR12 (13) series targets.
    const FString TargetOpt=UGameplayStatics::ParseOption(OptionsString,TEXT("Target"));
    Match->Rules.Goal=TargetOpt==TEXT("13")?13:TargetOpt==TEXT("7")?7:TargetOpt==TEXT("3")?3:2;
    Match->Warmup=0; // The lobby and buy phases replace the stock countdown.
}

bool ASaltRunMode::UseAlternateStart(AArenaRunner* Player,FVector& Location) const
{
    if(!Player->Scorecard()) return false;
    const int32 Side=Player->Scorecard()->Team==Board()->Attacking?0:1;
    Location=SaltMap::Start(Match->Layout,Side,Player->Slot/2);
    return true;
}

bool ASaltRunMode::AllowContact(AArenaRunner* Player) const
{
    return !Match->bLobbyOpen && !ReservedSeat && Board()->Flow.Phase=="Live" && !Board()->Flow.Expired(Board()->GetServerWorldTimeSeconds());
}

int32 ASaltRunMode::FilterDamage(AArenaRunner* Player,int32 Damage)
{
    return FilterDamageHit(Player,Damage,false);
}

int32 ASaltRunMode::FilterDamageHit(AArenaRunner* Player,int32 Damage,bool bHeadshot)
{
    auto* Salt=Cast<ASaltRunner>(Player);
    return Salt?Salt->AbsorbArmor(Damage,bHeadshot):Damage;
}

void ASaltRunMode::OnElimination(AArenaRunner* Killer,AArenaRunner* Victim)
{
    auto* SaltKiller=Cast<ASaltRunner>(Killer);
    if(!SaltKiller || !Victim || SaltKiller==Victim || !SaltKiller->Scorecard()) return;
    const int32 Reward=SaltShop::KillReward(SaltKiller->Kit);
    SaltKiller->Credits=FMath::Min(SaltShop::MaxCash,SaltKiller->Credits+Reward);
    const FString WeaponName=ArenaCatalog::View(Match,0,SaltKiller->Kit).Name().ToString();
    SaltKiller->AddLedgerEntry(FString::Printf(TEXT("+$%d Kill (%s)"),Reward,*WeaponName));
    Record(TEXT("salt.credits"),SaltKiller,SaltKiller->Credits);
}

void ASaltRunMode::SyncDefusalNet()
{
    auto* State=Board();
    if(!State) return;
    auto& N=State->DefusalNet;
    N.bEnabled=bDefusalRules;
    N.Phase=uint8(Defusal.Phase);
    N.Outcome=uint8(Defusal.Outcome);
    N.CarrierId=Defusal.CarrierId;
    N.DefuserId=Defusal.DefuserId;
    N.PlantedSite=Defusal.PlantedSite;
    N.ProgressPct=Defusal.ProgressPercent();
    N.FuseRemaining=Defusal.FuseRemaining;
    N.CoreLocation=Defusal.CoreLocation;
    State->OnRep_DefusalNet();
    State->ForceNetUpdate();
}

void ASaltRunMode::SyncHostageNet()
{
    auto* State=Board();
    if(!State) return;
    auto& H=State->HostageNet;
    H.bEnabled=bHostageRules;
    H.Pos0=HostagePos[0];
    H.Pos1=HostagePos[1];
    H.Carrier0=HostageCarrier[0];
    H.Carrier1=HostageCarrier[1];
    H.bRescued0=HostageRescued[0];
    H.bRescued1=HostageRescued[1];
    H.RescueZone=SaltMap::RescueZone(Match->Layout);
    State->ForceNetUpdate();
}

void ASaltRunMode::UpdateRadar(float Dt)
{
    RadarTickAccum+=Dt;
    if(RadarTickAccum<0.12f) return;
    RadarTickAccum=0.f;
    auto* State=Board();
    if(!State) return;
    const double Now=GetWorld()->GetTimeSeconds();
    TArray<FSaltRadarBlip> Blips;
    for(const auto& P:Players){
        auto* Salt=Cast<ASaltRunner>(P.Get());
        if(!Salt || Salt->Health<=0 || !Salt->Scorecard()) continue;
        const int32 Team=Salt->Scorecard()->Team;
        if(Team!=0 && Team!=1) continue;
        const bool bFiring=(Now-Salt->LastUnsuppressedShotAt)<=1.4;
        // Include every alive player as a blip; client HUD filters enemy visibility by bFiring or LOS-spotted.
        bool bSpotted=bFiring;
        if(!bSpotted){
            const FVector TargetEye=Salt->GetActorLocation()+FVector(0,0,50);
            for(const auto& Other:Players){
                if(!Other || Other==P || Other->Health<=0 || !Other->Scorecard() || Other->Scorecard()->Team==Team) continue;
                const FVector Eye=Other->GetActorLocation()+FVector(0,0,60);
                if(ASaltGrenade::Obscures(GetWorld(),Eye,TargetEye)) continue;
                FHitResult Hit;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(SaltRadarLOS),false,Other.Get());
                if(!GetWorld()->LineTraceSingleByChannel(Hit,Eye,TargetEye,ECC_Visibility,Q) || Hit.GetActor()==P.Get()){
                    bSpotted=true;
                    break;
                }
            }
        }
        // Always include allies (bFiring=false) and spotted/firing enemies.
        Blips.Add({Salt->GetActorLocation(),uint8(Team),bSpotted});
    }
    State->RadarBlips=MoveTemp(Blips);
}

void ASaltRunMode::ResetModeEffects(AArenaRunner* Player,bool Spawning)
{
    // Buy and Live both reposition living pawns. Only elimination discards
    // their equipment. The lobby starts a completely new economy below.
    if(Spawning) return;
    if(auto* Salt=Cast<ASaltRunner>(Player)){
        if(bDefusalRules && Salt->Health<=0 && Salt->Scorecard()){
            FVector Rest=Salt->GetActorLocation();
            FHitResult Below;      // killed in the air or on a ladder: the bomb comes to rest on the floor
            FCollisionQueryParams Ground(SCENE_QUERY_STAT(SaltBombRest),false,Salt);
            if(SaltMap::Stacked(Match->Layout) && GetWorld()->LineTraceSingleByChannel(Below,Rest,Rest-FVector(0,0,900),ECC_WorldStatic,Ground)) Rest.Z=Below.ImpactPoint.Z+88.;
            if(Defusal.DropCore(Salt->Scorecard()->GetPlayerId(),Rest)) SyncDefusalNet();
        }
        if(Salt->Health<=0 && Salt->bPlayedRound && AllowContact(Salt)){
            if(Salt->PrimaryKit!=INDEX_NONE){
                Salt->EquipSlot(0);
                Board()->Publish(*Salt);
            }else if(Salt->SidearmKit!=0){
                Salt->EquipSlot(1);
                Board()->Publish(*Salt);
            }
        }
        Salt->PrimaryKit=INDEX_NONE;
        Salt->SidearmKit=0;
        Salt->ActiveSlot=1;
        Salt->PreviousSlot=1;
        Salt->PrimaryPaidThisRound=0;
        Salt->SidearmPaidThisRound=0;
        Salt->Kit=0;
        Salt->Ammo.Equip(0);
        Salt->PrimaryAmmo={};
        Salt->SidearmAmmo.Equip(0);
        Salt->StowedStarter.Equip(0);
        Salt->GrenadeMask=0;
        Salt->bUtilitySpent=false;
        Salt->bHoldingInteract=false;
        Salt->Armor=0;
        Salt->bHasHelmet=false;
        Salt->bHasDefuseKit=false;
        Salt->bCarriedKit=false;
        Salt->ForceNetUpdate();
    }
}

// CS 1.6-calibrated material-aware wallbang penetration for Modern Strike maps.
// Solid brick / masonry (SaltMat_Brick) is always impenetrable. Penetrable
// materials (wood, drywall, thin sheet metal, thin sandstone, or legacy
// CoverTag) reverse-trace the struck volume and scale effective penetration
// depth by surface density before continuing the ray.
// Multi-layer chaining (up to 3 layers) is enabled for Wood CrateShell /
// GateBoard, Drywall partitions, and thin Metal sheets.
float SaltBallistics::PassCover(UWorld* World,ACharacter* Shooter,FVector Start,FVector End,
                           int32 Depth,FHitResult& Hit)
{
    if(Depth<=0) return 1.f;
    const FVector Ray=(End-Start).GetSafeNormal();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltCover),false,Shooter);
    double Spent=0;
    float Scale=1.f;
    constexpr int32 MaxLayers=3;
    for(int32 Layer=0;Layer<MaxLayers;++Layer){
        auto* Cover=Hit.GetComponent();
        if(!Cover || Hit.bStartPenetrating || Cover->ComponentHasTag(MatBrick)) break;
        const bool Wood=Cover->ComponentHasTag(MatWood);
        const bool Drywall=Cover->ComponentHasTag(MatDrywall);
        const bool Metal=Cover->ComponentHasTag(MatMetal);
        const bool Sandstone=Cover->ComponentHasTag(MatSandstone);
        const bool Shell=Wood && Cover->ComponentHasTag(CrateShell);
        const bool Panel=Shell || (Wood && Cover->ComponentHasTag(GateBoard));
        const bool CanChain=Panel || Drywall || Metal;
        if(Layer && !CanChain) break;
        double Density=1.;
        float LayerDmgMult=0.f; // 0 = legacy CoverTag depth-scaled formula
        if(Wood){ Density=.45; LayerDmgMult=.60f; }
        else if(Drywall){ Density=.55; LayerDmgMult=.50f; }
        else if(Metal){ Density=11.0; LayerDmgMult=.20f; } // ~15cm max for Wave/M4A1S (Depth=165)
        else if(Sandstone){ Density=1.10; LayerDmgMult=.50f; }
        else if(!Cover->ComponentHasTag(CoverTag)) break;
        FHitResult Exit;
        if(!Cover->LineTraceComponent(Exit,End,Start,Query) || Exit.bStartPenetrating) break;
        const double Distance=FVector::DotProduct(Exit.ImpactPoint-Hit.ImpactPoint,Ray);
        if(Distance<=.1 || FVector::DotProduct(Ray,Exit.ImpactNormal)<=0) break;
        // Two 7 cm skins for crates. Allow extra travel at oblique incidence,
        // capped for grazes. Gates have one solid 20 cm leaf.
        double Path=Distance;
        if(Shell){
            auto Skin=[&](FVector N){return 7./FMath::Max(.5,FMath::Abs(Ray.Dot(N)));};
            Path=FMath::Min(Path,Skin(Hit.ImpactNormal)+Skin(Exit.ImpactNormal));
        }else if(Panel) Path=FMath::Min(Path,40.);
        Spent+=Path*Density;
        if(Spent>Depth) break;
        Query.AddIgnoredComponent(Cover);
        FHitResult Next;
        if(auto* Mode=World->GetAuthGameMode<AArenaMode>())
            FArenaLagComp::Trace(World,Mode->Players,Mode->LagComp.Get(),Start,End,Shooter,Next,Query);
        else{
            World->LineTraceSingleByChannel(Next,Start,End,ECC_Visibility,Query);
            FArenaLagComp::RefineRunnerHit(Start,End,Shooter,Next);
        }
        Hit=Next;
        Scale=LayerDmgMult>0.f ? (Scale*LayerDmgMult) : (.85f-.5f*float(Spent/Depth));
        if(!CanChain || !Hit.bBlockingHit) break;
    }
    return Scale;
}

bool ASaltRunMode::PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim)
{
    auto* P=Cast<ASaltRunner>(Player);
    if(!P || !P->Scorecard()) return false;
    const int32 Kit=P->Kit;
    // Modern Strike uses RMB exclusively for toggle ADS and V for Chime/Veil utilities.
    // Reject any direct or forged Heavy/Alternate attack RPC on non-utility kits.
    if(Alternate && Kit!=SaltShop::Chime && Kit!=SaltShop::Veil){
        return true;
    }
    if(Kit<0 || Kit>=ArenaCatalog::SaltSize) return true;
    const auto& Item=ArenaCatalog::View(Match,0,Kit);
    auto* Art=Match->FindComponentByClass<UArenaGearPool>();
    if(Alternate && (Kit==SaltShop::Chime || Kit==SaltShop::Veil)){
        if(P->bUtilitySpent){
            SaltShop::Reply(*P,TEXT("Utility spent until next round"));
            return true;
        }
        if(Kit==SaltShop::Chime){
            int32 Total=0;
            for(auto& Other:Players){
                if(!Other || !Other->Scorecard() || Other->Health<=0 || Other->Health>=100 ||
                   Other->Scorecard()->Team!=P->Scorecard()->Team ||
                   FVector::DistSquared(Other->GetActorLocation(),P->GetActorLocation())>FMath::Square(SaltShop::Radius)) continue;
                const int32 Restored=FMath::Min(SaltShop::Restore,100-Other->Health);
                Other->Health+=Restored;
                Other->ForceNetUpdate();
                Total+=Restored;
                Record(TEXT("salt.restore"),Other,Restored);
                if(Art) Art->PresentPulse(P,Start,Other->GetActorLocation(),FVector::UpVector,true);
            }
            if(!Total){
                SaltShop::Reply(*P,SaltShop::NoPatient);
                return true;
            }
            SaltShop::Reply(*P,TEXT("Squad healed"));
        }else{
            FVector Home;
            if(!UseAlternateStart(P,Home) || !P->TeleportTo(Home,P->GetActorRotation())){
                SaltShop::Reply(*P,SaltShop::RecallBlocked);
                return true;
            }
            P->GetCharacterMovement()->StopMovementImmediately();
            Record(TEXT("salt.return"),P,1);
            if(Art) Art->PresentPulse(P,Start,Start+FVector(0,0,120),FVector::UpVector,true);
            SaltShop::Reply(*P,TEXT("Returned to spawn"));
        }
        if(Art) Art->PresentAction(Start,P->Scorecard()->GetPlayerId(),Kit,true);
        P->bUtilitySpent=true;
        P->ForceNetUpdate();
        P->Feedback(5);
        return true;
    }
    if(Art) Art->PresentAction(Start,P->Scorecard()->GetPlayerId(),Kit,Alternate);
    const bool Blade=Kit==SaltShop::Knot;
    if(!Blade){
        const bool bSuppressedShot=(Kit==SaltShop::M4A1S && P->bSuppressed);
        if(!bSuppressedShot) P->LastUnsuppressedShotAt=GetWorld()->GetTimeSeconds();
        const float CrouchScale=(P->bSaltCrouched && P->GetVelocity().Size2D()<=25.)?0.72f:1.f;
        const FVector BaseAim=Aim.GetSafeNormal();
        Aim=P->Spray.Fire(Aim,GetWorld()->GetTimeSeconds(),Kit,Match->Flow.Serial);
        if(CrouchScale<1.f) Aim=FMath::Lerp(BaseAim,Aim.GetSafeNormal(),CrouchScale).GetSafeNormal();
        const float MoveSpread=P->CurrentMoveSpreadRad();
        if(MoveSpread>0.001f){
            const double JitterSeed=double(FMath::RoundToInt(Match->Elapsed*1000.f))+double(P->Scorecard()->GetPlayerId())*13.7;
            const double Angle=FMath::Fmod(JitterSeed*2.399963,UE_TWO_PI);
            const FRotationMatrix Basis(Aim.Rotation());
            Aim=(Aim+(Basis.GetUnitAxis(EAxis::Y)*FMath::Cos(Angle)+Basis.GetUnitAxis(EAxis::Z)*FMath::Sin(Angle))*MoveSpread).GetSafeNormal();
        }
    }
    const int32 Count=Kit==SaltShop::Fold?SaltShop::FanCount:1;
    P->Feedback(4);
    bool Contact=false;
    // Trace the entire shot before handling a break or elimination. The first
    // pellet must not open a new lane for the rest of the same trigger pull.
    struct FShot { FVector Path,End; FHitResult Hit; float Scale=1.f; };
    FShot Shots[SaltShop::FanCount];
    {
        FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),P,Players);
        for(int32 Index=0;Index<Count;++Index){
            auto& Shot=Shots[Index];
            Shot.Path=SaltBallistics::Pellet(Aim.GetSafeNormal(),Index);
            Shot.End=Start+Shot.Path*Item.BotRange;
            if(TraceArenaPulse(Start,Shot.End,P,Shot.Hit)){
                BreakWindow();
                Contact=true;
            }else if(!Blade && Shot.Hit.bBlockingHit){
                const auto* Surface=Shot.Hit.GetComponent();
                // Explicit timber panels accept any firearm with a depth
                // budget when the host enables penetration. Glass and
                // general cover retain their normal kit restrictions.
                const bool Timber=Surface && (Surface->ComponentHasTag(SaltBallistics::CrateShell) ||
                    Surface->ComponentHasTag(SaltBallistics::GateBoard));
                if(!(Timber?Super::CanCross(P):CanCross(P))) continue;
                const FHitResult Entry=Shot.Hit;
                Shot.Scale=SaltBallistics::PassCover(GetWorld(),P,Start,Shot.End,SaltBallistics::Profile(Kit).Depth,Shot.Hit);
                // Emit an entry chip even if the shot continues into open space.
                // Zero travel is contact-only. The final hit owns the one tracer.
                if(Art && Shot.Scale<1.f)
                    Art->PresentPulse(P,Entry.ImpactPoint,Entry.ImpactPoint,Entry.ImpactNormal,false,255,false,&Entry);
            }
        }
    }
    bool PaneHit=false;
    for(int32 Index=0;Index<Count && Match->Winner<0;++Index){
        const auto& Shot=Shots[Index];
        const auto& Hit=Shot.Hit;
        // A melee trace only resolves contact. The action cue drives the hand.
        if(Art && !Blade) Art->PresentPulse(P,Start,Hit.bBlockingHit?FVector(Hit.ImpactPoint):Shot.End,
            Hit.bBlockingHit?FVector(Hit.ImpactNormal):FVector::ZeroVector,false,255,false,&Hit);
        if(!Hit.bBlockingHit) continue;
        if(Match->Window && Hit.GetActor()==Match->Window){
            if(PaneHit) continue;
            Contact=PaneHit=true;
        }
        auto* Target=Cast<AArenaRunner>(Hit.GetActor());
        if(Target && Target->Scorecard() && Target->Scorecard()->Team==P->Scorecard()->Team) continue;
        if(Target && !Target->ProtectedNow() && Target->Health>0) Contact=true;
        // A dedicated server can return a capsule contact without a bone.
        // Classify it the same way as Arena, then use the kit's own damage.
        const bool Head=Kit!=SaltShop::Knot && SaltBallistics::Profile(Kit).Critical>0 &&
            FArenaLagComp::IsHeadHit(Hit);
        const bool Critical=Head || (Kit==SaltShop::Knot && Target &&
            SaltBallistics::RearStrike(Shot.Path,Target->GetActorForwardVector()));
        const int32 Value=SaltBallistics::Damage(Kit,Item.Primary,Critical,Shot.Scale);
        ResolveCore(P,false,Start,Shot.Path,Hit,Value,false,255,false,false,Head,
            Item.Form==ArenaCatalog::EForm::SaltPrism?EArenaFatalSource::Precision:ArenaFinisher::Volley(Start,Hit,Count));
#if WITH_EDITOR
        if(Blade && Target) ArenaReactionReel::ObserveKnife(P,Target,FVector::Distance(Start,Hit.ImpactPoint),Value);
#endif
    }
    if(!Contact) P->Feedback(8);
    return true;
}

int32 ASaltRunMode::PlayerContact(AArenaRunner* Player,bool Heavy) const
{
    if(Heavy) return 0;
    const auto& Item=ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player));
    return Item.Primary;
}

bool ASaltRunMode::CanCross(AArenaRunner* Player) const
{
    return Super::CanCross(Player) && ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player)).Cross;
}

void ASaltRunMode::RosterChanged()
{
    if(!Match || ReservedSeat || Match->bLobbyOpen || Match->Winner>=0) return;
    bool Seen[2]={};
    for(const auto& P:Players){
        if(auto* Card=P->Scorecard(); Card && (Card->Team==0 || Card->Team==1)) Seen[Card->Team]=true;
    }
    SignalPhase(Seen[0] && Seen[1]?"StartGame":"RosterLost");
}

void ASaltRunMode::PhaseEntered(const FArenaFlowState& Flow)
{
    auto* State=Board();
    State->ClearDrops();
    if(Flow.Phase!="Live"){
        for(auto& P:Players) if(auto* Salt=Cast<ASaltRunner>(P.Get())) Salt->Ammo.Cancel();
    }
    State->Site=-1;
    State->Progress=0;
    Hold=0;
    if(Flow.Phase=="RoundEnd"){
        if(Flow.Cause=="Timeout") AwardSide(1-State->Attacking);
        return;
    }
    if(Flow.Phase=="Lobby"){
        if(State->Rules.Goal==4) State->Rules.Goal=3;
        State->Round=1;
        State->Attacking=0;
        State->LiveStartedAt=0;
        State->TeamScores=FIntPoint::ZeroValue;
        LossStreak[0]=LossStreak[1]=0;
        bPlantedThisRound=false;
        LastDefusalOutcome=ESaltDefusalOutcome::None;
        SyncDefusalNet();
        for(auto& P:Players){
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            Salt->Credits=SaltShop::StartingCash;
            Salt->LedgerEntries.Reset();
            Salt->RoundLedger.Reset();
            Salt->bPlayedRound=false;
            ResetModeEffects(Salt,false);
            if(auto* Card=P->Scorecard()){
                Card->Frags=Card->Deaths=0;
                Card->SetScore(0);
            }
            ResetRunner(P);
        }
    }else if(Flow.Phase=="Buy"){
        bool bHalftimeSwap=false;
        if(Flow.Previous=="RoundEnd"){
            ++State->Round;
            if(Match->Rules.Goal>=6){
                // True CS MR6/MR12 halftime: hold sides for first half, swap & reset economy at halftime!
                if(State->Round==Match->Rules.Goal){
                    State->Attacking=1-State->Attacking;
                    bHalftimeSwap=true;
                    LossStreak[0]=LossStreak[1]=0;
                    Match->Notice=TEXT("HALFTIME — SIDES SWAPPED & ECONOMY RESET");
                }
            }else{
                State->Attacking=1-State->Attacking;
            }
        }
        State->LiveStartedAt=0;
        bPlantedThisRound=false;
        LastDefusalOutcome=ESaltDefusalOutcome::None;
        if(bHostageRules){
            for(int32 H=0;H<2;++H){
                HostagePos[H]=SaltMap::HostageStart(Match->Layout,H);
                HostageCarrier[H]=INDEX_NONE;
                HostageRescued[H]=false;
            }
            SyncHostageNet();
        }
        if(Match->PaneBroken){Match->PaneBroken=false; Match->OnPane(); PaneReset=0;}
        for(auto& P:Players){
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            Salt->bPlayedRound=false;
            Salt->PrimaryPaidThisRound=0;
            Salt->SidearmPaidThisRound=0;
            if(bHalftimeSwap){
                Salt->Credits=SaltShop::StartingCash;
                ResetModeEffects(Salt,false);
            }else if(Flow.Previous!="RoundEnd" || Salt->Health<=0) ResetModeEffects(Salt,false);
            // Survivors keep unthrown grenades, armor, helmet, defuse kit, and carried weapons.
            Salt->GrenadeReadyAt=Salt->BlindedUntil=0;
            Salt->bUtilitySpent=false;
            Salt->bHoldingInteract=false;
            Salt->bCarriedKit=(Salt->PrimaryKit!=INDEX_NONE) || (Salt->SidearmKit!=0);
            if(Salt->PrimaryKit!=INDEX_NONE){
                Salt->PrimaryAmmo.Equip(Salt->PrimaryKit);
                Salt->ActiveSlot=0;
                Salt->Kit=Salt->PrimaryKit;
                Salt->Ammo=Salt->PrimaryAmmo;
            }else{
                Salt->ActiveSlot=1;
                Salt->Kit=Salt->SidearmKit;
                Salt->SidearmAmmo.Equip(Salt->SidearmKit);
                Salt->Ammo=Salt->SidearmAmmo;
            }
            Salt->StowedStarter.Equip(0);
            if(Salt->bCarriedKit) Record(TEXT("salt.retained"),Salt,Salt->Kit);
            Record(TEXT("salt.credits"),Salt,Salt->Credits);
            ResetRunner(P);
            Salt->ForceNetUpdate();
        }
        SyncDefusalNet();
    }else if(Flow.Phase=="Live"){
        State->LiveStartedAt=State->GetServerWorldTimeSeconds();
        if(bDefusalRules) Defusal.ResetForRound(State->Attacking);
        for(auto& P:Players){
            ResetRunner(P);
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            Salt->LedgerEntries.Reset();
            Salt->RoundLedger.Reset();
            const auto* Card=Salt->Scorecard();
            Salt->bPlayedRound=Card && !Card->IsOnlyASpectator() && FMath::IsWithinInclusive(Card->Team,0,1);
            if(bDefusalRules && Salt->bPlayedRound && Card->Team==State->Attacking && Defusal.CarrierId==INDEX_NONE &&
               (Card->IsABot() || !FParse::Param(FCommandLine::Get(),TEXT("BotCarriesBomb")))){      // the switch is for unattended test matches
                Defusal.AssignCarrier(Card->GetPlayerId(),Salt->GetActorLocation());
            }
        }
        SyncDefusalNet();
    }
}

void ASaltRunMode::FinishSide(int32 Winner)
{
    if(Board()->Flow.Phase=="Live" && Match->Winner<0 && SignalPhase("RoundWon")) AwardSide(Winner);
}

void ASaltRunMode::AwardSide(int32 Winner)
{
    const int32 Loser=1-Winner;
    const bool bObjectiveWin=LastDefusalOutcome==ESaltDefusalOutcome::AttackersDetonated ||
        LastDefusalOutcome==ESaltDefusalOutcome::DefendersDefused;
    const int32 WinReward=bObjectiveWin?SaltShop::ObjectiveWinBonus:SaltShop::RoundWinBonus;
    const int32 LossReward=SaltShop::LossBonus(LossStreak[Loser]);
    const bool bAttackersPlantedLoss=bPlantedThisRound && Loser==Board()->Attacking;
    LossStreak[Winner]=0;
    LossStreak[Loser]=FMath::Min(SaltShop::MaxLossStreak,LossStreak[Loser]+1);

    bool Awarded=false;
    for(auto& P:Players){
        if(!P->Scorecard()) continue;
        auto* Salt=CastChecked<ASaltRunner>(P.Get());
        const bool Won=Salt->Scorecard()->Team==Winner;
        // Eliminated players still earn their result. A new spectator never
        // inherits the departing participant's eligibility or payout.
        if(Salt->bPlayedRound){
            Salt->bPlayedRound=false;
            int32 Delta=Won?WinReward:LossReward;
            Salt->AddLedgerEntry(Won
                ?FString::Printf(TEXT("+$%d Round Win"),WinReward)
                :FString::Printf(TEXT("+$%d Loss Bonus"),LossReward));
            if(!Won && bAttackersPlantedLoss){
                Delta+=SaltShop::PlantLossTeamBonus;
                Salt->AddLedgerEntry(FString::Printf(TEXT("+$%d Bomb Planted"),SaltShop::PlantLossTeamBonus));
            }
            Salt->Credits=FMath::Min(SaltShop::MaxCash,Salt->Credits+Delta);
            Record(TEXT("salt.credits"),Salt,Salt->Credits);
        }
        if(Won && !Awarded){
            ScoreTeam(Salt);
            Awarded=true;
            // Extend only at the regulation tie. Each side attacks once
            // in overtime. Splitting those rounds makes the seventh final.
            if(Match->Rules.Goal==3 && Match->TeamScores==FIntPoint(2,2)){
                Match->Rules.Goal=4;
                Record(TEXT("salt.overtime"),Salt,4);
                Match->ForceNetUpdate();
            }else if(Match->Rules.Goal==4 && Match->TeamScores==FIntPoint(3,3)){
                Record(TEXT("salt.decider"),Salt,7);
            }
        }
    }
}

void ASaltRunMode::AdvanceMode(float Dt)
{
    auto* State=Board();
#if !UE_BUILD_SHIPPING
    // The follow fixture temporarily puts both humans on the same team.
    if(bInspectReloadFollow) return;
#endif
    if(bNetProof && FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && Dt<1.f) return;
    if(State->bLobbyOpen || State->Flow.Phase!="Live") return;
    UpdateRadar(Dt);
    if(bHostageRules){
        int32 AliveAtk=0, AliveDef=0;
        const FVector RescueAt=SaltMap::RescueZone(Match->Layout);
        for(const auto& P:Players){
            if(!P || !P->Scorecard()) continue;
            auto* Salt=Cast<ASaltRunner>(P.Get());
            const int32 Team=P->Scorecard()->Team;
            if(Team!=0 && Team!=1) continue;
            const int32 Id=P->Scorecard()->GetPlayerId();
            if(P->Health<=0){
                for(int32 H=0;H<2;++H) if(HostageCarrier[H]==Id) HostageCarrier[H]=INDEX_NONE;
                continue;
            }
            if(Team==State->Attacking) ++AliveAtk; else ++AliveDef;
            if(Team==State->Attacking){
                const FVector Loc=P->GetActorLocation();
                const bool bInteract=Salt && (Salt->bHoldingInteract || P->Scorecard()->IsABot());
                for(int32 H=0;H<2;++H){
                    if(HostageRescued[H]) continue;
                    if(HostageCarrier[H]==Id){
                        HostagePos[H]=Loc;
                        if(FVector::Dist2D(Loc,RescueAt)<=260.){
                            HostageRescued[H]=true;
                            UE_LOG(LogTemp,Display,TEXT("SALT hostage %d rescued round=%d"),H+1,State->Round);
                            HostageCarrier[H]=INDEX_NONE;
                            if(Salt){
                                Salt->Credits=FMath::Min(SaltShop::MaxCash,Salt->Credits+1000);
                                Salt->AddLedgerEntry(TEXT("+$1000 Hostage Rescued"));
                            }
                            Match->Notice=TEXT("HOSTAGE RESCUED");
                            SyncHostageNet();
                            FinishSide(State->Attacking);
                            return;
                        }
                    }else if(HostageCarrier[H]==INDEX_NONE && bInteract && FVector::Dist2D(Loc,HostagePos[H])<=135.){
                        HostageCarrier[H]=Id;
                        UE_LOG(LogTemp,Display,TEXT("SALT hostage %d picked up round=%d"),H+1,State->Round);
                        if(Salt){
                            Salt->Credits=FMath::Min(SaltShop::MaxCash,Salt->Credits+300);
                            Salt->AddLedgerEntry(TEXT("+$300 Hostage Pickup"));
                        }
                        Match->Notice=TEXT("HOSTAGE PICKED UP — ESCORT TO RESCUE ZONE");
                    }
                }
            }
        }
        SyncHostageNet();
        if(AliveAtk==0) FinishSide(1-State->Attacking);
        else if(AliveDef==0) FinishSide(State->Attacking);
        return;
    }
    if(bDefusalRules){
        int32 AliveAttackers=0, AliveDefenders=0;
        int32 DefuserCandidate=INDEX_NONE;
        FVector DefuserPos=FVector::ZeroVector;
        bool bHasDefuser=false;
        bool bDefuserKit=false;
        for(const auto& P:Players){
            if(!P || !P->Scorecard() || P->Health<=0) continue;
            auto* Salt=Cast<ASaltRunner>(P.Get());
            const int32 Team=P->Scorecard()->Team;
            if(Team!=0 && Team!=1) continue;
            const int32 Id=P->Scorecard()->GetPlayerId();
            const FVector Loc=P->GetActorLocation();
            const bool bBot=P->Scorecard()->IsABot();
            const bool bHolding=Salt && (Salt->bHoldingInteract || bBot);
            if(Team==State->Attacking){
                ++AliveAttackers;
                if(Defusal.Phase==ESaltCorePhase::Dropped)
                    Defusal.TryRecoverCore(Id,true,true,Loc);
                if(Defusal.CarrierId==Id){
                    int32 InSite=INDEX_NONE;
                    for(int32 S=0;S<2;++S){
                        const FVector Middle=SaltMap::Site(Match->Layout,S);      // height counts: Nuke has one site above the other
                        if(FVector::Dist2D(Loc,Middle)<=SaltMap::SiteRadius(Match->Layout) && FMath::Abs(Loc.Z-88.-Middle.Z)<180.){ InSite=S; break; }
                    }
                    if(Defusal.StepPlant(Id,InSite,bHolding && InSite!=INDEX_NONE,InSite!=INDEX_NONE,Loc,Dt)){
                        bPlantedThisRound=true;
                        UE_LOG(LogTemp,Display,TEXT("SALT plant map=%s site=%d round=%d at=%s"),*Match->Layout,Defusal.PlantedSite,State->Round,*Loc.ToCompactString());
                        if(Salt){
                            Salt->Credits=FMath::Min(SaltShop::MaxCash,Salt->Credits+SaltShop::PlantBonus);
                            Salt->AddLedgerEntry(FString::Printf(TEXT("+$%d Bomb Plant"),SaltShop::PlantBonus));
                        }
                        Match->Notice=Defusal.PlantedSite==0?TEXT("BOMB PLANTED AT SITE A"):TEXT("BOMB PLANTED AT SITE B");
                        Match->ForceNetUpdate();
                    }
                }
            }else{
                ++AliveDefenders;
                if(Defusal.PreferDefuser(Id,DefuserCandidate) &&
                   (Defusal.Phase==ESaltCorePhase::Planted || Defusal.Phase==ESaltCorePhase::Defusing) &&
                   bHolding && FVector::Dist2D(Loc,Defusal.CoreLocation)<=FSaltDefusalState::DefuseRadiusCm && FMath::Abs(Loc.Z-Defusal.CoreLocation.Z)<200.){
                    DefuserCandidate=Id;
                    DefuserPos=Loc;
                    bHasDefuser=true;
                    bDefuserKit=Salt && Salt->bHasDefuseKit;
                }
            }
        }
        const ESaltDefusalOutcome Result=Defusal.StepRound(Dt,false,AliveAttackers,AliveDefenders,DefuserCandidate,bHasDefuser,DefuserPos,bDefuserKit);
        State->Site=Defusal.PlantedSite;
        State->Progress=Defusal.ProgressPercent();
        SyncDefusalNet();
        if(Result!=ESaltDefusalOutcome::None && Defusal.WinningTeam()!=INDEX_NONE){
            LastDefusalOutcome=Result;
            if(Result==ESaltDefusalOutcome::DefendersDefused){
                for(const auto& P:Players){
                    auto* Salt=Cast<ASaltRunner>(P.Get());
                    if(Salt && Salt->Scorecard() && Salt->Scorecard()->GetPlayerId()==Defusal.DefuserId){
                        Salt->Credits=FMath::Min(SaltShop::MaxCash,Salt->Credits+SaltShop::DefuseBonus);
                        Salt->AddLedgerEntry(FString::Printf(TEXT("+$%d Bomb Defuse"),SaltShop::DefuseBonus));
                        break;
                    }
                }
            }
            FinishSide(Defusal.WinningTeam());
        }
        return;
    }
    bool Alive[2]={},Inside[2][2]={};
    for(const auto& P:Players){
        if(!P->Scorecard()) continue;
        const int32 Team=P->Scorecard()->Team;
        if(Team<0 || Team>1) continue;
        if(P->Health<=0) continue;
        Alive[Team]=true;
        const FVector Feet=P->GetActorLocation()-FVector(0,0,88);
        for(int32 I=0;I<2;++I)
            if(FVector::Dist2D(Feet,SaltMap::Site(Match->Layout,I))<=SaltMap::SiteRadius(Match->Layout) && FMath::Abs(Feet.Z-SaltMap::Site(Match->Layout,I).Z)<180)
                Inside[Team][I]=true;
    }
    const int32 Attack=State->Attacking, Guard=1-Attack;
    const int32 Site=Inside[Attack][0] && !Inside[Guard][0]?0:Inside[Attack][1] && !Inside[Guard][1]?1:-1;
    if(Site!=State->Site || Site<0) Hold=0;
    State->Site=Site;
    if(Site>=0) Hold+=Dt;
    State->Progress=FMath::Clamp(FMath::FloorToInt(Hold*20),0,100);
    if(!Alive[Attack]) FinishSide(Guard);
    else if(!Alive[Guard] || Hold>=5.f) FinishSide(Attack);
}

void ASaltHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Player=Cast<ASaltRunner>(GetOwningPawn());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!Canvas || Canvas->SizeX<=0 || Canvas->SizeY<=0 || !Player || !Player->Scorecard() || Player->bMenu ||
       !State || (Player->bCleanView && !Player->bBuyMenuOpen) || State->bLobbyOpen || State->Winner>=0) return;
    if(State->bFromLobby && (Player->bFrontTravel || (ArenaPointer::Standings(PlayerOwner,Player->Bindings.Key(EKeys::Tab))))) return;
    const bool Attack=Player->Scorecard()->Team==State->Attacking;
    const auto Pack=ArenaCatalog::Profile(State);
    const auto Kits=ArenaCatalog::Rows(Pack);
    if(!Kits.IsValidIndex(Player->Kit)) return;
    const auto Hint=[](int32 Kit){
        const FString Prefix=Kit==SaltShop::Chime || Kit==SaltShop::Veil?
            FString(TEXT("V   /   ")):FString();
        return Prefix+SaltShop::Hint(Kit);
    };
    const bool InBuyWindow=Player->CanBuyNow(*State);
    const bool Buying=Player->bBuyMenuOpen && InBuyWindow;
    const bool Lobby=State->Flow.Phase=="Lobby";
    const SaltShop::FLayout Layout(Canvas->SizeX,Canvas->SizeY,Player->SettingsTimer>0,
        Player->bListingMissing || !State->Notice.IsEmpty(),Buying);
    const float Width=Layout.Width,Scale=Layout.Scale,Origin=Layout.Origin,Top=Layout.Top;
    const FLinearColor Ink(.008f,.018f,.03f,Player->bContrast?1.f:.96f);
    const FLinearColor Accent=Player->bContrast?FLinearColor::Yellow:FLinearColor(.16f,1,.73f);
    const FLinearColor Gold=Player->bContrast?FLinearColor::Yellow:FLinearColor(1.f,.84f,.24f);
    const FLinearColor Muted=Player->bContrast?FLinearColor::White:FLinearColor(.67f,.77f,.86f);
    const FLinearColor Alert=Player->bContrast?FLinearColor::Yellow:FLinearColor(1,.42f,.24f);
    auto Label=[&](const FString& Text,float X,float Y,float MaxWidth,float Size,FLinearColor Color){
        float W,H;
        GetTextSize(Text,W,H,FArenaUIStyle::CanvasFont(),1.f);
        const float Fit=FMath::Min3(Size,MaxWidth/FMath::Max(1.f,W),21.f/FMath::Max(1.f,H))*Scale;
        DrawText(Text,Color,Origin+X*Scale,Top+Y*Scale-H*Fit*.5f,FArenaUIStyle::CanvasFont(),Fit);
    };
    if(State->ReconnectUntil>0){
        const int32 Left=FMath::Max(0,FMath::CeilToInt(State->ReconnectUntil-State->GetServerWorldTimeSeconds()));
        DrawRect(Ink,Origin,Top,Width*Scale,62*Scale);
        Label(FString::Printf(TEXT("PAUSED     Waiting for reconnect     %ds"),Left),14,19,Width-28,1.19f,Alert);
        Label(TEXT("If time runs out, both players must ready up again."),14,45,Width-28,1.05f,Muted);
        return;
    }
    if(State->Flow.Phase=="Buy" && !SaltShop::Active(*Player)){
        DrawRect(Ink,Origin,Top,Width*Scale,40*Scale);
        Label(TEXT("SPECTATING     Only active players can buy."),14,20,Width-28,1.1f,Muted);
        return;
    }
    DrawRect(Ink,Origin,Top,Width*Scale,(Buying || Lobby?Layout.Header:62)*Scale);
    DrawRect(Accent,Origin,Top,Width*Scale,3.f*Scale);
    if(Lobby){
        Label(TEXT("LOBBY     Waiting for a player on each team"),14,20,Width-28,1.15f,FLinearColor::White);
    }else{
        const bool Ending=State->Flow.Phase=="RoundEnd";
        const bool Overtime=State->Rules.Goal==4;
        const bool Decider=Overtime && State->TeamScores==FIntPoint(3,3);
        const TCHAR* Phase=State->Flow.Phase=="Buy"?TEXT("BUY"):Ending?TEXT("END"):TEXT("LIVE");
        const FString Round=Overtime && State->Round>4
            ? (State->Round==7?FString(TEXT("FINAL")):FString::Printf(TEXT("OT%d"),State->Round-4))
            : FString::Printf(TEXT("R%d"),State->Round);
        Label(FString::Printf(TEXT("%s   %s   %02ds"),*Round,Phase,State->PhaseSecondsLeft()),
            14,20,160,1.17f,Accent);
        Label(Buying?(Attack?TEXT("ATTACK"):TEXT("DEFEND")):Kits[Player->Kit].Name().ToString(),
            184,20,126,1.1f,FLinearColor::White);
        Label(FString::Printf(TEXT("$%d"),Player->Credits),Width-278,20,92,1.18f,Gold);
        const FString ArmorTxt=Player->bHasHelmet
            ?FString::Printf(TEXT("VEST+HELM  %d"),Player->Armor)
            :FString::Printf(TEXT("ARMOR   %d / %d"),Player->Armor,SaltShop::ArmorCapacity);
        Label(ArmorTxt,Width-176,20,162,1.08f,Player->Armor?Accent:Muted);
        if(!Buying){
            const auto& D=State->DefusalNet;
            FString Task;
            FLinearColor TaskCol=Muted;
            if(Ending){
                Task=!Player->RoundLedger.IsEmpty()?Player->RoundLedger:
                    (Decider?TEXT("3-3  /  Next round wins"):Overtime?TEXT("Overtime  /  First to 4"):TEXT("Switching sides"));
                TaskCol=!Player->RoundLedger.IsEmpty()?Gold:Muted;
            }else if(InBuyWindow){
                Task=FString::Printf(TEXT("BUY WINDOW   [B] OPEN SHOP   |   $%d"),Player->Credits);
                TaskCol=Accent;
            }else if(Player->Health<=0){
                Task=TEXT("Spectating");
            }else if(D.bEnabled){
                const ESaltCorePhase DP=static_cast<ESaltCorePhase>(D.Phase);
                const TCHAR* SiteLbl=D.PlantedSite==0?TEXT("A"):D.PlantedSite==1?TEXT("B"):TEXT("A / B");
                if(DP==ESaltCorePhase::Planted){
                    Task=Attack
                        ?FString::Printf(TEXT("BOMB PLANTED AT %s  —  %.1fs"),SiteLbl,D.FuseRemaining)
                        :FString::Printf(TEXT("PLANTED AT %s  %.1fs  —  Hold [E] near bomb to defuse"),SiteLbl,D.FuseRemaining);
                    TaskCol=Alert;
                }else if(DP==ESaltCorePhase::Defusing){
                    Task=FString::Printf(TEXT("DEFUSING AT %s...  %d%%  (%.1fs)"),SiteLbl,D.ProgressPct,D.FuseRemaining);
                    TaskCol=Accent;
                }else if(DP==ESaltCorePhase::Planting){
                    Task=FString::Printf(TEXT("PLANTING BOMB...  %d%%"),D.ProgressPct);
                    TaskCol=Alert;
                }else if(DP==ESaltCorePhase::Dropped){
                    Task=Attack?TEXT("BOMB DROPPED — Recover at marker"):TEXT("BOMB DROPPED — Guard it");
                    TaskCol=Alert;
                }else if(Attack && Player->Scorecard()->GetPlayerId()==D.CarrierId){
                    Task=TEXT("CARRYING BOMB — Hold [E] at Site A or B to plant");
                    TaskCol=Gold;
                }else{
                    Task=Attack?TEXT("Escort bomb carrier to Site A or B"):TEXT("Defend Sites A and B");
                }
            }else{
                Task=Attack?TEXT("Hold A or B for 5 seconds"):TEXT("Defend A and B");
            }
            Label(Task,14,46,Width-195,1.06f,TaskCol);
            if(State->Flow.Phase=="Live"){
                const TCHAR* Site=State->Site==0?TEXT("A"):State->Site==1?TEXT("B"):TEXT("A / B");
                if(D.bEnabled && (D.Phase==uint8(ESaltCorePhase::Planted) || D.Phase==uint8(ESaltCorePhase::Defusing))){
                    Label(FString::Printf(TEXT("%s   %.1fs"),Site,D.FuseRemaining),Width-172,46,158,1.08f,Alert);
                }else{
                    Label(FString::Printf(TEXT("%s     %d%%"),Site,State->Progress),Width-172,46,158,1.08f,Muted);
                }
            }
        }else{
            const bool Narrow=Layout.Columns==3;
            const FString How=TEXT("Arrows/WASD + Enter  |  Shift+Click multi-buy  |  [B/ESC] Close");
            Label(How,Narrow?14:320,Narrow?48:20,Narrow?Width-28:428,1.02f,Muted);
        }
    }
    // Projected world [BOMB] marker during Defusal Live rounds.
    if(!Buying && !Lobby && State->Flow.Phase=="Live" && State->DefusalNet.bEnabled){
        const auto& D=State->DefusalNet;
        const ESaltCorePhase DP=static_cast<ESaltCorePhase>(D.Phase);
        const bool bShowMarker=(DP==ESaltCorePhase::Dropped) || (DP==ESaltCorePhase::Planted) || (DP==ESaltCorePhase::Defusing);
        if(bShowMarker){
            const FVector Proj=Canvas->Project(FVector(D.CoreLocation)+FVector(0,0,50));
            if(Proj.Z>0 && Proj.X>=0 && Proj.X<=Canvas->SizeX && Proj.Y>=0 && Proj.Y<=Canvas->SizeY){
                const FLinearColor MkCol=(DP==ESaltCorePhase::Dropped)?Gold:Alert;
                const FString MkTxt=(DP==ESaltCorePhase::Dropped)?TEXT("[BOMB]"):
                    FString::Printf(TEXT("[BOMB %.0fs]"),D.FuseRemaining);
                float TW=0,TH=0;
                GetTextSize(MkTxt,TW,TH,FArenaUIStyle::CanvasFont(),1.f);
                const float Fit=FMath::Clamp(14.f/FMath::Max(1.f,TH),0.8f,1.2f)*Scale;
                DrawRect(Ink,Proj.X-(TW*Fit*.5f)-6*Scale,Proj.Y-TH*Fit*.5f-3*Scale,TW*Fit+12*Scale,TH*Fit+6*Scale);
                DrawText(MkTxt,MkCol,Proj.X-TW*Fit*.5f,Proj.Y-TH*Fit*.5f,FArenaUIStyle::CanvasFont(),Fit);
            }
        }
    }
    if(Buying){
        const int32 FocusCard=Player->HoveredCard!=INDEX_NONE?Player->HoveredCard:Player->SelectedCard;
        const int32 MyTeam=Player->Scorecard()->Team;
        const bool bDefending=MyTeam!=State->Attacking;
        auto DrawCard=[&](int32 Card,const FString& Title,int32 Cost,const FString& Sub,const FString& Detail,
                          bool bEquipped,const TCHAR* Denied,FLinearColor BarColor,bool bCloseCard){
            const float Left=Layout.Left(Card),Line=Layout.Line(Card);
            const bool Hover=Card==FocusCard;
            const FVector2D Point=Layout.Corner(Card);
            const float W=Layout.CardW*Scale,H=Layout.CardH*Scale;
            if(Hover) DrawRect(bCloseCard?Accent:Denied?Alert:Accent,Point.X-2*Scale,Point.Y-2*Scale,W+4*Scale,H+4*Scale);
            DrawRect(Ink,Point.X,Point.Y,W,H);
            DrawRect(bEquipped?Accent:Denied?Muted:BarColor,Point.X,Point.Y,W,4*Scale);
            const FString Key=(Card<10 && Player->Bindings.Key(SaltShop::CardKey(Card))!=EKeys::LeftMouseButton)
                ?Player->SlotHint(Card):FString();
            const FString Head=Key.IsEmpty()?Title:FString::Printf(TEXT("%s   %s"),*Key,*Title);
            Label(Head,Left+10,21+Line,bCloseCard?180:118,1.08f,FLinearColor::White);
            if(!bCloseCard) Label(Cost>0?FString::Printf(TEXT("$%d"),Cost):FString(TEXT("FREE")),Left+142,21+Line,50,1.f,Cost>0?Gold:Accent);
            Label(Sub,Left+10,44+Line,180,.98f,Muted);
            Label(Detail,Left+10,68+Line,180,.98f,bEquipped?Accent:Denied?Alert:Muted);
        };
        for(int32 Card=0;Card<SaltShop::FLayout::Count;++Card){
            const auto Kind=SaltShop::KindForCard(Card);
            int32 After=0,Cost=0;
            if(Kind==SaltShop::EOrderKind::Weapon){
                const int32 I=SaltShop::ItemForCard(Card);
                const bool bPrimary=SaltShop::IsPrimaryKit(I);
                const bool Current=bPrimary?(Player->PrimaryKit==I):(Player->SidearmKit==I);
                int32 Paid=0;
                const TCHAR* Denied=SaltShop::KitQuote(*Player,I,After,Paid);
                Cost=SaltShop::DollarCost(I);
                const FString Detail=Current?TEXT("EQUIPPED"):Denied?FString(Denied):FString::Printf(TEXT("$%d left"),After);
                DrawCard(Card,Kits[I].Name().ToString(),Cost,SaltShop::Hint(I),Detail,Current,Denied,Kits[I].Tint,false);
            }else{
                const TCHAR* Denied=SaltShop::GearQuote(*Player,Kind,After,Cost);
                bool Current=false;
                FString Name,Sub;
                switch(Kind){
                case SaltShop::EOrderKind::Kevlar:
                    Name=TEXT("KEVLAR VEST"); Sub=TEXT("100 body armor"); Current=Player->Armor>=SaltShop::ArmorCapacity;
                    if(Cost==0) Cost=SaltShop::ArmorCost;
                    break;
                case SaltShop::EOrderKind::VestHelmet:
                    Name=TEXT("VEST + HELMET"); Sub=TEXT("Stops headshots"); Current=Player->Armor>=SaltShop::ArmorCapacity && Player->bHasHelmet;
                    if(Cost==0) Cost=(Player->Armor>=SaltShop::ArmorCapacity && !Player->bHasHelmet)?SaltShop::HelmetUpgradeCost:SaltShop::HelmetCost;
                    break;
                case SaltShop::EOrderKind::DefuseKit:
                    Name=TEXT("DEFUSE KIT"); Sub=bDefending?TEXT("5s defuse (vs 10s)"):TEXT("Defenders only"); Current=Player->bHasDefuseKit;
                    if(Cost==0) Cost=SaltShop::DefuseKitCost;
                    break;
                case SaltShop::EOrderKind::GrenadeHE:
                    Name=TEXT("HE GRENADE"); Sub=TEXT("Frag explosive"); Current=(Player->GrenadeMask&1)!=0;
                    if(Cost==0) Cost=SaltShop::HECost;
                    break;
                case SaltShop::EOrderKind::GrenadeSmoke:
                    Name=TEXT("SMOKE"); Sub=TEXT("Vision cover"); Current=(Player->GrenadeMask&2)!=0;
                    if(Cost==0) Cost=SaltShop::SmokeCost;
                    break;
                case SaltShop::EOrderKind::GrenadeFlash:
                    Name=TEXT("FLASHBANG"); Sub=TEXT("Blinds enemies"); Current=(Player->GrenadeMask&4)!=0;
                    if(Cost==0) Cost=SaltShop::FlashCost;
                    break;
                default: break;
                }
                const FString Detail=Current?TEXT("EQUIPPED"):Denied?FString(Denied):FString::Printf(TEXT("$%d left"),After);
                DrawCard(Card,Name,Cost,Sub,Detail,Current,Denied,Gold,false);
            }
        }
        DrawCard(SaltShop::FLayout::CloseCard,TEXT("CLOSE SHOP"),0,TEXT("[B] / [ESC] / RMB"),TEXT("Return to match"),false,nullptr,Accent,true);

        // Teammate economy strip + round accounting below the buy grid.
        float FooterY=Layout.Below()+4.f;
        FString TeamCash=TEXT("TEAM:");
        int32 TeamShown=0;
        for(const auto& Base:State->PlayerArray){
            const auto* MateCard=Cast<AArenaPlayer>(Base.Get());
            if(!MateCard || MateCard->Team!=MyTeam) continue;
            const auto* Mate=Cast<ASaltRunner>(MateCard->GetPawn());
            if(!Mate) continue;
            TeamCash+=FString::Printf(TEXT("   %s $%d"),*MateCard->GetPlayerName(),Mate->Credits);
            if(++TeamShown>=4) break;
        }
        if(TeamShown>0){
            DrawRect(Ink,Origin,Top+FooterY*Scale,Width*Scale,28*Scale);
            Label(TeamCash,14,FooterY+14,Width-28,1.f,Gold);
            FooterY+=32.f;
        }
        if(!Player->RoundLedger.IsEmpty()){
            DrawRect(Ink,Origin,Top+FooterY*Scale,Width*Scale,28*Scale);
            Label(Player->RoundLedger,14,FooterY+14,Width-28,1.f,Accent);
        }
    }
    const bool Utility=!Buying && !Lobby && State->Flow.Phase=="Live" && Player->Health>0 &&
        (Player->Kit==SaltShop::Chime || Player->Kit==SaltShop::Veil);
    const bool Live=!Buying && (State->Flow.Phase=="Live" || State->Flow.Phase=="Buy") && Player->Health>0;
    const FSaltDrop* Nearby=Live?State->Nearest(*Player):nullptr;
    const bool Controls=Live && State->Flow.Phase=="Live";
    if(Controls){
        DrawRect(Ink,Origin,Top+64*Scale,Width*Scale,29*Scale);
        if(Utility){
            // The live HUD uses the same refusal timeout as the mounted icon.
            // The message below gives the reason. A denied action remains usable.
            const bool Denied=SaltShop::UtilityTile(Player->Kit,Player->bUtilitySpent,Player->ShopNotice,
                Player->ShopNoticeUntil-GetWorld()->GetTimeSeconds())==FLinearColor::Blue;
            Label(Player->bUtilitySpent?TEXT("Utility used"):Hint(Player->Kit),14,78,216,1.04f,
                Player->bUtilitySpent?Muted:Denied?Alert:Accent);
        }else Label(Player->Bindings.Hint(EKeys::RightMouseButton)+(Player->WeaponFocus.Toggled?
            TEXT("   Lower weapon"):TEXT("   Aim")),14,78,216,1.04f,Accent);
        if(Player->Kit && !SaltShop::IsKnifeKit(Player->Kit)) Label(Player->Bindings.Hint(EKeys::G)+TEXT("   Drop"),242,78,90,1.04f,Muted);
        if(Nearby && Kits.IsValidIndex(Nearby->Kit)){
            const bool Swap=(SaltShop::IsPrimaryKit(Nearby->Kit) && Player->PrimaryKit!=INDEX_NONE) ||
                (SaltShop::IsSidearmKit(Nearby->Kit) && Player->SidearmKit!=0);
            const FString Action=Player->Bindings.Hint(EKeys::E)+(Swap?TEXT("   Swap for "):TEXT("   Collect "));
            Label(Action+Kits[Nearby->Kit].Name().ToString(),Width-244,78,230,1.04f,Accent);
        }
    }
    const bool ShowShopNotice=!Lobby && !Player->ShopNotice.IsEmpty() && Player->ShopNoticeUntil>GetWorld()->GetTimeSeconds();
    if(ShowShopNotice){
        const float Below=Buying?Layout.Below()+68.f:Controls?97.f:68.f;
        DrawRect(Ink,Origin,Top+Below*Scale,Width*Scale,32*Scale);
        Label(Player->ShopNotice,14,Below+16,Width-28,1.06f,Alert);
    }
    // The transient purchase response and the shortcut hint share one line.
    if(Buying && !ShowShopNotice){
        const float ProY=Layout.Below()+70.f;
        DrawRect(Ink,Origin,Top+ProY*Scale,Width*Scale,28*Scale);
        Label(TEXT("PRO ARSENAL HOTKEYS:   [M] M4A1-S ($2900 CT)    [X] DESERT EAGLE ($700)    [V] MOLOTOV ($400)"),
            14,ProY+14,Width-28,0.98f,Gold);
    }
    // Tactical Minimap Radar (top-left, below arena banner) during Live play.
    if(!Buying && !Lobby && State->Flow.Phase=="Live" && Player->Health>0){
        const float RS=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
        const float MapSize=156.f*RS, RX=24.f*RS, RY=86.f*RS;
        const FVector2D Bounds=SaltMap::RadarBounds(State->Layout);
        const float Half=MapSize*0.5f;
        const FVector2D Center(RX+Half,RY+Half);
        DrawRect(FLinearColor(.006f,.014f,.022f,.86f),RX,RY,MapSize,MapSize);
        DrawRect(Accent,RX,RY,MapSize,2.f*RS);
        auto ToRadar=[&](const FVector& WorldPos)->FVector2D{
            const float NX=FMath::Clamp(float(WorldPos.X/FMath::Max(100.,Bounds.X)),-0.92f,0.92f);
            const float NY=FMath::Clamp(float(WorldPos.Y/FMath::Max(100.,Bounds.Y)),-0.92f,0.92f);
            if(State->Layout==TEXT("DustII")) return FVector2D(Center.X+NY*Half,Center.Y-NX*Half);
            return FVector2D(Center.X+NX*Half,Center.Y+NY*Half);
        };
        // Nuke: two levels share one square. Mine is drawn bright; a mark above or below me carries a small arrow.
        const bool Stacked=SaltMap::Stacked(State->Layout);
        auto Upper=[](double Z){ return Z>SaltMap::LevelSplit; };
        const bool MyLevel=Upper(Player->GetActorLocation().Z-88.);
        auto Arrow=[&](const FVector2D& P,double Z,const FLinearColor& C){
            if(!Stacked || Upper(Z)==MyLevel) return;
            const float D=Upper(Z)?-1.f:1.f;
            DrawLine(P.X,P.Y+D*11.f*RS,P.X-4.f*RS,P.Y+D*6.f*RS,C,1.6f*RS);
            DrawLine(P.X,P.Y+D*11.f*RS,P.X+4.f*RS,P.Y+D*6.f*RS,C,1.6f*RS);
        };
        if(Stacked) DrawText(MyLevel?TEXT("UPPER LEVEL  A"):TEXT("LOWER LEVEL  B"),MyLevel?FLinearColor(1.f,.62f,.25f):FLinearColor(.42f,.76f,1.f),RX+6.f*RS,RY+6.f*RS,FArenaUIStyle::CanvasFont(),.86f*RS);
        if(const auto* Lanes=SaltMap::Routes(State->Layout)){
            for(const auto& Lane:*Lanes){
                for(int32 I=1;I<Lane.Num();++I){
                    const auto A=ToRadar(Lane[I-1]), B=ToRadar(Lane[I]);
                    const bool Mine=!Stacked || Upper(Lane[I-1].Z)==MyLevel || Upper(Lane[I].Z)==MyLevel;
                    DrawLine(A.X,A.Y,B.X,B.Y,FLinearColor(.24f,.35f,.41f,Mine?.75f:.16f),(Mine?5.f:2.5f)*RS);
                }
            }
        }
        // Draw Bomb Sites A/B or Hostage/Rescue markers
        if(State->HostageNet.bEnabled){
            const FVector2D RZ=ToRadar(FVector(State->HostageNet.RescueZone));
            DrawRect(FLinearColor(.14f,1.f,.44f,.45f),RZ.X-10*RS,RZ.Y-10*RS,20*RS,20*RS);
            DrawText(TEXT("R"),FLinearColor(.14f,1.f,.44f),RZ.X-4*RS,RZ.Y-6*RS,FArenaUIStyle::CanvasFont(),0.8f*RS);
            if(!State->HostageNet.bRescued0){
                const FVector2D H0=ToRadar(FVector(State->HostageNet.Pos0));
                DrawRect(Gold,H0.X-4*RS,H0.Y-4*RS,8*RS,8*RS);
            }
            if(!State->HostageNet.bRescued1){
                const FVector2D H1=ToRadar(FVector(State->HostageNet.Pos1));
                DrawRect(Gold,H1.X-4*RS,H1.Y-4*RS,8*RS,8*RS);
            }
        }else{
            for(int32 SIdx=0;SIdx<2;++SIdx){
                FVector2D SP=ToRadar(SaltMap::Site(State->Layout,SIdx));
                if(Stacked){
                    SP.Y+=(SIdx?10.f:-10.f)*RS;
                    if((SIdx==0)==MyLevel) DrawRect(FLinearColor(1.f,.48f,.12f,.45f),SP.X-9*RS,SP.Y-9*RS,18*RS,18*RS);
                }
                DrawRect(FLinearColor(1.f,.48f,.12f,.28f),SP.X-9*RS,SP.Y-9*RS,18*RS,18*RS);
                DrawText(SIdx==0?TEXT("A"):TEXT("B"),Gold,SP.X-4*RS,SP.Y-6*RS,FArenaUIStyle::CanvasFont(),0.82f*RS);
            }
            if(State->DefusalNet.bEnabled && State->DefusalNet.Phase>=uint8(ESaltCorePhase::Dropped)){
                const FVector2D BP=ToRadar(FVector(State->DefusalNet.CoreLocation));
                DrawRect(Alert,BP.X-4*RS,BP.Y-4*RS,8*RS,8*RS);
                Arrow(BP,FVector(State->DefusalNet.CoreLocation).Z-88.,Alert);
            }
        }
        // Teammates + spotted/firing enemy radar blips
        const int32 MyTeam=Player->Scorecard()->Team;
        for(const auto& Blip:State->RadarBlips){
            const bool bAlly=(int32(Blip.Team)==MyTeam);
            if(!bAlly && !Blip.bFiring) continue;
            const FVector2D Pt=ToRadar(FVector(Blip.Location));
            const FLinearColor Col=bAlly?FLinearColor(.16f,.92f,1.f):Alert;
            const float Dot=bAlly?3.2f*RS:4.0f*RS;
            DrawRect(Col,Pt.X-Dot,Pt.Y-Dot,Dot*2.f,Dot*2.f);
            Arrow(Pt,FVector(Blip.Location).Z-88.,Col);
        }
        // Self marker + view direction tick
        const FVector2D Self=ToRadar(Player->GetActorLocation());
        const FVector Fwd=Player->GetControlRotation().Vector().GetSafeNormal2D();
        DrawLine(Self.X,Self.Y,Self.X+float(Fwd.X)*13.f*RS,Self.Y+float(Fwd.Y)*13.f*RS,FLinearColor::White,1.8f*RS);
        DrawRect(FLinearColor(.16f,1.f,.48f),Self.X-3.5f*RS,Self.Y-3.5f*RS,7.f*RS,7.f*RS);
    }
    // Teammate Spectator HUD overlay (public fields only — respects COND_OwnerOnly privacy).
    if(!Buying && !Lobby && Player->Health<=0 && PlayerOwner){
        if(const auto* Focus=Cast<ASaltRunner>(PlayerOwner->GetViewTarget()); Focus && Focus!=Player && Focus->Scorecard()){
            const float SS=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
            const float BW=520.f*SS, BH=52.f*SS, BX=(Canvas->SizeX-BW)*0.5f, BY=Canvas->SizeY-92.f*SS;
            DrawRect(Ink,BX,BY,BW,BH);
            DrawRect(Accent,BX,BY,BW,3.f*SS);
            const FString Wep=Kits.IsValidIndex(Focus->Kit)?Kits[Focus->Kit].Name().ToString():TEXT("WEAPON");
            const FString SpecLine=FString::Printf(TEXT("SPECTATING  %s    |    HP %d    |    %s"),
                *Focus->Scorecard()->GetPlayerName().Left(18),Focus->Health,*Wep);
            DrawText(SpecLine,FLinearColor::White,BX+16.f*SS,BY+10.f*SS,FArenaUIStyle::CanvasFont(),1.06f*SS);
            DrawText(Player->bSpectateThirdPerson?TEXT("LMB/RMB CYCLE TEAMMATE   |   SPACE: 1ST PERSON"):TEXT("LMB/RMB CYCLE TEAMMATE   |   SPACE: 3RD PERSON"),
                Muted,BX+16.f*SS,BY+31.f*SS,FArenaUIStyle::CanvasFont(),0.88f*SS);
        }
    }
#if WITH_EDITOR
    SampleShop(*Player,*State);
#endif
}

#if WITH_EDITOR
// Sample the real client banner once per countdown second without changing the server clock.
void ASaltHUD::SampleShop(ASaltRunner& Player,const ASaltRunState& State)
{
    if(GetNetMode()!=NM_Client || ShopFrame>=24) return;
    static const FString Run=[](){
        FString Name;
        if(!FParse::Value(FCommandLine::Get(),TEXT("ShopCapture="),Name)) return FString();
        for(const TCHAR C:Name) if(!FChar::IsHexDigit(C) && C!='-') return FString();
        return Name;
    }();
    if(Run.IsEmpty()) return;
    const int32 Serial=State.Flow.Serial;
    const int32 Left=State.PhaseSecondsLeft();
    if(!Serial || FScreenshotRequest::IsScreenshotRequested()) return;
    int32 Frame=INDEX_NONE;
    if(Serial==1 && State.Flow.Phase=="Lobby"){
        const double Now=GetWorld()->GetRealTimeSeconds();
        if(LobbyReadyAt==0) LobbyReadyAt=Now+1;
        if(Now>=LobbyReadyAt) Frame=0;
    }
    if(Serial==2 && State.Flow.Phase=="Buy" && Left>0) Frame=21-Left;
    if(Serial==3 && State.Flow.Phase=="Live"){
        if(!bTriedLateKit){
            Player.ChooseKit(2);
            bTriedLateKit=true;
        }
        // Leave time for the attempted change and a replication update.
        if(Left<=79) Frame=21;
    }
    if(Serial==4 && State.Flow.Phase=="Lobby") Frame=22;
    if(Serial==5 && State.Flow.Phase=="Buy" && Left==20) Frame=23;
    if(Frame!=ShopFrame) return;
    const bool Wave=Frame>=6 && Frame<=21;
    const bool Armored=Frame>=13 && Frame<=21;
    if(Player.Kit!=(Wave?1:0) || Player.Credits!=(Armored?0:Wave?SaltShop::StartingCash-SaltShop::DollarCost(1):SaltShop::StartingCash) ||
       Player.Armor!=(Armored?SaltShop::ArmorCapacity:0)) return;
    const FString File=FPaths::ProjectDir()/TEXT("Saved/Lifecycle")/Run/FString::Printf(TEXT("Shop%02d.png"),Frame);
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File),false,false);
    UE_LOG(LogTemp,Display,TEXT("SHOP frame=%d phase=%s left=%d kit=%d credits=%d armor=%d"),
        Frame,*State.Flow.Phase.ToString(),Left,Player.Kit,Player.Credits,Player.Armor);
    if(Frame==5) Player.ChooseKit(1);
    if(Frame==12) Player.BuyArmor();
    ++ShopFrame;
}
#endif

#if WITH_EDITOR
#include "SaltStockProof.inl"
#endif

bool ASaltRunMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    auto* Buyer=CastChecked<ASaltRunner>(A);
    auto* Rival=CastChecked<ASaltRunner>(B);
    auto Fresh=[](const ASaltRunner* P){
        return P->Credits==SaltShop::StartingCash && !P->Kit && P->PrimaryKit==INDEX_NONE &&
            !P->Armor && !P->bHasHelmet && !P->bCarriedKit && P->GrenadeMask==0 && P->Health==100;
    };
    if(Board()->Flow.Phase!="Buy" || Board()->Flow.Seconds!=20 || SignalPhase("Timeout")) return false;
    if(!Fresh(Buyer) || !Fresh(Rival)) return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltStock")) && !VerifyStock(Buyer,Rival)) return false;
#endif
    // Pistol round ($800 start): Kevlar costs $650 leaving $150; duplicate buy denied.
    Buyer->BuyArmor();
    Buyer->BuyArmor();
    if(Buyer->Armor!=100 || Buyer->Credits!=150 || Buyer->bHasHelmet) return false;
    // Unhelmeted headshot bypasses Kevlar; body shot is absorbed 50%.
    if(Buyer->AbsorbArmor(8)!=8 || Buyer->Armor!=100) return false;
    // Give Buyer funds for rifle + sniper trades.
    Buyer->Credits=6000;
    Buyer->ChooseKit(1); // Wave $2700 -> $3300
    Buyer->ChooseKit(2); // SaltPrism $4750 net $2050 -> $1250
    Buyer->ChooseKit(-1);
    Buyer->ChooseKit(ArenaCatalog::Rows(TEXT("salt")).Num());
    if(Buyer->Kit!=2 || Buyer->PrimaryKit!=2 || Buyer->Credits!=1250 || Buyer->Armor!=100) return false;
    // Switching slots preserves PrimaryKit and Ammo.
    Buyer->ServerSelectSlot(1);
    if(Buyer->ActiveSlot!=1 || Buyer->Kit!=0) return false;
    Buyer->ServerSelectSlot(2);
    if(Buyer->ActiveSlot!=2 || Buyer->Kit!=SaltShop::Knot) return false;
    Buyer->ServerSelectSlot(0);
    if(Buyer->ActiveSlot!=0 || Buyer->Kit!=2) return false;
    if(!SignalPhase("RosterLost") || !Fresh(Buyer) || !Fresh(Rival)) return false;
    Buyer->BuyArmor();
    if(!Fresh(Buyer) || !SignalPhase("StartGame")) return false;
    // Test Buy -> Live with full cash ($8000) and multi-round carry.
    Buyer->Credits=8000;
    Rival->Credits=8000;
    Buyer->ChooseKit(1);
    Buyer->ChooseKit(2);
    Buyer->ChooseKit(2);
    Buyer->BuyVestHelmet();
    const bool Enabled=(Match->Rules.Switches&FArenaRules::Penetration)!=0;
    if(Buyer->Credits!=2250 || Buyer->Armor!=100 || !Buyer->bHasHelmet || Buyer->Kit!=2 ||
       AllowContact(A) || CanCross(A)!=Enabled || CanCross(B)) return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    // The shop stays open briefly near spawn. Verify the live window,
    // then take the rival outside the zone for the denied armor purchase.
    if(!Rival->CanBuyNow(*Board())) return false;
    Rival->SetActorLocation(SaltMap::Site(Match->Layout,0)+FVector(0,0,88));
    if(Rival->CanBuyNow(*Board())) return false;
    Buyer->ChooseKit(0);
    Rival->BuyArmor();
    if(Buyer->Kit!=2 || !AllowContact(A) || Rival->Armor!=0) return false;
    if(!Match->Window || PlayerContact(A,false)!=115 || PlayerContact(A,true)!=0 || PlayerContact(B,false)!=28) return false;
    const auto Saved=Match->Rules.Switches;
    auto PaneCheck=[&](AArenaRunner* From,AArenaRunner* Target,int32 Mask,int32 Expected){
        const auto Center=Match->Window->PaneCenter;
        Match->Rules.Switches=Mask;
        Match->PaneBroken=false;
        Match->OnPane();
        Target->Health=125;
#if !UE_BUILD_SHIPPING
        if(bNetProof && Match->bFromLobby) Target->Grace=0.f;
#endif
        From->SetActorLocation(Center+FVector(0,-145,-14));
        Target->SetActorLocation(Center+FVector(0,145,-14));
        From->GetController()->SetControlRotation(FRotator(-14,90,0));
        Pulse(From,false);
        return Match->PaneBroken && Target->Health==Expected;
    };
    if(!PaneCheck(B,A,8,125) || !PaneCheck(A,B,0,125) || !PaneCheck(A,B,8,10)) return false;
    Match->Rules.Switches=Saved;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt pane verified"));
    // Clean match for objective win, carry, and loss-streak payout check.
    if(!SignalPhase("RosterLost") || !Fresh(Buyer) || !Fresh(Rival) || !SignalPhase("StartGame")) return false;
    Buyer->Credits=6000;
    Rival->Credits=6000;
    Buyer->ChooseKit(1);
    Buyer->BuyArmor();
    Rival->ChooseKit(2);
    AdvanceLifecycle(Board()->Flow.Deadline);
    // 10 body damage on Kevlar (100): absorbs 5, deals 5 -> Armor 95, Health 95.
    HurtPlayer(A,10,B);
    if(Buyer->Armor!=95 || Buyer->Health!=95 || Buyer->Credits!=2650 || Buyer->Kit!=1) return false;
    A->SetActorLocation(Saltworks::Site(0)+FVector(0,0,88));
    AdvanceMode(3);
    if(Board()->Progress!=60) return false;
    B->SetActorLocation(Saltworks::Site(0)+FVector(0,110,88));
    AdvanceMode(2);
    if(Board()->Progress!=0) return false;
    ResetRunner(B);
    AdvanceMode(5.5f);
    if(Match->TeamScores.X!=1 || Board()->Flow.Phase!="RoundEnd") return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    // Round 2: Buyer won (+$3250 = $5900), Rival lost (+$1400 = $2650).
    if(Board()->Attacking!=1 || Board()->Round!=2 || Buyer->Kit!=1 || !Buyer->bCarriedKit ||
       Buyer->Credits!=5900 || Buyer->Armor!=95 || Rival->Kit!=2 || !Rival->bCarriedKit || Rival->Credits!=2650) return false;
    // Eliminating Rival clears loadout and drops primary.
    AdvanceLifecycle(Board()->Flow.Deadline);
    HurtPlayer(B,200,A);
    if(Rival->Health || Rival->Armor || Rival->PrimaryKit!=INDEX_NONE || Rival->Kit || Rival->bCarriedKit) return false;
    AdvanceMode(.1f);
    // Winner +$300 kill reward + $3250 win bonus; Loser +$1900 (loss streak 1).
    if(Buyer->Credits!=9450 || Rival->Credits!=4550 || !Board()->Drops.IsEmpty()) return false;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt payout winner=%d loser=%d drops=%d"),
        Buyer->Credits,Rival->Credits,Board()->Drops.Num());
    UE_LOG(LogTemp,Display,TEXT("SESSION salt CS dollar economy verified carry=95 helmet=1 slots=3"));
    return Match->Winner==0 && Match->TeamScores.X==2 && !AllowRespawn() && !SignalPhase("StartGame");
}

void ASaltRunMode::JoinNormally(APlayerController* PC)
{
    Super::AddRunner(PC);
    if(Match && PC && (Board()->Flow.Phase=="Live" || Board()->Flow.Phase=="RoundEnd" || Match->Winner>=0)){
        // Joining mid-round grants no extra life. Watch the team until the next buy phase.
        if(auto* P=Cast<ASaltRunner>(PC->GetPawn())){
            // AddRunner may have advanced a pending Buy deadline during this join.
            P->bPlayedRound=false;
            P->Health=0;
            P->SetOutCollision(true);
            P->GetCharacterMovement()->DisableMovement();
            P->ForceNetUpdate();
        }
    }
}

void ASaltRunMode::RunHandoff()
{
    if(ProofPhase==5){ Super::RunHandoff(); return; }
    for(auto& P:Players) if(!P->Scorecard()) return;
    if(ProofPhase==0 && Players.Num()==3){
        if(Board()->Flow.Phase!="Buy") return;
        auto* Out=CastChecked<ASaltRunner>(Players[0].Get());
        Departing=Out->Scorecard()->GetPlayerId();
        Out->Credits=4000;
        Out->ChooseKit(1);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("SpectatorGear")))
            CastChecked<ASaltRunner>(Players[2].Get())->ChooseKit(2);
#endif
        if(Out->Credits!=1300 || PlayerContact(Out,false)!=36) UE_LOG(LogTemp,Error,TEXT("SESSION salt wave kit"));
        AdvanceLifecycle(Board()->Flow.Deadline);
        HurtPlayer(Out,100,Players[1]);
        Match->Notice=TEXT("salt-watch");
        ProofPhase=1;
    }else if(ProofPhase==1 && Players[0]->bProofAck){
        Match->Notice=TEXT("salt-leave");
        ProofPhase=2;
    }else if(ProofPhase==2 && Players.Num()==2){
        Match->Notice=TEXT("salt-return");
        ProofPhase=3;
    }else if(ProofPhase==3 && Players.Num()==3 && Players[2]->bProofAck){
        auto* Late=CastChecked<ASaltRunner>(Players[2].Get());
        if(Late->Health || Late->Kit || Late->Credits!=SaltShop::StartingCash || Late->Scorecard()->GetPlayerId()==Departing ||
            Late->Scorecard()->Team!=0 || Match->PlayerArray.Num()!=3) UE_LOG(LogTemp,Error,TEXT("SESSION salt late join"));
        Late->bProofAck=false;
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Board()->Flow.Phase!="RoundEnd" || Late->Credits!=SaltShop::StartingCash)
            UE_LOG(LogTemp,Error,TEXT("SESSION salt spectator received a payout"));
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Board()->Flow.Phase!="Buy" || Late->Credits!=SaltShop::StartingCash)
            UE_LOG(LogTemp,Error,TEXT("SESSION salt replacement opening balance"));
        Match->Notice=TEXT("salt-resume");
        ProofPhase=4;
    }else if(ProofPhase==4 && Players.Num()==3 && Players[2]->bProofAck){
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        const auto* Late=CastChecked<ASaltRunner>(Players[2].Get());
        const int32 ExpectedEarned=SaltShop::StartingCash+SaltShop::RoundWinBonus;
        if(Board()->Flow.Phase!="RoundEnd" || Late->Credits!=ExpectedEarned){
            UE_LOG(LogTemp,Error,TEXT("SESSION salt replacement first earned round"));
        }else{
            UE_LOG(LogTemp,Display,TEXT("SESSION salt spectator credits=%d first earned balance=%d"),SaltShop::StartingCash,ExpectedEarned);
        }
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        HurtPlayer(Players[0],100,Players[2]);
        AdvanceMode(1);
        if(Match->Winner!=0 || Match->TeamScores!=FIntPoint(2,1)) UE_LOG(LogTemp,Error,TEXT("SESSION salt finish"));
        UE_LOG(LogTemp,Display,TEXT("SESSION team verified Saltworks SALTRUN handoff"));
        Match->Notice=TEXT("test-complete");
        ProofPhase=5;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltPrecisionIdentityTest,
    "ModArena.Salt.PrecisionIdentity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSaltPrecisionIdentityTest::RunTest(const FString&)
{
    // Verify SaltPrism precision rifle stats in the SaltRun catalog.
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* SaltState=World->SpawnActor<ASaltRunState>();
    SaltState->Playlist = TEXT("SALTRUN");

    const auto& Spark = ArenaCatalog::View(SaltState, 0, 0);
    const auto& Wave  = ArenaCatalog::View(SaltState, 0, 1);
    const auto& Prism = ArenaCatalog::View(SaltState, 0, 2);
    const auto& Chime = ArenaCatalog::View(SaltState, 0, SaltShop::Chime);
    const auto& Veil  = ArenaCatalog::View(SaltState, 0, SaltShop::Veil);

    TestEqual(TEXT("SaltPrism costs 4 credits"), int32(Prism.Cost), 4);
    TestEqual(TEXT("SaltPrism primary damage is 115"), int32(Prism.Primary), 115);
    TestEqual(TEXT("SaltPrism secondary damage is 0 (no hidden damage path)"), int32(Prism.Secondary), 0);
    TestEqual(TEXT("SaltPrism bolt-action cooldown is 1150 ms"), int32(Prism.DelayMS), 1150);
    TestTrue(TEXT("SaltPrism penetrates designated glass"), Prism.Cross);
    TestTrue(TEXT("SaltPrism primary outdamages Wave assault (36) and Spark (28)"),
        Prism.Primary > Wave.Primary && Wave.Primary > Spark.Primary);

    // Verify bare vs 25-armor lethality math.
    const int32 PrismDmg = int32(Prism.Primary);
    const int32 BareRemaining = FMath::Max(0, 100 - PrismDmg);
    const int32 ArmoredAbsorb = FMath::Min(PrismDmg, 25);
    const int32 ArmoredRemaining = FMath::Max(0, 100 - (PrismDmg - ArmoredAbsorb));
    TestEqual(TEXT("Bare target eliminated in 1 precision shot"), BareRemaining, 0);
    TestEqual(TEXT("25-armor target survives with 10 HP and 0 armor"), ArmoredRemaining, 10);

    // Verify ADS mode is Sights (RMB toggles sights, spends nothing) and only Chime/Veil have V utility.
    TestEqual(TEXT("SaltRun aim mode is Sights"), ArenaAim::Mode(SaltState), ArenaAim::EMode::Sights);
    TestEqual(TEXT("Chime secondary is utility-only (0 weapon damage)"), int32(Chime.Secondary), 0);
    TestEqual(TEXT("Veil secondary is utility-only (0 weapon damage)"), int32(Veil.Secondary), 0);

    // Verify PlayerContact rejects Heavy=true on SaltRun mode (zero hidden damage path).
    ASaltRunMode* Mode = World->SpawnActor<ASaltRunMode>();
    Mode->Match = SaltState;
    ASaltRunner* Runner = World->SpawnActor<ASaltRunner>();
    Runner->Kit = 2; // SaltPrism
    using namespace SaltBallistics;
    TestEqual(TEXT("Spark head hit"),Damage(0,28,true,1),60);
    TestEqual(TEXT("Wave head hit"),Damage(1,36,true,1),108);
    TestEqual(TEXT("Veil head hit"),Damage(8,34,true,1),85);
    TestTrue(TEXT("Rear strike"),RearStrike(FVector::ForwardVector,FVector::ForwardVector));
    TestFalse(TEXT("Side strike"),RearStrike(FVector::ForwardVector,FVector::RightVector));
    TestEqual(TEXT("Knife bonus"),Damage(7,55,true,1),110);
    ArenaAim::FFocus Focus;
    TestEqual(TEXT("Sniper scope"),Focus.Step(ArenaAim::EMode::Sights,2,true,true,.2f,90,true),24.f);
    TestEqual(TEXT("Marksman scope"),Focus.Step(ArenaAim::EMode::Sights,4,true,true,.2f,90,true),42.f);
    FBox Cone(ForceInit);
    for(int32 I=0;I<SaltShop::FanCount;++I) Cone+=Pellet(FVector::ForwardVector,I);
    TestTrue(TEXT("Buckshot spans both axes"),Cone.GetSize().Y>.1 && Cone.GetSize().Z>.1);
    TestEqual(TEXT("Eight pellets"),SaltShop::FanCount,8);
    const FVector Start(0,0,400), End(900,0,400);
    auto* Screen=SaltState->Panel(FVector(200,0,400),FVector(160,400,400),FLinearColor::White,0,true);
    auto* Solid=SaltState->Panel(FVector(450,0,400),FVector(20,400,400),FLinearColor::White,0,true);
    auto CheckPath=[&](FVector To,int32 Depth,bool Through){
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit,Start,To,ECC_Visibility);
        if(!TestTrue(TEXT("First contact"),Hit.GetComponent()==Screen)) return;
        const float Scale=SaltBallistics::PassCover(World,Runner,Start,To,Depth,Hit);
        TestTrue(TEXT("Only cross one tagged screen"),Hit.GetComponent()==(Through?Solid:Screen));
        TestTrue(TEXT("Scale only after exit"),Through ? Scale>0 && Scale<1 : Scale==1);
    };
    CheckPath(End,225,false);
    Screen->ComponentTags.Add(CoverTag);
    CheckPath(End,0,false);
    CheckPath(End,150,false);
    CheckPath(End,165,true);
    CheckPath(FVector(900,400,400),165,false);
    CheckPath(FVector(200,0,400),225,false);
    TestEqual(TEXT("SaltRun PlayerContact primary == 115"), Mode->PlayerContact(Runner, false), 115);
    TestEqual(TEXT("SaltRun PlayerContact heavy == 0 (hidden path rejected)"), Mode->PlayerContact(Runner, true), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltEconomyAndLoadoutTest,
    "ModArena.Salt.EconomyAndLoadout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSaltEconomyAndLoadoutTest::RunTest(const FString&)
{
    using namespace SaltShop;
    TestEqual(TEXT("Starting cash is $800"), StartingCash, 800);
    TestEqual(TEXT("Max cash cap is $16,000"), MaxCash, 16000);
    TestEqual(TEXT("Knife kill reward is $1500"), KillReward(Knot), 1500);
    TestEqual(TEXT("Shotgun kill reward is $900"), KillReward(Fold), 900);
    TestEqual(TEXT("SMG kill reward is $600"), KillReward(Skip), 600);
    TestEqual(TEXT("Rifle kill reward is $300"), KillReward(1), 300);
    TestEqual(TEXT("AWP kill reward is $100"), KillReward(2), 100);
    TestEqual(TEXT("Loss streak 0 is $1400"), LossBonus(0), 1400);
    TestEqual(TEXT("Loss streak 1 is $1900"), LossBonus(1), 1900);
    TestEqual(TEXT("Loss streak 2 is $2400"), LossBonus(2), 2400);
    TestEqual(TEXT("Loss streak 3 is $2900"), LossBonus(3), 2900);
    TestEqual(TEXT("Loss streak 4+ capped at $3400"), LossBonus(9), 3400);

    int32 Bal=0;
    TestTrue(TEXT("Trade Spark->Wave from $3000 leaves $300"), ArenaCatalog::Trade(TEXT("salt"),0,1,3000,Bal) && Bal==300);
    TestTrue(TEXT("Same-round refund Wave->Skip from $300 leaves $1750"), ArenaCatalog::Trade(TEXT("salt"),1,Skip,300,Bal) && Bal==1750);
    TestFalse(TEXT("Cannot afford SaltPrism on $800"), ArenaCatalog::Trade(TEXT("salt"),0,2,800,Bal));
    TestTrue(TEXT("Vest+Helmet costs $1000"), HelmetCost==1000 && ArmorCost==650 && HelmetUpgradeCost==350);
    TestTrue(TEXT("Grenades start empty and cost $300/$300/$200"), HECost==300 && SmokeCost==300 && FlashCost==200);
    TestTrue(TEXT("Primary/Sidearm/Knife disjoint"), IsPrimaryKit(1) && IsPrimaryKit(2) && IsSidearmKit(0) && IsSidearmKit(Veil) && IsKnifeKit(Knot));

    // Verify multi-slot switching preserves PrimaryKit and SidearmKit.
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* P=World->SpawnActor<ASaltRunner>();
    TestEqual(TEXT("Fresh runner starts at $800 with 0 grenades"), P->Credits, 800);
    TestEqual(TEXT("Fresh runner GrenadeMask is 0"), int32(P->GrenadeMask), 0);
    TestFalse(TEXT("Cannot equip empty primary slot"), P->EquipSlot(0));
    P->PrimaryKit=1; P->PrimaryAmmo.Equip(1); P->PrimaryAmmo.Loaded=17;
    P->SidearmKit=0; P->SidearmAmmo.Equip(0); P->SidearmAmmo.Loaded=9;
    P->StowedStarter=P->SidearmAmmo;
    P->Ammo=P->SidearmAmmo;
    TestTrue(TEXT("Equip primary slot"), P->EquipSlot(0) && P->Kit==1 && P->Ammo.Loaded==17);
    TestTrue(TEXT("Switch to knife"), P->EquipSlot(2) && P->Kit==Knot);
    TestTrue(TEXT("Switch to sidearm preserves ammo"), P->EquipSlot(1) && P->Kit==0 && P->Ammo.Loaded==9);
    TestTrue(TEXT("Switch back to primary preserves ammo"), P->EquipSlot(0) && P->Kit==1 && P->Ammo.Loaded==17);
    return true;
}
#endif
