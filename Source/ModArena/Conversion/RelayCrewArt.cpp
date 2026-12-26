#include "RelayMode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"

struct FRelayCrewArt
{
    TWeakObjectPtr<UStaticMeshComponent> Pack;
    int32 ShownRole=-1, Team=-1;
    TWeakObjectPtr<USkeletalMesh> Rig;
};

void ARelayRunner::UpdateCrewArt(float Dt)
{
    if(GetNetMode()==NM_DedicatedServer) return;
    auto* Skin=GetMesh();
    auto* Card=Scorecard();
    const bool Mask=RelayRole==Relay::Spy && DisguiseTeam>=0 && DisguiseRole<Relay::Count;
    const int32 ShownRole=Mask?DisguiseRole:RelayRole;
    const int32 Team=Mask?DisguiseTeam:Card?Card->Team:-1;
    auto* Rig=Skin?Skin->GetSkeletalMeshAsset():nullptr;
    auto* Pack=CrewArt?CrewArt->Pack.Get():nullptr;
    const auto* Viewer=GetWorld()->GetFirstPlayerController();
    const bool Watching=Viewer && Viewer->IsLocalController() && Viewer->GetViewTarget()==this;
    const bool Visible=!Watching && Card && Rig && (!IsLocallyControlled() || Card->IsABot()) && Health>0 &&
        !Skin->IsSimulatingPhysics() && ShownRole<Relay::Count && Team>=0 && Team<2;
    if(!Visible){
        if(Pack) Pack->SetVisibility(false);
        return;
    }
    if(Pack && CrewArt->ShownRole==ShownRole && CrewArt->Team==Team && CrewArt->Rig==Rig){
        if(!Pack->IsVisible()) Pack->SetVisibility(true);
        return;
    }
    const FReferenceSkeleton& Ref=Rig->GetRefSkeleton();
    const FName Mount(TEXT("spine_05"));
    const int32 Spine=Ref.FindBoneIndex(Mount);
    const int32 L=Ref.FindBoneIndex(TEXT("upperarm_l")), R=Ref.FindBoneIndex(TEXT("upperarm_r"));
    if(Spine==INDEX_NONE || L==INDEX_NONE || R==INDEX_NONE) return;
    const FTransform Joint=Ref.GetBoneAbsoluteTransform(Spine);
    const FVector Left=(Ref.GetBoneAbsoluteTransform(L).GetLocation()-Ref.GetBoneAbsoluteTransform(R).GetLocation()).GetSafeNormal2D();
    const FVector Up=Joint.InverseTransformVectorNoScale(FVector::UpVector);
    const FVector Back=Joint.InverseTransformVectorNoScale(Left)^Up;
    static const TCHAR* Names[]={TEXT("Courier"),TEXT("Warden"),TEXT("Mender"),TEXT("Anchor"),
        TEXT("Kite"),TEXT("Weaver"),TEXT("Pyro"),TEXT("Spy"),TEXT("Engineer")};
    const FString Asset=FString::Printf(TEXT("/Game/Pickups/Relay/Crew/SM_Crew_%sPack"),Names[ShownRole]);
    auto* PackMesh=LoadObject<UStaticMesh>(nullptr,*Asset);
    if(!PackMesh) return;
    if(!Pack){
        CrewArt=MakeShared<FRelayCrewArt>();
        Pack=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Pack->ComponentTags.Add(TEXT("RelayPack"));
        Pack->SetupAttachment(Skin,Mount);
        Pack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Pack->SetGenerateOverlapEvents(false);
        Pack->SetCanEverAffectNavigation(false);
        Pack->SetOwnerNoSee(true);
        Pack->RegisterComponent();
        CrewArt->Pack=Pack;
    }
    CrewArt->ShownRole=ShownRole;
    CrewArt->Team=Team;
    CrewArt->Rig=Rig;
    Pack->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(-Back,Up).ToQuat(),Back*12.-Up*12.,FVector(.89)));
    Pack->EmptyOverrideMaterials();
    Pack->SetStaticMesh(PackMesh);
    const FLinearColor Paint=Team==0?FLinearColor(1,.06f,.025f):FLinearColor(.02f,.38f,1);
    for(FName PaintSlot:{FName(TEXT("Signal")),FName(TEXT("Ion"))}){
        const int32 Id=Pack->GetMaterialIndex(PaintSlot);
        if(Id!=INDEX_NONE)
            if(auto* MID=Pack->CreateDynamicMaterialInstance(Id)){
                MID->SetVectorParameterValue(TEXT("Tint"),Paint);
                MID->SetVectorParameterValue(TEXT("Signal"),Paint*2.5f);
            }
    }
    Pack->SetVisibility(true);
}
