#pragma once

#include "CoreMinimal.h"

namespace ArenaView
{
// All poses are camera-relative. This calculation never changes the camera,
// the controller's aim, movement, inventory or the authoritative action clock.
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
