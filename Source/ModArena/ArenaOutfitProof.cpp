#include "GoreLab.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaOpponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaOutfitProof,"ModArena.Cast.FragmentOutfit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaOutfitProof::RunTest(const FString&)
{
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts()){
        auto* W=Context.World();
        if(W && W->IsGameWorld() && W->GetNetMode()!=NM_DedicatedServer){World=W;break;}
    }
    auto* Model=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Rook/SK_Rook"));
    auto* Alt=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Rigs/Rook/T_Rook_Alt"));
    if(!TestNotNull(TEXT("live world"),World) || !TestNotNull(TEXT("Rook"),Model) ||
       !TestNotNull(TEXT("alternate texture"),Alt)) return false;
    auto* Body=NewObject<USkeletalMeshComponent>();
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetSkeletalMesh(Model);
    Body->RegisterComponentWithWorld(World);
    auto* Piece=NewObject<ULabFragment>();
    Piece->RegisterComponentWithWorld(World);
    const int32 Jacket=Body->GetMaterialIndex(TEXT("Jacket"));
    const int32 Skin=Body->GetMaterialIndex(TEXT("Skin"));
    const int32 Band=Body->GetMaterialIndex(TEXT("Band"));
    for(int32 Team:{0,1}){
        ArenaOpponent::Dress(Body,1,Team);
        Body->RefreshBoneTransforms();
        Piece->Capture(Body,Team?TEXT("lowerarm_r"):TEXT("lowerarm_l"));
        auto* Coat=Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Jacket));
        auto* Swatch=Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(Jacket));
        auto* Patch=Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(Band));
        auto* Face=Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(Skin));
        if(!TestNotNull(TEXT("outfit"),Coat) || !TestNotNull(TEXT("frozen outfit"),Swatch) ||
           !TestNotNull(TEXT("team trim"),Patch) || !TestNotNull(TEXT("alternate skin"),Face)) break;
        const FLinearColor Tint=Coat->K2_GetVectorParameterValue(TEXT("Tint"));
        const FLinearColor Glow=Patch->K2_GetVectorParameterValue(TEXT("Signal"));
        TestTrue(TEXT("independent cloth instance"),Swatch!=Coat && Swatch->GetOuter()==Piece);
        TestTrue(TEXT("correct sleeve color"),Swatch->K2_GetVectorParameterValue(TEXT("Tint")).Equals(Tint));
        TestTrue(TEXT("team signal"),Team?Glow.B>Glow.R:Glow.R>Glow.B);
        ArenaOpponent::Dress(Body,2,1-Team);
        TestFalse(TEXT("live team changed"),CastChecked<UMaterialInstanceDynamic>(Body->GetMaterial(Jacket))->K2_GetVectorParameterValue(TEXT("Tint")).Equals(Tint));
        TestTrue(TEXT("original color retained"),Swatch->K2_GetVectorParameterValue(TEXT("Tint")).Equals(Tint));
        TestTrue(TEXT("original signal retained"),Patch->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Glow));
        TestTrue(TEXT("original texture retained"),Face->K2_GetTextureParameterValue(TEXT("Fabric"))==Alt);
    }
    ArenaOpponent::Dress(Body,0,-1);
    Piece->DestroyComponent();
    Body->DestroyComponent();
    return !HasAnyErrors();
}
#endif
