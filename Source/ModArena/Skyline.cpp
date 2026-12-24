#include "Skyline.h"
#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"

namespace Skyline
{
static UStaticMeshComponent* Place(AArenaState& S,FString Name,FVector At,double Yaw,double Scale=1.)
{
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Foundry/Skyline/SM_SC_")+Name));
    if(!Mesh) return nullptr;
    auto* C=NewObject<UStaticMeshComponent>(&S);
    C->ComponentTags.Add(TEXT("SkylineArt"));
    C->SetMobility(EComponentMobility::Static);
    C->SetStaticMesh(Mesh);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->SetWorldTransform(FTransform(FRotator(0,Yaw,0),At,FVector(Scale)));
    if(Name==TEXT("Horizon")){
        C->SetCastShadow(false);
        C->SetVisibleInRayTracing(false);
        C->SetAffectDistanceFieldLighting(false);
    }
    C->RegisterComponent();
    return C;
}
void LaunchPad(AArenaState& S,FVector At,FVector Target,float Radius,FLinearColor Color)
{
    if(S.GetNetMode()==NM_DedicatedServer) return;
    if(auto* C=Place(S,TEXT("Launch"),At,(Target-At).Rotation().Yaw,Radius/100.)){
        for(int32 I=0;I<C->GetNumMaterials();++I){
            if(C->GetMaterialSlotNames()[I].ToString().Contains(TEXT("Signal"))){
                if(auto* D=C->CreateDynamicMaterialInstance(I)) D->SetVectorParameterValue(TEXT("Tint"),Color);
            }
        }
    }
}
static void Wash(AArenaState& S,FVector At,FLinearColor Color,float Intensity,float Radius)
{
    auto* L=NewObject<UPointLightComponent>(&S);
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    L->SetIntensityUnits(ELightUnits::Candelas);
    L->SetLightColor(Color);
    L->SetIntensity(Intensity);
    L->SetSourceRadius(58.f);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(false);
    L->RegisterComponent();
}

void Dress(AArenaState& S)
{
    if(S.GetNetMode()==NM_DedicatedServer) return;
    const FString& Map=S.Layout;
    static const TMap<FString,float> Horizons={
        {TEXT("LongestYard"),81.f},{TEXT("SpaceCTF"),-110.f},{TEXT("FacingWorlds"),24.f},
        {TEXT("Morpheus"),116.f},{TEXT("Orbital"),-32.f}};
    static const TSet<FString> Ground={
        TEXT("DustII"),TEXT("Inferno"),TEXT("Nuke"),TEXT("Office"),
        TEXT("2Fort"),TEXT("Well"),TEXT("Badlands"),TEXT("Dustbowl")};
    const auto* Yaw=Horizons.Find(Map);
    const bool Church=Map==TEXT("CampingGrounds");
    const bool Indoor=Church || Map==TEXT("Deck16");
    if(!Yaw && !Indoor && !Ground.Contains(Map)) return;
    if(Map!=TEXT("Orbital")) Place(S,Map,FVector::ZeroVector,0);
    if(Yaw){
        if(auto* Dome=Place(S,TEXT("Horizon"),FVector::ZeroVector,*Yaw)){
            if(auto* Sky=Dome->CreateDynamicMaterialInstance(0)){
                const auto Axis=FRotator(0,*Yaw,0).Vector();
                Sky->SetVectorParameterValue(TEXT("Azimuth"),FLinearColor(Axis.X,Axis.Y,0.f));
            }
        }
        // A low, warm rim from the disk complements the shadowed blue key.
        auto* Rim=NewObject<UDirectionalLightComponent>(&S);
        Rim->SetMobility(EComponentMobility::Movable);
        Rim->SetWorldRotation(FRotator(-17,*Yaw+180,0));
        Rim->SetCastShadows(false);
        Rim->SetLightColor(FLinearColor(1.f,.61f,.36f));
        Rim->SetIntensity(3.6f);
        Rim->RegisterComponent();
    }
    // Keep the routes legible when the competitive renderer disables indirect lighting.
    // No extra shadow maps. The existing directional sun stays the key outdoors.
    auto* Fill=NewObject<UDirectionalLightComponent>(&S);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetWorldRotation(FRotator(-57,-128,0));
    Fill->SetCastShadows(false);
    Fill->SetLightColor(FLinearColor(.65f,.81f,1.f));
    Fill->SetIntensity(Indoor?3.8f:Yaw?3.1f:2.35f);
    Fill->RegisterComponent();
    if(Indoor || Map==TEXT("Office") || Map==TEXT("Nuke") || Map==TEXT("Inferno") || Map==TEXT("DustII")){
        // Lift the unlit faces of the walls and the undersides of the catwalks.
        auto* Bounce=NewObject<UDirectionalLightComponent>(&S);
        Bounce->SetMobility(EComponentMobility::Movable);
        Bounce->SetWorldRotation(FRotator(36,42,0));
        Bounce->SetCastShadows(false);
        Bounce->SetLightColor(Church || Map==TEXT("Inferno") || Map==TEXT("DustII")?
            FLinearColor(1.f,.76f,.54f):FLinearColor(.72f,.87f,1.f));
        Bounce->SetIntensity(Indoor?2.45f:1.8f);
        Bounce->RegisterComponent();
    }
    if(Indoor){
        const FLinearColor Gold(1.f,.58f,.27f),Blue(.34f,.73f,1.f);
        for(double X:{-1.,1.}) for(double Y:{-1.,1.}){
            Wash(S,{X*918,Y*757,Church?684.:760.},(Church?X:Y)>0?Gold:Blue,390,1460);
            Wash(S,{X*1100,Y*646,122},Church?FLinearColor(.98f,.73f,.48f):Blue,39,785);
        }
        Wash(S,{0,0,Church?795.:861.},Church?FLinearColor(1,.87f,.66f):FLinearColor(.74f,.91f,1),385,1850);
    }
}
}
