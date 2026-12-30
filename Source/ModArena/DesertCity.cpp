#include "Skyline.h"
#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UObjectIterator.h"

// Inferno as a desert city: plastered streets between red cliffs.
// Drawing only. The solid layout, spawns and sites are not touched here.
namespace Skyline
{
static const FName DesertTag(TEXT("DesertCity"));
struct FDesertLamp { float X,Y,Z,R,G,B,Candela,Radius,Shadow,Fog,TX,TY,TZ,Cone; };
static const FDesertLamp DesertLamps[]={
#include "DesertLights.inl"
};

// Realism test: -DesertReal=N. 1 = baked surfaces in mid, 2 = new light, 4 = lamps in mid cast shadows. 8 = round 2 shapes and surfaces, 16 = round 2 light, 32 = shadows on the chosen lamps only. Nothing given = all. 7 = round 1.
static int32 RealBits()
{
    static const int32 Bits=[]{ int32 B=63; FParse::Value(FCommandLine::Get(),TEXT("DesertReal="),B); return B; }();
    return Bits;
}

// A value that a test run can change from the command line, for example -DLSky=1.4
static float Dial(const TCHAR* Name,float Value)
{
    FParse::Value(FCommandLine::Get(),Name,Value);
    return Value;
}

float DesertFill() { return (RealBits()&2)?Dial(TEXT("DLFill="),.08f):.24f; }

// Lamps with real shadows are cheap with virtual shadow maps and very slow without them, so they follow that setting.
static const FName ShadeTag(TEXT("DesertShade"));
static const FName SmallTag(TEXT("DesertSmall"));   // the little lamps inside the stalls, new in round 2
static void FollowShadowMethod()
{
    static const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
    static int32 Last=-1;
    const int32 Now=Method?Method->GetInt():0;
    if(Now==Last) return;
    Last=Now;
    for(TObjectIterator<UPointLightComponent> It;It;++It)
        if(It->ComponentHasTag(ShadeTag)) It->SetCastShadows(Now!=0);
}
static FAutoConsoleVariableSink ShadowMethodSink(FConsoleCommandDelegate::CreateStatic(&FollowShadowMethod));

// Round 2 daylight. Competitive graphics have no bounced light, so they get a weaker sky and more contrast: dark players stay as easy to see.
// The new pieces hold many tiny triangles. Competitive graphics draw them a little coarser on this map only;
// the engine's own values come back with quality graphics and with the next world.
static TMap<TWeakObjectPtr<UPointLightComponent>,float> LampReach;
static void FastDetail(bool On)
{
    static bool Active=false;
    static float Edge=1.f,Hard=32.f;
    static auto* EdgeVar=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite.MaxPixelsPerEdge"));
    static auto* HardVar=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite.MinPixelsPerEdgeHW"));
    if(On==Active || !EdgeVar || !HardVar) return;
    if(On){ Edge=EdgeVar->GetFloat(); Hard=HardVar->GetFloat(); }
    Active=On;
    EdgeVar->SetWithCurrentPriority(On?Dial(TEXT("DLEdgeC="),2.f):Edge);
    HardVar->SetWithCurrentPriority(On?Dial(TEXT("DLHardC="),16.f):Hard);
}
static void Round2Light()
{
    static const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
    const bool Plain=Method && Method->GetInt()==0;
    for(TObjectIterator<USkyLightComponent> It;It;++It) if(It->ComponentHasTag(ShadeTag))
        It->SetIntensity(Plain?Dial(TEXT("DLSkyC="),3.4f):Dial(TEXT("DLSky2="),4.7f));
    bool Live=false;
    for(auto It=LampReach.CreateIterator();It;++It){
        auto* L=It.Key().Get();
        if(!L){ It.RemoveCurrent(); continue; }
        Live=true;
        L->SetAttenuationRadius(It.Value()*(Plain?Dial(TEXT("DLReachC="),.75f):1.f));
    }
    FastDetail(Live && Plain);
    // Competitive graphics leave the little stall lamps out: speed comes first there.
    for(TObjectIterator<UPointLightComponent> It;It;++It) if(It->ComponentHasTag(SmallTag)) It->SetVisibility(!Plain || Dial(TEXT("DLSmallC="),0.f)>.5f);
    for(TObjectIterator<APostProcessVolume> It;It;++It) if(It->ActorHasTag(ShadeTag)){
        It->Settings.LocalExposureHighlightContrastScale=Plain?Dial(TEXT("DLHighC="),.70f):Dial(TEXT("DLHigh2="),.46f);
        It->Settings.LocalExposureShadowContrastScale=Plain?Dial(TEXT("DLShadeC="),.90f):Dial(TEXT("DLShade2="),.80f);
    }
}
static void FollowLightMethod()
{
    static const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
    static int32 Last=-1;
    const int32 Now=Method?Method->GetInt():0;
    if(Now==Last) return;
    Last=Now;
    Round2Light();
}
static FAutoConsoleVariableSink LightMethodSink(FConsoleCommandDelegate::CreateStatic(&FollowLightMethod));

static UStaticMesh* DesertMesh(const TCHAR* Name)
{
    return LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Foundry/Skyline/SM_SC_"))+Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
}

bool HasDesert(const AActor& S)
{
    for(const auto* C:S.GetComponents()) if(C && C->ComponentHasTag(DesertTag)) return true;
    return false;
}

// Check every mesh before placing any. If one is missing, the plain blocks stay
// for the whole map, so nobody meets a wall that is not drawn.
bool DressDesert(AArenaState& S)
{
    const bool R2=(RealBits()&8)!=0;
    TArray<const TCHAR*> Names={R2?TEXT("DesertMidR2A"):(RealBits()&1)?TEXT("DesertMidR"):TEXT("DesertMid"),R2?TEXT("DesertWestR2"):TEXT("DesertWest"),R2?TEXT("DesertNorthR2"):TEXT("DesertNorth"),R2?TEXT("DesertSouthR2"):TEXT("DesertSouth"),R2?TEXT("DesertEastR2"):TEXT("DesertEast"),TEXT("DesertSky")};
    if(RealBits()&8) Names.Add(TEXT("DesertMidR2B"));
    for(const TCHAR* Name:Names){
        const auto* Mesh=DesertMesh(Name);
        bool Ready=Mesh && Mesh->GetStaticMaterials().Num()>0;
        if(Ready) for(const auto& Slot:Mesh->GetStaticMaterials()) Ready&=Slot.MaterialInterface!=nullptr;
        if(!Ready){
            UE_LOG(LogTemp,Warning,TEXT("Inferno art %s is missing or incomplete; using plain blocks"),Name);
            return false;
        }
    }
    TInlineComponentArray<UStaticMeshComponent*> Shapes(&S);
    for(auto* C:Shapes){
        // The plain map marks each site with a flat clean slab. The drawn ground has a worn painted ring at the true distance instead.
        if(C->GetCollisionEnabled()==ECollisionEnabled::NoCollision && C->GetStaticMesh() && C->GetStaticMesh()->GetName()==TEXT("SM_Panel"))
            for(int32 I=0;I<2;++I) if(FVector::Dist(C->GetComponentLocation(),SaltMap::Site(TEXT("Inferno"),I))<10.f) C->SetHiddenInGame(true);
        if(C->GetCollisionEnabled()==ECollisionEnabled::NoCollision || !C->GetStaticMesh() || C->GetStaticMesh()->GetName()!=TEXT("SM_Panel")) continue;
        C->SetHiddenInGame(true);
        C->SetCastShadow(false);
        C->SetAffectDistanceFieldLighting(false);
    }
    for(const TCHAR* Name:Names){
        auto* C=NewObject<UStaticMeshComponent>(&S);
        C->ComponentTags.Add(TEXT("SkylineArt"));
        C->ComponentTags.Add(DesertTag);
        C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(DesertMesh(Name));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetAffectDistanceFieldLighting(false);   // one large mesh has a coarse distance field: dark blotches without ray tracing
        C->RegisterComponent();
    }
    // The plain map's hall lamp hangs against the screen wall and burns a white spot on it. The drawn tubes light the hall.
    TInlineComponentArray<UPointLightComponent*> PlainLamps(&S);
    for(auto* L:PlainLamps) if(FVector::Dist(L->GetComponentLocation(),FVector(200,1950,360))<20.f) L->SetVisibility(false);
    int32 ShadeNo=0; const int32 ShadeMask=int32(Dial(TEXT("DLShadeLamps="),4.f)+.5f);   // which of the chosen lamps cast shadows, one bit each
    for(const auto& P:DesertLamps){
        if(P.Cone>1.5f && !(RealBits()&16)) continue;   // the small lamps inside the stalls belong to round 2
        auto* L=NewObject<UPointLightComponent>(&S);
        L->ComponentTags.Add(DesertTag);
        if(P.Cone>1.5f) L->ComponentTags.Add(SmallTag);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(FVector(P.X,P.Y,P.Z));
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetLightColor(FLinearColor(P.R,P.G,P.B));
        L->SetIntensity(P.Candela);
        L->SetAttenuationRadius(P.Radius);
        if((RealBits()&32) && P.Cone<1.5f) L->SetAttenuationRadius(P.Radius*Dial(TEXT("DLReach="),.8f));
        L->SetSourceRadius(14.f);
        L->SetCastShadows(false);
        L->SetVolumetricScatteringIntensity(P.Fog);
        L->SetSpecularScale(.35f);
        if((RealBits()&16) && !Dial(TEXT("DLLampSmoke="),0.f)) L->bAffectTranslucentLighting=false;   // smoke and glass take the sun and sky; saves GPU time at no visible cost
        // Shop lamps and bulbs in mid. The coloured sign glows stay without shadows: they are wide and soft anyway.
        if((RealBits()&4) && P.X>-1300 && P.X<900 && P.Y>150 && P.Y<700 && P.Candela>5.f && (!(RealBits()&32) || (P.Shadow>.5f && (ShadeMask>>ShadeNo++&1)))){
            const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
            L->ComponentTags.Add(ShadeTag);
            L->SetCastShadows(Method && Method->GetInt()!=0);
            L->SetSourceRadius(0.f);   // one shadow sample per pixel: soft lamp shadows cost three times as much
            L->SetAttenuationRadius((RealBits()&32)?Dial(TEXT("DLShadeReach="),330.f):330.f);
            L->SetSpecularScale(1.f);
            L->SetIntensity(P.Candela*Dial(TEXT("DLLamp="),1.9f));
        }
        // One lamp each in the big rooms: hall, boiler room, library, works. They are far apart, so a player sees one at a time.
        static const FVector2D Rooms[]={FVector2D(488,1960),FVector2D(-125,1065),FVector2D(1438,-835),FVector2D(2925,-1350)};
        if(R2 && (RealBits()&32) && Dial(TEXT("DLRooms="),1.f)>.5f) for(const auto& Room:Rooms) if(FVector2D::Distance(Room,FVector2D(P.X,P.Y))<5.f && P.Cone<1.5f && (Room.X!=1438 || Dial(TEXT("DLLibrary="),0.f)>.5f)){   // the library is the busiest room, so its lamp stays without shadows
            const auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
            L->ComponentTags.Add(ShadeTag);
            L->SetCastShadows(Method && Method->GetInt()!=0);
            L->SetSourceRadius(0.f);
        }
        L->RegisterComponent();
        if((RealBits()&32) && !L->ComponentHasTag(ShadeTag)) LampReach.Add(L,L->AttenuationRadius);
    }
    static const FDelegateHandle NextWorld=FWorldDelegates::OnWorldCleanup.AddLambda([](UWorld* W,bool,bool){ if(W && W->IsGameWorld()){ LampReach.Reset(); FastDetail(false); } });

    // Afternoon sun through dust.
    TInlineComponentArray<UDirectionalLightComponent*> Suns(&S);
    for(auto* Sun:Suns) if(Sun->IsUsedAsAtmosphereSunLight()){
        Sun->SetWorldRotation(FRotator(-50,-34,0));
        Sun->SetLightColor(FLinearColor(1.f,.91f,.78f));
    }
    if(auto* Air=S.FindComponentByClass<USkyAtmosphereComponent>()){
        Air->SetMieScatteringScale(.016f);
        Air->SetSkyLuminanceFactor(FLinearColor(1.35f,.80f,.36f));
    }
    if(auto* Fill=S.FindComponentByClass<USkyLightComponent>()){
        Fill->SetMinOcclusion(.72f);
        Fill->SetIntensity(3.2f);
        Fill->SetLightColor(FLinearColor(.80f,.98f,1.30f));
    }
    if(auto* Haze=S.FindComponentByClass<UExponentialHeightFogComponent>()){
        Haze->SetFogDensity(.034f);
        Haze->SetFogHeightFalloff(.035f);
        Haze->SetStartDistance(2700);
        Haze->SetFogInscatteringColor(FLinearColor(.74f,.56f,.38f));
        Haze->SetFogMaxOpacity(.72f);
    }
    if(RealBits()&2){
        // One strong sun, a weaker sky, and no light that comes from nowhere.
        for(auto* Sun:Suns) if(Sun->IsUsedAsAtmosphereSunLight()){
            Sun->SetIntensity(Sun->Intensity*Dial(TEXT("DLSun="),.92f));
            Sun->SetLightColor(FLinearColor(1.f,.90f,.74f));
            Sun->SetLightSourceAngle(.55f);
            Sun->SetIndirectLightingIntensity(Dial(TEXT("DLBounce="),1.6f));
        }
        if(auto* Air=S.FindComponentByClass<USkyAtmosphereComponent>())
            Air->SetSkyLuminanceFactor(FLinearColor(1.18f,.90f,.60f));
        if(auto* Sky=S.FindComponentByClass<USkyLightComponent>()){
            Sky->SetMinOcclusion(Dial(TEXT("DLMinOcc="),.52f));
            Sky->SetIntensity(Dial(TEXT("DLSky="),3.7f));
            Sky->SetLightColor(FLinearColor(.86f,.97f,1.16f));
        }
        if(UWorld* W=S.GetWorld()){
            if(auto* Look=W->SpawnActor<APostProcessVolume>()){
                Look->bUnbound=true;
                auto& PP=Look->Settings;
                PP.bOverride_AutoExposureBias=true;
                PP.AutoExposureBias=Dial(TEXT("DLExposure="),.5f);
                PP.bOverride_LocalExposureHighlightContrastScale=true;
                PP.LocalExposureHighlightContrastScale=Dial(TEXT("DLHigh="),.70f);
                PP.bOverride_LocalExposureShadowContrastScale=true;
                PP.LocalExposureShadowContrastScale=Dial(TEXT("DLShade="),.85f);
                PP.bOverride_BloomIntensity=true;
                PP.BloomIntensity=.35f;
                PP.bOverride_VignetteIntensity=true;
                PP.VignetteIntensity=.18f;
                PP.bOverride_SceneFringeIntensity=true;
                PP.SceneFringeIntensity=0.f;
            }
        }
    }
    if(RealBits()&16){
        // Round 2: shade a little cooler than the sun, and bright places keep their drawing.
        for(auto* Sun:Suns) if(Sun->IsUsedAsAtmosphereSunLight()){
            Sun->SetIntensity(Sun->Intensity*Dial(TEXT("DLSun2="),.80f));
            Sun->SetLightColor(FLinearColor(1.f,.885f,.72f));
        }
        if(auto* Air=S.FindComponentByClass<USkyAtmosphereComponent>())
            Air->SetSkyLuminanceFactor(FLinearColor(1.12f,.925f,.69f));
        if(auto* Sky=S.FindComponentByClass<USkyLightComponent>()){
            Sky->SetMinOcclusion(Dial(TEXT("DLMinOcc2="),.60f));
            Sky->ComponentTags.AddUnique(ShadeTag);
            Sky->SetLightColor(FLinearColor(.83f,.97f,1.22f));
        }
        for(TActorIterator<APostProcessVolume> It(S.GetWorld());It;++It) if(It->bUnbound){
            auto& PP=It->Settings;
            It->Tags.AddUnique(ShadeTag);
            PP.AutoExposureBias=Dial(TEXT("DLExposure2="),.90f);
        }
        Round2Light();
    }
    return true;
}
}
