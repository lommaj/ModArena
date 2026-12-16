#pragma once

#include "CoreMinimal.h"

class AArenaRunner;

namespace ArenaReflex
{
    constexpr int32 MenuIndex=12;
    void Initialize();
    FString Label();
    void Toggle();
    void Check(AArenaRunner* Runner);
}
