#pragma once

#if WITH_EDITOR
#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "ContentStreaming.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace ArenaReelTextures
{
// A capture is not a viewport. Mirror the lens-dependent sizing from
// LocalPlayer and AddStreamingViewInfo without overriding the gameplay view.
inline void StreamingView(UWorld* World,const FVector& Eye,int32 Width,float Fov)
{
    const auto* PC=World->GetFirstPlayerController();
    const float Base=PC && PC->PlayerCameraManager?PC->PlayerCameraManager->DefaultFOV:90.f;
    const float Scale=1.f/FMath::Clamp(Fov/FMath::Max(.01f,Base),.2f,1.f);
    const float Screen=float(Width)/FMath::Tan(FMath::DegreesToRadians(Fov*.5f));
    IStreamingManager::Get().AddViewInformation(Eye,float(Width),Screen,Scale,false,0.f,nullptr,World);
}

// Check the dressed character separately from the 4K weapon atlas.
inline int32 ArmResident(const UStaticMeshComponent& Arm)
{
    if(!Arm.GetStaticMesh() || !Arm.GetMaterial(0)) return 0;
    FString Id=Arm.GetStaticMesh()->GetName();
    if(!Id.RemoveFromStart(TEXT("SM_Arm_"))) return 0;
    const FString Prefix=TEXT("/Game/Rigs/Roster/T_SK_")+Id+TEXT("_");
    TArray<UTexture*> Used;
    Arm.GetMaterial(0)->GetUsedTextures(Used);
    TMap<FString,int32> Widths;
    for(auto* Tex:Used){
        auto* Map=Cast<UTexture2D>(Tex);
        if(!Map) continue;
        const FString Package=Map->GetOutermost()->GetName();
        if(!Package.StartsWith(TEXT("/Game/Rigs/Roster/"))) continue;
        if(!Package.StartsWith(Prefix)) return 0;
        const int32 Mips=Map->GetNumResidentMips();
        Widths.Add(Package.Mid(Prefix.Len()),Mips?Map->GetSizeX() >> FMath::Max(0,Map->GetNumMips()-Mips):0);
    }
    int32 Width=MAX_int32;
    for(const TCHAR* Suffix:{TEXT("BaseColor"),TEXT("Normal"),TEXT("Roughness"),TEXT("Metallic"),TEXT("Cavity")})
        Width=FMath::Min(Width,Widths.FindRef(Suffix));
    return Width;
}

// Inspect actual bindings and residency. Both parts use the stock ID,
// e.g. Vault158. Zero denotes a missing, foreign or nonresident atlas.
inline int32 Resident(const UStaticMeshComponent& Part,const FString& Id,FString* Report=nullptr)
{
    if(Report) Report->Reset();
    TMap<FString,int32> Maps;
    const FString Prefix=TEXT("/Game/Pickups/Armory/Atelier/")+Id+TEXT("/T_")+Id+TEXT("_");
    for(auto* Material:Part.GetMaterials()){
        if(!Material) return 0;
        TArray<UTexture*> Used;
        Material->GetUsedTextures(Used);
        for(auto* Texture:Used){
            auto* Map=Cast<UTexture2D>(Texture);
            if(!Map) continue;
            const FString Package=Map->GetOutermost()->GetName();
            if(!Package.StartsWith(TEXT("/Game/Pickups/Armory/Atelier/"))) continue;
            if(!Package.StartsWith(Prefix)) return 0;
            const int32 Mips=Map->GetNumResidentMips();
            const int32 Width=Mips?Map->GetSizeX() >> FMath::Max(0,Map->GetNumMips()-Mips):0;
            Maps.Add(Package.Mid(Prefix.Len()),Width);
        }
    }
    if(Report) *Report=FString::Printf(TEXT("%d,%d,%d,%d"),Maps.FindRef(TEXT("BaseColor")),
        Maps.FindRef(TEXT("Normal")),Maps.FindRef(TEXT("ORM")),Maps.FindRef(TEXT("Emissive")));
    return Maps.Num()==4?FMath::Min(FMath::Min(Maps.FindRef(TEXT("BaseColor")),Maps.FindRef(TEXT("Normal"))),
        FMath::Min(Maps.FindRef(TEXT("ORM")),Maps.FindRef(TEXT("Emissive")))):0;
}
}
#endif
