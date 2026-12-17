#pragma once
#include "../ArenaMode.h"
#include "CircuitMode.generated.h"

// Selects Circuit's catalog for the ordinary Deathmatch lifecycle. Keeping
// a distinct replicated game class makes the choice visible to late joiners.
UCLASS()
class ACircuitMode : public AArenaMode
{
    GENERATED_BODY()
};
