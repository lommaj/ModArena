#include "ArenaCatalog.h"
#include "ArenaMode.h"
#include "ArenaIdentity.h"
#include "ArenaInstance.h"
#include "ArenaModBrowser.h"
#include "Engine/Engine.h"
#include "Engine/PendingNetGame.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltBallistics.h"
#include "Conversion/RelayMode.h"
#include "Conversion/CircuitMode.h"
#include "Conversion/CircuitPlay.h"
#include "Kismet/GameplayStatics.h"
#include "Hash/Blake3.h"
#include "Misc/PackageName.h"

namespace ArenaCatalog
{
// Wire order is local to each catalog. The action ID is the stable event key.
// Priority is a relative preference. Zero means a fallback or a fixed kit.
const FRow Base[BaseSize]={
    {TEXT("PULSE"),TEXT("pulse"),0,100,{1.f,.74f,.28f},EForm::Pulse,TEXT("starter"),8000,0,0,10,105,false,TEXT("/Game/Pickups/Armory/SM_Pulse158")},
    {TEXT("TIDE"),TEXT("fan"),16,950,{1.f,.70f,.24f},EForm::Tide,TEXT("spread"),2400,2,0,10,12,false,TEXT("/Game/Pickups/Armory/SM_Tide")},
    {TEXT("NOVA"),TEXT("burst"),80,75,{1.f,.56f,.14f},EForm::Nova,TEXT("rapid"),4200,1,0,12,18,false,TEXT("/Game/Pickups/Armory/SM_Nova")},
    {TEXT("FLUX"),TEXT("orbit"),0,360,{.16f,.92f,1.f},EForm::Flux,TEXT("contact"),220,8,0,55,80,false,TEXT("/Game/Pickups/Armory/SM_Flux158")},
    {TEXT("COMET"),TEXT("bounce"),10,800,{1.f,.18f,.14f},EForm::Comet,TEXT("arc"),2300,3,0,0,0,false,TEXT("/Game/Pickups/Armory/SM_Comet158")},
    {TEXT("VORTEX"),TEXT("splash"),12,800,{1.f,.44f,.06f},EForm::Vortex,TEXT("impact"),3500,4,0,0,0,false,TEXT("/Game/Pickups/Armory/SM_Vortex158")},
    {TEXT("ARC"),TEXT("channel"),100,50,{.26f,.78f,1.f},EForm::Arc,TEXT("sustained"),1966,5,0,0,0,false,TEXT("/Game/Pickups/Armory/SM_Arc158")},
    {TEXT("PRISM"),TEXT("focus"),10,1450,{.12f,.86f,1.f},EForm::Prism,TEXT("precision"),8000,6,0,0,0,false,TEXT("/Game/Pickups/Armory/SM_Prism158")},
    {TEXT("ECLIPSE"),TEXT("field"),40,105,{.08f,.74f,1.f},EForm::Eclipse,TEXT("control"),2600,7,0,0,0,false,TEXT("/Game/Pickups/Armory/SM_Eclipse158")},
    {TEXT("BFG10K"),TEXT("bfg10k"),15,200,{.12f,1.f,.36f},EForm::BFG10K,TEXT("super"),4200,9,0,100,100,false,TEXT("/Game/Pickups/Armory/SM_BFG10K")}
};
static FRow CircuitRow(uint8 Slot,const TCHAR* Label,const TCHAR* Action,FLinearColor Tint,EForm Form,
                       const TCHAR* Category,uint8 Priority,const TCHAR* Mesh)
{
    const auto Main=CircuitPlay::Rule(Slot);
    return {Label,Action,Main.MaxCharge,Main.DelayMS,Tint,Form,Category,Main.Range,Priority,0,
            Main.Value,CircuitPlay::Rule(Slot,true).Value,false,Mesh};
}
static_assert(int32(CircuitPlay::Count)==CircuitSize);
const FRow Circuit[CircuitSize]={
    CircuitRow(CircuitPlay::Duet,TEXT("DUET"),TEXT("duet"),{.025f,1.f,.73f},EForm::Duet,TEXT("paired"),0,TEXT("/Game/Pickups/Armory/SM_Duet158")),
    CircuitRow(CircuitPlay::Loop,TEXT("LOOP"),TEXT("loop"),{1.f,.072f,.31f},EForm::Loop,TEXT("return"),2,TEXT("/Game/Pickups/Armory/SM_Loop")),
    CircuitRow(CircuitPlay::Vault,TEXT("VAULT"),TEXT("vault"),{1.f,.62f,.065f},EForm::Vault,TEXT("vault"),3,TEXT("/Game/Pickups/Armory/SM_Vault158")),
    CircuitRow(CircuitPlay::Chorus,TEXT("CHORUS"),TEXT("chorus"),{1.f,.225f,.026f},EForm::Chorus,TEXT("triad"),1,TEXT("/Game/Pickups/Armory/SM_Chorus158")),
    CircuitRow(CircuitPlay::Needle,TEXT("NEEDLE"),TEXT("needle"),{.61f,.18f,1.f},EForm::Needle,TEXT("lens"),6,TEXT("/Game/Pickups/Armory/SM_Needle")),
    CircuitRow(CircuitPlay::Nexus,TEXT("NEXUS"),TEXT("nexus"),{.028f,.76f,1.f},EForm::Nexus,TEXT("resonance"),5,TEXT("/Game/Pickups/Armory/SM_Nexus")),
    CircuitRow(CircuitPlay::Bloom,TEXT("BLOOM"),TEXT("bloom"),{.41f,1.f,.042f},EForm::Bloom,TEXT("split"),4,TEXT("/Game/Pickups/Armory/SM_Bloom")),
    CircuitRow(CircuitPlay::Wisp,TEXT("WISP"),TEXT("wisp"),{.56f,.78f,1.f},EForm::Wisp,TEXT("guide"),7,TEXT("/Game/Pickups/Armory/SM_Wisp158")),
    CircuitRow(CircuitPlay::Crown,TEXT("CROWN"),TEXT("crown"),{1.f,.43f,.038f},EForm::Crown,TEXT("control"),8,TEXT("/Game/Pickups/Armory/SM_Crown")),
    CircuitRow(CircuitPlay::ImpactHammer,TEXT("HAMMER"),TEXT("impacthammer"),{1.f,.64f,.12f},EForm::ImpactHammer,TEXT("melee"),0,TEXT("/Game/Pickups/Armory/SM_ImpactHammer158")),
    CircuitRow(CircuitPlay::Minigun,TEXT("MINIGUN"),TEXT("minigun"),{.86f,.52f,.14f},EForm::Minigun,TEXT("rotary"),5,TEXT("/Game/Pickups/Armory/SM_Minigun158")),
    CircuitRow(CircuitPlay::Translocator,TEXT("TRANSLOCATOR"),TEXT("translocator"),{.12f,.92f,1.f},EForm::Translocator,TEXT("beacon"),0,TEXT("/Game/Pickups/Armory/SM_Translocator158"))
};

bool IsCircuit(const AArenaState* State)
{
    return State && State->GameModeClass==ACircuitMode::StaticClass();
}

const FRow Salt[]={
    {TEXT("SPARK"),TEXT("spark"),0,150,{1,.27f,.025f},EForm::Spark,TEXT("starter"),8000,0,0,28,0,false,TEXT("/Game/Pickups/Armory/SM_Spark")},
    {TEXT("WAVE"),TEXT("wave"),0,110,{.015f,.56f,1},EForm::Wave,TEXT("assault"),8000,0,2,36,0,true,TEXT("/Game/Pickups/Armory/SM_Wave")},
    {TEXT("PRISM"),TEXT("saltprism"),0,1150,{1,.07f,.45f},EForm::SaltPrism,TEXT("precision"),8000,0,4,115,0,true,TEXT("/Game/Pickups/Armory/SM_SaltPrism")},
    {TEXT("SKIP"),TEXT("skip"),0,85,{.59f,.13f,1.f},EForm::Skip,TEXT("compact"),2400,0,1,22,0,false,TEXT("/Game/Pickups/Armory/SM_Skip158")},
    {TEXT("REACH"),TEXT("reach"),0,260,{.40f,.88f,1.f},EForm::Reach,TEXT("distance"),9600,0,3,53,0,true,TEXT("/Game/Pickups/Armory/SM_Reach158")},
    {TEXT("FOLD"),TEXT("fold"),0,580,{1.f,.32f,.085f},EForm::Fold,TEXT("spread"),1850,0,3,18,0,false,TEXT("/Game/Pickups/Armory/SM_Fold158")},
    {TEXT("CHIME"),TEXT("chime"),0,185,{.10f,1.f,.62f},EForm::Chime,TEXT("support"),3200,0,3,32,0,false,TEXT("/Game/Pickups/Armory/SM_Chime158")},
    {TEXT("KNOT"),TEXT("knot"),0,240,{1.f,.024f,.086f},EForm::Knot,TEXT("contact"),195,0,1,55,0,false,TEXT("/Game/Pickups/Armory/SM_Knot158")},
    {TEXT("VEIL"),TEXT("veil"),0,165,{1.f,.78f,.095f},EForm::Veil,TEXT("utility"),3500,0,2,34,0,false,TEXT("/Game/Pickups/Armory/SM_Veil158")},
    {TEXT("M4A1S"),TEXT("m4a1s"),0,95,{.18f,.62f,1.f},EForm::M4A1S,TEXT("assault"),8000,0,2,33,0,true,TEXT("/Game/Pickups/Armory/SM_M4A1S158")},
    {TEXT("DEAGLE"),TEXT("deagle"),0,260,{.92f,.82f,.52f},EForm::Deagle,TEXT("sidearm"),6200,0,1,53,0,true,TEXT("/Game/Pickups/Armory/SM_Deagle158")}
};
const FRow Relay[]={
    {TEXT("SWIFT"),TEXT("swift"),0,95,{.02f,.95f,.66f},EForm::Courier,TEXT("courier"),8000,0,0,18,30,false,TEXT("/Game/Pickups/Armory/SM_Swift158")},
    {TEXT("BASTION"),TEXT("bastion"),0,680,{1,.68f,.12f},EForm::Warden,TEXT("warden"),8000,0,0,85,95,false,TEXT("/Game/Pickups/Armory/SM_Bastion158")},
    {TEXT("MENDER"),TEXT("mender"),0,115,{.16f,1.f,.66f},EForm::Mender,TEXT("medic"),8000,0,0,22,36,false,TEXT("/Game/Pickups/Armory/SM_Mender158")},
    {TEXT("ANCHOR"),TEXT("anchor"),0,780,{1.f,.54f,.09f},EForm::Anchor,TEXT("keeper"),8000,0,0,95,105,false,TEXT("/Game/Pickups/Armory/SM_Anchor158")},
    {TEXT("KITE"),TEXT("kite"),0,480,{.52f,.83f,1.f},EForm::Kite,TEXT("scout"),8000,0,0,62,75,false,TEXT("/Game/Pickups/Armory/SM_Kite158")},
    {TEXT("WEAVER"),TEXT("weaver"),0,75,{.72f,.22f,1.f},EForm::Weaver,TEXT("engineer"),4500,0,0,16,43,false,TEXT("/Game/Pickups/Armory/SM_Weaver158")},
    {TEXT("PYRO"),TEXT("flamethrower"),0,85,{1.f,.36f,.08f},EForm::Flamethrower,TEXT("pyro"),1200,0,0,14,24,false,TEXT("/Game/Pickups/Armory/SM_Flamethrower158")},
    {TEXT("TRANQ"),TEXT("tranquilizer"),0,340,{.18f,.92f,.52f},EForm::Tranquilizer,TEXT("spy"),5200,0,0,26,40,false,TEXT("/Game/Pickups/Armory/SM_Tranquilizer158")},
    {TEXT("RAILPISTOL"),TEXT("railpistol"),0,290,{.16f,.84f,1.f},EForm::RailPistol,TEXT("engineer"),6000,0,0,32,48,false,TEXT("/Game/Pickups/Armory/SM_RailPistol158")}
};
const FRow RelaySidearmsArr[]={
    {TEXT("INCENDIARY"),TEXT("incendiary"),0,820,{1.f,.44f,.08f},EForm::Incendiary,TEXT("pyro_alt"),4200,0,0,72,85,false,TEXT("/Game/Pickups/Armory/SM_Incendiary158")},
    {TEXT("WRENCH"),TEXT("wrench"),0,320,{.92f,.68f,.22f},EForm::Wrench,TEXT("engineer_alt"),220,0,0,48,65,false,TEXT("/Game/Pickups/Armory/SM_Wrench158")},
    {TEXT("INJECTOR"),TEXT("injector"),0,480,{.16f,1.f,.71f},EForm::Mender,TEXT("medic_alt"),200,0,0,30,30,false,TEXT("/Game/Pickups/Armory/SM_Injector158")}
};
TConstArrayView<FRow> RelaySidearms()
{
    return RelaySidearmsArr;
}
const FRow Beam[]={{TEXT("LANCE"),TEXT("lance"),0,670,{.29f,.38f,1},EForm::Sleeve,TEXT("instant"),8000,0,0,36,105,false,TEXT("/Game/Pickups/Armory/SM_LanceSleeve")}};
const FRow Freeze[]={{TEXT("RIME"),TEXT("rime"),0,150,{.1f,.84f,1},EForm::Frost,TEXT("freeze"),8000,0,0,36,105,false,TEXT("/Game/Pickups/Armory/SM_Rime158")}};
const FRow InstaFreeze[]={{TEXT("GLACIER"),TEXT("glacier"),0,670,{.045f,.72f,1},EForm::Beam,TEXT("instant"),8000,0,0,36,105,false,TEXT("/Game/Pickups/Armory/SM_Glacier158")}};
const FRow Surge[]={{TEXT("SURGE"),TEXT("surge"),0,150,{.45f,1,.038f},EForm::Surge,TEXT("mobility"),8000,0,0,36,105,false,TEXT("/Game/Pickups/Armory/SM_Surge158")}};

static const TCHAR* const PackIds[]={TEXT("arena"),TEXT("beam"),TEXT("freeze"),TEXT("instafreeze"),TEXT("salt"),TEXT("surge"),TEXT("relay"),TEXT("circuit")};

TConstArrayView<FRow> Rows(const FString& Pack)
{
    if(Pack=="arena") return Base;
    if(Pack=="circuit") return Circuit;
    if(Pack=="beam") return Beam;
    if(Pack=="freeze") return Freeze;
    if(Pack=="instafreeze") return InstaFreeze;
    if(Pack=="salt") return Salt;
    if(Pack=="surge") return Surge;
    if(Pack=="relay") return Relay;
    return {};
}

FText FRow::Name() const
{
    // Persistent recipe and telemetry IDs are independent of the player's weapon name.
    const TCHAR* Title=Label;
    switch(Form){
    case EForm::Pulse: Title=TEXT("CARBINE"); break;
    case EForm::Tide: Title=TEXT("SHOTGUN"); break;
    case EForm::Nova: Title=TEXT("MACHINE GUN"); break;
    case EForm::Flux: Title=TEXT("GAUNTLET"); break;
    case EForm::Comet: Title=TEXT("GRENADE LAUNCHER"); break;
    case EForm::Vortex: Title=TEXT("ROCKET LAUNCHER"); break;
    case EForm::Arc: Title=TEXT("LIGHTNING GUN"); break;
    case EForm::Prism: Title=TEXT("RAILGUN"); break;
    case EForm::Eclipse: Title=TEXT("PLASMA CANNON"); break;
    case EForm::Beam: case EForm::Sleeve: Title=TEXT("RAILGUN"); break;
    case EForm::Frost: Title=TEXT("FREEZE RIFLE"); break;
    case EForm::Surge: Title=TEXT("SURGE RIFLE"); break;
    case EForm::Spark: Title=TEXT("PISTOL"); break;
    case EForm::Wave: Title=TEXT("ASSAULT RIFLE"); break;
    case EForm::SaltPrism: Title=TEXT("SNIPER RIFLE"); break;
    case EForm::Skip: Title=TEXT("SMG"); break;
    case EForm::Reach: Title=TEXT("MARKSMAN RIFLE"); break;
    case EForm::Fold: Title=TEXT("SHOTGUN"); break;
    case EForm::Chime: Title=TEXT("MEDIC RIFLE"); break;
    case EForm::Knot: Title=TEXT("KNIFE"); break;
    case EForm::Veil: Title=TEXT("RECALL PISTOL"); break;
    case EForm::Duet: Title=TEXT("ENFORCER"); break;
    case EForm::Loop: Title=TEXT("RIPPER"); break;
    case EForm::Vault: Title=TEXT("GES BIO-RIFLE"); break;
    case EForm::Chorus: Title=TEXT("PULSE GUN"); break;
    case EForm::Needle: Title=TEXT("SNIPER RIFLE"); break;
    case EForm::Nexus: Title=TEXT("SHOCK RIFLE"); break;
    case EForm::Bloom: Title=TEXT("FLAK CANNON"); break;
    case EForm::Wisp: Title=TEXT("EIGHTBALL ROCKETS"); break;
    case EForm::Crown: Title=TEXT("REDEEMER"); break;
    case EForm::Courier: Title=TEXT("SCOUT NAILGUN"); break;
    case EForm::Warden: Title=TEXT("PIPEBOMB LAUNCHER"); break;
    case EForm::Mender:
        Title=FCString::Strcmp(Action,TEXT("injector"))==0?TEXT("INJECTOR"):TEXT("MEDIC SUPER-NAIL");
        break;
    case EForm::Anchor: Title=TEXT("SOLDIER ROCKETS"); break;
    case EForm::Kite: Title=TEXT("RECON LASER RIFLE"); break;
    case EForm::Weaver: Title=TEXT("ASSAULT CANNON"); break;
    case EForm::ImpactHammer: Title=TEXT("IMPACT HAMMER"); break;
    case EForm::Minigun: Title=TEXT("MINIGUN"); break;
    case EForm::Translocator: Title=TEXT("TRANSLOCATOR"); break;
    case EForm::Flamethrower: Title=TEXT("FLAMETHROWER"); break;
    case EForm::Incendiary: Title=TEXT("INCENDIARY CANNON"); break;
    case EForm::Tranquilizer: Title=TEXT("TRANQUILIZER GUN"); break;
    case EForm::Wrench: Title=TEXT("ENGINEER WRENCH"); break;
    case EForm::RailPistol: Title=TEXT("RAIL PISTOL"); break;
    case EForm::BFG10K: Title=TEXT("BFG10K"); break;
    case EForm::M4A1S: Title=TEXT("M4A1-S CARBINE"); break;
    case EForm::Deagle: Title=TEXT("DESERT EAGLE"); break;
    default: break;
    }
    return FText::AsLocalizable_Advanced(TEXT("ModArena.Weapons"),Action,Title);
}

FString Profile(const AArenaState* S)
{
    if(!S) return TEXT("none");
    if(IsCircuit(S)) return TEXT("circuit");
    const auto& Rules=S->PlaylistRules();
    if(Rules.Kind==EArenaPlaylistKind::InstaFreeze || Rules.Kind==EArenaPlaylistKind::InstaFreezeCTF ||
       Rules.Kind==EArenaPlaylistKind::Instagib ||
       Rules.Kind==EArenaPlaylistKind::FreezeTag || Rules.Kind==EArenaPlaylistKind::SaltRun)
        return Rules.CatalogKey;
    if(S->Rules.Title=="SURGE") return TEXT("surge");
    if(S->GameModeClass && S->GameModeClass->GetName()=="RelayMode") return TEXT("relay");
    if(Rules.bStandardArena) return Rules.CatalogKey;
    return TEXT("none");
}

int32 Kit(const AArenaRunner* Player)
{
    if(const auto* P=Cast<ASaltRunner>(Player)) return P->Kit;
    if(const auto* P=Cast<ARelayRunner>(Player)){
        if(P->RelayWeaponSlot==1){
            if(P->RelayRole==Relay::Pyro) return Relay::Count+0;
            if(P->RelayRole==Relay::Engineer) return Relay::Count+1;
            if(P->RelayRole==Relay::Spy) return Relay::Count+2;
            if(P->RelayRole==Relay::Mender) return Relay::Count+4;
            if(P->HasSecondaryWeapon()) return Relay::Count+3; // Shared backup Shotgun (SM_Tide)
        }
        return P->RelayRole;
    }
    return 0;
}

const FRow& View(const AArenaState* State,int32 Slot,int32 KitIndex)
{
    const FString Pack=Profile(State);
    const auto Items=Rows(Pack);
    const int32 Index=(Pack=="arena" || Pack=="circuit")?Slot:KitIndex;
    if(Pack=="relay" && Index>=Relay::Count){
        const int32 Sub=Index-Relay::Count;
        if(Sub==0) return RelaySidearmsArr[0];
        if(Sub==1) return RelaySidearmsArr[1];
        if(Sub==2) return Salt[7]; // Spy knife (Knot)
        if(Sub==4) return RelaySidearmsArr[2];
        if(Sub==3) return Base[1]; // Shared backup Shotgun (Tide)
    }
    if(Items.IsEmpty()) return Base[0];
    return Items[Items.IsValidIndex(Index)?Index:0];
}

static bool Validate(const FString& Pack,TConstArrayView<FRow> Items,bool Assets)
{
    const auto Registered=Rows(Pack);
    if(Items.IsEmpty() || Items.Num()!=Registered.Num() || Items[0].MaxCharge || Items[0].Cost) return false;
    TSet<FString> Names,Actions;
    for(int32 I=0;I<Items.Num();++I){
        const auto& R=Items[I];
        if(!R.Label || !*R.Label || !R.Action || !*R.Action || !R.Category || !*R.Category ||
           Names.Contains(R.Label) || Actions.Contains(R.Action) || R.Form>=EForm::Count ||
           FCString::Strcmp(R.Action,Registered[I].Action) || R.Form!=Registered[I].Form ||
           R.DelayMS<50 || R.DelayMS>3000 || R.BotRange==0 || !FMath::IsFinite(R.Tint.R) ||
           !FMath::IsFinite(R.Tint.G) || !FMath::IsFinite(R.Tint.B) || !FMath::IsFinite(R.Tint.A)) return false;
        if(!Registered[I].Collector || !R.Collector || !*R.Collector ||
            FCString::Strcmp(R.Collector,Registered[I].Collector) ||
            (Assets && !FPackageName::DoesPackageExist(R.Collector))) return false;
        Names.Add(R.Label);
        Actions.Add(R.Action);
    }
    if(Assets && Pack=="relay"){
        for(const auto& S:RelaySidearmsArr)
            if(!S.Collector || !*S.Collector || !FPackageName::DoesPackageExist(S.Collector)) return false;
    }
    return true;
}

static const TCHAR* Version(const FString& Pack)
{
    // Every mode replicates FArenaRules. Reject peers from before CatalogMask
    // in the mandatory base handshake, before either side receives a game state.
    if(Pack=="arena") return TEXT("1.2.0");
    if(Pack=="relay") return TEXT("1.5.0");
    if(Pack=="circuit") return TEXT("1.2.0");
    return Pack=="salt"?TEXT("1.9.0"):TEXT("1.0.0");
}

static FString Fingerprint(const FString& Pack,TConstArrayView<FRow> Items)
{
    FString Canonical=TEXT("arena-kit-v2|")+Pack+TEXT("@")+Version(Pack);
    for(int32 I=0;I<Items.Num();++I){
        const auto& R=Items[I];
        Canonical+=FString::Printf(TEXT("|%d,%s,%s,%s,%u,%s,%u,%u,%u,%u,%u,%u,%u,%d,%s"),I,
            R.Action,R.Label,R.Category,uint32(R.Form),R.Collector?R.Collector:TEXT("generated"),
            uint32(R.MaxCharge),uint32(R.DelayMS),uint32(R.BotRange),uint32(R.Priority),
            uint32(R.Cost),uint32(R.Primary),uint32(R.Secondary),int32(R.Cross),*R.Tint.ToFColor(true).ToHex());
    }
    if(Pack=="salt"){
        Canonical+=FString::Printf(TEXT("|econ=%d,%d,%d,%d,%d,%d,%d,%d,%d|armor=%d,%d|heal=%d,%d|fan=%d,%d|once=1"),
            SaltShop::StartingCash,SaltShop::MaxCash,SaltShop::HelmetCost,SaltShop::DefuseKitCost,
            SaltShop::HECost,SaltShop::SmokeCost,SaltShop::FlashCost,SaltShop::RoundWinBonus,SaltShop::LossBonusBase,
            SaltShop::ArmorCost,SaltShop::ArmorCapacity,SaltShop::Restore,SaltShop::Radius,SaltShop::FanCount,SaltShop::FanStep);
        for(int32 I=0;I<Items.Num();++I)
            Canonical+=FString::Printf(TEXT("|price=%d,%d"),SaltShop::DollarCost(I),SaltShop::KillReward(I));
        static_assert(UE_ARRAY_COUNT(SaltAmmo::Rules)==SaltSize);
        for(const auto& Rule:SaltAmmo::Rules)
            Canonical+=FString::Printf(TEXT("|ammo=%d,%d,%d"),Rule.Capacity,Rule.Reserve,Rule.ReloadMS);
        for(const auto& Kit:SaltBallistics::Kits)
            Canonical+=FString::Printf(TEXT("|hit=%d,%d,%d"),Kit.Critical,Kit.Depth,int32(Kit.SinglePress));
        Canonical+=FString::Printf(TEXT("|transfer=%d,%d,%d"),SaltShop::PickupRadius,SaltShop::MaxDrops,SaltShop::Hover);
        for(int32 I=0;I<Items.Num();++I) for(bool Attack:{false,true})
            Canonical+=SaltShop::Restriction(I,Attack)?TEXT("0"):TEXT("1");
    }
    if(Pack=="circuit"){
        // Include timing, resources and area behavior for both actions.
        for(uint8 I=0;I<CircuitPlay::Count;++I) for(bool Alt:{false,true}){
            const auto R=CircuitPlay::Rule(I,Alt);
            Canonical+=FString::Printf(TEXT("|%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d"),
                R.MaxCharge,R.Cost,R.DelayMS,R.Value,R.Count,R.Range,R.Radius,R.Area,R.Steps,R.Speed,int32(Alt));
            Canonical+=FString::Printf(TEXT(",%d"),CircuitPlay::HeadDamage(I,Alt));
        }
    }
    if(Pack=="relay"){
        for(const auto& R:RelaySidearmsArr){
            Canonical+=FString::Printf(TEXT("|sub=%s,%s,%u,%s,%u,%u,%u,%u"),
                R.Action,R.Label,uint32(R.Form),R.Collector?R.Collector:TEXT("generated"),
                uint32(R.DelayMS),uint32(R.BotRange),uint32(R.Primary),uint32(R.Secondary));
        }
    }
    FTCHARToUTF8 Bytes(*Canonical);
    return LexToString(FBlake3::HashBuffer(Bytes.Get(),Bytes.Length()));
}

bool Trade(const FString& Pack,int32 Owned,int32 Wanted,int32 Credits,int32& Balance)
{
    Balance=Credits;
    const auto Items=Rows(Pack);
    if(Pack!="salt" || !Items.IsValidIndex(Owned) || !Items.IsValidIndex(Wanted) ||
       Owned==Wanted || Credits<0 || Credits>SaltShop::MaxCash) return false;
    const int32 Price=SaltShop::DollarCost(Wanted)-SaltShop::DollarCost(Owned);
    if(Credits<Price || Credits-Price>SaltShop::MaxCash) return false;
    Balance=Credits-Price;
    return true;
}

FString Digest(const FString& Pack)
{
    static const auto Digests=[](){
        TMap<FString,FString> Result;
        for(const auto* Id:PackIds){
            const auto Items=Rows(Id);
            if(Validate(Id,Items,false)) Result.Add(Id,Fingerprint(Id,Items));
        }
        return Result;
    }();
    return Digests.FindRef(Pack);
}

static FString Option(const FString& Pack)
{
    return Pack=="arena"?FString(TEXT("ArenaEquipment")):TEXT("ArenaKit_")+Pack;
}

FString Login()
{
    TArray<FString> Values;
#if WITH_EDITOR
    FString Missing,Stale;
    if(FParse::Param(FCommandLine::Get(),TEXT("CatalogAdmissionProof"))){
        FParse::Value(FCommandLine::Get(),TEXT("MissingKit="),Missing);
        FParse::Value(FCommandLine::Get(),TEXT("StaleKit="),Stale);
    }
#endif
    for(const auto* Id:PackIds){
        auto Hash=Digest(Id);
#if WITH_EDITOR
        if(Missing==Id) continue;
        if(Stale==Id && !Hash.IsEmpty()) Hash[0]=Hash[0]=='0'?'1':'0';
#endif
        if(!Hash.IsEmpty() && Validate(Id,Rows(Id),true))
            Values.Add(Option(Id)+TEXT("=")+Hash);
    }
    return FString::Join(Values,TEXT("?"));
}

FString Mismatch(const FString& Pack)
{
    if(Pack=="arena") return TEXT("Equipment versions do not match. Install the same ModArena build as the host.");
    return TEXT("Requires ")+Pack+TEXT(" kit ")+Version(Pack)+TEXT(". Install the host's version and rejoin.");
}

bool IsMismatch(const FString& Message)
{
    // A previously installed host can still require one of the original kits.
    if(Message.Equals(TEXT("Requires circuit kit 1.1.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires circuit kit 1.0.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires relay kit 1.4.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires relay kit 1.3.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.7.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.6.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.5.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.4.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.3.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.2.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.1.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires salt kit 1.0.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires relay kit 1.2.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires relay kit 1.1.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    if(Message.Equals(TEXT("Requires relay kit 1.0.0. Install the host's version and rejoin."),ESearchCase::CaseSensitive)) return true;
    for(const auto* Id:PackIds) if(Message.Equals(Mismatch(Id),ESearchCase::CaseSensitive)) return true;
    return false;
}

void CheckPeer(const FString& Options,FString& Error,const FString& Pack)
{
    if(!Error.IsEmpty()) return;
    auto Require=[&](const FString& Id){
        const auto Hash=Digest(Id);
        if(Hash.IsEmpty()){ Error=TEXT("The server equipment catalog is invalid."); return; }
        if(UGameplayStatics::ParseOption(Options,*Option(Id))!=Hash) Error=Mismatch(Id);
    };
    Require(TEXT("arena"));
    if(Error.IsEmpty() && Pack!="arena") Require(Pack);
}
}

FString UArenaLocalPlayer::GetGameLoginOptions() const
{
    FString Options=ArenaCatalog::Login()+ArenaIdentity::LoginOptions();
    // Only advertise the selected rules. On server travel, a checked room
    // proposal can also supply the ID. Never read an arbitrary peer's path.
    FString Selected;
    if(const auto* G=Cast<UArenaInstance>(GetGameInstance())){
        Selected=G->LobbyProfile;
        const auto* Context=G->GetWorldContext();
        if(Context && Context->PendingNetGame){
            const auto* Next=Context->PendingNetGame->URL.GetOption(TEXT("Profile="),nullptr);
            if(Next){
                const FString Profile(Next);
                if(!G->CheckedCommunity.IsEmpty() && Profile==TEXT("Community_")+G->CheckedCommunity)
                    Selected=G->CheckedCommunity;
                else if(Profile!=TEXT("Community_")+Selected) Selected.Reset();
            }
        }
    }
    if(!Selected.IsEmpty()){
        FArenaCommunityPlan Plan;
        const auto Pin=FModBrowser::NetworkPin(Selected,&Plan);
        if(!Pin.IsEmpty()){
            Options+=TEXT("?ArenaCommunity=")+Pin;
            const FString Parents=Plan.ParentPins();
            if(!Parents.IsEmpty()) Options+=TEXT("?ArenaBases=")+Parents;
        }
    }
    return Options;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoreCatalogTest,"ModArena.Gear.Catalog",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FCoreCatalogTest::RunTest(const FString&)
{
    using namespace ArenaCatalog;
    TestTrue(TEXT("Base includes corrected starter damage and timing"),FString(Version(TEXT("arena")))==TEXT("1.2.0"));
    TestTrue(TEXT("Salt series version"),Mismatch(TEXT("salt")).Contains(TEXT("salt kit 1.9.0.")));
    TestTrue(TEXT("Recognize previous Salt host"),IsMismatch(TEXT("Requires salt kit 1.7.0. Install the host's version and rejoin.")));
    TestTrue(TEXT("Accept Reviewed notice"),IsMismatch(TEXT("Requires salt kit 1.4.0. Install the host's version and rejoin.")));
    TestTrue(TEXT("Accept old Salt host"),IsMismatch(TEXT("Requires salt kit 1.0.0. Install the host's version and rejoin.")));
    TestTrue(TEXT("Show requested version"),Mismatch(TEXT("relay")).Contains(TEXT("relay kit 1.5.0.")));
    TestTrue(TEXT("Show current Circuit kit"),Mismatch(TEXT("circuit")).Contains(TEXT("circuit kit 1.2.0.")));
    TestTrue(TEXT("Recognize previous Relay host"),IsMismatch(TEXT("Requires relay kit 1.4.0. Install the host's version and rejoin.")));
    TestTrue(TEXT("Recognize previous Circuit host"),IsMismatch(TEXT("Requires circuit kit 1.1.0. Install the host's version and rejoin.")));
    TestTrue(TEXT("Accept SaltSix notice"),IsMismatch(TEXT("Requires salt kit 1.3.0. Install the host's version and rejoin.")));
    TestTrue(TEXT("Accept old host notice"),IsMismatch(TEXT("Requires relay kit 1.0.0. Install the host's version and rejoin.")));
    TestFalse(TEXT("Reject injected suffix"),IsMismatch(Mismatch(TEXT("relay"))+TEXT(" Download.")));
    const FString Options=TEXT("?")+Login();
    TSet<FString> Hashes;
    for(const auto* Id:PackIds){
        auto Items=Rows(Id);
        TestTrue(Id,Validate(Id,Items,true));
        TestTrue(TEXT("Unique stable identity"),Digest(Id).Len()==64 && !Hashes.Contains(Digest(Id)));
        Hashes.Add(Digest(Id));
        FString Error;
        CheckPeer(Options,Error,Id);
        TestTrue(TEXT("Approved pack"),Error.IsEmpty());
        CheckPeer(Options.Replace(*Digest(Id),TEXT("stale")),Error,Id);
        TestTrue(TEXT("Stale pack identified"),Error==Mismatch(Id) && IsMismatch(Error));
        Error.Reset();
        if(FString(Id)!="arena"){
            CheckPeer(TEXT("?ArenaEquipment=")+Digest(),Error,Id);
            TestTrue(TEXT("Missing pack"),Error==Mismatch(Id));
            Error.Reset();
            CheckPeer(Options.Replace(*Digest(Id),TEXT("stale")),Error,TEXT("arena"));
            TestTrue(TEXT("Unselected kit cannot block base"),Error.IsEmpty());
        }
    }
    TArray<FRow> Copy(Base,BaseSize);
    Copy[2].Label=Copy[1].Label;
    TestFalse(TEXT("Duplicate label"),Validate(TEXT("arena"),Copy,true));
    Copy[2]=Base[2]; Copy[3].Action=TEXT("unknown");
    TestFalse(TEXT("Unregistered action"),Validate(TEXT("arena"),Copy,true));
    Copy[3]=Base[3]; Copy[5].Collector=TEXT("/Game/Unknown");
    TestFalse(TEXT("Unapproved asset"),Validate(TEXT("arena"),Copy,true));
    Copy[5]=Base[5]; Copy[7].Form=EForm::Count;
    TestFalse(TEXT("Missing form"),Validate(TEXT("arena"),Copy,true));
    int32 Left=0;
    TestTrue(TEXT("Buy and replace"),Trade(TEXT("salt"),0,1,5000,Left) && Left==2300 &&
        Trade(TEXT("salt"),1,2,Left,Left) && Left==250 && Trade(TEXT("salt"),2,0,Left,Left) && Left==5000);
    TestTrue(TEXT("No duplicate debit"),!Trade(TEXT("salt"),1,1,2,Left) && Left==2);
    TestTrue(TEXT("Reject unavailable"),!Trade(TEXT("salt"),0,2,2,Left) && Left==2 &&
        !Trade(TEXT("salt"),-1,0,1,Left) && !Trade(TEXT("salt"),0,SaltSize,4,Left));
    TestFalse(TEXT("No shop in Relay"),Trade(TEXT("relay"),0,1,4,Left));
    TArray<FRow> Changed(Salt,UE_ARRAY_COUNT(Salt));
    Changed[2].Cost++;
    TestTrue(TEXT("Price changes digest"),Fingerprint(TEXT("salt"),Changed)!=Digest(TEXT("salt")));
    FString Error;
    CheckPeer(Options,Error,TEXT("unknown"));
    TestTrue(TEXT("Unavailable pack"),!Error.IsEmpty());
    Error.Reset();
    CheckPeer(Options.Replace(*Digest(),TEXT("bad")),Error,TEXT("salt"));
    TestTrue(TEXT("Base is mandatory"),Error==Mismatch(TEXT("arena")));
    return true;
}
#endif
