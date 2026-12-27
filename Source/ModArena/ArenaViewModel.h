#pragma once

#include "CoreMinimal.h"

namespace ArenaCatalog { enum class EForm : uint8; struct FRow; }

class AActor;
class UPoseableMeshComponent;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class AArenaState;
namespace ArenaView
{
FVector Muzzle(ArenaCatalog::EForm Form);
// First-person parts follow the dressed pawn, including spectator targets.
inline constexpr const TCHAR* ArmRoot=TEXT("/Game/Rigs/FirstPerson/SM_Arm_");

// A fresh profile is resolved from the displayed catalog item, including
// spectator changes. No state is carried from the last weapon or mode.
struct FFraming
{
    float Lens=76.f,Depth=.309f;
    double Size=1.;
    FVector Offset=FVector::ZeroVector;
    FRotator Tilt=FRotator::ZeroRotator;
    FVector Support=FVector::ZeroVector;
    FTransform Apply(const FTransform& Animated,double Fit) const;
    FTransform RaisedScope(ArenaCatalog::EForm Form,double Fit) const;
};
inline bool IsInjector(const TCHAR* Collector)
{
    return Collector && FCString::Strcmp(Collector,TEXT("/Game/Pickups/Armory/SM_Injector158"))==0;
}
FFraming Framing(ArenaCatalog::EForm Form,double Aspect,bool bInjector=false);

#if WITH_EDITOR
FString CharacterArmPath(const AActor* Subject);
bool MatchesCharacter(const UStaticMeshComponent* Arm);
bool MatchesCharacterGrip(const UPoseableMeshComponent* Hand,bool Left);
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
TArray<FTransform> SleeveEntrySamples(double Fit,double Ratio);
struct FReviewMount
{
    TWeakObjectPtr<AActor> Subject;
    const ArenaCatalog::FRow* Item=nullptr;
    bool Legacy=false;
    // Freeze charge endpoints only in the isolated rendered-clearance fixture.
    bool SampleCue=false;
    uint8 LoadCount=0;
    bool SampleTreatment=false;
    FIntPoint Viewport=FIntPoint::ZeroValue;
};
extern FReviewMount Review;
#endif
int32 AddGunFlash(UProceduralMeshComponent* Part,ArenaCatalog::EForm Form,FVector Tip);

// All poses are camera-relative. This calculation never changes the camera,
// the controller's aim, movement, inventory or the authoritative action clock.
// Weapon is camera-relative. Palm and insert are weapon-relative, so moving
// the camera or switching to a teammate never changes their contact point.
struct FReloadPose
{
    FTransform Weapon=FTransform::Identity;
    FTransform Insert=FTransform::Identity;
    FVector Palm=FVector::ZeroVector;
    float Weight=0;
    bool bSupport=false;
    bool bInsert=false;
    bool bSplit=false;
};
bool HasDetachableMagazine(ArenaCatalog::EForm Form);
FReloadPose ReloadPose(ArenaCatalog::EForm Form,float Progress,double Fit,bool Stable,bool Reduced);
// Remote hand and insert share a single bounded path in weapon space.
FReloadPose HeldReloadPose(ArenaCatalog::EForm Form,float Progress);
void DrawHeldReload(UProceduralMeshComponent* Gun,const AArenaState* State,ArenaCatalog::EForm Form,float Progress);

struct FViewPose
{
    FTransform Body;
    FRotator Ring;
    FTransform Core;
    float Glow;
};

struct FViewMotion
{
    float Phase=0,Stride=0,Run=0,Air=0,Turn=0,LastYaw=0,Reveal=0,Spin=0;

    FViewPose Advance(float Dt,double Fit,float Yaw,float Speed,float VerticalSpeed,bool Grounded,
        bool Stable,bool Reduced,float Flash,float Confirm,float Hurt,float NextPulse,bool Driven=false);
};
}
