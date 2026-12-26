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
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/App.h"

namespace
{
static bool CanRenderVFX(const AArenaState* State)
{
    return IsValid(State) &&
           State->GetNetMode() != NM_DedicatedServer &&
           FApp::CanEverRender() &&
           !GUsingNullRHI;
}

static TMap<TWeakObjectPtr<AArenaState>, TUniquePtr<FArenaNiagaraPool>>& SharedPools()
{
    static TMap<TWeakObjectPtr<AArenaState>, TUniquePtr<FArenaNiagaraPool>> Pools;
    return Pools;
}

static void PruneSharedPools(TMap<TWeakObjectPtr<AArenaState>, TUniquePtr<FArenaNiagaraPool>>& Pools)
{
    for (auto It = Pools.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid()) It.RemoveCurrent();
    }
}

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
        TEXT("/Game/Effects/VFX/NS_WeaponImpact.NS_WeaponImpact"),
        TEXT("/Game/Effects/VFX/NS_WeaponBlast.NS_WeaponBlast"),
        TEXT("/Game/Effects/VFX/NS_WeaponMuzzle.NS_WeaponMuzzle"),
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
    // Preserve backward compatibility for partial/headless loads that only supply Impact & Blast.
    return Systems[int32(EKind::Impact)].IsValid() &&
           Systems[int32(EKind::Blast)].IsValid();
}

bool FArenaNiagaraPool::HasAsset(EKind Kind) const
{
    const int32 Idx = int32(Kind);
    return Idx >= 0 && Idx < int32(EKind::Count) && Systems[Idx].IsValid();
}

bool FArenaNiagaraPool::HasAllAssets() const
{
    for (int32 I = 0; I < int32(EKind::Count); ++I)
    {
        if (!Systems[I].IsValid()) return false;
    }
    return true;
}

FArenaNiagaraPool* FArenaNiagaraPool::SharedForState(AArenaState* State)
{
    if (!CanRenderVFX(State)) return nullptr;
    auto& Pools = SharedPools();
    PruneSharedPools(Pools);
    TUniquePtr<FArenaNiagaraPool>& Slot = Pools.FindOrAdd(State);
    if (!Slot) Slot = MakeUnique<FArenaNiagaraPool>();
    return Slot.Get();
}

void FArenaNiagaraPool::UpdateSharedForState(AArenaState* State, float Dt, bool Stop)
{
    auto& Pools = SharedPools();
    PruneSharedPools(Pools);
    if (!IsValid(State)) return;
    if (TUniquePtr<FArenaNiagaraPool>* Slot = Pools.Find(State))
    {
        if (*Slot) (*Slot)->Update(Dt, Stop);
        if (Stop) Pools.Remove(State);
    }
}

void FArenaNiagaraPool::Emit(AArenaState* State, EKind Kind, const FVector& At, const FRotator& Rot,
                             const FLinearColor& Tint, float Scale, float Duration,
                             const FVector* EndPoint, float LengthCm)
{
    if (!IsValid(State) || State->GetNetMode() == NM_DedicatedServer) return;
    EnsureAssets();
    const int32 KindIdx = int32(Kind);
    if (KindIdx < 0 || KindIdx >= int32(EKind::Count)) return;
    UNiagaraSystem* Asset = Systems[KindIdx].Get();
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
    if (EndPoint)
    {
        Comp->SetVariableVec3(TEXT("End"), *EndPoint);
        Comp->SetVariableVec3(TEXT("User.End"), *EndPoint);
    }
    if (LengthCm > 0.f)
    {
        Comp->SetVariableFloat(TEXT("Length"), LengthCm);
        Comp->SetVariableFloat(TEXT("User.Length"), LengthCm);
    }
    Comp->SetVisibility(true);
    Comp->Activate(true);

    if (WasInactive) ++Active;
    Slot.Age = 0.f;
    Slot.Duration = FMath::Max(0.05f, Duration);
}

void FArenaNiagaraPool::SpawnImpact(AArenaState* State, const FVector& At, const FVector& Normal,
                                    const FLinearColor& Tint, float Scale, bool Reduced)
{
    const float S = Scale * (Reduced ? 0.45f : 1.0f);
    const FRotator Rot = Normal.IsNearlyZero() ? FRotator::ZeroRotator : Normal.Rotation();
    Emit(State, EKind::Impact, At + Normal * 2.0, Rot, Tint, S * 0.30f, Reduced ? 0.14f : 0.24f);
}

void FArenaNiagaraPool::SpawnMuzzle(AArenaState* State, const FVector& At, const FRotator& Rot,
                                    const FLinearColor& Tint, float Scale, bool Reduced)
{
    if (!CanRenderVFX(State)) return;
    const float S = FMath::Clamp(Scale, 0.10f, 3.0f) * (Reduced ? 0.45f : 1.0f);
    Emit(State, EKind::Muzzle, At, Rot, Tint, S * 0.48f, Reduced ? 0.06f : 0.11f);
}

void FArenaNiagaraPool::SpawnTracer(AArenaState* State, const FVector& From, const FVector& To,
                                    const FLinearColor& Tint, float Scale, bool Reduced)
{
    if (!CanRenderVFX(State)) return;
    const FVector Delta = To - From;
    const float Dist = Delta.Size();
    if (!FMath::IsFinite(Dist) || Dist < 20.f) return;
    if (Reduced && Dist < 80.f) return;
    const float S = FMath::Clamp(Scale, 0.10f, 3.0f) * (Reduced ? 0.45f : 1.0f);
    Emit(State, EKind::Tracer, From, Delta.Rotation(), Tint, S * 0.55f, Reduced ? 0.06f : 0.12f, &To, Dist);
}

void FArenaNiagaraPool::SpawnAbilityPulse(AArenaState* State, const FVector& At, const FVector& TargetOrDir,
                                          const FLinearColor& Tint, float Scale, FName KindTag, bool Reduced)
{
    if (!CanRenderVFX(State)) return;
    const float ClampedScale = FMath::Clamp(Scale, 0.10f, 3.0f);

    static const FName TagDispenserBeam(TEXT("DispenserBeam"));
    static const FName TagTeleVortex(TEXT("TeleVortex"));
    static const FName TagSentrySmoke(TEXT("SentrySmoke"));
    static const FName TagSentryLaser(TEXT("SentryLaser"));
    static const FName TagMedicBeam(TEXT("MedicBeam"));
    static const FName TagInfectionHaze(TEXT("InfectionHaze"));
    static const FName TagDisguisePuff(TEXT("DisguisePuff"));

    if (KindTag == TagDispenserBeam)
    {
        if (Reduced) return;
        const FVector Delta = TargetOrDir - At;
        const float Dist = Delta.Size();
        if (!FMath::IsFinite(Dist) || Dist < 16.f || !State->Sphere || !State->Alloy) return;
        // A source particle alone cannot show who received the transfer.
        int32 Index = SupplyLinks.IndexOfByPredicate([](const FSupplyLink& L){ return L.Remaining <= 0.f; });
        if (Index == INDEX_NONE)
        {
            if (SupplyLinks.Num() >= Limit) return;
            Index = SupplyLinks.AddDefaulted();
        }
        auto& Link = SupplyLinks[Index];
        if (!Link.Shape.IsValid())
        {
            auto* Mesh = NewObject<UStaticMeshComponent>(State);
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetCastShadow(false);
            Mesh->SetVisibleInRayTracing(false);
            Mesh->SetVisibility(false);
            Mesh->SetStaticMesh(State->Sphere);
            Link.Material = Mesh->CreateDynamicMaterialInstance(0,State->Alloy);
            Mesh->RegisterComponent();
            Link.Shape = Mesh;
        }
        if (!Link.Material.IsValid()) return;
        Link.Remaining = .18f;
        Link.Width = .017f * ClampedScale;
        Link.Start = At;
        Link.Material->SetVectorParameterValue(TEXT("Tint"),Tint);
        Link.Material->SetScalarParameterValue(TEXT("Glow"),7.f);
        Link.Shape->SetWorldTransform(FTransform(Delta.Rotation(),At + Delta * .5,
                                                FVector(Dist * .01,Link.Width,Link.Width)));
        Link.Shape->SetVisibility(true);
        return;
    }
    if (KindTag == TagTeleVortex)
    {
        SpawnShockwave(State, At, Tint, FMath::Clamp(72.f * ClampedScale, 40.f, 180.f), 0.38f, false, Reduced, FVector::UpVector);
        return;
    }
    if (KindTag == TagSentrySmoke)
    {
        const FVector Dir = TargetOrDir.IsNearlyZero() ? FVector::UpVector : TargetOrDir.GetSafeNormal();
        SpawnSmokePuff(State, At, Dir, Tint, FMath::Clamp(ClampedScale, 0.2f, 1.4f), Reduced, false);
        return;
    }
    if (KindTag == TagSentryLaser)
    {
        if (Reduced) return;
        const FVector Delta = TargetOrDir - At;
        const float Dist = Delta.Size();
        if (FMath::IsFinite(Dist) && Dist >= 16.f)
            Emit(State, EKind::Tracer, At, Delta.Rotation(), Tint, ClampedScale * 0.38f, 0.07f, &TargetOrDir, Dist);
        return;
    }
    if (KindTag == TagMedicBeam)
    {
        const FVector Delta = TargetOrDir - At;
        const float Dist = Delta.Size();
        if (FMath::IsFinite(Dist) && Dist >= 16.f)
            Emit(State, EKind::Tracer, At, Delta.Rotation(), Tint, ClampedScale * (Reduced ? 0.35f : 0.72f),
                 Reduced ? 0.10f : 0.20f, &TargetOrDir, Dist);
        return;
    }
    if (KindTag == TagInfectionHaze)
    {
        SpawnSmokePuff(State, At, FVector::UpVector, Tint, FMath::Clamp(ClampedScale, 0.3f, 1.5f), Reduced, false);
        if (!Reduced) Emit(State, EKind::Impact, At, FRotator::ZeroRotator, Tint, ClampedScale * 0.45f, 0.26f);
        return;
    }
    if (KindTag == TagDisguisePuff)
    {
        if (Reduced) return;
        for (int32 I = 0; I < 3; ++I)
        {
            const float Angle = (UE_TWO_PI * I) / 3.f;
            const FVector Drift(FMath::Cos(Angle), FMath::Sin(Angle), 0.65f);
            SpawnSmokePuff(State, At + FVector(0, 0, 6.f * I), Drift, Tint, ClampedScale * 0.78f, false, false);
        }
        Emit(State, EKind::Impact, At + FVector(0, 0, 12), FRotator::ZeroRotator, Tint, ClampedScale * 0.55f, 0.24f);
        return;
    }
    const FRotator Rot = TargetOrDir.IsNearlyZero() ? FRotator::ZeroRotator : TargetOrDir.Rotation();
    Emit(State, EKind::Impact, At, Rot, Tint, ClampedScale * (Reduced ? 0.4f : 0.7f), Reduced ? 0.12f : 0.22f);
}

void FArenaNiagaraPool::SpawnBlast(AArenaState* State, const FVector& At, const FLinearColor& Tint,
                                   float Scale, bool Reduced, float SoundScale, ArenaTimbre::EBlast SoundKind)
{
    const float S = Scale * (Reduced ? 0.50f : 1.0f);
    Emit(State, EKind::Blast, At, FRotator::ZeroRotator, Tint, S * 1.02f, Reduced ? 0.22f : 0.42f);
    if (IsValid(State))
    {
        if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
        {
            Pool->PlayExplosion(At, Scale * SoundScale, SoundKind);
        }
    }
    // Conventional blasts use the particle system above. Only explicit
    // energy abilities request a geometric wave.
    if (!Reduced) EmitBlastLight(State, At, Tint, Scale);
}

void FArenaNiagaraPool::SpawnShockwave(AArenaState* State, const FVector& At, const FLinearColor& Tint,
                                       float MaxRadiusCm, float Duration, bool bDoubleRing, bool Reduced, FVector SurfaceNormal)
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
    Slot.bSurfaceAligned = !SurfaceNormal.IsNearlyZero();
    const FRotator Plane = Slot.bSurfaceAligned ? FRotationMatrix::MakeFromZ(SurfaceNormal).Rotator() : FRotator(14.f, 0.f, 8.f);
    Slot.Age = 0.f;
    if (auto* M = Slot.RingA.Get()) { M->SetWorldLocationAndRotation(At, Plane); M->SetWorldScale3D(FVector(0.18f)); M->SetVisibility(true); }
    if (auto* M = Slot.RingB.Get()) { M->SetWorldLocationAndRotation(At, FRotator(-58.f, 35.f, 42.f)); M->SetWorldScale3D(FVector(0.15f)); M->SetVisibility(bDoubleRing); }
    if (auto* M = Slot.RingC.Get()) { M->SetWorldLocationAndRotation(At, FRotator(64.f, -45.f, -24.f)); M->SetWorldScale3D(FVector(0.12f)); M->SetVisibility(bDoubleRing); }
}

void FArenaNiagaraPool::SpawnBlastDust(AArenaState* State,FVector At,FVector Normal,bool Rocket)
{
    // Uneven jets of dust roll away from the surface and outlast the flame.
    for(int32 I=0;I<(Rocket?8:6);++I){
        FVector Side=FMath::VRand();
        Side=FVector::VectorPlaneProject(Side,Normal).GetSafeNormal();
        const FVector Dir=(Side+Normal*FMath::FRandRange(.12f,.78f)).GetSafeNormal();
        const float Spread=Rocket?1.35f:1.f;
        const FVector Origin=At+Normal*7.+Dir*FMath::FRandRange(16.f,44.f)*Spread;
        SpawnSmokePuff(State,Origin,Dir,FLinearColor(.19f,.16f,.13f),
            FMath::FRandRange(.92f,1.65f)*Spread,false,true);
    }
}

bool FArenaNiagaraPool::SpawnSmokePuff(AArenaState* State, const FVector& At, const FVector& DriftDir,
                                       const FLinearColor& Tint, float Scale, bool Reduced, bool BlastDust)
{
    if (Reduced || !IsValid(State) || State->GetNetMode() == NM_DedicatedServer) return false;
    int32 Index = Smokes.IndexOfByPredicate([](const FSmokePuff& S) { return S.Age >= S.Duration; });
    if (Index == INDEX_NONE)
    {
        if (Smokes.Num() < SmokeLimit) Index = Smokes.AddDefaulted();
        else { Index = SmokeCursor; SmokeCursor = (SmokeCursor + 1) % SmokeLimit; }
    }
    FSmokePuff& Slot = Smokes[Index];
    if (!Slot.Puff.IsValid())
    {
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Vapor = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/VFX/M_ProjectileVapor.M_ProjectileVapor"));
        if (!Plane || !Vapor) return false;
        auto* M = NewObject<UStaticMeshComponent>(State);
        M->SetStaticMesh(Plane);
        M->SetMobility(EComponentMobility::Movable);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetGenerateOverlapEvents(false);
        M->SetCanEverAffectNavigation(false);
        M->SetCastShadow(false);
        M->SetVisibleInRayTracing(false);
        M->SetVisibility(false);
        auto* Mat = UMaterialInstanceDynamic::Create(Vapor, M);
        M->SetMaterial(0, Mat);
        M->RegisterComponent();
        Slot.Puff = M;
        Slot.Mat = Mat;
    }
    Slot.Puff->SetVisibility(false);
    Slot.Spin = FMath::FRandRange(-PI, PI);
    Slot.Mat->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 32.f));
    Slot.Mat->SetVectorParameterValue(TEXT("Tint"), Tint);
    Slot.Mat->SetScalarParameterValue(TEXT("Glow"), .84f);
    Slot.Origin = At;
    Slot.Drift = DriftDir.GetSafeNormal() * 26. + FVector(0.,0.,38.) + FMath::VRand() * 12.;
    Slot.StartScale = .36f * Scale;
    Slot.EndScale = .95f * Scale;
    Slot.Opacity = .66f * FMath::Min(1.f, Scale);
    Slot.Duration = .48f;
    if(BlastDust){
        Slot.Duration=FMath::FRandRange(.55f,.84f);
        Slot.Drift=DriftDir*FMath::FRandRange(98.f,168.f)+FVector::UpVector*44.;
        Slot.EndScale=Scale*1.4f;
        Slot.Opacity=.84f;
    }
    Slot.Age = 0.f;
    return true;
}

void FArenaNiagaraPool::EmitBlastLight(AArenaState* State, const FVector& At, const FLinearColor& Tint, float Scale, bool bIon)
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
    const FLinearColor FlashColor = bIon ? Tint : FMath::Lerp(Tint, FLinearColor(1.f, 0.62f, 0.22f), 0.55f);
    // Scale the ion source in candelas with squared standoff so the hit
    // stays blue on the surface without bleaching the shooter's gloves.
    // Keep the contact inside the lit radius even at minimum size.
    Slot.PeakIntensity = bIon ? 46.5f * FMath::Square(Scale) : 75.f * FMath::Clamp(Scale, 0.6f, 2.0f);
    Slot.Duration = bIon ? .105f : .28f;
    Slot.Age = 0.f;
    Light->SetWorldLocation(At);
    Light->SetLightColor(FlashColor);
    Light->SetAttenuationRadius(bIon ? FMath::Max(110.f * Scale, 665.f * FMath::Square(Scale))
                                     : 950.f * FMath::Clamp(Scale, 0.7f, 1.8f));
    Light->SetIntensity(Slot.PeakIntensity);
    Light->SetVisibility(true);
}

void FArenaNiagaraPool::Update(float Dt, bool Stop)
{
    UpdateBursts(Dt, Stop);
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
    for (auto& Link : SupplyLinks)
    {
        if (Link.Remaining <= 0.f) continue;
        Link.Remaining = Stop ? 0.f : FMath::Max(0.f,Link.Remaining-Dt);
        if (!Link.Shape.IsValid()) continue;
        if (Link.Remaining <= 0.f || !Link.Material.IsValid()) Link.Shape->SetVisibility(false);
        else
        {
            const float Fade = FMath::Min(1.f,Link.Remaining / .09f);
            const float Width = Link.Width * Fade;
            Link.Shape->SetWorldScale3D(FVector(Link.Shape->GetComponentScale().X,Width,Width));
            Link.Material->SetScalarParameterValue(TEXT("Glow"),7.f * Fade);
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
            if (!Slot.bSurfaceAligned) M->AddWorldRotation(FRotator(0.f, Dt * 160.f, 0.f));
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
        const auto* PC = Slot.Puff->GetWorld()->GetFirstPlayerController();
        const auto* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
        const FVector At = Slot.Origin + Slot.Drift * T;
        const FVector Facing = Camera ? (Camera->GetCameraLocation()-At).GetSafeNormal() : FVector::UnitX();
        const FQuat Spin(FVector::UnitZ(), Slot.Spin + T * .7f);
        Slot.Puff->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Facing).ToQuat() * Spin, At, FVector(S)));
        Slot.Mat->SetScalarParameterValue(TEXT("Age"), T);
        Slot.Mat->SetScalarParameterValue(TEXT("OpacityScale"), Slot.Opacity * FMath::Square(1.f - T));
        Slot.Puff->SetVisibility(true);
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

    // Test the full contact path before the pool stress test. Neither cue
    // should leave a solid mesh at the hit point, even after a frame hitch.
    TArray<UStaticMeshComponent*> Before, After;
    State->GetComponents(Before);
    Pool.SpawnImpact(State, FVector::ZeroVector, FVector::UpVector, FLinearColor::Yellow, 1.f, false);
    Pool.SpawnBlast(State, FVector::ZeroVector, FLinearColor::Red, 1.5f, false);
    Pool.Update(1.f, false);
    State->GetComponents(After);
    TestEqual(TEXT("No impact sphere geometry"), After.Num(), Before.Num());
    TestEqual(TEXT("Contact effects timed out"), Pool.Active, 0);
    TestTrue(TEXT("Conventional blasts have no expanding rings"), Pool.Shockwaves.IsEmpty());

    // Emit 120 alternating impact and blast bursts and verify strict pool cap and zero collision.
    for (int32 I = 0; I < 120; ++I)
    {
        const FVector Pos(100.0 + I * 2.0, 0.0, 120.0);
        const bool Reduced = (I % 3) == 0;
        if(I%2) Pool.SpawnImpact(State, Pos, FVector::UpVector, FLinearColor(.2f,.9f,1.f), 1.f, Reduced);
        else Pool.SpawnBlast(State, Pos, FLinearColor(1.f,.35f,.05f), 1.2f, Reduced);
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

    // Verify new Niagara methods safely handle nullrhi / headless contexts without overflowing or failing.
    if (GUsingNullRHI || !FApp::CanEverRender())
    {
        TestNull(TEXT("SharedForState no-ops on nullrhi"), FArenaNiagaraPool::SharedForState(State));
        Pool.SpawnMuzzle(State, FVector::ZeroVector, FRotator::ZeroRotator, FLinearColor::Yellow, 1.f, false);
        Pool.SpawnTracer(State, FVector::ZeroVector, FVector(400, 0, 0), FLinearColor::Yellow, 1.f, false);
        Pool.SpawnAbilityPulse(State, FVector::ZeroVector, FVector(200, 0, 0), FLinearColor::Green, 1.f, TEXT("MedicBeam"), false);
        TestEqual(TEXT("NullRHI new methods leave Active at zero"), Pool.Active, 0);
    }
    return !HasAnyErrors();
}
#endif
