#include "CanalPlay.h"
#include "ArenaMode.h"
#include "Fortress.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    TArray<FFortressWater> GActiveWaterVolumes;

    double SingleWaterSurface(const FFortressWater& W, const FVector& P)
    {
        const double HalfX=double(W.Size.X)*.5;
        const double HalfY=double(W.Size.Y)*.5;
        if(FMath::Abs(P.X-W.Center.X)>HalfX || FMath::Abs(P.Y-W.Center.Y)>HalfY)
            return -BIG_NUMBER;
        const double Top=double(W.SurfaceZ);
        if(!W.bHasDrain) return Top;
        const double T=FMath::SmoothStep(double(W.DrainMinX),double(W.DrainMaxX),P.X);
        const bool bMinCloser=FMath::Abs(double(W.DrainMinX)-W.Center.X)<=FMath::Abs(double(W.DrainMaxX)-W.Center.X);
        return FMath::Lerp(Top,double(W.DrainZ),bMinCloser?T:(1.-T));
    }

    FLinearColor WaterFoamColor(const FVector& P)
    {
        for(const auto& W:GActiveWaterVolumes){
            if(SingleWaterSurface(W,P)!=-BIG_NUMBER) return W.Color;
        }
        return FLinearColor(.28f,.75f,.91f);
    }
}

void Canal::SetActiveVolumes(const TArray<FFortressWater>& Volumes)
{
    GActiveWaterVolumes=Volumes;
}

void Canal::ClearActiveVolumes()
{
    GActiveWaterVolumes.Reset();
}

bool Canal::HasActiveVolumes()
{
    return !GActiveWaterVolumes.IsEmpty();
}

double Canal::SurfaceIn(FVector P,const TArray<FFortressWater>& Volumes)
{
    double Best=-BIG_NUMBER;
    for(const auto& W:Volumes){
        const double Level=SingleWaterSurface(W,P);
        if(Level>Best) Best=Level;
    }
    return Best==-BIG_NUMBER?0.:Best;
}

bool Canal::UnderwaterIn(FVector P,const TArray<FFortressWater>& Volumes)
{
    for(const auto& W:Volumes){
        const double Level=SingleWaterSurface(W,P);
        if(Level==-BIG_NUMBER) continue;
        const double Bottom=double(W.Center.Z)-double(W.Size.Z)*.5;
        if(P.Z>=Bottom && P.Z<Level) return true;
    }
    return false;
}

double Canal::ActiveSurface(FVector P,bool bLegacy2Fort)
{
    if(!GActiveWaterVolumes.IsEmpty()) return SurfaceIn(P,GActiveWaterVolumes);
    return bLegacy2Fort?Surface(P):0.;
}

bool Canal::ActiveUnderwater(FVector P,bool bLegacy2Fort)
{
    if(!GActiveWaterVolumes.IsEmpty()) return UnderwaterIn(P,GActiveWaterVolumes);
    return bLegacy2Fort?Underwater(P):false;
}

double Canal::Surface(FVector P)
{
    const double X=FMath::Abs(P.X),Y=FMath::Abs(P.Y);
    if(X<=1540 && Y<1612) return 214;
    if(X<2500 && Y>=600 && Y<=1160)
        return 214.-211.*FMath::SmoothStep(2300.,2500.,X);
    return 0;
}

void Canal::Grade(FPostProcessSettings& PP)
{
    PP.bOverride_SceneColorTint=true;
    PP.SceneColorTint=FLinearColor(.39f,.85f,.96f);
    PP.bOverride_ColorContrast=true;
    PP.ColorContrast=FVector4(1.,1.,1.,.88);
    PP.bOverride_VignetteIntensity=true;
    PP.VignetteIntensity=.53f;
}

void UArenaMovement::UpdateCharacterStateBeforeMovement(float Dt)
{
    Super::UpdateCharacterStateBeforeMovement(Dt);
    if(!HasValidData() || (!IsMovingOnGround() && !IsFalling() && !IsSwimming())) return;
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(!S) return;
    const bool bLegacy2Fort=S->Layout==TEXT("2Fort");
    const bool bUseVolumes=FFortressMap::IsFortressLayout(S->Layout) && Canal::HasActiveVolumes();
    if(!bLegacy2Fort && !bUseVolumes) return;
    const FVector At=UpdatedComponent->GetComponentLocation();
    const bool Wet=bUseVolumes?Canal::UnderwaterIn(At,GActiveWaterVolumes):(At.Z>0 && At.Z<Canal::Surface(At));
    if(Wet && !IsSwimming()){
        bGroundStep=false;
        SetMovementMode(MOVE_Swimming);
        Velocity.Z*=.38;
    }else if(!Wet && IsSwimming()){
        SetMovementMode(MOVE_Falling);
    }
}

// The drain's spill edge slopes down to the floor, so depth is analytic
// instead of relying on overlapping brush volumes in a generated level.
// Use the normal character movement prediction, capsule sweeps and slide.
void UArenaMovement::PhysSwimming(float Dt,int32 Iterations)
{
    if(Dt<MIN_TICK_TIME || !HasValidData()) return;
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    const bool bLegacy2Fort=S && S->Layout==TEXT("2Fort");
    const bool bUseVolumes=S && FFortressMap::IsFortressLayout(S->Layout) && Canal::HasActiveVolumes();
    if(!S || (!bLegacy2Fort && !bUseVolumes)){
        Super::PhysSwimming(Dt,Iterations);
        return;
    }
    const auto* P=Cast<AArenaRunner>(CharacterOwner);
    const float Pace=P?P->MovementScale()*P->HitPace(S->GetServerWorldTimeSeconds())*(P->HasteTime>0?1.35f:1.f):1.f;
    const FVector Input=(Acceleration/FMath::Max(GetMaxAcceleration(),1.f)).GetClampedToMaxSize(1.);
    const double Speed=S->Rules.Speed*.68*Pace;
    float Remaining=Dt;
    while(Remaining>=MIN_TICK_TIME && Iterations<MaxSimulationIterations && IsSwimming()){
        const FVector At=UpdatedComponent->GetComponentLocation();
        const double Level=Canal::ActiveSurface(At,bLegacy2Fort);
        const bool bStillWet=bUseVolumes?Canal::UnderwaterIn(At,GActiveWaterVolumes):(At.Z>=0 && At.Z<Level);
        if(!bStillWet){
            SetMovementMode(MOVE_Falling);
            StartNewPhysics(Remaining,Iterations);
            return;
        }
        const float Step=GetSimulationTimeStep(Remaining,++Iterations);
        Remaining-=Step;
        const double FloatAt=FMath::Max(90.,Level-53.);
        const double DepthError=FloatAt-At.Z;
        FVector Target=Input*Speed;
        // Tread with eyes clear. Downward input dives and holding jump surfaces.
        Target.Z=FMath::Clamp(DepthError*5.+FMath::Min(Input.Z,0.)*580.+
            FMath::Max(Input.Z,0.)*FMath::Max(0.,DepthError)*7.,-260.,270.);
        const FVector Initial=Velocity;
        Velocity=FMath::Lerp(Velocity,Target,1.-FMath::Exp(-Step*11.));
        const FVector Delta=(Initial+Velocity)*(.5*Step);
        FHitResult Hit;
        SafeMoveUpdatedComponent(Delta,UpdatedComponent->GetComponentQuat(),true,Hit);
        if(Hit.IsValidBlockingHit()){
            HandleImpact(Hit,Step,Delta);
            if(!HasValidData() || !IsSwimming()) return;
            SlideAlongSurface(Delta,1.-Hit.Time,Hit.Normal,Hit,true);
            if(!bJustTeleported) Velocity=(UpdatedComponent->GetComponentLocation()-At)/Step;
        }
    }
}

UCanalEffects::UCanalEffects()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
}

void UCanalEffects::Splash(AArenaState& S,FVector At,bool Entering)
{
    At.Z=Canal::ActiveSurface(At,S.Layout==TEXT("2Fort"))+4;
    const FLinearColor Foam=WaterFoamColor(At);
    if(auto* Pool=S.FindComponentByClass<UArenaGearPool>())
        Pool->EmitShockwave(At,Foam,Entering?96.f:46.f,Entering?.53f:.32f,Entering);
    if(!Entering) return;
    // Recycle at most four overlapping fans of ballistic water droplets.
    for(int32 J=0;J<10;++J){
        if(!Spray.IsValidIndex(Cursor)) Spray.AddDefaulted();
        auto& D=Spray[Cursor];
        Cursor=(Cursor+1)%40;
        if(!D.Mesh.IsValid()){
            auto* Bead=S.Panel(At,FVector(4),Foam,.6f,false);
            Bead->SetStaticMesh(S.Sphere);
            Bead->SetCanEverAffectNavigation(false);
            D.Mesh=Bead;
        }
        const double Theta=J*2.4;
        const FVector Out(FMath::Cos(Theta),FMath::Sin(Theta),0.);
        D.Start=At+Out*26.;
        D.Velocity=Out*(84.+17.*(J%4))+FVector(0,0,158+47*(J%5));
        D.Age=0;
        D.Mesh->SetWorldLocation(D.Start);
        D.Mesh->SetVisibility(true);
    }
}

void UCanalEffects::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,Type,Fn);
    if(auto* S=Cast<AArenaState>(GetOwner())) Present(*S,Dt);
}

void UCanalEffects::Present(AArenaState& S,float Dt)
{
    const bool bLegacy2Fort=S.Layout==TEXT("2Fort");
    const bool bUseVolumes=FFortressMap::IsFortressLayout(S.Layout) && Canal::HasActiveVolumes();
    if(bLegacy2Fort){
        for(int32 T=0;T<2;++T){
            const bool Alert=S.Flags.IsValidIndex(T) && !S.Flags[T].Home() && S.Winner<0;
            const double X=T?1.:-1.;
            const FVector Positions[]={{X*4830,0,308},{X*2330,0,1100},{X*2870,0,688}};
            for(int32 J=0;J<3;++J){
                auto& Lamp=Alerts[T][J];
                if(Alert && !Lamp.IsValid()){
                    auto* L=NewObject<UPointLightComponent>(&S);
                    L->ComponentTags.Add(TEXT("FortAlarm"));
                    L->SetMobility(EComponentMobility::Movable);
                    L->SetWorldLocation(Positions[J]);
                    L->SetIntensityUnits(ELightUnits::Candelas);
                    L->SetLightColor(T?FLinearColor(.07f,.38f,1.f):FLinearColor(1.f,.09f,.018f));
                    L->SetCastShadows(false);
                    L->SetAttenuationRadius(680);
                    L->SetSourceRadius(42);
                    L->RegisterComponent();
                    Lamp=L;
                }
                if(Lamp.IsValid()){
                    Lamp->SetVisibility(Alert);
                    if(Alert) Lamp->SetIntensity(360+180*FMath::Sin(S.Elapsed*3.5f));
                }
            }
        }
    }
    for(auto It=Swimmers.CreateIterator();It;++It)
        if(!It.Key().IsValid()) It.RemoveCurrent();
    for(TActorIterator<AArenaRunner> It(GetWorld());It;++It){
        auto* P=*It;
        const FVector At=P->GetActorLocation();
        auto& Wake=Swimmers.FindOrAdd(P);
        const bool bWet=bUseVolumes?Canal::UnderwaterIn(At,GActiveWaterVolumes):(bLegacy2Fort && Canal::Underwater(At));
        if(P->Health<=0 || P->InvisTime>0 || !bWet){
            Wake={};
            continue;
        }
        Wake.Distance+=P->GetVelocity().Size2D()*Dt;
        if(!Wake.Wet || Wake.Distance>174){
            Splash(S,At,!Wake.Wet);
            Wake.Wet=true;
            Wake.Distance=0;
        }
    }
    for(auto& D:Spray){
        if(D.Age>=1 || !D.Mesh.IsValid()) continue;
        D.Age+=Dt;
        const FVector V=D.Velocity+FVector(0,0,-980.*D.Age);
        const FVector Next=D.Start+(D.Velocity+V)*(.5*D.Age);
        if(Next.Z<D.Start.Z || D.Age>=1){
            D.Age=1;
            D.Mesh->SetVisibility(false);
            continue;
        }
        D.Mesh->SetWorldLocationAndRotation(Next,V.Rotation());
        D.Mesh->SetWorldScale3D(FVector(.058,.023,.023)*(1.-.6*D.Age));
    }
}
