#pragma once

#include "CoreMinimal.h"

// Unreal Shooter (Circuit / UT99-inspired arena conversion). All distances are in
// arena cm, all motion uses the deterministic 120 Hz clock shared with ArenaCorePlay.
// Supports authentic UT99 Primary + Alt-Fire mechanics:
//  0 Duet   (Enforcer):      Hitscan semi-auto / rapid sideways burst
//  1 Loop   (Ripper):        Wall-ricocheting titanium sawblade / explosive disc
//  2 Vault  (GES Bio-Rifle): Sticky arcing toxic bio-glob / mega-glob splitting into 5 globs
//  3 Chorus (Pulse Gun):     Rapid emerald plasma bolts / continuous green plasma laser shaft
//  4 Needle (Sniper Rifle):  High-lethality hitscan / precision zoomed power shot
//  5 Nexus  (Shock Rifle):   Instant violet beam + SHOCK COMBO / slow Shock Core orb
//  6 Bloom  (Flak Cannon):   9 ricocheting molten flak shards / arcing Flak Shell canister -> 6 shards
//  7 Wisp   (Eightball):     Heavy straight rocket / 3-grenade bouncing lobbed salvo
//  8 Crown        (Redeemer):      Massive tactical nuclear warhead / crosshair-guided nuclear missile
//  9 ImpactHammer (Impact Hammer): Starter melee piston / hammer-jump / projectile deflect
// 10 Minigun      (Minigun):       Rapid 6-barrel hitscan / high-ROF overdrive cone
// 11 Translocator (Translocator):  Starter arcing beacon disc / teleport + telefrag
namespace CircuitPlay
{
enum ESlot : uint8 { Duet,Loop,Vault,Chorus,Needle,Nexus,Bloom,Wisp,Crown,ImpactHammer,Minigun,Translocator,Count };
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
// Nexus primary awards massive Shock Combo area damage when hitting an active Nexus Shock Core.
constexpr FRule Rule(uint8 Slot,bool Alt=false)
{
    switch(Slot){
    case Duet:   return Alt?FRule{ 0,0,125,20,1,5000,  0,  0,  0,   0}:FRule{ 0,0,240,22,1,5000,  0,  0,  0,   0};
    case Loop:   return Alt?FRule{24,2,620,65,1,2400,240, 60,220,2200}:FRule{24,1,360,45,1,2800,  0,  0,280,2600};
    case Vault:  return Alt?FRule{24,3,880,85,1,2200,280, 75,240,1320}:FRule{24,1,320,32,1,2000,140, 32,220,1450};
    case Chorus: return Alt?FRule{45,1, 65,14,1,1150,  0,  0,  0,   0}:FRule{45,1,110,22,1,2600,  0,  0,180,2400};
    case Needle: return Alt?FRule{14,1,820,65,1,8000,  0,  0,  0,   0}:FRule{14,1,680,50,1,8000,  0,  0,  0,   0};
    case Nexus:  return Alt?FRule{24,2,560,55,1,2800,210, 50,340, 950}:FRule{24,1,420,45,1,6500,480,150,  0,   0};
    case Bloom:  return Alt?FRule{16,2,780,85,1,1900,260, 75,220,1550}:FRule{16,1,620,16,9,1500,  0,  0, 95,2500};
    case Wisp:   return Alt?FRule{16,2,820,65,3,2400,240, 64,260,1350}:FRule{16,1,480,95,1,4200,310, 85,260,2100};
    case Crown:        return Alt?FRule{ 1,1,1600,250,1,4500,720,200,360,1350}:FRule{ 1,1,1600,250,1,4500,720,200,360,1050};
    case ImpactHammer: return Alt?FRule{ 0,0, 380, 35,1, 260,  0,  0,  0,   0}:FRule{ 0,0, 480,110,1, 220,  0,  0,  0,   0};
    case Minigun:      return Alt?FRule{60,1,  55, 14,1,4500,  0,  0,  0,   0}:FRule{60,1,  85, 14,1,5500,  0,  0,  0,   0};
    case Translocator: return Alt?FRule{ 0,0, 420,250,1,6000,  0,  0,  0,   0}:FRule{ 0,0, 420,  1,1,3200,  0,  0,220,1650};
    default:           return {};
    }
}

// Zero means the attack has no precision bonus. Apply only to direct
// contacts, before armor, using the slot at launch even after a switch.
constexpr int32 HeadDamage(uint8 Slot,bool Alt)
{
    if(Slot==Needle) return Alt?130:110;
    if(!Alt && (Slot==Duet || Slot==Loop)) return Rule(Slot).Value*2;
    return 0;
}

// Pay once per activation, never per lane, ricochet, shard or bio-mine tick.
inline bool Spend(uint8 Slot,bool Alt,uint8& Charge)
{
    const auto R=Rule(Slot,Alt);
    if(Slot>=Count || Charge<R.Cost) return false;
    Charge-=R.Cost;
    return true;
}

inline bool Spend(uint8 Slot,bool Alt,uint8& Charge,int64 NowMS,int64& NextMS)
{
    const auto R=Rule(Slot,Alt);
    if(NowMS<0 || NowMS<NextMS || NowMS>MAX_int64-R.DelayMS || !Spend(Slot,Alt,Charge)) return false;
    NextMS=NowMS+R.DelayMS;
    return true;
}

// 2D conical spread for Flak Cannon 9-shard primary & 3-grenade Eightball Alt fan.
inline FVector Direction(uint8 Slot,bool Alt,FVector Aim,int32 Lane,int32 SpreadSeed=0)
{
    const int32 Total=Rule(Slot,Alt).Count;
    if(Lane<0 || Lane>=Total) return FVector::ZeroVector;
    const FVector Forward=Aim.GetSafeNormal();
    if(Forward.IsZero()) return Forward;
    if(Slot==Duet && Alt){
        // Only rapid fire has spread. Keep the authoritative trace and
        // the replicated tracer on the same ray.
        return FRandomStream(SpreadSeed).VRandCone(Forward,FMath::DegreesToRadians(1.25f));
    }
    if(Slot==Minigun){
        const float Deg=Alt?2.8f:1.1f;
        return FRandomStream(SpreadSeed).VRandCone(Forward,FMath::DegreesToRadians(Deg));
    }
    const FVector Side=Forward.Rotation().RotateVector(FVector::RightVector);
    const FVector Up=FVector::CrossProduct(Side,Forward).GetSafeNormal();
    if(Slot==Bloom && !Alt){
        // 9 blazing UT99 Flak shards: 1 center + 8 around a tight 2D cone!
        if(Lane==0) return Forward;
        const double Angle=UE_TWO_PI*(Lane-1)/8.0;
        const double Spread=(Lane%2==0)?0.068:0.105;
        return (Forward+(Side*FMath::Cos(Angle)+Up*FMath::Sin(Angle))*Spread).GetSafeNormal();
    }
    if(Slot==Wisp && Alt){
        // 3 lobbed Eightball grenades fanned horizontally!
        return (Forward+Side*((Lane-1)*0.115)).GetSafeNormal();
    }
    return Forward;
}

// Generous Shock Combo ray-sphere intersection (64 cm core radius for crisp UT99 combos!).
inline bool Intersects(FVector From,FVector To,FVector At)
{
    const FVector Delta=To-From;
    const double LengthSq=Delta.SizeSquared();
    if(LengthSq<=UE_SMALL_NUMBER) return false;
    const double T=FVector::DotProduct(At-From,Delta)/LengthSq;
    return T>=0. && T<=1. && FVector::DistSquared(From+Delta*T,At)<=64.*64.;
}

// Radial burst directions for Flak Shell (6 shrapnel) & Bio Mega-Glob (5 sticky droplets).
inline FVector SplitDirection(FVector NormalOrVel,int32 Lane,int32 Total,bool bLobUp=false)
{
    if(Lane<0 || Lane>=Total || NormalOrVel.IsNearlyZero()) return FVector::ZeroVector;
    const FVector Forward=NormalOrVel.GetSafeNormal();
    const FVector Side=Forward.Rotation().RotateVector(FVector::RightVector);
    const FVector Spoke=Side.RotateAngleAxis(360.*Lane/Total,Forward);
    FVector Out=(Forward*(bLobUp?0.65:0.55)+Spoke*0.72);
    if(bLobUp) Out.Z+=0.35;
    return Out.GetSafeNormal();
}

struct FFlight
{
    uint8 Kind=Count;
    bool Alternate=false,Field=false,Shard=false,Returning=false;
    uint8 ChargeCount=5;
    int32 StepsLeft=0;
    int32 Bounces=0;
    FVector At=FVector::ZeroVector,Velocity=FVector::ZeroVector;
    FVector SurfaceNormal=FVector::UpVector;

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
        // Parabolic upward lob for Bio-Rifle globs, Flak Shell alt, and Eightball Alt grenades!
        if(Kind==Vault) Velocity.Z+=Alt?340.:290.;
        else if(Kind==Bloom && Alt) Velocity.Z+=310.;
        else if(Kind==Wisp && Alt) Velocity.Z+=280.;
        else if(Kind==Translocator) Velocity.Z+=260.;
        return true;
    }

    FVector Advance(FVector OwnerAt,FVector OwnerAim,double Gravity=2.05)
    {
        if(Field || StepsLeft<=0) return At;
        --StepsLeft;
        const double GravScale=Gravity/2.05;
        switch(Kind){
        case Vault:
            Velocity.Z-=980.*Step*GravScale;
            break;
        case Bloom:
            if(Alternate && !Shard) Velocity.Z-=920.*Step*GravScale;
            else if(Shard || !Alternate) Velocity.Z-=340.*Step*GravScale; // Slight hot shrapnel drop
            break;
        case Wisp:
            if(Alternate) Velocity.Z-=920.*Step*GravScale; // Lobbed bouncing Eightball grenades!
            break;
        case Translocator:
            Velocity.Z-=960.*Step*GravScale;
            break;
        case Crown:
            // Redeemer Alt-Fire steers smoothly toward player crosshair!
            if(Alternate && !OwnerAim.IsNearlyZero()){
                const double Speed=Rule(Kind,Alternate).Speed;
                const FVector Target=OwnerAim.GetSafeNormal();
                const FVector Heading=Velocity.GetSafeNormal();
                FVector Axis=FVector::CrossProduct(Heading,Target);
                const double Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Heading,Target),-1.,1.)));
                if(!Axis.Normalize()) Axis=Heading.Rotation().RotateVector(FVector::UpVector);
                Velocity=Heading.RotateAngleAxis(FMath::Min(Angle,1.85),Axis)*Speed;
            }
            break;
        default: break;
        }
        return At+Velocity*Step;
    }

    // Returns true if projectile continues (ricochet/bounce/stick); false if terminal detonation.
    bool Contact(FVector Normal,bool Player)
    {
        if(Field || Player || StepsLeft<=0) return false;
        const FVector N=Normal.GetSafeNormal();
        if(N.IsZero()) return false;
        // UT99 Ripper Primary: ricochets up to 5 times off walls/floors! (Alt explodes on first hit!)
        if(Kind==Loop && !Alternate && Bounces<5){
            ++Bounces;
            Velocity=Velocity.MirrorByVector(N);
            return true;
        }
        // UT99 Flak Cannon Primary shards & shrapnel: ricochet up to 2 times off walls!
        if(Kind==Bloom && (!Alternate || Shard) && Bounces<2){
            ++Bounces;
            Velocity=Velocity.MirrorByVector(N)*0.82;
            return true;
        }
        // UT99 Eightball Alt-Fire grenades: bounce up to 3 times!
        if(Kind==Wisp && Alternate && Bounces<3){
            ++Bounces;
            Velocity=Velocity.MirrorByVector(N)*0.72;
            return true;
        }
        // UT99 Bio-Rifle Primary globs (and split mini-globs) & Translocator beacons stick/settle on surfaces!
        if((Kind==Vault && (!Alternate || Shard)) || (Kind==Translocator && !Alternate)){
            SurfaceNormal=N;
            OpenField();
            return true;
        }
        // Flak Shell alt reflects once into split direction before bursting.
        if(Kind==Bloom && Alternate && !Shard) Velocity=Velocity.MirrorByVector(N);
        return false;
    }

    FRule ImpactRule() const
    {
        if(!Shard){
            auto R=Rule(Kind,Alternate);
            if(Kind==Vault && Alternate && ChargeCount!=5){
                const int32 C=FMath::Clamp<int32>(ChargeCount,1,5);
                R.Value=uint8(C==1?32:(30+C*11));
                R.Area=uint8(C==1?32:(25+C*10));
            }
            return R;
        }
        // Shrapnel is a direct hit, not another shell explosion. Droplets
        // leave small mines instead of repeating the parent blast five times.
        auto R=Rule(Kind,false);
        R.Value=Kind==Vault?28:18;
        if(Kind==Vault) R.Area=R.Value;
        return R;
    }
    int32 Value() const { return ImpactRule().Value; }
    int32 Children() const
    {
        if(Shard) return 0;
        if(Kind==Bloom && Alternate) return 6; // Flak Shell bursts into 6 shrapnel shards!
        if(Kind==Vault && Alternate) return FMath::Clamp<int32>(ChargeCount,1,5); // Bio Mega-Glob bursts into 1..5 sticky mini-globs!
        return 0;
    }

    FFlight Child(int32 Lane) const
    {
        FFlight Result;
        const int32 Total=Children();
        if(Lane>=0 && Lane<Total){
            Result.Kind=Kind;
            Result.Alternate=Alternate;
            Result.Shard=true;
            Result.At=At;
            if(Kind==Bloom){
                Result.StepsLeft=56;
                Result.Velocity=SplitDirection(Velocity,Lane,Total,false)*2400.;
            }else if(Kind==Vault){
                // A droplet lobbed from a wall can still be in the air at
                // 140 ticks. Give it the same flight budget as a new glob.
                Result.StepsLeft=Rule(Vault).Steps;
                Result.Velocity=SplitDirection(FVector::UpVector,Lane,Total,true)*520.;
            }
        }
        return Result;
    }

    // Bio-Rifle sticky mine (4.5s) or Translocator settled beacon (25s).
    void OpenField()
    {
        if((Kind!=Vault && Kind!=Translocator) || Field) return;
        Field=true;
        Velocity=FVector::ZeroVector;
        StepsLeft=(Kind==Translocator)?3000:540;
    }
    bool Pulse()
    {
        if(!Field || StepsLeft<=0) return false;
        const bool Active=(StepsLeft%24==0) || (StepsLeft==1);
        --StepsLeft;
        return Active;
    }
private:
    FVector Forward=FVector::ForwardVector;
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
    static constexpr int32 MaxBioCharge = 5;
    static constexpr float BioChargeIntervalSec = 0.35f;

    uint8 ActiveSlot = Duet;
    bool bPrimaryDown = false;
    bool bSecondaryDown = false;
    bool bScoped = false;
    bool bTightVolley = false;
    int32 LoadedCount = 0;
    float ChargeSec = 0.f;
    int32 BioChargeCount = 0;
    float BioChargeSec = 0.f;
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
        BioChargeCount = 0;
        BioChargeSec = 0.f;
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

        if (Slot != ActiveSlot)
        {
            const bool bHadState = (LoadedCount > 0 || BioChargeCount > 0 || bScoped || ChargeSec > 0.f || BioChargeSec > 0.f);
            ActiveSlot = Slot;
            LoadedCount = 0;
            ChargeSec = 0.f;
            BioChargeCount = 0;
            BioChargeSec = 0.f;
            bScoped = false;
            bTightVolley = false;
            bPrimaryDown = bPrimary;
            bSecondaryDown = bSecondary;
            if (bHadState) Out.Event = ETriggerEvent::Cancelled;
            return Out;
        }

        const bool bPrimaryJustPressed   = bPrimary && !bPrimaryDown;
        const bool bPrimaryJustReleased  = !bPrimary && bPrimaryDown;
        const bool bSecondaryJustPressed = bSecondary && !bSecondaryDown;

        if (Slot == Needle && bUseScopeAlt && bSecondaryJustPressed)
        {
            bScoped = !bScoped;
            bPrimaryDown = bPrimary;
            bSecondaryDown = bSecondary;
            Out.Event = ETriggerEvent::ScopeToggle;
            Out.bScoped = bScoped;
            return Out;
        }

        if (Slot == Wisp && (bPrimary || LoadedCount > 0))
        {
            if (bPrimary && bSecondary) bTightVolley = true;
            if (bPrimary && LoadedCount == 0 && NowMS >= NextReadyMS && Charge >= 1)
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
                Out.Event = ETriggerEvent::PrimaryFire;
                Out.bAlternate = false;
                Out.ProjectileCount = Rule(Slot, false).Count;
            }
        }
        else if (bPrimary && (Slot != Duet || bPrimaryJustPressed))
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
