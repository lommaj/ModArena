#pragma once
#include "Components/LightComponent.h"

namespace ArenaLighting
{
// Only apply to the main shadow casters, before registration. A short world
// distance keeps the grounding at boots and cover edges independent of FOV.
// UE's shadow scalability still controls whether the screen trace runs.
inline void GroundContacts(ULightComponent& Key)
{
    Key.ContactShadowLengthInWS=true;
    Key.ContactShadowLength=8.f;
    Key.ContactShadowCastingIntensity=.62f;
    Key.ContactShadowNonCastingIntensity=0.f;
}
}
