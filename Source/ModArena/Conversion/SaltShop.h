#pragma once
#include "CoreMinimal.h"

namespace SaltShop
{
constexpr int32 ArmorCost=2, ArmorCapacity=25, ArmorCard=3;
constexpr int32 Skip=3,Reach=4,Fold=5,Chime=6,Knot=7,Veil=8;
constexpr int32 Restore=28, Radius=550, FanCount=8;
constexpr int32 FanStep=4;

// Single forward strike and recovery inside Knot's 240 ms repeat interval.
// The owner and observers use their own presentation clock.
inline float BladeThrust(double Age)
{
    if(Age<=0. || Age>=.22) return 0.f;
    const double T=Age<.07?Age/.07:(.22-Age)/.15;
    return float(T*T*(3.-2.*T));
}
constexpr int32 PickupRadius=155, MaxDrops=32, Hover=24;
constexpr int32 ItemForCard(int32 Card){return Card<ArmorCard?Card:Card==ArmorCard?INDEX_NONE:Card-1;}

// The restrictions apply when buying. An earned survivor kit remains usable
// after a side swap and cannot be sold back in a later round.
inline const TCHAR* Restriction(int32 Kit,bool Attacking)
{
    if(Kit==Chime && Attacking) return TEXT("Defenders only");
    if(Kit==Veil && !Attacking) return TEXT("Attackers only");
    return nullptr;
}
inline const TCHAR* Hint(int32 Kit)
{
    static constexpr const TCHAR* Labels[]={
        TEXT("Starter"),TEXT("Balanced"),TEXT("Precision"),TEXT("Compact"),TEXT("Long range"),
        TEXT("8-pellet buckshot"),TEXT("Heal allies"),TEXT("Close contact"),TEXT("Return home")
    };
    return Kit>=0 && Kit<UE_ARRAY_COUNT(Labels)?Labels[Kit]:TEXT("");
}
}
