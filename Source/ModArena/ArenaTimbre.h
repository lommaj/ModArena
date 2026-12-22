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

enum class EReload : uint8 { Eject, Insert, Bolt, Shell, Count };
TConstArrayView<int16> ReloadSamples(EReload Cue);

// Keep other catalogs on their existing sound. Each impact has two takes.
enum class EBlast : uint8 { Standard, Comet, Vortex, Eclipse, Count };
TConstArrayView<int16> ExplosionSamples(uint8 Variant,EBlast Kind=EBlast::Standard);
}
