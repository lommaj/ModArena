#pragma once

#include "CoreMinimal.h"

namespace ArenaAmbience
{
constexpr int32 SampleRate=24000,Channels=2,Frames=8*SampleRate;

// Canonical AArenaState::Layout. Unknown layouts have no theme or samples.
const TCHAR* Theme(const FString& Layout);
// One whole loop, signed interleaved L/R. Generate once when entering the
// arena and reuse the caller's buffer. No playback, files or global RNG.
void Generate(const FString& Layout,TArray<int16>& Stereo);
}
