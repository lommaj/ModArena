#pragma once
class ARelayRunner;
class AArenaState;

namespace RelayWard
{
    void Update(ARelayRunner& Runner,const AArenaState* State,float Dt);
#if WITH_EDITOR
    bool Verify(const ARelayRunner& Runner,bool Shield,bool Haste);
#endif
}
