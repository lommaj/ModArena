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
    {60,  55, .78f,true},   // Spark (penetrates thin wood/drywall)
    {108,165,1.22f,false},  // Wave (AK-47)
    {115,225,1.85f,false},  // SaltPrism (AWP)
    {48,  70, .55f,false},  // Skip (SMG: penetrates wood/drywall)
    {95, 190,1.12f,true},   // Reach
    {0,   35,1.62f,false},  // Fold (Shotgun: thin wood only)
    {0,    0, .88f,false},  // Chime
    {110,  0, .60f,false},  // Knot (Knife)
    {85,  90, .45f,true},   // Veil
    {98, 165, .86f,false},  // M4A1S (Suppressed Carbine)
    {140,160,1.68f,true}    // Deagle (Desert Eagle)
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
inline const FName MatWood(TEXT("SaltMat_Wood"));           // 0.45x effective thickness (doors, crates, desks)
inline const FName MatDrywall(TEXT("SaltMat_Drywall"));     // 0.55x effective thickness (plaster, sheetrock, cubicles)
inline const FName MatMetal(TEXT("SaltMat_Metal"));         // 0.85x effective thickness (sheet steel, vents, containers)
inline const FName MatSandstone(TEXT("SaltMat_Sandstone")); // 1.10x effective thickness (thin sandstone/concrete corners)
inline const FName MatBrick(TEXT("SaltMat_Brick"));         // Impenetrable solid brick / load-bearing masonry
}
