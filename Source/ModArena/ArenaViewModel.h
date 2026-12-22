#pragma once

#include "CoreMinimal.h"

namespace ArenaCatalog { enum class EForm : uint8; }

class UProceduralMeshComponent;
class AArenaState;
namespace ArenaView
{
FVector Muzzle(ArenaCatalog::EForm Form);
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
        bool Stable,bool Reduced,float Flash,float Confirm,float Hurt,float NextPulse);
};
}
