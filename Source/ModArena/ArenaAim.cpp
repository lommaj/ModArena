#include "ArenaAim.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "Conversion/SaltShop.h"
#include "Conversion/RelayMode.h"

namespace ArenaAim
{
EMode Mode(const AArenaState* State)
{
    if(!State) return EMode::Zoom;
    const auto& Rules=State->PlaylistRules();
    if(Rules.IsTacticalPlaylist()) return EMode::Sights;
    if(Rules.IsBeamPlaylist() || Rules.IsFreezePlaylist()) return EMode::Zoom;
    // Relay roles define on-hit class abilities. Community timing profiles
    // explicitly supply both primary and alternate attack definitions.
    if(ArenaCatalog::IsCircuit(State) || State->GameModeClass==ARelayMode::StaticClass() ||
       !State->Rules.IntervalsMS.IsEmpty()) return EMode::Alternate;
    return EMode::Zoom;
}

bool HasUtility(const AArenaRunner* Runner)
{
    const int32 Kit=ArenaCatalog::Kit(Runner);
    return Kit==SaltShop::Chime || Kit==SaltShop::Veil;
}

const TCHAR* Hint(EMode Kind)
{
    if(Kind==EMode::Sights) return TEXT("TOGGLE AIM");
    return Kind==EMode::Alternate?TEXT("ALT FIRE"):TEXT("HOLD TO ZOOM");
}
}
