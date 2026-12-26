#pragma once
#include "CoreMinimal.h"

namespace SaltShop
{
// Real CS-style dollar economy ($800 start, $16,000 cap).
constexpr int32 StartingCash=800, MaxCash=16000;
constexpr int32 ArmorCost=650, HelmetCost=1000, HelmetUpgradeCost=350, ArmorCapacity=100;
constexpr int32 DefuseKitCost=200; // CS 1.6 authentic ($400 was CS:GO)
constexpr int32 HECost=300, SmokeCost=300, FlashCost=200, MolotovCost=400;
constexpr int32 RoundWinBonus=3250, ObjectiveWinBonus=3500;
constexpr int32 LossBonusBase=1400, LossBonusStep=500, MaxLossStreak=4;
constexpr int32 PlantBonus=300, PlantLossTeamBonus=800, DefuseBonus=300;
constexpr int32 BuyWindowLiveSec=15;
constexpr float BuyZoneRadiusCm=550.f;

constexpr int32 Skip=3,Reach=4,Fold=5,Chime=6,Knot=7,Veil=8,M4A1S=9,Deagle=10;
constexpr int32 Restore=28, Radius=550, FanCount=8;
constexpr const TCHAR* NoPatient=TEXT("No injured teammates nearby");
constexpr const TCHAR* RecallBlocked=TEXT("Return blocked. Try again.");

// RGB selects available, spent or denied on the private utility tile.
inline FLinearColor UtilityTile(int32 Kit,bool Spent,const FString& Reply,double Remaining)
{
    if(Spent) return FLinearColor::Green;
    if(Remaining>0. && ((Kit==Chime && Reply==NoPatient) || (Kit==Veil && Reply==RecallBlocked)))
        return FLinearColor::Blue;
    return FLinearColor::Red;
}
constexpr int32 FanStep=4;

// Buy menu card order (14 cards + 1 close cell in a 5x3 grid).
constexpr int32 CardSpark=0, CardWave=1, CardPrism=2, CardSkip=3, CardReach=4;
constexpr int32 CardFold=5, CardChime=6, CardVeil=7;
constexpr int32 CardKevlar=8, CardVestHelmet=9, CardDefuseKit=10;
constexpr int32 CardHE=11, CardSmoke=12, CardFlash=13, CardClose=14;
constexpr int32 ArmorCard=CardKevlar; // Back-compat alias.

enum class EOrderKind : uint8
{
    Weapon=0,
    Kevlar=1,
    VestHelmet=2,
    DefuseKit=3,
    GrenadeHE=4,
    GrenadeSmoke=5,
    GrenadeFlash=6,
    GrenadeMolotov=7
};

inline bool IsPrimaryKit(int32 Kit)
{
    return Kit==1 || Kit==2 || Kit==3 || Kit==4 || Kit==5 || Kit==6 || Kit==M4A1S;
}
inline bool IsSidearmKit(int32 Kit)
{
    return Kit==0 || Kit==8 || Kit==Deagle;
}
inline bool IsKnifeKit(int32 Kit)
{
    return Kit==Knot;
}

inline int32 DollarCost(int32 Kit)
{
    static constexpr int32 Prices[]={
        0,    // 0 Spark (Starter Pistol)
        2700, // 1 Wave (AK-47 Assault Rifle)
        4750, // 2 SaltPrism (Sniper / AWP)
        1250, // 3 Skip (SMG)
        3300, // 4 Reach (Marksman)
        1800, // 5 Fold (Shotgun)
        3100, // 6 Chime (Medic Rifle - Defenders)
        0,    // 7 Knot (Knife - always owned in slot 2)
        700,  // 8 Veil (Recall Pistol - Attackers)
        2900, // 9 M4A1-S (Suppressed Carbine - Defenders)
        700   // 10 Desert Eagle (Heavy Hand Cannon)
    };
    return Kit>=0 && Kit<UE_ARRAY_COUNT(Prices)?Prices[Kit]:0;
}

inline int32 KillReward(int32 Kit)
{
    switch(Kit){
    case Knot: return 1500;
    case Fold: return 900;
    case Skip: return 600;
    case 2:    return 100; // SaltPrism (AWP)
    default:   return 300;
    }
}

inline int32 LossBonus(int32 Streak)
{
    return LossBonusBase + LossBonusStep * FMath::Clamp(Streak,0,MaxLossStreak);
}

inline int32 GrenadeCost(uint8 Kind)
{
    return Kind==0?HECost:Kind==1?SmokeCost:Kind==2?FlashCost:Kind==3?MolotovCost:0;
}

// Single forward strike and recovery inside Knot's 240 ms repeat interval.
// The owner and observers use their own presentation clock.
inline float BladeThrust(double Age)
{
    if(Age<=0. || Age>=.22) return 0.f;
    const double T=Age<.07?Age/.07:(.22-Age)/.15;
    return float(T*T*(3.-2.*T));
}
constexpr int32 PickupRadius=155, MaxDrops=32, Hover=24;

inline int32 ItemForCard(int32 Card)
{
    switch(Card){
    case CardSpark: return 0;
    case CardWave:  return 1;
    case CardPrism: return 2;
    case CardSkip:  return Skip;
    case CardReach: return Reach;
    case CardFold:  return Fold;
    case CardChime: return Chime;
    case CardVeil:  return Veil;
    default:        return INDEX_NONE;
    }
}

inline EOrderKind KindForCard(int32 Card)
{
    switch(Card){
    case CardKevlar:     return EOrderKind::Kevlar;
    case CardVestHelmet: return EOrderKind::VestHelmet;
    case CardDefuseKit:  return EOrderKind::DefuseKit;
    case CardHE:         return EOrderKind::GrenadeHE;
    case CardSmoke:      return EOrderKind::GrenadeSmoke;
    case CardFlash:      return EOrderKind::GrenadeFlash;
    default:             return EOrderKind::Weapon;
    }
}

// The restrictions apply when buying. An earned survivor kit remains usable
// after a side swap and cannot be sold back in a later round.
inline const TCHAR* Restriction(int32 Kit,bool Attacking)
{
    if((Kit==Chime || Kit==M4A1S) && Attacking) return TEXT("Defenders only");
    if(Kit==Veil && !Attacking) return TEXT("Attackers only");
    return nullptr;
}
inline const TCHAR* Hint(int32 Kit)
{
    static constexpr const TCHAR* Labels[]={
        TEXT("Starter sidearm"),TEXT("AK-47 assault rifle"),TEXT("Bolt sniper"),TEXT("Compact SMG"),TEXT("Marksman rifle"),
        TEXT("8-pellet buckshot"),TEXT("Heal allies"),TEXT("Close contact"),TEXT("Return home"),
        TEXT("Suppressed carbine"),TEXT("Heavy hand cannon")
    };
    return Kit>=0 && Kit<UE_ARRAY_COUNT(Labels)?Labels[Kit]:TEXT("");
}
}
