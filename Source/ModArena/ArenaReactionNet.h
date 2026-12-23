#pragma once

#include "CoreMinimal.h"

class AArenaRunner;
class USkeletalMeshComponent;
struct FArenaWounds;

// Presentation cursor only. Every viewer consumes the same compact wound marker.
// No client pose, impulse or time is sent back to authority.
struct FArenaReactionCursor
{
    enum class EAction : uint8 { None, Clear, Strike, ClearAndStrike };
    uint16 Life=0, Serial=0;
    uint8 Missing=0;
    bool bSeen=false, bBlocked=false;
    EAction Consume(const FArenaWounds& Event, double Now, bool Live);
};

namespace ArenaReactionNet
{
    bool Enabled();
#if WITH_EDITOR
    void FlushProof();
#endif
    void Runner(AArenaRunner& Pawn, double Now, bool Live);
    void Guide(USkeletalMeshComponent* Mesh, const FArenaWounds& Event, double Now, bool Live);
}
