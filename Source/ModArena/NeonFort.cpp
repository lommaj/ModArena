#include "Skyline.h"
#include "ArenaMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

// Night-city finish for 2Fort. The solid layout is untouched: every mesh here
// is drawn only, and each one follows the surveyed blocks it covers.
namespace Skyline
{
static UStaticMeshComponent* Layer(AArenaState& S,const TCHAR* Name)
{
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/SM_SC_"))+Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if(!Mesh) return nullptr;
    auto* C=NewObject<UStaticMeshComponent>(&S);
    C->ComponentTags.Add(TEXT("SkylineArt"));
    C->ComponentTags.Add(TEXT("NeonFort"));
    C->SetMobility(EComponentMobility::Static);
    C->SetStaticMesh(Mesh);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->RegisterComponent();
    return C;
}

static void Glow(AArenaState& S,FVector At,FLinearColor Color,float Candela,float Radius,bool Shadow=false,float Fog=0.f)
{
    auto* L=NewObject<UPointLightComponent>(&S);
    L->ComponentTags.Add(TEXT("NeonFort"));
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    L->SetIntensityUnits(ELightUnits::Candelas);
    L->SetLightColor(Color);
    L->SetIntensity(Candela);
    L->SetSourceRadius(24.f);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(Shadow);
    L->SetVolumetricScatteringIntensity(Fog);
    // These sit close to wet surfaces. Keep their own reflection soft.
    L->SetSpecularScale(.03f);
    L->RegisterComponent();
}

static void Beam(AArenaState& S,FVector At,FVector Target,FLinearColor Color,float Candela,float Radius,float Cone,bool Shadow=true)
{
    auto* L=NewObject<USpotLightComponent>(&S);
    L->ComponentTags.Add(TEXT("NeonFort"));
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocationAndRotation(At,(Target-At).Rotation());
    L->SetIntensityUnits(ELightUnits::Candelas);
    L->SetLightColor(Color);
    L->SetIntensity(Candela);
    L->SetInnerConeAngle(Cone*.45f);
    L->SetOuterConeAngle(Cone);
    L->SetSourceRadius(18.f);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(Shadow);
    L->SetVolumetricScatteringIntensity(Shadow?1.2f:0.f);
    L->SetSpecularScale(.3f);
    L->RegisterComponent();
}

// The shell draws the solids; these pieces finish them. If any is missing, use
// the plain blocks for the whole map instead of a half dressed one.
bool NeonFortReady()
{
    for(const TCHAR* Name:{TEXT("2Fort"),TEXT("NeonFort"),TEXT("NeonCity")}){
        const auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/SM_SC_"))+Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
        bool Ready=Mesh && Mesh->GetStaticMaterials().Num()>0;
        if(Ready) for(const auto& Slot:Mesh->GetStaticMaterials()) Ready&=Slot.MaterialInterface!=nullptr;
        if(!Ready){
            UE_LOG(LogTemp,Warning,TEXT("2Fort art %s is missing or incomplete; using plain blocks"),Name);
            return false;
        }
    }
    return true;
}

// The shared finish adds two shadowless daylight fills after this one runs.
// At night they only need to keep unlit faces from going black.
float NeonFortFill(const AArenaState& S,float Day)
{
    TInlineComponentArray<UStaticMeshComponent*> Meshes(&S);
    for(const auto* M:Meshes) if(M->ComponentHasTag(TEXT("NeonFort"))) return Day*.2f;
    return Day;
}

void DressNeonFort(AArenaState& S)
{
    auto* Fort=Layer(S,TEXT("NeonFort"));
    if(!Fort) return;
    auto* City=Layer(S,TEXT("NeonCity"));
    if(City){
        City->SetCastShadow(false);
        City->SetAffectDistanceFieldLighting(false);
        // Kilometres away: drawn, and mirrored where it is on screen, but not traced.
        City->SetVisibleInRayTracing(false);
        City->SetAffectDynamicIndirectLighting(false);
    }
    if(auto* Rain=Layer(S,TEXT("NeonRain"))){
        Rain->SetCastShadow(false);
        Rain->SetVisibleInRayTracing(false);
        Rain->SetAffectDistanceFieldLighting(false);
    }

    // Night: a faint cold key, with the city's own haze taking over the sky.
    TInlineComponentArray<UDirectionalLightComponent*> Keys(&S);
    for(auto* Key:Keys){
        if(Key->IsUsedAsAtmosphereSunLight()){
            Key->SetWorldRotation(FRotator(-38,52,0));
            Key->SetLightColor(FLinearColor(.50f,.66f,1.f));
            Key->SetIntensity(.55f);
        }else Key->SetIntensity(Key->Intensity*.05f);
    }
    if(auto* Fill=S.FindComponentByClass<USkyLightComponent>()) Fill->SetIntensity(3.4f);
    if(auto* Haze=S.FindComponentByClass<UExponentialHeightFogComponent>()){
        Haze->SetWorldLocation(FVector(0,0,300));
        Haze->SetFogDensity(.042f);
        Haze->SetFogHeightFalloff(.022f);
        Haze->SetStartDistance(900);
        Haze->SetFogMaxOpacity(1.f);
        Haze->SetFogInscatteringColor(FLinearColor(.105f,.092f,.112f));
        Haze->SetVolumetricFog(true);
        Haze->SetVolumetricFogScatteringDistribution(.3f);
        Haze->SetVolumetricFogExtinctionScale(.5f);
    }
    // The older washes and vault fans belong to the finish this one replaces.
    TInlineComponentArray<UPointLightComponent*> Old(&S);
    for(auto* L:Old) if(!L->ComponentHasTag(TEXT("NeonFort"))) L->DestroyComponent();
    TInlineComponentArray<UStaticMeshComponent*> Meshes(&S);
    for(auto* M:Meshes) if(M->GetStaticMesh() && M->GetStaticMesh()->GetName()==TEXT("SM_SC_FortFan")) M->SetHiddenInGame(true);

    const FLinearColor Sodium(1.f,.52f,.20f),Lamp(1.f,.68f,.40f),Teal(.20f,.95f,.76f),Violet(.62f,.30f,1.f),Plain(1.f,.92f,.82f);
    // Street frontage over the water. Warm shop light, one accent per side.
    for(int32 I=0;I<4;++I) for(double K:{-1.,1.}){
        const double X=-1170+I*780;
        Glow(S,{X,K*1430,520},Sodium,150,980,false,.6f);
        if((I+(K>0))%2==0) Glow(S,{X+330,K*1440,930},I==1?Teal:Violet,80,760);
    }
    // Four street lamps cross the bridge so nobody stands on it unlit. The
    // middle pair draws the shadows; the outer pair only fills.
    for(int32 I=0;I<4;++I){
        const double X=-1140+I*760,K=I%2?1.:-1.;
        Beam(S,{X,K*1540,1230},{X,0,360},FLinearColor(1.f,.80f,.58f),4200,2300,31,I==1 || I==2);
    }
    Glow(S,{0,0,250},Teal,45,760);
    for(double D:{-1.,1.}){
        // Red is lit warm and blue cold. Light on people stays near white.
        const bool Red=D<0;
        const FLinearColor Team=Red?FLinearColor(1.f,.16f,.045f):FLinearColor(.10f,.32f,1.f);
        const FLinearColor Pale=Red?FLinearColor(1.f,.66f,.44f):FLinearColor(.55f,.84f,1.f);
        const FLinearColor Room=Red?FLinearColor(1.f,.84f,.68f):FLinearColor(.82f,.92f,1.f);
        for(double K:{-1.,1.}){
            Beam(S,{D*1610,K*430,1210},{D*2120,K*60,600},Team,2900,1300,40,false);
            Glow(S,{D*2060,K*880,700},Lamp,130,700);
            Glow(S,{D*2030,K*1386,1080},Team,110,700);
            Glow(S,{D*2560,K*860,1150},Lamp,95,820);
            Glow(S,{D*1960,K*880,335},Teal,42,700);
            // Dry landing over the pool steps, then the lower hall.
            // The landing is at eye height for a lamp, so the light comes from over
            // the two slopes, where heads are lower. The one above it only fills.
            Glow(S,{D*2445,K*880,412},Lamp,5,420);
            for(double X:{2190.,2790.}) Glow(S,{D*X,K*880,394},Lamp,24,560,false,.1f);
            Glow(S,{D*1790,K*330,820},Plain,85,900,false,0.f);
            // Lobby, vault ramps, lift hall and the rooms below.
            Glow(S,{D*2380,K*880,745},Room,130,760,false,0.f);
            Glow(S,{D*3110,K*520,735},Room,150,860,false,.2f);
            Glow(S,{D*2640,K*1386,720},Lamp,110,700);
            Glow(S,{D*3560,K*825,700},Room,120,700,false,0.f);
            Glow(S,{D*4120,K*825,520},Room,130,760);
            Glow(S,{D*2990,K*760,330},Room,120,760,false,.2f);
            Glow(S,{D*3260,K*250,330},Lamp,90,640);
            // Upper ramps, gallery and spawn room.
            Glow(S,{D*3760,K*1386,1150},Room,130,820,false,0.f);
            Glow(S,{D*3240,K*1000,1150},Room,140,820,false,.2f);
            Glow(S,{D*4040,K*820,1150},Room,120,800,false,0.f);
            Glow(S,{D*4800,K*1250,1150},Room,130,860,false,0.f);
            Glow(S,{D*5090,K*500,1150},Room,140,860);
            // Vault: the lit wall behind, plain light on whoever is in front.
            for(double Y:{300.,880.}) Glow(S,{D*5400,K*Y,190},Team,46,800);
            Glow(S,{D*4640,K*760,320},Pale,60,760);
            Beam(S,{D*4640,K*420,400},{D*5060,0,185},Plain,1700,900,24,false);
            Glow(S,{D*4760,K*400,320},Plain,230,860,K>0,0.f);
            Glow(S,{D*5200,K*560,310},Plain,230,860,false,0.f);
        }
        Beam(S,{D*5060,0,408},{D*5060,0,0},FLinearColor(1.f,.93f,.84f),900,620,40);
        Glow(S,{D*2500,0,1190},Team,95,760);
        Glow(S,{D*3230,0,1150},Room,120,800,false,0.f);
        Glow(S,{D*4200,0,1150},Lamp,130,760,false,.3f);
        Glow(S,{D*3560,0,640},Room,120,760,false,.2f);
        Glow(S,{D*4210,0,300},Lamp,110,640,false,.3f);
    }
    if(auto* W=S.GetWorld()){
        FActorSpawnParameters Params;
        Params.ObjectFlags|=RF_Transient;
        if(auto* Volume=W->SpawnActor<APostProcessVolume>(Params)){
            Volume->bUnbound=true;
            auto& P=Volume->Settings;
            // The player camera already fixes the exposure range and bloom.
            P.bOverride_AutoExposureBias=true;
            P.AutoExposureBias=.55f;
            // Wet floors and water mirror the street; stained walls do not need it.
            P.bOverride_LumenMaxRoughnessToTraceReflections=true;
            P.LumenMaxRoughnessToTraceReflections=.24f;
        }
    }
}
}
