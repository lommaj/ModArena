#include "ArenaProjectileArt.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaMode.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ArenaVFX.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Core/ArenaGameState.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"
#endif
#if WITH_EDITOR
namespace ArenaReactionReel {
    void ObserveWispMesh(UStaticMeshComponent* Mesh);
    void ObserveLaunch(UStaticMeshComponent* Mesh, const USceneComponent* Visible, uint8 Form,bool Right);
}
#endif
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"

namespace ArenaProjectileArt
{
// A detachable beacon changes lenses on release. Preserve the angle at
// which the player saw the loaded face, then level it during free flight.
struct FDiscPose
{
    TWeakObjectPtr<const UStaticMeshComponent> Mounted;
    FQuat Start=FQuat::Identity;
    double Size=1.,Time=0.;
    TOptional<FVector> Floor;

    // A predicted position can advance beyond a floor before its planted
    // snapshot arrives. Hold only the picture, never the replicated path.
    bool CatchFloor(UWorld& World,const FVector& From,FVector& To)
    {
        constexpr double Seat=1.5;
        if(Floor.IsSet() && To.Z>Floor->Z) Floor.Reset();
        if(Floor.IsSet()){
            To=Floor.GetValue()+FVector::UpVector*Seat;
            return true;
        }
        if(To.Z>=From.Z) return false;
        // Foundry uses movable world-dynamic panels for its solid floors.
        // Characters must neither catch the disc nor mask a floor behind them.
        FCollisionObjectQueryParams Objects;
        Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
        Objects.AddObjectTypesToQuery(ECC_WorldStatic);
        const auto Surface=[&](const FVector& A,const FVector& B,FVector& Point){
            TArray<FHitResult> Hits;
            World.LineTraceMultiByObjectType(Hits,A,B,Objects,FCollisionQueryParams(SCENE_QUERY_STAT(DiscFloor),false));
            for(const auto& Hit:Hits){
                const auto* C=Hit.GetComponent();
                if(!C || C->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Block ||
                   (C->GetCollisionObjectType()!=ECC_WorldStatic && !Cast<AArenaState>(C->GetOwner()))) continue;
                if(!Hit.ImpactNormal.Equals(FVector::UpVector,.001)) return false;
                Point=Hit.ImpactPoint;
                return true;
            }
            return false;
        };
        FVector Point;
        // Only latch a true crossing. A rim just skimming a ledge can
        // clear it on the next frame, so lift that sample vertically.
        if(Surface(From,To,Point)) Floor=Point;
        else if(!Surface(To,To-FVector::UpVector*Seat,Point)) return false;
        To=Point+FVector::UpVector*Seat;
        return true;
    }

    void Release(const UStaticMeshComponent& Part,const FMinimalViewInfo* View=nullptr)
    {
        Start=Part.GetComponentQuat();
        Size=Part.GetComponentScale().GetAbsMax();
        if(!View) return;
        const FVector P=Part.GetComponentTransform().TransformPosition(FVector(20.,0.,.5));
        const FVector Q=View->TransformWorldToFirstPerson(P,false);
        const FVector Across=View->Rotation.RotateVector(FVector::RightVector);
        Size*=FVector::Dist(Q,View->TransformWorldToFirstPerson(P+Across,false));
        // The shorter first-person lens displaces the off-axis ray. Swing
        // the whole rigid disc between those rays without shearing its rim.
        Start=FQuat::FindBetweenNormals((P-View->Location).GetSafeNormal(),
            (Q-View->Location).GetSafeNormal())*Start;
    }

    FQuat Rotation(double Now,double Travel) const
    {
        const FQuat Level=FQuat::FindBetweenNormals(Start.GetUpVector(),FVector::UpVector);
        const FQuat Spin(FVector::UpVector,FMath::DegreesToRadians(540.*(Now-Time)));
        return FQuat::Slerp(FQuat::Identity,Level,Travel)*Start*Spin;
    }
};

// The player can fire before camera update, arm sway and recoil have ticked.
// Keep a weak, one-frame reference to the drawn barrel. No projectile follows
// the shooter on subsequent frames, even when the simulation array relocates.
struct FOwnerPose
{
    TWeakObjectPtr<UStaticMeshComponent> Shell;
    TWeakObjectPtr<const UStaticMeshComponent> Barrel;
    FVector Offset=FVector::ZeroVector;
    FVector Tip;
    FDelegateHandle Hook;
    TSharedPtr<FDiscPose> Disc;
    ~FOwnerPose(){ if(Hook.IsValid()) FWorldDelegates::OnWorldPostActorTick.Remove(Hook); }

    void Finish(UWorld* World,ELevelTick,float)
    {
        auto* Mesh=Shell.Get();
        if(!Mesh || Mesh->GetWorld()!=World) return;
        FWorldDelegates::OnWorldPostActorTick.Remove(Hook);
        Hook.Reset();
        const auto* PC=World->GetFirstPlayerController();
        const auto* Part=Barrel.Get();
        if(!Part || !Part->IsVisible() || !PC || !PC->PlayerCameraManager || PC->GetViewTarget()!=Part->GetOwner()) return;
        const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
        const FVector Updated=View.TransformWorldToFirstPerson(
            Part->GetComponentTransform().TransformPosition(Offset),false);
        if(!Updated.ContainsNaN() && FVector::DistSquared(Updated,Tip)<FMath::Square(30.)){
            Tip=Updated;
            Mesh->SetWorldLocation(Tip);
            if(Disc && Disc->Mounted.IsValid()){
                Disc->Release(*Disc->Mounted.Get(),&View);
                Mesh->SetWorldRotation(Disc->Start);
                for(USceneComponent* Child:Mesh->GetAttachChildren())
                    if(Child && Child->ComponentHasTag(TEXT("ArenaBeaconPivot")))
                        Child->SetWorldScale3D(FVector(Disc->Size));
            }
        }
    }
};

namespace
{
struct FMeshBuilder
{
    TArray<FVector> V;
    TArray<int32> T;
    TArray<FVector> N;
    TArray<FVector2D> UV;
    TArray<FLinearColor> C;

    void AddQuad(const FVector& A, const FVector& B, const FVector& D, const FVector& E, const FLinearColor& Color)
    {
        const FVector Normal = FVector::CrossProduct(B - A, D - A).GetSafeNormal();
        const int32 Base = V.Num();
        V.Add(A); V.Add(B); V.Add(D); V.Add(E);
        for (int32 I = 0; I < 4; ++I) { N.Add(Normal); C.Add(Color); }
        UV.Add({0,0}); UV.Add({1,0}); UV.Add({1,1}); UV.Add({0,1});
        T.Add(Base); T.Add(Base + 1); T.Add(Base + 2);
        T.Add(Base); T.Add(Base + 2); T.Add(Base + 3);
    }

    void AddBox(const FVector& Center, const FVector& Half, const FLinearColor& Color)
    {
        const FVector P[8] = {
            Center + FVector(-Half.X, -Half.Y, -Half.Z),
            Center + FVector( Half.X, -Half.Y, -Half.Z),
            Center + FVector( Half.X,  Half.Y, -Half.Z),
            Center + FVector(-Half.X,  Half.Y, -Half.Z),
            Center + FVector(-Half.X, -Half.Y,  Half.Z),
            Center + FVector( Half.X, -Half.Y,  Half.Z),
            Center + FVector( Half.X,  Half.Y,  Half.Z),
            Center + FVector(-Half.X,  Half.Y,  Half.Z),
        };
        AddQuad(P[4], P[5], P[6], P[7], Color);
        AddQuad(P[3], P[2], P[1], P[0], Color);
        AddQuad(P[1], P[2], P[6], P[5], Color);
        AddQuad(P[3], P[0], P[4], P[7], Color);
        AddQuad(P[2], P[3], P[7], P[6], Color);
        AddQuad(P[0], P[1], P[5], P[4], Color);
    }

    void AddFrustumX(float X0, float X1, float R0, float R1, int32 Sides, const FLinearColor& Color)
    {
        for (int32 I = 0; I < Sides; ++I)
        {
            const float A0 = (2.f * PI * I) / Sides;
            const float A1 = (2.f * PI * ((I + 1) % Sides)) / Sides;
            const FVector D0(0.f, FMath::Cos(A0), FMath::Sin(A0));
            const FVector D1(0.f, FMath::Cos(A1), FMath::Sin(A1));
            const FVector P0 = FVector(X0, 0.f, 0.f) + D0 * R0;
            const FVector P1 = FVector(X1, 0.f, 0.f) + D0 * R1;
            const FVector P2 = FVector(X1, 0.f, 0.f) + D1 * R1;
            const FVector P3 = FVector(X0, 0.f, 0.f) + D1 * R0;
            AddQuad(P0, P1, P2, P3, Color);
        }
    }

    // Closed gel lobes with shared poles and analytic ellipsoid normals.
    // UE takes clockwise front faces. Omit collapsed quads at the poles.
    void AddLobe(const FVector& Center, const FVector& Radii, const FLinearColor& Color, int32 Sides)
    {
        const int32 Rows = Sides / 2;
        const int32 Base = V.Num();
        auto Vertex = [&](FVector Unit, double U, double W)
        {
            V.Add(Center + Unit * Radii);
            N.Add((Unit / Radii).GetSafeNormal());
            C.Add(Color);
            UV.Add({U,W});
        };
        Vertex(-FVector::UpVector, .5, 0.);
        for (int32 Row = 1; Row < Rows; ++Row)
        {
            const double W = double(Row) / Rows;
            const double Lat = UE_DOUBLE_PI * (W - .5);
            for (int32 I = 0; I < Sides; ++I)
            {
                const double U = double(I) / Sides;
                const double Az = 2. * UE_DOUBLE_PI * U;
                Vertex(FVector(FMath::Cos(Lat)*FMath::Cos(Az), FMath::Cos(Lat)*FMath::Sin(Az), FMath::Sin(Lat)), U, W);
            }
        }
        const int32 Top = V.Num();
        Vertex(FVector::UpVector, .5, 1.);
        for (int32 I = 0; I < Sides; ++I)
        {
            int32 A = Base + 1 + I, B = Base + 1 + (I + 1) % Sides;
            T.Append({Base, A, B});
            for (int32 Row = 1; Row < Rows - 1; ++Row, A += Sides, B += Sides)
                T.Append({A, A + Sides, B, B, A + Sides, B + Sides});
            T.Append({A, Top, B});
        }
    }

    // Ring (flat polygon hoop) in the XY or YZ plane for Shock Core / Ripper sawblade.
    void AddRing(float Radius, float TubeHalf, int32 Segs, int32 PlaneAxis, const FLinearColor& Color)
    {
        for (int32 I = 0; I < Segs; ++I)
        {
            const float A0 = (2.f * PI * I) / Segs;
            const float A1 = (2.f * PI * ((I + 1) % Segs)) / Segs;
            auto Pt = [&](float A, float R) -> FVector {
                const float C0 = FMath::Cos(A) * R, S0 = FMath::Sin(A) * R;
                if (PlaneAxis == 0) return FVector(0.f, C0, S0);
                if (PlaneAxis == 1) return FVector(C0, 0.f, S0);
                return FVector(C0, S0, 0.f);
            };
            const FVector Axis = PlaneAxis == 0 ? FVector::ForwardVector : PlaneAxis == 1 ? FVector::RightVector : FVector::UpVector;
            const FVector Out0 = Pt(A0, Radius + TubeHalf), Out1 = Pt(A1, Radius + TubeHalf);
            const FVector In0  = Pt(A0, Radius - TubeHalf), In1  = Pt(A1, Radius - TubeHalf);
            const FVector H = Axis * TubeHalf;
            AddQuad(In0 + H, Out0 + H, Out1 + H, In1 + H, Color);
            AddQuad(Out0 - H, In0 - H, In1 - H, Out1 - H, Color);
            AddQuad(Out0 - H, Out0 + H, Out1 + H, Out1 - H, Color);
        }
    }

    void ApplyTo(UProceduralMeshComponent* Comp, int32 Section) const
    {
        TArray<FProcMeshTangent> Tangents;
        Comp->CreateMeshSection_LinearColor(Section, V, T, N, UV, C, Tangents, false);
    }
};

static UMaterialInstanceDynamic* MakeMat(AArenaState* State, UObject* Outer, const FLinearColor& Tint, float Metal, float Rough, float Glow)
{
    if (!State || !State->Alloy) return nullptr;
    auto* Mat = UMaterialInstanceDynamic::Create(State->Alloy, Outer);
    if (!Mat) return nullptr;
    Mat->SetVectorParameterValue(TEXT("Tint"), Tint);
    Mat->SetScalarParameterValue(TEXT("Metal"), Metal);
    Mat->SetScalarParameterValue(TEXT("Rough"), Rough);
    Mat->SetScalarParameterValue(TEXT("Glow"), Glow);
    return Mat;
}

static UProceduralMeshComponent* FindChassis(UStaticMeshComponent* Core)
{
    if (!Core) return nullptr;
    TArray<USceneComponent*> Kids;
    Core->GetChildrenComponents(false, Kids);
    for (USceneComponent* Kid : Kids)
    {
        if (auto* PMC = Cast<UProceduralMeshComponent>(Kid); PMC && PMC->ComponentHasTag(TEXT("ArenaProjectileChassis")))
        {
            return PMC;
        }
    }
    return nullptr;
}

static bool IsVortexRocket(uint8 Kind, bool Circuit, bool Relay)
{
    return !Circuit && !Relay && Kind < ArenaCatalog::BaseSize &&
        ArenaCatalog::Base[Kind].Form == ArenaCatalog::EForm::Vortex;
}

static float FlightCandela(EArchetype Arch)
{
    if (Arch == EArchetype::PlasmaBolt) return 22.f;
    if (Arch == EArchetype::ShockCore) return 34.f;
    if (Arch == EArchetype::RipperBlade) return 15.f;
    if (Arch == EArchetype::FlakShard) return 30.f;
    if (Arch == EArchetype::TranslocatorDisc) return 2.4f;
    if (Arch == EArchetype::RedeemerNuke) return 42.f;
    if (Arch == EArchetype::BioGlob) return .8f;
    return Arch == EArchetype::Nail ? 1.f : Arch == EArchetype::Grenade ? 10.f : 26.f;
}

// Do not resolve by the current slot alone. The medic's injector and the
// incendiary sidearm can change between the shot and its network delivery.
static const ArenaCatalog::FRow* LaunchRow(uint8 Kind,bool Circuit,bool Relay)
{
    if(Relay){
        if(Kind==6) return &ArenaCatalog::RelaySidearms()[0];
        const auto Roles=ArenaCatalog::Rows(TEXT("relay"));
        return Kind<4 && Roles.IsValidIndex(Kind)?&Roles[Kind]:nullptr;
    }
    if(Circuit) return Kind<ArenaCatalog::CircuitSize?&ArenaCatalog::Circuit[Kind]:nullptr;
    return Kind<ArenaCatalog::BaseSize?&ArenaCatalog::Base[Kind]:nullptr;
}

static FVector PortOffset(const ArenaCatalog::FRow& Row,bool Right)
{
    // The socket marks the leading rim. The entire carried disc detaches,
    // so put the flight pivot on the axle six centimetres behind the rim.
    if(Row.Form==ArenaCatalog::EForm::Translocator) return FVector(-6.,0.,0.);
    // Swift's exported center is the bridge between the two tubes.
    return Row.Form==ArenaCatalog::EForm::Courier?FVector(0,Right?2.055:-2.055,0):FVector::ZeroVector;
}

static bool FindTip(AArenaState& State, const ArenaCatalog::FRow& Row, const FBarrelExit& Exit,
                    FVector& Tip, bool& Owner, const UStaticMeshComponent** Barrel=nullptr,
                    const AActor* IgnoreShell=nullptr)
{
    const auto* PC=State.GetWorld()->GetFirstPlayerController();
    if(!PC || !Row.Collector || Exit.Player<0) return false;
    const AArenaRunner* Runner=nullptr;
    for(const auto& Card:State.PlayerArray){
        if(Card && Card->GetPlayerId()==Exit.Player){
            Runner=Cast<AArenaRunner>(Card->GetPawn());
            if(!IsValid(Runner) || !Runner->Eyes || Runner->Health<=0 || Runner->IsHidden() || Runner->Frozen) return false;
            break;
        }
    }
    Owner=Runner && PC->GetViewTarget()==Runner && !Runner->bCleanView;
    if(Owner && Runner->GuidedMissileId!=0) return false;
    const UStaticMeshComponent* Part=nullptr;
    if(Owner){
        Part=Runner->FiringCollector(uint8(Row.Form));
    }else{
        const UProceduralMeshComponent* Mount=nullptr;
        if(Runner){
            if(const auto* Gear=Runner->FindComponentByClass<UArenaGear>()) Mount=Gear->HeldFor(uint8(Row.Form));
        }else if(const auto* Pool=State.FindComponentByClass<UArenaGearPool>()){
            Mount=Pool->BotMount(MAX_int32-Exit.Player);
        }
        if(!IsValid(Mount)) return false;
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            const auto* Stock=Cast<UStaticMeshComponent>(Child);
            if(Stock && Stock->ComponentHasTag(TEXT("ArenaCollector"))){ Part=Stock; break; }
        }
    }
    if(!IsValid(Part) || !Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame ||
       Part->bOnlyOwnerSee!=Owner || !Part->GetStaticMesh() ||
       Part->GetStaticMesh()->GetOutermost()->GetName()!=Row.Collector) return false;
    if(Barrel) *Barrel=Part;
    const auto& Transform=Part->GetComponentTransform();
    const FVector Origin=Part->DoesSocketExist(TEXT("Muzzle"))?Part->GetSocketLocation(TEXT("Muzzle")):
        Transform.TransformPosition(ArenaView::Muzzle(Row.Form));
    Tip=Origin+Transform.TransformVector(PortOffset(Row,Exit.RightPort));
    if(Owner){
        const auto* Eye=Runner->Eyes.Get();
        const FVector Local=Eye->GetComponentTransform().InverseTransformPosition(Tip);
        const FRotator Facing=Eye->bUsePawnControlRotation && PC->GetPawn()==Runner?
            PC->GetControlRotation().GetNormalized():Eye->GetComponentRotation();
        FMinimalViewInfo View;
        View.Location=Eye->GetComponentLocation();
        View.Rotation=Facing;
        View.Rotation.Pitch=FMath::Clamp(Facing.Pitch+Runner->RecoilPitch,-89.,89.);
        View.FOV=Eye->FieldOfView;
        View.FirstPersonFOV=Eye->FirstPersonFieldOfView;
        View.FirstPersonScale=Eye->FirstPersonScale;
        Tip=View.TransformWorldToFirstPerson(View.Location+Facing.RotateVector(Local),false);
    }
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BarrelExit),false,Part->GetOwner());
    if(IgnoreShell) Params.AddIgnoredActor(IgnoreShell);
    const FVector From=Runner?Runner->Eyes->GetComponentLocation():Transform.GetLocation();
    return !Tip.ContainsNaN() && !State.GetWorld()->LineTraceTestByChannel(From,Tip,ECC_Visibility,Params);
}

// One viewport sample covers both the visible projectile and any subframe puffs.
struct FLaunchFrame
{
    FVector Eye = FVector::ZeroVector;
    FVector Forward = FVector::ZeroVector;

    double FullDepth = 524.;
    double ExitScale = 1.;
    bool OwnerExit = false;
    double MinScalePerCm=.0012;

    double ScaleAt(const FVector& Point) const
    {
        if (Forward.IsZero()) return ExitScale;
        const double Depth = FVector::DotProduct(Point - Eye, Forward);
        // At 1750 cm/s the rocket has traveled 87.5 cm by 50 ms.
        // SmoothStep(t)/t <= 1.125 keeps the 12.4 cm jet under .032 of
        // the nearest depth even with its 50 cm tail pointing at the eye.
        // A 12.4 cm jet projects to ~7 pixels at 720p / 106 degrees.
        // Without this floor the entire round is subpixel at the weapon.
        const double Floor=OwnerExit && Depth>10. ? MinScalePerCm*Depth : 0.;
        return FMath::Min(ExitScale,FMath::Max(Floor,FMath::SmoothStep(24., FullDepth, Depth)));
    }

    float SmokeAt(const FVector& Exhaust) const
    {
        // Puffs expand and persist in world space. Leave the first 110 cm
        // clear even if a long tick crosses that boundary in one update.
        if (Forward.IsZero()) return 1.f;
        return float(FMath::SmoothStep(110., 494., FVector::DotProduct(Exhaust - Eye, Forward)));
    }

    void Apply(UStaticMeshComponent* Core, UProceduralMeshComponent* Visual, const FVector& At, EArchetype Arch,
               double SettledSize = 0., bool Eclipse = false)
    {
        // The narrow 46 cm dart can open up sooner than a tumbling pipe.
        FullDepth = Arch == EArchetype::Nail ? 290. : Arch == EArchetype::Grenade ? 650. : 524.;
        if(Arch==EArchetype::Nail) MinScalePerCm=.0026;
        if(Arch==EArchetype::FlakShard) MinScalePerCm=.0014;
        if (auto* PC = Core->GetWorld()->GetFirstPlayerController(); PC && PC->IsLocalController())
        {
            FRotator Facing;
            PC->GetPlayerViewPoint(Eye, Facing);
            Forward = Facing.Vector();
        }
        const double Scale = SettledSize > 0. ? SettledSize : ScaleAt(At);
        const FVector Size(FMath::Max(.001, Scale));
        // The static shell and absolute-scale accents are independent.
        // In the procedural fallback leave the tiny sphere proxy hidden.
        if (!Visual->ComponentHasTag(TEXT("ArenaLaunchProxy")))
        {
            Core->SetWorldScale3D(Size);
            Core->SetVisibility(Scale > 0.);
        }
        Visual->SetWorldScale3D(Size);
        Visual->SetVisibility(Scale > 0.);
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (auto* Light = Cast<UPointLightComponent>(Child); Light && Light->ComponentHasTag(TEXT("ArenaProjectileLight")))
                Light->SetIntensity(float((Eclipse ? 4.f : FlightCandela(Arch)) * Scale * Scale) *
                    (Arch == EArchetype::BioGlob ? SmokeAt(At) : 1.f));
    }
};

static bool IsEclipseBolt(uint8 Kind, bool Circuit, bool Relay)
{
    return !Circuit && !Relay && Kind < ArenaCatalog::BaseSize &&
        ArenaCatalog::Base[Kind].Form == ArenaCatalog::EForm::Eclipse;
}

// Only shrink the visible shell. The core is still at the simulated position
// for client-side contact, impact traces, replication and the next update.
static void FrameEclipseBolt(UStaticMeshComponent* Core, UProceduralMeshComponent* Visual,
                             const FVector& At)
{
    float Scale = 1.f;
    if (auto* PC = Core->GetWorld()->GetFirstPlayerController(); PC && PC->IsLocalController())
    {
        FVector Eye;
        FRotator Facing;
        PC->GetPlayerViewPoint(Eye, Facing);
        // A 22 cm vane span projects to about 37 px at 720p, 90 deg.
        // Leave clear space at the eye, then grow continuously into full size.
        const double Depth = FVector::DotProduct(At - Eye, Facing.Vector());
        Scale = float(FMath::Clamp((Depth - 18.) / 400., 0., 1.));
    }
    Visual->SetVisibility(Scale > 0.f);
    Visual->SetWorldScale3D(FVector(FMath::Max(.001f, Scale)));
    for (USceneComponent* Child : Core->GetAttachChildren())
    {
        auto* Light = Cast<UPointLightComponent>(Child);
        if (Light && Light->ComponentHasTag(TEXT("ArenaProjectileLight")))
            Light->SetIntensity(4.f * Scale * Scale);
    }
}
} // namespace

EArchetype Classify(uint8 Kind, bool bCircuit, bool bAlt, bool bShard, bool bRelay)
{
    if (bRelay)
    {
        switch (Kind)
        {
        case 3:  return EArchetype::Rocket;  // Q3F Anchor (Soldier Rocket)
        case 6:  return EArchetype::Rocket;  // Q3F Pyro Incendiary Rocket
        case 1:  return EArchetype::Grenade; // Q3F Bastion (Demoman Pipebomb)
        default: return EArchetype::Nail;    // Q3F Swift (Scout Nail) / Mender (Medic Syringe)
        }
    }
    if (bCircuit)
    {
        switch (Kind)
        {
        case CircuitPlay::Wisp:         return bAlt ? EArchetype::Grenade : EArchetype::Rocket;
        case CircuitPlay::Vault:        return EArchetype::BioGlob;
        case CircuitPlay::Loop:         return EArchetype::RipperBlade;
        case CircuitPlay::Chorus:       return EArchetype::PlasmaBolt;
        case CircuitPlay::Nexus:        return EArchetype::ShockCore;
        case CircuitPlay::Bloom:        return (bAlt && !bShard) ? EArchetype::FlakShell : EArchetype::FlakShard;
        case CircuitPlay::Crown:        return EArchetype::RedeemerNuke;
        case CircuitPlay::Translocator: return EArchetype::TranslocatorDisc;
        default:                        return EArchetype::PlasmaBolt;
        }
    }
    switch (Kind)
    {
    case 5:  return EArchetype::Rocket;     // Q3 Vortex (Rocket Launcher)
    case 4:  return EArchetype::Grenade;    // Q3 Comet (Grenade Launcher)
    case 8:  return EArchetype::PlasmaBolt; // Q3 Eclipse (Plasma Gun)
    case 9:  return EArchetype::PlasmaBolt; // Q3 BFG10K (Emerald Plasma Super-Weapon)
    default: return EArchetype::PlasmaBolt;
    }
}

void Dress(UStaticMeshComponent* Core, AArenaState* State, uint8 Kind, bool bCircuit, bool bField,
           bool bAlt, bool bShard, bool bRelay)
{
    if (!Core || !State || State->GetNetMode() == NM_DedicatedServer) return;
    if (FindChassis(Core)) return;

    const EArchetype Arch = Classify(Kind, bCircuit, bAlt, bShard, bRelay);
    const bool Eclipse = IsEclipseBolt(Kind, bCircuit, bRelay);
    auto* Chassis = NewObject<UProceduralMeshComponent>(Core->GetOwner() ? Core->GetOwner() : static_cast<AActor*>(State));
    Chassis->ComponentTags.Add(TEXT("ArenaProjectileChassis"));
    Chassis->SetMobility(EComponentMobility::Movable);
    Chassis->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Chassis->SetGenerateOverlapEvents(false);
    Chassis->SetCanEverAffectNavigation(false);
    Chassis->SetCastShadow(false);
    Chassis->SetUsingAbsoluteScale(true);
    Chassis->SetupAttachment(Core);
    // Dress can run at the eye, one render before the velocity is known.
    const bool Guarded = Arch == EArchetype::BioGlob || bRelay || IsVortexRocket(Kind, bCircuit, bRelay) ||
        (bCircuit && Kind==CircuitPlay::Wisp) ||
        (!bCircuit && !bField && Arch == EArchetype::Grenade);
    if (Eclipse || Guarded) Chassis->SetVisibility(false);
    if (Guarded) Core->SetVisibility(false);

    FMeshBuilder MetalPart, GlowPart, InnerHotPart;
    const FLinearColor Gunmetal(.14f, .16f, .19f);
    const FLinearColor DarkSteel(.06f, .07f, .09f);
    const FLinearColor SilverSteel(.62f, .68f, .74f);
    const FLinearColor OliveMetal(.18f, .24f, .14f);
    const FLinearColor ThrusterAmber(1.f, .44f, .06f);
    const FLinearColor WhiteHot(1.f, .96f, .86f);
    FLinearColor GlowTint = ThrusterAmber;
    FLinearColor HotTint = WhiteHot;
    float GlowPower = 10.f;
    float MetalValue = 0.85f;
    float LightCandela = 0.f;
    float LightRadius = 450.f;
    FLinearColor LightColor = ThrusterAmber;

    auto LoadAuthoredProj = [](const TCHAR* Path) -> UStaticMesh*
    {
        return FPackageName::DoesPackageExist(Path) ? LoadObject<UStaticMesh>(nullptr, Path) : nullptr;
    };
    bool bUsingAuthoredMesh = false;
    UStaticMesh* DiscAsset = nullptr;

    switch (Arch)
    {
    case EArchetype::Rocket:
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Rocket")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            // Blazing dual-layer jet thruster exhaust flame behind the PBR rocket nozzle!
            GlowPart.AddFrustumX(-50.f, -26.f, 1.2f, 6.2f, 10, ThrusterAmber);
            InnerHotPart.AddFrustumX(-40.f, -26.f, 0.7f, 3.4f, 8, WhiteHot);
        }
        else
        {
            MetalPart.AddFrustumX(15.f, 36.f, 6.4f, 0.8f, 12, Gunmetal);
            MetalPart.AddFrustumX(-18.f, 15.f, 6.0f, 6.4f, 12, DarkSteel);
            MetalPart.AddFrustumX(-24.f, -18.f, 7.2f, 5.2f, 12, Gunmetal);
            MetalPart.AddBox(FVector(-15.f, 0.f,  10.5f), FVector(8.5f, 0.9f, 5.8f), DarkSteel);
            MetalPart.AddBox(FVector(-15.f, 0.f, -10.5f), FVector(8.5f, 0.9f, 5.8f), DarkSteel);
            MetalPart.AddBox(FVector(-15.f,  10.5f, 0.f), FVector(8.5f, 5.8f, 0.9f), DarkSteel);
            MetalPart.AddBox(FVector(-15.f, -10.5f, 0.f), FVector(8.5f, 5.8f, 0.9f), DarkSteel);
            GlowPart.AddFrustumX(5.f, 11.f, 6.6f, 6.6f, 12, FLinearColor(1.f, .14f, .04f));
            GlowPart.AddFrustumX(-48.f, -22.f, 1.0f, 5.8f, 10, ThrusterAmber);
            InnerHotPart.AddFrustumX(-38.f, -22.f, 0.6f, 3.2f, 8, WhiteHot);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowTint = ThrusterAmber;
        GlowPower = 7.5f;
        LightCandela = FlightCandela(Arch); LightRadius = 500.f; LightColor = ThrusterAmber;
        break;

    case EArchetype::RedeemerNuke:
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Redeemer")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            GlowPart.AddFrustumX(-98.f, -54.f, 2.0f, 12.0f, 12, FLinearColor(.20f, .76f, 1.f));
            InnerHotPart.AddFrustumX(-80.f, -54.f, 1.2f, 6.5f, 10, WhiteHot);
        }
        else
        {
            MetalPart.AddFrustumX(26.f, 66.f, 13.f, 1.4f, 14, SilverSteel);
            MetalPart.AddFrustumX(-34.f, 26.f, 12.5f, 13.f, 14, Gunmetal);
            MetalPart.AddFrustumX(-44.f, -34.f, 14.5f, 10.5f, 14, DarkSteel);
            MetalPart.AddBox(FVector(-24.f, 0.f,  21.f), FVector(18.f, 1.5f, 12.f), DarkSteel);
            MetalPart.AddBox(FVector(-24.f, 0.f, -21.f), FVector(18.f, 1.5f, 12.f), DarkSteel);
            MetalPart.AddBox(FVector(-24.f,  21.f, 0.f), FVector(18.f, 12.f, 1.5f), DarkSteel);
            MetalPart.AddBox(FVector(-24.f, -21.f, 0.f), FVector(18.f, 12.f, 1.5f), DarkSteel);
            GlowPart.AddFrustumX(10.f, 19.f, 13.4f, 13.4f, 14, FLinearColor(1.f, .18f, .04f));
            GlowPart.AddFrustumX(-84.f, -40.f, 1.5f, 11.5f, 12, FLinearColor(.20f, .76f, 1.f));
            InnerHotPart.AddFrustumX(-66.f, -40.f, 1.0f, 6.2f, 10, WhiteHot);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowTint = FLinearColor(.22f, .78f, 1.f);
        GlowPower = 8.5f;
        LightCandela = 42.f; LightRadius = 720.f; LightColor = FLinearColor(1.f, .72f, .28f);
        break;

    case EArchetype::Grenade:
        GlowTint = bRelay ? FLinearColor(1.f, .64f, .04f) : FLinearColor(1.f, .10f, .06f);
        HotTint  = GlowTint;
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Grenade")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            // Pulsing glowing fuse LED cap on top of the PBR pineapple canister!
            InnerHotPart.AddBox(FVector(0.f, 0.f, 14.5f), FVector(2.2f, 2.2f, 1.6f), GlowTint);
        }
        else
        {
            MetalPart.AddFrustumX(-11.f, 11.f, 8.2f, 8.2f, 10, OliveMetal);
            MetalPart.AddFrustumX(11.f, 16.f, 6.6f, 3.6f, 10, DarkSteel);
            MetalPart.AddFrustumX(-16.f, -11.f, 3.6f, 6.6f, 10, DarkSteel);
            MetalPart.AddFrustumX(-7.f, -4.5f, 9.0f, 9.0f, 10, DarkSteel);
            MetalPart.AddFrustumX(4.5f, 7.f, 9.0f, 9.0f, 10, DarkSteel);
            GlowPart.AddFrustumX(-1.4f, 1.4f, 8.8f, 8.8f, 10, GlowTint);
            InnerHotPart.AddBox(FVector(16.8f, 0.f, 0.f), FVector(2.0f, 2.0f, 2.0f), GlowTint);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowPower = 4.5f;
        LightCandela = FlightCandela(Arch); LightRadius = 280.f; LightColor = GlowTint;
        break;

    case EArchetype::PlasmaBolt:
        // Q3 electric-cyan / UT99 Pulse emerald-green layered plasma bolt with white-hot core & fins.
        GlowTint = bCircuit ? FLinearColor(.05f, .96f, .26f) : FLinearColor(.04f, .68f, 1.f);
        HotTint  = bCircuit ? FLinearColor(.72f, 1.f, .80f) : FLinearColor(.74f, .94f, 1.f);
        GlowPart.AddFrustumX(-22.f, 20.f, 2.2f, 6.8f, 10, GlowTint);
        GlowPart.AddFrustumX(20.f, 28.f, 6.8f, 1.2f, 10, GlowTint);
        // Swept vanes rotate around the bore without changing the trajectory.
        for (int32 I = 0; I < 4; ++I)
        {
            const double Angle = I * UE_HALF_PI;
            const FVector Out(0, FMath::Cos(Angle), FMath::Sin(Angle));
            const FVector Side = FVector::UnitX() ^ Out;
            GlowPart.AddQuad(FVector(-20,0,0) + Out * 2., FVector(-15,0,0) + Out * 11. - Side * 2.,
                             FVector(6,0,0) + Out * 8., FVector(17,0,0) + Out * 5., GlowTint);
        }
        InnerHotPart.AddFrustumX(-18.f, 16.f, .5f, 3.8f, 12, HotTint);
        InnerHotPart.AddFrustumX(16.f, 26.f, 3.8f, .1f, 12, HotTint);
        GlowPower = 7.5f;
        LightCandela = 22.f; LightRadius = 420.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.001f));
        break;

    case EArchetype::BioGlob:
        {
            // The split droplets inherit Alternate. Keep the larger profile
            // only on the parent and the lime highlights below white-out.
            const double Size = bShard ? .78 : bAlt ? 1.35 : 1.;
            GlowTint = FLinearColor(.29f, .59f, .009f);
            GlowPart.AddLobe(FVector::ZeroVector, FVector(8.,6.8,6.4)*Size, GlowTint, 16);
            GlowPart.AddLobe(FVector(3.,4.,2.)*Size, FVector(4.,4.,3.6)*Size, GlowTint, 10);
            GlowPart.AddLobe(FVector(-4.,-3.,3.)*Size, FVector(4.8,3.8,3.5)*Size, GlowTint, 10);
            GlowPart.AddLobe(FVector(2.,-4.,-2.)*Size, FVector(3.6,3.6,3.4)*Size, GlowTint, 10);
            GlowPower = .54f;
            LightCandela = FlightCandela(Arch); LightRadius = 125.f; LightColor = GlowTint;
            Core->SetWorldScale3D(FVector(0.001f));
        }
        break;

    case EArchetype::RipperBlade:
        GlowTint = bAlt ? FLinearColor(1.f, .36f, .04f) : FLinearColor(1.f, .08f, .20f);
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Ripper")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            GlowPart.AddRing(17.5f, 0.9f, 16, 2, GlowTint);
        }
        else
        {
            MetalPart.AddRing(9.5f, 4.8f, 12, 2, SilverSteel);
            GlowPart.AddRing(15.5f, 1.6f, 16, 2, GlowTint);
            for (int32 TIdx = 0; TIdx < 8; ++TIdx)
            {
                const float Ang = (2.f * PI * TIdx) / 8.f;
                const FVector ToothPos(FMath::Cos(Ang) * 18.0f, FMath::Sin(Ang) * 18.0f, 0.f);
                MetalPart.AddBox(ToothPos, FVector(3.4f, 2.4f, 1.0f), SilverSteel);
            }
            InnerHotPart.AddRing(4.5f, 1.0f, 10, 2, GlowTint);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowPower = 6.5f;
        LightCandela = 15.f; LightRadius = 320.f; LightColor = GlowTint;
        break;

    case EArchetype::FlakShard:
        // Blazing UT99 incandescent molten shrapnel: exposed white-gold core + jagged fiery amber fins + velocity tail!
        GlowTint = FLinearColor(1.f, .46f, .05f);
        HotTint  = FLinearColor(1.f, .96f, .72f);
        InnerHotPart.AddBox(FVector(1.5f, 0.f, 0.f), FVector(6.2f, 3.6f, 2.8f), HotTint);
        InnerHotPart.AddFrustumX(-5.f, 9.5f, 3.4f, 1.2f, 6, HotTint);
        GlowPart.AddFrustumX(-22.f, 7.f, 0.9f, 5.2f, 6, GlowTint);
        GlowPart.AddBox(FVector(-1.5f, 0.f, 2.8f), FVector(4.6f, 1.4f, 2.0f), GlowTint);
        GlowPart.AddBox(FVector(-1.5f, 0.f, -2.8f), FVector(4.6f, 1.4f, 2.0f), GlowTint);
        GlowPower = 20.f;
        LightCandela = 30.f; LightRadius = 380.f; LightColor = FLinearColor(1.f, .58f, .14f);
        Core->SetWorldScale3D(FVector(0.001f));
        break;

    case EArchetype::FlakShell:
        GlowTint = FLinearColor(1.f, .56f, .05f);
        HotTint  = FLinearColor(1.f, .94f, .64f);
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_FlakShell")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            GlowPart.AddFrustumX(-5.f, 5.f, 9.1f, 9.1f, 10, GlowTint);
            GlowPart.AddFrustumX(-34.f, -15.f, 1.6f, 6.2f, 8, GlowTint);
            InnerHotPart.AddFrustumX(-26.f, -15.f, 1.0f, 3.8f, 8, HotTint);
        }
        else
        {
            MetalPart.AddFrustumX(-12.f, 10.f, 8.2f, 8.2f, 10, Gunmetal);
            MetalPart.AddFrustumX(10.f, 17.f, 8.0f, 3.2f, 10, DarkSteel);
            GlowPart.AddFrustumX(-4.f, 4.f, 9.0f, 9.0f, 10, GlowTint);
            GlowPart.AddFrustumX(-32.f, -11.f, 1.6f, 6.0f, 8, GlowTint);
            InnerHotPart.AddFrustumX(-24.f, -11.f, 1.0f, 3.6f, 8, HotTint);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowPower = 18.f;
        LightCandela = 34.f; LightRadius = 460.f; LightColor = FLinearColor(1.f, .56f, .12f);
        break;

    case EArchetype::TranslocatorDisc:
        // Reuse the moving disc from the held device. Its exported origin is
        // the grip, so recenter about the axle before rotating in world space.
        if (auto* Disc = LoadAuthoredProj(TEXT("/Game/Pickups/Armory/Actions/SM_Translocator158_Action")))
        {
            DiscAsset = Disc;
            Chassis->ComponentTags.Add(TEXT("ArenaBeaconPivot"));
            Core->SetWorldScale3D(FVector(.001f));
            LightCandela = 2.4f;
            LightRadius = 140.f;
            LightColor = FLinearColor(.035f,.88f,1.f);
            break;
        }
        // Procedural fallback if the authored disc isn't installed.
        GlowTint = FLinearColor(.12f, .86f, 1.f);
        HotTint  = FLinearColor(.78f, .96f, 1.f);
        MetalPart.AddFrustumX(-1.5f, 1.5f, 11.5f, 11.5f, 16, SilverSteel);
        MetalPart.AddBox(FVector(0.f, 0.f, 2.2f), FVector(5.5f, 5.5f, 1.6f), DarkSteel);
        GlowPart.AddRing(11.8f, 1.5f, 18, 2, GlowTint);
        InnerHotPart.AddRing(4.2f, 1.4f, 12, 2, HotTint);
        GlowPower = 12.f;
        LightCandela = 14.f; LightRadius = 240.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.001f));
        break;

    case EArchetype::ShockCore:
        // Iconic UT99 ASMD Shock Core: blazing white core + deep violet plasma aura + twin orthogonal rings!
        GlowTint = FLinearColor(.68f, .14f, 1.f);
        HotTint  = FLinearColor(.92f, .82f, 1.f);
        GlowPart.AddRing(24.f, 2.2f, 16, 0, GlowTint);
        GlowPart.AddRing(24.f, 2.2f, 16, 1, FLinearColor(.34f, .52f, 1.f));
        GlowPart.AddRing(18.f, 1.8f, 14, 2, GlowTint);
        InnerHotPart.AddFrustumX(-9.f, 9.f, 8.5f, 8.5f, 12, HotTint);
        GlowPower = 9.5f;
        LightCandela = 34.f; LightRadius = 560.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.18f));
        break;

    case EArchetype::Nail:
        // Q3F Scout metallic nail / Medic glowing emerald syringe spike.
        GlowTint = (Kind == 2) ? FLinearColor(.08f, .96f, .46f) : FLinearColor(.42f, .84f, 1.f);
        MetalPart.AddFrustumX(-12.f, 12.f, 2.4f, 2.4f, 6, SilverSteel);
        MetalPart.AddFrustumX(12.f, 22.f, 2.4f, 0.3f, 6, SilverSteel);
        GlowPart.AddFrustumX(-24.f, -10.f, 0.6f, 2.8f, 6, GlowTint);
        GlowPower = 2.6f;
        LightCandela = FlightCandela(Arch); LightRadius = 120.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.001f));
        break;
    }

    if (!bUsingAuthoredMesh) Chassis->ComponentTags.Add(TEXT("ArenaLaunchProxy"));
    int32 Sec = 0;
    if (!MetalPart.V.IsEmpty())
    {
        MetalPart.ApplyTo(Chassis, Sec);
        const FLinearColor BaseMetal = (Arch == EArchetype::Grenade) ? OliveMetal
            : (Arch == EArchetype::RipperBlade || Arch == EArchetype::Nail || Arch == EArchetype::RedeemerNuke) ? SilverSteel
            : Gunmetal;
        if (auto* Mat = MakeMat(State, Chassis, BaseMetal, MetalValue, 0.30f, 0.0f)) Chassis->SetMaterial(Sec, Mat);
        ++Sec;
    }
    if (!GlowPart.V.IsEmpty())
    {
        GlowPart.ApplyTo(Chassis, Sec);
        UMaterialInstanceDynamic* Surface = nullptr;
        if (Arch == EArchetype::PlasmaBolt)
        {
            if (auto* Shell = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/VFX/M_PlasmaShell.M_PlasmaShell")))
            {
                Surface = UMaterialInstanceDynamic::Create(Shell, Chassis);
                Surface->SetVectorParameterValue(TEXT("Tint"), GlowTint);
                Surface->SetScalarParameterValue(TEXT("Glow"), 3.8f);
                Surface->SetScalarParameterValue(TEXT("OpacityScale"), .74f);
            }
        }
        if (!Surface) Surface = MakeMat(State, Chassis, GlowTint, 0.08f, 0.16f, GlowPower);
        if (Surface) Chassis->SetMaterial(Sec, Surface);
        ++Sec;
    }
    if (!InnerHotPart.V.IsEmpty())
    {
        InnerHotPart.ApplyTo(Chassis, Sec);
        if (auto* Mat = MakeMat(State, Chassis, HotTint, 0.0f, 0.10f, GlowPower * 1.45f)) Chassis->SetMaterial(Sec, Mat);
    }
    Chassis->RegisterComponent();
    if (DiscAsset)
    {
        auto* Beacon = NewObject<UStaticMeshComponent>(Chassis->GetOwner());
        Beacon->SetupAttachment(Chassis);
        Beacon->SetStaticMesh(DiscAsset);
        Beacon->ComponentTags.Add(TEXT("ArenaBeaconDisc"));
        Beacon->SetRelativeLocation(FVector(-20.,0.,-.5));
        Beacon->SetMobility(EComponentMobility::Movable);
        Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Beacon->SetGenerateOverlapEvents(false);
        Beacon->SetCanEverAffectNavigation(false);
        Beacon->SetCastShadow(false);
        Beacon->RegisterComponent();
    }

    // Update the root sphere material tint ONLY when using the procedural sphere core (never overwrite authored PBR meshes!).
    if (!bUsingAuthoredMesh)
    {
        if (auto* RootMat = Cast<UMaterialInstanceDynamic>(Core->GetMaterial(0)))
        {
            RootMat->SetVectorParameterValue(TEXT("Tint"), (Arch == EArchetype::ShockCore || Arch == EArchetype::PlasmaBolt) ? HotTint : GlowTint);
            RootMat->SetScalarParameterValue(TEXT("Glow"), GlowPower * 1.3f);
        }
    }

    if (LightCandela > 0.f)
    {
        auto* Light = NewObject<UPointLightComponent>(Core->GetOwner() ? Core->GetOwner() : static_cast<AActor*>(State));
        Light->ComponentTags.Add(TEXT("ArenaProjectileLight"));
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity((Eclipse || Guarded) ? 0.f : LightCandela);
        Light->SetAttenuationRadius(Eclipse ? 165.f : LightRadius);
        Light->SetLightColor(LightColor.ToFColor(true));
        Light->SetupAttachment(Core);
        Light->RegisterComponent();
    }
}

static void MatchDisc(FBarrelExit& Exit,const UStaticMeshComponent& Stock)
{
    // Read the actual indexed arrow before the empty mount continues cycling.
    const auto* Disc=&Stock;
    if(const auto* Mount=Stock.GetAttachParent()){
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            const auto* Part=Cast<UStaticMeshComponent>(Child);
            if(Part && Part->IsRegistered() && Part->ComponentHasTag(TEXT("ArenaMechanism")) &&
               Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName()==TEXT("SM_Translocator158_Action")){
                Disc=Part;
                break;
            }
        }
    }
    if(!Exit.Disc) Exit.Disc=MakeShared<FDiscPose>();
    Exit.Disc->Time=Stock.GetWorld()->GetTimeSeconds();
    Exit.Disc->Mounted=Disc;
    const auto* PC=Exit.Owner?Stock.GetWorld()->GetFirstPlayerController():nullptr;
    Exit.Disc->Release(*Disc,PC && PC->PlayerCameraManager?&PC->PlayerCameraManager->GetCameraCacheView():nullptr);
}

static void BeginExit(FBarrelExit& Exit,AArenaState& State,UStaticMeshComponent* Core,
                      const ArenaCatalog::FRow* Row,const FVector& FlightAt,const AActor* IgnoreShell=nullptr)
{
    Exit.First=FlightAt;
    Exit.Frame=GFrameCounter;
    const UStaticMeshComponent* Barrel=nullptr;
    Exit.Started=Row && FindTip(State,*Row,Exit,Exit.Tip,Exit.Owner,&Barrel,IgnoreShell) &&
        FVector::DistSquared(Exit.Tip,FlightAt)<=FMath::Square(145.);
    if(Exit.Started && Row->Form==ArenaCatalog::EForm::Translocator) MatchDisc(Exit,*Barrel);
    if(Exit.Started && Exit.Owner){
        Exit.Pose=MakeShared<FOwnerPose>();
        Exit.Pose->Tip=Exit.Tip;
        // Retain the firing port in local space through the final recoil update.
        const FVector Local=Barrel->DoesSocketExist(TEXT("Muzzle"))?
            Barrel->GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation():ArenaView::Muzzle(Row->Form);
        Exit.Pose->Offset=Local+PortOffset(*Row,Exit.RightPort);
        Exit.Pose->Shell=Core;
        Exit.Pose->Disc=Exit.Disc;
        Exit.Pose->Barrel=Barrel;
        Exit.Pose->Hook=FWorldDelegates::OnWorldPostActorTick.AddSP(Exit.Pose.ToSharedRef(),&FOwnerPose::Finish);
    }
}

// The sticky is a separate replicated, shootable actor. Offset only its child
// shell and restore the authored transform before the mine seats on a wall.
void FrameDetpipe(UStaticMeshComponent* Shell,AArenaState& State,FBarrelExit& Exit,
                  int32 Player,const FVector& At,bool Stuck)
{
    if(!Shell || Exit.Finished || Player==INDEX_NONE) return;
    if(!Exit.Started && !Stuck){
        Exit.Player=Player;
        // The mine's own damage collider can still contain the eye on the first tick.
        BeginExit(Exit,State,Shell,LaunchRow(1,false,true),At,Shell->GetOwner());
    }
    if(Exit.Pose && Exit.Frame!=GFrameCounter){
        Exit.Tip=Exit.Pose->Tip;
        Exit.Pose.Reset();
    }
    const double Travel=FVector::Distance(At,Exit.First);
    if(!Exit.Started || Stuck || Travel>=240.){
        if(Exit.Started){
            Shell->SetRelativeLocation(FVector::ZeroVector);
            Shell->SetRelativeScale3D(FVector::OneVector);
        }
        Exit.Finished=true;
        return;
    }
    Shell->SetWorldLocation(Exit.Position(At));
    Shell->SetRelativeScale3D(FVector((Exit.Owner?.05:.14)+(Exit.Owner?.95:.86)*FMath::SmoothStep(0.,240.,Travel)));
}

void Update(UStaticMeshComponent* Core, AArenaState* State, const FVector& FlightAt, const FVector& Velocity,
            uint8 Kind, bool bCircuit, bool bField, float& TrailTimer, float Dt,
            bool bAlt, bool bShard, bool bRelay, FVector BeaconNormal, FBarrelExit* Exit)
{
    if (!Core || !State || State->GetNetMode() == NM_DedicatedServer) return;
    auto* Visual = FindChassis(Core);
    if (!Visual)
    {
        Dress(Core, State, Kind, bCircuit, bField, bAlt, bShard, bRelay);
        Visual = FindChassis(Core);
    }

    const EArchetype Arch = Classify(Kind, bCircuit, bAlt, bShard, bRelay);
    const bool Wisp=bCircuit && Kind==CircuitPlay::Wisp;
    FVector At=FlightAt;
    const FVector Previous=Exit && Exit->Started?Exit->Previous:Core->GetComponentLocation();
    FLaunchFrame LaunchView;
    bool Launching=false;
    bool AtLip=false;
    // A point-blank placement can settle before the camera's late update.
    // Once seated, the mount must never pull the disc off its contact plane.
    if(Exit && bField && Arch==EArchetype::TranslocatorDisc) Exit->Pose.Reset();
    if(Exit && Exit->Player!=INDEX_NONE && !Exit->Finished && !bField && !bShard){
        const auto* Row=LaunchRow(Kind,bCircuit,bRelay);
        if(!Exit->Started){
            BeginExit(*Exit,*State,Core,Row,FlightAt);
#if WITH_EDITOR
            FString Reel;
            Exit->Audit=FParse::Param(FCommandLine::Get(),TEXT("RemoteReel")) ||
                FParse::Param(FCommandLine::Get(),TEXT("LaunchProof")) ||
                FParse::Value(FCommandLine::Get(),TEXT("ReactionReel="),Reel);
#endif
        }
        if(Exit->Pose && Exit->Frame!=GFrameCounter){
            Exit->Tip=Exit->Pose->Tip;
            Exit->Pose.Reset();
        }
        const double Distance=FVector::Distance(Exit->First,FlightAt);
        Exit->Finished=!Exit->Started || Distance>=240.;
        if(!Exit->Finished){
            Launching=true;
            // Initial sync and prediction can both run before the first draw.
            AtLip=Exit->Frame==GFrameCounter;
            // Initial replication runs before the remote arm and drum recoil.
            // The gear pool ticks after the rig. Refresh only on the launch frame.
            if(AtLip && Dt>0.f && State->GetNetMode()==NM_Client && !Exit->Owner){
                FVector Posed;
                bool Local=false;
                const UStaticMeshComponent* Stock=nullptr;
                if(Row && FindTip(*State,*Row,*Exit,Posed,Local,&Stock) && !Local && FVector::DistSquared(Posed,Exit->Tip)<30.*30.){
                    Exit->Tip=Posed;
                    if(Arch==EArchetype::TranslocatorDisc) MatchDisc(*Exit,*Stock);
                }
            }
            At=AtLip?Exit->Tip:Exit->Position(FlightAt);
            LaunchView.OwnerExit=Exit->Owner;
            LaunchView.ExitScale=.10+.90*FMath::SmoothStep(0.,120.,AtLip?0.:Distance);
        }
    }
    if(Exit && Exit->Started) Exit->Previous=FlightAt;
    auto* Disc=Exit?Exit->Disc.Get():nullptr;
    const double Release=Disc && Launching?FMath::SmoothStep(0.,120.,AtLip?0.:FVector::Dist(Exit->First,FlightAt)):1.;
    FRotator Rot = Core->GetComponentRotation();
    const double Now = State->GetWorld() ? State->GetWorld()->GetTimeSeconds() : 0.0;
    if (Arch == EArchetype::ShockCore)
    {
        Rot = FRotator(float(FMath::Fmod(Now * 220.0, 360.0)), float(FMath::Fmod(Now * 310.0, 360.0)), float(FMath::Fmod(Now * 140.0, 360.0)));
        const float Pulse = 0.25f + 0.05f * FMath::Sin(float(Now) * 14.f);
        Core->SetWorldScale3D(FVector(Pulse));
    }
    else if (Arch == EArchetype::BioGlob)
    {
        Rot = bField ? FRotator::ZeroRotator : Velocity.Rotation();
    }
    else if (Arch == EArchetype::Grenade)
    {
        Rot = FRotator(float(FMath::Fmod(Now * 440.0, 360.0)), float(FMath::Fmod(Now * 286.0, 360.0)), float(FMath::Fmod(Now * 352.0, 360.0)));
    }
    else if (Arch == EArchetype::FlakShard)
    {
        // Keep the blazing incandescent tail locked behind the flight vector with fast axial roll!
        const FRotator DirRot = Velocity.IsNearlyZero() ? Rot : Velocity.Rotation();
        Rot = FRotator(DirRot.Pitch, DirRot.Yaw, float(FMath::Fmod(Now * 720.0, 360.0)));
    }
    else if (Arch == EArchetype::TranslocatorDisc)
    {
        const FVector Normal = bField ? BeaconNormal.GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector) : FVector::UpVector;
        // Seat the existing face against the surface without resetting the
        // orange compass to an arbitrary world bearing on the landing tick.
        Rot = bField ? (FQuat::FindBetweenNormals(Core->GetUpVector(),Normal)*Core->GetComponentQuat()).Rotator()
                     : Disc ? Disc->Rotation(Now,Release).Rotator() : FRotator(0.f,FMath::Fmod(Now*540.,360.),0.f);
    }
    else if (Arch == EArchetype::RipperBlade)
    {
        const FRotator DirRot = Velocity.IsNearlyZero() ? Rot : Velocity.Rotation();
        Rot = FRotator(DirRot.Pitch, float(FMath::Fmod(Now * 1800.0, 360.0)), DirRot.Roll);
    }
    else if (!Velocity.IsNearlyZero())
    {
        Rot = Velocity.Rotation();
        if (Arch == EArchetype::PlasmaBolt) Rot.Roll = FMath::Fmod(Now * 570., 360.);
    }
    if (Arch == EArchetype::Grenade)
    {
        if (auto* Chassis = FindChassis(Core))
        {
            if (auto* Fuse = Cast<UMaterialInstanceDynamic>(Chassis->GetMaterial(Chassis->GetNumSections()-1)))
            {
                const float T = FMath::Square(.5f + .5f * FMath::Sin(float(Now) * 18.f));
                Fuse->SetScalarParameterValue(TEXT("Glow"), 2.f + 10.f * T);
                Fuse->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f,.045f + .39f * T,.015f));
            }
        }
    }
    // Only remote proxies need presentation-space contact. Local simulation
    // already checks each collision-clamped fixed step, including ricochets.
    if(Dt>0.f && !bField && !State->ActiveFalls.IsEmpty() && State->GetNetMode()==NM_Client && !Velocity.IsNearlyZero()){
        if((FlightAt-Previous).SizeSquared()<=FMath::Square(1.5*Velocity.Size()*Dt+4.))
            State->TraceRemains(Previous,FlightAt,Core,bCircuit && Kind==CircuitPlay::Bloom?1.6f:1.35f);
    }
    if(Disc && !bField && !AtLip && Release>=1. && State->GetNetMode()==NM_Client){
#if WITH_EDITOR
        const FVector Before=At;
#endif
        if(Disc->CatchFloor(*State->GetWorld(),Core->GetComponentLocation(),At)){
#if WITH_EDITOR
            if(Exit->Audit && Dt>0.f){
                const FVector Hit=At-FVector::UpVector*1.5;
                UE_LOG(LogTemp,Display,TEXT("DISC contact id=%u engine=%llu before=%.5f,%.5f,%.5f hit=%.5f,%.5f,%.5f"),
                    Core->GetUniqueID(),uint64(GFrameCounter),Before.X,Before.Y,Before.Z,Hit.X,Hit.Y,Hit.Z);
            }
#endif
        }
    }
    Core->SetWorldLocationAndRotation(At, Rot);
    if (Arch == EArchetype::TranslocatorDisc && Visual)
    {
        // PlayCore leaves the proxy 2 cm off the surface. Seat the 1.457 cm
        // lower half of the disc with a small gap, without moving the proxy.
        const bool Authored = Visual->ComponentHasTag(TEXT("ArenaBeaconPivot"));
        Visual->SetRelativeRotation(Authored ? FRotator::ZeroRotator : FRotator(90,0,0));
        Visual->SetWorldLocation(bField ? At - Core->GetUpVector()*.5 : At);
    }
    const bool FromBarrel=Exit && Exit->Started;
    if (Visual && !FromBarrel && IsEclipseBolt(Kind, bCircuit, bRelay))
        FrameEclipseBolt(Core, Visual, At);
    const bool Guarded = Visual && (FromBarrel || Wisp || Arch == EArchetype::BioGlob || bRelay || IsVortexRocket(Kind, bCircuit, bRelay) ||
        (!bCircuit && !bField && Arch == EArchetype::Grenade));
    if (Guarded)
    {
        // Sticky globs sit 2 cm from a wall, floor or ceiling. Vault has
        // no replicated surface normal, so retain at least 3.7 cm of gel
        // in every direction, even on a split droplet close to the eye.
        double Settled = Arch == EArchetype::BioGlob && bField ? .84 + .08*FMath::Sin(Now*10.) :
            Arch==EArchetype::TranslocatorDisc && bField ? 1. : 0.;
        if(Arch==EArchetype::TranslocatorDisc && Visual->ComponentHasTag(TEXT("ArenaBeaconPivot"))){
            // Keep the carried diameter on release. Ordinary projectile
            // attenuation shrank the same disc to a speck between poses.
            Settled=Disc?FMath::Lerp(Disc->Size,1.,Release):1.;
        }
        LaunchView.Apply(Core, Visual, At, Arch, Settled, IsEclipseBolt(Kind,bCircuit,bRelay));
        if(FromBarrel && Arch==EArchetype::ShockCore)
            Core->SetWorldScale3D(Core->GetComponentScale()*Visual->GetComponentScale());
    }
#if WITH_EDITOR
    const bool Immediate=AtLip && Exit->Owner && State->HasAuthority() &&
        (Arch==EArchetype::TranslocatorDisc || (bRelay && (Kind==Relay::Anchor || Kind==Relay::Courier)));
    if(AtLip && Exit->Audit && Visual && (Immediate ? Dt==0.f : Dt>0.f)){
        if(!Exit->Owner && Arch==EArchetype::TranslocatorDisc){
            // Initial replication and prediction can both run before this draw.
            UE_LOG(LogTemp,Display,TEXT("DISC origin id=%u engine=%llu first=%.5f,%.5f,%.5f"),
                Core->GetUniqueID(),GFrameCounter,Exit->First.X,Exit->First.Y,Exit->First.Z);
        }
        if(Exit->Owner && Wisp) ArenaReactionReel::ObserveWispMesh(Core);
        const auto* Visible=Visual->ComponentHasTag(TEXT("ArenaLaunchProxy"))?static_cast<const USceneComponent*>(Visual):Core;
        const FVector Draw=Core->GetComponentLocation();
        const double Depth=FVector::DotProduct(Draw-LaunchView.Eye,LaunchView.Forward);
        const auto* Row=LaunchRow(Kind,bCircuit,bRelay);
        FString Form=FPaths::GetCleanFilename(Row->Collector).RightChop(3);
        Form.RemoveFromEnd(TEXT("158"));
        if(Exit->Owner) ArenaReactionReel::ObserveLaunch(Core,Visible,uint8(Row->Form),Exit->RightPort);
        UE_LOG(LogTemp,Display,TEXT("%s mesh view=%s%s alt=%d id=%u engine=%llu visible=%d scale=%.5f depth=%.3f gap=%.3f"),
            Wisp?TEXT("WISP"):TEXT("EXIT"),Exit->Owner?TEXT("owner"):TEXT("world"),Wisp?TEXT(""):*(TEXT(" form=")+Form),
            int32(bAlt),Core->GetUniqueID(),uint64(GFrameCounter),
            int32(Visible->IsVisible() && Visual->IsVisible() && Visible->IsRegistered()),Visible->GetComponentScale().X,
            Depth,FVector::Distance(Draw,Exit->Tip));
    }
#endif
    if(AtLip) return;

    // Emit tailored trails (billowing smoke + embers for rockets/grenades/flak shells, sparks for flak shards, green drips for bio-globs).
    if (Dt > 0 && !bField && Arch != EArchetype::ShockCore && Arch != EArchetype::Nail && Arch != EArchetype::PlasmaBolt)
    {
        TrailTimer -= Dt;
        for (int32 Sample = 0; TrailTimer <= 0.f && Sample < 4; ++Sample)
        {
            const FVector SamplePoint=FlightAt + Velocity * FMath::Max(TrailTimer, -Dt);
            const FVector SampleAt=Launching?Exit->Position(SamplePoint):SamplePoint;
            TrailTimer += (Arch == EArchetype::Rocket || Arch == EArchetype::RedeemerNuke) ? 0.022f
                : (Arch == EArchetype::FlakShard) ? 0.016f
                : (Arch == EArchetype::Grenade || Arch == EArchetype::FlakShell) ? 0.036f
                : 0.048f;
            if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
            {
                const FVector Dir = Velocity.IsNearlyZero() ? FVector::ForwardVector : Velocity.GetSafeNormal();
                const double BackOff = (Arch == EArchetype::RedeemerNuke) ? 54.0 : (Arch == EArchetype::Rocket) ? 30.0 : 10.0;
                const double Tail = Guarded ? BackOff * LaunchView.ScaleAt(SampleAt) : BackOff;
                const FVector ExhaustAt = SampleAt - Dir * Tail;
                if(Launching && FVector::DotProduct(ExhaustAt-Exit->Tip,Dir)<=0.) continue;
                if (Arch == EArchetype::Rocket || Arch == EArchetype::RedeemerNuke || Arch == EArchetype::Grenade || Arch == EArchetype::FlakShell)
                {
                    const FLinearColor SmokeCol = (Arch == EArchetype::RedeemerNuke)
                        ? FLinearColor(.75f, .86f, .96f)
                        : FLinearColor(.42f, .44f, .48f);
                    const float SmokeScale = (Arch == EArchetype::RedeemerNuke) ? 1.75f : (Arch == EArchetype::Rocket) ? 1.10f : 0.72f;
                    const float Strength = Guarded ? LaunchView.SmokeAt(ExhaustAt) : 1.f;
                    if (Strength > 0.f){
                        if(!Pool->EmitProjectileTrail(ExhaustAt, -Dir, SmokeCol, SmokeScale * Strength)) continue;
#if WITH_EDITOR
                        if(FromBarrel && Exit->Audit && !Exit->TrailSeen){
                            Exit->TrailSeen=true;
                            UE_LOG(LogTemp,Display,TEXT("%s trail id=%u ahead=%.2f"),Wisp?TEXT("WISP"):TEXT("EXIT"),Core->GetUniqueID(),
                                FVector::DotProduct(ExhaustAt-Exit->Tip,Dir));
                        }
#endif
                    }
                }
                else if (Arch == EArchetype::FlakShard)
                {
                    Pool->EmitProjectileTrail(ExhaustAt, -Dir, FLinearColor(1.f, .72f, .22f), 0.95f);
                }
                else if (Arch == EArchetype::BioGlob)
                {
                    const float Strength = LaunchView.SmokeAt(ExhaustAt);
                    if (Strength > 0.f && Pool->EmitProjectileTrail(ExhaustAt, -Dir, FLinearColor(.30f, 1.f, .08f), (bAlt ? 0.85f : 0.45f)*Strength)){
#if WITH_EDITOR
                        if(FromBarrel && Exit->Audit && !Exit->TrailSeen){
                            Exit->TrailSeen=true;
                            UE_LOG(LogTemp,Display,TEXT("EXIT trail id=%u ahead=%.2f"),Core->GetUniqueID(),
                                FVector::DotProduct(ExhaustAt-Exit->Tip,Dir));
                        }
#endif
                    }
                }
            }
        }
    }
}

void Retire(UStaticMeshComponent* Core)
{
    if (!Core) return;
    TArray<USceneComponent*> Kids;
    Core->GetChildrenComponents(true, Kids);
    for (USceneComponent* Kid : Kids)
    {
        if (IsValid(Kid)) Kid->DestroyComponent();
    }
    Core->DestroyComponent();
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVaultFlightArtTest, "ModArena.Gear.VaultFlightArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaVaultFlightArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Vault fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Vault fixture actors"), State && PC && State->Alloy)) return false;
    PC->SetAsLocalPlayerController();
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    auto Check = [&](bool Alt, bool Shard)
    {
        auto* Core = NewObject<UStaticMeshComponent>(State);
        Core->SetStaticMesh(State->Sphere);
        Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Core->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Core); };
        Core->SetWorldLocation(Eye);
        Dress(Core, State, CircuitPlay::Vault, true, false, Alt, Shard);
        auto* Visual = FindChassis(Core);
        UPointLightComponent* Light = nullptr;
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
        if (!TestTrue(TEXT("Vault chassis and light"), Visual && Light && Visual->GetNumSections()==1)) return;
        TestTrue(TEXT("No shell at spawn"), !Core->IsVisible() && !Visual->IsVisible() && Light->Intensity == 0.f);
        auto* Gel = Cast<UMaterialInstanceDynamic>(Visual->GetMaterial(0));
        TestTrue(TEXT("Controlled gel emission"), Gel && Gel->K2_GetScalarParameterValue(TEXT("Glow")) > 0.f &&
            Gel->K2_GetScalarParameterValue(TEXT("Glow")) < 1.f && Light->AttenuationRadius <= 130.f);
        const auto* Mesh = Visual->GetProcMeshSection(0);
        if (!TestTrue(TEXT("Rounded lobes"), Mesh && Mesh->ProcVertexBuffer.Num() > 200)) return;
        double Radius = 0.;
        bool Smooth = true;
        for (const auto& Vtx : Mesh->ProcVertexBuffer)
        {
            Radius = FMath::Max(Radius, double(Vtx.Position.Size()));
            Smooth &= Vtx.Normal.IsNormalized();
        }
        TestTrue(TEXT("Smooth rounded profile, smaller split droplets"), Smooth &&
            (Shard ? Radius < 9. : Alt ? Radius > 12. && Radius < 15. : Radius > 9. && Radius < 11.));
        float Timer = 0.f;
        FLaunchFrame View;
        View.Eye = Eye;
        View.Forward = Aim;
        for (double D : {-5., 0., 18., 36., 73., 110., 220., 380., 525., 32.})
        {
            const FVector At = Eye + Aim*D;
            Update(Core, State, At, Aim*2200., CircuitPlay::Vault, true, false, Timer, 1.f/60, Alt, Shard);
            const double Scale = View.ScaleAt(At);
            TestTrue(TEXT("Vault flight follows proxy without exposing sphere"),
                Core->GetComponentLocation().Equals(At,.001) && !Core->IsVisible() &&
                Visual->IsVisible()==(D>24.) && Visual->GetComponentScale().Equals(FVector(FMath::Max(.001,Scale)),.0001));
            if (D <= 110.)
                TestTrue(TEXT("No launch spill or drips"), Light->Intensity == 0.f && View.SmokeAt(At-Aim*10.) == 0.f);
            if (D > 24.)
                TestTrue(TEXT("Bounded gel footprint"), Radius*Scale/(D-Radius*Scale) < .036);
            if (D >= 524.)
                TestTrue(TEXT("Visible full flight"), Scale == 1. && Light->Intensity > 0.f && Light->Intensity <= 1.f);
        }
        if (!Alt || Shard)
        {
            const FVector At = Eye + Aim*20.;
            const float Before = Timer;
            Update(Core, State, At, FVector::ZeroVector, CircuitPlay::Vault, true, true, Timer, 1.f/60, Alt, Shard);
            const FVector Size = Visual->GetComponentScale();
            TestTrue(TEXT("Contact stays seated without a floor assumption, spill or trail"),
                Visual->IsVisible() && !Core->IsVisible() && Visual->GetComponentLocation().Equals(At,.001) &&
                Size.GetMin() >= .75 && Size.GetMax() <= .93 && Light->Intensity == 0.f && Timer == Before);
        }
    };
    Check(false,false);
    Check(true,false);
    Check(true,true);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaWispExitTest, "ModArena.Gear.WispExit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaWispExitTest::RunTest(const FString&)
{
    FLaunchFrame View;
    View.Forward=FVector::ForwardVector;
    View.OwnerExit=true;
    View.ExitScale=.1;
    for(double Depth:{22.,30.,45.,65.}){
        const FVector Tip(Depth,7.,-8.);
        const double JetPixels=12.4*View.ScaleAt(Tip)*640./(Depth*FMath::Tan(FMath::DegreesToRadians(53.)));
        TestTrue(TEXT("Visible jet, no smoke at the owner's bore"),JetPixels>=6. && JetPixels<12. && View.SmokeAt(Tip)==0.f);
    }
    for(double Across:{-21.25,-9.,0.,9.,21.25}){
        FBarrelExit Exit;
        Exit.First=FVector(0.,Across,0.);
        Exit.Tip=FVector(95.,14.,-24.);
        FVector Last=Exit.Position(Exit.First);
        TestTrue(TEXT("Every lane starts at the same muzzle"),Last.Equals(Exit.Tip));
        for(int32 Cm=1;Cm<=260;++Cm){
            const FVector Path=Exit.First+FVector(Cm,Across*.008*Cm,0.);
            const FVector Draw=Exit.Position(Path);
            TestTrue(TEXT("No backwards travel or residual offset"),Draw.X>Last.X && (Cm<240 || Draw.Equals(Path)));
            Last=Draw;
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVortexFlightArtTest, "ModArena.Gear.VortexFlightArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaVortexFlightArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Rocket fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Rocket fixture actors"), State && PC)) return false;
    PC->SetAsLocalPlayerController();
    if (!TestTrue(TEXT("Rocket local viewport"), PC->IsLocalController() && World->GetFirstPlayerController() == PC)) return false;
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    auto CheckRocket = [&](uint8 Kind, bool Circuit, bool Relay, bool Guarded)
    {
        auto* Core = NewObject<UStaticMeshComponent>(State);
        Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Core->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Core); };
        Core->SetWorldLocation(Eye);
        Dress(Core, State, Kind, Circuit, false, false, false, Relay);
        auto* Visual = FindChassis(Core);
        UPointLightComponent* Light = nullptr;
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
        if (!TestTrue(TEXT("Authored warhead and plume"), Visual && Light && Visual->IsUsingAbsoluteScale() &&
            GetNameSafe(Core->GetStaticMesh()) == TEXT("SM_Proj_Rocket"))) return;
        TestTrue(TEXT("Dress guards close rockets before velocity arrives"), Core->IsVisible() == !Guarded &&
            Visual->IsVisible() == !Guarded && Light->Intensity == (Guarded ? 0.f : 26.f));
        float Timer = 0.f;
        FLaunchFrame View;
        View.Eye = Eye;
        View.Forward = Aim;
        for (double Depth : {-10., 12., 29., 58., 87.5, 150., 310., 524., 700., 15.})
        {
            // A lateral offset must not inflate the scale at shallow view depth.
            const FVector Point = Eye + Aim * Depth + Facing.Quaternion().GetRightVector() * 23.;
            const float Dt = Depth == 58. ? 0.f : 1.f/60;
            const float Before = Timer;
            Update(Core, State, Point, Aim * 1750., Kind, Circuit, false, Timer, Dt, false, false, Relay);
            TestTrue(TEXT("Sweep center, collision and sync timer unchanged"),
                Core->GetComponentLocation().Equals(Point,.001) && Visual->GetComponentLocation().Equals(Point,.001) &&
                Core->GetCollisionEnabled() == ECollisionEnabled::NoCollision && (Dt > 0.f || Timer == Before));
            const double Scale = Guarded ? View.ScaleAt(Point) : 1.;
            const bool Visible = Scale > 0.;
            TestTrue(TEXT("Both layers and tagged light follow guarded rocket depth"),
                Core->IsVisible() == Visible && Visual->IsVisible() == Visible &&
                Core->GetComponentScale().Equals(FVector(FMath::Max(.001,Scale)),.0001) &&
                Visual->GetComponentScale().Equals(Core->GetComponentScale(),.0001) &&
                FMath::Abs(Light->Intensity - 26. * Scale * Scale) < .001);
            if (Guarded && Visible)
            {
                const double Near = Depth - 50. * Scale;
                TestTrue(TEXT("Bounded bright exhaust"), Near > 0. && 12.4 * Scale / Near < .032);
                const float Smoke = View.SmokeAt(Point - Aim * (30. * Scale));
                if (Depth <= 87.5) TestTrue(TEXT("First 50 ms stay clear"), Scale < .05 && Smoke == 0.f);
                if (Depth == 310.) TestTrue(TEXT("Visible flight ramp"), Scale > .5 && Smoke > 0.f && Smoke < 1.f);
                if (Depth >= 524.) TestTrue(TEXT("Full rocket and trail"), Scale > .9999 && Smoke > .9999f);
            }
        }
    };
    CheckRocket(5,false,false,true);
    CheckRocket(CircuitPlay::Wisp,true,false,true);
    CheckRocket(3,false,true,true);
    CheckRocket(6,false,true,true);
    TestTrue(TEXT("No slot aliasing"), !IsVortexRocket(5,true,false) && !IsVortexRocket(5,false,true) &&
        !IsVortexRocket(4,false,false) && !IsVortexRocket(8,false,false));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRelayLaunchArtTest, "ModArena.Gear.RelayLaunchArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaRelayLaunchArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Relay fixture actors"), State && PC)) return false;
    PC->SetAsLocalPlayerController();
    if (!TestTrue(TEXT("Relay local viewport"), PC->IsLocalController() && World->GetFirstPlayerController() == PC)) return false;
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    {
        // Salt's missing-prop fallback calls Dress alone, without a flight tick.
        auto* Shell = NewObject<UStaticMeshComponent>(State);
        Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shell->SetStaticMesh(State->Sphere);
        Shell->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Shell); };
        Dress(Shell, State, 4, false, true);
        auto* Visual = FindChassis(Shell);
        TestTrue(TEXT("Stationary grenade fallback visible immediately"),
            Shell->IsVisible() && Visual && Visual->IsVisible());
    }
    for (uint8 Kind : {0,1,2,4})
    {
        const bool Relay = Kind != 4;
        const bool Pipe = Kind == 1 || !Relay;
        auto* Core = NewObject<UStaticMeshComponent>(State);
        Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Core->SetStaticMesh(State->Sphere);
        Core->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Core); };
        Core->SetWorldLocation(Eye);
        Dress(Core, State, Kind, false, false, false, false, Relay);
        auto* Visual = FindChassis(Core);
        UPointLightComponent* Light = nullptr;
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
        if (!TestTrue(TEXT("Relay visual, light and expected shell"), Visual && Visual->IsUsingAbsoluteScale() &&
            Light && (Pipe ? GetNameSafe(Core->GetStaticMesh()) == TEXT("SM_Proj_Grenade") :
                Core->GetStaticMesh() == State->Sphere))) return false;
        TestTrue(TEXT("No full-size first draw"), !Core->IsVisible() && !Visual->IsVisible() && Light->Intensity == 0.f);
        float Timer = 0.f;
        for (double Depth : {12.,28.,58.,80.,145.,240.,300.,410.,660.,24.})
        {
            const FVector Point = Eye + Aim * Depth + Facing.Quaternion().GetRightVector() * (Pipe ? 0. : Kind ? 6. : -6.);
            const FVector Velocity = Pipe ? Aim * 1350. + FVector(0,0,250) : Aim * (Kind ? 2600. : 2800.);
            Update(Core, State, Point, Velocity, Kind, false, false, Timer, 0.f, false, false, Relay);
            const double Scale = FMath::SmoothStep(24., Pipe ? 650. : 290., Depth);
            TestTrue(TEXT("Proxy and absolute accents stay centered on the wire position"),
                Core->GetComponentLocation().Equals(Point,.001) && Visual->GetComponentLocation().Equals(Point,.001) &&
                Core->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Timer == 0.f);
            TestTrue(TEXT("Visible shell or hidden nail proxy, with matching emitter power"),
                Core->IsVisible() == (Pipe && Scale > 0.) && Visual->IsVisible() == (Scale > 0.) &&
                Visual->GetComponentScale().Equals(FVector(FMath::Max(.001,Scale)),.0001) &&
                Core->GetComponentScale().Equals(Pipe ? Visual->GetComponentScale() : FVector(.001),.0001) &&
                FMath::Abs(Light->Intensity - (Pipe ? 10. : 1.) * Scale * Scale) < .001);
            const double Near = Depth - (Pipe ? 19. : 24.) * Scale;
            TestTrue(TEXT("Small projected end-on silhouette through launch and approach"),
                Near > 0. && (Pipe ? 38. : 5.6) * Scale / Near < (Pipe ? .07 : .025));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBeaconArtTest, "ModArena.Gear.BeaconArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaBeaconArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Beacon world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    if (!TestNotNull(TEXT("Beacon fixture"), State)) return false;
    auto* Core = NewObject<UStaticMeshComponent>(State);
    Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Core->RegisterComponent();
    constexpr uint8 Slot = CircuitPlay::Translocator;
    float Timer = 0.f;
    FBarrelExit Release;
    Release.Started=true;
    Release.Disc=MakeShared<FDiscPose>();
    Release.Disc->Start=FRotator(-38.,18.,-7.).Quaternion();
    Release.Disc->Size=.52f;
    Release.First=FVector(175.,-512.,100.);
    Release.Tip=Release.First;
    Release.Frame=GFrameCounter;
    Release.Player=1;
    Release.Disc->Time=World->GetTimeSeconds();
    Release.Pose=MakeShared<FOwnerPose>();
    Release.Pose->Tip=Release.Tip;
    TestTrue(TEXT("Last held angle survives the launch and levels during flight"),
        Release.Disc->Rotation(Release.Disc->Time,0.).Equals(Release.Disc->Start,.001) &&
        Release.Disc->Rotation(Release.Disc->Time+.05,.5).GetUpVector().Z>Release.Disc->Start.GetUpVector().Z &&
        Release.Disc->Rotation(Release.Disc->Time+.10,1.).GetUpVector().Equals(FVector::UpVector,.001));
    Update(Core,State,Release.First,FVector(80,30,120),Slot,true,false,Timer,0.f,false,false,false,FVector::UpVector,&Release);
    auto* Released=FindChassis(Core);
    if(!TestTrue(TEXT("Disc releases at held scale and orientation"),Released &&
        Released->GetComponentScale().Equals(FVector(.52),.001) &&
        Core->GetComponentQuat().Equals(Release.Disc->Start,.001))) return false;
    // Reproduce the last two observer samples before an overdue floor packet.
    auto* Pad=NewObject<UBoxComponent>(State);
    Pad->SetBoxExtent(FVector(100.,100.,5.));
    Pad->SetWorldLocation(FVector(-1152.,223.,-5.));
    Pad->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Pad->SetCollisionObjectType(ECC_WorldDynamic);
    Pad->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Pad->RegisterComponent();
    FVector Predicted(-1152.55086,223.38049,-1.03721);
    const FVector Prior(-1143.86916,202.35444,15.11422);
    auto* Crossing=NewObject<UBoxComponent>(State);
    Crossing->SetBoxExtent(FVector(50.,50.,1.));
    Crossing->SetWorldLocation(FVector(-1152.,223.,7.));
    Crossing->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Crossing->SetCollisionObjectType(ECC_Pawn);
    Crossing->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Crossing->RegisterComponent();
    FVector Edge(-1152.,322.,.7);
    TestTrue(TEXT("Skimming the floor edge clears the rim without sticking"),
        Release.Disc->CatchFloor(*World,Prior,Edge) && !Release.Disc->Floor.IsSet() &&
        Edge.Equals(FVector(-1152.,322.,1.5),.001));
    FVector Beyond(-1152.,334.,.4);
    TestFalse(TEXT("No false floor past the ledge"),Release.Disc->CatchFloor(*World,Edge,Beyond));
    TestTrue(TEXT("Late landing packet keeps visible disc above floor"),
        Release.Disc->CatchFloor(*World,Prior,Predicted) && FMath::Abs(Predicted.Z-1.5)<.001);
    FVector Later=Predicted+FVector(-9.,21.,-16.);
    TestTrue(TEXT("Extra prediction cannot drag the disc under the floor"),
        Release.Disc->CatchFloor(*World,Predicted,Later) && Later.Equals(Predicted,.001));
    FVector Corrected=Prior;
    TestFalse(TEXT("Above-floor correction resumes flight"),Release.Disc->CatchFloor(*World,Later,Corrected));
    Crossing->DestroyComponent();
    Pad->DestroyComponent();
    const FVector Surface(175.,-512.,100.);
    Update(Core,State,Surface+FVector::UpVector*2.,FVector::ZeroVector,Slot,true,true,
           Timer,0.f,false,false,false,FVector::UpVector,&Release);
    TestTrue(TEXT("Same-frame floor contact cancels the late launch pose"),
        !Release.Pose && Released->GetComponentLocation().Equals(Surface+FVector::UpVector*1.5,.001) &&
        Released->GetUpVector().Equals(FVector::UpVector,.001) && Released->GetComponentScale().Equals(FVector::OneVector,.001));
    for (FVector Normal : {FVector::ZeroVector,FVector::UpVector,FVector::ForwardVector,-FVector::UpVector})
    {
        const bool Landed = !Normal.IsZero();
        const FVector At=Surface+Normal*2.;
        Update(Core, State, At, Landed ? FVector::ZeroVector : FVector(80,30,120), Slot, true,
               Landed, Timer, 0.f, false, false, false, Normal);
        auto* Pivot = FindChassis(Core);
        if (!TestTrue(TEXT("Exactly one deployed disc"), Pivot && Pivot->GetNumChildrenComponents()==1)) return false;
        auto* Disc = Cast<UStaticMeshComponent>(Pivot->GetChildComponent(0));
        if (!TestTrue(TEXT("Same indexed disc as the controller"), Disc && Disc->GetStaticMesh() &&
            Disc->GetStaticMesh()->GetFName()==TEXT("SM_Translocator158_Action") &&
            Disc->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;
        const FVector Hub=Disc->GetComponentTransform().TransformPosition(FVector(20,0,.5));
        TestTrue(TEXT("Disc stays on the flight axis and clears contact surface"),
            Core->GetComponentLocation().Equals(At,.001) && Hub.Equals(Surface+Normal*1.5,.001) &&
            Disc->GetUpVector().Equals(Landed?Normal:FVector::UpVector,.001));
    }
    Retire(Core);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaEclipseFlightArtTest, "ModArena.Gear.EclipseFlightArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaEclipseFlightArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Eclipse fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Eclipse fixture actors"), State && PC)) return false;
    PC->SetAsLocalPlayerController();
    if (!TestTrue(TEXT("Eclipse local viewport"), PC->IsLocalController() && World->GetFirstPlayerController() == PC)) return false;
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    auto* Core = NewObject<UStaticMeshComponent>(State);
    Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Core->RegisterComponent();
    Core->SetWorldLocation(Eye);
    Dress(Core, State, 8, false, false);
    auto* Visual = FindChassis(Core);
    UPointLightComponent* Light = nullptr;
    for (USceneComponent* Child : Core->GetAttachChildren())
        if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
    if (!TestTrue(TEXT("Eclipse shell and light mounted"), Visual && Light)) return false;
    TestTrue(TEXT("No unaligned launch shell or light"), !Visual->IsVisible() && Light->Intensity == 0.f);
    TestTrue(TEXT("Only Base Eclipse"),
        IsEclipseBolt(8,false,false) && !IsEclipseBolt(8,true,false) && !IsEclipseBolt(8,false,true) &&
        !IsEclipseBolt(CircuitPlay::Chorus,true,false) && !IsEclipseBolt(5,false,false));
    float Timer = 0.f;
    for (double Distance : {0., 12., 40., 80., 160., 300., 420., 600., 8.})
    {
        const FVector Point = Eye + Aim * Distance;
        Update(Core, State, Point, Aim * 2400., 8, false, false, Timer, 1.f/60);
        TestTrue(TEXT("Flight and proxy center unchanged"), Core->GetComponentLocation().Equals(Point,.001) &&
            Visual->GetComponentLocation().Equals(Point,.001));
        TestEqual(TEXT("Eye clearance in both directions"), Visual->IsVisible(), Distance > 18.);
        const double Scale = Visual->GetComponentScale().X;
        if (Distance <= 18.)
            TestTrue(TEXT("No spill inside camera"), Light->Intensity == 0.f);
        else
            TestTrue(TEXT("Finite near-view footprint and local light"), Scale > 0. &&
                22.4 * Scale / (Distance - 22. * Scale) < .061 && Light->Intensity > 0.f && Light->Intensity <= 4.f);
        if (Distance >= 420.) TestTrue(TEXT("Full flight shape"), FMath::IsNearlyEqual(Scale,1.,.0001));
    }
    Retire(Core);
    return !HasAnyErrors();
}
#endif
} // namespace ArenaProjectileArt
