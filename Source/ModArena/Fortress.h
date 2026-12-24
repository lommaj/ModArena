#pragma once

#include "CoreMinimal.h"

struct FFortressLift
{
    FVector Start, End;
    float Radius=0, FlightSeconds=0;
};

// Plain data shared between the match rules and the room builder. Red is 0,
// blue is 1. Coordinates are surface points except Spawns, which are centers.
struct MODARENA_API FFortressMap
{
    using FPath = TArray<FVector>;
    struct FBlock { FVector Center, Size; int32 Kind=0; };
    struct FRamp { FVector Start, End; float Width=0; };
    struct FControlPoint { FName Label=NAME_None; FVector Position=FVector::ZeroVector; float Radius=220.f; };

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

    static bool IsFortressLayout(const FString& Layout);
    static bool Load(const FString& Layout, FFortressMap& Out);
};
