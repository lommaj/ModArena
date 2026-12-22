#pragma once

#include "CoreMinimal.h"
#include "SaltShop.h"
#include "SaltAmmo.generated.h"

namespace SaltAmmo
{
struct FRule
{
    int32 Capacity;
    int32 Reserve;
    int32 ReloadMS;
};

inline constexpr FRule Rules[]={
    {12,36,1600}, // Spark
    {30,90,2350}, // Wave
    {5,20,3000},  // SaltPrism
    {30,90,2000}, // Skip
    {20,60,2400}, // Reach
    {8,32,580},   // Fold, per shell
    {24,72,2100}, // Chime
    {0,0,0},      // Knot
    {12,36,1800}  // Veil
};
inline const FRule& Rule(int32 Kit)
{
    static constexpr FRule Invalid{};
    return Kit>=0 && Kit<int32(UE_ARRAY_COUNT(Rules))?Rules[Kit]:Invalid;
}
}

// The authority owns round counts and deadlines. All views interpolate from
// the same server clock, including spectators and late joiners.
USTRUCT()
struct FSaltAmmo
{
    GENERATED_BODY()
    UPROPERTY() int32 Kit=0;
    UPROPERTY() int32 Loaded=SaltAmmo::Rules[0].Capacity;
    UPROPERTY() int32 Reserve=SaltAmmo::Rules[0].Reserve;
    UPROPERTY() double ReloadStart=0;
    UPROPERTY() double ReloadEnd=0;

    int32 Capacity() const {return SaltAmmo::Rule(Kit).Capacity;}
    bool Reloading() const {return ReloadEnd>ReloadStart;}
    bool CanReload() const {return !Reloading() && Reserve>0 && Loaded<Capacity();}
    bool CanFire() const {return Kit==SaltShop::Knot || (Loaded>0 && (!Reloading() || Kit==SaltShop::Fold));}
    float Progress(double Now) const
    {
        return Reloading()?float(FMath::Clamp((Now-ReloadStart)/(ReloadEnd-ReloadStart),0.,1.)):0.f;
    }
    void Cancel(){ReloadStart=ReloadEnd=0;}
    void Equip(int32 NewKit);
    bool StartReload(double Now);
    bool Advance(double Now);
    bool Spend(double Now);
};
