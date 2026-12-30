#include "CanalPlay.h"
#include "ArenaMode.h"
#include "Fortress.h"
#include "SaltClassicMaps.h"
#include "Maps/BlockPlan.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    TArray<FFortressWater> GActiveWaterVolumes;
    // 2Fort pool steps, matching <team>_pool_up in 2Fort.map.json.
    constexpr double PoolFoot=1950.,PoolHead=2300.,PoolSill=226.;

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
    // Level all the way in. The steps rise out of it to a landing at 226 cm,
    // which holds the water back from the lower hall.
    if(X<PoolFoot+(PoolHead-PoolFoot)*214./PoolSill && Y>=600 && Y<=1160) return 214;
    return 0;
}

bool Canal::Swims(FVector P)
{
    const double X=FMath::Abs(P.X),Y=FMath::Abs(P.Y);
    const double Bed=X>PoolFoot && Y>=600 && Y<=1160?FMath::Min(PoolSill,(X-PoolFoot)*PoolSill/(PoolHead-PoolFoot)):0.;
    return P.Z>=0 && P.Z<Surface(P) && Surface(P)-Bed>130.;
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

// Ladders are known shapes, like the canal's water, so client and server agree without overlap volumes.
// Pushing at the wall climbs. Looking well down, or backing off, climbs down. Jump lets go.
static constexpr uint8 LadderMode=7;

bool UArenaMovement::OnLadder() const
{
    return MovementMode==MOVE_Custom && CustomMovementMode==LadderMode;
}

void UArenaMovement::CatchLadder(const AArenaState& S)
{
    const FVector At=UpdatedComponent->GetComponentLocation();
    const double Feet=At.Z-CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const auto* L=SaltMap::LadderAt(S.Layout,At,Feet);
    if(OnLadder()){
        if(!L) SetMovementMode(MOVE_Falling);
        else if(CharacterOwner->bPressedJump){
            Velocity=L->Out*330.+FVector(0,0,220);
            SetMovementMode(MOVE_Falling);
        }
        return;
    }
    if(!L || (!IsMovingOnGround() && !IsFalling())) return;
    const double Push=-(Acceleration|L->Out)/FMath::Max(GetMaxAcceleration(),1.f), Away=(At-L->Foot)|L->Out;
    const bool Take=IsFalling()?Feet<L->Top+10. && FMath::Abs(Push)>.2 && (Velocity|L->Out)<260.:
        Feet<L->Top-20.?Push>.3 && Away<62.:Push<-.3 && Away>14.;
    if(!Take) return;
    bGroundStep=false;
    SetMovementMode(MOVE_Custom,LadderMode);
    UE_LOG(LogTemp,Verbose,TEXT("LADDER hold at %s"),*At.ToCompactString());
    Velocity=FVector::ZeroVector;
}

void UArenaMovement::PhysCustom(float Dt,int32 Iterations)
{
    if(!OnLadder()){ Super::PhysCustom(Dt,Iterations); return; }
    if(Dt<MIN_TICK_TIME || !HasValidData()) return;
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    const FVector Input=(Acceleration/FMath::Max(GetMaxAcceleration(),1.f)).GetClampedToMaxSize(1.);
    float Remaining=Dt;
    while(Remaining>=MIN_TICK_TIME && Iterations<MaxSimulationIterations && OnLadder()){
        const FVector At=UpdatedComponent->GetComponentLocation();
        const double Feet=At.Z-CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const auto* L=S?SaltMap::LadderAt(S->Layout,At,Feet):nullptr;
        if(!L){
            SetMovementMode(MOVE_Falling);
            StartNewPhysics(Remaining,Iterations);
            return;
        }
        const float Step=GetSimulationTimeStep(Remaining,++Iterations);
        Remaining-=Step;
        const double Push=-(Input|L->Out), Away=(At-L->Foot)|L->Out;
        const double Way=(Input.Z<-.42?-1.:Push>.15?1.:Push<-.15?-1.:Input.Z>.3?1.:0.)*Input.Size();
        const FVector Along(-L->Out.Y,L->Out.X,0);
        Velocity=FVector(0,0,Way*310.)+Along*(Input|Along)*120.;
        if(Way>0 && Feet>L->Top-6.) Velocity=L->Out*-280.+FVector(0,0,Feet<L->Top+6.?140.:0.);   // over the top
        else Velocity+=L->Out*FMath::Clamp((38.-Away)*8.,-220.,220.);
        const FVector Delta=Velocity*Step;
        FHitResult Hit;
        SafeMoveUpdatedComponent(Delta,UpdatedComponent->GetComponentQuat(),true,Hit);
        if(Hit.IsValidBlockingHit()){
            HandleImpact(Hit,Step,Delta);
            if(!HasValidData() || !OnLadder()) return;
            if(Way<0 && Hit.ImpactNormal.Z>.7 && Away>30.){      // reached the floor
                SetMovementMode(MOVE_Walking);
                StartNewPhysics(Remaining,Iterations);
                return;
            }
            SlideAlongSurface(Delta,1.-Hit.Time,Hit.Normal,Hit,true);
        }
    }
}

void UArenaMovement::UpdateCharacterStateBeforeMovement(float Dt)
{
    Super::UpdateCharacterStateBeforeMovement(Dt);
    if(HasValidData())
        if(const auto* Arena=GetWorld()->GetGameState<AArenaState>(); Arena && (SaltMap::Stacked(Arena->Layout) || BlockPlan::Find(Arena->Layout))){ CatchLadder(*Arena); return; }
    if(!HasValidData() || (!IsMovingOnGround() && !IsFalling() && !IsSwimming())) return;
    const auto* S=GetWorld()->GetGameState<AArenaState>();
    if(!S) return;
    const bool bLegacy2Fort=S->Layout==TEXT("2Fort");
    const bool bUseVolumes=FFortressMap::IsFortressLayout(S->Layout) && Canal::HasActiveVolumes();
    if(!bLegacy2Fort && !bUseVolumes) return;
    const FVector At=UpdatedComponent->GetComponentLocation();
    const bool Wet=bUseVolumes?Canal::UnderwaterIn(At,GActiveWaterVolumes):(At.Z>0 && Canal::Swims(At));
    if(Wet && !IsSwimming()){
        bGroundStep=false;
        SetMovementMode(MOVE_Swimming);
        Velocity.Z*=.38;
    }else if(!Wet && IsSwimming()){
        SetMovementMode(MOVE_Falling);
    }
}

// The canal floor and the pool steps are known shapes, so depth is analytic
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
        const bool bStillWet=bUseVolumes?Canal::UnderwaterIn(At,GActiveWaterVolumes):Canal::Swims(At);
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
