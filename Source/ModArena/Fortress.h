#pragma once

#include "CoreMinimal.h"

struct FFortressLift
{
    FVector Start, End;
    float Radius=0, FlightSeconds=0;
};

struct FFortressWater
{
    FName Id=NAME_None;
    FVector Center=FVector::ZeroVector;
    FVector Size=FVector::ZeroVector;
    float SurfaceZ=0.f;
    bool bHasDrain=false;
    float DrainMinX=0.f;
    float DrainMaxX=0.f;
    float DrainZ=0.f;
    FLinearColor Color=FLinearColor(0.28f,0.75f,0.91f,1.f);
};

struct FFortressGrate
{
    FName Id=NAME_None;
    FVector Center=FVector::ZeroVector;
    FVector Size=FVector::ZeroVector;
    int32 Kind=1; // 0=concrete, 1=rust (default), 5=corrugated
    bool bRequiresDetpack=true;
    float HP=200.f;
};

struct FFortressElevator
{
    FName Id=NAME_None;
    FVector Center=FVector::ZeroVector;
    FVector Size=FVector::ZeroVector;
    float TopZ=0.f;
    float BottomZ=0.f;
    float Period=6.f;
};

struct FFortressGate
{
    FVector Center=FVector::ZeroVector;
    FVector Size=FVector::ZeroVector;
};

struct FFortressStage
{
    int32 Index=0;
    FName Name=NAME_None;
    int32 AttackerTeam=-1; // -1=inherit map/default, 0=red, 1=blue
    float SetupSeconds=30.f;
    bool bHasFlagPos=false;
    FVector FlagPos=FVector::ZeroVector;
    bool bHasCapturePos=false;
    FVector CapturePos=FVector::ZeroVector;
    float CaptureRadius=140.f;
    TArray<FVector> SpawnsTeam0;
    TArray<FVector> SpawnsTeam1;
    TArray<FFortressGate> Gates;
};

// Plain data shared between the match rules and the room builder. Red is 0,
// blue is 1. Coordinates are surface points except Spawns, which are centers.
struct MODARENA_API FFortressMap
{
    using FPath = TArray<FVector>;
    struct FBlock { FVector Center, Size; int32 Kind=0; };
    struct FRamp { FVector Start, End; float Width=0; };
    struct FControlPoint { FName Label=NAME_None; FVector Position=FVector::ZeroVector; float Radius=220.f; };

    int32 Version=1;
    FVector Bounds=FVector::ZeroVector;
    FVector Flags[2], Captures[2];
    float CaptureRadii[2]={}, Yaw[2]={};
    FPath Spawns[2];
    TArray<FPath> Routes, Returns[2], Exits[2], Links;
    TArray<FFortressLift> Pads;
    TArray<FBlock> Blocks;
    TArray<FRamp> Ramps;
    TArray<FControlPoint> ControlPoints;
    bool bAttackDefend=false;

    // Schema v2 optional fields (empty / -1 for v1 maps).
    int32 AttackerTeam=-1; // -1=unset (legacy default), 0=red attacks, 1=blue attacks
    TArray<FFortressWater> WaterVolumes;
    TArray<FFortressGrate> Grates;
    TArray<FFortressElevator> Elevators;
    TArray<FFortressStage> Stages;

    static bool IsFortressLayout(const FString& Layout);
    static bool Load(const FString& Layout, FFortressMap& Out);
};
