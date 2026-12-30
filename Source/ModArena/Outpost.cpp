#include "Skyline.h"
#include "ArenaMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Desert salvage outpost: the whole of Dust II, one mesh per area.
// Drawing only. The solid layout, spawns and sites are not touched here.
namespace Skyline
{
static const FName OutpostTag(TEXT("Outpost"));
struct FOutpostLamp { float X,Y,Z,R,G,B,Candela,Radius,Shadow,Fog,TX,TY,TZ,Cone; };
static const FOutpostLamp OutpostLamps[]={
#include "OutpostLights.inl"
};

static UStaticMesh* OutpostMesh(const TCHAR* Name)
{
    return LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/SM_SC_"))+Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
}

// The shared finish adds two shadowless daylight fills. Here they only need to
// keep shaded walls from going black when bounced light is off.
float OutpostFill(const AActor& S,float Day)
{
    return HasNukeNight(S)?Day*NukeNightFill():HasDesert(S)?Day*DesertFill():HasOutpost(S)?Day*.24f:Day;
}

bool HasOutpost(const AActor& S)
{
    for(const auto* C:S.GetComponents()) if(C && C->ComponentHasTag(OutpostTag)) return true;
    return false;
}

// Check every mesh before placing any. If one is missing, the plain blocks stay
// for the whole map, so nobody meets a wall that is not drawn.
bool DressOutpost(AArenaState& S)
{
    static const TCHAR* Names[]={TEXT("Outpost"),TEXT("OutpostShop"),TEXT("OutpostSky"),TEXT("OutpostT"),TEXT("OutpostOUT"),TEXT("OutpostDOORS"),
        TEXT("OutpostLONG"),TEXT("OutpostA"),TEXT("OutpostMID"),TEXT("OutpostCT"),TEXT("OutpostLOW"),TEXT("OutpostFar")};
    for(const TCHAR* Name:Names){
        const auto* Mesh=OutpostMesh(Name);
        bool Ready=Mesh && Mesh->GetStaticMaterials().Num()>0;
        if(Ready) for(const auto& Slot:Mesh->GetStaticMaterials()) Ready&=Slot.MaterialInterface!=nullptr;
        if(!Ready){
            UE_LOG(LogTemp,Warning,TEXT("Dust II art %s is missing or incomplete; using plain blocks"),Name);
            return false;
        }
    }
    for(const TCHAR* Name:Names){
        auto* C=NewObject<UStaticMeshComponent>(&S);
        C->ComponentTags.Add(TEXT("SkylineArt"));
        C->ComponentTags.Add(OutpostTag);
        C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(OutpostMesh(Name));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    }

    // Smoke drifting far beyond the walls. It is out of reach and optional.
    if(auto* Air=OutpostMesh(TEXT("OutpostAir"))){
        auto* C=NewObject<UStaticMeshComponent>(&S);
        C->ComponentTags.Add(OutpostTag);
        C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(Air);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(false);
        C->SetVisibleInRayTracing(false);
        C->SetAffectDistanceFieldLighting(false);
        C->RegisterComponent();
    }

    TInlineComponentArray<UPointLightComponent*> Old(&S);
    for(auto* L:Old) L->DestroyComponent();
    for(const auto& P:OutpostLamps){
        auto* L=NewObject<UPointLightComponent>(&S);
        L->ComponentTags.Add(OutpostTag);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(FVector(P.X,P.Y,P.Z));
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetLightColor(FLinearColor(P.R,P.G,P.B));
        L->SetIntensity(P.Candela);
        L->SetAttenuationRadius(P.Radius);
        L->SetSourceRadius(14.f);
        L->SetCastShadows(P.Shadow>0.f);
        L->SetVolumetricScatteringIntensity(P.Fog);
        L->SetSpecularScale(.35f);
        L->RegisterComponent();
    }

    // Lower, dustier afternoon sun.
    TInlineComponentArray<UDirectionalLightComponent*> Suns(&S);
    for(auto* Sun:Suns) if(Sun->IsUsedAsAtmosphereSunLight()){
        Sun->SetWorldRotation(FRotator(-37,-31,0));
        Sun->SetLightColor(FLinearColor(1.f,.80f,.57f));
    }
    if(auto* Air=S.FindComponentByClass<USkyAtmosphereComponent>()){
        Air->SetMieScatteringScale(.014f);
        Air->SetSkyLuminanceFactor(FLinearColor(2.1f,1.66f,1.16f));
    }
    if(auto* Fill=S.FindComponentByClass<USkyLightComponent>()){
        // With bounced light off, the engine guesses sky shadows from coarse shapes
        // and paints dark blobs on large walls. Keep that guess gentle.
        Fill->SetMinOcclusion(.72f);
        Fill->SetIntensity(2.2f);
        Fill->SetLightColor(FLinearColor(1.f,.90f,.76f));
    }
    if(auto* Haze=S.FindComponentByClass<UExponentialHeightFogComponent>()){
        Haze->SetFogDensity(.034f);
        Haze->SetFogHeightFalloff(.05f);
        Haze->SetStartDistance(4200);
        Haze->SetFogInscatteringColor(FLinearColor(.80f,.60f,.38f));
        Haze->SetFogMaxOpacity(.80f);
    }
    return true;
}
}

