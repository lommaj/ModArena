#pragma once

#include "GameFramework/PlayerController.h"

namespace ArenaPointer
{
// A modal cursor owns its selection and cancel buttons, even when a player
// uses a mouse button for the scoreboard in live play.
inline bool Standings(APlayerController* PC,FKey Key)
{
    return PC && PC->IsInputKeyDown(Key) &&
        !(PC->bShowMouseCursor && (Key==EKeys::LeftMouseButton || Key==EKeys::RightMouseButton));
}
}
