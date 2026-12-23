#pragma once
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Review the entire rigid assembly. Neither a leftover moving part nor a
// bare receiver should count as a complete equipped weapon.
namespace ArenaMechanismProof
{
inline bool Complete(const USceneComponent* Parent)
{
    if(!IsValid(Parent)) return false;
    const UStaticMeshComponent *Stock=nullptr,*Action=nullptr;
    for(const USceneComponent* Child:Parent->GetAttachChildren()){
        const auto* Mesh=Cast<UStaticMeshComponent>(Child);
        if(!Mesh) continue;
        if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))){
            if(Stock) return false;
            Stock=Mesh;
        }else if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))){
            if(Action) return false;
            Action=Mesh;
        }
    }
    if(!IsValid(Action) || !IsValid(Stock) || !Action->IsRegistered() || !Stock->IsRegistered() ||
       !Action->GetStaticMesh() || !Stock->GetStaticMesh() || Action->IsVisible()!=Stock->IsVisible() ||
       Action->bOnlyOwnerSee!=Stock->bOnlyOwnerSee || Action->bOwnerNoSee!=Stock->bOwnerNoSee ||
       Action->GetGenerateOverlapEvents() || Action->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
       Action->CanEverAffectNavigation() || !Action->GetRelativeTransform().IsValid()) return false;
    return Action->GetStaticMesh()->GetOutermost()->GetName()==
        TEXT("/Game/Pickups/Armory/Actions/")+Stock->GetStaticMesh()->GetName()+TEXT("_Action");
}
}
