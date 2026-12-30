#include "ArenaGear.h"
#include "Fortress.h"
#include "UI/ArenaUIStyle.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "ArenaSlotArt.h"
#include "ArenaTeamBots.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Conversion/CircuitMode.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif

namespace ArenaGear
{
constexpr int32 Slots=ArenaCatalog::Size;
constexpr int32 BaseSlots=ArenaCatalog::BaseSize;
constexpr int32 CircuitSlots=ArenaCatalog::CircuitSize;
static_assert(Slots==ArenaResources::Slots);
static_assert(FArenaRules::FullCatalog==(1u<<Slots)-1);
constexpr uint16 Shared=(1u<<Slots)-2; // Slot 0 is the permanent starter.
constexpr uint16 CircuitShared=(1u<<CircuitPlay::Minigun)|Shared; // Slots 1..8 + Minigun (10)
constexpr uint16 CircuitStarters=(1u<<CircuitPlay::Duet)|(1u<<CircuitPlay::ImpactHammer)|(1u<<CircuitPlay::Translocator);
constexpr uint8 ArmorMax=25;
constexpr int32 ArmorIndex=Slots-1;
constexpr int32 MinigunPadIndex=Slots; // Index 9 -> Minigun (slot 10) in Circuit, or BFG10K (slot 9) in Base Arena
constexpr uint8 BfgSlot=9;
constexpr float RespawnSeconds=12.f;

static int32 SlotCount(bool Circuit){ return Circuit?CircuitSlots:BaseSlots; }
static bool HasBfgPad(const AArenaState* S)
{
    if(!S || ArenaCatalog::IsCircuit(S) || S->Rules.CatalogMask!=FArenaRules::FullCatalog) return false;
    return S->Layout=="LongestYard" || S->Layout=="CampingGrounds" || S->Layout=="SpaceCTF" || S->Layout=="Orbital";
}
static bool SlotAllowed(const AArenaState* S,uint8 Slot)
{
    if(!S) return false;
    if(ArenaCatalog::IsCircuit(S)) return Slot<CircuitSlots && (Slot>=Slots || S->Rules.AllowsSlot(Slot));
    if(Slot==BfgSlot) return S->ClanArenaGame() || HasBfgPad(S);
    return Slot<Slots && S->Rules.AllowsSlot(Slot);
}

// On stock Foundry start 3 reaches Prism in 0.33s. A straight run from
// the player's start takes about two seconds. Open it for everyone together.
constexpr uint8 PrismSlot=7;

// The blue tower has a second copy of the red tower's weapon. Its own
// replicated pad bit and refill clock allow simultaneous opposing pickups.
constexpr int32 BlueSniperIndex=MinigunPadIndex+1;
constexpr uint16 BlueSniperBit=1u<<15;
constexpr int32 BlueApproach=BlueSniperIndex+1,RedApproach=BlueSniperIndex+2;
static_assert(CircuitSlots<=13 && BaseSlots<=13);
static uint8 SniperSlot(bool Circuit){return Circuit?uint8(CircuitPlay::Needle):PrismSlot;}

struct FWeaponPad
{
    uint8 Slot;
    uint16 Bit;
};

static FWeaponPad WeaponPad(int32 Index,bool Circuit,bool Fort=false)
{
    // Only one map is active, so the second gallery reuses the tower copy's bit.
    if(Index==BlueSniperIndex) return {Fort?uint8(CircuitPlay::Minigun):SniperSlot(Circuit),BlueSniperBit};
    if(Index==BlueApproach) return {5,1u<<14};
    if(Index==RedApproach) return {6,1u<<13};
    const uint8 Slot=Index==MinigunPadIndex?(Circuit?uint8(CircuitPlay::Minigun):BfgSlot):uint8(Index+1);
    return {Slot,uint16(1u<<Slot)};
}

FVector FacingSniperPoint(double Side)
{
    return {Side<0?-4780.:4780.,690,76};
}

int32 SupplyGain(const FString& Map,int32 Health)
{
    const bool Keg=Map=="FacingWorlds";
    const int32 Cap=Keg?199:100;
    return Health<=0 || Health>=Cap?0:FMath::Min(Keg?100:35,Cap-Health);
}

float SupplyDelay(const FString& Map)
{
    // Match the Mega Health cadence for the exposed bridge reward.
    return Map=="FacingWorlds"?35.f:9.f;
}

static float PrismOpening(bool SoloDM,const FString& Layout,int32 Rivals,const FArenaRules& Rules)
{
    if(!SoloDM || Layout!="Foundry" || Rivals<2 || Rivals>ArenaTeams::MaxBots ||
       Rules.Title!="FOUNDRY" || Rules.Switches || Rules.CatalogMask!=FArenaRules::FullCatalog ||
       !Rules.CatalogArt.IsEmpty() || Rules.Resources.Mask) return 0.f;
    return 2.25f;
}

bool Enabled(const AArenaState* S)
{
    return S && S->Ready && S->bFromLobby && !S->bLobbyOpen && S->Winner<0 &&
           (S->GameModeClass==AArenaMode::StaticClass() || ArenaCatalog::IsCircuit(S)) && S->Rules.Title!="SURGE" &&
           S->PlaylistRules().bStandardArena &&
           (S->Layout=="Foundry" || S->Layout=="PumpHouse" || S->Layout=="Spillway" ||
            FFortressMap::IsFortressLayout(S->Layout) || S->Layout=="Orbital" ||
            S->Layout=="LongestYard" || S->Layout=="CampingGrounds" || S->Layout=="SpaceCTF" ||
            S->Layout=="Deck16" || S->Layout=="FacingWorlds" || S->Layout=="Morpheus" ||
            S->Layout.StartsWith(TEXT("Custom_")));
}

FVector Point(const FString& Map,int32 Index,bool Circuit)
{
    if(Map=="2Fort"){
        // Clear the waterline, leaving the armour on the bridge's south curb.
        if(Index==ArmorIndex) return {0,-230,436};
        if(Index==MinigunPadIndex) return {-3140,0,926};
        if(Index==BlueSniperIndex) return {3140,0,926};
        static const FVector Banks[]={{-1680,750,436},{1680,-750,436},{-3080,-830,524},{3080,830,524},
            {-3100,760,926},{3100,-760,926},{-3080,880,76},{3080,-880,76}};
        return Banks[FMath::Clamp(Index,0,7)];
    }
    // 76 cm above each upper route. The health case occupies the floor below.
    if(Map=="Orbital"){
        if(Index==ArmorIndex) return {0,1450,276};
        if(Index==MinigunPadIndex) return {0,0,580};
        static const FVector OrbitalSpots[]={
            {0,-420,76}, {0,420,76},
            {-520,-520,76}, {520,520,76},
            {-520,520,76}, {520,-520,76},
            {0,-1450,276}, {-1150,-220,276}
        };
        return OrbitalSpots[FMath::Clamp(Index,0,7)];
    }
    if(Map=="LongestYard"){
        if(Index==ArmorIndex) return {0,0,476};
        if(Index==MinigunPadIndex) return {1240,0,756};
        static const FVector YardSpots[]={
            {-720,-340,76}, {-720,340,76},
            {-1240,-420,256}, {-1240,420,256},
            {720,-340,76}, {720,340,76},
            {1240,0,476}, {0,-1140,396}
        };
        return YardSpots[FMath::Clamp(Index,0,7)];
    }
    if(Map=="CampingGrounds"){
        if(Index==ArmorIndex) return {0,-1080,456};
        if(Index==MinigunPadIndex) return {0,1080,456};
        static const FVector CampSpots[]={
            {-860,0,76}, {860,0,76},
            {-1160,-760,336}, {1160,760,336},
            {-1160,760,336}, {1160,-760,336},
            {0,0,336}, {0,540,76}
        };
        return CampSpots[FMath::Clamp(Index,0,7)];
    }
    if(Map=="SpaceCTF"){
        if(Index==ArmorIndex) return {0,0,356};
        if(Index==MinigunPadIndex) return {0,0,676};
        static const FVector SpaceSpots[]={
            {-1520,-420,76}, {1520,420,76},
            {-1520,420,76}, {1520,-420,76},
            {-840,-560,216}, {840,560,216},
            {-840,560,216}, {840,-560,216}
        };
        return SpaceSpots[FMath::Clamp(Index,0,7)];
    }
    if(Map=="Deck16"){
        if(Index==ArmorIndex) return {0,960,416};
        if(Index==MinigunPadIndex) return {920,0,416};
        static const FVector DeckSpots[]={
            {-920,-440,76}, {-920,440,76},
            {920,-440,76}, {920,440,76},
            {-920,0,416}, {0,-960,416},
            {520,520,416}, {-520,-520,416}
        };
        return DeckSpots[FMath::Clamp(Index,0,7)];
    }
    if(Map=="FacingWorlds"){
        if(Index==BlueSniperIndex) return FacingSniperPoint(1.);
        if(Index==SniperSlot(Circuit)-1) return FacingSniperPoint(-1.);
        if(Index==ArmorIndex) return {0,1080,756};
        if(Index==MinigunPadIndex) return {4140,310,1316};
        if(Index==BlueApproach) return {3120,-1050,76};
        if(Index==RedApproach) return {-3120,1050,76};
        // Each floor route has a counterpart across the fissure. The two
        // profiles exchange slots 4 and 7 to keep the long gun on its pad.
        static const FVector FaceSpots[]={
            {-4250,-710,76}, {4250,-710,76},
            {-4250,710,76}, {4250,710,76},
            {-3120,-1050,76}, {3120,1050,76},
            {4250,710,76}, {0,-570,756}
        };
        return FaceSpots[FMath::Clamp(Index,0,7)];
    }
    if(Map=="Morpheus"){
        if(Index==ArmorIndex) return {1500,-1000,-84};
        if(Index==MinigunPadIndex) return {650,950,196};
        static const FVector MorphSpots[]={
            {1500,-1250,-84}, {480,-950,196}, {1600,-1300,196}, {650,1180,196},
            {-430,1180,196}, {-1600,-700,496}, {-1200,-600,776}, {-200,1400,476}
        };
        return MorphSpots[FMath::Clamp(Index,0,7)];
    }
    if(Index==MinigunPadIndex){
        // Leave the central medkit clear, including its collection radius.
        if(Circuit && (Map=="Foundry" || Map=="PumpHouse" || Map=="Spillway")) return {200,160,76};
        if(Map=="Sunlock") return {0,420,76};
        if(Map=="Cableworks") return {0,-420,76};
        return {0,0,76};
    }
    if(Index==ArmorIndex){
        if(Map=="PumpHouse") return {0,1390,376};
        if(Map=="Spillway") return {0,-1190,388};
        if(Map=="Sunlock") return {0,0,436};
        if(Map=="Cableworks") return {0,0,496};
        return {0,941,356};
    }
    if(Index>=2 && Index<ArmorIndex){
        const double Reach=Map=="Foundry"?950.:Map=="PumpHouse"?1370.:Map=="Spillway"?1400.:1300.;
        // Keep Pump House's mirrored pairs in the aisle clear of both west stairs.
        const double Wing=Map=="Foundry"?530.:Map=="PumpHouse"?670.:Map=="Spillway"?780.:1170.;
        const double Sign=(Index%2)?-1.:1.;
        if(Index<=3) return {Sign*Reach,Sign*Wing,76};
        if(Index<=5) return {Sign*Reach,-Sign*Wing,76};
        return {Sign*Reach*.63,0.,76};
    }
    if(Map=="Sunlock") return {0,Index?1900.:-1110.,76};
    if(Map=="Cableworks") return {0,Index?820.:-1690.,76};
    const double Distance=Map=="PumpHouse"?525.:Map=="Spillway"?480.:370.;
    return {0,Index?Distance:-Distance,76};
}

bool Eligible(const AArenaRunner* Hero,const AArenaState* S)
{
    if(!Enabled(S) || S->Warmup>0 || !Hero || Hero->Health<=0 || Hero->Frozen) return false;
    const auto* Card=Hero->Scorecard();
    if(!Card || Card->IsOnlyASpectator() || (S->bRunnerDeathmatch && Card->IsInactive())) return false;
    if(Hero->IsPlayerControlled()) return true;
    if(!Hero->GetController() || !Card->IsABot()) return false;
    const auto Kind=S->PlaylistRules().Kind;
    return S->TeamGame() || ((Kind==EArenaPlaylistKind::Deathmatch || Kind==EArenaPlaylistKind::Duel) &&
        (S->GameModeClass==AArenaMode::StaticClass() || ArenaCatalog::IsCircuit(S)) &&
        (S->GetNetMode()==NM_Standalone || (S->bRunnerDeathmatch && S->HasAuthority())));
}

int32 Recharge(FArenaGearState& Bag)
{
    const int32 Gain=ArmorMax-Bag.Armor;
    if(Gain<=0) return 0;
    Bag.Armor=ArmorMax;
    return Gain;
}

int32 DamageAfterArmor(FArenaGearState& Bag,int32 Damage)
{
    if(Damage<=0) return 0;
    // Round the armor share upward, without multiplying a potentially large hit.
    const int32 Blocked=FMath::Min<int32>(Bag.Armor,Damage-Damage/3);
    Bag.Armor-=Blocked;
    return Damage-Blocked;
}

UStaticMeshComponent* CreateArmor(AArenaState* State)
{
    const bool bArmorProof=FParse::Param(FCommandLine::Get(),TEXT("ArmorProof"));
    const TCHAR* RosterPath=TEXT("/Game/Pickups/Roster/SM_Pickup_Armor");
    const TCHAR* LegacyPath=TEXT("/Game/Pickups/Aegis/SM_Aegis");
    const TCHAR* Path=(!bArmorProof && FPackageName::DoesPackageExist(RosterPath))?RosterPath:LegacyPath;
    UStaticMesh* Mesh=FPackageName::DoesPackageExist(Path)?LoadObject<UStaticMesh>(nullptr,Path):nullptr;
    if(!Mesh){
        UE_LOG(LogTemp,Warning,TEXT("AEGIS mesh unavailable, using a marker"));
        return State->Panel(Point(State->Layout,ArmorIndex),{32,12,40},{.18f,1,.72f},1.8f,false);
    }
    auto* Part=NewObject<UStaticMeshComponent>(State);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetStaticMesh(Mesh);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("AEGIS ready map=%s at=%s"),*State->Layout,*Point(State->Layout,ArmorIndex).ToString());
    return Part;
}

static float RefillDelay(uint8 Slot,bool Circuit,const ArenaResources::FPolicy& Policy)
{
    // Slot 9 is armor, outside the nine indexed action slots. Slot 8
    // retains its longer stock timer unless explicitly configured.
    if(!Circuit && Slot>0 && Slot<Slots && (Policy.Mask&(1<<Slot))) return float(Policy.Seconds[Slot]);
    return Slot==8?35.f:RespawnSeconds;
}

bool Give(FArenaGearState& Bag,uint8 Slot,bool Circuit=false,const ArenaResources::FPolicy& Policy={})
{
    const int32 MaxSlots=SlotCount(Circuit);
    if(!Slot || Slot>=MaxSlots) return false;
    const bool Custom=!Circuit && Policy.Mask!=0;
    if(Custom && !(Policy.Mask&(1<<Slot))) return false;
    const uint8 Max=Custom?uint8(Policy.Charges[Slot]):(Circuit?ArenaCatalog::Circuit:ArenaCatalog::Base)[Slot].MaxCharge;
    if((Bag.Owned&(1<<Slot)) && Bag.Charge[Slot]>=Max) return false;
    Bag.Owned|=1<<Slot;
    Bag.Charge[Slot]=Max;
    return true;
}

bool Choose(FArenaGearState& Bag,uint8 Slot)
{
    if(Slot>=CircuitSlots || Slot==Bag.Selected || !(Bag.Owned&(1<<Slot))) return false;
    Bag.Previous=Bag.Selected;
    Bag.Selected=Slot;
    return true;
}

uint8 Cycle(const FArenaGearState& Bag,int32 Direction)
{
    const int32 MaxSlots=CircuitSlots;
    for(int32 I=1;I<MaxSlots;++I){
        const int32 Next=(Bag.Selected+Direction*I+MaxSlots)%MaxSlots;
        if(Bag.Owned&(1<<Next)) return uint8(Next);
    }
    return Bag.Selected;
}
}

UArenaGear::UArenaGear()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
}

void UArenaGear::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UArenaGear,Inventory,COND_OwnerOnly);
    DOREPLIFETIME(UArenaGear,Equipped);
    DOREPLIFETIME(UArenaGear,bDualWield);
    DOREPLIFETIME_CONDITION(UArenaGear,LoadState,COND_SkipOwner);
}

void UArenaGear::SyncEquipped(bool ResetDuet)
{
    if(ResetDuet || Equipped!=Inventory.Selected){
        bHasCommittedDuetShot=bCommittedDuetLeft=false;
        Inventory.bDuetFlip=false;
    }
    Equipped=Inventory.Selected;
}

void UArenaGear::PredictDuetShot()
{
    if(IsDualWielding() && DisplaySlot()==CircuitPlay::Duet){
        bDuetAttemptOdd=!bDuetAttemptOdd;
        PredictedDuetLeft=bDuetAttemptOdd==Local.bDuetFlip;
    }
}

void UArenaGear::ReconcileDuet(bool AttemptOdd)
{
    if(!Inventory.bDualDuet || Equipped!=CircuitPlay::Duet) return;
    // An odd number of accepted shots ends on the right. Owner-only
    // inventory carries the difference, even with newer requests in flight.
    Inventory.bDuetFlip=AttemptOdd!=(bHasCommittedDuetShot && !bCommittedDuetLeft);
}

void UArenaGear::CommitDuetShot()
{
    // PlayCore has validated the cast. Start every paired equip on the right.
    bCommittedDuetLeft=Inventory.bDualDuet && bHasCommittedDuetShot && !bCommittedDuetLeft;
    bHasCommittedDuetShot=Inventory.bDualDuet;
}

bool UArenaGear::GrantDualDuet()
{
    auto* Hero=Cast<AArenaRunner>(GetOwner());
    if(!Hero || !Hero->HasAuthority() || Inventory.bDualDuet) return false;
    Inventory.bDualDuet=true;
    Inventory.Charge[CircuitPlay::Duet]=uint8(FMath::Min<int32>(99,Inventory.Charge[CircuitPlay::Duet]+20));
    bDualWield=true;
    bHasCommittedDuetShot=bCommittedDuetLeft=false;
    ReceiveInventory();
    Hero->ForceNetUpdate();
    return true;
}

void UArenaGear::ResetFor(AArenaRunner* Hero)
{
    if(!Hero || !Hero->HasAuthority()) return;
    auto* Gear=Hero->FindComponentByClass<UArenaGear>();
    if(!Gear) return;
    const uint32 Life=Gear->Inventory.Life+1;
    Hero->LastAccepted=-1;
    Gear->Inventory=FArenaGearState();
    Gear->Inventory.Life=Life;
    Gear->bDualWield=false;
    const auto* S=Hero->GetWorld()?Hero->GetWorld()->GetGameState<AArenaState>():nullptr;
    if(ArenaCatalog::IsCircuit(S)){
        Gear->Inventory.Owned=ArenaGear::CircuitStarters;
    }else if(S && S->ClanArenaGame()){
        // Clan Arena: spawn fully stocked with every Base Arena weapon + 100 armor.
        Gear->Inventory.Owned=uint16((1u<<ArenaCatalog::BaseSize)-1u);
        for(int32 I=0;I<ArenaCatalog::BaseSize;++I) Gear->Inventory.Charge[I]=ArenaCatalog::Base[I].MaxCharge;
        Gear->Inventory.Armor=100;
        Gear->Inventory.Selected=5; // Rocket Launcher ready on spawn
    }
    Gear->SyncEquipped(true);
    Gear->ReceiveInventory();
    Hero->ForceNetUpdate();
}

void UArenaGear::ReceiveInventory()
{
    if(Local.Life!=Inventory.Life || (RequestId==Inventory.Ack &&
       (Local.bDualDuet!=Inventory.bDualDuet || Local.Selected!=Inventory.Selected))){
        PredictedDuetLeft.Reset();
        bDuetAttemptOdd=false;
    }
    if(Local.Life!=Inventory.Life){
        RequestId=Inventory.Ack;
        LoadState=0;
        LoadExpiry=NextCircuitHold=0.;
        if(auto* P=Cast<AArenaRunner>(GetOwner())){
            P->CircuitTrigger.Reset(Inventory.Selected);
            P->NextPulse=0;
            P->Flash=0;
        }
        CueLeft=0;
        ArmorCue=0;
        Local=Inventory;
        return;
    }
    if(Inventory.Armor>Local.Armor){
        ArmorGained=Inventory.Armor-Local.Armor;
        ArmorCue=2.1f;
    }
    Local.Armor=Inventory.Armor;
    FMemory::Memcpy(Local.Charge,Inventory.Charge,sizeof(Local.Charge));
    const uint16 Added=Inventory.Owned & ~Local.Owned;
    if(Added){
        for(int32 Index=1;Index<ArenaGear::CircuitSlots;++Index) if(Added&(1<<Index)) Recent=uint8(Index);
        CueLeft=2.1f;
    }
    // An older acknowledgement may grant new ownership without undoing a newer
    // visual selection. The last reply is authoritative even for a denied choice.
    if(RequestId==Inventory.Ack) Local=Inventory;
    else Local.Owned=Inventory.Owned;
}

int32 UArenaGear::Absorb(AArenaRunner* Hero,int32 Damage)
{
    if(!Hero || !Hero->HasAuthority() || Damage<=0) return Damage;
    auto* Gear=Hero->FindComponentByClass<UArenaGear>();
    if(!Gear || !Gear->Inventory.Armor) return Damage;
    const int32 HealthDamage=ArenaGear::DamageAfterArmor(Gear->Inventory,Damage);
    if(auto* Mode=Hero->GetWorld()->GetAuthGameMode<AArenaMode>())
        Mode->Record(TEXT("impact.armor"),Hero,Damage-HealthDamage);
    Gear->ReceiveInventory();
    Hero->ForceNetUpdate();
    return HealthDamage;
}

static int32 Remaining(const FArenaGearState& Bag,uint8 Slot,bool Circuit=false)
{
    if(Slot>=ArenaGear::SlotCount(Circuit)) return 0;
    if(!(Bag.Owned&(1<<Slot))) return 0;
    return (Circuit?ArenaCatalog::Circuit:ArenaCatalog::Base)[Slot].MaxCharge?int32(Bag.Charge[Slot]):-1;
}

int32 UArenaGear::Charges(uint8 Slot) const
{
    return Remaining(GetOwner()->HasAuthority()?Inventory:Local,Slot,ArenaCatalog::IsCircuit(GetWorld()->GetGameState<AArenaState>()));
}

float UArenaGear::Delay(const AArenaRunner* Hero,bool Heavy)
{
    const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
    const uint8 Slot=Gear?(Hero->HasAuthority()?Gear->Equipped:Gear->Local.Selected):0;
    const auto* State=Hero->GetWorld()->GetGameState<AArenaState>();
    const float HasteScale=(Hero && Hero->HasteTime>0.f)?0.74f:1.f;
    if(ArenaCatalog::IsCircuit(State)){
        const float DualScale=(Slot==CircuitPlay::Duet && Gear && Gear->IsDualWielding())?0.55f:1.f;
        return CircuitPlay::Rule(Slot,Heavy).DelayMS*.001f*HasteScale*DualScale;
    }
    const auto& Active=ArenaCatalog::View(State,Slot,ArenaCatalog::Kit(Hero));
    const float Primary=Active.DelayMS*.001f;
    // The fixed rail variants use their primary interval even though the
    // server routes the shot through its heavy damage channel.
    if(State && State->BeamGame()) return Primary*HasteScale;
    // Do not let the shared alternate delay speed up slow Relay launchers.
    const float Alternate=Heavy && ArenaCatalog::Profile(State)==TEXT("relay")?FMath::Max(.67f,Primary):.67f;
    const float Stock=Heavy && (!Slot || Active.Priority==0)?Alternate:Primary;
    const float Base=State && !State->Rules.IntervalsMS.IsEmpty() && ArenaCatalog::Profile(State)==TEXT("arena")?
        ArenaIntervals::Period(State->Rules.IntervalsMS,Slot,Heavy,Stock):Stock;
    return Base*HasteScale;
}

uint8 ArenaGear::PickForBot(const FArenaGearState& Bag,double Distance,bool Circuit)
{
    const auto* Items=Circuit?ArenaCatalog::Circuit:ArenaCatalog::Base;
    // Pulse remains a usable fallback even if every carried upgrade is out of range.
    uint8 Best=0;
    const int32 Limit=ArenaGear::SlotCount(Circuit);
    for(uint8 Slot=1;Slot<Limit;++Slot){
        const auto& Item=Items[Slot];
        if(Item.Priority>Items[Best].Priority && Distance<=Item.BotRange && Remaining(Bag,Slot,Circuit)!=0)
            Best=Slot;
    }
    return Best;
}

void UArenaGear::SelectForBot(double Distance)
{
    auto* Hero=Cast<AArenaRunner>(GetOwner());
    if(!Hero || !Hero->HasAuthority() || !Hero->Scorecard() || !Hero->Scorecard()->IsABot() ||
       !ArenaGear::Eligible(Hero,GetWorld()->GetGameState<AArenaState>())) return;
    const uint8 Pick=ArenaGear::PickForBot(Inventory,Distance,ArenaCatalog::IsCircuit(GetWorld()->GetGameState<AArenaState>()));
    if(ArenaGear::Choose(Inventory,Pick)){
        SyncEquipped();
        ReceiveInventory();
        Hero->ForceNetUpdate();
    }
}

bool UArenaGear::SelectBotSlot(uint8 Slot)
{
    auto* Hero=Cast<AArenaRunner>(GetOwner());
    if(!Hero || !Hero->HasAuthority() || !Hero->Scorecard() || !Hero->Scorecard()->IsABot()) return false;
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(!ArenaGear::Eligible(Hero,S) || !ArenaGear::SlotAllowed(S,Slot) || Charges(Slot)==0) return false;
    if(Equipped==Slot) return true;
    if(!ArenaGear::Choose(Inventory,Slot)) return false;
    SyncEquipped();
    ReceiveInventory();
    Hero->ForceNetUpdate();
    return true;
}

bool UArenaGearPool::FacingSniperReady(double Side) const
{
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || S->Layout!="FacingWorlds" || !Active) return false;
    const bool Circuit=ArenaCatalog::IsCircuit(S);
    const auto Pad=ArenaGear::WeaponPad(Side<0?ArenaGear::SniperSlot(Circuit)-1:ArenaGear::BlueSniperIndex,Circuit);
    return ArenaGear::SlotAllowed(S,Pad.Slot) && (Available&Pad.Bit)!=0;
}

bool UArenaGearPool::BotDetour(ACharacter* Pawn,FVector& Goal,float Dt,FArenaBotSupply& Trip,
                              const FArenaGearState* DuelBag,const AActor* Rig) const
{
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || !S->HasAuthority() || !ArenaGear::Enabled(S) || S->Warmup>0 || !Pawn) return false;
    const FVector At=Pawn->GetActorLocation();
    const bool Circuit=ArenaCatalog::IsCircuit(S);
    const uint8 Sniper=ArenaGear::SniperSlot(Circuit);
    const bool Facing=S->Layout=="FacingWorlds";
    auto PadFor=[&](uint8 Slot)->int32{
        if(Facing && At.X>0 && Slot==Sniper) return ArenaGear::BlueSniperIndex;
        if(Facing && At.X>0 && Slot==5) return ArenaGear::BlueApproach;
        if(Facing && At.X<0 && Slot==6) return ArenaGear::RedApproach;
        return Slot-1;
    };
    uint16 Nearby=Available;
    if(Facing){
        for(uint8 Slot:{Sniper,uint8(5),uint8(6)}){
            Nearby&=~(1u<<Slot);
            if(Available&ArenaGear::WeaponPad(PadFor(Slot),Circuit).Bit) Nearby|=1u<<Slot;
        }
    }
    if(!Trip.CanSeek(Dt,Nearby)) return false;
    auto ItemFor=[&](uint8 Slot){return ArenaGear::Point(S->Layout,PadFor(Slot),Circuit);};
    if(!DuelBag){
        const auto* Hero=Cast<AArenaRunner>(Pawn);
        if(!ArenaGear::Eligible(Hero,S) || !Hero->Scorecard()->IsABot()) return false;
        const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
        if(!Gear) return false;
        DuelBag=&Gear->Inventory;
    }
    const FVector Heading=(Goal-At).GetSafeNormal2D();
    const bool Capture=S->Playlist==TEXT("CTF");
    uint8 Pick=Trip.Slot;
    if(Trip.Scan<=0){
        Trip.Scan=.12f;
        double Best=Capture?300.:920.;
        Pick=0;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaSupply),false,Pawn);
        if(Rig) Q.AddIgnoredActor(Rig);
        const double RemainingRoute=FVector::Dist2D(At,Goal);
        for(uint8 I=1;I<ArenaGear::Slots;++I){
            if(!S->Rules.AllowsSlot(I) || (Trip.Slot && I!=Trip.Slot) || !(Nearby&(1<<I)) || Remaining(*DuelBag,I,Circuit)!=0) continue;
            const FVector Item=ItemFor(I);
            const FVector Delta=Item-At;
            if(FMath::Abs(Delta.Z)>65 || (Delta|Heading)<0 || (Capture && Delta.Size2D()>RemainingRoute)) continue;
            const double Cost=Delta.Size2D()+.7*(FVector::Dist2D(Item,Goal)-RemainingRoute+Delta.Size2D());
            if(Cost>=Best || GetWorld()->LineTraceTestByChannel(At,Item,ECC_Visibility,Q) ||
               GetWorld()->SweepTestByChannel(At,Item,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(32),Q)) continue;
            Best=Cost; Pick=I;
        }
    }
    const FVector Item=Pick?ItemFor(Pick):At;
    if(!Trip.Advance(Pick,FVector::Dist2D(At,Item),Dt)) return false;
    Goal=Item-FVector(0,0,76);
    return true;
}

bool ArenaGear::Spend(FArenaGearState& Bag,bool Circuit,bool Alternate)
{
    const uint8 Slot=Bag.Selected;
    if(Remaining(Bag,Slot,Circuit)==0){
        Choose(Bag,0);
        return false;
    }
    if(Circuit) return CircuitPlay::Spend(Slot,Alternate,Bag.Charge[Slot]);
    if(ArenaCatalog::Base[Slot].MaxCharge) --Bag.Charge[Slot];
    return true;
}

bool UArenaGear::Commit(AArenaRunner* Hero,bool Alternate)
{
    auto* Gear=Hero->FindComponentByClass<UArenaGear>();
    const bool Circuit=ArenaCatalog::IsCircuit(Hero->GetWorld()->GetGameState<AArenaState>());
    if(Circuit){
        const auto* Mode=Hero->GetWorld()->GetAuthGameMode<AArenaMode>();
        if(!Gear || !Mode || !Mode->CircuitCapacity(Gear->Equipped,Alternate)) return false;
    }
    if(!Gear || !Gear->Equipped) return true;
    auto& Bag=Gear->Inventory;
    const uint8 Slot=Gear->Equipped;
    const auto* Session=Hero->GetWorld()->GetGameState<AArenaState>();
    if(!Hero->HasAuthority() || !Session || !ArenaGear::SlotAllowed(Session,Slot) || Bag.Selected!=Slot ||
        !(Bag.Owned&(1<<Slot)) || !ArenaGear::Eligible(Hero,Session)) return false;
    if(!Circuit && !ArenaCatalog::Base[Slot].MaxCharge) return true;
    if(Circuit && !ArenaCatalog::Circuit[Slot].MaxCharge) return true;
    const bool Charged=ArenaGear::Spend(Bag,Circuit,Alternate);
    Gear->SyncEquipped();
    Gear->ReceiveInventory();
    Hero->ForceNetUpdate();
    return Charged;
}

bool UArenaGear::SpendCharges(uint8 Slot,uint8 Count)
{
    auto* Hero=Cast<AArenaRunner>(GetOwner());
    const auto* S=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!Hero || !Hero->HasAuthority() || Slot>=ArenaGear::SlotCount(ArenaCatalog::IsCircuit(S)) || Count==0) return false;
    if(Inventory.Selected!=Slot || !(Inventory.Owned&(1<<Slot)) || Inventory.Charge[Slot]<Count) return false;
    Inventory.Charge[Slot]-=Count;
    SyncEquipped();
    ReceiveInventory();
    Hero->ForceNetUpdate();
    return true;
}

bool UArenaGear::Grant(uint8 Slot)
{
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(!GetOwner()->HasAuthority() || !S || !ArenaGear::SlotAllowed(S,Slot) ||
       !ArenaGear::Give(Inventory,Slot,ArenaCatalog::IsCircuit(S),S->Rules.Resources)) return false;
    ReceiveInventory();
    GetOwner()->ForceNetUpdate();
    return true;
}

ArenaView::FLoadCue UArenaGear::LoadCue() const
{
    const auto* Hero=Cast<AArenaRunner>(GetOwner());
    if(!Hero || Hero->Health<=0 || Hero->Frozen) return {};
    const bool Own=Hero->IsLocallyControlled() && Hero->IsPlayerControlled();
    const uint8 Slot=Own?DisplaySlot():Equipped;
    const bool Wisp=Slot==CircuitPlay::Wisp;
    if(!Wisp && Slot!=CircuitPlay::Vault) return {};
    if(Own){
        const auto& Trigger=Hero->CircuitTrigger;
        const int32 Count=Wisp?Trigger.LoadedCount:Trigger.BioChargeCount;
        if(Count>0) return {uint8(Count),false,false};
        // Component ticks need not precede the owner's camera update.
        // Sample the deadline directly so both views clear in the same tick.
        if(!(LoadState&ReleasedBit) || GetWorld()->GetTimeSeconds()>=LoadExpiry) return {};
    }
    if(bool(LoadState&WispBit)!=Wisp) return {};
    return {uint8(LoadState&7),bool(LoadState&ReleasedBit),bool(LoadState&GrenadesBit)};
}

void UArenaGear::PublishCircuitHold(uint8 Slot,uint8 Count)
{
    // The owner reads the local trigger directly. Send only transitions.
    if(Local.Life && GetOwner()->GetNetMode()!=NM_Standalone) ServerCircuitHold(Slot,Count,Local.Life);
}

void UArenaGear::ServerCircuitHold_Implementation(uint8 Slot,uint8 Count,uint32 Life)
{
    const bool Wisp=Slot==CircuitPlay::Wisp;
    if((!Wisp && Slot!=CircuitPlay::Vault) || !Life || Life!=Inventory.Life || Equipped!=Slot ||
       Inventory.Selected!=Slot || (LoadState&ReleasedBit)) return;
    const uint8 Current=LoadState&7;
    if(Count==Current || (Current && bool(LoadState&WispBit)!=Wisp)) return;
    auto* Hero=Cast<AArenaRunner>(GetOwner());
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    if(!Hero || !Hero->HasAuthority() || !Hero->IsPlayerControlled() || !ArenaCatalog::IsCircuit(State) ||
       !ArenaGear::Eligible(Hero,State) || !ArenaGear::SlotAllowed(State,Slot) ||
       (Mode && (Mode->Match!=State || !Mode->Players.Contains(Hero) || !Mode->AllowContact(Hero)))) return;
    if(Count){
        // The final level auto-fires. Only the accepted volley can publish it.
        using FTrigger=CircuitPlay::FTriggerState;
        const int32 Cap=Wisp?FMath::Min(Charges(Slot),FTrigger::MaxRocketLoad):
            FMath::Min(2*Charges(Slot),FTrigger::MaxBioCharge);
        const double Now=GetWorld()->GetTimeSeconds();
        // A cancelled hold can restart immediately. Throttle only increases
        // within a hold, or the peer misses every level after a fast restart.
        if(Count>=Cap || Count<Current || (!Current?Count!=1:Now<NextCircuitHold)) return;
        const double Step=Wisp?FTrigger::RocketLoadIntervalSec:FTrigger::BioChargeIntervalSec;
        NextCircuitHold=Now+.5*Step;
        LoadExpiry=Now+2.*Step;
    }
    LoadState=Count && Wisp?WispBit|Count:Count;
    Hero->ForceNetUpdate();
}

void UArenaGear::ShowLoadRelease(uint8 Slot,uint8 Count,bool Grenades)
{
    const bool Authority=GetOwner()->HasAuthority();
    const bool Wisp=Slot==CircuitPlay::Wisp;
    if((!Wisp && Slot!=CircuitPlay::Vault) || !Count || (Authority?Equipped:DisplaySlot())!=Slot ||
       Count>(Wisp?CircuitPlay::FTriggerState::MaxRocketLoad:CircuitPlay::FTriggerState::MaxBioCharge) ||
       (Grenades && (!Wisp || Count!=CircuitPlay::Rule(Slot,true).Count))) return;
    // Retain the exact release count through the input reset, including
    // auto-fire on the last round and the independent grenade volley.
    LoadState=ReleasedBit|Count|(Wisp?WispBit:0)|(Grenades?GrenadesBit:0);
    LoadExpiry=GetWorld()->GetTimeSeconds()+.18;
    if(Authority) GetOwner()->ForceNetUpdate();
}

void UArenaGear::ExpireLoad(const AArenaRunner* Hero,const AArenaState* State)
{
    const bool Authority=Hero->HasAuthority();
    const uint8 Slot=(LoadState&WispBit)?CircuitPlay::Wisp:CircuitPlay::Vault;
    if((Authority?Equipped:DisplaySlot())==Slot && ArenaCatalog::IsCircuit(State) &&
       Hero->Health>0 && !Hero->Frozen && State->Winner<0 && !State->bLobbyOpen && State->Warmup<=0 &&
       GetWorld()->GetTimeSeconds()<LoadExpiry) return;
    LoadState=0;
    if(Authority) GetOwner()->ForceNetUpdate();
}

void UArenaGear::ServerSelect_Implementation(uint8 Slot,uint32 Life,uint32 Request)
{
    if(Life!=Inventory.Life || Request<=Inventory.Ack) return;
    const auto* Hero=Cast<AArenaRunner>(GetOwner());
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(S && ArenaGear::SlotAllowed(S,Slot) && ArenaGear::Eligible(Hero,S))
        ArenaGear::Choose(Inventory,Slot);
    Inventory.Ack=Request;
    SyncEquipped();
    if(Equipped!=((LoadState&WispBit)?CircuitPlay::Wisp:CircuitPlay::Vault)) LoadState=0;
    if(Hero && Hero->IsLocallyControlled()) ReceiveInventory();
    GetOwner()->ForceNetUpdate();
}

void UArenaGear::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,Type,Fn);
    auto* Hero=Cast<AArenaRunner>(GetOwner());
    if(Hero && LoadState && (Hero->HasAuthority() || Hero->IsLocallyControlled()))
        ExpireLoad(Hero,GetWorld()->GetGameState<AArenaState>());
    if(Hero && Hero->GetNetMode()!=NM_DedicatedServer)
        UpdatePresentation(Hero,GetWorld()->GetGameState<AArenaState>(),Dt);
    if(!Hero || !Hero->IsLocallyControlled()) return;
    CueLeft=FMath::Max(0.f,CueLeft-Dt);
    ArmorCue=FMath::Max(0.f,ArmorCue-Dt);
    auto* PC=Cast<APlayerController>(Hero->GetController());
    if(!PC || PC->GetViewTarget()!=Hero || Hero->bMenu || Hero->bFrontTravel || Hero->bFrontFocus ||
       Hero->bResultsFocus || Hero->bPractice || PC->IsInputKeyDown(Hero->Bindings.Key(EKeys::Tab)) ||
       !ArenaGear::Eligible(Hero,GetWorld()->GetGameState<AArenaState>())) return;
    const auto Key=[PC,Hero](FKey K){return PC->WasInputKeyJustPressed(Hero->Bindings.Key(K));};
    uint8 Slot=Local.Selected;
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    const bool bOffhandGrapple=S && (S->Rules.Switches&FArenaRules::OffhandGrapple)!=0;
    if(Key(EKeys::One)) Slot=0;
    else if(Key(EKeys::Two)) Slot=1;
    else if(Key(EKeys::Three)) Slot=2;
    else if(Key(EKeys::Four)) Slot=3;
    else if(Key(EKeys::Five)) Slot=4;
    else if(Key(EKeys::Six)) Slot=5;
    else if(Key(EKeys::Seven)) Slot=6;
    else if(Key(EKeys::Eight)) Slot=7;
    else if(Key(EKeys::Nine)) Slot=8;
    else if(S && (ArenaCatalog::IsCircuit(S) || ArenaGear::SlotAllowed(S,ArenaGear::BfgSlot)) && Key(EKeys::Zero)) Slot=9;
    else if(S && ArenaCatalog::IsCircuit(S) && Key(EKeys::Hyphen)) Slot=10;
    else if(S && ArenaCatalog::IsCircuit(S) && Key(EKeys::Equals)) Slot=11;
    else if(!bOffhandGrapple && Key(EKeys::Q)) Slot=Local.Previous;
    else if(Key(EKeys::MouseScrollUp)) Slot=ArenaGear::Cycle(Local,1);
    else if(Key(EKeys::MouseScrollDown)) Slot=ArenaGear::Cycle(Local,-1);
    if(S && ArenaGear::SlotAllowed(S,Slot) && ArenaGear::Choose(Local,Slot)){
        PredictedDuetLeft.Reset();
        bDuetAttemptOdd=Local.bDuetFlip=false;
        ServerSelect(Slot,Local.Life,++RequestId);
    }
}

bool UArenaGear::Draw(AArenaHUD* HUD,AArenaRunner* Hero,const AArenaState* State)
{
    if(!ArenaGear::Enabled(State)) return false;
    const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
    auto* PC=HUD->GetOwningPlayerController();
    if(!Gear || !PC || Hero->Health<=0 || PC->GetViewTarget()!=Hero) return true;
    int32 Width,Height;
    PC->GetViewportSize(Width,Height);
    const float S=FMath::Min(Width/1440.f,Height/810.f);
    const float X=Width-304*S,Y=Height-108*S;
    const bool High=Hero->bContrast;
    const FLinearColor Ink=High?FLinearColor::Black:FLinearColor(.005f,.011f,.022f,.91f);
    const FLinearColor Pale=High?FLinearColor::White:FLinearColor(.82f,.89f,.96f);
    const FLinearColor Dim=High?FLinearColor(.49f,.55f,.62f):FLinearColor(.29f,.36f,.47f);
    const FLinearColor Mint=High?FLinearColor::Yellow:FLinearColor(.18f,1,.72f);
    const int32 Armor=Gear->Local.Armor;
    HUD->DrawRect(Ink,304*S,Y,158*S,84*S);
    HUD->DrawText(FString::FromInt(Armor),Armor?Pale:Dim,318*S,Y+6*S,FArenaUIStyle::CanvasFont(),2.7f*S);
    HUD->DrawText(TEXT("ARMOR"),Mint,383*S,Y+24*S,FArenaUIStyle::CanvasFont(),1.1f*S);
    HUD->DrawRect(High?FLinearColor(.08f,.09f,.11f):Dim,319*S,Y+61*S,128*S,8*S);
    const int32 ArmorCap=State->ClanArenaGame()?100:ArenaGear::ArmorMax;
    if(Armor) HUD->DrawRect(Mint,319*S,Y+61*S,128*S*FMath::Min(Armor,ArmorCap)/ArmorCap,8*S);
    if(Gear->ArmorCue>0){
        HUD->DrawRect(Ink,304*S,Y-39*S,158*S,32*S);
        HUD->DrawText(FString::Printf(TEXT("AEGIS   +%d"),Gear->ArmorGained),Mint,320*S,Y-33*S,FArenaUIStyle::CanvasFont(),1.2f*S);
    }
    const bool bCircuit=ArenaCatalog::IsCircuit(State);
    const auto* Items=bCircuit?ArenaCatalog::Circuit:ArenaCatalog::Base;
    const int32 TotalSlots=ArenaGear::SlotCount(bCircuit);
    const auto& Art=ArenaSlotArt::Resolve(*State);
    HUD->DrawRect(Ink,X,Y,280*S,84*S);
    int32 Visible=0;
    for(int32 I=0;I<TotalSlots;++I) if(ArenaGear::SlotAllowed(State,uint8(I))) ++Visible;
    const float CapW=bCircuit?21.f:26.f;
    const float CapPitch=bCircuit?22.5f:30.f;
    int32 Drawn=0;
    for(int32 I=0;I<TotalSlots;++I){
        if(!ArenaGear::SlotAllowed(State,uint8(I))) continue;
        const bool Selected=Gear->Local.Selected==I,Owned=(Gear->Local.Owned&(1<<I))!=0;
        const float At=X+(7+(CapPitch*.5f)*(TotalSlots-Visible)+CapPitch*Drawn++)*S;
        const auto* Row=Art.Find(I);
        const auto Color=High?Mint:Row?Row->Tint:Items[I].Tint;
        HUD->DrawRect(Selected?Color:FLinearColor(.022f,.036f,.06f),At,Y+8*S,CapW*S,32*S);
        if(Owned) HUD->DrawRect(Color,At,Y+40*S,CapW*S,(High?4:2)*S);
        const FString KeyName=Hero->SlotHint(I);
        float KeyWidth,KeyHeight;
        HUD->GetTextSize(KeyName,KeyWidth,KeyHeight,FArenaUIStyle::CanvasFont(),1);
        const float KeyScale=FMath::Min(1.1f,(CapW-2.f)/FMath::Max(1.f,KeyWidth));
        const auto SelectedInk=Row && !High && Color.GetLuminance()<.18f?FLinearColor::White:Ink;
        HUD->DrawText(KeyName,Selected?SelectedInk:Owned?Pale:Dim,At+(CapW*.5f-KeyWidth*KeyScale*.5f)*S,Y+(24-KeyHeight*KeyScale*.5f)*S,FArenaUIStyle::CanvasFont(),KeyScale*S);
    }
    const bool Added=Gear->CueLeft>0;
    const int Current=Gear->Local.Selected;
    const int Count=Gear->Charges(Current);
    const bool PrimaryOnly=ArenaCatalog::IsCircuit(State) && Count==1 && CircuitPlay::Rule(Current,true).Cost>1;
    const bool ShowPickup=Added && !PrimaryOnly && Art.Find(Gear->Recent);
    if(const auto* Row=Art.Find(ShowPickup?Gear->Recent:Current)){
        // The entire lower band is separate from key caps and ownership bars.
        // Draw adjacent set bits in one run with integer edges, even at 4:3.
        const auto Cell=ArenaSlotArt::CellRect(Width,Height,0,0);
        const int32 Unit=Cell.Width();
        HUD->DrawRect(FLinearColor::Black,Cell.Min.X,Cell.Min.Y,8*Unit,8*Unit);
        for(int32 R=0;R<8;++R){
            for(int32 C=0;C<8;){
                if(!Row->Pixel(C,R)){ ++C; continue; }
                const int32 Start=C++;
                while(C<8 && Row->Pixel(C,R)) ++C;
                HUD->DrawRect(High?Mint:Row->Tint,Cell.Min.X+Start*Unit,Cell.Min.Y+R*Unit,(C-Start)*Unit,Unit);
            }
        }
        auto Label=[&](const FString& Value,float Left,float Mid,float MaxWidth,float MaxHeight,FLinearColor Color,bool Right=false){
            float W=0,H=0;
            HUD->GetTextSize(Value,W,H,FArenaUIStyle::CanvasFont(),1);
            const float Scale=FMath::Min(MaxWidth/FMath::Max(1.f,W),MaxHeight/FMath::Max(1.f,H));
            HUD->DrawText(Value,Color,X+(Left-(Right?W*Scale:0))*S,Y+(Mid-.5f*H*Scale)*S,FArenaUIStyle::CanvasFont(),Scale*S);
        };
        const int32 RemainingCount=ShowPickup?Gear->Charges(Gear->Recent):Count;
        Label(ShowPickup?TEXT("GOT ")+Row->Name:Row->Name,46,64,116,20,ShowPickup?Mint:Pale);
        Label(RemainingCount<0?FString(TEXT("UNLIMITED")):FString::FromInt(RemainingCount),266,55,96,17,Pale,true);
        Label(PrimaryOnly?FString(TEXT("PRIMARY ONLY")):ShowPickup?Hero->SlotHint(Gear->Recent)+TEXT(" TO EQUIP"):
            Hero->Bindings.Hint(EKeys::Q)+TEXT(" LAST"),266,73,96,16,High?Mint:Pale,true);
        return true;
    }
    // Keep the equipped weapon and ammo visible while announcing a pickup.
    auto Print=[&](const FString& Text,float Offset,float Mid,float Span,float Height,FLinearColor Color,bool Right=false){
        float W=0,H=0;
        HUD->GetTextSize(Text,W,H,FArenaUIStyle::CanvasFont(),1);
        const float Scale=FMath::Min(Span/FMath::Max(W,1.f),Height/FMath::Max(H,1.f));
        HUD->DrawText(Text,Color,X+(Offset-(Right?W*Scale:0))*S,Y+(Mid-H*Scale*.5f)*S,FArenaUIStyle::CanvasFont(),Scale*S);
    };
    const FString ActiveName=(bCircuit && Current==CircuitPlay::Duet && Gear->IsDualWielding())
        ?FString(TEXT("DUAL ENFORCERS")):Items[Current].Name().ToString();
    // Keep transient notices inside the panel, below the owned-slot bars.
    // The space immediately above it is occupied by the charge display.
    const bool ShowNotice=Added || PrimaryOnly;
    const float NameMid=ShowNotice?54.f:64.f;
    Print(ActiveName,11,NameMid,182,ShowNotice?17:21,Pale);
    Print(Count<0?FString(TEXT("UNLIMITED")):FString::FromInt(Count),268,NameMid,72,Count<0?16:ShowNotice?17:23,Mint,true);
    if(ShowNotice){
        const auto Notice=Added?Hero->SlotHint(Gear->Recent)+TEXT("   EQUIP ")+Items[Gear->Recent].Name().ToString():
            FString(TEXT("PRIMARY FIRE ONLY"));
        Print(Notice,11,73,258,16,Mint);
    }
    return true;
}

UArenaGearPool::UArenaGearPool()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
}

void UArenaGearPool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UArenaGearPool,Available);
    DOREPLIFETIME(UArenaGearPool,bArmorAvailable);
    DOREPLIFETIME(UArenaGearPool,PowerupMask);
}

namespace ArenaPowerups
{
constexpr int32 Count=6; // 0=Quad Damage, 1=Overdrive Haste, 2=Mega Health, 3=Regeneration, 4=Invisibility, 5=Battle Suit
constexpr float RespawnTime[Count]={60.f,45.f,35.f,60.f,60.f,75.f};
constexpr float InitialDelay[Count]={12.f,8.f,0.f,18.f,24.f,30.f};

// In 2Fort each pair has the same effect, but its own visibility and timer.
// Relay has no arena loadout. It uses only the first two pairs as medkits.
static bool FortMedical(const AArenaState* S)
{
    return S && S->Layout=="2Fort" && S->IsA<ARelayState>() && S->Playlist=="CTF";
}

static int32 Kind(const AArenaState* S,int32 Index)
{
    if(FortMedical(S)) return 2;
    return S->Layout=="2Fort"?Index/2:Index;
}

static int32 Treat(AArenaRunner* P)
{
    const auto* Card=P->Scorecard();
    if(!P->HasAuthority() || !P->IsA<ARelayRunner>() || P->Frozen || !Card || Card->IsOnlyASpectator() || Card->IsInactive() ||
       (Card->Team!=0 && Card->Team!=1)) return 0;
    const int32 Gain=P->Health<=0?0:FMath::Clamp(CastChecked<ARelayRunner>(P)->MaxHP()-P->Health,0,35);
    P->Health+=Gain;
    return Gain;
}

static FVector Point(const FString& Map,int32 Index)
{
    if(Map=="2Fort"){
        // Entrance hallway, dry section of the lower passage and bridge apron.
        static const FVector Spots[]={{2500,-880,524},{3880,360,76},{1690,440,436}};
        FVector At=Spots[FMath::Clamp(Index,0,5)/2];
        if(!(Index&1)) At.X*=-1;
        return At;
    }
    if(Map=="LongestYard"){
        static const FVector P[6]={{0,1140,396},{-720,0,76},{720,0,76},{-1240,0,476},{0,-680,76},{0,680,76}};
        return P[FMath::Clamp(Index,0,5)];
    }
    if(Map=="CampingGrounds"){
        static const FVector P[6]={{0,0,76},{-1160,0,336},{1160,0,336},{0,-640,76},{-580,580,336},{580,-580,336}};
        return P[FMath::Clamp(Index,0,5)];
    }
    if(Map=="SpaceCTF"){
        static const FVector P[6]={{0,-960,216},{-980,0,76},{980,0,76},{0,960,216},{-420,0,356},{420,0,356}};
        return P[FMath::Clamp(Index,0,5)];
    }
    if(Map=="Deck16"){
        static const FVector P[6]={{0,0,416},{-920,0,76},{920,0,76},{-520,520,416},{520,-520,416},{0,-680,76}};
        return P[FMath::Clamp(Index,0,5)];
    }
    if(Map=="FacingWorlds"){
        // Quad on the exposed edge. The tower rewards are offset from the
        // receiving pads so a portal traversal never steals one by accident.
        static const FVector P[6]={{0,-1080,756},{-4140,310,1316},{-4250,-465,3066},
            {-4140,-310,1316},{4140,-310,1316},{4250,-465,3066}};
        return P[FMath::Clamp(Index,0,5)];
    }
    if(Map=="Morpheus"){
        static const FVector P[6]={{0,150,-404},{1600,-560,-84},{-1700,-100,496},{700,1500,476},{-1700,-650,1036},{1100,-620,196}};
        return P[FMath::Clamp(Index,0,5)];
    }
    if(Index==0){ // Quad Damage (high-ground prestige pedestal)
        if(Map=="PumpHouse") return {0,-1390,376};
        if(Map=="Spillway") return {0,1190,388};
        if(Map=="Sunlock") return {0,0,76};
        if(Map=="Cableworks") return {0,0,76};
        if(Map=="Orbital") return {0,0,580};
        return {0,-941,356};
    }
    if(Index==1){ // Overdrive / Haste (west flank)
        if(Map=="PumpHouse") return {-920,0,76};
        if(Map=="Spillway") return {-880,0,76};
        if(Map=="Sunlock") return {-1050,420,76};
        if(Map=="Cableworks") return {-1050,420,76};
        if(Map=="Orbital") return {-1150,0,260};
        return {-640,0,76};
    }
    if(Index==2){ // Mega Health (east flank)
        if(Map=="PumpHouse") return {920,0,76};
        if(Map=="Spillway") return {880,0,76};
        if(Map=="Sunlock") return {1050,-420,76};
        if(Map=="Cableworks") return {1050,-420,76};
        if(Map=="Orbital") return {1150,0,260};
        return {640,0,76};
    }
    if(Index==3){ // Regeneration (emerald health aura)
        if(Map=="PumpHouse") return {-620,-740,76};
        if(Map=="Spillway") return {-620,620,76};
        if(Map=="Orbital") return {-520,0,76};
        return {-480,-520,76};
    }
    if(Index==4){ // Invisibility (spectral stealth)
        if(Map=="PumpHouse") return {620,740,76};
        if(Map=="Spillway") return {620,-620,76};
        if(Map=="Orbital") return {520,0,76};
        return {480,520,76};
    }
    // Battle Suit (golden hazard shield)
    if(Map=="PumpHouse") return {0,780,76};
    if(Map=="Spillway") return {0,-740,76};
    if(Map=="Orbital") return {0,-880,276};
    return {0,620,76};
}

// All three consumers (claim, ring and moving mesh) need the same position.
// Keep the flank powers outside the Wisp and Crown pickup volumes.
static FVector Point(const AArenaState* S,int32 Index)
{
    if((Index==1 || Index==2) && ArenaCatalog::IsCircuit(S)){
        const double Side=Index==1?-1.:1.;
        if(S->Layout=="Foundry") return {Side*880.,0,76};
        if(S->Layout=="PumpHouse" || S->Layout=="Spillway") return {Side*1200.,0,76};
    }
    return Point(S->Layout,Index);
}

static FLinearColor Tint(int32 Index)
{
    switch(Index){
    case 0: return FLinearColor(.68f,.14f,1.f);   // Quad (violet)
    case 1: return FLinearColor(1.f,.78f,.12f);   // Haste (gold)
    case 2: return FLinearColor(.12f,.72f,1.f);   // Mega Health (cyan)
    case 3: return FLinearColor(.14f,1.f,.42f);   // Regeneration (emerald)
    case 4: return FLinearColor(.62f,.86f,1.f);   // Invisibility (ghost blue)
    default: return FLinearColor(1.f,.56f,.08f);  // Battle Suit (amber)
    }
}

static int32 ActiveCountFor(const AArenaState* S)
{
    if(!S || S->FreezeGame() || S->BeamGame() || S->Playlist=="SALTRUN" || !S->PlaylistRules().HasWorldPickups()) return 0;
    if(S->Layout=="2Fort") return FortMedical(S)?4:Count;
    // Classic Q3A/UT99 maps + Orbital expose all 6 powerups; legacy Foundry/PumpHouse/Spillway keep the 3 classic spots.
    if(S->Layout=="LongestYard" || S->Layout=="CampingGrounds" || S->Layout=="SpaceCTF" ||
       S->Layout=="Deck16" || S->Layout=="FacingWorlds" || S->Layout=="Morpheus" || S->Layout=="Orbital")
        return Count;
    return 3;
}

static bool ActiveFor(const AArenaState* S)
{
    return ActiveCountFor(S)>0;
}
}

void UArenaGearPool::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,Type,Fn);
    auto* S=Cast<AArenaState>(GetOwner());
    if(!S) return;
    UpdateRoomSound(*S);
    FlushActionAudio(S->bLobbyOpen || S->Winner>=0);
    UpdatePulseArt(Dt,S->bLobbyOpen || S->Winner>=0);
    if(S->GetNetMode()!=NM_DedicatedServer){ UpdateBotGear(S,Dt); S->TickRemoteOrbs(); }
    const bool Medical=ArenaPowerups::FortMedical(S);
    const bool Play=Medical?(S->Ready && !S->bLobbyOpen && S->Winner<0):ArenaGear::Enabled(S);
    const bool Live=Play && S->Warmup<=0 && S->PlaylistRules().HasWorldPickups();
    const bool GearLive=Live && !Medical;
    const bool FortGallery=S->Layout=="2Fort" && ArenaCatalog::IsCircuit(S);
    if(!Live && !Active) return;
    if(S->HasAuthority()){
        auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        const uint16 Before=Available;
        const bool HadArmor=bArmorAvailable;
        const uint8 BeforePow=PowerupMask;
        const bool bCircuit=ArenaCatalog::IsCircuit(S);
        const bool bBfgPad=ArenaGear::HasBfgPad(S);
        const bool bTwin=S->Layout=="FacingWorlds";
        const int32 PowCount=ArenaPowerups::ActiveCountFor(S);
        if(Live!=Active){
            const uint16 ExtraBit=bCircuit?(1u<<CircuitPlay::Minigun):(bBfgPad?(1u<<ArenaGear::BfgSlot):0u);
            Available=GearLive?((bCircuit?ArenaGear::CircuitShared:(ArenaGear::Shared|ExtraBit))&(S->Rules.CatalogMask|ExtraBit)):0;
            if(GearLive && FortGallery) Available|=ArenaGear::BlueSniperBit;
            static_assert(UE_ARRAY_COUNT(Refill)>ArenaGear::RedApproach);
            if(Live && bTwin){
                for(int32 I=ArenaGear::BlueSniperIndex;I<=ArenaGear::RedApproach;++I){
                    const auto Pad=ArenaGear::WeaponPad(I,bCircuit);
                    if(ArenaGear::SlotAllowed(S,Pad.Slot)) Available|=Pad.Bit;
                }
            }
            bArmorAvailable=GearLive;
            for(float& Time:Refill) Time=0;
            PowerupMask=0;
            for(int32 PIdx=0;PIdx<ArenaPowerups::Count;++PIdx){
                if(Live && PIdx<PowCount){
                    const float OpenDelay=(Medical || S->FreeRun)?0.f:ArenaPowerups::InitialDelay[ArenaPowerups::Kind(S,PIdx)];
                    if(OpenDelay<=0.f){ PowerupMask|=uint8(1<<PIdx); PowerupRefill[PIdx]=0.f; }
                    else { PowerupRefill[PIdx]=OpenDelay; }
                }else PowerupRefill[PIdx]=0.f;
            }
            if(GearLive && Mode){
                const float Open=ArenaGear::PrismOpening(ArenaTeams::SoloDeathmatch(*Mode),S->Layout,S->BotSlots,S->Rules);
                if(Open>S->Elapsed){
                    Available&=~(1<<ArenaGear::PrismSlot);
                    // Elapsed excludes countdown. The refill loop consumes Dt below.
                    Refill[ArenaGear::PrismSlot-1]=Open-S->Elapsed+Dt;
                }
            }
        }
        const int32 MaxPadIdx=bTwin?ArenaGear::RedApproach:FortGallery?ArenaGear::BlueSniperIndex:
            (bCircuit || bBfgPad)?ArenaGear::MinigunPadIndex:ArenaGear::ArmorIndex;
        if(Mode && GearLive) for(int32 I=0;I<=MaxPadIdx;++I){
            if(I==ArenaGear::MinigunPadIndex && !bCircuit && !bBfgPad) continue;
            const bool Armor=I==ArenaGear::ArmorIndex;
            const auto [Slot,Bit]=ArenaGear::WeaponPad(I,bCircuit,FortGallery);
            // A disabled pickup is absent, not waiting to respawn. Armor has no catalog slot.
            if(!Armor && !ArenaGear::SlotAllowed(S,Slot)) continue;
            if(Armor?!bArmorAvailable:!(Available&Bit)){
                Refill[I]-=Dt;
                if(Refill[I]>0) continue;
                if(Armor) bArmorAvailable=true;
                else Available|=Bit;
            }
            const FVector Center=ArenaGear::Point(S->Layout,I,bCircuit);
            // Resolve in authoritative roster order. Only a new grant consumes the core.
            for(AArenaRunner* P:Mode->Players){
                if(!IsValid(P) || !ArenaGear::Eligible(P,S) ||
                   FVector::DistSquared(P->GetActorLocation(),Center)>106.*106.) continue;
                auto* Gear=P->FindComponentByClass<UArenaGear>();
                if(!Gear) continue;
                if(Armor){
                    const int32 Gain=ArenaGear::Recharge(Gear->Inventory);
                    if(!Gain) continue;
                    Gear->ReceiveInventory();
                    P->ForceNetUpdate();
                    Mode->Record(TEXT("pickup.armor"),P,Gain);
                    bArmorAvailable=false;
                }else{
                    if(!Gear->Grant(Slot)) continue;
                    Mode->Record(TEXT("pickup.gear"),P,Slot);
                    Available&=~Bit;
                }
                Refill[I]=ArenaGear::RefillDelay(Slot,ArenaCatalog::IsCircuit(S),S->Rules.Resources);
                break;
            }
            // Snapshot DM opponents have no player state. They take their
            // turn after the player roster, against the same bit and timer.
            if(!(Armor?bArmorAvailable:(Available&Bit)!=0) || S->Playlist!="DM" ||
               S->FreeRun || !Mode->UseDuelAI()) continue;
            for(int32 Id=0;Id<Mode->Guides.Num();++Id){
                auto* Guide=Mode->Guides[Id].Get();
                auto& Bot=Mode->Stats[Id];
                if(!IsValid(Guide) || Bot.HP<=0 || !S->BotCards.IsValidIndex(Id) ||
                   FVector::DistSquared(Guide->GetActorLocation(),Center)>106.*106.) continue;
                const int32 Value=Armor?ArenaGear::Recharge(Bot.Bag):
                    ArenaGear::Give(Bot.Bag,Slot,ArenaCatalog::IsCircuit(S),S->Rules.Resources)?int32(Slot):0;
                if(!Value) continue;
                if(Armor) bArmorAvailable=false;
                else Available&=~Bit;
                Mode->Record(Armor?TEXT("pickup.armor"):TEXT("pickup.gear"),nullptr,Value,AArenaState::BotId(Id));
                Refill[I]=ArenaGear::RefillDelay(Slot,ArenaCatalog::IsCircuit(S),S->Rules.Resources);
                break;
            }
        }
        if(Mode && Live && PowCount>0) for(int32 PIdx=0;PIdx<PowCount;++PIdx){
            const uint8 Bit=uint8(1<<PIdx);
            if(!(PowerupMask&Bit)){
                PowerupRefill[PIdx]-=Dt;
                if(PowerupRefill[PIdx]>0.f) continue;
                PowerupMask|=Bit;
            }
            const FVector Center=ArenaPowerups::Point(S,PIdx);
            const int32 Effect=ArenaPowerups::Kind(S,PIdx);
            for(AArenaRunner* P:Mode->Players){
                if(!IsValid(P) || (!Medical && !ArenaGear::Eligible(P,S)) ||
                   FVector::DistSquared(P->GetActorLocation(),Center)>112.*112.) continue;
                if(Medical){
                    const int32 Gain=ArenaPowerups::Treat(P);
                    if(!Gain) continue;
                    Mode->Record(TEXT("pickup.health"),P,Gain);
                }else if(Effect==0){
                    P->QuadTime=30.f;
                    P->ClientMedal(TEXT("QUAD DAMAGE"),TEXT("3X OUTGOING DAMAGE   /   30s"),2);
                }else if(Effect==1){
                    P->HasteTime=30.f;
                    P->ClientMedal(TEXT("OVERDRIVE"),TEXT("+35% SPEED & FIRE RATE   /   30s"),1);
                }else if(Effect==2){
                    if(P->Health>=200) continue;
                    P->Health=FMath::Min(200,P->Health+100);
                    P->OverhealDecayAccum=0.f;
                    P->ClientMedal(TEXT("MEGA HEALTH"),TEXT("+100 OVERHEAL"),0);
                }else if(Effect==3){
                    P->RegenTime=30.f;
                    P->RegenAccum=0.f;
                    P->ClientMedal(TEXT("REGENERATION"),TEXT("+16 HP/SEC TO 200   /   30s"),1);
                }else if(Effect==4){
                    P->InvisTime=30.f;
                    P->ClientMedal(TEXT("INVISIBILITY"),TEXT("STEALTH CLOAK   /   30s"),1);
                }else{
                    P->BattleSuitTime=30.f;
                    P->ClientMedal(TEXT("BATTLE SUIT"),TEXT("50% MITIGATION + HAZARD IMMUNITY   /   30s"),2);
                }
                P->Feedback(Medical?7:12);
                P->ForceNetUpdate();
                PowerupMask&=~Bit;
                PowerupRefill[PIdx]=Medical?ArenaGear::SupplyDelay(S->Layout):ArenaPowerups::RespawnTime[Effect];
                break;
            }
        }
        // Circuit Dual Enforcers: picking up a dropped Enforcer grants akimbo Dual Enforcers!
        if(Mode && Live && bCircuit && !S->DroppedEnforcers.IsEmpty()){
            for(int32 DIdx=S->DroppedEnforcers.Num()-1;DIdx>=0;--DIdx){
                const FVector DropAt(S->DroppedEnforcers[DIdx]);
                for(AArenaRunner* P:Mode->Players){
                    if(!IsValid(P) || !ArenaGear::Eligible(P,S) ||
                       FVector::DistSquared(P->GetActorLocation(),DropAt)>106.*106.) continue;
                    if(auto* Gear=P->FindComponentByClass<UArenaGear>(); Gear && Gear->GrantDualDuet()){
                        P->ClientMedal(TEXT("DUAL ENFORCERS"),TEXT("AKIMBO 2X FIRE RATE +20 ROUNDS"),1);
                        P->Feedback(12);
                        S->DroppedEnforcers.RemoveAtSwap(DIdx);
                        S->ForceNetUpdate();
                        break;
                    }
                }
            }
        }
        if(Before!=Available || HadArmor!=bArmorAvailable || BeforePow!=PowerupMask) S->ForceNetUpdate();
    }
    Active=Live;
#if WITH_EDITOR
    if(Live && FParse::Param(FCommandLine::Get(),TEXT("GearProof"))) CheckGear(S,Dt);
#endif
    if(S->GetNetMode()==NM_DedicatedServer || !S->Alloy) return;
    if(Live && Items.IsEmpty() && PowerupItems.IsEmpty()){
        UStaticMesh* CylMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        auto SpawnHoloPad=[&](const FVector& PickupPos,const FLinearColor& ReadyTint,float RadiusCm)->UStaticMeshComponent*{
            if(!CylMesh) return nullptr;
            FHitResult FloorHit;
            FCollisionQueryParams FP(SCENE_QUERY_STAT(ArenaHoloPad),false);
            double FloorZ=PickupPos.Z-58.;
            if(GetWorld()->LineTraceSingleByChannel(FloorHit,PickupPos+FVector(0,0,10),PickupPos-FVector(0,0,160),ECC_Visibility,FP))
                FloorZ=FloorHit.ImpactPoint.Z;
            const FVector BaseAt(PickupPos.X,PickupPos.Y,FloorZ+1.6);
            const double Sc=RadiusCm/50.;
            if(auto* Base=S->Panel(BaseAt,{RadiusCm*2,RadiusCm*2,3},FLinearColor(.022f,.028f,.036f),0,false)){
                Base->SetStaticMesh(CylMesh);
                Base->SetWorldScale3D(FVector(Sc,Sc,.032));
            }
            auto* Ring=S->Panel(BaseAt+FVector(0,0,1.9),{RadiusCm*1.74,RadiusCm*1.74,1.6},ReadyTint,4.2f,false);
            if(Ring){
                Ring->SetStaticMesh(CylMesh);
                Ring->SetWorldScale3D(FVector(Sc*.86,Sc*.86,.016));
            }
            if(auto* Core=S->Panel(BaseAt+FVector(0,0,2.3),{RadiusCm*1.44,RadiusCm*1.44,1.8},FLinearColor(.018f,.024f,.030f),0,false)){
                Core->SetStaticMesh(CylMesh);
                Core->SetWorldScale3D(FVector(Sc*.72,Sc*.72,.018));
            }
            return Ring;
        };
        if(GearLive){
            const bool Circuit=ArenaCatalog::IsCircuit(S);
            for(int32 I=0;I<ArenaGear::ArmorIndex;++I){
                const bool Allowed=S->Rules.AllowsSlot(I+1);
                Items.Add(Allowed?CreateArenaCore(S,I+1):nullptr);
                PadRings.Add(Allowed?SpawnHoloPad(ArenaGear::Point(S->Layout,I,Circuit),FLinearColor(.08f,.88f,1.f),44.f):nullptr);
            }
            if(ArenaCatalog::IsCircuit(S)){
                Items.Add(CreateArenaCore(S,CircuitPlay::Minigun));
                PadRings.Add(SpawnHoloPad(ArenaGear::Point(S->Layout,ArenaGear::MinigunPadIndex,Circuit),FLinearColor(1.f,.56f,.14f),46.f));
            }else if(ArenaGear::HasBfgPad(S)){
                Items.Add(CreateArenaCore(S,ArenaGear::BfgSlot));
                PadRings.Add(SpawnHoloPad(ArenaGear::Point(S->Layout,ArenaGear::MinigunPadIndex),FLinearColor(.12f,1.f,.36f),52.f));
            }
            if(S->Layout=="FacingWorlds" || FortGallery){
                // Leave space for the optional Minigun/BFG in the base profile.
                Items.SetNum(ArenaGear::BlueSniperIndex-1);
                PadRings.SetNum(ArenaGear::BlueSniperIndex-1);
                const int32 LastCopy=FortGallery?ArenaGear::BlueSniperIndex:ArenaGear::RedApproach;
                for(int32 I=ArenaGear::BlueSniperIndex;I<=LastCopy;++I){
                    const auto Pad=ArenaGear::WeaponPad(I,Circuit,FortGallery);
                    const bool Allowed=ArenaGear::SlotAllowed(S,Pad.Slot);
                    Items.Add(Allowed?CreateArenaCore(S,Pad.Slot):nullptr);
                    PadRings.Add(Allowed?SpawnHoloPad(ArenaGear::Point(S->Layout,I,Circuit),FLinearColor(.08f,.88f,1.f),44.f):nullptr);
                }
            }
            ArmorItem=ArenaGear::CreateArmor(S);
            ArmorPadRing=SpawnHoloPad(ArenaGear::Point(S->Layout,ArenaGear::ArmorIndex),FLinearColor(1.f,.74f,.18f),50.f);
        }
        const int32 PowCountVis=ArenaPowerups::ActiveCountFor(S);
        if(PowCountVis>0){
            static const TCHAR* const PowerupMeshes[3]={
                TEXT("/Game/Pickups/Roster/SM_Pickup_QuadDamage"),
                TEXT("/Game/Pickups/Roster/SM_Pickup_Haste"),
                TEXT("/Game/Pickups/Roster/SM_Pickup_Medkit")
            };
            for(int32 PIdx=0;PIdx<PowCountVis;++PIdx){
                const FVector At=ArenaPowerups::Point(S,PIdx);
                const int32 Effect=ArenaPowerups::Kind(S,PIdx);
                const FLinearColor Col=Medical?FLinearColor(.04f,.95f,.52f):ArenaPowerups::Tint(Effect);
                PowerupPads.Add(SpawnHoloPad(At,Col,54.f));
                UStaticMesh* AuthoredMesh=(Effect<3 && FPackageName::DoesPackageExist(PowerupMeshes[Effect]))
                    ?LoadObject<UStaticMesh>(nullptr,PowerupMeshes[Effect]):nullptr;
                UStaticMeshComponent* Root=nullptr;
                if(AuthoredMesh){
                    Root=NewObject<UStaticMeshComponent>(S);
                    Root->SetMobility(EComponentMobility::Movable);
                    Root->SetStaticMesh(AuthoredMesh);
                    Root->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Root->SetGenerateOverlapEvents(false);
                    Root->SetCanEverAffectNavigation(false);
                    Root->SetCastShadow(false);
                    Root->SetWorldLocation(At);
                    Root->SetWorldScale3D(FVector(Effect==2 && !Medical?1.15f:1.0f));
                    Root->RegisterComponent();
                }else{
                    Root=S->Panel(At,Effect==2?FVector(36,36,36):FVector(32,32,46),Col,5.5f,false);
                    if(Root){
                        if(Effect==2 && S->Sphere){
                            Root->SetStaticMesh(S->Sphere);
                            Root->SetWorldScale3D(FVector(.42,.42,.42));
                        }
                        if(auto* Halo=S->Panel(At+FVector(0,0,0),{54,54,5},FMath::Lerp(Col,FLinearColor::White,.35f),6.f,false)){
                            if(CylMesh) Halo->SetStaticMesh(CylMesh);
                            Halo->SetWorldScale3D(FVector(.56,.56,.045));
                            Halo->AttachToComponent(Root,FAttachmentTransformRules::KeepWorldTransform);
                        }
                    }
                }
                PowerupItems.Add(Root);
            }
        }
    }
    if(ArmorItem){
        const bool Show=Live && bArmorAvailable;
        if(Show!=ArmorItem->IsVisible()) ArmorItem->SetVisibility(Show);
        if(Show) ArmorItem->SetWorldLocationAndRotation(
            ArenaGear::Point(S->Layout,ArenaGear::ArmorIndex)+FVector(0,0,6*FMath::Sin(S->Elapsed*2)),
            FRotator(0,S->Elapsed*44,0));
        if(ArmorPadRing) if(auto* MID=Cast<UMaterialInstanceDynamic>(ArmorPadRing->GetMaterial(0))){
            const float Pulse=Show?(3.8f+1.6f*FMath::Sin(S->Elapsed*4.f)):.55f;
            MID->SetVectorParameterValue(TEXT("Tint"),Show?FLinearColor(1.f,.74f,.18f):FLinearColor(.25f,.18f,.08f));
            MID->SetScalarParameterValue(TEXT("Glow"),Pulse);
        }
    }
#if WITH_EDITOR
    if(Live && FParse::Param(FCommandLine::Get(),TEXT("ArmorProof"))) CheckArmor(S,Dt);
#endif
    for(int32 I=0;I<Items.Num();++I){
        auto* Part=Items[I].Get();
        if(!Part) continue;
        const bool bCirc=ArenaCatalog::IsCircuit(S);
        const int32 PointIdx=I>=ArenaGear::ArmorIndex?I+1:I;
        const bool IsExtra=PointIdx==ArenaGear::MinigunPadIndex;
        const auto [Slot,Bit]=ArenaGear::WeaponPad(PointIdx,bCirc,FortGallery);
        const bool Show=Live && ArenaGear::SlotAllowed(S,Slot) && (Available&Bit);
        if(Show!=Part->IsVisible()) Part->SetVisibility(Show,true);
        if(PadRings.IsValidIndex(I) && PadRings[I]){
            if(auto* MID=Cast<UMaterialInstanceDynamic>(PadRings[I]->GetMaterial(0))){
                const float Pulse=Show?(3.4f+1.4f*FMath::Sin(S->Elapsed*3.5f+I)):.45f;
                const FLinearColor ExtraCol=bCirc?FLinearColor(1.f,.56f,.14f):FLinearColor(.12f,1.f,.36f);
                MID->SetVectorParameterValue(TEXT("Tint"),Show?(IsExtra?ExtraCol:FLinearColor(.08f,.88f,1.f)):FLinearColor(.75f,.42f,.08f));
                MID->SetScalarParameterValue(TEXT("Glow"),Pulse);
            }
        }
        if(!Show) continue;
        const float T=S->Elapsed+I*1.75f;
        Part->SetWorldLocationAndRotation(ArenaGear::Point(S->Layout,PointIdx,bCirc)+FVector(0,0,6*FMath::Sin(T*2)),
                                          FRotator(12,T*44,17*FMath::Sin(T)));
    }
    // Render spinning dropped Enforcer pickups in Circuit mode.
    if(ArenaCatalog::IsCircuit(S)){
        const auto* DuetPath=ArenaCatalog::Circuit[CircuitPlay::Duet].Collector;
        UStaticMesh* DuetMesh=S->DroppedEnforcers.Num()>DroppedEnforcerMeshes.Num() &&
            FPackageName::DoesPackageExist(DuetPath)?LoadObject<UStaticMesh>(nullptr,DuetPath):nullptr;
        while(DroppedEnforcerMeshes.Num()<S->DroppedEnforcers.Num()){
            UStaticMeshComponent* Comp=DuetMesh?NewObject<UStaticMeshComponent>(S):S->Panel(FVector::ZeroVector,{28,8,16},FLinearColor(.025f,1.f,.73f),4.f,false);
            if(DuetMesh && Comp){
                Comp->SetMobility(EComponentMobility::Movable);
                Comp->SetStaticMesh(DuetMesh);
                Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Comp->SetGenerateOverlapEvents(false);
                Comp->SetCastShadow(false);
                Comp->RegisterComponent();
                ArenaView::FMechanism::Mount(Comp,Comp,false,false);
            }
            DroppedEnforcerMeshes.Add(Comp);
        }
        for(int32 DIdx=0;DIdx<DroppedEnforcerMeshes.Num();++DIdx){
            auto* Comp=DroppedEnforcerMeshes[DIdx].Get();
            if(!Comp) continue;
            const bool Show=Live && DIdx<S->DroppedEnforcers.Num();
            if(Show!=Comp->IsVisible()) Comp->SetVisibility(Show,true);
            if(Show){
                const float T=S->Elapsed+DIdx*1.3f;
                Comp->SetWorldLocationAndRotation(FVector(S->DroppedEnforcers[DIdx])+FVector(0,0,28.+6.*FMath::Sin(T*3.f)),
                    FRotator(10.f,T*90.f,0.f));
            }
        }
    }
    for(int32 PIdx=0;PIdx<PowerupItems.Num();++PIdx){
        auto* Item=PowerupItems[PIdx].Get();
        if(!Item) continue;
        const int32 Effect=ArenaPowerups::Kind(S,PIdx);
        const bool Show=Live && ArenaPowerups::ActiveFor(S) && (PowerupMask&(1<<PIdx))!=0;
        if(Show!=Item->IsVisible()) Item->SetVisibility(Show,true);
        if(PowerupPads.IsValidIndex(PIdx) && PowerupPads[PIdx]){
            if(auto* MID=Cast<UMaterialInstanceDynamic>(PowerupPads[PIdx]->GetMaterial(0))){
                const FLinearColor Base=Medical?FLinearColor(.04f,.95f,.52f):ArenaPowerups::Tint(Effect);
                MID->SetVectorParameterValue(TEXT("Tint"),Show?Base:(Base*.28f));
                MID->SetScalarParameterValue(TEXT("Glow"),Show?(4.5f+2.0f*FMath::Sin(S->Elapsed*4.5f+PIdx)):.5f);
            }
        }
        if(Show){
            const float T=S->Elapsed+PIdx*2.1f;
            Item->SetWorldLocationAndRotation(
                ArenaPowerups::Point(S,PIdx)+FVector(0,0,9.f*FMath::Sin(T*2.6f)),
                FRotator(Effect==0?24.f:12.f,T*72.f,18.f*FMath::Sin(T*1.7f)));
        }
    }
}

#if WITH_EDITOR
void UArenaGearPool::CheckArmor(AArenaState* State,float Dt)
{
    if(ArmorStep<0 || State->GetNetMode()!=NM_Standalone) return;
    auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("AEGIS failed map=%s step=%d %s"),*State->Layout,ArmorStep,Why);
        ArmorStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    ArmorTime+=Dt;
    if(!State->FreeRun || ArmorTime>28) return Fail(TEXT("expected free practice or timed out"));
    if(!Mode || Mode->Players.IsEmpty()) return;
    auto* P=Mode->Players[0].Get();
    auto* Gear=P?P->FindComponentByClass<UArenaGear>():nullptr;
    if(!Gear || !ArmorItem || !ArmorItem->GetStaticMesh() || ArmorItem->GetStaticMesh()->GetName()!="SM_Aegis")
        return Fail(TEXT("missing item"));
    const auto& Bag=Gear->Inventory;
    const FVector Point=ArenaGear::Point(State->Layout,ArenaGear::ArmorIndex);
    switch(ArmorStep){
    case 0:{
        if(!bArmorAvailable || Bag.Armor!=0 || !ArmorItem->IsVisible()) return Fail(TEXT("initial state"));
        const FVector Standing=Point+FVector(0,0,20);
        FCollisionQueryParams Params(SCENE_QUERY_STAT(AegisRoute),false,P);
        if(!GetWorld()->LineTraceTestByChannel(Standing,Point-FVector(0,0,81),ECC_Pawn,Params) ||
           GetWorld()->OverlapBlockingTestByChannel(Standing,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(35.f,90.f),Params))
            return Fail(TEXT("blocked route or missing floor"));
        P->SetActorLocation(Standing,false,nullptr,ETeleportType::TeleportPhysics);
        ArmorTime=0;
        ++ArmorStep;
        break;}
    case 1:
        if(Bag.Armor!=25 || bArmorAvailable || ArmorItem->IsVisible() || Gear->ArmorCue<=0 || Gear->ArmorGained!=25)
            return Fail(TEXT("grant or cue"));
        Mode->HurtPlayer(P,12);
        if(P->Health!=96 || Bag.Armor!=17) return Fail(TEXT("damage split"));
        ++ArmorStep;
        break;
    case 2:
        if(Bag.Armor==17) return;
        if(ArmorTime<11.98f || Bag.Armor!=25 || Gear->ArmorGained!=8 || bArmorAvailable)
            return Fail(TEXT("refill timing or partial grant"));
        ++ArmorStep;
        break;
    case 3:
        if(!bArmorAvailable) return;
        if(Bag.Armor!=25 || !ArmorItem->IsVisible()) return Fail(TEXT("duplicate consumed"));
        Mode->HurtPlayer(P,105);
        if(P->Health!=16 || Bag.Armor!=0) return Fail(TEXT("exhaustion"));
        Mode->ResetRunner(P);
        if(Bag.Armor || Gear->ArmorCue>0 || P->Health!=100) return Fail(TEXT("reset"));
        UE_LOG(LogTemp,Display,TEXT("AEGIS passed map=%s time=%.2f"),*State->Layout,ArmorTime);
        ArmorStep=-1;
        FPlatformMisc::RequestExit(false);
        break;
    }
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaResourcesProof.inl"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCircuitSpacingTest,"ModArena.Gear.CircuitSpacing",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaCircuitSpacingTest::RunTest(const FString&)
{
    using namespace ArenaGear;
    for(const TCHAR* Map:{TEXT("Foundry"),TEXT("PumpHouse"),TEXT("Spillway")}){
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT{GEngine->DestroyWorldContext(World); World->DestroyWorld(false);};
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        auto* S=World->SpawnActor<AArenaState>();
        S->Layout=Map;
        S->Playlist=TEXT("DM");
        S->GameModeClass=AArenaMode::StaticClass();
        for(int32 I=0;I<3;++I)
            TestTrue(TEXT("Original arena power pads"),ArenaPowerups::Point(S,I).Equals(ArenaPowerups::Point(S->Layout,I)));
        S->GameModeClass=ACircuitMode::StaticClass();
        S->SetActorHiddenInGame(false);
        S->BuildGeometry();
        if(!TestNotNull(TEXT("Regular health station"),S->HealthItem.Get())) return false;
        TArray<FVector> Pads={S->HealthItem->GetComponentLocation()};
        for(int32 I=0;I<=MinigunPadIndex;++I) Pads.Add(Point(S->Layout,I,true));
        const int32 Powers=ArenaPowerups::ActiveCountFor(S);
        TestEqual(TEXT("Three active powers"),Powers,3);
        for(int32 I=0;I<Powers;++I) Pads.Add(ArenaPowerups::Point(S,I));
        for(int32 I=1;I<Pads.Num();++I){
            const auto Label=S->Layout+TEXT(" ")+Pads[I].ToCompactString();
            for(int32 J=0;J<I;++J)
                TestTrue(TEXT("Independent pickup radii ")+Label+TEXT(" vs ")+Pads[J].ToCompactString(),
                    FVector::Dist(Pads[I],Pads[J])>224.);
        }
        for(const FVector At:{Point(S->Layout,MinigunPadIndex,true),
                ArenaPowerups::Point(S,1),ArenaPowerups::Point(S,2)}){
            const auto Label=S->Layout+TEXT(" ")+At.ToCompactString();
            const FVector Feet=At-FVector(0,0,76);
            TestTrue(TEXT("Supported ")+Label,World->LineTraceTestByChannel(
                Feet+FVector(0,0,4),Feet-FVector(0,0,4),ECC_Pawn));
            TestFalse(TEXT("Standing room ")+Label,World->OverlapBlockingTestByChannel(
                Feet+FVector(0,0,92),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88)));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFortSupplyTest,"ModArena.Gear.TwoFort",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFortSupplyTest::RunTest(const FString&)
{
    const FString Map=TEXT("2Fort");
    FFortressMap Floor;
    if(!TestTrue(TEXT("Load authored route graph"),FFortressMap::Load(Map,Floor))) return false;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT{GEngine->DestroyWorldContext(World); World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    auto* S=World->SpawnActor<AArenaState>();
    S->Layout=Map;
    S->Playlist=TEXT("CTF");
    S->SetActorHiddenInGame(false);
    S->BuildGeometry();
    TArray<FVector> Pads;
    for(int32 I=0;I<=ArenaGear::BlueSniperIndex;++I) Pads.Add(ArenaGear::Point(Map,I,true));
    const auto Spare=ArenaGear::WeaponPad(ArenaGear::BlueSniperIndex,true,true);
    TestEqual(TEXT("Both galleries offer the Circuit Minigun"),Spare.Slot,uint8(CircuitPlay::Minigun));
    TestFalse(TEXT("Gallery clocks independent"),Spare.Bit==(1u<<CircuitPlay::Minigun));
    TestEqual(TEXT("Three pairs of powers"),ArenaPowerups::ActiveCountFor(S),6);
    for(int32 I=0;I<6;++I){
        const FVector At=ArenaPowerups::Point(Map,I);
        TestTrue(TEXT("Matched powerup across the canal"),ArenaPowerups::Point(Map,I^1).Equals({-At.X,At.Y,At.Z}));
        TestEqual(TEXT("Matching effect and timing"),ArenaPowerups::Kind(S,I),I/2);
        Pads.Add(At);
    }
    const auto Body=FCollisionShape::MakeCapsule(34,88);
    for(int32 I=0;I<Pads.Num();++I){
        const FVector At=Pads[I],Feet=At-FVector(0,0,76),Lift(0,0,96);
        const auto Label=At.ToCompactString();
        TestTrue(TEXT("Clear of canal ")+Label,FMath::Abs(Feet.X)>2500 || Feet.Z>214);
        TestTrue(TEXT("Grounded ")+Label,World->LineTraceTestByChannel(Feet+FVector(0,0,4),Feet-FVector(0,0,4),ECC_Pawn));
        TestFalse(TEXT("Standing room ")+Label,World->OverlapBlockingTestByChannel(Feet+Lift,FQuat::Identity,ECC_Pawn,Body));
        auto Accessible=[&](const TArray<FFortressMap::FPath>& Paths){
            for(const auto& Path:Paths) for(int32 J=1;J<Path.Num();++J){
                const FVector Start=FMath::ClosestPointOnSegment(Feet,Path[J-1],Path[J]);
                if(FMath::Abs(Start.Z-Feet.Z)>1 || FVector::Dist(Start,Feet)>250) continue;
                if(!World->SweepTestByChannel(Start+Lift,Feet+Lift,FQuat::Identity,ECC_Pawn,Body)) return true;
            }
            return false;
        };
        TestTrue(TEXT("Walkable from the route graph ")+Label,Accessible(Floor.Routes) || Accessible(Floor.Links));
        for(int32 J=0;J<I;++J) TestTrue(TEXT("Separate pickup radii ")+Label,FVector::Dist(Pads[J],At)>224.);
        for(double Y:{0.,186.}) TestTrue(TEXT("Bridge health remains separate ")+Label,FVector::Dist(At,{0,Y,436})>224.);
    }
    auto* RelayState=World->SpawnActor<ARelayState>();
    RelayState->Layout=Map;
    RelayState->Playlist=TEXT("CTF");
    RelayState->GameModeClass=ARelayMode::StaticClass();
    RelayState->Ready=RelayState->bFromLobby=true;
    TestFalse(TEXT("Relay excludes generic loadouts"),ArenaGear::Enabled(RelayState));
    TestEqual(TEXT("Paired entry and culvert aid"),ArenaPowerups::ActiveCountFor(RelayState),4);
    for(int32 I=0;I<4;++I){
        TestEqual(TEXT("Health model on both routes"),ArenaPowerups::Kind(RelayState,I),2);
        auto* Hero=World->SpawnActor<ARelayRunner>(ArenaPowerups::Point(Map,I)+FVector(0,0,16),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!Hero || !Card) return false;
        Hero->SetPlayerState(Card);
        Card->Team=I%2;
        Hero->RelayRole=Relay::Engineer;
        Hero->RelayWeaponSlot=1;
        Hero->Health=60;
        TestEqual(TEXT("Wounded player receives aid"),ArenaPowerups::Treat(Hero),35);
        TestEqual(TEXT("Ordinary health cap"),ArenaPowerups::Treat(Hero),5);
        TestEqual(TEXT("Healthy player leaves pad ready"),ArenaPowerups::Treat(Hero),0);
        TestTrue(TEXT("Kit preserved"),Hero->Health==100 && Hero->RelayRole==Relay::Engineer && Hero->RelayWeaponSlot==1);
        Hero->Health=0;
        TestEqual(TEXT("No revive"),ArenaPowerups::Treat(Hero),0);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFacingSupplyTest,"ModArena.Gear.FacingWorlds",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFacingSupplyTest::RunTest(const FString&)
{
    using namespace ArenaGear;
    const FString Map=TEXT("FacingWorlds");
    TestEqual(TEXT("Keg cannot revive"),SupplyGain(Map,0),0);
    TestEqual(TEXT("Keg grants a hundred"),SupplyGain(Map,55),100);
    TestEqual(TEXT("Keg overheals to 199"),SupplyGain(Map,100),99);
    TestEqual(TEXT("No consumption at cap"),SupplyGain(Map,199),0);
    TestEqual(TEXT("Mega Health is never downgraded"),SupplyGain(Map,200),0);
    TestEqual(TEXT("Keg respawn"),SupplyDelay(Map),35.f);
    TestEqual(TEXT("Ordinary medkit"),SupplyGain(TEXT("2Fort"),40),35);
    TestEqual(TEXT("Ordinary medkit cap"),SupplyGain(TEXT("2Fort"),90),10);
    TestEqual(TEXT("Ordinary medkit respawn"),SupplyDelay(TEXT("2Fort")),9.f);

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT{GEngine->DestroyWorldContext(World); World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    auto* S=World->SpawnActor<AArenaState>();
    S->Layout=Map;
    S->SetActorHiddenInGame(false);
    S->BuildGeometry();
    for(bool Circuit:{false,true}){
        const int32 Red=SniperSlot(Circuit)-1;
        const auto RedPad=WeaponPad(Red,Circuit),BluePad=WeaponPad(BlueSniperIndex,Circuit);
        TestEqual(TEXT("Profile-specific sniper"),RedPad.Slot,Circuit?uint8(CircuitPlay::Needle):PrismSlot);
        TestEqual(TEXT("Same weapon in each tower"),RedPad.Slot,BluePad.Slot);
        TestTrue(TEXT("Red tower position"),Point(Map,Red,Circuit).Equals(FacingSniperPoint(-1.)));
        TestTrue(TEXT("Blue tower position"),Point(Map,BlueSniperIndex,Circuit).Equals(FacingSniperPoint(1.)));
        uint16 Bits=0;
        TArray<FVector> Pads;
        for(int32 Copy:{BlueApproach,RedApproach}){
            const auto Item=WeaponPad(Copy,Circuit);
            FVector Mirrored=Point(Map,Item.Slot-1,Circuit);
            Mirrored.X*=-1;
            TestTrue(TEXT("Same approach choice in both bases"),Point(Map,Copy,Circuit).Equals(Mirrored));
        }
        for(int32 I=0;I<=RedApproach;++I){
            if(!Circuit && I==MinigunPadIndex) continue;
            if(I!=ArmorIndex){
                const uint16 Bit=WeaponPad(I,Circuit).Bit;
                TestTrue(TEXT("Independent replicated weapon bit"),Bit!=0 && (Bits&Bit)==0);
                Bits|=Bit;
            }
            Pads.Add(Point(Map,I,Circuit));
        }
        for(int32 I=0;I<ArenaPowerups::Count;++I) Pads.Add(ArenaPowerups::Point(Map,I));
        for(int32 I=0;I<Pads.Num();++I){
            const FVector At=Pads[I];
            const FVector Feet=At-FVector(0,0,76);
            const auto Label=At.ToCompactString();
            TestTrue(TEXT("Supported ")+Label,World->LineTraceTestByChannel(
                Feet+FVector(0,0,4),Feet-FVector(0,0,4),ECC_Pawn));
            TestFalse(TEXT("Capsule clears ")+Label,World->OverlapBlockingTestByChannel(
                Feet+FVector(0,0,92),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88)));
            for(int32 J=0;J<I;++J)
                TestTrue(TEXT("Separated pickups ")+Label,FVector::Dist(Pads[J],At)>224.);
            for(double Offset:{0.,360.})
                TestTrue(TEXT("CTF and Domination keg clearance ")+Label,FVector::Dist(At,{0,Offset,756})>224.);
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPrismOpeningTest,"ModArena.AI.PrismOpening",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPrismOpeningTest::RunTest(const FString& Parameters)
{
    using namespace ArenaGear;
    FArenaRules R;
    for(int32 N=0;N<=5;++N){
        TestEqual(TEXT("Only two through four rivals"),PrismOpening(true,TEXT("Foundry"),N,R),
            N>=2 && N<=4?2.25f:0.f);
    }
    TestEqual(TEXT("Other games and hosted rooms"),PrismOpening(false,TEXT("Foundry"),4,R),0.f);
    for(const TCHAR* Map:{TEXT("PumpHouse"),TEXT("Spillway"),TEXT("2Fort"),TEXT("Cableworks")})
        TestEqual(TEXT("Other arenas"),PrismOpening(true,Map,4,R),0.f);
    R.Switches=FArenaRules::LowGravity;
    TestEqual(TEXT("Movement options"),PrismOpening(true,TEXT("Foundry"),4,R),0.f);
    R.Switches=0;
    R.Title=TEXT("ORBIT");
    TestEqual(TEXT("Other profile"),PrismOpening(true,TEXT("Foundry"),4,R),0.f);
    R.Title=TEXT("FOUNDRY");
    R.CatalogMask=7;
    TestEqual(TEXT("Restricted catalog"),PrismOpening(true,TEXT("Foundry"),4,R),0.f);
    R.CatalogMask=FArenaRules::FullCatalog;
    R.Resources.Mask=7;
    TestEqual(TEXT("Custom resources"),PrismOpening(true,TEXT("Foundry"),4,R),0.f);
    R.Resources.Mask=0;
    TestEqual(TEXT("Refill remains stock"),RefillDelay(PrismSlot,false,R.Resources),RespawnSeconds);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaArmorTest,"ModArena.Gear.Armor",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaArmorTest::RunTest(const FString& Parameters)
{
    using namespace ArenaGear;
    FArenaGearState Bag;
    TestEqual(TEXT("Start without armor"),DamageAfterArmor(Bag,12),12);
    TestEqual(TEXT("Grant"),Recharge(Bag),25);
    TestEqual(TEXT("Duplicate"),Recharge(Bag),0);
    TestEqual(TEXT("One point"),DamageAfterArmor(Bag,1),0);
    TestEqual(TEXT("Partial refill"),Recharge(Bag),1);
    TestEqual(TEXT("Rounded share"),DamageAfterArmor(Bag,11),3);
    TestEqual(TEXT("Residual armor"),int32(Bag.Armor),17);
    TestEqual(TEXT("Exhaustion"),DamageAfterArmor(Bag,105),88);
    TestEqual(TEXT("Empty"),int32(Bag.Armor),0);
    TestEqual(TEXT("Full hit"),DamageAfterArmor(Bag,105),105);
    TestEqual(TEXT("Grant again"),Recharge(Bag),25);
    TestEqual(TEXT("No integer overflow"),DamageAfterArmor(Bag,MAX_int32),MAX_int32-25);
    TestEqual(TEXT("No implicit equipment"),int32(Bag.Owned),1);
    for(const TCHAR* Map:{TEXT("Foundry"),TEXT("PumpHouse"),TEXT("Spillway"),TEXT("2Fort"),TEXT("Cableworks")}){
        const FVector At=Point(Map,ArmorIndex);
        TestTrue(TEXT("Upper route"),At.Z>300);
        TestTrue(TEXT("Distinct from Tide and Nova"),FVector::Dist(At,Point(Map,0))>212 && FVector::Dist(At,Point(Map,1))>212);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGearSelectionTest,"ModArena.Gear.Selection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaGearSelectionTest::RunTest(const FString& Parameters)
{
    FArenaGearState Bag;
    TestEqual(TEXT("One slot"),ArenaGear::Cycle(Bag,-1),uint8(0));
    TestFalse(TEXT("Unowned"),ArenaGear::Choose(Bag,1));
    TestFalse(TEXT("Bad slot"),ArenaGear::Choose(Bag,255));
    TestTrue(TEXT("Grant nova"),ArenaGear::Give(Bag,2));
    TestFalse(TEXT("Duplicate"),ArenaGear::Give(Bag,2));
    TestEqual(TEXT("No auto equip"),Bag.Selected,uint8(0));
    TestEqual(TEXT("Skip gap"),ArenaGear::Cycle(Bag,1),uint8(2));
    TestTrue(TEXT("Equip"),ArenaGear::Choose(Bag,2));
    TestFalse(TEXT("Same slot"),ArenaGear::Choose(Bag,2));
    TestEqual(TEXT("Wrap"),ArenaGear::Cycle(Bag,1),uint8(0));
    TestTrue(TEXT("Previous"),ArenaGear::Choose(Bag,Bag.Previous));
    TestEqual(TEXT("Restore pulse"),Bag.Selected,uint8(0));
    TestTrue(TEXT("Grant tide"),ArenaGear::Give(Bag,1));
    TestEqual(TEXT("Forward"),ArenaGear::Cycle(Bag,1),uint8(1));
    TestEqual(TEXT("Back"),ArenaGear::Cycle(Bag,-1),uint8(2));
    TestTrue(TEXT("Swap again"),ArenaGear::Choose(Bag,Bag.Previous));
    TestEqual(TEXT("Restore nova"),Bag.Selected,uint8(2));
    return true;
}
#endif
