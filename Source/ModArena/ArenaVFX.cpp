#include "ArenaVFX.h"
#include "Core/ArenaLog.h"
#include "Core/ArenaGameState.h"
#include "ArenaGear.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"

bool FArenaNiagaraPool::EnsureAssets()
{
    if (bLoaded) return HasAssets();
    bLoaded = true;
    static const TCHAR* const Paths[int32(EKind::Count)] = {
        TEXT("/Game/Effects/VFX/NS_WeaponMuzzle.NS_WeaponMuzzle"),
        TEXT("/Game/Effects/VFX/NS_WeaponImpact.NS_WeaponImpact"),
        TEXT("/Game/Effects/VFX/NS_WeaponBlast.NS_WeaponBlast"),
        TEXT("/Game/Effects/VFX/NS_WeaponTracer.NS_WeaponTracer")
    };
    for (int32 I = 0; I < int32(EKind::Count); ++I)
    {
        Systems[I] = LoadObject<UNiagaraSystem>(nullptr, Paths[I]);
    }
    return HasAssets();
}

bool FArenaNiagaraPool::HasAssets() const
{
    return Systems[int32(EKind::Muzzle)].IsValid() &&
           Systems[int32(EKind::Impact)].IsValid() &&
           Systems[int32(EKind::Blast)].IsValid();
}

void FArenaNiagaraPool::Emit(AArenaState* State, EKind Kind, const FVector& At, const FRotator& Rot,
                             const FLinearColor& Tint, float Scale, float Duration)
{
    if (!IsValid(State) || State->GetNetMode() == NM_DedicatedServer) return;
    if (!EnsureAssets()) return;
    UNiagaraSystem* Asset = Systems[int32(Kind)].Get();
    if (!Asset) return;

    int32 Index = Entries.IndexOfByPredicate([](const FEntry& E) { return E.Age >= E.Duration; });
    if (Index == INDEX_NONE)
    {
        if (Entries.Num() < Limit) Index = Entries.AddDefaulted();
        else { Index = Cursor; Cursor = (Cursor + 1) % Limit; }
    }

    FEntry& Slot = Entries[Index];
    const bool WasInactive = Slot.Age >= Slot.Duration;
    if (!Slot.Comp.IsValid())
    {
        UNiagaraComponent* Comp = NewObject<UNiagaraComponent>(State);
        Comp->bAutoActivate = false;
        Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetGenerateOverlapEvents(false);
        Comp->SetCanEverAffectNavigation(false);
        Comp->SetCastShadow(false);
        Comp->SetAsset(Asset, true);
        Comp->RegisterComponent();
        Slot.Comp = Comp;
        Slot.Kind = Kind;
    }
    else
    {
        UNiagaraComponent* Comp = Slot.Comp.Get();
        Comp->DeactivateImmediate();
        if (Slot.Kind != Kind)
        {
            Comp->SetAsset(Asset, true);
            Slot.Kind = Kind;
        }
    }

    UNiagaraComponent* Comp = Slot.Comp.Get();
    Comp->SetWorldLocationAndRotation(At, Rot);
    Comp->SetWorldScale3D(FVector(FMath::Clamp(Scale, 0.08f, 3.0f)));
    Comp->SetVariableLinearColor(TEXT("Color"), Tint);
    Comp->SetVariableLinearColor(TEXT("User.Color"), Tint);
    Comp->SetVariableFloat(TEXT("Scale"), Scale);
    Comp->SetVisibility(true);
    Comp->Activate(true);

    if (WasInactive) ++Active;
    Slot.Age = 0.f;
    Slot.Duration = FMath::Max(0.05f, Duration);
}

void FArenaNiagaraPool::SpawnMuzzle(AArenaState* State, const FVector& At, const FVector& Forward,
                                    const FLinearColor& Tint, float Scale, bool Reduced)
{
    const float S = Scale * (Reduced ? 0.45f : 1.0f);
    const FRotator Rot = Forward.IsNearlyZero() ? FRotator::ZeroRotator : Forward.Rotation();
    Emit(State, EKind::Muzzle, At, Rot, Tint, S * 0.24f, Reduced ? 0.09f : 0.14f);
}

void FArenaNiagaraPool::SpawnImpact(AArenaState* State, const FVector& At, const FVector& Normal,
                                    const FLinearColor& Tint, float Scale, bool Reduced)
{
    const float S = Scale * (Reduced ? 0.45f : 1.0f);
    const FRotator Rot = Normal.IsNearlyZero() ? FRotator::ZeroRotator : Normal.Rotation();
    Emit(State, EKind::Impact, At + Normal * 2.0, Rot, Tint, S * 0.30f, Reduced ? 0.14f : 0.24f);
}

void FArenaNiagaraPool::SpawnBlast(AArenaState* State, const FVector& At, const FLinearColor& Tint,
                                   float Scale, bool Reduced, const FVector& SurfaceNormal)
{
    const float S = Scale * (Reduced ? 0.50f : 1.0f);
    Emit(State, EKind::Blast, At, FRotator::ZeroRotator, Tint, S * 1.02f, Reduced ? 0.22f : 0.42f);
    if (IsValid(State))
    {
        if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
        {
            Pool->PlayExplosion(At, Scale);
        }
    }
    if (!Reduced)
    {
        EmitBlastLight(State, At, Tint, Scale);
        if (!SurfaceNormal.IsNearlyZero())
        {
            EmitScorch(State, At, SurfaceNormal, Scale);
        }
    }
}

void FArenaNiagaraPool::SpawnTracer(AArenaState* State, const FVector& Start, const FVector& End,
                                    const FLinearColor& Tint, float Scale, bool Reduced)
{
    const FVector Dir = (End - Start).GetSafeNormal();
    const float S = Scale * (Reduced ? 0.45f : 1.0f);
    Emit(State, EKind::Tracer, Start, Dir.Rotation(), Tint, S * 0.20f, Reduced ? 0.08f : 0.13f);
}

void FArenaNiagaraPool::SpawnTrail(AArenaState* State, const FVector& At, const FVector& BackwardDir,
                                   const FLinearColor& Tint, float Scale, bool Reduced)
{
    if (Reduced) return;
    const FRotator Rot = BackwardDir.IsNearlyZero() ? FRotator::ZeroRotator : BackwardDir.Rotation();
    Emit(State, EKind::Impact, At, Rot, Tint, Scale * 0.22f, 0.20f);
}

void FArenaNiagaraPool::EmitBlastLight(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale)
{
    if (!IsValid(State) || State->GetNetMode() == NM_DedicatedServer) return;
    int32 Index = Lights.IndexOfByPredicate([](const FBlastLight& L) { return L.Age >= L.Duration; });
    if (Index == INDEX_NONE)
    {
        if (Lights.Num() < LightLimit) Index = Lights.AddDefaulted();
        else { Index = LightCursor; LightCursor = (LightCursor + 1) % LightLimit; }
    }
    FBlastLight& Slot = Lights[Index];
    if (!Slot.Light.IsValid())
    {
        auto* Light = NewObject<UPointLightComponent>(State);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->RegisterComponent();
        Slot.Light = Light;
    }
    UPointLightComponent* Light = Slot.Light.Get();
    const FLinearColor FlashColor = FMath::Lerp(Tint, FLinearColor(1.f, 0.62f, 0.22f), 0.55f);
    Slot.PeakIntensity = 75.f * FMath::Clamp(Scale, 0.6f, 2.0f);
    Slot.Duration = 0.28f;
    Slot.Age = 0.f;
    Light->SetWorldLocation(At);
    Light->SetLightColor(FlashColor.ToFColor(true));
    Light->SetAttenuationRadius(950.f * FMath::Clamp(Scale, 0.7f, 1.8f));
    Light->SetIntensity(Slot.PeakIntensity);
    Light->SetVisibility(true);
}

void FArenaNiagaraPool::EmitScorch(AArenaState* State, const FVector& At, const FVector& Normal, float Scale)
{
    if (!IsValid(State) || State->GetNetMode() == NM_DedicatedServer || !State->Sphere || !State->Alloy) return;
    const FVector N = Normal.GetSafeNormal();
    if (N.IsNearlyZero()) return;
    int32 Index = Scorches.IndexOfByPredicate([](const FScorch& Sc) { return Sc.Age >= Sc.Duration; });
    if (Index == INDEX_NONE)
    {
        if (Scorches.Num() < ScorchLimit) Index = Scorches.AddDefaulted();
        else { Index = ScorchCursor; ScorchCursor = (ScorchCursor + 1) % ScorchLimit; }
    }
    FScorch& Slot = Scorches[Index];
    if (!Slot.Disc.IsValid())
    {
        auto* Disc = NewObject<UStaticMeshComponent>(State);
        Disc->SetStaticMesh(State->Sphere);
        Disc->SetMobility(EComponentMobility::Movable);
        Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Disc->SetGenerateOverlapEvents(false);
        Disc->SetCanEverAffectNavigation(false);
        Disc->SetCastShadow(false);
        if (auto* Mat = UMaterialInstanceDynamic::Create(State->Alloy, Disc))
        {
            Mat->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.015f, 0.014f, 0.016f));
            Mat->SetScalarParameterValue(TEXT("Metal"), 0.05f);
            Mat->SetScalarParameterValue(TEXT("Rough"), 0.96f);
            Mat->SetScalarParameterValue(TEXT("Glow"), 0.0f);
            Disc->SetMaterial(0, Mat);
        }
        Disc->RegisterComponent();
        Slot.Disc = Disc;
    }
    UStaticMeshComponent* Disc = Slot.Disc.Get();
    const float Radius = FMath::Clamp(Scale, 0.7f, 1.6f) * 1.15f;
    // Align local +X along the surface normal and flatten X so it sits flush as a dark charred blast mark.
    Disc->SetWorldLocationAndRotation(At - N * 1.5, N.Rotation());
    Disc->SetWorldScale3D(FVector(0.015f, Radius, Radius));
    Disc->SetVisibility(true);
    Slot.Age = 0.f;
    Slot.Duration = 18.f;
}

void FArenaNiagaraPool::Update(float Dt, bool Stop)
{
    if (Active)
    {
        for (FEntry& Slot : Entries)
        {
            if (Slot.Age >= Slot.Duration) continue;
            Slot.Age = Stop ? Slot.Duration : Slot.Age + Dt;
            if (Slot.Age >= Slot.Duration || !Slot.Comp.IsValid())
            {
                if (UNiagaraComponent* Comp = Slot.Comp.Get())
                {
                    Comp->DeactivateImmediate();
                    Comp->SetVisibility(false);
                }
                Slot.Age = Slot.Duration;
                --Active;
            }
        }
    }
    for (FBlastLight& Slot : Lights)
    {
        if (Slot.Age >= Slot.Duration) continue;
        Slot.Age = Stop ? Slot.Duration : Slot.Age + Dt;
        if (Slot.Age >= Slot.Duration || !Slot.Light.IsValid())
        {
            if (UPointLightComponent* Light = Slot.Light.Get()) Light->SetVisibility(false);
            Slot.Age = Slot.Duration;
        }
        else
        {
            const float Remain = 1.f - (Slot.Age / FMath::Max(0.01f, Slot.Duration));
            Slot.Light->SetIntensity(Slot.PeakIntensity * Remain * Remain);
        }
    }
    for (FScorch& Slot : Scorches)
    {
        if (Slot.Age >= Slot.Duration) continue;
        Slot.Age = Stop ? Slot.Duration : Slot.Age + Dt;
        if (Slot.Age >= Slot.Duration || !Slot.Disc.IsValid())
        {
            if (UStaticMeshComponent* Disc = Slot.Disc.Get()) Disc->SetVisibility(false);
            Slot.Age = Slot.Duration;
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaNiagaraPoolTest, "ModArena.FX.NiagaraPool",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaNiagaraPoolTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Isolated VFX test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());

    AArenaState* State = World->SpawnActor<AArenaState>();
    if (!TestNotNull(TEXT("ArenaState"), State)) return false;

    FArenaNiagaraPool Pool;
    TestTrue(TEXT("Authored Niagara weapon systems load"), Pool.EnsureAssets() && Pool.HasAssets());

    // Emit 120 mixed bursts (muzzle, impact, blast, tracer) and verify strict pool cap and zero collision.
    for (int32 I = 0; I < 120; ++I)
    {
        const FVector Pos(100.0 + I * 2.0, 0.0, 120.0);
        const bool Reduced = (I % 3) == 0;
        switch (I & 3)
        {
        case 0: Pool.SpawnMuzzle(State, Pos, FVector::ForwardVector, FLinearColor(1.f, 0.7f, 0.2f), 1.f, Reduced); break;
        case 1: Pool.SpawnImpact(State, Pos, FVector::UpVector, FLinearColor(0.2f, 0.9f, 1.f), 1.f, Reduced); break;
        case 2: Pool.SpawnBlast(State, Pos, FLinearColor(1.f, 0.35f, 0.05f), 1.2f, Reduced); break;
        default: Pool.SpawnTracer(State, Pos, Pos + FVector(600.0, 0.0, 0.0), FLinearColor(1.f, 0.8f, 0.3f), 1.f, Reduced); break;
        }
    }
    TestEqual(TEXT("Pool strictly bounded at Limit"), Pool.Entries.Num(), FArenaNiagaraPool::Limit);
    TestEqual(TEXT("Active count matches cap"), Pool.Active, FArenaNiagaraPool::Limit);
    for (const FArenaNiagaraPool::FEntry& E : Pool.Entries)
    {
        TestTrue(TEXT("Pooled Niagara component valid, visible, collision-free"),
            E.Comp.IsValid() && E.Comp->IsRegistered() && E.Comp->IsVisible() &&
            E.Comp->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    }

    // Real-time expiry retires all entries cleanly.
    Pool.Update(0.5f, false);
    TestEqual(TEXT("Real-time expiry retires pool"), Pool.Active, 0);
    for (const FArenaNiagaraPool::FEntry& E : Pool.Entries)
    {
        TestFalse(TEXT("Expired component hidden"), E.Comp.IsValid() && E.Comp->IsVisible());
    }

    // Stop / respawn / travel cancellation cleans immediately.
    Pool.SpawnBlast(State, FVector(0.0, 0.0, 100.0), FLinearColor::Red, 1.5f, false);
    TestEqual(TEXT("Single blast active"), Pool.Active, 1);
    Pool.Update(0.0f, true);
    TestEqual(TEXT("Stop clears active count"), Pool.Active, 0);
    for (const FArenaNiagaraPool::FEntry& E : Pool.Entries)
    {
        TestFalse(TEXT("Stopped component hidden"), E.Comp.IsValid() && E.Comp->IsVisible());
    }
    return !HasAnyErrors();
}
#endif
