#pragma once

#include "CoreMinimal.h"

class AArenaState;

struct MODARENA_API FArenaCustomSurface
{
    FVector At = FVector::ZeroVector;
    FVector Size = FVector(100.f);
    FLinearColor Tint = FLinearColor(0.55f, 0.58f, 0.62f, 1.f);
    int32 MaterialKind = 0; // 0=concrete,1=rust,2=rock,3=gravel,4=wet_concrete,5=corrugated,6=soil
    bool bSolid = true;
};

struct MODARENA_API FArenaCustomPanel
{
    FVector At = FVector::ZeroVector;
    FVector Size = FVector(100.f);
    FLinearColor Tint = FLinearColor(0.16f, 0.91f, 0.74f, 1.f);
    float Glow = 0.f;
    bool bSolid = true;
};

struct MODARENA_API FArenaCustomBoulder
{
    FVector At = FVector::ZeroVector;
    FVector Size = FVector(120.f);
    FRotator Rotation = FRotator::ZeroRotator;
    FLinearColor Tint = FLinearColor(0.45f, 0.43f, 0.40f, 1.f);
};

struct MODARENA_API FArenaCustomLight
{
    FVector At = FVector::ZeroVector;
    FLinearColor Color = FLinearColor::White;
    float Intensity = 18000.f;
    float Radius = 1400.f;
    bool bCastShadows = false;
};

struct MODARENA_API FArenaCustomSpawn
{
    FVector At = FVector::ZeroVector;
    int32 Team = -1; // -1=FFA, 0=Red, 1=Blue
};

struct MODARENA_API FArenaCustomPickup
{
    FVector At = FVector::ZeroVector;
    FString Kind = TEXT("health"); // "health", "armor", "weapon"
    int32 Slot = 0;
};

/**
 * Versioned, bounds-checked declarative JSON custom arena map format (WORKSHOP-13).
 * Uses ModArena's shared PBR environment library (Surface, Panel, Boulder) and
 * enforces strict entity, light, and world-size budgets plus peer digest pinning.
 */
struct MODARENA_API FArenaCustomMap
{
    static constexpr int32 CurrentSchemaVersion = 1;
    static constexpr int32 MaxSurfaces = 180;
    static constexpr int32 MaxPanels   = 120;
    static constexpr int32 MaxBoulders = 48;
    static constexpr int32 MaxLights   = 24;
    static constexpr int32 MaxJumpPads = 16;
    static constexpr int32 MaxSpawns   = 16;
    static constexpr int32 MaxPickups  = 16;
    static constexpr float MaxExtentCm = 8000.f;

    int32 SchemaVersion = CurrentSchemaVersion;
    FString Id;
    FString Name;
    FString Author;
    FString Version;
    FString LightingPreset = TEXT("foundry");
    FVector Bounds = FVector(2400.f, 1600.f, 1200.f);

    TArray<FArenaCustomSurface> Surfaces;
    TArray<FArenaCustomPanel> Panels;
    TArray<FArenaCustomBoulder> Boulders;
    TArray<FArenaCustomLight> Lights;
    TArray<FVector> JumpPads;
    TArray<FArenaCustomSpawn> Spawns;
    TArray<FVector> Flags;
    TArray<FArenaCustomPickup> Pickups;

    FString PeerDigest;

    bool IsValidMap() const { return !Id.IsEmpty() && !Surfaces.IsEmpty() && Spawns.Num() >= 2; }
    void Reset() { *this = FArenaCustomMap(); }

    FString ComputeCanonicalDigest() const;
    int32 BuildIntoState(AArenaState& State) const;

    static bool ParseMaterialKind(const FString& Name, int32& OutKind);
    static bool ParseAndValidate(const FString& JsonText, FArenaCustomMap& OutMap, FString& OutError);
    static bool LoadFromFile(const FString& FilePath, FArenaCustomMap& OutMap, FString& OutError);
    static bool VerifyPeerDigest(const FString& HostDigest, const FString& ClientDigest, FString& OutError);
};
