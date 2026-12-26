#pragma once
#include "ArenaActionPath.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Review the entire rigid assembly. Neither a leftover moving part nor a
// bare receiver should count as a complete equipped weapon.
namespace ArenaMechanismProof
{
inline bool Complete(const USceneComponent* Parent)
{
    if(!IsValid(Parent)) return false;
    const UStaticMeshComponent *Stock=nullptr,*Action=nullptr,*Opposite=nullptr,*Dial=nullptr,*Feed=nullptr;
    for(const USceneComponent* Child:Parent->GetAttachChildren()){
        const auto* Mesh=Cast<UStaticMeshComponent>(Child);
        if(!Mesh) continue;
        if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))){
            if(Stock) return false;
            Stock=Mesh;
        }else if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))){
            const bool Fork=Mesh->ComponentHasTag(TEXT("ArenaRightFork"));
            const bool Meter=Mesh->ComponentHasTag(TEXT("ArenaDial"));
            const bool Lower=Mesh->ComponentHasTag(TEXT("ArenaMenderLower")) || Mesh->ComponentHasTag(TEXT("ArenaSwiftRight"));
            if((Fork && Meter) || (Lower && (Fork || Meter))) return false;
            auto& Dest=Lower?Feed:(Fork?Opposite:(Meter?Dial:Action));
            if(Dest) return false;
            Dest=Mesh;
        }
    }
    if(!IsValid(Stock) || !Stock->IsRegistered() || !Stock->GetStaticMesh()) return false;
    auto Matches=[&](const UStaticMeshComponent* Part,const FString& Expected){
        return IsValid(Part) && Part->IsRegistered() && Part->GetStaticMesh() &&
            Part->GetStaticMesh()->GetOutermost()->GetName()==Expected && Part->IsVisible()==Stock->IsVisible() &&
            Part->bHiddenInGame==Stock->bHiddenInGame &&
            Part->bOnlyOwnerSee==Stock->bOnlyOwnerSee && Part->bOwnerNoSee==Stock->bOwnerNoSee &&
            !Part->GetGenerateOverlapEvents() && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
            !Part->CanEverAffectNavigation() && Part->GetRelativeTransform().IsValid();
    };
    const FString Path=ArenaActionPath(Stock->GetStaticMesh()->GetName());
    if(!Matches(Action,Path)) return false;
    const FString Package=Stock->GetStaticMesh()->GetOutermost()->GetName();
    if(Package==ArenaMenderStock) return !Opposite && !Dial && Matches(Feed,ArenaMenderLower) &&
        Feed->ComponentHasTag(TEXT("ArenaMenderLower")) && !Feed->ComponentHasTag(TEXT("ArenaSwiftRight"));
    if(Package==ArenaSwiftStock) return !Opposite && !Dial && Matches(Feed,ArenaSwiftRight) &&
        Feed->ComponentHasTag(TEXT("ArenaSwiftRight")) && !Feed->ComponentHasTag(TEXT("ArenaMenderLower"));
    if(Feed) return false;
    if(Package!=ArenaArcStock) return !Opposite && !Dial;
    return Matches(Opposite,Path) && Matches(Dial,ArenaArcNeedle);
}
}
