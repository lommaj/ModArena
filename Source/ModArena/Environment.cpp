#include "ArenaMode.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

void AArenaState::LoadEnvironment()
{
    for(const TCHAR* S:{TEXT("concrete"),TEXT("rust"),TEXT("rock"),TEXT("gravel"),TEXT("concrete"),TEXT("corrugated"),TEXT("soil")}){
        FString Ref=FString::Printf(TEXT("/Game/Environment/Common/MI_%s"),S);
        Surfaces.Add(ConstructorHelpers::FObjectFinder<UMaterialInterface>(*Ref).Object);
    }
    for(int32 I=0;I<3;I++){
        FString Ref=FString::Printf(TEXT("/Game/Environment/Common/SM_Crag%d"),I);
        Crags.Add(ConstructorHelpers::FObjectFinder<UStaticMesh>(*Ref).Object);
    }
}

UStaticMeshComponent* AArenaState::Surface(FVector At,FVector Size,FLinearColor Tint,int32 Kind,bool Solid)
{
    if(!Surfaces.IsValidIndex(Kind) || !Surfaces[Kind]){
        UE_LOG(LogTemp,Warning,TEXT("MAPFALLBACK surface=%d at %s"),Kind,*At.ToString());
        return Panel(At,Size,Tint,0,Solid);
    }
    // Only the collision layout participates in the movement base namespace.
    // Lights, client-only dressing and dynamic effects can differ across peers.
    const FName Name=Solid?FName(*FString::Printf(TEXT("Surface_%d"),SolidSurfaceID++)):NAME_None;
    auto* Mesh=NewObject<UStaticMeshComponent>(this,Name);
    // Keep returned surfaces Movable so sloped ramps (Sunlock, Cableworks, Saltworks) accept SetWorldRotation().
    Mesh->SetMobility(EComponentMobility::Movable);
    if(Solid) Mesh->SetNetAddressable();
    Mesh->SetStaticMesh(Block);
    Mesh->SetWorldLocation(At);
    Mesh->SetWorldScale3D(Size/100.);
    Mesh->SetCollisionProfileName(Solid?TEXT("BlockAllDynamic"):TEXT("NoCollision"));
    auto* Material=bBuildingMap?
        SharedMaterial(Surfaces[Kind],Tint,-1.f,-1.f,Kind==4?1.f:-1.f):
        UMaterialInstanceDynamic::Create(Surfaces[Kind],this);
    if(!bBuildingMap){
        Material->SetVectorParameterValue(TEXT("Tint"),Tint);
        if(Kind==4) Material->SetScalarParameterValue(TEXT("Wetness"),1);
    }
    Mesh->SetMaterial(0,Material);
    Mesh->RegisterComponent();
    return Mesh;
}

UStaticMeshComponent* AArenaState::Boulder(FVector At,FVector Size,FRotator Rotation,FLinearColor Tint)
{
    auto* Rock=Crags.IsEmpty()?nullptr:Crags[RockID++%Crags.Num()].Get();
    if(bBuildingMap && Rock){
        BatchStatic(At,Size,Tint,0.f,Rotation,Rock,2);
        return nullptr;
    }
    auto* Mesh=Surface(At,Size,Tint,2,false);
    if(Rock) Mesh->SetStaticMesh(Rock);
    else UE_LOG(LogTemp,Warning,TEXT("MAPFALLBACK crag at %s"),*At.ToString());
    Mesh->SetWorldRotation(Rotation);
    return Mesh;
}


// A stylized tactical medkit case rotating above a permanent glowing floor holo-pad.
// Only the HealthItem root owns the pickup position and respawn visibility.
void AArenaState::BuildHealthItem()
{
    if(!bHasHealthItem) return;
    // Permanent grounded holographic health station pad (stays visible during respawn cooldown).
    const FVector PadPos=HealthItemPos+FVector(0,0,2);
    const bool Keg=Layout=="FacingWorlds";
    const FLinearColor PadBase(.022f,.028f,.034f);
    const FLinearColor PadRim=Keg?FLinearColor(.12f,.72f,1.f):FLinearColor(.04f,.95f,.52f);
    UStaticMesh* CylMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if(auto* Disc=Panel(PadPos,{96,96,3},PadBase,0,false)){
        if(CylMesh) Disc->SetStaticMesh(CylMesh);
        Disc->SetWorldScale3D(FVector(.96,.96,.035));
    }
    if(auto* Ring=Panel(PadPos+FVector(0,0,2.2),{82,82,1.6},PadRim,4.5f,false)){
        if(CylMesh) Ring->SetStaticMesh(CylMesh);
        Ring->SetWorldScale3D(FVector(.82,.82,.016));
    }
    if(auto* Inner=Panel(PadPos+FVector(0,0,2.6),{68,68,1.8},PadBase,0,false)){
        if(CylMesh) Inner->SetStaticMesh(CylMesh);
        Inner->SetWorldScale3D(FVector(.68,.68,.018));
    }
    if(GetNetMode()!=NM_DedicatedServer){
        auto* GlowLight=NewObject<UPointLightComponent>(this);
        GlowLight->SetMobility(EComponentMobility::Movable);
        GlowLight->SetWorldLocation(HealthItemPos+FVector(0,0,46));
        GlowLight->SetLightColor(Keg?PadRim:FLinearColor(.08f,1.f,.56f));
        GlowLight->SetIntensityUnits(ELightUnits::Candelas);
        GlowLight->SetIntensity(18.f);
        GlowLight->SetAttenuationRadius(280.f);
        GlowLight->SetCastShadows(false);
        GlowLight->RegisterComponent();
    }

    // Stylized PBR tactical medkit floating and rotating at Center(HealthItemPos + Z50).
    TGuardValue<bool> DynamicItem(bBuildingMap,false);
    const FVector Center=HealthItemPos+FVector(0,0,50);
    const TCHAR* MedkitPath=TEXT("/Game/Pickups/Roster/SM_Pickup_Medkit");
    if(UStaticMesh* Authored=FPackageName::DoesPackageExist(MedkitPath)?LoadObject<UStaticMesh>(nullptr,MedkitPath):nullptr){
        HealthItem=NewObject<UStaticMeshComponent>(this);
        HealthItem->SetMobility(EComponentMobility::Movable);
        HealthItem->SetStaticMesh(Authored);
        HealthItem->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HealthItem->SetGenerateOverlapEvents(false);
        HealthItem->SetCanEverAffectNavigation(false);
        HealthItem->SetCastShadow(false);
        HealthItem->SetWorldLocation(Center);
        HealthItem->SetWorldScale3D(FVector(Keg?1.4f:1.05f));
        HealthItem->RegisterComponent();
        return;
    }
    const FLinearColor Shell(.74f,.80f,.84f), DarkFrame(.028f,.038f,.046f), MedGreen(.03f,.98f,.50f), Clasp(.36f,.42f,.48f);
    HealthItem=Panel(Center+FVector(0,0,15),FVector(52,26,34),Shell,0,false);
    auto Trim=[&](FVector Offset,FVector Size,FLinearColor Color,float Glow=0,FRotator Rot=FRotator::ZeroRotator){
        auto* Child=Panel(Center+Offset,Size,Color,Glow,false);
        if(!Rot.IsZero()) Child->SetWorldRotation(Rot);
        Child->AttachToComponent(HealthItem,FAttachmentTransformRules::KeepWorldTransform);
    };
    // Dark recessed bumper caps top/bottom + armored vertical corner guards
    for(double S:{-1.,1.}){
        Trim({0,0,17.5*S},{54,28,4.2},DarkFrame);
        Trim({26.5*S,0,0},{3.6,28.5,32},DarkFrame);
        // Glowing emerald status strips along the side ribs
        Trim({28.2*S,0,0},{1.2,10,18},MedGreen,4.5f);
        // Brushed metallic lid latches
        Trim({14*S,13.5,11},{6,2.2,5.5},Clasp);
        Trim({14*S,-13.5,11},{6,2.2,5.5},Clasp);
        // Recessed dark badge plate + crisp glowing emerald medical cross on front & back
        Trim({0,13.4*S,0},{28,1.6,22},DarkFrame);
        Trim({0,14.3*S,0},{18,1.4,6.2},MedGreen,5.2f);
        Trim({0,14.3*S,0},{6.2,1.4,18},MedGreen,5.2f);
        // Angled handle pillars
        Trim({11*S,0,22.5},{4.2,6.5,7.5},DarkFrame);
    }
    // Top carry bar + glowing central status indicator
    Trim({0,0,26.2},{26.5,6.8,3.6},DarkFrame);
    Trim({0,0,20.1},{16,8,1.4},MedGreen,4.0f);
}
