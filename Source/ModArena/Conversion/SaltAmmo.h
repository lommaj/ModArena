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
    {30,90,2350}, // Wave (AK-47)
    {5,20,3000},  // SaltPrism (AWP)
    {30,90,2000}, // Skip
    {20,60,2400}, // Reach
    {8,32,580},   // Fold, per shell
    {24,72,2100}, // Chime
    {0,0,0},      // Knot
    {12,36,1800}, // Veil
    {25,75,2150}, // M4A1S
    {7,35,2200}   // Deagle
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
    // A received start is proof that the server reached this timestamp.
    // After a long loading hitch, the smoothed client clock can still be
    // behind it by more than a whole shell insert. Only presentation may
    // use elapsed local game time since receipt as a lower bound.
    void ObserveReload(double LocalNow,double EstimatedServerNow)
    {
        if(ObservedStart!=ReloadStart){
            ObservedStart=ReloadStart;
            LocalReceipt=EstimatedServerNow<ReloadStart-.05?LocalNow:-1.;
        }
        VisualElapsed=LocalReceipt>=0.?FMath::Max(0.,LocalNow-LocalReceipt):0.;
    }
    float Progress(double Now) const
    {
        if(!Reloading()) return 0.f;
        const double Floor=ObservedStart==ReloadStart?VisualElapsed:0.;
        return float(FMath::Clamp(FMath::Max(Now-ReloadStart,Floor)/(ReloadEnd-ReloadStart),0.,1.));
    }
    void Cancel(){ReloadStart=ReloadEnd=0; ObservedStart=-1.;}
    void Equip(int32 NewKit);
    bool StartReload(double Now);
    bool Advance(double Now);
    bool Spend(double Now);
private:
    // Local only, excluded from the replicated ammo fields.
    double ObservedStart=-1.,LocalReceipt=-1.,VisualElapsed=0.;
};
