#pragma once

#include "CoreMinimal.h"

namespace ArenaTimbre
{
constexpr int32 SampleRate=24000;

enum class EFootstepSurface : uint8
{
    Concrete=0,
    Metal=1,
    Gravel=2,
    Wet=3,
    Count=4
};

// Exact catalog action ID. The cache owns this mono signed PCM for the
// lifetime of the module. Unknown actions have no sound.
TConstArrayView<int16> Samples(const FString& Action,bool Alternate);

// Cached mono signed PCM footsteps keyed by physical surface type and stride variant (0..1).
TConstArrayView<int16> FootstepSamples(EFootstepSurface Surface,uint8 Variant);

// Cached mono signed PCM spatial explosion booms (2 subtle variants to avoid phase stacking).
TConstArrayView<int16> ExplosionSamples(uint8 Variant);
}
