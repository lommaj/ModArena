#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Fortress.generated.h"

class UStaticMeshComponent;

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
    float CaptureSeconds=0.f;         // 0 = quicker with every attacker on the point
    float AttackerRespawn=0.f,DefenderRespawn=0.f;   // seconds, 0 = the usual wait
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

// Lightweight server/standalone-safe driver for Fortress v2 kinematic elevators and stage setup gates.
UCLASS()
class MODARENA_API UFortressMotion : public UActorComponent
{
    GENERATED_BODY()
public:
    UFortressMotion();

    struct FElevatorEntry
    {
        FName Id=NAME_None;
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector BaseXY=FVector::ZeroVector;
        float BottomZ=0.f;
        float TopZ=0.f;
        float HalfHeight=16.f;
        float Period=6.f;
    };

    struct FStageGateEntry
    {
        int32 StageIndex=0;
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector ClosedCenter=FVector::ZeroVector;
        float LiftHeight=320.f;
        float OpenAlpha=0.f; // 0 = closed, 1 = lifted out of doorway
    };

    TArray<FElevatorEntry> Elevators;
    TArray<FStageGateEntry> StageGates;
    TMap<int32,float> StageSetupDurations;
    int32 ActiveStage=0;
    float SetupRemaining=0.f;
    float ElapsedTime=0.f;
    bool bHasStages=false;

    void AddElevator(const FFortressElevator& Spec, UStaticMeshComponent* Comp);
    void AddStageGate(int32 StageIndex, const FFortressGate& Spec, UStaticMeshComponent* Comp);
    void ConfigureStages(const TArray<FFortressStage>& Stages);
    void ActivateStage(int32 StageIndex);
    void SetSetupRemaining(float Seconds);
    void StepMotion(float Dt);
    bool IsStageInSetup(int32 StageIndex) const { return bHasStages && ActiveStage==StageIndex && SetupRemaining>0.f; }
    float GetGateOpenAlpha(int32 StageIndex) const;

    virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn) override;
};
