#pragma once
#include "CoreMinimal.h"

class UStaticMeshComponent;
class USceneComponent;
class UMaterialInstanceDynamic;
namespace ArenaCatalog { enum class EForm : uint8; }

namespace ArenaView
{
struct FLoadCue
{
    uint8 Count=0;
    bool Released=false;
    bool Grenades=false;
};

// Local-only rigid assemblies. No collision, replication or free-running tick.
struct FMechanism
{
    struct FProfile
    {
        int32 Axis=0; // 0 slide, 1/2/3 rotate around X/Y/Z, 4 jaw, 5 Arc fork, 6 cord, 7 hinged cover
        double Stroke=0, Period=1;
        FVector Pivot=FVector::ZeroVector;
        FLinearColor Light=FLinearColor::White;
        bool Manual=false;
        bool Recharge=false;
        bool MatchCadence=false;
    };
    static FProfile Profile(ArenaCatalog::EForm Form);
    static float ChargeLevel(float Ready) { return FMath::Lerp(.18f,2.9f,FMath::Square(FMath::Clamp(Ready,0.f,1.f))); }
    static UStaticMeshComponent* Mount(USceneComponent* Parent,UStaticMeshComponent* Stock,bool Camera,bool Held);
    static void Remove(USceneComponent* Parent);
    void Bind(USceneComponent* Parent,ArenaCatalog::EForm Form);
    void Fire(float Cooldown=0.f,bool Animate=true,bool Heavy=false);
    double TurnDegrees() const;
    bool FluxWheel=false, HeavyTurn=false;
    // Mender alternates cassettes. Swift receives the port from the server.
    TWeakObjectPtr<UStaticMeshComponent> SecondFeed;
    bool SecondActive=false, NextSecond=false;
    // Independent indicators for the Pyro primary and airblast. The
    // narrow support pad remains fixed throughout the shield stroke.
    bool HeatShield=false, Airblast=false;
    float HeatTime=0.f;
    bool Rime=false;
    TWeakObjectPtr<UMaterialInstanceDynamic> GlacierWindow;
    double SlideStart=0.;
    TWeakObjectPtr<UMaterialInstanceDynamic> BlastEmitter;
    void SyncHeat(bool Subtle);
    bool Swift=false;
    void SelectSwiftFeed(bool RightSide) { if(Swift) NextSecond=RightSide; }
    // The two Chorus banks share a base material but have separate impulses.
    TWeakObjectPtr<UMaterialInstanceDynamic> LowerBank;
    bool NextLower=false, LastLower=false, BeamShot=false, Subdued=false;
    float BankTime=0.f;
    void SyncBanks(float Pulse);
    void SyncCradle(bool Deployed);
    // Both UV1 meters use an integer count in red. Only Wisp turns as
    // units are loaded, independently of the accepted volley audio cue.
    int32 MeterSize=0;
    void SyncMeter(int32 Count);
    void IndexWisp(FLoadCue Cue,bool Animate,float Interval);
    FLoadCue PreviousLoad;
    bool VortexIndex=false;
    double IndexStroke=0.;
    // A continuous motor, independent of the individual shot cycle.
    bool Weaver=false;
    float SpinDemand=0.f;
    float Spin(float Dt,bool Enabled);
    static FTransform ArcPose(int32 Piece,double Load);
    static float DialLevel(float Load){ return .24f+1.21f*Load; }
    static constexpr int32 Left=0, Right=1, Needle=2;
    TWeakObjectPtr<UStaticMeshComponent> RightFork, Dial;
    double ArcHold=0., ArcLoad=0.;
    float ArcSignal=0.f;
    double RotorAngle=0., RotorSpeed=0.; // Relay Weaver
    // Circuit's drum carries velocity between actual discharges. Its clock
    // can follow a held rig without sharing mesh or material pointers.
    struct FDrum
    {
        double Angle=0., Speed=0., Target=0., Hold=0.;
        void Step(double Seconds);
    };
    bool Rotary=false;
    FDrum Drum;
    // Return normalized light pulse. Magazine motion is driven by the existing reload clock.
    float Advance(float Dt,double Reload=0,bool Enabled=true);
    FTransform Pose(double Reload) const;
    FProfile Tune;
    TWeakObjectPtr<UStaticMeshComponent> Part;
    TWeakObjectPtr<UMaterialInstanceDynamic> Emitter;
    bool Selector=false;
    double Age=1, Start=0;
    // Observers need the actual firing interval, not the shortened slide duration.
    float ShotPeriod=0.f;
    double CycleElapsed=0.;
    float SampledPulse=0.f;
    // The visual stroke can end before the next shot or be disabled entirely.
    float Charge=1.f, ChargePeriod=1.f;
    bool Active=false, Racking=false;
};
}
