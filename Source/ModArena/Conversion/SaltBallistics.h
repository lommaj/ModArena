#pragma once
#include "SaltShop.h"
#include "../ArenaCatalog.h"

class ACharacter;
namespace SaltBallistics
{
float PassCover(UWorld* World,ACharacter* Shooter,FVector Start,FVector End,int32 Depth,FHitResult& Hit);
struct FProfile
{
    int32 Critical;   // Head damage or rear knife hit. Zero keeps body damage.
    int32 Depth;      // Effective cover depth in cm.
    float Kick;
    bool SinglePress;
};

inline constexpr FProfile Kits[] = {
    {60,    0, .78f,true},   // Spark (CS 1.6 pistol iPen=1: no wall penetration)
    {108, 165,1.22f,false},  // Wave (AK-47, iPen=2)
    {115, 225,1.85f,false},  // SaltPrism (AWP, iPen=3)
    {48,    0, .55f,false},  // Skip (SMG, iPen=1: no wall penetration)
    {95,  190,1.12f,true},   // Reach (Scout/Marksman, iPen=3)
    {0,     0,1.62f,false},  // Fold (Shotgun, iPen=0: no wall penetration)
    {0,   165, .88f,false},  // Chime (Rifle, iPen=2; Cross=false in catalog)
    {110,   0, .60f,false},  // Knot (Knife)
    {85,    0, .45f,true},   // Veil (Pistol, iPen=1: no wall penetration)
    {98,  165, .86f,false},  // M4A1S (Suppressed Carbine, iPen=2)
    {140, 160,1.68f,true}    // Deagle (Desert Eagle .50AE, iPen=2)
};
static_assert(UE_ARRAY_COUNT(Kits)==ArenaCatalog::SaltSize);
inline const FProfile& Profile(int32 Kit)
{
    return Kits[Kit>=0 && Kit<ArenaCatalog::SaltSize ? Kit : 0];
}

inline FVector Pellet(const FVector& Aim,int32 Index)
{
    if (!Index) return Aim;
    const FRotationMatrix Basis(Aim.Rotation());
    const double Angle=UE_TWO_PI*(Index-1)/double(SaltShop::FanCount-1);
    return (Aim+(Basis.GetUnitAxis(EAxis::Y)*FMath::Cos(Angle)+Basis.GetUnitAxis(EAxis::Z)*FMath::Sin(Angle))
        *(Index%2 ? .072 : .052)).GetSafeNormal();
}

inline bool RearStrike(FVector Direction,FVector TargetForward)
{
    return FVector::DotProduct(Direction.GetSafeNormal2D(),TargetForward.GetSafeNormal2D())>.65;
}

inline int32 Damage(int32 Kit,int32 Body,bool Critical,float Scale)
{
    const int32 Bonus=Profile(Kit).Critical;
    return FMath::Max(1,FMath::RoundToInt((Critical && Bonus ? Bonus : Body)*Scale));
}

inline const FName CoverTag(TEXT("SaltHollowCover"));
// Surface material tags for Counter-Strike style bullet penetration.
// Brick / heavy masonry is impenetrable; wood, drywall/plaster, sheet metal,
// and thin sandstone corners permit calibrated wallbangs based on thickness.
inline const FName CrateShell(TEXT("SaltCrateShell"));
inline const FName GateBoard(TEXT("SaltGateBoard"));
inline const FName MatWood(TEXT("SaltMat_Wood"));           // 0.45x density, 0.60x flat dmg (doors, crates, desks)
inline const FName MatDrywall(TEXT("SaltMat_Drywall"));     // 0.55x density, 0.50x flat dmg (plaster, sheetrock, cubicles)
inline const FName MatMetal(TEXT("SaltMat_Metal"));         // 11.0x density (~15cm rifle max), 0.20x flat dmg (thin sheet steel, vents)
inline const FName MatSandstone(TEXT("SaltMat_Sandstone")); // 1.10x density, 0.50x flat dmg (thin sandstone/concrete corners)
inline const FName MatBrick(TEXT("SaltMat_Brick"));         // Impenetrable solid brick / load-bearing masonry
}
