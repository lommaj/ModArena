#pragma once

class UWorld;
enum class ELabSound { Impact, Glass, Blast };
void PlayLabSound(UWorld* World, ELabSound Kind);
