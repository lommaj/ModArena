#pragma once

#include "CoreMinimal.h"

class UWorld;
class AArenaState;

namespace ArenaAnnouncer
{
// Play a PA-radio spoken Arena Announcer line (e.g. "FIGHT", "FIRST_BLOOD", "DOUBLE_KILL", "QUAD_DAMAGE").
void Speak(UWorld* World, const FString& ClipId, float Volume = 0.85f);

// Map a medal title (e.g. "DOUBLE KILL", "QUAD DAMAGE") to an announcer clip ID and speak it.
void SpeakForMedal(UWorld* World, const FString& MedalTitle, float Volume = 0.85f);

// Update the seamless procedural industrial/synthwave combat music loop.
void UpdateMusic(UWorld* World, const AArenaState* State, float MasterVolume, float MusicMix = 0.32f);

// Release cached music audio component on world exit.
void StopMusic();

// Returns cached mono 16-bit PCM for a given announcer clip (used by playback and unit tests).
bool LoadClipPCM(const FString& ClipId, TArray<int16>& OutPCM, int32& OutSampleRate);

// Returns cached mono 16-bit PCM for the procedural synthwave combat loop (24 kHz).
const TArray<int16>& SynthwaveLoopPCM();
}
