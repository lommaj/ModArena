#pragma once

#include "CoreMinimal.h"

// Circuit is a fictional arena sport. All distances are in arena units, all
// motion uses the same 120 Hz clock as ArenaCorePlay. The caller owns every
// flight, charge counter, arena query, scoring decision and presentation cue.
namespace CircuitPlay
{
enum ESlot : uint8 { Duet,Loop,Vault,Chorus,Needle,Nexus,Bloom,Wisp,Crown,Count };
constexpr double Step=1./120.;

struct FRule
{
    uint8 MaxCharge,Cost;
    uint16 DelayMS;
    uint8 Value,Count; // direct points per lane and lanes per activation
    uint16 Range,Radius;
    uint8 Area;        // center points per area event
    uint16 Steps,Speed; // zero steps means resolve a line immediately
};

// Range is the suggested bot distance for flights, the actual limit for lines.
// Nexus primary only awards area points if it energizes an existing Nexus orb.
constexpr FRule Rule(uint8 Slot,bool Alt=false)
{
    switch(Slot){
    case Duet:   return Alt?FRule{ 0,0,420,34,2,3100,  0,  0,144,2600}:FRule{ 0,0,215,19,2,3500,  0, 0,132,3200};
    case Loop:   return Alt?FRule{12,2,650,88,1,1300,  0,  0,180,2650}:FRule{12,1,390,61,1,1700,  0, 0,216,2400};
    case Vault:  return Alt?FRule{ 8,2,850,78,1,2600,310, 76,240,1650}:FRule{ 8,1,590,68,1,2300,235,62,180,1700};
    case Chorus: return Alt?FRule{24,2,510,30,3,2700,  0,  0,120,2700}:FRule{24,1,305,20,3,3000,  0, 0,120,3000};
    case Needle: return Alt?FRule{10,2,920,64,2,4900,  0,  0,  0,   0}:FRule{10,1,710,91,1,8000,  0, 0,  0,   0};
    case Nexus:  return Alt?FRule{16,2,620,55,1,2400,220, 44,300, 960}:FRule{16,1,280,37,1,6200,420,110,  0,   0};
    case Bloom:  return Alt?FRule{10,2,780,46,1,1100,  0,  0, 52,2100}:FRule{10,1,490,39,1,1550,  0, 0, 80,2250};
    case Wisp:   return Alt?FRule{12,2,740,115,1,3900,280, 92,270,1850}:FRule{12,1,455,85,1,4250,220,68,216,2450};
    case Crown:  return Alt?FRule{ 1,1,1650,22,1,1500,540,36,120,1500}:FRule{ 1,1,1350,30,1,1800,365,25,144,1500};
    default:     return {};
    }
}

// Pay once per activation, never per lane, returning ring, shard or halo tick.
inline bool Spend(uint8 Slot,bool Alt,uint8& Charge)
{
    const auto R=Rule(Slot,Alt);
    if(Slot>=Count || Charge<R.Cost) return false;
    Charge-=R.Cost;
    return true;
}

// Optional shared deadline for simulations without an existing action clock.
inline bool Spend(uint8 Slot,bool Alt,uint8& Charge,int64 NowMS,int64& NextMS)
{
    const auto R=Rule(Slot,Alt);
    if(NowMS<0 || NowMS<NextMS || NowMS>MAX_int64-R.DelayMS || !Spend(Slot,Alt,Charge)) return false;
    NextMS=NowMS+R.DelayMS;
    return true;
}

// Lanes are zero-based. Chorus changes the plane of its triad. The second
// lens divides the central focus into two narrow, symmetric lines.
inline FVector Direction(uint8 Slot,bool Alt,FVector Aim,int32 Lane)
{
    if(Lane<0 || Lane>=Rule(Slot,Alt).Count) return FVector::ZeroVector;
    const FVector Forward=Aim.GetSafeNormal();
    if(Forward.IsZero()) return Forward;
    const FVector Side=Forward.Rotation().RotateVector(FVector::RightVector);
    if(Slot==Chorus){
        const FVector Axis=Alt?FVector::CrossProduct(Forward,Side):Side;
        return (Forward+Axis*((Lane-1)*(Alt?.09:.13))).GetSafeNormal();
    }
    if(Slot==Needle && Alt) return (Forward+Side*(Lane==0?-.009:.009)).GetSafeNormal();
    return Forward;
}

// Supply the segment clipped to the first obstacle. An orb whose center lies
// beyond that obstacle cannot be selected, even if its edge overlaps the end.
inline bool Intersects(FVector From,FVector To,FVector At)
{
    const FVector Delta=To-From;
    const double LengthSq=Delta.SizeSquared();
    if(LengthSq<=UE_SMALL_NUMBER) return false;
    const double T=FVector::DotProduct(At-From,Delta)/LengthSq;
    return T>=0. && T<=1. && FVector::DistSquared(From+Delta*T,At)<=48.*48.;
}

inline FVector SplitDirection(FVector Aim,int32 Lane,bool Alt=false)
{
    const int32 Total=Alt?5:3;
    if(Lane<0 || Lane>=Total || Aim.IsNearlyZero()) return FVector::ZeroVector;
    const FVector Forward=Aim.GetSafeNormal();
    const FVector Side=Forward.Rotation().RotateVector(FVector::RightVector);
    const FVector Spoke=Side.RotateAngleAxis(360.*Lane/Total,Forward);
    return (Forward+Spoke*(Alt?.56:.32)).GetSafeNormal();
}

struct FFlight
{
    uint8 Kind=Count;
    bool Alternate=false,Field=false,Shard=false,Returning=false;
    int32 StepsLeft=0;
    FVector At=FVector::ZeroVector,Velocity=FVector::ZeroVector;

    bool Start(uint8 Slot,bool Alt,FVector Origin,FVector Aim,int32 Lane=0)
    {
        *this=FFlight{};
        const auto R=Rule(Slot,Alt);
        if(!R.Steps || Lane<0 || Lane>=R.Count || Aim.IsNearlyZero()) return false;
        Kind=Slot;
        Alternate=Alt;
        At=Origin;
        StepsLeft=R.Steps;
        Forward=Direction(Slot,Alt,Aim,Lane);
        Velocity=Forward*R.Speed;
        if(Kind==Duet) Side=Forward.Rotation().RotateVector(FVector::RightVector)*(Lane==0?1.:-1.);
        if(Kind==Vault) Velocity.Z+=Alt?675.:365.;
        return true;
    }

    // Each call consumes one live step. Trace [At, result], then assign At
    // the new location (or the contact point just outside the obstacle).
    // On a miss with no steps left, resolve expiry without direct points.
    FVector Advance(FVector OwnerAt,FVector OwnerAim,double Gravity=2.05)
    {
        if(Field || StepsLeft<=0) return At;
        const int32 Age=Rule(Kind,Alternate).Steps-StepsLeft;
        --StepsLeft;
        switch(Kind){
        case Duet:{
            // Difference successive offsets so both cores start on the same
            // checked origin and remain symmetric about the traveling center.
            auto Offset=[&](int32 Tick){
                const double Radius=(Alternate?42.:20.)*FMath::Min(1.,Tick/8.);
                return Side.RotateAngleAxis(Tick*(Alternate?-10.:14.),Forward)*Radius;
            };
            Velocity=Forward*Rule(Kind,Alternate).Speed+(Offset(Age+1)-Offset(Age))/Step;
            break;}
        case Loop:
            if(Age>=(Alternate?54:84)) Returning=true;
            if(Returning){
                const FVector Home=OwnerAt-At;
                const double Speed=Alternate?4100.:3000.;
                if(Home.SizeSquared()<=FMath::Square(Speed*Step)){
                    StepsLeft=0;
                    return OwnerAt;
                }
                Velocity=Home.GetSafeNormal()*Speed;
            }
            break;
        case Vault:
            Velocity.Z-=1060.*Step*Gravity/2.05;
            break;
        case Wisp:
            if(!OwnerAim.IsNearlyZero()){
                const double Speed=Rule(Kind,Alternate).Speed;
                const FVector Target=OwnerAim.GetSafeNormal();
                // Limited turning, including a deterministic turn when looking
                // directly back. A zero aim leaves the current course intact.
                const FVector Heading=Velocity.GetSafeNormal();
                FVector Axis=FVector::CrossProduct(Heading,Target);
                const double Angle=FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Heading,Target)));
                if(!Axis.Normalize()) Axis=Heading.Rotation().RotateVector(FVector::UpVector);
                Velocity=Heading.RotateAngleAxis(FMath::Min(Angle,Alternate?2.75:1.25),Axis)*Speed;
            }
            break;
        default:break;
        }
        return At+Velocity*Step;
    }

    // Call only for blocking contacts. True means continue without scoring.
    // False means terminal: award Value() for direct contact, then handle
    // area, children or field exactly as on expiry. Never re-arm on timeout.
    bool Contact(FVector Normal,bool Player)
    {
        if(Field || Player || StepsLeft<=0) return false;
        if(Kind==Loop && !Returning){ Returning=true; return true; }
        const FVector N=Normal.GetSafeNormal();
        if(N.IsZero()) return false;
        if(Kind==Bloom && !Shard) Velocity=Velocity.MirrorByVector(N);
        if(Kind!=Vault || !Alternate || Rebounded) return false;
        Rebounded=true;
        Velocity=Velocity.MirrorByVector(N)*.72;
        return true;
    }

    int32 Value() const { return Shard?(Alternate?19:23):Rule(Kind,Alternate).Value; }
    int32 Children() const { return Kind==Bloom && !Shard?(Alternate?5:3):0; }

    // Call once at terminal contact or expiry, then retire the parent. Children
    // move independently for 0.4 s and can never create another generation.
    FFlight Child(int32 Lane) const
    {
        FFlight Result;
        if(Lane>=0 && Lane<Children()){
            Result.Kind=Bloom;
            Result.Alternate=Alternate;
            Result.Shard=true;
            Result.At=At;
            Result.StepsLeft=48;
            Result.Velocity=SplitDirection(Velocity,Lane,Alternate)*2700.;
        }
        return Result;
    }

    // On Crown expiry/contact switch to the stationary phase. Call Pulse
    // instead of Advance, using the result before retiring at zero steps.
    void OpenField()
    {
        if(Kind!=Crown || Field) return;
        Field=true;
        Velocity=FVector::ZeroVector;
        StepsLeft=Alternate?72:180;
    }
    bool Pulse()
    {
        if(!Field || StepsLeft<=0) return false;
        const bool Active=StepsLeft%(Alternate?18:30)==0;
        --StepsLeft;
        return Active;
    }

private:
    bool Rebounded=false;
    FVector Forward=FVector::ZeroVector,Side=FVector::ZeroVector;
};

enum class ETriggerEvent : uint8
{
    None = 0,
    PrimaryFire,
    SecondaryFire,
    ChargeVolleyRelease,
    ScopeToggle,
    Cancelled
};

struct FTriggerOutput
{
    ETriggerEvent Event = ETriggerEvent::None;
    uint8 Slot = Count;
    bool bAlternate = false;
    bool bTightVolley = false;
    bool bScoped = false;
    int32 ProjectileCount = 0;
};

/**
 * Authoritative primary/secondary trigger state machine for Unreal Shooter (Circuit).
 * Handles tap, hold, release, simultaneous buttons, multi-rocket charge loading (1..6),
 * zero-ammo scope toggle, depleted-ammo guards, mid-charge weapon swaps, and respawn reset.
 */
struct FTriggerState
{
    static constexpr int32 MaxRocketLoad = 6;
    static constexpr float RocketLoadIntervalSec = 0.45f;

    uint8 ActiveSlot = Duet;
    bool bPrimaryDown = false;
    bool bSecondaryDown = false;
    bool bScoped = false;
    bool bTightVolley = false;
    int32 LoadedCount = 0;
    float ChargeSec = 0.f;
    int64 NextReadyMS = 0;

    void Reset(uint8 NewSlot = Duet)
    {
        ActiveSlot = NewSlot < Count ? NewSlot : uint8(Duet);
        bPrimaryDown = false;
        bSecondaryDown = false;
        bScoped = false;
        bTightVolley = false;
        LoadedCount = 0;
        ChargeSec = 0.f;
        NextReadyMS = 0;
    }

    FTriggerOutput Step(uint8 Slot, bool bPrimary, bool bSecondary, uint8& Charge, int64 NowMS, float Dt, bool bUseScopeAlt = false)
    {
        FTriggerOutput Out;
        Out.Slot = Slot;
        if (Slot >= Count)
        {
            Reset(Duet);
            return Out;
        }

        // Switching weapons mid-charge or mid-scope cleanly cancels without spending extra ammo.
        if (Slot != ActiveSlot)
        {
            const bool bHadState = (LoadedCount > 0 || bScoped || ChargeSec > 0.f);
            ActiveSlot = Slot;
            LoadedCount = 0;
            ChargeSec = 0.f;
            bScoped = false;
            bTightVolley = false;
            bPrimaryDown = bPrimary;
            bSecondaryDown = bSecondary;
            if (bHadState)
            {
                Out.Event = ETriggerEvent::Cancelled;
            }
            return Out;
        }

        const bool bPrimaryJustPressed   = bPrimary && !bPrimaryDown;
        const bool bPrimaryJustReleased  = !bPrimary && bPrimaryDown;
        const bool bSecondaryJustPressed = bSecondary && !bSecondaryDown;

        // Sniper (Needle) zero-ammo toggle scope when bUseScopeAlt is enabled.
        if (Slot == Needle && bUseScopeAlt && bSecondaryJustPressed)
        {
            bScoped = !bScoped;
            bPrimaryDown = bPrimary;
            bSecondaryDown = bSecondary;
            Out.Event = ETriggerEvent::ScopeToggle;
            Out.bScoped = bScoped;
            return Out;
        }

        // Rocket Launcher (Wisp) multi-rocket charge load (1..6) on hold, release to fire salvo,
        // and simultaneous Secondary toggles tight spiral volley.
        if (Slot == Wisp && (bPrimary || LoadedCount > 0))
        {
            if (bPrimary && bSecondary)
            {
                bTightVolley = true;
            }
            if (bPrimaryJustPressed && LoadedCount == 0 && NowMS >= NextReadyMS && Charge >= 1)
            {
                LoadedCount = 1;
                ChargeSec = 0.f;
            }
            else if (bPrimary && LoadedCount > 0 && LoadedCount < MaxRocketLoad && Charge > LoadedCount)
            {
                ChargeSec += FMath::Max(0.f, Dt);
                while (ChargeSec >= RocketLoadIntervalSec && LoadedCount < MaxRocketLoad && Charge > LoadedCount)
                {
                    ChargeSec -= RocketLoadIntervalSec;
                    ++LoadedCount;
                }
            }

            if (LoadedCount > 0 && (bPrimaryJustReleased || LoadedCount >= MaxRocketLoad || LoadedCount >= Charge))
            {
                if (NowMS >= NextReadyMS && Charge >= LoadedCount)
                {
                    const int32 Fired = LoadedCount;
                    Charge -= uint8(Fired);
                    NextReadyMS = NowMS + Rule(Wisp, bTightVolley).DelayMS;
                    Out.Event = ETriggerEvent::ChargeVolleyRelease;
                    Out.bAlternate = bTightVolley;
                    Out.bTightVolley = bTightVolley;
                    Out.ProjectileCount = Fired;
                    LoadedCount = 0;
                    ChargeSec = 0.f;
                    bTightVolley = false;
                    bPrimaryDown = bPrimary;
                    bSecondaryDown = bSecondary;
                    return Out;
                }
            }
            bPrimaryDown = bPrimary;
            bSecondaryDown = bSecondary;
            Out.bScoped = bScoped;
            return Out;
        }

        // Standard primary / alternate-only / simultaneous button resolution with server cadence & ammo bounds.
        if (bSecondary && !(Slot == Needle && bUseScopeAlt))
        {
            if (Spend(Slot, true, Charge, NowMS, NextReadyMS))
            {
                Out.Event = ETriggerEvent::SecondaryFire;
                Out.bAlternate = true;
                Out.ProjectileCount = Rule(Slot, true).Count;
            }
            else if (bPrimary && Spend(Slot, false, Charge, NowMS, NextReadyMS))
            {
                // Final single charge falls back cleanly to primary when simultaneous buttons held.
                Out.Event = ETriggerEvent::PrimaryFire;
                Out.bAlternate = false;
                Out.ProjectileCount = Rule(Slot, false).Count;
            }
        }
        else if (bPrimary)
        {
            if (Spend(Slot, false, Charge, NowMS, NextReadyMS))
            {
                Out.Event = ETriggerEvent::PrimaryFire;
                Out.bAlternate = false;
                Out.bScoped = bScoped;
                Out.ProjectileCount = Rule(Slot, false).Count;
            }
        }

        bPrimaryDown = bPrimary;
        bSecondaryDown = bSecondary;
        return Out;
    }
};
}
