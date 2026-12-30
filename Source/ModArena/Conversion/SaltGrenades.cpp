#include "SaltGrenades.h"
#include "ArenaHandRelease.h"
#include "SaltBallistics.h"
#include "SaltRun.h"
#include "../ArenaGear.h"
#include "../ArenaProjectileArt.h"
#include "../ArenaBlastContact.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ScopeExit.h"

namespace SaltThrows
{
constexpr uint8 HE=0, Smoke=1, Flash=2, Molotov=3;
constexpr float Step=1.f/120.f;
constexpr double Radius=5., Haze=185., SmokeTime=6., FireRadius=210., FireTime=7.;
// Vanilla CS 1.6 RadiusDamage has no LOS wall occlusion within 350 u (~889 cm).
// ModArena keeps solid untagged/brick walls blocking (matching SaltGrenadeProof)
// while bleeding HE damage through tagged penetrable thin cover.
constexpr double HEWallBleedFactor=0.45;
constexpr double CS16HERadiusCm=889.;
static bool IsPenetrableHECover(const UPrimitiveComponent* Comp)
{
    if(!Comp || Comp->ComponentHasTag(SaltBallistics::MatBrick)) return false;
    return Comp->ComponentHasTag(SaltBallistics::CoverTag) ||
        Comp->ComponentHasTag(SaltBallistics::MatWood) ||
        Comp->ComponentHasTag(SaltBallistics::MatDrywall) ||
        Comp->ComponentHasTag(SaltBallistics::MatMetal) ||
        Comp->ComponentHasTag(SaltBallistics::MatSandstone);
}
static bool Available(uint8 Mask,uint8 Kind)
{
    return Kind<=Molotov && (Mask & (1u<<Kind))!=0;
}
static float Strength(double Range,double Facing)
{
    return float(FMath::Clamp(1.-Range/1150.,0.,1.)*FMath::Clamp(.5+.55*Facing,.08,1.));
}
static double SmokeScale(double Age)
{
    return FMath::Clamp(FMath::Min(Age/.45,(SmokeTime-Age)/.85),0.,1.);
}
static int32 Damage(double Range)
{
    return FMath::RoundToInt(95.*FMath::Clamp(1.-Range/425.,0.,1.));
}
}

bool ASaltRunner::ThrowingGrenade() const
{
    const auto* State=GetWorld()->GetGameState<ASaltRunState>();
    return State && GrenadeReadyAt>State->GetServerWorldTimeSeconds();
}

bool ASaltRunner::FlashBlinded() const
{
    return GetWorld()->GetTimeSeconds()<BlindedUntil;
}

void ASaltRunner::ServerThrowGrenade_Implementation(uint8 Kind,int32 Phase)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!HasAuthority() || !State || !Mode || !Mode->Players.Contains(this) || !Scorecard() ||
       !bPlayedRound || Health<=0 || Scorecard()->IsOnlyASpectator() || !Eyes ||
       State->Winner>=0 || State->Warmup>0 || State->Flow.Serial!=Phase || !Mode->AllowContact(this) ||
       !SaltThrows::Available(GrenadeMask,Kind) || ThrowingGrenade() || Ammo.Reloading()) return;
    auto* Grenade=ASaltGrenade::Launch(GetWorld(),Eyes->GetComponentLocation(),GetControlRotation().Vector(),Kind,this);
    if(!Grenade) return;
    GrenadeMask&=~(1u<<Kind);
    GrenadeReadyAt=State->GetServerWorldTimeSeconds()+.55;
    ForceNetUpdate();
}

void ASaltRunner::ClientGrenadeFlash_Implementation(float Strength,int32 Phase)
{
    auto* PC=Cast<APlayerController>(GetController());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || State->Flow.Serial!=Phase || !PC || PC->GetViewTarget()!=this || !PC->PlayerCameraManager || bMenu) return;
    // Reduced and stable view use a neutral dim veil with no brightness spike.
    const bool Dim=bReduced || bStableView || EffectsPreset==0;
    PC->PlayerCameraManager->StartCameraFade(Strength*.95f,0.f,Strength*1.6f,
        Dim?FLinearColor(.12f,.12f,.12f):FLinearColor(.66f,.69f,.72f),false,false);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltThrowProof")))
        UE_LOG(LogTemp,Display,TEXT("SALT flash received strength=%.6f"),Strength);
#endif
}

ASaltGrenade::ASaltGrenade()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("GrenadeOrigin")));
    bReplicates=true;
    bAlwaysRelevant=true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(45.f);
}

void ASaltGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASaltGrenade,Payload);
    DOREPLIFETIME(ASaltGrenade,BurstAt);
    DOREPLIFETIME_CONDITION(ASaltGrenade,ReleasePlayer,COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ASaltGrenade,ReleaseLife,COND_InitialOnly);
    DOREPLIFETIME(ASaltGrenade,ReleasedAt);
}

void ASaltGrenade::OnRep_ReleasedAt()
{
    if(ReleasedAt>=0. || !Release) return;
    if(Shell && Release->Start>=0.){
        // Resume Salt's normal interpolator at the last unbiased flight point.
        Shell->SetWorldLocation(Release->Previous);
        Shell->SetWorldScale3D(FVector(Payload==SaltThrows::Molotov?1.08:1.35));
    }
    Release.Reset();
}

void ASaltGrenade::PostNetInit()
{
    Super::PostNetInit();
    if(!HasAuthority() && BurstAt<0.)
        Release=FArenaHandRelease::Sample(*this,ReleasePlayer,ReleaseLife,ReleasedAt);
}

ASaltGrenade* ASaltGrenade::Launch(UWorld* World,FVector Start,FVector Direction,uint8 Kind,ASaltRunner* Source)
{
    if(!World || World->GetNetMode()==NM_Client || Kind>SaltThrows::Molotov || !Direction.Normalize()) return nullptr;
    auto* Obj=World->SpawnActor<ASaltGrenade>(Start,Direction.Rotation());
    if(!Obj) return nullptr;
    Obj->Payload=Kind;
    Obj->Flight=Direction*1080.+FVector(0,0,185);
    Obj->Fuse=Kind==SaltThrows::Flash ? 1.15f : Kind==SaltThrows::Molotov ? 1.80f : 1.45f;
    Obj->Thrower=Source;
    Obj->bPreview=!Source;
#if !UE_BUILD_SHIPPING
    if(Source && FParse::Param(FCommandLine::Get(),TEXT("SaltThrowProof"))){
        UE_LOG(LogTemp,Display,TEXT("SALT throw kind=%d time=%.5f"),int32(Kind),World->GetGameState<AArenaState>()->GetServerWorldTimeSeconds());
    }
#endif
    if(Source)
    {
        Obj->TeamId=Source->Scorecard()->Team;
        Obj->PhaseId=World->GetGameState<ASaltRunState>()->Flow.Serial;
        Obj->ReleasePlayer=Source->Scorecard()->GetPlayerId();
        Obj->ReleaseLife=Source->Wounds.Life;
        Obj->ReleasedAt=World->GetGameState<ASaltRunState>()->GetServerWorldTimeSeconds();
        Obj->Release=FArenaHandRelease::Sample(*Obj,Obj->ReleasePlayer,Obj->ReleaseLife,Obj->ReleasedAt);
    }
    return Obj;
}

#if WITH_EDITOR
ASaltGrenade* ASaltGrenade::Preview(UWorld* World,FVector Start,FVector Direction,uint8 Kind)
{
    return World && World->GetNetMode()==NM_Standalone ? Launch(World,Start,Direction,Kind,nullptr) : nullptr;
}
#endif

void ASaltGrenade::AdvanceFlight(float Dt)
{
    using namespace SaltThrows;
    Leftover+=FMath::Min(Dt,Fuse);
    Fuse-=Dt;
    auto* State=Shell && !bPreview?GetWorld()->GetGameState<AArenaState>():nullptr;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltThrow),false,Thrower.Get());
    while(Leftover>=Step && !Flight.IsNearlyZero())
    {
        Leftover-=Step;
        const FVector At=GetActorLocation();
        Flight.Z-=980.*Step;
        const FVector Next=At+Flight*Step;
        FHitResult Hit;
        const bool Blocked=GetWorld()->SweepSingleByChannel(Hit,At,Next,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query);
        if(State && !State->ActiveFalls.IsEmpty() && !Hit.bStartPenetrating)
            State->TraceRemains(At,Blocked?FVector(Hit.Location):Next,Shell.Get(),1.35f);
        if(!Blocked)
        {
            SetActorLocation(Next);
            continue;
        }
        if(ReleasedAt>=0.){
            ReleasePlayer=INDEX_NONE; ReleaseLife=0; ReleasedAt=-1.;
            OnRep_ReleasedAt();
            ForceNetUpdate();
        }
        if(Hit.bStartPenetrating)
        {
            Flight=FVector::ZeroVector;
            break;
        }
        SetActorLocation(Hit.Location+Hit.ImpactNormal*.35);
        if(Payload==SaltThrows::Molotov && Hit.ImpactNormal.Z>.55f){
            // Molotov shatters immediately on floor impact!
            Flight=FVector::ZeroVector;
            Fuse=0.f;
            ForceNetUpdate();
            break;
        }
        Flight=Flight.MirrorByVector(Hit.ImpactNormal)*.54;
        if(++Bounces>=6 || (Hit.ImpactNormal.Z>.65 && Flight.SizeSquared()<100.*100.)) Flight=FVector::ZeroVector;
        ForceNetUpdate();
    }
}

bool ASaltGrenade::Obscures(UWorld* World,FVector Start,FVector End)
{
    if(!World) return false;
    const auto* State=World->GetGameState<AArenaState>();
    if(!State) return false;
    for(TActorIterator<ASaltGrenade> It(World);It;++It)
    {
        if(It->Payload!=SaltThrows::Smoke || It->BurstAt<0) continue;
        const double Size=SaltThrows::SmokeScale(State->GetServerWorldTimeSeconds()-It->BurstAt);
        const FVector Center=It->GetActorLocation()+FVector(0,0,90)*Size;
        if(FMath::PointDistToSegment(Center,Start,End)<SaltThrows::Haze*Size) return true;
    }
    return false;
}

void ASaltGrenade::ExtinguishFiresNear(UWorld* World,const FVector& Center,double RadiusCm)
{
    if(!World || World->GetNetMode()==NM_Client) return;
    TArray<ASaltGrenade*> ToExtinguish;
    for(TActorIterator<ASaltGrenade> It(World);It;++It)
    {
        if(It->Payload==SaltThrows::Molotov && It->BurstAt>=0 &&
           FVector::DistSquared2D(It->GetActorLocation(),Center)<=RadiusCm*RadiusCm &&
           FMath::Abs(It->GetActorLocation().Z-Center.Z)<=RadiusCm)
        {
            ToExtinguish.Add(*It);
        }
    }
    for(ASaltGrenade* Fire:ToExtinguish) Fire->Destroy();
}

void ASaltGrenade::ApplyPayload()
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    auto* Source=Thrower.Get();
    if(!Mode || !Source || Payload==SaltThrows::Smoke || Payload==SaltThrows::Molotov || !Mode->AllowContact(Source)) return;
    const FVector At=GetActorLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltGrenadeVisibility),false,this);
    for(auto& Player:Mode->Players) Query.AddIgnoredActor(Player.Get());
    for(auto& Player:Mode->Players)
    {
        auto* Target=Cast<ASaltRunner>(Player.Get());
        if(!Target || Target->Health<=0 || Target->ProtectedNow() || !Target->Scorecard() ||
           Target->Scorecard()->Team==TeamId || !Target->bPlayedRound) continue;
        const FVector Point=Payload==SaltThrows::Flash ? Target->Eyes->GetComponentLocation() : Target->GetActorLocation();
        const double Range=FVector::Distance(At,Point);
        if(Range>1150.) continue;
        FHitResult BlockHit;
        const bool Blocked=GetWorld()->LineTraceSingleByChannel(BlockHit,At,Point,ECC_Visibility,Query);
        const bool HEBleed=Payload==SaltThrows::HE && Blocked && SaltThrows::IsPenetrableHECover(BlockHit.GetComponent());
#if !UE_BUILD_SHIPPING
        const bool Proving=FParse::Param(FCommandLine::Get(),TEXT("SaltThrowProof"));
        const int32 Before=Target->Health+Target->Armor;
        const double Blind=Target->BlindedUntil;
        const double Facing=FVector::DotProduct(Target->GetControlRotation().Vector(),(At-Point).GetSafeNormal());
        if(Proving)
            UE_LOG(LogTemp,Display,TEXT("SALT visibility kind=%d blocked=%d range=%.2f bleed=%d"),int32(Payload),int32(Blocked),Range,int32(HEBleed));
        ON_SCOPE_EXIT {
            if(Proving) UE_LOG(LogTemp,Display,TEXT("SALT outcome kind=%d blocked=%d range=%.6f facing=%.6f damage=%d blind=%.6f"),
                int32(Payload),int32(Blocked),Range,Facing,Before-Target->Health-Target->Armor,
                Target->BlindedUntil>Blind?Target->BlindedUntil-GetWorld()->GetTimeSeconds():0.);
        };
#endif
        if(Blocked && !HEBleed) continue;
        if(Payload==SaltThrows::HE)
        {
            const double Raw=double(SaltThrows::Damage(Range))*(HEBleed?SaltThrows::HEWallBleedFactor:1.);
            if(int32 Amount=FMath::RoundToInt(Raw)){
                const FHitResult Hit=ArenaBlast::Contact(*Target,At);
                Mode->HurtPlayer(Target,Amount,Source,&Hit,false,true,false,EArenaFatalSource::Explosion);
            }
        }
        else
        {
            if(Obscures(GetWorld(),At,Point)) continue;
            const float Exposure=SaltThrows::Strength(Range,
                FVector::DotProduct(Target->GetControlRotation().Vector(),(At-Point).GetSafeNormal()));
            if(Exposure<.06f) continue;
            Target->BlindedUntil=FMath::Max(Target->BlindedUntil,GetWorld()->GetTimeSeconds()+Exposure*1.1);
            if(!Target->Scorecard()->IsABot()) Target->ClientGrenadeFlash(Exposure,PhaseId);
        }
    }
}

void ASaltGrenade::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State) return;
    if(HasAuthority())
    {
        if(!bPreview && (State->Flow.Serial!=PhaseId || State->Flow.Phase!="Live" || State->Winner>=0 || State->bLobbyOpen))
        {
            Destroy();
            return;
        }
        if(BurstAt<0)
        {
            if(ReleasePlayer!=INDEX_NONE && State->GetServerWorldTimeSeconds()-ReleasedAt>.10){
                ReleasePlayer=INDEX_NONE; ReleaseLife=0;
            }
            if(const auto* Board=Cast<ASaltRunState>(State); Board && Board->ReconnectUntil>0) return;
            if(!Shell && !State->ActiveFalls.IsEmpty() && !bPreview && GetNetMode()!=NM_DedicatedServer &&
                FApp::CanEverRender() && !GUsingNullRHI) Present(State,0.f);
            AdvanceFlight(Dt);
            if(Fuse<=0)
            {
                BurstAt=State->GetServerWorldTimeSeconds();
                if(Payload==SaltThrows::Smoke){
                    ExtinguishFiresNear(GetWorld(),GetActorLocation(),260.);
                }else if(Payload==SaltThrows::Molotov){
                    // If a smoke cloud already covers this spot, extinguish immediately!
                    if(Obscures(GetWorld(),GetActorLocation()-FVector(0,0,20),GetActorLocation()+FVector(0,0,120))){
                        Destroy();
                        return;
                    }
                }
                if(!bPreview) ApplyPayload();
                SetLifeSpan(Payload==SaltThrows::Smoke ? SaltThrows::SmokeTime : Payload==SaltThrows::Molotov ? SaltThrows::FireTime : 1.);
                ForceNetUpdate();
            }
        }else if(Payload==SaltThrows::Molotov && !bPreview){
            // Periodic Molotov fire damage (12 dmg / 0.35s) to anyone in the flames!
            FireTickAccum+=Dt;
            if(FireTickAccum>=0.35f){
                FireTickAccum-=0.35f;
                if(auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>()){
                    const FVector At=GetActorLocation();
                    for(auto& Player:Mode->Players){
                        auto* Target=Cast<ASaltRunner>(Player.Get());
                        if(!Target || Target->Health<=0 || Target->ProtectedNow()) continue;
                        if(FVector::DistSquared2D(Target->GetActorLocation(),At)<=SaltThrows::FireRadius*SaltThrows::FireRadius &&
                           FMath::Abs(Target->GetActorLocation().Z-At.Z)<=135.){
                            const FHitResult Hit=ArenaBlast::Contact(*Target,At);
                            Mode->HurtPlayer(Target,12,Thrower.Get(),&Hit,false,false,true);
                        }
                    }
                }
            }
        }
    }
#if !UE_BUILD_SHIPPING
    if(BurstAt>=0 && !bReportedBurst && FParse::Param(FCommandLine::Get(),TEXT("SaltThrowProof"))){
        bReportedBurst=true;
        const FVector Point=GetActorLocation();
        UE_LOG(LogTemp,Display,TEXT("SALT burst kind=%d time=%.5f age=%.5f point=%.2f,%.2f,%.2f"),
            int32(Payload),BurstAt,State->GetServerWorldTimeSeconds()-BurstAt,Point.X,Point.Y,Point.Z);
        if(HasAuthority()) UE_LOG(LogTemp,Display,TEXT("SALT contacts kind=%d bounces=%d"),int32(Payload),Bounces);
    }
    if(bReportedBurst && Payload==SaltThrows::Smoke && !bReportedSmoke && State->GetServerWorldTimeSeconds()-BurstAt>=.6){
        const FVector At=GetActorLocation()+FVector(0,0,90);
        bReportedSmoke=true;
        UE_LOG(LogTemp,Display,TEXT("SALT haze time=%.5f obscures=%d"),BurstAt,
            int32(Obscures(GetWorld(),At-FVector(300,0,0),At+FVector(300,0,0))));
    }
#endif
    if(GetNetMode()!=NM_DedicatedServer && FApp::CanEverRender() && !GUsingNullRHI) Present(State,Dt);
}

#if !UE_BUILD_SHIPPING
void ASaltGrenade::EndPlay(const EEndPlayReason::Type Reason)
{
    if(bReportedBurst && Payload==SaltThrows::Molotov && FParse::Param(FCommandLine::Get(),TEXT("SaltMolotovProof"))){
        if(const auto* State=GetWorld()->GetGameState<AArenaState>())
            UE_LOG(LogTemp,Display,TEXT("SALT fire clear time=%.5f age=%.5f destroyed=%d"),BurstAt,
                State->GetServerWorldTimeSeconds()-BurstAt,int32(Reason==EEndPlayReason::Destroyed));
    }
    if(bReportedBurst && Payload==SaltThrows::Smoke){
        if(const auto* State=GetWorld()->GetGameState<AArenaState>())
            UE_LOG(LogTemp,Display,TEXT("SALT smoke clear time=%.5f age=%.5f"),BurstAt,State->GetServerWorldTimeSeconds()-BurstAt);
    }
    Super::EndPlay(Reason);
}
#endif

void ASaltGrenade::Present(AArenaState* State,float Dt)
{
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Camera=PC?PC->PlayerCameraManager.Get():nullptr;
    if(!Camera) return;
    const FVector At=GetActorLocation();
    auto Plane=[this](UStaticMesh* Mesh){
        auto* Face=NewObject<UStaticMeshComponent>(this);
        Face->SetMobility(EComponentMobility::Movable);
        Face->SetStaticMesh(Mesh);
        Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Face->SetGenerateOverlapEvents(false);
        Face->SetCanEverAffectNavigation(false);
        Face->SetCastShadow(false);
        Face->SetVisibleInRayTracing(false);
        Face->RegisterComponent();
        return Face;
    };
    const auto* Viewer=Cast<AArenaRunner>(PC->GetPawn());
    const bool Dim=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0 || Viewer->bStableView);
    const bool Smoke=Payload==SaltThrows::Smoke;
    const bool Flash=Payload==SaltThrows::Flash;
    const bool Fire=Payload==SaltThrows::Molotov;
    auto Prepare=[&](){
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        // The ion shader contains a radial rim of its own. Use soft vapor
        // for the short white flash, independent of the gameplay blind.
        auto* Base=LoadObject<UMaterialInterface>(nullptr,(Smoke || Flash)?
            TEXT("/Game/Effects/VFX/M_ProjectileVapor.M_ProjectileVapor"):TEXT("/Game/Effects/VFX/M_FireBloom.M_FireBloom"));
        if(!Mesh || !Base) return;
        const int32 Count=Smoke?12:Fire?8:Flash || Dim?1:4;
        for(int32 I=0;I<Count;++I)
        {
            auto* Face=Plane(Mesh);
            auto* Material=UMaterialInstanceDynamic::Create(Base,Face);
            Material->SetScalarParameterValue(TEXT("Seed"),I*5.67f+1.3f);
            if(Smoke)
            {
                Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.32f,.34f,.36f));
                Material->SetScalarParameterValue(TEXT("Glow"),.78f);
            }
            else if(Flash)
            {
                Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.92f,.96f,1.f));
                Material->SetScalarParameterValue(TEXT("Glow"),0.f);
                Material->SetScalarParameterValue(TEXT("OpacityScale"),0.f);
            }
            else Material->SetScalarParameterValue(TEXT("Gain"),Dim?.3f:1.f);
            Face->SetMaterial(0,Material);
            if(Flash){
                // Keep a transparent proxy in the scene. Registering it on
                // the detonation frame can cost most of this short burst.
                Face->PrecachePSOs();
                if(!Dim){
                    auto* Light=NewObject<UPointLightComponent>(this);
                    Light->SetMobility(EComponentMobility::Movable);
                    Light->SetIntensityUnits(ELightUnits::Candelas);
                    Light->SetLightColor(FLinearColor(.89f,.95f,1.f));
                    Light->SetIntensity(0.f);
                    Light->SetAttenuationRadius(224.f);
                    Light->SetCastShadows(false);
                    Light->SetVisibility(false);
                    Light->SetupAttachment(Face);
                    Light->RegisterComponent();
                }
            }
            Plumes.Add(Face);
        }
    };
    if(BurstAt<0)
    {
        const bool New=!Shell;
        if(New)
        {
            if(Flash) Prepare();
            static const TCHAR* const PropPaths[]={
                TEXT("/Game/Pickups/Salt/Props/SM_Salt_HE.SM_Salt_HE"),
                TEXT("/Game/Pickups/Armory/SM_SaltSmoke158.SM_SaltSmoke158"),
                TEXT("/Game/Pickups/Armory/SM_SaltFlash158.SM_SaltFlash158"),
                TEXT("/Game/Pickups/Salt/Props/SM_Salt_Molotov.SM_Salt_Molotov"),
            };
            const FLinearColor Signal=Smoke?FLinearColor(.10f,.94f,.62f):
                Flash?FLinearColor(.62f,.84f,1.f):Fire?FLinearColor(1.f,.44f,.04f):FLinearColor(1.f,.13f,.026f);
            UStaticMesh* PropMesh=(Payload<=SaltThrows::Molotov)?LoadObject<UStaticMesh>(nullptr,PropPaths[Payload]):nullptr;
            if(PropMesh)
            {
                Shell=Plane(PropMesh);
                if(Flash){
                    const int32 Slot=Shell->GetMaterialIndex(TEXT("Ion"));
                    if(Slot!=INDEX_NONE){
                        if(auto* Lens=Shell->CreateDynamicMaterialInstance(Slot))
                            Lens->SetVectorParameterValue(TEXT("Signal"),FLinearColor(1.f,.27f,.035f)*(Dim?.32f:1.45f));
                    }
                }
                Shell->SetCastShadow(!Dim);
                Shell->SetWorldScale3D(FVector(Fire?1.08f:1.35f));
                if(!Dim)
                {
                    auto* Light=NewObject<UPointLightComponent>(this);
                    Light->SetMobility(EComponentMobility::Movable);
                    Light->SetLightColor(Signal);
                    Light->SetIntensity(Fire?28.f:12.f);
                    Light->SetAttenuationRadius(Fire?220.f:120.f);
                    Light->SetCastShadows(false);
                    Light->SetupAttachment(Shell);
                    Light->RegisterComponent();
                    Light->SetRelativeLocation(FVector(0,0,Fire?16.f:8.f));
                }
            }
            else
            {
                Release.Reset();
                Shell=Plane(State->Sphere);
                ArenaProjectileArt::Dress(Shell,State,4,false,true);
                for(const auto& Part:Shell->GetAttachChildren())
                {
                    if(auto* Light=Cast<UPointLightComponent>(Part))
                    {
                        Light->SetVisibility(!Dim);
                        Light->SetLightColor(Signal);
                    }
                    if(auto* Shape=Cast<UProceduralMeshComponent>(Part); Shape && Shape->GetNumSections())
                    {
                        if(auto* Mat=Cast<UMaterialInstanceDynamic>(Shape->GetMaterial(Shape->GetNumSections()-1)))
                        {
                            Mat->SetVectorParameterValue(TEXT("Tint"),Signal);
                            Mat->SetScalarParameterValue(TEXT("Glow"),Dim?1.f:6.f);
                        }
                    }
                }
            }
        }
        // Interpolate only the visible body, keeping collision authoritative.
        const FVector Prior=Release && Release->Start>=0.?Release->Previous:Shell->GetComponentLocation();
        const FVector FlightAt=New?At:FMath::VInterpTo(Prior,At,Dt,35.f);
        if(!New && !HasAuthority() && !State->ActiveFalls.IsEmpty() && Dt>0.f &&
            FVector::DistSquared(FlightAt,Prior)<=FMath::Square(1550.*Dt+4.))
            State->TraceRemains(Prior,FlightAt,Shell.Get(),1.35f);
        if(New || !FlightAt.Equals(Prior,.01))
            Shell->AddLocalRotation(FRotator(360.*Dt,130.*Dt,205.*Dt));
        const FVector DrawAt=Release?Release->Draw(*this,*Shell,FlightAt,Fire?1.08:1.35):FlightAt;
        if(Release && Release->Start<0.) Release.Reset();
        Shell->SetWorldLocation(DrawAt);
        if(Flash && !Plumes.IsEmpty()){
            const FVector Axis=(Camera->GetCameraLocation()-DrawAt).GetSafeNormal();
            Plumes[0]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Axis).ToQuat(),
                DrawAt,FVector(.12)));
        }
        return;
    }
    if(Shell)
    {
        ArenaProjectileArt::Retire(Shell);
        Shell=nullptr;
    }
    const double Age=FMath::Max(0.,State->GetServerWorldTimeSeconds()-BurstAt);
    const double Life=Smoke?SaltThrows::SmokeTime:Fire?SaltThrows::FireTime:Flash?.19:.43;
    if(Age>=Life)
    {
        for(auto& Face:Plumes) Face->SetVisibility(false,true);
        return;
    }
    if(!bShown)
    {
        bShown=true;
        if(auto* Gear=State->FindComponentByClass<UArenaGearPool>())
        {
            if(Age<.4)
                Gear->PlayExplosion(At,Smoke?.54f:Flash?.68f:1.f,Flash?ArenaTimbre::EBlast::Eclipse:
                    Smoke?ArenaTimbre::EBlast::Standard:ArenaTimbre::EBlast::Comet);
            if(!Dim && !Smoke && !Flash && Age<.12) Gear->EmitGrenadeDebris(At);
        }
        // A remote client can first see the actor after it has already burst.
        if(Plumes.IsEmpty()) Prepare();
    }
    const double T=Age/Life;
    const double Scale=Smoke?SaltThrows::SmokeScale(Age):Fire?FMath::Clamp(FMath::Min(Age/.35,(Life-Age)/.75),0.,1.):.45+1.1*FMath::Sqrt(T);
    const FVector Eye=Camera->GetCameraLocation();
    const FVector Center=At+FVector(0,0,Smoke?90.*Scale:Fire?22.*Scale:Flash?44.+24.*T:12.+46.*T);
    const FVector Toward=(Eye-Center).GetSafeNormal();
    for(int32 I=0;I<Plumes.Num();++I)
    {
        auto* Face=Plumes[I].Get();
        auto* Material=CastChecked<UMaterialInstanceDynamic>(Face->GetMaterial(0));
        const double Angle=2.4*I+T*(Fire?4.2:.6);
        FVector Pos=Fire?(Center+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0.)*(I==0?0.:115.*Scale)):Center;
        float Size=(Fire?1.65f:Flash?1.6f:1.88f)*Scale;
        if(Smoke)
        {
            // Ensure a player standing inside the cloud cannot see through
            // the near clip plane. The same density applies on low effects.
            const double Dist=FVector::Distance(Eye,Center);
            if(!I && Dist<SaltThrows::Haze*Scale)
                Pos=Eye+Camera->GetCameraRotation().Vector()*28.;
            else if(I)
                Pos+=FVector(95.*FMath::Cos(Angle),95.*FMath::Sin(Angle),44.*((I%3)-1))*Scale;
            else Pos.Z+=22.*Scale;
            Size=(I?3.6f:5.2f)*Scale;
            Material->SetScalarParameterValue(TEXT("OpacityScale"),(I?1.55f:2.7f)*Scale);
        }
        else if(I)
        {
            Pos+=FVector(33.*FMath::Cos(Angle),33.*FMath::Sin(Angle),I*12.)*Scale;
            Size*=.7f;
        }
        if(Flash){
            const float Fade=float(FMath::Square(1.-T));
            Material->SetScalarParameterValue(TEXT("Glow"),Dim?3.f:12.f);
            Material->SetScalarParameterValue(TEXT("OpacityScale"),(Dim?1.f:2.4f)*Fade);
            for(const auto& Child:Face->GetAttachChildren()){
                if(auto* Light=Cast<UPointLightComponent>(Child)){
                    Light->SetVisibility(!Dim);
                    Light->SetIntensity(Dim?0.f:14.f*Fade);
                }
            }
        }
        Material->SetScalarParameterValue(TEXT("Age"),Smoke?.08+.54*T:T);
        const FVector Axis=Smoke?(Eye-Pos).GetSafeNormal():Toward;
        if(Smoke && (I || FVector::Distance(Eye,Center)>=SaltThrows::Haze*Scale)){
            // Keep the low lobes' feathered edges just above a flat floor.
            // A tilted 3.6 m square through the floor cuts a straight line.
            // The central inside-cloud veil still fills the near plane.
            const FMatrix Basis=FRotationMatrix::MakeFromZY(Axis,FVector::UpVector);
            const double Rise=FMath::Max(.01,FMath::Abs(Basis.GetUnitAxis(EAxis::Y).Z));
            const double Height=FMath::Min(double(Size),(Pos.Z-At.Z)/(50.*Rise));
            Face->SetWorldTransform(FTransform(Basis.ToQuat(),Pos,FVector(Size,Height,Size)));
        }else{
            Face->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Axis).ToQuat()*FQuat(FVector::UpVector,Angle),Pos,FVector(Size)));
        }
    }
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltGrenadeTest,"ModArena.Salt.Grenades",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltGrenadeTest::RunTest(const FString&)
{
    using namespace SaltThrows;
    TestFalse(TEXT("No invalid inventory shift"),Available(7,255));
    TestFalse(TEXT("No second HE"),Available(6,HE));
    TestTrue(TEXT("Other slots preserved"),Available(6,Smoke) && Available(6,Flash));
    TestTrue(TEXT("HE falloff"),Damage(0)==95 && Damage(200)<95 && Damage(425)==0);
    TestTrue(TEXT("Flash view direction and range"),Strength(200,1)>Strength(200,-1) && Strength(1200,1)==0);
    TestTrue(TEXT("Smoke blooms and fades"),SmokeScale(0)==0 && SmokeScale(1)==1 && SmokeScale(6)==0);

    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ASaltRunState>();
    World->SetGameState(State);
    State->Panel(FVector(0,0,-10),FVector(6000,6000,20),FLinearColor::Gray,0,true);
    auto* A=ASaltGrenade::Preview(World,FVector(0,0,120),FVector::ForwardVector,Smoke);
    auto* B=ASaltGrenade::Preview(World,FVector(0,0,120),FVector::ForwardVector,HE);
    if(!TestNotNull(TEXT("Smoke"),A) || !TestNotNull(TEXT("HE"),B)) return false;
    for(int32 I=0;I<42;++I) A->AdvanceFlight(1.f/30);
    for(int32 I=0;I<168;++I) B->AdvanceFlight(1.f/120);
    TestTrue(TEXT("Flight frame invariance"),A->GetActorLocation().Equals(B->GetActorLocation(),10.));
    TestTrue(TEXT("Bounce on floor"),A->Bounces>0 && A->Bounces<=6 && A->GetActorLocation().Z>0 && A->Fuse>0);
    A->Tick(.1f);
    TestTrue(TEXT("Fuse expires"),A->BurstAt>=0);
    World->TimeSeconds+=1.;
    const FVector At=A->GetActorLocation()+FVector(0,0,90);
    TestTrue(TEXT("Smoke stops vision"),ASaltGrenade::Obscures(World,At-FVector(410,0,0),At+FVector(410,0,0)));
    TestFalse(TEXT("Clear lane"),ASaltGrenade::Obscures(World,At+FVector(0,410,0),At+FVector(100,410,0)));
    World->TimeSeconds+=6.;
    TestFalse(TEXT("Expired smoke"),ASaltGrenade::Obscures(World,At-FVector(410,0,0),At+FVector(410,0,0)));

    auto* Victim=World->SpawnActor<ASaltRunner>(FVector(400,0,150),FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("HE target"),Victim)) return false;
    const FVector Center=Victim->GetActorLocation();
    const FVector Origin=Center+FVector(0,180,0);
    const auto Side=ArenaBlast::Contact(*Victim,Origin);
    TestTrue(TEXT("HE reaches exposed capsule surface"),Side.GetActor()==Victim &&
        Side.ImpactPoint.Y>Center.Y && Side.TraceStart.Equals(Origin));
    Victim->RegisterWound(Side,Damage(180),false,true,3.f);
    TestTrue(TEXT("HE wound records side and outward impulse"),Victim->Wounds.Serial==1 &&
        Victim->Wounds.Region==1 && Victim->Wounds.Energy==3 && Victim->Wounds.Direction.Y<-.99);
    const auto Inside=ArenaBlast::Contact(*Victim,Center);
    Victim->RegisterWound(Inside,Damage(0),false,true,4.f);
    TestTrue(TEXT("Centered detonation has a finite vertical impulse"),Victim->Wounds.Serial==2 &&
        Victim->Wounds.Direction.Z>.99 && !Victim->Wounds.Direction.ContainsNaN());
    return true;
}
#endif
