#pragma once

class ARelayRunner;

namespace RelayInsignia
{
    // Call after the ordinary runner tick has dressed the third-person Rook.
    void Update(ARelayRunner& Runner);

    // Read-only check after Update. False visibility expects no attachment for
    // a dead or local player, or a hidden attachment for a spectator's target.
    bool Verify(const ARelayRunner& Runner,bool bExpectVisible);
}
