#pragma once

#include "CoreMinimal.h"

class AArenaState;
class UStaticMeshComponent;
namespace ArenaCatalog { struct FRow; }

namespace ArenaView
{
// The local representation only. Salt Run retains ownership of the replicated
// drop ID, collection rules and lifecycle.
UStaticMeshComponent* CreateDrop(AArenaState* State,const ArenaCatalog::FRow& Entry,FVector Location);
}
