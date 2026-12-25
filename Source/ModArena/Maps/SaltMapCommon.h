#pragma once

#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Conversion/SaltBallistics.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"

namespace SaltMapCommon
{
inline constexpr double FortScale = 13.5;

inline FVector FortPoint(double U, double V, double Z)
{
    return {(512. - V) * FortScale, (U - 512.) * FortScale, Z};
}

enum class ESaltMat : uint8 { Brick, Sandstone, Drywall, Metal, Wood };

inline void TagSaltSurface(UStaticMeshComponent* Comp, ESaltMat Mat)
{
    if (!Comp) return;
    switch (Mat)
    {
    case ESaltMat::Brick:
        // Solid brick & load-bearing masonry: NEVER penetrable.
        Comp->ComponentTags.AddUnique(SaltBallistics::MatBrick);
        break;
    case ESaltMat::Sandstone:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatSandstone);
        break;
    case ESaltMat::Drywall:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatDrywall);
        break;
    case ESaltMat::Metal:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatMetal);
        break;
    case ESaltMat::Wood:
        Comp->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        Comp->ComponentTags.AddUnique(SaltBallistics::MatWood);
        break;
    }
}

// Authoring helper using exact Counter-Strike style edge coordinates [X0..X1, Y0..Y1, Z0..Z1].
inline UStaticMeshComponent* SaltBox(AArenaState& S, double X0, double Y0, double X1, double Y1,
    double Z0, double Z1, FLinearColor Tint, int32 SurfaceKind, ESaltMat Mat)
{
    const FVector At((X0 + X1) * 0.5, (Y0 + Y1) * 0.5, (Z0 + Z1) * 0.5);
    const FVector Size(FMath::Abs(X1 - X0), FMath::Abs(Y1 - Y0), FMath::Abs(Z1 - Z0));
    UStaticMeshComponent* Comp = S.Surface(At, Size, Tint, SurfaceKind, true);
    TagSaltSurface(Comp, Mat);
    return Comp;
}

inline void SaltRampX(AArenaState& S, double FromX, double ToX, double Y, double Width,
    double FromZ, double ToZ, FLinearColor Tint, int32 SurfaceKind)
{
    const FVector A(FromX, Y, FromZ), D(ToX - FromX, 0.0, ToZ - FromZ);
    const FRotator Tilt = D.Rotation();
    if (auto* Deck = S.Surface(A + D * 0.5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), Width, 40}, Tint, SurfaceKind, true))
    {
        Deck->SetWorldRotation(Tilt);
        TagSaltSurface(Deck, ESaltMat::Brick);
    }
    const int32 Steps = 10;
    for (int32 I = 1; I < Steps; ++I)
    {
        const double T = (I + 0.5) / double(Steps);
        const double H = FMath::Lerp(FromZ, ToZ, T) - 10.0;
        if (H > 2.0)
            SaltBox(S, FMath::Lerp(FromX, ToX, double(I) / Steps), Y - Width * 0.49,
                FMath::Lerp(FromX, ToX, double(I + 1) / Steps), Y + Width * 0.49, 0.0, H, Tint, SurfaceKind, ESaltMat::Brick);
    }
}

inline void SaltRampY(AArenaState& S, double X, double FromY, double ToY, double Width,
    double FromZ, double ToZ, FLinearColor Tint, int32 SurfaceKind)
{
    const FVector A(X, FromY, FromZ), D(0.0, ToY - FromY, ToZ - FromZ);
    const FRotator Tilt = D.Rotation();
    if (auto* Deck = S.Surface(A + D * 0.5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), Width, 40}, Tint, SurfaceKind, true))
    {
        Deck->SetWorldRotation(Tilt);
        TagSaltSurface(Deck, ESaltMat::Brick);
    }
    const int32 Steps = 10;
    for (int32 I = 1; I < Steps; ++I)
    {
        const double T = (I + 0.5) / double(Steps);
        const double H = FMath::Lerp(FromZ, ToZ, T) - 10.0;
        if (H > 2.0)
            SaltBox(S, X - Width * 0.49, FMath::Lerp(FromY, ToY, double(I) / Steps),
                X + Width * 0.49, FMath::Lerp(FromY, ToY, double(I + 1) / Steps), 0.0, H, Tint, SurfaceKind, ESaltMat::Brick);
    }
}

inline void SaltSky(AArenaState* Arena, FRotator SunRot, FLinearColor SunCol, float SunPower,
    FLinearColor FogCol, float FogDensity)
{
    if (Arena->GetNetMode() == NM_DedicatedServer) return;
    auto* Sky = NewObject<USkyAtmosphereComponent>(Arena);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetSkyLuminanceFactor({1.35f, 1.45f, 1.55f});
    Sky->RegisterComponent();

    auto* Sun = NewObject<UDirectionalLightComponent>(Arena);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(SunRot);
    Sun->SetAtmosphereSunLight(true);
    Sun->SetDynamicShadowDistanceMovableLight(16000);
    Sun->SetLightSourceAngle(1.4f);
    Sun->SetLightColor(SunCol);
    Sun->SetIntensity(SunPower);
    const bool Market = Arena->Layout == TEXT("DustII");
    if (Market)
    {
        Sun->SetCastVolumetricShadow(true);
        Sun->SetVolumetricScatteringIntensity(3.65f);
    }
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();

    auto* Fill = NewObject<USkyLightComponent>(Arena);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(1.35f);
    Fill->SetRealTimeCapture(false);
    Fill->RegisterComponent();

    auto* Fog = NewObject<UExponentialHeightFogComponent>(Arena);
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(FogDensity);
    Fog->SetStartDistance(1400);
    Fog->SetFogInscatteringColor(FogCol);
    Fog->SetFogMaxOpacity(0.38f);
    if (Market)
    {
        // Low background extinction keeps the street clear. The vault has
        // its own dust volume. Respect the competitive volumetric fog cvar.
        Fog->SetVolumetricFog(true);
        Fog->SetVolumetricFogDistance(3650.f);
        Fog->SetVolumetricFogStartDistance(15.f);
        Fog->SetVolumetricFogNearFadeInDistance(110.f);
        Fog->SetVolumetricFogScatteringDistribution(.19f);
        Fog->SetVolumetricFogExtinctionScale(.42f);
        Fog->SetVolumetricFogAlbedo(FColor(240, 234, 221));
    }
    Fog->RegisterComponent();
}

inline void SaltLamp(AArenaState* Arena, FVector At, FLinearColor Col, float Intensity, float Radius)
{
    if (Arena->GetNetMode() == NM_DedicatedServer) return;
    auto* L = NewObject<UPointLightComponent>(Arena);
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    if (Arena->Layout == TEXT("DustII"))
    {
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetVolumetricScatteringIntensity(0.f);
    }
    L->SetLightColor(Col);
    L->SetIntensity(Intensity);
    L->SetAttenuationRadius(Radius);
    L->SetSourceRadius(36.f);
    L->SetCastShadows(false);
    L->RegisterComponent();
}
} // namespace SaltMapCommon
