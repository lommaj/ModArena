#pragma once

#include "CoreMinimal.h"

namespace ArenaTimbre
{
constexpr int32 SampleRate=24000;

// Exact catalog action ID. The cache owns this mono signed PCM for the
// lifetime of the module. Unknown actions have no sound.
TConstArrayView<int16> Samples(const FString& Action,bool Alternate);
}
