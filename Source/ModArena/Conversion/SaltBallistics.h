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
    int32 Depth;      // Maximum path through one designated hollow cover volume.
    float Kick;
    bool SinglePress;
};

inline constexpr FProfile Kits[] = {
    {60,   0, .78f,true},   // Spark
    {108,165,1.22f,false},  // Wave
    {115,225,1.85f,false},  // SaltPrism
    {48,   0, .55f,false},  // Skip
    {95, 190,1.12f,true},   // Reach
    {0,    0,1.62f,false},  // Fold
    {0,    0, .88f,false},  // Chime
    {110,  0, .60f,false},  // Knot
    {85,   0, .45f,true}    // Veil
};
static_assert(UE_ARRAY_COUNT(Kits)==ArenaCatalog::Size);
inline const FProfile& Profile(int32 Kit)
{
    return Kits[Kit>=0 && Kit<ArenaCatalog::Size ? Kit : 0];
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
}
