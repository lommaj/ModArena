#pragma once

#include "CoreMinimal.h"

namespace Surge
{
    inline constexpr double Radius=405.;
    // The chevrons show the current Conduit bonus even during a double jump.
    inline int32 Multiplier(const FVector& Position)
    {
        return Position.SizeSquared2D()<=Radius*Radius?3:1;
    }
}
