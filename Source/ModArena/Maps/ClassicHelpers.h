#pragma once

#include "ArenaMode.h"
#include "ArenaLighting.h"
#include "Skyline.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace ArenaClassicHelpers
{
inline void AddLamp(AArenaState& S, const FVector& At, const FLinearColor& Col, float Candela, float Radius)
{
    if (S.GetNetMode() == NM_DedicatedServer) return;
    auto* L = NewObject<UPointLightComponent>(&S);
    L->SetMobility(EComponentMobility::Movable);
    L->SetWorldLocation(At);
    L->SetLightColor(Col);
    L->SetIntensityUnits(ELightUnits::Candelas);
    L->SetIntensity(Candela);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(false);
    L->RegisterComponent();
}

inline void AddSpaceSky(AArenaState& S)
{
    if (S.GetNetMode() == NM_DedicatedServer) return;
    auto* Sun = NewObject<UDirectionalLightComponent>(&S);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-34.f, 48.f, 0.f));
    Sun->SetLightColor(FLinearColor(.80f, .90f, 1.f));
    Sun->SetIntensity(3.4f);
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();

    auto* Sky = NewObject<USkyLightComponent>(&S);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetLightColor(FLinearColor(.22f, .34f, .58f));
    Sky->SetIntensity(0.95f);
    Sky->SetRealTimeCapture(false);
    Sky->RegisterComponent();
}

inline void AddDeck(AArenaState& S, const FVector& Center, const FVector& Size, const FLinearColor& DeckCol, const FLinearColor& TrimCol, const FLinearColor& Accent, int32 SurfKind = 0)
{
    const double Thick = 36.;
    S.Surface(Center - FVector(0, 0, Thick * 0.5), {Size.X, Size.Y, Thick}, DeckCol, SurfKind, true);
    S.BatchStatic(Center - FVector(0, 0, Thick + 16.), {FMath::Max(40., Size.X - 32.), FMath::Max(40., Size.Y - 32.), 32.}, TrimCol);
    for (double Side : {-1., 1.})
    {
        S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 4.), 0, -4.), {8., Size.Y + 12., 14.}, TrimCol);
        S.BatchStatic(Center + FVector(Side * (Size.X * 0.5 + 8.), 0, -2.), {3., Size.Y, 4.}, Accent, 4.5f);
        S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 4.), -4.), {Size.X + 12., 8., 14.}, TrimCol);
        S.BatchStatic(Center + FVector(0, Side * (Size.Y * 0.5 + 8.), -2.), {Size.X, 3., 4.}, Accent, 4.5f);
    }
}

inline void AddPad(AArenaState& S, const FVector& Pos, const FVector& Target, float FlightSec, const FLinearColor& Accent)
{
    S.Pads.Add(Pos);
    S.PadLaunches.Add({Pos,Target,FlightSec,100.f});
    Skyline::LaunchPad(S,Pos,Target,100.f,Accent);
    AddLamp(S, Pos + FVector(0, 0, 50.), Accent, 26.f, 340.f);
}

inline void AddTeleporter(AArenaState& S, const FVector& Entry, const FVector& Exit, float ExitYaw, const FLinearColor& Accent)
{
    S.Teleporters.Add({Entry, Exit, ExitYaw, 96.f});
    const FLinearColor FrameCol(.045f, .055f, .070f);
    // Archway frame + shimmering portal core at Entry
    for (double Side : {-1., 1.})
        S.BatchStatic(Entry + FVector(0, Side * 86., 110.), {34, 24, 220}, FrameCol);
    S.BatchStatic(Entry + FVector(0, 0, 224.), {42, 196, 26}, FrameCol);
    S.BatchStatic(Entry + FVector(0, 0, 110.), {10, 148, 204}, Accent, 7.5f);
    S.BatchStatic(Entry + FVector(0, 0, 3.), {170, 170, 6}, Accent, 5.f);
    // Exit receiver ring
    S.BatchStatic(Exit + FVector(0, 0, 3.), {150, 150, 6}, FrameCol);
    S.BatchStatic(Exit + FVector(0, 0, 6.), {130, 130, 4}, Accent, 3.8f);
    AddLamp(S, Entry + FVector(0, 0, 115.), Accent, 36.f, 420.f);
    AddLamp(S, Exit + FVector(0, 0, 60.), Accent, 18.f, 260.f);
}

inline void AddRamp(AArenaState& S, const FVector& Start, const FVector& End, float Width, const FLinearColor& Col, int32 SurfKind = 0)
{
    const FVector Delta = End - Start;
    const double Length = Delta.Size();
    if (Length < 10.) return;
    const FVector Mid = (Start + End) * 0.5 - Delta.Rotation().RotateVector(FVector(0, 0, 12.));
    auto* Slab = S.Surface(Mid, {Length, Width, 24.}, Col, SurfKind, true);
    if (Slab) Slab->SetWorldRotation(Delta.Rotation());
}
} // namespace ArenaClassicHelpers
