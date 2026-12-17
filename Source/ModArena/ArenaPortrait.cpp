#include "ArenaPortrait.h"
#include "ArenaOpponent.h"
#include "ArenaCrest.h"
#include "ArenaRookHair.h"
#include "LabRigProfile.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "RHI.h"
#if WITH_EDITOR
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#endif

namespace ArenaPortrait
{
    // Local lights have finite range, no bounce and use lighting channel one.
    // Arena surfaces use zero, and the first-person fill uses two.
    const FVector Stage(0,0,18000);

    UTexture* Get(AHUD* HUD,int32 Style,int32 Team,float YawDegrees,bool CloseUp)
    {
        if(!IsValid(HUD) || IsRunningDedicatedServer() || IsRunningCommandlet() ||
           GUsingNullRHI || !FApp::CanEverRender()) return nullptr;
        auto* World=HUD->GetWorld();
        const auto* PC=HUD->GetOwningPlayerController();
        if(!World || World->bIsTearingDown || World->GetNetMode()==NM_DedicatedServer ||
           !World->Scene || !IsValid(PC) || !PC->IsLocalController()) return nullptr;
        auto* Cache=HUD->FindComponentByClass<UArenaPortraitCache>();
        if(!Cache){
            Cache=NewObject<UArenaPortraitCache>(HUD,NAME_None,RF_Transient);
            Cache->RegisterComponent();
        }
        const float Yaw=FMath::IsFinite(YawDegrees)?FRotator::NormalizeAxis(YawDegrees):0.f;
        return Cache->Render(FMath::Clamp(Style,0,3),Team==0 || Team==1?Team:-1,Yaw,CloseUp);
    }

    void Release(AHUD* HUD)
    {
        if(!IsValid(HUD)) return;
        if(auto* Cache=HUD->FindComponentByClass<UArenaPortraitCache>()) Cache->DestroyComponent();
    }
}

bool UArenaPortraitCache::Open()
{
    auto* World=GetWorld();
    auto* Base=LoadObject<USkeletalMesh>(nullptr,RelayRig::Primary);
    if(!World || !Base) return false;

    // The HUD itself is a hidden actor. Register independent render components
    // in its world, retaining them here only for the lifetime of the page.
    Subject=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
    Parts.Add(Subject.Get());
    Subject->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Subject->SetGenerateOverlapEvents(false);
    Subject->SetCanEverAffectNavigation(false);
    Subject->SetVisibleInSceneCaptureOnly(true);
    Subject->SetVisibleInRayTracing(false);
    Subject->SetAffectDynamicIndirectLighting(false);
    Subject->SetLightingChannels(false,true,false);
    Subject->SetCastShadow(false);
    Subject->SetWorldLocation(ArenaPortrait::Stage);
    Subject->SetSkeletalMesh(Base);
    Subject->RegisterComponentWithWorld(World);

    auto Light=[&](FVector Position,FLinearColor Color,float Intensity){
        auto* Lamp=NewObject<UPointLightComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        Parts.Add(Lamp);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation(ArenaPortrait::Stage+Position);
        Lamp->SetLightingChannels(false,true,false);
        Lamp->SetCastShadows(false);
        Lamp->SetAffectGlobalIllumination(false);
        Lamp->SetAffectReflection(false);
        Lamp->SetVolumetricScatteringIntensity(0);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetAttenuationRadius(420);
        Lamp->SetLightFalloffExponent(2);
        Lamp->SetSourceRadius(32);
        Lamp->SetLightColor(Color);
        Lamp->SetIntensity(Intensity);
        Lamp->RegisterComponentWithWorld(World);
        Lamp->SetComponentTickEnabled(false);
    };
    Light({148,104,237},{1.f,.84f,.68f},6.3f);
    Light({128,-154,112},{.51f,.74f,1.f},3.2f);
    Light({-95,-110,200},{.25f,.75f,1.f},9.f);

    auto* Target=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
    Target->ClearColor=FLinearColor(.005f,.009f,.015f,1.f);
    Target->InitCustomFormat(512,768,PF_B8G8R8A8,false);
    Target->UpdateResourceImmediate();
    Capture=NewObject<USceneCaptureComponent2D>(GetTransientPackage(),NAME_None,RF_Transient);
    Parts.Add(Capture.Get());
    Capture->TextureTarget=Target;
    Capture->CaptureSource=SCS_FinalColorLDR;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->bAlwaysPersistRenderingState=false;
    Capture->bExcludeFromSceneTextureExtents=true;
    Capture->MaxViewDistanceOverride=700;
    Capture->FOVAngle=20;
    auto& Flags=Capture->ShowFlags;
    Flags.SetFog(false);
    Flags.SetAtmosphere(false);
    Flags.SetSkyLighting(false);
    Flags.SetGlobalIllumination(false);
    Flags.SetReflectionEnvironment(false);
    Flags.SetScreenSpaceReflections(false);
    Flags.SetMotionBlur(false);
    Flags.SetTemporalAA(false);
    Flags.SetDepthOfField(false);
    Flags.SetBloom(false);
    Flags.SetLocalExposure(false);
    Capture->PostProcessBlendWeight=1;
    auto& PP=Capture->PostProcessSettings;
    PP.bOverride_AutoExposureMethod=true;
    PP.AutoExposureMethod=AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    PP.AutoExposureApplyPhysicalCameraExposure=false;
    PP.bOverride_AutoExposureBias=true;
    PP.AutoExposureBias=0;
    PP.bOverride_ColorOffset=true;
    PP.ColorOffset=FVector4(.008,.014,.025,0);
    PP.bOverride_VignetteIntensity=true;
    PP.VignetteIntensity=.48f;
    Capture->RegisterComponentWithWorld(World);
    Capture->SetComponentTickEnabled(false);
    return true;
}

UTexture* UArenaPortraitCache::Render(int32 Style,int32 Team,float Yaw,bool CloseUp)
{
    if(Unavailable) return nullptr;
    if(!Capture && !Open()){ Unavailable=true; return nullptr; }
    const bool Dress=Style!=LastStyle || Team!=LastTeam;
    if(!Dress && CloseUp==LastClose && FMath::IsNearlyEqual(Yaw,LastYaw,.01f))
        return Capture->TextureTarget.Get();

    if(Dress){
        ArenaOpponent::Dress(Subject.Get(),Style,Team);
        if(!Subject->GetSkeletalMeshAsset() || Subject->GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Rook")){
            Close();
            Unavailable=true;
            return nullptr;
        }
        // Sample a real idle pose once. No simulation, animation ticks or
        // background capture while the player reads the appearance menu.
        Subject->SetForcedLOD(1);
        Subject->SetPosition(.38f,false);
        Subject->SetPlayRate(0);
        Subject->TickAnimation(0,false);
        Subject->RefreshBoneTransforms();
        Subject->SetComponentTickEnabled(false);
        ArenaCrest::ShowOnly(Subject.Get(),Capture.Get());
        ArenaRookHair::AddToPortrait(Subject.Get(),Capture.Get());
    }
    Subject->SetWorldRotation(FRotator(0,Yaw-90.,0));
    const FVector Head=Subject->GetBoneLocation(TEXT("head"))-ArenaPortrait::Stage;
    const double Height=FMath::Clamp(Head.Z+22.,174.,210.);
    const FVector Center=CloseUp?Head-FVector(0,0,17):FVector(0,0,Height*.5);
    // UE scene captures specify horizontal field of view. At 2:3 aspect
    // these spans leave headroom and accommodate feet in every orientation.
    const double Span=CloseUp?86.:Height*1.17;
    const double Distance=Span/(3.*FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle*.5)));
    Capture->SetWorldLocationAndRotation(ArenaPortrait::Stage+Center+FVector(Distance,0,0),FRotator(0,180,0));
    Capture->CaptureScene();
    LastStyle=Style;
    LastTeam=Team;
    LastYaw=Yaw;
    LastClose=CloseUp;
    UE_LOG(LogTemp,Verbose,TEXT("PORTRAIT capture style=%d team=%d yaw=%.1f close=%d"),Style,Team,Yaw,CloseUp);
    return Capture->TextureTarget.Get();
}

#if WITH_EDITOR
bool UArenaPortraitCache::ReadCrestPasses(int32 Team,TArray<FColor>& Hidden,TArray<FColor>& Backing,
                                           TArray<FColor>& Sleeves,TArray<FColor>& Normal)
{
    if(!Capture || !Subject || !Capture->TextureTarget || LastTeam!=Team ||
       !LastClose || !FMath::IsNearlyEqual(LastYaw,135.f,.01f) || Capture->ShowOnlyComponents.Num()!=5)
        return false;
    TArray<UProceduralMeshComponent*> Patches;
    UProceduralMeshComponent* Rear=nullptr;
    for(const auto& Visible:Capture->ShowOnlyComponents){
        auto* Part=Cast<UProceduralMeshComponent>(Visible.Get());
        if(!Part || Part->GetAttachSocketName()==TEXT("head")) continue;
        if(!Part->IsMeshSectionVisible(0) || !Part->IsMeshSectionVisible(1)) return false;
        Patches.Add(Part);
        if(Part->GetAttachSocketName()==TEXT("spine_05")) Rear=Part;
    }
    if(!Rear || Patches.Num()!=3) return false;
    auto Read=[&](TArray<FColor>& Pixels){
        Capture->CaptureScene();
        auto* Resource=Capture->TextureTarget->GameThread_GetRenderTargetResource();
        return Resource && Resource->ReadPixels(Pixels) && Pixels.Num()==512*768;
    };

    // Keep camera, light, cloth, animation time and target identical. Only
    // change visibility. Restore the normal HUD texture even on read failure.
    Capture->ClearShowOnlyComponents();
    Capture->ShowOnlyComponent(Subject.Get());
    ArenaRookHair::AddToPortrait(Subject.Get(),Capture.Get());
    const bool NoPatches=Read(Hidden);
    ArenaCrest::ShowOnly(Subject.Get(),Capture.Get());
    ArenaRookHair::AddToPortrait(Subject.Get(),Capture.Get());
    for(auto* Part:Patches) Part->SetMeshSectionVisible(1,false);
    const bool NoSymbols=Read(Backing);
    for(auto* Part:Patches) if(Part!=Rear) Part->SetMeshSectionVisible(1,true);
    const bool NoRear=Read(Sleeves);
    Rear->SetMeshSectionVisible(1,true);
    const bool Complete=Read(Normal);
    return NoPatches && NoSymbols && NoRear && Complete;
}
#endif

void UArenaPortraitCache::Close()
{
    ArenaCrest::Clear(Subject.Get());
    ArenaRookHair::Clear(Subject.Get());
    if(IsValid(Capture)){
        if(auto* Texture=Capture->TextureTarget.Get()) Texture->ReleaseResource();
        Capture->TextureTarget=nullptr;
    }
    for(int32 I=Parts.Num()-1;I>=0;--I)
        if(auto* Part=Parts[I].Get(); IsValid(Part)) Part->DestroyComponent();
    Parts.Reset();
    Subject=nullptr;
    Capture=nullptr;
    LastStyle=INDEX_NONE;
}

void UArenaPortraitCache::EndPlay(const EEndPlayReason::Type Reason)
{
    Close();
    Super::EndPlay(Reason);
}

void UArenaPortraitCache::OnUnregister()
{
    Close();
    Super::OnUnregister();
}
