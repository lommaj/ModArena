#include "Skyline.h"
#include "Maps/BlockPlan.h"
#include "StreetMarket.h"
#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/PostProcessVolume.h"

namespace Skyline
{
static UStaticMeshComponent* Place(AArenaState& S,FString Name,FVector At,double Yaw,double Scale=1.,bool Moving=false)
{
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Foundry/Skyline/SM_SC_")+Name));
    if(!Mesh) return nullptr;
    auto* C=NewObject<UStaticMeshComponent>(&S);
    C->ComponentTags.Add(TEXT("SkylineArt"));
    C->SetMobility(Moving?EComponentMobility::Movable:EComponentMobility::Static);
    C->SetStaticMesh(Mesh);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->SetWorldTransform(FTransform(FRotator(0,Yaw,0),At,FVector(Scale)));
    if(Name==TEXT("Horizon") || Moving){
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
    if(auto* C=Place(S,TEXT("Launch"),At+FVector(0,0,1.0),(Target-At).Rotation().Yaw,Radius/100.)){
        for(int32 I=0;I<C->GetNumMaterials();++I){
            if(C->GetMaterialSlotNames()[I].ToString().Contains(TEXT("Signal"))){
                if(auto* D=C->CreateDynamicMaterialInstance(I)) D->SetVectorParameterValue(TEXT("Tint"),Color*0.40f);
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

// Participating dust confined to the interior of Long Doors. The cube only
// supplies bounds to Unreal's volume voxelizer. The physical skylights cast
// the shadow pattern, including the lattice and the transverse cedar beams.
static void VaultDust(AArenaState& S)
{
    auto* Medium=LoadObject<UMaterial>(nullptr,TEXT("/Game/Foundry/Skyline/M_Riad_Dust.M_Riad_Dust"));
    auto* Box=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!Box || !Medium || Medium->MaterialDomain!=MD_Volume) return;
    auto* Volume=NewObject<UStaticMeshComponent>(&S);
    Volume->ComponentTags.Add(TEXT("SkylineArt"));
    Volume->ComponentTags.Add(TEXT("VaultDust"));
    Volume->SetMobility(EComponentMobility::Movable);
    Volume->SetStaticMesh(Box);
    Volume->SetMaterial(0,Medium);
    Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Volume->SetCanEverAffectNavigation(false);
    Volume->SetCastShadow(false);
    Volume->SetVisibleInRayTracing(false);
    Volume->SetAffectDistanceFieldLighting(false);
    // Survey (707.5,614), 7.3 m wide, from the floor to the grille.
    Volume->SetWorldTransform(FTransform(FRotator::ZeroRotator,FVector(-1377.,2639.25,471.),FVector(12.3,7.3,5.1)));
    Volume->RegisterComponent();
}

// Called after the solid layout and before pickup and objective construction.
// Only replace the old drawing layer when the matching full shell is installed.
bool CladArena(AArenaState& S)
{
    if(S.GetNetMode()==NM_DedicatedServer) return false;
    const bool Fort=S.Layout==TEXT("2Fort");
    if(!Fort && S.Layout!=TEXT("FacingWorlds")) return false;
    auto* Shell=Place(S,S.Layout,FVector::ZeroVector,0);
    if(!Shell) return false;
    TSet<FName> Required={TEXT("M_SC_Keel"),TEXT("M_SC_Ceramica")};
    if(Fort){
        Required.Add(TEXT("M_SC_Rainstone"));
        // Brine uses a separate translucent surface outside Nanite.
    }else{
        Required.Add(TEXT("M_SC_Regolith"));
        Required.Add(TEXT("M_SC_Crust"));
        Required.Add(TEXT("M_SC_Talus"));
    }
    for(int32 I=0;I<Shell->GetNumMaterials();++I){
        if(auto* Material=Shell->GetMaterial(I)) Required.Remove(Material->GetFName());
    }
    if(!Required.IsEmpty() || (Fort && !NeonFortReady())){
        Shell->DestroyComponent();
        return false;
    }
    if(Fort){
        auto* Canal=Place(S,TEXT("FortCanal"),FVector::ZeroVector,0);
        if(!Canal || !Canal->GetMaterial(0) || Canal->GetMaterial(0)->GetFName()!=TEXT("M_SC_Brine")){
            if(Canal) Canal->DestroyComponent();
            Shell->DestroyComponent();
            return false;
        }
        Canal->SetCastShadow(false);
        Canal->SetAffectDistanceFieldLighting(false);
        Canal->ComponentTags.Add(TEXT("FortWater"));
        if(FPackageName::DoesPackageExist(TEXT("/Game/Foundry/Skyline/SM_SC_FortSteam"))){
            if(auto* Steam=Place(S,TEXT("FortSteam"),FVector::ZeroVector,0)){
                Steam->SetCastShadow(false);
                Steam->SetVisibleInRayTracing(false);
                Steam->SetAffectDistanceFieldLighting(false);
                Steam->ComponentTags.Add(TEXT("FortSteam"));
            }
        }
        for(double Side:{-1.,1.}) for(double K:{-1.,1.}){
            auto* Fan=Place(S,TEXT("FortFan"),{Side*5482,K*796,196},0,1.,true);
            if(!Fan) continue;
            auto* Motion=NewObject<URotatingMovementComponent>(&S);
            Motion->ComponentTags.Add(TEXT("FortFan"));
            Motion->bAutoRegisterUpdatedComponent=false;
            Motion->RotationRate=FRotator(0,0,Side*K*(K>0?99.:120.));
            Motion->SetUpdatedComponent(Fan);
            Motion->RegisterComponent();
        }
    }
    Shell->ComponentTags.Add(TEXT("Nightshift"));
    TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
    for(auto* Part:Parts){
        if(!Part->GetStaticMesh() || Part->ComponentHasTag(TEXT("SkylineArt"))) continue;
        const FString Name=Part->GetStaticMesh()->GetName();
        if(Name!=TEXT("SM_Panel") && !Name.StartsWith(TEXT("SM_Crag"))) continue;
        Part->SetHiddenInGame(true);
        Part->SetCastShadow(false);
        Part->SetAffectDistanceFieldLighting(false);
    }
    if(Fort){
        // Raking amber light on the service doors opposite the blue key.
        auto* Edge=NewObject<UDirectionalLightComponent>(&S);
        Edge->SetMobility(EComponentMobility::Movable);
        Edge->SetWorldRotation(FRotator(-23,133,0));
        Edge->SetCastShadows(false);
        Edge->SetAtmosphereSunLight(false);
        Edge->SetLightColor(FLinearColor(1.f,.57f,.34f));
        Edge->SetIntensity(3.9f);
        Edge->RegisterComponent();
        auto* CanyonFill=NewObject<UDirectionalLightComponent>(&S);
        CanyonFill->SetMobility(EComponentMobility::Movable);
        CanyonFill->SetWorldRotation(FRotator(-24,-47,0));
        CanyonFill->SetCastShadows(false);
        CanyonFill->SetAtmosphereSunLight(false);
        CanyonFill->SetLightColor(FLinearColor(.58f,.72f,.96f));
        CanyonFill->SetIntensity(2.0f);
        CanyonFill->RegisterComponent();
        TInlineComponentArray<UTextRenderComponent*> Labels(&S);
        for(auto* Label:Labels) Label->SetHiddenInGame(true);
        TInlineComponentArray<UDirectionalLightComponent*> Suns(&S);
        for(auto* Sun:Suns) if(Sun->IsUsedAsAtmosphereSunLight()){
            Sun->SetWorldRotation(FRotator(-28,61,0));
            Sun->SetLightColor(FLinearColor(.56f,.68f,1.f));
            Sun->SetIntensity(6.4f);
        }
    }
    for(double Side:{-1.,1.}){
        const auto Team=Side<0?FLinearColor(1,.17f,.062f):FLinearColor(.08f,.55f,1);
        if(Fort){
            const FLinearColor Pearl(.90f,.95f,1.f);
            Wash(S,{Side*1680,0,738},Team,210,874);
            Wash(S,{Side*2620,0,1142},Team,125,619);
            Wash(S,{Side*4860,0,316},Team,155,770);
            Wash(S,{Side*3100,0,710},Pearl,136,732);
            Wash(S,{Side*4910,0,1104},Pearl,167,990);
            for(double K:{-1.,1.}){
                Wash(S,{Side*2330,K*896,706},Pearl,111,637);
                Wash(S,{Side*3300,K*1040,716},Team,158,779);
                Wash(S,{Side*3720,K*815,635},Pearl,156,688);
                Wash(S,{Side*5090,K*790,312},Pearl,103,583);
                Wash(S,{Side*4080,K*1352,1090},Pearl,114,693);
                Wash(S,{Side*3190,K*829,1110},Pearl,93,656);
                Wash(S,{Side*1760,K*899,238},FLinearColor(.26f,.78f,1),100,576);
                Wash(S,{Side*3140,K*566,295},Pearl,112,861);
                Wash(S,{Side*2830,K*935,239},FLinearColor(1.f,.59f,.27f),125,640);
                Wash(S,{Side*4200,K*820,312},Pearl,131,647);
            }
        }else{
            for(double K:{-1.,1.}){
                Wash(S,{Side*3300,K*735,1040},Team,208,960);
                Wash(S,{Side*4770,K*663,401},FLinearColor(1,.79f,.60f),142,825);
                Wash(S,{Side*3680,K*620,2640},Team,211,1180);
            }
            Wash(S,{Side*3820,0,1550},FLinearColor(.87f,.92f,1),108,680);
            // Cool reflected planet light inside the rift, below either lip.
            Wash(S,{Side*1530,0,-80},FLinearColor(.24f,.56f,1),109,946);
        }
    }
    if(Fort) DressNeonFort(S);
    if(!Fort){
        // Independent, client-only fragment fields. Both sweep around the
        // causeway axis outside its playable radius. They cast no shadows.
        auto Orbit=[&S](const TCHAR* Name,float Rate){
            auto* Debris=Place(S,Name,FVector::ZeroVector,0,1.,true);
            if(!Debris) return;
            auto* Motion=NewObject<URotatingMovementComponent>(&S);
            Motion->ComponentTags.Add(TEXT("FaceOrbit"));
            Motion->bAutoRegisterUpdatedComponent=false;
            Motion->RotationRate=FRotator(0,0,Rate);
            Motion->SetUpdatedComponent(Debris);
            Motion->RegisterComponent();
        };
        Orbit(TEXT("FaceDust"),-1.38f);
        Orbit(TEXT("FaceBelt"),-.43f);
        // Brush the alloy framing so that a player's strafe does not sweep
        // a mirror highlight across the rear wall. Leave the portal lights alone.
        for(int32 Slot=0;Slot<Shell->GetNumMaterials();++Slot){
            auto* Material=Shell->GetMaterial(Slot);
            if(Material && Material->GetName()==TEXT("MI_SC_Titanium")){
                if(auto* Brushed=Shell->CreateDynamicMaterialInstance(Slot))
                    Brushed->SetScalarParameterValue(TEXT("Rough"),.62f);
            }
        }
    }
    return true;
}

// SM_SC_DustII, SM_SC_Riad and the market goods were modelled around the old
// Dust II shape. Show the collision blockout until they are rebuilt from the
// new survey, then set this to true.
static constexpr bool bDustIIArtMatches=true;
// SM_SC_Inferno was modelled round the old streets. The desert city (DesertCity.cpp) replaces it.
static constexpr bool bInfernoArtMatches=false;
// SM_SC_Nuke was modelled round the old one-floor Nuke. The two-level plan is shown as it is until its own art exists.
static constexpr bool bNukeArtMatches=false;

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
    static const TSet<FString> RebuiltWave2={
        TEXT("Deck16"),TEXT("LongestYard"),TEXT("CampingGrounds"),
        TEXT("Inferno"),TEXT("Nuke"),TEXT("Office"),TEXT("Morpheus")};
    if(Map!=TEXT("Orbital") && Map!=TEXT("2Fort") && Map!=TEXT("FacingWorlds") && !RebuiltWave2.Contains(Map) && Map!=TEXT("DustII") && !BlockPlan::Find(Map))      // a block map shows its blocks, not the mesh of the old shape
        Place(S,Map,FVector::ZeroVector,0);
    if(RebuiltWave2.Contains(Map) && (bInfernoArtMatches || Map!=TEXT("Inferno")) && (bNukeArtMatches || Map!=TEXT("Nuke")) && !BlockPlan::Find(Map)){
        if(auto* Shell=Place(S,Map,FVector::ZeroVector,0)){
            static const TSet<FName> Wave3Markers={
                TEXT("M_SC_Keel"),TEXT("M_SC_Rainstone"),TEXT("M_SC_Limewash"),
                TEXT("M_SC_Packing"),TEXT("M_SC_BluePine"),TEXT("M_SC_Sienna"),
                TEXT("M_SC_Talus"),TEXT("M_SC_Ceramica"),TEXT("M_SC_Regolith"),
                TEXT("M_SC_BR_WetDeck"),TEXT("M_SC_BR_Facade")};
            bool bHasWave3PBR=false;
            for(int32 I=0;I<Shell->GetNumMaterials();++I){
                if(auto* Mat=Shell->GetMaterial(I)){
                    if(Wave3Markers.Contains(Mat->GetFName())){ bHasWave3PBR=true; break; }
                }
            }
            if(bHasWave3PBR){
                Shell->ComponentTags.Add(TEXT("Wave3Shell"));
                const bool bMorpheusBR=(Map==TEXT("Morpheus"));
                TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
                for(auto* C:Parts){
                    if(!C->GetStaticMesh() || C==Shell || C->ComponentHasTag(TEXT("Wave3Shell"))) continue;
                    if(S.HealthItem && (C==S.HealthItem || C->GetAttachParent()==S.HealthItem)) continue;
                    const FString MName=C->GetStaticMesh()->GetName();
                    const bool bPlaceholder=C->ComponentHasTag(TEXT("W2Placeholder"));
                    const bool bRawBlock=!C->ComponentHasTag(TEXT("SkylineArt")) &&
                        (MName==TEXT("SM_Panel") || (bMorpheusBR && MName==TEXT("Sphere")));
                    if(!bPlaceholder && !bRawBlock) continue;
                    C->SetHiddenInGame(true);
                    C->SetVisibility(false);
                    C->SetCastShadow(false);
                    C->SetAffectDistanceFieldLighting(false);
                }
                if(bMorpheusBR){
                    // Separate distant Nanite megacity skyline so playable SM_SC_Morpheus keeps full Lumen Surface Cache coverage!
                    if(auto* City=Place(S,TEXT("MorpheusSkyline"),FVector::ZeroVector,0)){
                        City->SetCastShadow(false);
                        City->SetAffectDistanceFieldLighting(false);
                        City->ComponentTags.Add(TEXT("MorpheusSkyline"));
                    }
                    // Animated holographic billboards & skyline banners (M_SC_BR_Holo scanline/flicker shader)
                    if(auto* Holo=Place(S,TEXT("MorpheusHolo"),FVector::ZeroVector,0)){
                        Holo->SetCastShadow(false);
                        Holo->SetVisibleInRayTracing(false);
                        Holo->SetAffectDistanceFieldLighting(false);
                        Holo->ComponentTags.Add(TEXT("MorpheusHolo"));
                    }
                    // Rising atmospheric exhaust & canyon steam plumes (M_SC_Vapour)
                    if(auto* Steam=Place(S,TEXT("MorpheusSteam"),FVector::ZeroVector,0)){
                        Steam->SetCastShadow(false);
                        Steam->SetVisibleInRayTracing(false);
                        Steam->SetAffectDistanceFieldLighting(false);
                        Steam->ComponentTags.Add(TEXT("MorpheusSteam"));
                    }
                    // 3 spinning rooftop exhaust turbine fans
                    struct FFanSpec { FVector Pos; double Scale; float Rate; };
                    static const FFanSpec Fans[]={
                        {{1278.,-1030.,310.},0.96,165.f},
                        {{-1180.,-240.,693.},0.90,-145.f},
                        {{-15.,1155.,1248.},0.86,180.f}
                    };
                    for(const auto& F:Fans){
                        if(auto* Fan=Place(S,TEXT("MorpheusFan"),F.Pos,0,F.Scale,true)){
                            Fan->ComponentTags.Add(TEXT("MorpheusFan"));
                            auto* Motion=NewObject<URotatingMovementComponent>(&S);
                            Motion->ComponentTags.Add(TEXT("MorpheusFan"));
                            Motion->bAutoRegisterUpdatedComponent=false;
                            Motion->RotationRate=FRotator(0,F.Rate,0);
                            Motion->SetUpdatedComponent(Fan);
                            Motion->RegisterComponent();
                        }
                    }
                    // Distant slow-orbiting aerial Blade Runner spinner traffic lanes deep in the canyon
                    if(auto* Traffic=Place(S,TEXT("MorpheusTraffic"),FVector::ZeroVector,0,1.,true)){
                        Traffic->ComponentTags.Add(TEXT("MorpheusTraffic"));
                        auto* Motion=NewObject<URotatingMovementComponent>(&S);
                        Motion->ComponentTags.Add(TEXT("MorpheusTraffic"));
                        Motion->bAutoRegisterUpdatedComponent=false;
                        Motion->RotationRate=FRotator(0,1.4f,0);
                        Motion->SetUpdatedComponent(Traffic);
                        Motion->RegisterComponent();
                    }
                    // Blade Runner abyssal urban mist — starts cleanly beyond playable towers (2400 cm)
                    // and softly dissolves the lower megacity canyon into steel-blue haze without touching the cosmic sky!
                    auto* Fog=NewObject<UExponentialHeightFogComponent>(&S);
                    Fog->SetMobility(EComponentMobility::Movable);
                    Fog->SetWorldLocation(FVector(0.,0.,-180.));
                    Fog->SetFogDensity(0.011f);
                    Fog->SetFogHeightFalloff(0.038f);
                    Fog->SetStartDistance(2450.f);
                    Fog->SetFogMaxOpacity(0.88f);
                    Fog->SetFogInscatteringColor(FLinearColor(0.075f,0.125f,0.185f));
                    Fog->SetVolumetricFog(true);
                    Fog->SetVolumetricFogScatteringDistribution(0.35f);
                    Fog->SetVolumetricFogExtinctionScale(0.65f);
                    Fog->RegisterComponent();
                    // Dial back legacy MapMorpheus NebulaFill lamps so Lumen practicals & cosmic sky drive mood
                    TInlineComponentArray<UPointLightComponent*> OldLamps(&S);
                    for(auto* L:OldLamps){
                        L->SetIntensity(L->Intensity*0.32f);
                    }
                    // Physically motivated Blade Runner practical Lumen lights
                    const FLinearColor Crimson(1.f,0.045f,0.02f);
                    for(const FVector& B:{
                        FVector(492.,-948.,338.),FVector(492.,-332.,338.),
                        FVector(1108.,-332.,338.),FVector(1090.,-930.,338.)
                    }) Wash(S,B,Crimson,68.f,490.f);
                    Wash(S,{170.,1130.,1932.},Crimson,125.f,980.f);
                    // Tower 2 lobby holographic billboard cyan + amber bounce (controlled so ceiling never blows out)
                    Wash(S,{-1230.,-480.,362.},FLinearColor(0.10f,0.78f,1.f),64.f,720.f);
                    Wash(S,{-1185.,-215.,354.},FLinearColor(1.f,0.52f,0.10f),42.f,480.f);
                    Wash(S,{-980.,-480.,432.},FLinearColor(0.84f,0.93f,1.f),38.f,820.f);
                    // Tower 3 canopy work-light bounce
                    Wash(S,{80.,1080.,942.},FLinearColor(0.86f,0.94f,1.f),78.f,920.f);
                    // Subtle cinema Blade Runner exposure & bloom lock for live gameplay
                    if(UWorld* W=S.GetWorld()){
                        if(auto* PPV=W->SpawnActor<APostProcessVolume>()){
                            PPV->bUnbound=true;
                            PPV->Settings.bOverride_AutoExposureBias=true;
                            PPV->Settings.AutoExposureBias=-0.45f;
                            PPV->Settings.bOverride_BloomIntensity=true;
                            PPV->Settings.BloomIntensity=0.42f;
                            PPV->Settings.bOverride_DynamicGlobalIlluminationMethod=true;
                            PPV->Settings.DynamicGlobalIlluminationMethod=EDynamicGlobalIlluminationMethod::Lumen;
                            PPV->Settings.bOverride_ReflectionMethod=true;
                            PPV->Settings.ReflectionMethod=EReflectionMethod::Lumen;
                            PPV->Settings.bOverride_LumenReflectionQuality=true;
                            PPV->Settings.LumenReflectionQuality=2.0f;
                        }
                    }
                }
            }else{
                Shell->DestroyComponent();
            }
        }
    }
    if(Map==TEXT("Inferno")) DressDesert(S);
    if(Map==TEXT("Nuke")) DressNukeNight(S);
    if(bDustIIArtMatches && Map==TEXT("DustII")){
        // Keep the load-bearing shapes registered for shots and traversal.
        // A missing architectural mesh falls back to the visible blockout.
        if(DressOutpost(S)){
            VaultDust(S);
            if(!S.FindComponentByClass<UStreetMarket>()){
                auto* Goods=NewObject<UStreetMarket>(&S);
                Goods->RegisterComponent();
                Goods->Populate();
            }
            TInlineComponentArray<UStaticMeshComponent*> Shapes(&S);
            for(auto* C:Shapes){
                for(const auto& Tag:C->ComponentTags){
                    if(!Tag.ToString().StartsWith(TEXT("Fort"))) continue;
                    C->SetHiddenInGame(true);
                    C->SetCastShadow(false);
                    C->SetAffectDistanceFieldLighting(false);
                    break;
                }
            }
        }
    }
    if(Yaw){
        if(auto* Dome=Place(S,TEXT("Horizon"),FVector::ZeroVector,*Yaw)){
            if(Map==TEXT("FacingWorlds")){
                if(auto* Orbit=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Foundry/Skyline/M_SC_Precession.M_SC_Precession"))){
                    Dome->SetMaterial(0,Orbit);
                    Dome->ComponentTags.Add(TEXT("OrbitalSky"));
                }
            }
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
        Rim->SetIntensity(Map==TEXT("Morpheus")?2.15f:3.6f);
        Rim->RegisterComponent();
    }
    // Keep the routes legible when the competitive renderer disables indirect lighting.
    // No extra shadow maps. The existing directional sun stays the key outdoors.
    auto* Fill=NewObject<UDirectionalLightComponent>(&S);
    Fill->SetMobility(EComponentMobility::Movable);
    const float FillYaw=Map==TEXT("Office")?-35.f:Map==TEXT("Inferno")?-48.f:Map==TEXT("Nuke")?-56.f:-128.f;
    Fill->SetWorldRotation(FRotator(-57,FillYaw,0));
    Fill->SetCastShadows(false);
    Fill->SetLightColor(FLinearColor(.65f,.81f,1.f));
    Fill->SetIntensity(Map==TEXT("2Fort")?NeonFortFill(S,6.5f):Map==TEXT("Morpheus")?1.35f:Indoor?3.8f:Yaw?3.1f:OutpostFill(S,2.35f));
    if(Map==TEXT("DustII") || Map==TEXT("2Fort") || Map==TEXT("Inferno") || HasNukeNight(S)){
        Fill->SetAtmosphereSunLight(false);
        Fill->SetVolumetricScatteringIntensity(0.f);
    }
    Fill->RegisterComponent();
    if(Indoor || Map==TEXT("2Fort") || Map==TEXT("FacingWorlds") || Map==TEXT("Office") || Map==TEXT("Nuke") || Map==TEXT("Inferno") || Map==TEXT("DustII")){
        // Lift the unlit faces of the walls and the undersides of the catwalks.
        auto* Bounce=NewObject<UDirectionalLightComponent>(&S);
        Bounce->SetMobility(EComponentMobility::Movable);
        Bounce->SetWorldRotation(FRotator(36,42,0));
        Bounce->SetCastShadows(false);
        Bounce->SetLightColor(Church || Map==TEXT("Inferno") || Map==TEXT("DustII")?
            FLinearColor(1.f,.76f,.54f):FLinearColor(.72f,.87f,1.f));
        Bounce->SetIntensity(Map==TEXT("2Fort")?NeonFortFill(S,4.8f):Indoor?3.4f:OutpostFill(S,2.8f));
        if(Map==TEXT("DustII") || Map==TEXT("2Fort") || Map==TEXT("Inferno") || HasNukeNight(S)){
            Bounce->SetAtmosphereSunLight(false);
            Bounce->SetVolumetricScatteringIntensity(0.f);
        }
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
