#include "ArenaVFX.h"
#include "Core/ArenaLog.h"
#include "Core/ArenaGameState.h"
#include "ArenaGear.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"

namespace
{
static void BuildHollowTorusRing(UProceduralMeshComponent* Comp, float Radius, float TubeRadius, int32 MajorSegs, int32 MinorSegs)
{
    TArray<FVector> Verts;
    TArray<int32> Tris;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    for (int32 I = 0; I < MajorSegs; ++I)
    {
        const float U = (2.f * PI * I) / MajorSegs;
        const FVector CenterDir(FMath::Cos(U), FMath::Sin(U), 0.f);
        const FVector RingCenter = CenterDir * Radius;
        for (int32 J = 0; J < MinorSegs; ++J)
        {
            const float V = (2.f * PI * J) / MinorSegs;
            const FVector Out = CenterDir * FMath::Cos(V) + FVector::UpVector * FMath::Sin(V);
            Verts.Add(RingCenter + Out * TubeRadius);
            Normals.Add(Out);
            UVs.Add(FVector2D(float(I) / MajorSegs, float(J) / MinorSegs));
            Colors.Add(FLinearColor::White);
        }
    }
    for (int32 I = 0; I < MajorSegs; ++I)
    {
        const int32 INext = (I + 1) % MajorSegs;
        for (int32 J = 0; J < MinorSegs; ++J)
        {
            const int32 JNext = (J + 1) % MinorSegs;
            const int32 A = I * MinorSegs + J;
            const int32 B = INext * MinorSegs + J;
            const int32 C = INext * MinorSegs + JNext;
            const int32 D = I * MinorSegs + JNext;
            Tris.Add(A); Tris.Add(B); Tris.Add(C);
            Tris.Add(A); Tris.Add(C); Tris.Add(D);
        }
    }
    Comp->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
}
}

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
        SpawnShockwave(State, At, Tint, 145.f * FMath::Clamp(Scale, 0.7f, 3.5f),
            FMath::Clamp(0.24f + 0.08f * Scale, 0.24f, 0.58f), Scale >= 1.6f, false);
        if (Scale >= 1.0f && !SurfaceNormal.IsNearlyZero())
        {
            EmitScorch(State, At, SurfaceNormal, Scale);
        }
    }
}

void FArenaNiagaraPool::SpawnShockwave(AArenaState* State, const FVector& At, const FLinearColor& Tint,
                                       float MaxRadiusCm, float Duration, bool bDoubleRing, bool Reduced)
{
    if (Reduced || !IsValid(State) || State->GetNetMode() == NM_DedicatedServer || !State->Alloy) return;
    int32 Index = Shockwaves.IndexOfByPredicate([](const FShockwave& S) { return S.Age >= S.Duration; });
    if (Index == INDEX_NONE)
    {
        if (Shockwaves.Num() < ShockwaveLimit) Index = Shockwaves.AddDefaulted();
        else { Index = ShockCursor; ShockCursor = (ShockCursor + 1) % ShockwaveLimit; }
    }
    FShockwave& Slot = Shockwaves[Index];
    auto MakeRing = [&](TWeakObjectPtr<UProceduralMeshComponent>& CompRef, TWeakObjectPtr<UMaterialInstanceDynamic>& MatRef, float TubeR)
    {
        if (!CompRef.IsValid())
        {
            auto* M = NewObject<UProceduralMeshComponent>(State);
            M->SetMobility(EComponentMobility::Movable);
            M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            M->SetGenerateOverlapEvents(false);
            M->SetCanEverAffectNavigation(false);
            M->SetCastShadow(false);
            M->SetVisibleInRayTracing(false);
            BuildHollowTorusRing(M, 100.f, TubeR, 28, 8);
            auto* Mat = MatRef.IsValid() ? MatRef.Get() : UMaterialInstanceDynamic::Create(State->Alloy, M);
            if (Mat)
            {
                Mat->SetScalarParameterValue(TEXT("Metal"), 0.05f);
                Mat->SetScalarParameterValue(TEXT("Rough"), 0.15f);
                M->SetMaterial(0, Mat);
                if (!MatRef.IsValid()) MatRef = Mat;
            }
            M->RegisterComponent();
            CompRef = M;
        }
        else if (MatRef.IsValid())
        {
            CompRef->SetMaterial(0, MatRef.Get());
        }
    };
    MakeRing(Slot.RingA, Slot.RingMat, 3.6f);
    MakeRing(Slot.RingB, Slot.RingMat, 2.8f);
    MakeRing(Slot.RingC, Slot.CoreMat, 2.2f);
    const FLinearColor CoreTint = FMath::Lerp(Tint, FLinearColor::White, 0.65f);
    if (Slot.CoreMat.IsValid())
    {
        Slot.CoreMat->SetVectorParameterValue(TEXT("Tint"), CoreTint);
        Slot.CoreMat->SetScalarParameterValue(TEXT("Glow"), 12.f);
    }
    if (Slot.RingMat.IsValid())
    {
        Slot.RingMat->SetVectorParameterValue(TEXT("Tint"), Tint);
        Slot.RingMat->SetScalarParameterValue(TEXT("Glow"), 10.f);
    }
    Slot.Center = At;
    Slot.MaxRadius = FMath::Clamp(MaxRadiusCm, 40.f, 750.f);
    Slot.Duration = FMath::Clamp(Duration, 0.14f, 0.75f);
    Slot.PeakGlow = bDoubleRing ? 11.f : 8.f;
    Slot.bDoubleRing = bDoubleRing;
    Slot.Age = 0.f;
    if (auto* M = Slot.RingA.Get()) { M->SetWorldLocationAndRotation(At, FRotator(14.f, 0.f, 8.f)); M->SetWorldScale3D(FVector(0.18f)); M->SetVisibility(true); }
    if (auto* M = Slot.RingB.Get()) { M->SetWorldLocationAndRotation(At, FRotator(-58.f, 35.f, 42.f)); M->SetWorldScale3D(FVector(0.15f)); M->SetVisibility(bDoubleRing); }
    if (auto* M = Slot.RingC.Get()) { M->SetWorldLocationAndRotation(At, FRotator(64.f, -45.f, -24.f)); M->SetWorldScale3D(FVector(0.12f)); M->SetVisibility(bDoubleRing); }
}

void FArenaNiagaraPool::SpawnSmokePuff(AArenaState* State, const FVector& At, const FVector& DriftDir,
                                       const FLinearColor& Tint, float Scale, bool Reduced)
{
    if (Reduced || !IsValid(State) || State->GetNetMode() == NM_DedicatedServer || !State->Sphere || !State->Alloy) return;
    int32 Index = Smokes.IndexOfByPredicate([](const FSmokePuff& S) { return S.Age >= S.Duration; });
    if (Index == INDEX_NONE)
    {
        if (Smokes.Num() < SmokeLimit) Index = Smokes.AddDefaulted();
        else { Index = SmokeCursor; SmokeCursor = (SmokeCursor + 1) % SmokeLimit; }
    }
    FSmokePuff& Slot = Smokes[Index];
    if (!Slot.Puff.IsValid())
    {
        auto* M = NewObject<UStaticMeshComponent>(State);
        M->SetStaticMesh(State->Sphere);
        M->SetMobility(EComponentMobility::Movable);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetGenerateOverlapEvents(false);
        M->SetCanEverAffectNavigation(false);
        M->SetCastShadow(false);
        M->SetVisibleInRayTracing(false);
        auto* Mat = UMaterialInstanceDynamic::Create(State->Alloy, M);
        if (Mat)
        {
            Mat->SetScalarParameterValue(TEXT("Metal"), 0.0f);
            Mat->SetScalarParameterValue(TEXT("Rough"), 0.25f);
            M->SetMaterial(0, Mat);
        }
        M->RegisterComponent();
        Slot.Puff = M;
        Slot.Mat = Mat;
    }
    // Sleek glowing exhaust ember streak (elongated along travel dir, shrinking cleanly — never a gray ping-pong ball).
    const bool bIsEnergy = (Tint.G > 0.7f || Tint.B > 0.7f);
    const FLinearColor EmberTint = bIsEnergy ? Tint : FLinearColor(1.f, 0.52f, 0.10f);
    Slot.PeakGlow = bIsEnergy ? 5.5f : 7.5f;
    if (Slot.Mat.IsValid())
    {
        Slot.Mat->SetVectorParameterValue(TEXT("Tint"), EmberTint);
        Slot.Mat->SetScalarParameterValue(TEXT("Glow"), Slot.PeakGlow);
    }
    const FVector BackDir = DriftDir.IsNearlyZero() ? FVector(-1, 0, 0) : DriftDir.GetSafeNormal();
    const FVector Jitter(FMath::FRandRange(-4.f, 4.f), FMath::FRandRange(-4.f, 4.f), FMath::FRandRange(-3.f, 5.f));
    Slot.Origin = At + Jitter;
    Slot.Drift = BackDir * 75.0 + FVector(0.0, 0.0, 18.0);
    Slot.AlignRot = BackDir.Rotation();
    Slot.StartScale = 0.024f * FMath::Clamp(Scale, 0.4f, 1.8f);
    Slot.EndScale = 0.003f;
    Slot.Duration = 0.20f;
    Slot.Age = 0.f;
    if (auto* M = Slot.Puff.Get())
    {
        M->SetWorldLocationAndRotation(Slot.Origin, Slot.AlignRot);
        M->SetWorldScale3D(FVector(Slot.StartScale * 4.2f, Slot.StartScale * 0.75f, Slot.StartScale * 0.75f));
        M->SetVisibility(true);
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
    // Directional exhaust streak via Tracer system (aligned along exhaust dir, never vertical impact pills).
    const FRotator Rot = BackwardDir.IsNearlyZero() ? FRotator::ZeroRotator : BackwardDir.Rotation();
    Emit(State, EKind::Tracer, At, Rot, Tint, Scale * 0.12f, 0.12f);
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
    UWorld* World = State->GetWorld();
    if (!World) return;
    const FVector N = Normal.GetSafeNormal();
    if (N.IsNearlyZero()) return;
    // Only stamp scorch marks onto real static world geometry — NEVER spawn floating black orbs/discs on player hits or midair blasts!
    FHitResult SurfaceHit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaBlastScorch), false);
    if (!World->LineTraceSingleByChannel(SurfaceHit, At + N * 12.0, At - N * 22.0, ECC_WorldStatic, Params) || !SurfaceHit.bBlockingHit)
    {
        return;
    }
    const FVector SurfN = SurfaceHit.ImpactNormal.GetSafeNormal();
    if (SurfN.IsNearlyZero()) return;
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
            Mat->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.025f, 0.024f, 0.022f));
            Mat->SetScalarParameterValue(TEXT("Metal"), 0.02f);
            Mat->SetScalarParameterValue(TEXT("Rough"), 0.98f);
            Mat->SetScalarParameterValue(TEXT("Glow"), 0.0f);
            Disc->SetMaterial(0, Mat);
        }
        Disc->RegisterComponent();
        Slot.Disc = Disc;
    }
    UStaticMeshComponent* Disc = Slot.Disc.Get();
    const float Radius = FMath::Clamp(Scale, 0.6f, 1.5f) * 0.48f;
    // Snap strictly flush to the traced static wall/floor surface so it never floats in midair.
    Disc->SetWorldLocationAndRotation(FVector(SurfaceHit.ImpactPoint) + SurfN * 0.45, SurfN.Rotation());
    Disc->SetWorldScale3D(FVector(0.008f, Radius, Radius));
    Disc->SetVisibility(true);
    Slot.Age = 0.f;
    Slot.Duration = 14.f;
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
    for (FShockwave& Slot : Shockwaves)
    {
        if (Slot.Age >= Slot.Duration) continue;
        Slot.Age = Stop ? Slot.Duration : Slot.Age + Dt;
        if (Slot.Age >= Slot.Duration || !Slot.RingA.IsValid())
        {
            if (auto* M = Slot.RingA.Get()) M->SetVisibility(false);
            if (auto* M = Slot.RingB.Get()) M->SetVisibility(false);
            if (auto* M = Slot.RingC.Get()) M->SetVisibility(false);
            Slot.Age = Slot.Duration;
            continue;
        }
        const float T = FMath::Clamp(Slot.Age / FMath::Max(0.01f, Slot.Duration), 0.f, 1.f);
        const float Ease = 1.f - FMath::Pow(1.f - T, 2.5f);
        const float Fade = FMath::Square(1.f - T);
        // Hollow torus rings (base radius = 100cm): scale directly by Radius / 100cm, thinning gently with age!
        const float RingScale = (Slot.MaxRadius * (0.18f + 0.85f * Ease)) * 0.01f;
        const float TubeThin = FMath::Max(0.35f, 1.15f * (1.f - 0.65f * T));
        if (auto* M = Slot.RingA.Get())
        {
            M->SetWorldScale3D(FVector(RingScale, RingScale, RingScale * TubeThin));
            M->AddWorldRotation(FRotator(0.f, Dt * 160.f, 0.f));
        }
        if (Slot.bDoubleRing && Slot.RingB.IsValid())
        {
            Slot.RingB->SetWorldScale3D(FVector(RingScale * 0.88f, RingScale * 0.88f, RingScale * TubeThin));
            Slot.RingB->AddWorldRotation(FRotator(Dt * 130.f, -Dt * 185.f, 0.f));
        }
        if (Slot.bDoubleRing && Slot.RingC.IsValid())
        {
            Slot.RingC->SetWorldScale3D(FVector(RingScale * 0.62f, RingScale * 0.62f, RingScale * TubeThin));
            Slot.RingC->AddWorldRotation(FRotator(-Dt * 170.f, Dt * 140.f, Dt * 90.f));
        }
        if (Slot.CoreMat.IsValid()) Slot.CoreMat->SetScalarParameterValue(TEXT("Glow"), Slot.PeakGlow * 1.25f * Fade);
        if (Slot.RingMat.IsValid()) Slot.RingMat->SetScalarParameterValue(TEXT("Glow"), Slot.PeakGlow * Fade);
    }
    for (FSmokePuff& Slot : Smokes)
    {
        if (Slot.Age >= Slot.Duration) continue;
        Slot.Age = Stop ? Slot.Duration : Slot.Age + Dt;
        if (Slot.Age >= Slot.Duration || !Slot.Puff.IsValid())
        {
            if (auto* M = Slot.Puff.Get()) M->SetVisibility(false);
            Slot.Age = Slot.Duration;
            continue;
        }
        const float T = FMath::Clamp(Slot.Age / FMath::Max(0.01f, Slot.Duration), 0.f, 1.f);
        const float S = FMath::Lerp(Slot.StartScale, Slot.EndScale, T);
        Slot.Puff->SetWorldLocation(Slot.Origin + Slot.Drift * T);
        Slot.Puff->SetWorldScale3D(FVector(FMath::Max(0.004f, S * 4.2f), FMath::Max(0.002f, S * 0.75f), FMath::Max(0.002f, S * 0.75f)));
        if (Slot.Mat.IsValid()) Slot.Mat->SetScalarParameterValue(TEXT("Glow"), Slot.PeakGlow * (1.f - T) * (1.f - T));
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
