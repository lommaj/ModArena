#include "RelayMode.h"
#include "RelayGrenades.h"
#include "../ArenaCatalog.h"
#include "../ArenaGear.h"
#include "../ArenaLagComp.h"
#include "../ArenaViewModel.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace RelayHeat
{
constexpr double Interval=.6;
constexpr int32 Ticks=4;
constexpr int32 Damage=3;
constexpr float Hold=.123f;
}

void RelayBlast::Ignite(ARelayRunner& Target,ARelayRunner& Source,double Now,double Seconds)
{
    if(!Target.HasAuthority() || Target.Health<=0 || Target.Frozen || Target.ProtectedNow() ||
       !Target.Scorecard() || !Source.Scorecard() || Target.Scorecard()->Team==Source.Scorecard()->Team) return;
    // Refresh without restarting the cadence or shortening an existing napalm burn.
    if(Target.BurningUntil<=Now || Target.NextScorch<=0.) Target.NextScorch=Now+RelayHeat::Interval;
    Target.Igniter=&Source;
    Target.BurningUntil=FMath::Max(Target.BurningUntil,float(Now+Seconds));
    Target.ForceNetUpdate();
}

void RelayBlast::Airblast(ARelayRunner& Shooter,FVector Start,FVector Aim)
{
    UWorld* World=Shooter.GetWorld();
    auto* Mode=World?World->GetAuthGameMode<ARelayMode>():nullptr;
    if(!Mode || !Shooter.Scorecard() || Shooter.Health<=0 || Shooter.Frozen) return;
    for(AArenaRunner* Player:Mode->Players){
        auto* Target=Cast<ARelayRunner>(Player);
        if(!IsValid(Target) || Target==&Shooter || !Target->Scorecard() || Target->Health<=0 || Target->Frozen) continue;
        const FVector Offset=Target->GetActorLocation()+FVector(0,0,38)-Start;
        if(Offset.SizeSquared()>480.*480. || (Offset.GetSafeNormal()|Aim)<.84 ||
           !Reaches(*Target,Start,&Shooter)) continue;
        if(Target->Scorecard()->Team==Shooter.Scorecard()->Team){
            if(Target->BurningUntil>0){
                Target->Extinguish();
                Target->ForceNetUpdate();
            }
        }else if(!Target->ProtectedNow()){
            Target->LaunchCharacter(Aim*620.+FVector(0,0,220.),false,true);
        }
    }
}

void ARelayRunner::Extinguish()
{
    BurningUntil=0;
    Igniter.Reset();
    NextScorch=0;
}

void ARelayMode::TickBurn(ARelayRunner& Target,double Now)
{
    auto* Source=Target.Igniter.Get();
    if(!Source || !Source->Scorecard() || !Target.Scorecard() || Target.Health<=0 ||
       Target.ProtectedNow() || Source->Scorecard()->Team==Target.Scorecard()->Team){
        Target.Extinguish();
        Target.ForceNetUpdate();
        return;
    }
    // One schedule per victim. A long frame may cross multiple deadlines.
    while(Target.NextScorch>0 && Target.NextScorch<=Now+.001 && Target.NextScorch<=Target.BurningUntil+.001){
        Target.NextScorch+=RelayHeat::Interval;
        HurtPlayer(&Target,RelayHeat::Damage,Source);
        if(!Target.BurningUntil) return; // death cleared the schedule
    }
    if(Now+.001>=Target.BurningUntil){
        Target.Extinguish();
        Target.ForceNetUpdate();
    }
}

void ARelayMode::EmitFlame(ARelayRunner& Shooter,FVector Start,FVector Aim,int32 Damage,double Range)
{
    if(!HasAuthority()) return;
    const double Now=Match->GetServerWorldTimeSeconds();
    constexpr int32 Sides=6;
    FHitResult Hits[Sides+1];
    bool Glass=false;
    int32 Contact=0;
    {
        FArenaLagComp::FScope Rewind(LagComp.Get(),Now,&Shooter,Players);
        FVector Right,Up;
        Aim.FindBestAxisVectors(Right,Up);
        for(int32 Lane=0;Lane<=Sides;++Lane){
            const double Phase=UE_TWO_PI*Lane/Sides;
            const FVector Spread=Lane ? (Right*FMath::Cos(Phase)+Up*FMath::Sin(Phase))*.056 : FVector::ZeroVector;
            // Stop every lane at its own first blocker. Never extend the cone
            // beyond a solid centre hit to reach a player behind cover.
            const double Limit=Lane && Hits[0].bBlockingHit ? Hits[0].Distance : Range;
            Glass|=TraceArenaPulse(Start,Start+(Aim+Spread).GetSafeNormal()*Limit,&Shooter,Hits[Lane]);
            if(Hits[Lane].bBlockingHit && (!Hits[Contact].bBlockingHit || Hits[Lane].Distance<Hits[Contact].Distance))
                Contact=Lane;
        }
    }
    if(Glass) BreakWindow();
    const auto& Surface=Hits[Contact];
    // A moving character carries its own joint-based burn. Keep the exact
    // endpoint, but only paint a stationary surface flare on scenery.
    const bool Wall=Surface.bBlockingHit && !Cast<AArenaRunner>(Surface.GetActor());
    Shooter.ShowFlame(Start,Surface.bBlockingHit?FVector(Surface.ImpactPoint):Start+Aim*Range,
        Wall?FVector(Surface.ImpactNormal):FVector::ZeroVector);
    TArray<AActor*,TInlineAllocator<Sides+1>> Seen;
    for(int32 Lane=0;Lane<=Sides;++Lane){
        const auto& Hit=Hits[Lane];
        auto* Actor=Hit.GetActor();
        if(Lane && (!Actor || Seen.Contains(Actor))) continue;
        Seen.Add(Actor);
        auto* Target=Cast<ARelayRunner>(Actor);
        const int32 Before=Target?Target->Health:0;
        ResolveCore(&Shooter,false,Start,Aim,Hit,Damage,Lane==0,uint8(Relay::Pyro),false,false,false);
        if(Target && Target->Health<Before)
            RelayBlast::Ignite(*Target,Shooter,Now,RelayHeat::Ticks*RelayHeat::Interval);
    }
}


// Payloads describe contacts only. The renderer advances between packets and
// creates a single transient mesh per active runner, never a replicated particle.
namespace RelayHeat
{
struct FBatch
{
    FVector Eye,Right,Up,Base;
    TArray<FVector> Positions,Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UVs;
    TArray<FColor> Colors;

    void Clear(const FMinimalViewInfo& Camera,FVector Origin)
    {
        Positions.Reset(); Normals.Reset(); Indices.Reset(); UVs.Reset(); Colors.Reset();
        Eye=Camera.Location;
        Right=Camera.Rotation.RotateVector(FVector::RightVector);
        Up=Camera.Rotation.RotateVector(FVector::UpVector);
        Base=Origin;
    }
    // Point facing, with the long axis projected along the local velocity.
    void Puff(FVector P,FVector Axis,float Width,float Height,int32 Tile,float Opacity,FColor Color=FColor::White)
    {
        const FVector ToEye=Eye-P;
        const double Distance=ToEye.Size();
        Opacity*=FMath::Clamp((Distance-12.)/35.,0.,1.);
        if(Opacity<.006f) return;
        const FVector Facing=ToEye/Distance;
        FVector X=FVector::CrossProduct(Axis,Facing).GetSafeNormal();
        if(X.IsNearlyZero()) X=Right;
        const FVector Y=FVector::CrossProduct(Facing,X);
        const FVector A=X*(Width*.5), B=Y*(Height*.5);
        P-=Base;
        const int32 I=Positions.Num();
        Positions.Append({P-A+B,P+A+B,P+A-B,P-A-B});
        Indices.Append({I,I+1,I+2,I,I+2,I+3});
        const FVector2D TL(((Tile%8)+.008)/8.,((Tile/8)+.008)/8.);
        constexpr double S=.984/8.;
        UVs.Append({TL,TL+FVector2D(S,0),TL+FVector2D(S,S),TL+FVector2D(0,S)});
        Color.A=uint8(255*FMath::Min(Opacity,1.f));
        for(int32 J=0;J<4;++J){ Colors.Add(Color); Normals.Add(Facing); }
    }
    void Lick(FVector P,FVector Direction,float Size,float Phase,float Alpha,int32 Seed,FColor Tint=FColor::White)
    {
        const int32 Tile=(Seed%4)*8+(int32(Phase*8)&7);
        Puff(P,Direction,Size,Size*1.47,Tile,Alpha,Tint);
    }
};

static FVector Nozzle(ARelayRunner& Runner,const FMinimalViewInfo& Camera,bool First,FVector Origin,FVector End,FVector& Bore)
{
    constexpr auto Form=ArenaCatalog::EForm::Flamethrower;
    const FVector Local=ArenaView::Muzzle(Form);
    const FVector Aim=(End-Origin).GetSafeNormal();
    FVector Tip=Origin+Aim*51.+Runner.GetActorRightVector()*14.-FVector::UpVector*18.;
    if(First){
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Runner);
        for(const auto* Part:Parts){
            if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || !Part->IsVisible()) continue;
            Tip=Camera.TransformWorldToFirstPerson(Part->GetComponentTransform().TransformPosition(Local),false);
            break;
        }
    }else if(const auto* Gear=Runner.FindComponentByClass<UArenaGear>()){
        if(const auto* Held=Gear->HeldFor(uint8(Form)); Held && Held->IsVisible()){
            Tip=Held->GetComponentTransform().TransformPosition(Local);
            Bore=Held->GetForwardVector();
        }
    }
    return FVector::DistSquared(Tip,Origin)<175.*175. && (End-Tip).Dot(Aim)>0 ? Tip : Origin+Aim*9.;
}
}

struct FRelayFlameView
{
    RelayHeat::FBatch Batch;
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TWeakObjectPtr<UPointLightComponent> Light;
    FVector Origin{},End{},Normal{},Trail{},Splash{},Outward{};
    float Age=1,Flow=0,ContactAge=1;
    bool bArrived=false;
    struct FSplash { FVector Point,Normal; float Time; };
    TArray<FSplash,TInlineAllocator<6>> Residue;
    static constexpr float FrontSpeed=7100.f;

    void Contact(FVector Tip,float Now)
    {
        // A tap can be released before the front covers the full 12 metres.
        // Let that packet reach the surface once, even after the nozzle closes.
        if(Normal.IsNearlyZero(.001) || (bArrived && Age>=RelayHeat::Hold) ||
           Flow*FrontSpeed+65<FVector::Distance(Tip,End)) return;
        if(ContactAge<.28f && !Outward.IsNearlyZero() && FVector::DistSquared(End,Splash)>34.*34.){
            if(Residue.Num()>=6) Residue.RemoveAt(0,1,EAllowShrinking::No);
            Residue.Add(FSplash{Splash,Outward,Now});
        }
        bArrived=true;
        Splash=End;
        Outward=Normal;
        ContactAge=0;
    }
    void ResidualFlames(float Now,bool First=false)
    {
        Residue.RemoveAllSwap([Now](const FSplash& S){ return Now-S.Time>=.44f; },EAllowShrinking::No);
        for(const FSplash& S:Residue){
            const float T=(Now-S.Time)/.44f;
            const FVector Up=FVector::UpVector;
            const FVector P=S.Point+S.Normal*14.+Up*(17.+T*45.);
            const float Gain=(1-T)*(First?.14f:1.f);
            Batch.Lick(P,Up+S.Normal*.38,69-31*T,Now*3.2f,.72f*Gain,2);
            Batch.Lick(P+Batch.Right*14.+Up*8.,Up,46-18*T,Now*3.8f,.61f*Gain,3);
            Batch.Puff(P,Up,132,122,57,.27f*Gain,FColor(255,57,9));
        }
    }

    void Prepare(ARelayRunner& Owner)
    {
        if(Mesh.IsValid()) return;
        auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Effects/Pyro/M_RelayFlame.M_RelayFlame"));
        if(!Material) return;
        auto* Part=NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
        Part->ComponentTags.Add(TEXT("RelayFlame"));
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
        Part->SetMaterial(0,Material);
        Part->SetWorldLocation(Owner.GetActorLocation());
        Part->RegisterComponent();
        Mesh=Part;
    }
    void Glow(ARelayRunner& Owner,FVector P,float Strength)
    {
        if(Strength<=0){
            if(Light.IsValid()) Light->SetVisibility(false);
            return;
        }
        if(!Light.IsValid()){
            auto* Lamp=NewObject<UPointLightComponent>(&Owner,NAME_None,RF_Transient);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetCastShadows(false);
            Lamp->SetLightColor(FLinearColor(1.f,.21f,.035f));
            Lamp->SetAttenuationRadius(365.f);
            Lamp->SetSourceRadius(32.f);
            Lamp->RegisterComponent();
            Light=Lamp;
        }
        Light->SetVisibility(true);
        Light->SetWorldLocation(P);
        Light->SetIntensity(Strength);
    }
    void Clear()
    {
        if(Mesh.IsValid()) Mesh->DestroyComponent();
        if(Light.IsValid()) Light->DestroyComponent();
    }

    void Stream(FVector Tip,FVector Bore,float Now,bool Quiet,bool First)
    {
        const FVector Axis=(End-Tip).GetSafeNormal();
        const double Length=FVector::Distance(Tip,End);
        const float Gain=FMath::Clamp(1.f-(Age-RelayHeat::Hold)*6.5f,0.f,1.f);
        if(Length<8 || Gain<=0) return;
        FVector R,U;
        Axis.FindBestAxisVectors(R,U);
        const float Tail=FMath::Max(0.f,Age-RelayHeat::Hold)*4900.f;
        const float Reach=FMath::Min(float(Length),65.f+Flow*FrontSpeed);
        // Down the bore, translucent sheets overlap even when they are
        // metres apart. Distribute opacity across the view-aligned jet
        // and keep the hottest accents at the nozzle and the front.
        const int32 Count=First?FMath::Clamp(int32(Length/(Quiet?40.:30.)),12,32):
            FMath::Clamp(int32(Length/(Quiet?31.:18.)),16,68);
        const FColor Fuel=First?FColor(194,80,24):FColor::White;
        // Begin tangent to the third-person barrel, then converge onto
        // the actual contact. Protect near walls from backwards curves.
        if(First || Axis.Dot(Bore)<.5) Bore=Axis;
        auto Path=[&](double T){
            const double D=T*Length;
            const double Ripple=D*.023-Now*23.;
            const double Bow=FMath::Sin(T*UE_PI)*(First?1.:FMath::SmoothStep(0.,85.,D));
            const FVector Lead=(Bore-Axis)*(D*(1.-T)*(1.-T)*FMath::Exp(-D/120.));
            return FMath::Lerp(Tip,End,T)+Lead+Bow*((Trail-End)*.26+
                (R*FMath::Sin(Ripple)+U*FMath::Cos(.73*Ripple))*(2.+T*11.)+
                FVector::UpVector*(D*.025-5.));
        };
        // Overlapping, advecting sheets hold a continuous fuel core through
        // the gaps between the much larger rolling fronts.
        for(int32 I=Count;I>=0;--I){
            const double T=(I+FMath::Frac(Now*8.6f))/(Count+1);
            const double D=T*Length;
            if(D<Tail || D>Reach) continue;
            const float Size=FMath::Min(127.,11.+D*.148);
            const FVector P=Path(T);
            const double Phase=Now*21.-D*.033;
            const FVector Swirl=R*FMath::Cos(Phase)+U*FMath::Sin(Phase);
            const FVector Velocity=Axis+Swirl*.24+FVector::UpVector*(T*.56);
            const float Front=First?float(FMath::SmoothStep(-72.,0.,D-Reach)):0.f;
            // Near the target the last metres project onto the same few
            // pixels as the burning player. Keep moving fuel concentrated
            // at the muzzle and taper the far end as it reaches contact.
            const float Near=First?1.f-float(FMath::SmoothStep(40.,200.,D)):0.f;
            // Even the quiet stream must exceed the .006 sheet cutoff
            // over 12 m at full flow. Keep the near value at .70.
            const float Far=Quiet?.32f:.23f;
            const float Alpha=Gain*(First?FMath::Lerp(Far,.70f,Near)/(Count+1)+.021f*Front:.79f)*(Quiet?.66f:1.f);
            const float Width=Size*(.88f+.16f*FMath::Sin(Phase*1.73))*(First?.64f:1.f);
            const float Extent=FMath::Max(Width*1.64f,float(Length/Count)*(First?1.85f:3.65f));
            const FVector Along=First?Axis:FMath::Lerp(Bore,Axis,FMath::SmoothStep(0.,60.,D));
            Batch.Puff(P,Along,Width,Extent,48+(int32(Now*30.+T*8)&7),Alpha,Fuel);
            if((I&1)==0){
                Batch.Lick(P+Swirl*Size*.29,Velocity,Size*(First?.76:1.18),Now*3.7f+T,Alpha*.83f,I/2,Fuel);
                if(!Quiet && D>80 && (!First || Near>0.f))
                    Batch.Puff(P-Swirl*Size*.32,Velocity,Size*.92,Size*1.68,48+((I+int32(Now*34))&7),Alpha*.46f,FColor(255,116,35));
            }
            if(I%5==0) Batch.Puff(P,Batch.Up,Size*2.48,Size*2.48,57,Alpha*.22f,FColor(255,65,7));
        }
        if(Tail==0){
            // The pilot flame sits closest to the camera. At full external
            // size this single blue card washes out the entire jet.
            if(First) Batch.Puff(Tip+Bore*6,Bore,3.6f,11.f,56,Gain*(Quiet?.045f:.085f),FColor(85,146,223));
            else Batch.Puff(Tip+Bore*9,Bore,10,27,56,Gain,FColor(110,175,255));
        }
    }

    // The normal defines the plane of the spreading fuel. Individual fingers
    // spread tangentially, peel away from the surface and then rise.
    void Flare(float Now,bool Quiet,bool First)
    {
        if(ContactAge>.56f || Outward.IsNearlyZero()) return;
        // The burn effect on the victim already marks the impact. Avoid
        // stacking a second full flare over the shooter's aim point.
        const float Gain=FMath::Clamp(1.f-(ContactAge-.09f)*2.2f,0.f,1.f)*(First?.042f:1.f);
        const double Radius=First?.60:1.;
        const FColor Fuel=First?FColor(255,145,68):FColor::White;
        FVector X,Y;
        Outward.FindBestAxisVectors(X,Y);
        const FVector Up=FVector::UpVector;
        const FVector Root=Splash+Outward*13.;
        for(int32 I=0;I<(First?(Quiet?2:4):(Quiet?3:9));++I){
            const float T=FMath::Frac(Now*.99f+I*.347f);
            const FVector P=Root+Up*(66+T*106.)+X*(37*FMath::Cos(I*2.4+T))+Y*(27*FMath::Sin(I*1.7+T));
            Batch.Puff(P,Up,98+T*83,114+T*99,32+(I%2)*8+int32(T*8),Gain*.53f*(1-T),FColor(75,65,62));
        }
        Batch.Puff(Root,Up,248*Radius,248*Radius,57,Gain*.49f,FColor(255,74,6));
        for(int32 I=0;I<(First?(Quiet?4:8):(Quiet?9:22));++I){
            const float T=FMath::Frac(Now*(1.58f+.125f*(I%6))+I*.618f);
            const double A=2.4*I+Now*.7;
            const FVector Side=X*FMath::Cos(A)+Y*FMath::Sin(A);
            const FVector Velocity=Outward*.53+Side*.74+Up*(.5+1.93*T);
            const FVector P=Root+(Side*T*(67+19*FMath::Sin(I*4.))+Outward*(T*26.)+Up*(T*T*106.))*Radius;
            Batch.Lick(P,Velocity,(58+T*52)*Radius,Now*3.f+T,Gain*(1-T*T),I,Fuel);
        }
        if(!Quiet) Sparks(Root,Outward,Now,Gain,1.f);
    }
    void Sparks(FVector Root,FVector N,float Now,float Alpha,float Scale)
    {
        for(int32 I=0;I<22;++I){
            const double T=FMath::Frac(Now*(1.44+.23*(I%4))+I*.371);
            const FVector V=N*88.+FVector(FMath::Sin(I*2.7)*97.,FMath::Cos(I*1.5)*97.,102+(I%6)*31.);
            const FVector P=Root+(V*T-FVector::UpVector*128.*T*T)*Scale;
            Batch.Puff(P,V-FVector::UpVector*(256.*T),2.5*Scale,15.*Scale,56,(1-T)*Alpha,FColor(255,153,33));
        }
    }

    void Body(ARelayRunner& Owner,float Now,float Gain,bool Quiet,float Direct)
    {
        auto* Rig=Owner.GetMesh();
        const FVector Root=Owner.GetActorLocation();
        const FVector Up=FVector::UpVector;
        static const FName Bones[]={TEXT("spine_03"),TEXT("upperarm_l"),TEXT("upperarm_r"),TEXT("pelvis"),
                                    TEXT("thigh_l"),TEXT("thigh_r"),TEXT("lowerarm_l"),TEXT("lowerarm_r")};
        static const FVector Local[]={{8,0,34},{0,-26,39},{0,26,39},{6,0,6},{8,-13,-17},{8,13,-17},{19,-23,23},{19,23,23}};
        const FVector Wake=Owner.GetVelocity().GetClampedToMaxSize(640.)*-.049;
        for(int32 I=0;I<(Quiet?4:8);++I){
            const FVector Joint=Rig && Rig->DoesSocketExist(Bones[I]) ? Rig->GetSocketLocation(Bones[I]):
                Owner.GetActorTransform().TransformPosition(Local[I]);
            const float T=FMath::Frac(Now*2.27f+I*.34f);
            const FVector P=Joint+(Batch.Eye-Joint).GetSafeNormal()*(I==0?18.:11.);
            const FVector Axis=Up*42.+Wake+Batch.Right*(8*FMath::Sin(Now*10+I*13.));
            if(!Quiet && I<4) Batch.Puff(P+Axis*(T+1.),Up,53+T*35,74+T*39,32+int32(T*8),Gain*.42f*(1-T),FColor(61,58,55));
            // Let the shoulders carry the silhouette. Chest and pelvis
            // overlap in the same narrow column when viewed head-on.
            const float Scale=I==1 || I==2?.68f:I==4 || I==5?.8f:.19f;
            const float Heat=Gain*(I==0?.35f:I==3?.55f:.85f)*FMath::Lerp(1.f,Scale,Direct);
            Batch.Lick(P+Axis*.37,Axis,37+6*T,Now*3.74f+.23f*I,Heat*.94f,I);
            Batch.Lick(P+Axis*T,Axis,33+15*T,Now*2.9f+.32f*I,Heat*(1-T*T),I+2);
            Batch.Puff(P,Up,69,69,57,Heat*.34f,FColor(255,54,6));
        }
        if(!Quiet) Sparks(Root+Up*28.,Up,Now,Gain,.52f);
    }
};

void ARelayRunner::ShowFlame_Implementation(FVector_NetQuantize Origin,FVector_NetQuantize End,FVector_NetQuantizeNormal Normal)
{
    if(GetNetMode()==NM_DedicatedServer) return;
    if(!FlameView) FlameView=MakeShared<FRelayFlameView>();
    auto& V=*FlameView;
    if(V.Age>.23f){
        V.Flow=0;
        V.Trail=End;
    }
    V.Origin=Origin;
    V.End=End;
    V.Normal=Normal;
    V.Age=0;
    V.bArrived=false;
}

void ARelayRunner::UpdateFlame(const AArenaState* State,float Dt)
{
    if(GetNetMode()==NM_DedicatedServer || (!FlameView && BurningUntil<=0)) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Live=PC && PC->PlayerCameraManager && State && State->Winner<0 && !State->bLobbyOpen &&
                    Health>0 && !Frozen && !bHiddenForFall && !IsHidden();
    const float Remaining=Live?BurningUntil-State->GetServerWorldTimeSeconds():0.f;
    const bool Jet=Live && FlameView && RelayRole==Relay::Pyro && !RelayWeaponSlot && FlameView->Age<.29f;
    const bool Hot=Live && FlameView && FlameView->ContactAge<.56f;
    if(!Jet && !Hot && Remaining<=0){
        if(FlameView) FlameView->Clear();
        FlameView.Reset();
        return;
    }
    if(!FlameView) FlameView=MakeShared<FRelayFlameView>();
    auto& V=*FlameView;
    V.Prepare(*this);
    if(!V.Mesh.IsValid()) return;
    const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
    const auto* Viewer=Cast<AArenaRunner>(PC->GetPawn());
    const bool Quiet=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0 || Viewer->bStableView);
    const bool First=PC->GetViewTarget()==this;
    const float Now=GetWorld()->GetTimeSeconds();
    V.Batch.Clear(View,V.Mesh->GetComponentLocation());
    if(Jet){
        V.Flow+=Dt;
        V.Trail=FMath::VInterpTo(V.Trail,V.End,Dt,10);
        FVector Bore=FVector::ZeroVector;
        const FVector Tip=RelayHeat::Nozzle(*this,View,First,V.Origin,V.End,Bore);
        V.Contact(Tip,Now);
        V.Stream(Tip,Bore,Now,Quiet,First);
    }
    if(!Quiet) V.ResidualFlames(Now,First);
    V.Flare(Now,Quiet,First);
    const float Burn=FMath::Clamp(Remaining*3.f,0.f,1.f);
    if(Burn>0 && !First){
        float Direct=0.f;
        const auto* Source=Cast<ARelayRunner>(PC->GetViewTarget());
        if(Source && Source->FlameView && Source->FlameView->Normal.IsNearlyZero(.001)){
            const auto& Stream=*Source->FlameView;
            const FVector Offset=Stream.End-GetActorLocation();
            // Fade only the local overlap. Other observers still see
            // the full body fire, as does the shooter after the jet stops.
            if(FMath::Abs(Offset.Z)<115.)
                Direct=(1.f-FMath::SmoothStep(.08f,.21f,Stream.Age))*
                    float(1.-FMath::SmoothStep(55.,115.,Offset.Size2D()));
        }
        V.Body(*this,Now,Burn,Quiet,Direct);
    }
    const float Impact=FMath::Clamp(1.f-V.ContactAge*2.2f,0.f,1.f);
    const FVector LightAt=Impact>0?V.Splash+V.Outward*43.:
        Jet?FMath::Lerp(V.Origin,V.End,.32):GetActorLocation()+FVector(0,0,49);
    const float Energy=Impact>0 ? Impact*2650.f : Jet?1130.f*FMath::Clamp(1.f-(V.Age-RelayHeat::Hold)*6.5f,0.f,1.f):Burn*970.f;
    const bool CloseJet=First && (Jet || Impact>0.f);
    V.Glow(*this,LightAt,Quiet?0:Energy*(CloseJet?.22f:1.f)*(.87f+.13f*FMath::Sin(Now*31.f)));
    auto& B=V.Batch;
    if(B.Positions.IsEmpty()) V.Mesh->ClearAllMeshSections();
    else V.Mesh->CreateMeshSection(0,B.Positions,B.Indices,B.Normals,B.UVs,B.Colors,{},false);
    V.ContactAge+=Dt;
    V.Age+=Dt;
}

#if WITH_EDITOR
bool ARelayRunner::FlameContactVisible() const
{
    return FlameView && FlameView->ContactAge<.18f && !FlameView->Outward.IsNearlyZero() &&
           FlameView->Mesh.IsValid() && !FlameView->Batch.Positions.IsEmpty();
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayFlameTimingTest,"ModArena.Fortress.FlameTravel",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FRelayFlameTimingTest::RunTest(const FString&)
{
    FRelayFlameView Jet;
    Jet.Normal=-FVector::ForwardVector;
    Jet.End=FVector(1200,0,0);
    Jet.Flow=Jet.Age=.10f;
    Jet.Contact(FVector::ZeroVector,.1f);
    TestFalse(TEXT("No premature flare"),Jet.bArrived);
    Jet.Flow=Jet.Age=.18f;
    Jet.Contact(FVector::ZeroVector,.18f);
    TestTrue(TEXT("Full-range tap reaches contact"),Jet.bArrived && Jet.ContactAge==0);
    Jet.ContactAge=.06f;
    Jet.Contact(FVector::ZeroVector,.24f);
    TestEqual(TEXT("Released nozzle cannot sustain the flare"),Jet.ContactAge,.06f);
    Jet.Age=0;
    for(int32 I=0;I<10;++I){
        Jet.End.X-=55;
        Jet.Contact(FVector::ZeroVector,.25f+I*.01f);
    }
    TestEqual(TEXT("Splash count bounded"),Jet.Residue.Num(),6);
    Jet.ResidualFlames(1.f);
    TestTrue(TEXT("Surface clears"),Jet.Residue.IsEmpty());
    FRelayFlameView BodyHit;
    BodyHit.End=Jet.End;
    BodyHit.Flow=.3f;
    BodyHit.Contact(FVector::ZeroVector,1.f);
    TestFalse(TEXT("A burn on a runner leaves no stationary wall flare"),BodyHit.bArrived);

    // Read the actual emitted vertices. The flame atlas multiplies their
    // opacity by the texture alpha, so the sum bounds stacked coverage.
    const FMinimalViewInfo View{};
    const FVector Tip(55,11,-7);
    const FVector Bore=FVector::ForwardVector;
    auto Coverage=[&](bool SkipNozzle){
        float Total=0;
        for(int32 I=0;I<Jet.Batch.Colors.Num();I+=4){
            const FVector2D UV=Jet.Batch.UVs[I];
            if(SkipNozzle && UV.Y>=.875 && UV.X<.125) continue;
            Total+=Jet.Batch.Colors[I].A/255.f;
        }
        return Total;
    };
    Jet.Age=0;
    for(double Distance:{116.,456.,1200.}) for(bool Quiet:{false,true}){
        Jet.Trail=Jet.End=Tip+Bore*Distance;
        for(float Seconds:{.016f,.05f,.18f}){
            Jet.Flow=Seconds;
            Jet.Batch.Clear(View,FVector::ZeroVector);
            Jet.Stream(Tip,Bore,1.f+Seconds,Quiet,true);
            const float Sum=Coverage(true);
            const float NozzleAlpha=Coverage(false)-Sum;
            TestTrue(TEXT("First-person pilot flame remains small but visible"),NozzleAlpha>.025f && NozzleAlpha<.10f);
            TestTrue(TEXT("Visible travelling fuel, bounded end-on opacity"),Sum>.02f && Sum<1.9f);
            const double Front=FMath::Min(Distance,65.+Seconds*FRelayFlameView::FrontSpeed);
            double Last=0,Previous=Front,MaxGap=0;
            for(int32 I=0;I<Jet.Batch.Positions.Num();I+=4){
                const FVector Center=(Jet.Batch.Positions[I]+Jet.Batch.Positions[I+2])*.5;
                Last=FMath::Max(Last,Center.X-Tip.X);
                // Core tiles 48-55 are emitted from the front back to the
                // nozzle. Exclude smoke, the pilot light and side flames.
                const double V=Jet.Batch.UVs[I].Y;
                if(V>=.75 && V<.875){
                    const double Here=Center.X-Tip.X;
                    MaxGap=FMath::Max(MaxGap,Previous-Here);
                    Previous=Here;
                }
            }
            TestTrue(TEXT("No missing core sheets in full or reduced effects"),FMath::Max(MaxGap,Previous)<=44.);
            TestTrue(TEXT("Drawn stream follows front speed"),Last<=Front+.01 && Last>=Front-44.);
        }
    }
    Jet.Splash=FVector(456,0,0);
    Jet.ContactAge=0;
    Jet.Outward=-Bore;
    Jet.Batch.Clear(View,FVector::ZeroVector);
    Jet.Flare(.125f,false,true);
    const float First=Coverage(false);
    Jet.Batch.Clear(View,FVector::ZeroVector);
    Jet.Flare(.125f,false,false);
    TestTrue(TEXT("Contact remains legible without a full external plume in the sight"),
        First>.1f && First<1.1f && Coverage(false)>First*10.f);
    return true;
}
#endif
