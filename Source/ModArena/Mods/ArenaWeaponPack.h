#pragma once

#include "CoreMinimal.h"

enum class EArenaWeaponFireMode : uint8
{
    Hitscan = 0,
    Pellets,
    Projectile,
    Beam,
    Melee,
    AreaField
};

struct MODARENA_API FArenaWeaponDef
{
    int32 Slot = 0;
    FString Name;
    EArenaWeaponFireMode FireMode = EArenaWeaponFireMode::Hitscan;
    int32 Damage = 36;
    float HeadshotMultiplier = 2.0f;
    int32 PelletCount = 1;
    float SpreadDeg = 0.f;
    float RangeCm = 4000.f;
    float ProjectileSpeed = 1800.f;
    float ProjectileGravity = 0.f;
    int32 MaxBounces = 0;
    float SplashRadius = 0.f;
    float SelfKnockback = 0.f;
    int32 CooldownMs = 500;
    int32 ChargeCost = 1;
    FString AltFireMode;
    FString VfxPreset = TEXT("spark");
    FString SfxPreset = TEXT("pulse");

    static bool ParseFireMode(const FString& Text, EArenaWeaponFireMode& OutMode);
    static const TCHAR* FireModeName(EArenaWeaponFireMode Mode);
};

struct MODARENA_API FArenaMutatorDef
{
    float VampireRatio = 0.f;
    bool bHeadshotOnly = false;
    float GravityScale = 1.f;
    float DamageScale = 1.f;
    float SelfKnockbackScale = 1.f;
    bool bAllowRocketJump = false;
};

/**
 * Versioned, bounds-checked community JSON weapon & mutator pack.
 * Provides deterministic SHA-256 peer hash pinning, review summary diffing,
 * and clean unload restoration to stock base weapons.
 */
struct MODARENA_API FArenaWeaponPack
{
    static constexpr int32 CurrentSchemaVersion = 1;

    int32 SchemaVersion = CurrentSchemaVersion;
    FString Id;
    FString Name;
    FString Author;
    FString Version;
    FString Summary;
    FArenaMutatorDef Mutators;
    TArray<FArenaWeaponDef> Weapons;
    FString PeerDigest;

    bool IsActive() const { return !Id.IsEmpty() && !Weapons.IsEmpty(); }
    void Reset() { *this = FArenaWeaponPack(); }

    const FArenaWeaponDef* FindSlot(int32 Slot) const;
    FString ComputeCanonicalDigest() const;
    FString BuildReviewSummary() const;

    static bool ParseAndValidate(const FString& JsonText, FArenaWeaponPack& OutPack, FString& OutError);
    static bool LoadFromFile(const FString& FilePath, FArenaWeaponPack& OutPack, FString& OutError);
    static bool VerifyPeerDigest(const FString& HostDigest, const FString& ClientDigest, FString& OutError);
};
