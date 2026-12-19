#include "ArenaOpponent.h"
#include "ArenaCrest.h"
#include "ArenaFacialMotion.h"
#include "ArenaRookHair.h"
#include "LabRigProfile.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaRookFallbackProof.h"
#endif

namespace ArenaOpponent
{
void Dress(USkeletalMeshComponent* Mesh,int32 Style,int32 Team,bool bFallen)
{
    if(!IsValid(Mesh) || Mesh->IsSimulatingPhysics() || !Mesh->GetWorld() ||
       Mesh->GetWorld()->GetNetMode()==NM_DedicatedServer) return;

    auto* Original=Mesh->GetSkeletalMeshAsset();
    auto Compatible=[=](const TCHAR* Package,TWeakObjectPtr<USkeletalMesh>& Cached)->USkeletalMesh* {
        auto* Candidate=Cached.Get();
        if(!Candidate && FPackageName::DoesPackageExist(Package)){
            Candidate=LoadObject<USkeletalMesh>(nullptr,Package);
            Cached=Candidate;
        }
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
        Candidate=ArenaRookFallbackProof::Candidate(Mesh,Package,Candidate);
#endif
        if(!Candidate || !Original || Candidate->GetSkeleton()!=Original->GetSkeleton() ||
           !Candidate->GetPhysicsAsset() || Candidate->GetPhysicsAsset()!=Original->GetPhysicsAsset()) return nullptr;
        return Candidate;
    };
    static TWeakObjectPtr<USkeletalMesh> Base,Sleeves;
    auto* Model=bFallen?Compatible(TEXT("/Game/Rigs/Rook/SK_RookSleeves"),Sleeves):nullptr;
    if(!Model) Model=Compatible(TEXT("/Game/Rigs/Rook/SK_Rook"),Base);
    if(!Model){
        UE_LOG(LogTemp,Warning,TEXT("ROOK skipped unavailable or incompatible rig on %s"),*GetNameSafe(Original));
        return;
    }

    // A new outfit replaces the render mesh on the existing component.
    // All attachment sites, capsule, motion owner and collision profile stay put.
    if(Original!=Model){
        Mesh->EmptyOverrideMaterials();
        Mesh->SetSkeletalMesh(Model);
        if(auto* Idle=LoadObject<UAnimSequence>(nullptr,RelayRig::Clips[0].Path)) Mesh->PlayAnimation(Idle,true);
    }

    struct FKit { FLinearColor Cloth, Webbing; };
    static const FKit Kits[]={
        {{5.8f,.39f,.19f},{1.f,.034f,.012f}}, {{.22f,1.75f,6.7f},{.018f,.32f,1.f}},
        {{3.8f,2.05f,.39f},{1.f,.44f,.019f}}, {{.42f,2.8f,2.2f},{.031f,.95f,.78f}},
        {{2.9f,.52f,1.27f},{1.f,.085f,.48f}}, {{2.6f,2.54f,2.21f},{1.f,.30f,.035f}}
    };
    const uint32 Variant=uint32(Style)%4u;
    const FKit& Kit=Kits[Team==0 || Team==1?uint32(Team):Variant+2u];
    auto SetColor=[Mesh](FName Slot,const FLinearColor& Color,float Glow){
        const int32 Id=Mesh->GetMaterialIndex(Slot);
        if(Id==INDEX_NONE) return;
        if(auto* Mat=Mesh->CreateDynamicMaterialInstance(Id)){
            Mat->SetVectorParameterValue(TEXT("Tint"),Color);
            if(Glow>0) Mat->SetVectorParameterValue(TEXT("Signal"),Color*Glow);
        }
    };
    SetColor(TEXT("Jacket"),Kit.Cloth,0);
    SetColor(TEXT("Band"),Kit.Webbing,.29f);
    const int32 Skin=Mesh->GetMaterialIndex(TEXT("Skin"));
    if(Skin!=INDEX_NONE){
        // Reset to the asset texture before applying a new style to a reused component.
        Mesh->SetMaterial(Skin,Model->GetMaterials()[Skin].MaterialInterface);
        if(auto* Face=Mesh->CreateDynamicMaterialInstance(Skin)){
            static const FLinearColor Tones[]={{.91f,.83f,.75f},{.93f,.96f,1.f},{1.f,1.04f,1.08f},{1.26f,1.18f,1.12f}};
            Face->SetVectorParameterValue(TEXT("Tint"),Tones[Variant]);
            if((Variant&1u)!=0){
                if(auto* Alternate=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Rigs/Rook/T_Rook_Alt")))
                    Face->SetTextureParameterValue(TEXT("Fabric"),Alternate);
            }
        }
    }
    // The contour section uses the finished skin material, including the
    // alternate texture and the player's tint. Create it after the skin reset.
    ArenaRookHair::Dress(Mesh,Variant);
    ArenaCrest::Dress(Mesh,Team);
    ArenaFacialMotion::ResetMaterialsToOpen(Mesh,Variant);
    UE_LOG(LogTemp,Display,TEXT("ROOK dressed %s style=%u team=%d bones=%d slots=%d"),
        *Model->GetName(),Variant,Team,Mesh->GetNumBones(),Mesh->GetNumMaterials());
}
} // namespace ArenaOpponent
