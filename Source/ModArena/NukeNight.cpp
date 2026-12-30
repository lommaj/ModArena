#include "Skyline.h"
#include "ArenaMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UObjectIterator.h"

// Nuke at night: the salvagers run one reactor loop. Warm lamps upstairs, cold tubes downstairs,
// floodlight masts over the yard. Light only: the solid layout is not touched here.
namespace Skyline
{
static const FName NightTag(TEXT("NukeNight"));
static const FName NightKeyTag(TEXT("NukeNightKey"));      // lamps with real shadows
struct FNukeLamp { float X,Y,Z,R,G,B,Candela,Radius,Key,TX,TY,TZ,Cone; };
static const FNukeLamp NukeLamps[]={
#include "NukeLights.inl"
};

// A value a test run can change from the command line, for example -NLSky=.6
static float NightDial(const TCHAR* Name,float Value)
{
    FParse::Value(FCommandLine::Get(),Name,Value);
    return Value;
}
static bool NightOn() { return NightDial(TEXT("NukeNight="),1.f)>.5f; }

// Shadowed lamps are cheap with virtual shadow maps and slow without them, so they follow that setting.
// Competitive graphics have no bounced light: they get a stronger plain fill, so dark corners never hide a player.
// Without bounce light the raw night sky would paint all bare metal bright blue, so there it is warmer.
static void SetNightSky(USkyLightComponent& Sky,bool Bounced)
{
    Sky.SetLightColor(Bounced?FLinearColor(.92f,.97f,1.f):FLinearColor(1.f,.80f,.50f));
    Sky.SetIntensity(Bounced?NightDial(TEXT("NLSky="),4.f):NightDial(TEXT("NLSkyC="),8.5f));
}
static void FollowNight()
{
    static const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
    static const auto* Bounce=IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
    static int32 Last=-1;
    const int32 Now=(Method && Method->GetInt()?1:0)|(Bounce && Bounce->GetInt()?2:0);
    if(Now==Last) return;
    Last=Now;
    for(TObjectIterator<ULocalLightComponent> It;It;++It) if(It->ComponentHasTag(NightKeyTag)) It->SetCastShadows((Now&1)!=0);
    for(TObjectIterator<USkyLightComponent> It;It;++It) if(It->ComponentHasTag(NightTag)) SetNightSky(**It,(Now&2)!=0);
}
static FAutoConsoleVariableSink NightSink(FConsoleCommandDelegate::CreateStatic(&FollowNight));

bool HasNukeNight(const AActor& S)
{
    for(const auto* C:S.GetComponents()) if(C && C->ComponentHasTag(NightTag)) return true;
    return false;
}

float NukeNightFill() { return NightDial(TEXT("NLFill="),.12f); }

// The drawn building, one mesh per part. Drawing only: the approved solids keep all collision.
// Every mesh is checked before any is placed. If one is missing, the plain blocks stay, so nobody meets a wall that is not drawn.
static bool PlaceNukeArt(AArenaState& S)
{
    if(NightDial(TEXT("NukeArt="),1.f)<.5f) return false;
    TArray<UStaticMesh*> Parts;
    for(const TCHAR* Name:{TEXT("NukeShell"),TEXT("NukeUp"),TEXT("NukeLow"),TEXT("NukeSiteA"),TEXT("NukeSiteB"),TEXT("NukeFar")}){
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/SM_SC_"))+Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
        bool Ready=Mesh && Mesh->GetStaticMaterials().Num()>0;
        if(Ready) for(const auto& Slot:Mesh->GetStaticMaterials()) Ready&=Slot.MaterialInterface!=nullptr;
        if(!Ready){
            UE_LOG(LogTemp,Warning,TEXT("Nuke art %s is missing or incomplete; using plain blocks"),Name);
            return false;
        }
        Parts.Add(Mesh);
    }
    // The drawing has its own ladders, site rings and boards.
    TInlineComponentArray<UStaticMeshComponent*> Shapes(&S);
    for(auto* C:Shapes) if(C->GetStaticMesh() && C->GetStaticMesh()->GetName()==TEXT("SM_Panel")){
        C->SetHiddenInGame(true);
        C->SetCastShadow(false);
        C->SetAffectDistanceFieldLighting(false);
    }
    TInlineComponentArray<UTextRenderComponent*> Words(&S);
    for(auto* C:Words) C->SetHiddenInGame(true);
    for(auto* Mesh:Parts){
        auto* C=NewObject<UStaticMeshComponent>(&S);
        C->ComponentTags.Add(TEXT("SkylineArt"));
        C->ComponentTags.Add(TEXT("NukeArt"));
        C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(Mesh);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetAffectDistanceFieldLighting(false);
        if(Mesh->GetName().EndsWith(TEXT("NukeFar"))){      // sky, cooling tower, masts: only a backdrop
            C->SetCastShadow(false);
            C->SetVisibleInRayTracing(false);
        }
        C->RegisterComponent();
    }
    return true;
}

void DressNukeNight(AArenaState& S)
{
    PlaceNukeArt(S);
    if(!NightOn()) return;
    TInlineComponentArray<UPointLightComponent*> Old(&S);
    for(auto* L:Old) L->DestroyComponent();
    const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
    const auto* Bounce=IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
    const bool Shade=Method && Method->GetInt()!=0;
    const float Power=NightDial(TEXT("NLLamp="),1.f),Reach=NightDial(TEXT("NLReach="),1.f);
    const int32 KeyMask=int32(NightDial(TEXT("NLKeys="),255.f)+.5f);      // which key lamps cast shadows, one bit each
    int32 KeyNo=0;
    for(const auto& P:NukeLamps){
        UPointLightComponent* L=nullptr;
        if(P.Cone>0.f){
            auto* Spot=NewObject<USpotLightComponent>(&S);
            Spot->SetInnerConeAngle(P.Cone*.55f);
            Spot->SetOuterConeAngle(P.Cone);
            L=Spot;
        }else L=NewObject<UPointLightComponent>(&S);
        L->ComponentTags.Add(NightTag);
        L->SetMobility(EComponentMobility::Movable);
        const FVector At(P.X,P.Y,P.Z);
        L->SetWorldLocationAndRotation(At,P.Cone>0.f?(FVector(P.TX,P.TY,P.TZ)-At).Rotation():FRotator::ZeroRotator);
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetLightColor(FLinearColor(P.R,P.G,P.B));
        L->SetIntensity(P.Candela*Power);
        L->SetAttenuationRadius(P.Radius*Reach);
        L->SetSourceRadius(P.Key>.5f?0.f:14.f);      // one shadow sample per pixel for key lamps
        L->SetVolumetricScatteringIntensity(0.f);
        L->SetSpecularScale(.35f);
        L->bAffectTranslucentLighting=false;
        L->SetCastShadows(false);
        if(P.Radius<300.f){      // a lamp in a recess: from far away it cannot be told from the lit things in it
            L->MaxDrawDistance=2200.f;
            L->MaxDistanceFadeRange=600.f;
        }
        if(P.Key>.5f && (KeyMask>>KeyNo++&1)){
            L->ComponentTags.Add(NightKeyTag);
            L->SetCastShadows(Shade);
        }
        L->RegisterComponent();
    }

    // Moon and a dark blue sky.
    TInlineComponentArray<UDirectionalLightComponent*> Suns(&S);
    for(auto* Sun:Suns) if(Sun->IsUsedAsAtmosphereSunLight()){
        Sun->SetWorldRotation(FRotator(-48,-118,0));
        Sun->SetLightColor(FLinearColor(.52f,.68f,1.f));
        Sun->SetIntensity(NightDial(TEXT("NLMoon="),.8f));
        Sun->SetLightSourceAngle(.5f);
    }
    if(auto* Air=S.FindComponentByClass<USkyAtmosphereComponent>())
        Air->SetSkyLuminanceFactor(FLinearColor(.36f,.47f,.76f));
    if(auto* Fill=S.FindComponentByClass<USkyLightComponent>()){
        Fill->ComponentTags.Add(NightTag);
        Fill->SetMinOcclusion(.5f);
        SetNightSky(*Fill,Bounce && Bounce->GetInt()!=0);
    }
    if(auto* Haze=S.FindComponentByClass<UExponentialHeightFogComponent>()){
        Haze->SetFogDensity(.012f);
        Haze->SetFogHeightFalloff(.05f);
        Haze->SetStartDistance(2600);
        Haze->SetFogMaxOpacity(.8f);
        Haze->SetFogInscatteringColor(FLinearColor(.020f,.032f,.060f));
    }
    if(UWorld* W=S.GetWorld()) if(auto* Look=W->SpawnActor<APostProcessVolume>()){
        Look->bUnbound=true;
        auto& PP=Look->Settings;
        PP.bOverride_AutoExposureBias=true;
        PP.AutoExposureBias=NightDial(TEXT("NLExposure="),1.f);
        PP.bOverride_LocalExposureHighlightContrastScale=true;
        PP.LocalExposureHighlightContrastScale=NightDial(TEXT("NLHigh="),.65f);
        PP.bOverride_LocalExposureShadowContrastScale=true;
        PP.LocalExposureShadowContrastScale=NightDial(TEXT("NLShade="),.80f);
        PP.bOverride_BloomIntensity=true;
        PP.BloomIntensity=.35f;
        // Rough walls and rusty tin hardly mirror anything: leaving traced reflections out buys half a millisecond.
        if(NightDial(TEXT("NLMirror="),0.f)<.5f){
            PP.bOverride_ReflectionMethod=true;
            PP.ReflectionMethod=EReflectionMethod::None;
        }
        PP.bOverride_LumenFinalGatherQuality=true;
        PP.LumenFinalGatherQuality=NightDial(TEXT("NLGather="),.5f);
        PP.bOverride_VignetteIntensity=true;
        PP.VignetteIntensity=.15f;
    }
}
}
