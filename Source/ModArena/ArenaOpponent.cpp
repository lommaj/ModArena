#include "ArenaOpponent.h"
#include "ArenaCatalog.h"
#include "ArenaCrest.h"
#include "ArenaFacialMotion.h"
#include "ArenaRookHair.h"
#include "Core/ArenaGameState.h"
#include "GoreLab.h"
#include "LabRigProfile.h"
#include "ProceduralMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaRookFallbackProof.h"
#endif

namespace ArenaOpponent
{
const TCHAR* RosterPath(const AArenaState* State,int32 Style,int32 Team)
{
    if(!State) return nullptr;
    const FString Pack=ArenaCatalog::Profile(State);
    const uint32 Pick=uint32((Team==0 || Team==1)?Team:Style)&1u;
    if(Pack==TEXT("circuit"))
        return Pick?TEXT("/Game/Rigs/Roster/SK_UT_Xan"):TEXT("/Game/Rigs/Roster/SK_UT_Commando");
    if(Pack==TEXT("salt"))
        return (Team==1 || (Team<0 && Pick))?TEXT("/Game/Rigs/Roster/SK_CS_CT"):TEXT("/Game/Rigs/Roster/SK_CS_T");
    if(Pack==TEXT("relay"))
        return TEXT("/Game/Rigs/Roster/SK_Q3F_Trooper");
    if(Pack==TEXT("surge") || Pack==TEXT("freeze") || State->Playlist==TEXT("INSTAGIB") || State->Playlist==TEXT("INSTAFREEZE") || State->Playlist==TEXT("INSTAFREEZECTF"))
        return TEXT("/Game/Rigs/Roster/SK_Variant_Cryo");
    return Pick?TEXT("/Game/Rigs/Roster/SK_Q3_Visor"):TEXT("/Game/Rigs/Roster/SK_Q3_Ranger");
}

void SnapshotMaterials(USkinnedMeshComponent* Target,const USkeletalMeshComponent* Source)
{
    // Freeze the outfit at impact. Respawn and team changes can recolor the
    // source's dynamic materials while pieces from the old life are still visible.
    Target->EmptyOverrideMaterials();
    for(int32 I=0;I<Source->GetNumMaterials();++I){
        auto* Material=Source->GetMaterial(I);
        if(auto* Dynamic=Cast<UMaterialInstanceDynamic>(Material)){
            if(auto* Snapshot=UMaterialInstanceDynamic::Create(Dynamic->Parent,Target)){
                Snapshot->CopyParameterOverrides(Dynamic);
                Material=Snapshot;
            }
        }
        if(Material!=Target->GetMaterial(I)) Target->SetMaterial(I,Material);
    }
}

void Dress(USkeletalMeshComponent* Mesh,int32 Style,int32 Team,bool bFallen,const TCHAR* OverrideAssetPath,
           const USkeletalMeshComponent* Live)
{
    if(!IsValid(Mesh) || Mesh->IsSimulatingPhysics() || !Mesh->GetWorld() ||
       Mesh->GetWorld()->GetNetMode()==NM_DedicatedServer) return;

    auto* Original=Mesh->GetSkeletalMeshAsset();
    auto Compatible=[=](const TCHAR* Package,TWeakObjectPtr<USkeletalMesh>& Cached)->USkeletalMesh* {
        if(!Package || !*Package) return nullptr;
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

    const auto* State=Mesh->GetWorld()->GetGameState<AArenaState>();
    // A rendered pawn may have an explicit skin that differs from its
    // playlist default. Copy it before creating any dismembered pieces.
    // The first-person owner can have an undressed mannequin instead. In
    // that case resolve the same outfit that observers see on the network.
    static const FName RosterTag(TEXT("ArenaRoster"));
    if(bFallen && Live && Live->ComponentHasTag(RosterTag)){
        auto* Skin=Live->GetSkeletalMeshAsset();
        if(Skin && Original && Skin->GetSkeleton()==Original->GetSkeleton() &&
           Skin->GetPhysicsAsset() && Skin->GetPhysicsAsset()==Original->GetPhysicsAsset()){
            Mesh->SetSkeletalMesh(Skin);
            SnapshotMaterials(Mesh,Live);
            Mesh->ComponentTags.AddUnique(RosterTag);
            return;
        }
    }
    const bool bKeepStockRook=(bFallen && !Live) || !State || !Mesh->GetOwner() || Mesh->bVisibleInSceneCaptureOnly ||
        FParse::Param(FCommandLine::Get(),TEXT("HostToolsProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("RookProof"));

    USkeletalMesh* Model=nullptr;
    bool bIsRosterModel=false;
    if(OverrideAssetPath && *OverrideAssetPath){
        TWeakObjectPtr<USkeletalMesh> Dummy;
        Model=Compatible(OverrideAssetPath,Dummy);
        bIsRosterModel=(Model!=nullptr);
    }else if(!bKeepStockRook){
        static TMap<FName,TWeakObjectPtr<USkeletalMesh>> RosterCache;
        if(const TCHAR* Path=RosterPath(State,Style,Team)){
            auto& Slot=RosterCache.FindOrAdd(FName(Path));
            Model=Compatible(Path,Slot);
            bIsRosterModel=(Model!=nullptr);
        }
    }

    static TWeakObjectPtr<USkeletalMesh> Base,Sleeves;
    if(!Model && bFallen) Model=Compatible(TEXT("/Game/Rigs/Rook/SK_RookSleeves"),Sleeves);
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

    if(bIsRosterModel){
        Mesh->ComponentTags.AddUnique(RosterTag);
        // Strip robotic GoreLab forearm gauntlets & Rook crests that were sized for SK_Mannequin/SK_Rook sleeves.
        if(auto* Rig=Cast<AImpactRig>(Mesh->GetOwner())){
            for(auto& Pair:Rig->Sleeves)
                if(auto* Sleeve=Pair.Value.Get()) Sleeve->DestroyComponent();
            Rig->Sleeves.Reset();
        }
        ArenaCrest::Clear(Mesh);
        // Preserve full authored 2K PBR character textures; apply subtle team tint on non-CS team modes.
        const bool bSaltMode=State && ArenaCatalog::Profile(State)==TEXT("salt");
        if(auto* Mat=Mesh->CreateDynamicMaterialInstance(0)){
            if(!bSaltMode && (Team==0 || Team==1)){
                const FLinearColor TCol=(Team==0)?FLinearColor(1.f,.36f,.26f):FLinearColor(.26f,.68f,1.f);
                Mat->SetVectorParameterValue(TEXT("TeamTint"),TCol);
                Mat->SetScalarParameterValue(TEXT("TeamMix"),0.22f);
            }else{
                Mat->SetScalarParameterValue(TEXT("TeamMix"),0.0f);
            }
        }
        UE_LOG(LogTemp,Display,TEXT("ROSTER dressed %s style=%d team=%d bones=%d"),
            *Model->GetName(),Style,Team,Mesh->GetNumBones());
        return;
    }

    Mesh->ComponentTags.Remove(RosterTag);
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
