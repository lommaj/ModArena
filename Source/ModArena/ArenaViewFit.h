#pragma once

#include "CoreMinimal.h"

namespace ArenaView
{
// Leave space beside the reticle for the widest fins during a fast strafe.
inline const FVector MountPivot(52.,16.2,0.);

inline double ViewFit(double Ratio,bool bMaintainX)
{
    // Preserve the authored size in screen heights. The default vertical
    // camera constraint already compensates for a wider viewport. At 4:3
    // reserve some room to turn without pushing the outer shell offscreen.
    constexpr double Reference=16./9.;
    const double SafeWidth=FMath::Clamp(Ratio/Reference,.88,1.);
    return bMaintainX ? FMath::Clamp(SafeWidth*Reference/Ratio,.4,1.35) : SafeWidth;
}
}
