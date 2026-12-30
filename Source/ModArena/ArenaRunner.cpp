#include "Core/ArenaRunner.h"
#include "ArenaMode.h"
#include "CanalPlay.h"
#include "Misc/ScopeExit.h"
#if WITH_EDITOR
namespace ArenaIceCaptureProof { void Observe(AArenaRunner& Local,AArenaState& S); }
namespace ArenaHookNet { void Client(AArenaRunner& Me,AArenaState& State,APlayerController& PC); }
#endif
#include "ArenaAnnouncer.h"
#include "ArenaLanDiscovery.h"
#include "ArenaGear.h"
#include "ArenaFacialMotion.h"
#include "ArenaGripPose.h"
#include "ArenaCatalog.h"
#include "ArenaSlotArt.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Conversion/SaltBallistics.h"
#include "Conversion/SaltRun.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "ArenaInstance.h"
#include "ModManifest.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"
#include "Misc/FileHelper.h"
#include "Misc/SecureHash.h"
#include "Net/UnrealNetwork.h"

#if WITH_EDITOR
namespace ArenaReactionReel { void ObserveShot(AArenaRunner* Source,bool Heavy); }
#endif

bool FArenaRules::Load(const FString& Profile,FString* OutCommunityPin,FArenaCommunityPlan* OutPlan)
{
    Resources=ArenaResources::FPolicy{};
    IntervalsMS.Reset();
    CatalogMask=FullCatalog;
    CatalogArt.Reset();
    FString Text, Summary, Error;
    if(!FModManifest::Resolve(Profile,Text,Summary,Error,OutCommunityPin,OutPlan)){
        UE_LOG(LogTemp,Warning,TEXT("MOD rejected %s"),*Error);
        return false;
    }
    FConfigFile Config;
    Config.ProcessInputFileContents(Text,Profile);
    const bool Community=Profile.StartsWith(TEXT("Community_"));
    int32 Mask=FullCatalog;
    FString MaskText,Art,ResourceText;
    if(Config.GetString(TEXT("Arena"),TEXT("CatalogMask"),MaskText)){
        if(!Community || !LexTryParseString(Mask,*MaskText) ||
           FString::FromInt(Mask)!=MaskText || Mask<=1 || Mask>=FullCatalog || !(Mask&1)) return false;
    }
    if(Config.GetString(TEXT("Arena"),TEXT("CatalogArt"),Art) &&
       (!Community || !ArenaSlotArt::Valid(Art,Mask))) return false;
    if(Config.GetString(TEXT("Arena"),TEXT("CatalogResources"),ResourceText) &&
       (!Community || Art.IsEmpty() || !ArenaResources::Parse(ResourceText,Mask,Resources))) return false;
    FString Timing;
    if(Config.GetString(TEXT("Arena"),TEXT("CatalogIntervals"),Timing) &&
       (!Community || Resources.Mask!=Mask || !ArenaIntervals::Parse(Timing,Mask,IntervalsMS))) return false;
    CatalogMask=Mask;
    CatalogArt=MoveTemp(Art);
    UE_LOG(LogTemp,Display,TEXT("MOD active %s"),*Summary);
    auto Read=[&](const TCHAR* Name,float& V,float Min,float Max){
        float Value=0;
        if(Config.GetFloat(TEXT("Arena"),Name,Value) && FMath::IsFinite(Value)) V=FMath::Clamp(Value,Min,Max);
    };
    Read(TEXT("Speed"),Speed,350,1600);
    Read(TEXT("Gravity"),Gravity,.5f,4);
    Read(TEXT("JumpSpeed"),JumpSpeed,300,1100);
    Read(TEXT("AirAccel"),AirAccel,.2f,6);
    Read(TEXT("GroundAccel"),GroundAccel,3,25);
    Read(TEXT("Friction"),Friction,1,12);
    Read(TEXT("Fov"),Fov,80,125);
    Read(TEXT("Spray"),Spray,.1f,3);
    Read(TEXT("BotDelay"),BotDelay,.7f,8);
    float Limit=Goal;
    Read(TEXT("Goal"),Limit,1,99);
    Goal=FMath::RoundToInt(Limit);
    Digest=FMD5::HashAnsiString(*Text);
    Title=Profile.ToUpper();
    return true;
}

void AArenaState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArenaState,Flow);
    DOREPLIFETIME(AArenaState,MatchPhase);
    DOREPLIFETIME(AArenaState,MatchClockStart);
    DOREPLIFETIME(AArenaState,Rules);
    DOREPLIFETIME(AArenaState,Layout);
    DOREPLIFETIME(AArenaState,Playlist);
    DOREPLIFETIME(AArenaState,TeamScores);
    DOREPLIFETIME(AArenaState,Flags);
    DOREPLIFETIME(AArenaState,ControlPoints);
    DOREPLIFETIME(AArenaState,FreeRun);
    DOREPLIFETIME(AArenaState,Ready);
    DOREPLIFETIME(AArenaState,bFromLobby);
    DOREPLIFETIME(AArenaState,bHumansOnly);
    DOREPLIFETIME(AArenaState,bRunnerDeathmatch);
    DOREPLIFETIME(AArenaState,BotSlots);
    DOREPLIFETIME(AArenaState,bLobbyOpen);
    DOREPLIFETIME(AArenaState,PaneBroken);
    DOREPLIFETIME(AArenaState,Warmup);
    DOREPLIFETIME(AArenaState,Winner);
    DOREPLIFETIME(AArenaState,BotCards);
    DOREPLIFETIME(AArenaState,RoundNumber);
    DOREPLIFETIME(AArenaState,TimeLimit);
    DOREPLIFETIME(AArenaState,Announcements);
    DOREPLIFETIME(AArenaState,Overtime);
    DOREPLIFETIME(AArenaState,Notice);
    DOREPLIFETIME(AArenaState,ReturnVote);
    DOREPLIFETIME(AArenaState,PickupAvailable);
    DOREPLIFETIME(AArenaState,Snapshot);
    DOREPLIFETIME(AArenaState,OrbPositions);
    DOREPLIFETIME(AArenaState,DroppedEnforcers);
    DOREPLIFETIME(AArenaState,Elapsed);
}

// Limit acceleration along the input direction. Preserve orthogonal momentum.
// While knocked back, skip ground friction as Quake III does under
// PMF_TIME_KNOCKBACK. Input still accelerates only along its own direction.
FVector UArenaMovement::Accelerate(FVector V,FVector Wish,bool Ground,float Dt,const FArenaRules& R,FVector* Mean,float Pace,bool Knocked)
{
    const FVector Dir=Wish.GetSafeNormal2D();
    // Only subdivide the math. Unreal still handles the sweep, steps and floor once
    // per movement update. In air PhysFalling already uses the mean velocity.
    const int32 Steps=Ground?FMath::Clamp(FMath::CeilToInt(Dt*1200.f),1,120):1;
    const double H=double(Dt)/Steps;
    const float Limit=R.Speed*Pace;
    const double Threshold=Limit*.31;
    const double Decay=Ground?FMath::Exp(-R.Friction*H):1.;
    FVector Sum=FVector::ZeroVector;
    for(int32 I=0;I<Steps;++I){
        const FVector Before=V;
        const double Speed=V.Size2D();
        if(Ground && Speed>0 && !Knocked){
            // Above the control speed drag is proportional. Below it, brake at
            // constant acceleration until rest, without reversing direction.
            const double Retain=Speed>Threshold?Decay:FMath::Max(0.,1.-Threshold*R.Friction*H/Speed);
            V.X*=Retain;
            V.Y*=Retain;
        }
        const double Room=Limit-FVector::DotProduct(V,Dir);
        if(Room>0) V+=Dir*FMath::Min(Room,Limit*(Ground?R.GroundAccel:R.AirAccel)*H);
        if(Ground && !Knocked){
            // Turning on the floor cannot manufacture speed. Preserve the
            // remaining momentum from a faster airborne entry as it decays.
            const double Cap=FMath::Max(double(Limit),Speed*Decay);
            if(V.SizeSquared2D()>Cap*Cap) V=V.GetClampedToMaxSize2D(Cap);
        }
        Sum+=Before+V;
    }
    if(Mean) *Mean=Sum/(2.*Steps);
    return V;
}

void UArenaMovement::MaintainHorizontalGroundVelocity()
{
    Super::MaintainHorizontalGroundVelocity();
    if(!bGroundStep) return;
    bGroundStep=false;
    // PhysWalking reconstructs velocity from the distance it actually swept.
    // Keep that collision response if a wall or step changed the requested move.
    if(!bJustTeleported && IsMovingOnGround() && Velocity.Equals(PlannedMean,.001))
        Velocity=PlannedEnd;
}

void UArenaMovement::CalcVelocity(float Dt,float Friction,bool Fluid,float Brake)
{
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State || (!IsMovingOnGround() && !IsFalling()) || HasAnimRootMotion()){
        Super::CalcVelocity(Dt,Friction,Fluid,Brake);
        return;
    }
    const auto* Pawn=Cast<AArenaRunner>(CharacterOwner);
    const double Now=State->GetServerWorldTimeSeconds();
    const float Pace=(Pawn?Pawn->MovementScale()*Pawn->HitPace(Now):1.f)*(Pawn && Pawn->HasteTime>0.f?1.35f:1.f);
    const bool Knocked=Pawn && Pawn->Knocked(Now);
    bGroundStep=IsMovingOnGround();
    if(bGroundStep){
        PlannedEnd=Accelerate(Velocity,Acceleration,true,Dt,State->Rules,&PlannedMean,Pace,Knocked);
        Velocity=PlannedMean;
    }else{
        Velocity=Accelerate(Velocity,Acceleration,false,Dt,State->Rules,nullptr,Pace,Knocked);
    }
}

float AArenaRunner::HitPace(double Now) const
{
    // Modern Strike tagging recovers smoothly over the window.
    if(!TagDepth || Now>=TagUntil) return 1.f;
    const double Left=FMath::Clamp((TagUntil-Now)/.45,0.,1.);
    return 1.f-float(TagDepth)*.01f*float(FMath::SmoothStep(0.,1.,Left));
}

AArenaRunner::AArenaRunner(const FObjectInitializer& Init)
 :Super(Init.SetDefaultSubobjectClass<UArenaMovement>(ACharacter::CharacterMovementComponentName))
{
    GetCapsuleComponent()->InitCapsuleSize(34,88);
    CreateDefaultSubobject<UArenaGear>(TEXT("Gear"));
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    GetMesh()->SetSkeletalMesh(ConstructorHelpers::FObjectFinder<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")).Object);
    GetMesh()->SetRelativeLocationAndRotation({0,0,-88},FRotator(0,-90,0));
    GetMesh()->SetOwnerNoSee(true);
    // The hidden owner and headless server need current hit geometry too.
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    // QueryOnly with all channels ignored lets authoritative hitscan traces
    // query skeletal PhysicsAsset bones directly without affecting movement.
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    GetMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
    Eyes=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetCapsuleComponent());
    Eyes->SetRelativeLocation({0,0,66});
    Eyes->bUsePawnControlRotation=true;
    auto& PP=Eyes->PostProcessSettings;
    PP.bOverride_AutoExposureMinBrightness=PP.bOverride_AutoExposureMaxBrightness=true;
    PP.AutoExposureMinBrightness=PP.AutoExposureMaxBrightness=0;
    PP.bOverride_MotionBlurAmount=true; PP.MotionBlurAmount=0;
    PP.bOverride_BloomIntensity=true; PP.BloomIntensity=.48f;
    auto* Move=GetCharacterMovement();
    Move->AirControl=1;
    Move->AirControlBoostMultiplier=1;
    Move->MaxAcceleration=10000;
    Move->MaxStepHeight=42;
    Move->MaxSimulationTimeStep=.0125f;
    Move->MaxSimulationIterations=24;
    Move->bUseFlatBaseForFloorChecks=true;
    Move->bOrientRotationToMovement=false;
    bUseControllerRotationYaw=true;
}

void AArenaRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArenaRunner,Health);
    DOREPLIFETIME(AArenaRunner,FallExpires);
    DOREPLIFETIME(AArenaRunner,FallDirection);
    DOREPLIFETIME(AArenaRunner,Wounds);
    DOREPLIFETIME(AArenaRunner,KnockUntil);
    DOREPLIFETIME(AArenaRunner,TagUntil);
    DOREPLIFETIME(AArenaRunner,TagDepth);
    DOREPLIFETIME_CONDITION(AArenaRunner,RespawnFocus,COND_OwnerOnly);
    DOREPLIFETIME(AArenaRunner,Frozen);
    DOREPLIFETIME(AArenaRunner,IceBroken);
    DOREPLIFETIME(AArenaRunner,Thaw);
    DOREPLIFETIME(AArenaRunner,bGrappling);
    DOREPLIFETIME(AArenaRunner,GrappleAnchor);
    DOREPLIFETIME(AArenaRunner,GrappleNormal);
    DOREPLIFETIME(AArenaRunner,ProtectionTenths);
    DOREPLIFETIME(AArenaRunner,QuadTime);
    DOREPLIFETIME(AArenaRunner,HasteTime);
    DOREPLIFETIME(AArenaRunner,RegenTime);
    DOREPLIFETIME(AArenaRunner,InvisTime);
    DOREPLIFETIME(AArenaRunner,BattleSuitTime);
    DOREPLIFETIME(AArenaRunner,GuidedMissileId);
}

FVector AArenaRunner::ComputeGrappleVelocity(const FVector& CurrentVel,const FVector& RunnerLoc,const FVector& AnchorLoc,float Dt,bool& OutReached)
{
    const FVector Delta=AnchorLoc-RunnerLoc;
    const double Dist=Delta.Size();
    if(Dist<=85.0){
        OutReached=true;
        return CurrentVel*FMath::Exp(-14.f*FMath::Clamp(Dt,0.f,0.1f));
    }
    OutReached=false;
    const FVector Dir=Delta/Dist;
    constexpr double ReelSpeed=1480.0;
    const FVector TargetVel=Dir*ReelSpeed;
    return FMath::VInterpTo(CurrentVel,TargetVel,FMath::Clamp(Dt,0.f,0.1f),12.f);
}

void AArenaRunner::ClientGrappleReply_Implementation(uint16 Request,bool Accepted,FVector_NetQuantize10 Anchor,FVector_NetQuantizeNormal Normal)
{
    // A rejected prediction may leave every replicated server property unchanged.
    // Ignore replies that belonged to a previous press or an already released key.
    if(Request!=GrappleRequest || !bLocalGrappleWanted) return;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("GrapplePeer")))
        UE_LOG(LogTemp,Display,TEXT("HOOKNET reply request=%d accepted=%d"),int(Request),int(Accepted));
#endif
    bGrappling=Accepted;
    if(Accepted){
        GrappleAnchor=Anchor;
        GrappleNormal=Normal;
    }else ClearGrappleVisual();
}

void AArenaRunner::ServerSetGrapple_Implementation(bool bAttach,FVector_NetQuantize10 AimOrigin,FVector_NetQuantizeNormal AimDir,bool bVault,uint16 Request)
{
    ON_SCOPE_EXIT {
        if(bAttach && !IsLocallyControlled() && IsPlayerControlled())
            ClientGrappleReply(Request,bGrappling,GrappleAnchor,GrappleNormal);
    };
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!bAttach || !State || !(State->Rules.Switches&FArenaRules::OffhandGrapple) ||
       State->bLobbyOpen || State->Warmup>0 || State->Winner>=0 || Health<=0 || Frozen){
        const bool bWasGrappling=bGrappling;
        bGrappling=false;
        if(bVault && bWasGrappling && State && !State->bLobbyOpen && State->Warmup<=0 && State->Winner<0 && Health>0 && !Frozen){
            LaunchCharacter(FVector(0,0,420),false,false);
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("GrapplePeer")))
                UE_LOG(LogTemp,Display,TEXT("HOOKNET accepted vault"));
#endif
        }
        return;
    }
    const FVector EyeLoc=Eyes?Eyes->GetComponentLocation():(GetActorLocation()+FVector(0,0,66));
    const FVector Origin=FVector::DistSquared(FVector(AimOrigin),EyeLoc)<=120.*120.?FVector(AimOrigin):EyeLoc;
    FVector Dir=FVector(AimDir).GetSafeNormal();
    if(Dir.IsNearlyZero()) Dir=(GetController()?GetControlRotation():GetBaseAimRotation()).Vector();
    constexpr double MaxRange=2800.0;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaGrapple),false,this);
    if(const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()){
        for(const auto& P:Mode->Players) if(IsValid(P.Get())) Query.AddIgnoredActor(P.Get());
        for(const auto& R:Mode->Bots) if(IsValid(R.Get())) Query.AddIgnoredActor(R.Get());
    }
    FHitResult Hit;
    if(GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Dir*MaxRange,ECC_Visibility,Query) && Hit.bBlockingHit &&
       !Cast<APawn>(Hit.GetActor()) && !Cast<AImpactRig>(Hit.GetActor())){
        bGrappling=true;
        GrappleAnchor=FVector(Hit.ImpactPoint)+FVector(Hit.ImpactNormal)*4.;
        GrappleNormal=Hit.ImpactNormal;
        Feedback(11);
    }else{
        bGrappling=false;
        Feedback(8);
    }
}

void AArenaRunner::UpdateGrapple(const AArenaState* State,float Dt)
{
    if(!HasAuthority() && IsLocallyControlled() && !bLocalGrappleWanted){
        bGrappling=false;
        return;
    }
    const bool Allowed=State && (State->Rules.Switches&FArenaRules::OffhandGrapple)!=0 &&
        !State->bLobbyOpen && State->Warmup<=0 && State->Winner<0 && Health>0 && !Frozen;
    if(!Allowed || !bGrappling){
        if(bGrappling && HasAuthority()) bGrappling=false;
        return;
    }
    if(FVector::DistSquared(GetActorLocation(),FVector(GrappleAnchor))>3200.*3200.){
        if(HasAuthority()) bGrappling=false;
        return;
    }
    auto* Move=GetCharacterMovement();
    if(!Move) return;
    if(Move->IsMovingOnGround() && GrappleAnchor.Z>GetActorLocation().Z-25.){
        Move->SetMovementMode(MOVE_Falling);
    }
    bool Reached=false;
    Move->Velocity=ComputeGrappleVelocity(Move->Velocity,GetActorLocation(),FVector(GrappleAnchor),Dt,Reached);
    Move->GravityScale=0.08f;
}

void AArenaRunner::ClearGrappleVisual()
{
    for(auto& Pad:GrappleShoes) if(IsValid(Pad)) Pad->DestroyComponent();
    GrappleShoes.Reset();
    GrappleReleasedAt=-1.;
    if(IsValid(GrappleBeam)) GrappleBeam->DestroyComponent();
    if(IsValid(GrappleAnchorNode)) GrappleAnchorNode->DestroyComponent();
    GrappleBeam=nullptr;
    GrappleAnchorNode=nullptr;
}

void AArenaRunner::UpdateGrappleVisual(const AArenaState* State)
{
    if(GetNetMode()==NM_DedicatedServer) return;
    if(!State || Health<=0 || Frozen || State->bLobbyOpen ||
       !(State->Rules.Switches&FArenaRules::OffhandGrapple)){
        if(GrappleBeam || GrappleAnchorNode) ClearGrappleVisual();
        return;
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bStableView || Viewer->bReduced || Viewer->EffectsPreset==0);
    const double Now=GetWorld()->GetTimeSeconds();
    // An older replication update may arrive after local release.
    if(!bGrappling || (!HasAuthority() && IsLocallyControlled() && !bLocalGrappleWanted)){
        if(!GrappleBeam) return;
        // The cable drops immediately. Fold the three feet locally at their
        // existing pivots without keeping any physical tether or gameplay state.
        if(GrappleReleasedAt<0.){
            GrappleReleasedAt=Now;
            GrappleBeam->SetVisibility(false);
        }
        const double Released=Now-GrappleReleasedAt;
        if(Reduced || Released>=.085){ ClearGrappleVisual(); return; }
        const double Spread=FMath::SmoothStep(0.,.115,GrappleReleasedAt-GrappleLatchTime);
        const double Fold=1.-Spread*(1.-FMath::SmoothStep(0.,.085,Released));
        const FQuat Hinge(FVector::RightVector,FMath::DegreesToRadians(98.*Fold));
        for(int32 I=0;I<GrappleShoes.Num();++I){
            const FQuat Around=GrappleAnchorNode->GetComponentQuat()*FQuat(FVector::ForwardVector,2.*UE_DOUBLE_PI*I/3.);
            GrappleShoes[I]->SetWorldRotation(Around*Hinge);
        }
        return;
    }
    if(GrappleReleasedAt>=0. || (GrappleAnchorNode &&
        !GrappleAnchorNode->GetComponentLocation().Equals(FVector(GrappleAnchor),1.))) ClearGrappleVisual();
    const bool FirstPerson=IsLocallyControlled() && PC && PC->GetViewTarget()==this && Eyes;
    const FVector Start=FirstPerson ?
        Eyes->GetComponentLocation()+Eyes->GetComponentRotation().RotateVector(FVector(6,-24,-22)):
        GetActorLocation()+GetActorRotation().RotateVector(FVector(18,-22,24));
    const FVector End=FVector(GrappleAnchor);
    if(FVector::DistSquared(End,Start)<8.*8.){
        ClearGrappleVisual();
        return;
    }
    if(!GrappleBeam){
        auto* Hub=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pickups/Armory/SM_Grapple158"));
        auto* Shoe=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pickups/Armory/Actions/SM_Grapple158_Shoe"));
        auto* Cord=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pickups/Armory/Actions/SM_Grapple158_Cable"));
        if(!Hub || !Shoe || !Cord) return;
        FLinearColor Tint(.081f,.85f,.64f);
        if(State->TeamGame() && Scorecard()){
            if(Scorecard()->Team==0) Tint=FLinearColor(1.f,.12f,.045f);
            else if(Scorecard()->Team==1) Tint=FLinearColor(.08f,.57f,1.f);
        }
        auto Install=[&](UStaticMeshComponent* Model,UStaticMesh* Shape,float Gain){
            Model->SetStaticMesh(Shape);
            Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Model->SetGenerateOverlapEvents(false);
            Model->SetCanEverAffectNavigation(false);
            Model->SetCastShadow(false);
            const int32 Slot=Model->GetMaterialIndex(TEXT("Ion"));
            if(Slot!=INDEX_NONE){
                if(auto* MID=Model->CreateDynamicMaterialInstance(Slot)){
                    MID->SetVectorParameterValue(TEXT("Tint"),Tint);
                    MID->SetVectorParameterValue(TEXT("Signal"),Tint*Gain);
                }
            }
            Model->RegisterComponent();
        };
        GrappleLatchTime=GetWorld()->GetTimeSeconds();
        GrappleAnchorNode=NewObject<UStaticMeshComponent>(this);
        Install(GrappleAnchorNode,Hub,1.1f);
        for(int32 I=0;I<3;++I){
            auto* Pad=NewObject<UStaticMeshComponent>(this);
            Install(Pad,Shoe,0.f);
            GrappleShoes.Add(Pad);
        }
        GrappleBeam=NewObject<UInstancedStaticMeshComponent>(this);
        Install(GrappleBeam,Cord,.32f);
    }

    // The wall normal is independent of the moving player. A late joiner can
    // receive the anchor before the normal, so fall back to the initial line.
    const FVector Normal=FVector(GrappleNormal).GetSafeNormal(UE_SMALL_NUMBER,(Start-End).GetSafeNormal());
    const FQuat Mount=FRotationMatrix::MakeFromX(Normal).ToQuat();
    const double Age=GetWorld()->GetTimeSeconds()-GrappleLatchTime;
    const double Open=Reduced?1.:FMath::SmoothStep(0.,.115,Age);
    const FQuat Hinge(FVector::RightVector,FMath::DegreesToRadians(98.*(1.-Open)));
    GrappleAnchorNode->SetWorldLocationAndRotation(End,Mount);
    for(int32 I=0;I<GrappleShoes.Num();++I){
        const FQuat Around=Mount*FQuat(FVector::ForwardVector,2.*UE_DOUBLE_PI*I/3.);
        GrappleShoes[I]->SetWorldLocationAndRotation(End+Around.RotateVector(FVector(-1,0,5.20)),Around*Hinge);
    }

    // Repeat the one-metre braid along the line. Only the component transform
    // changes between crossings, so a long pull never stretches one giant twist.
    auto* Cable=CastChecked<UInstancedStaticMeshComponent>(GrappleBeam);
    const FVector Contact=End+Normal*4.10;
    const FVector Run=Contact-Start;
    const int32 Count=FMath::Clamp(FMath::RoundToInt(Run.Size()/100.),1,34);
    if(Cable->GetInstanceCount()!=Count){
        Cable->ClearInstances();
        for(int32 I=0;I<Count;++I)
            Cable->AddInstance(FTransform(FVector(100.*(I+.5),0.,0.)));
    }
    Cable->SetWorldTransform(FTransform(FRotationMatrix::MakeFromX(Run).ToQuat(),Start,FVector(Run.Size()/(100.*Count),1.,1.)));
}

void AArenaRunner::ServerDodge_Implementation(FVector_NetQuantizeNormal WorldDir)
{
    const auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!State || !ArenaCatalog::IsCircuit(State) || State->bLobbyOpen || State->Warmup>0 || State->Winner>=0 ||
       Health<=0 || Frozen || GuidedMissileId!=0) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now<DodgeCooldownUntil) return;
    FVector Dir=FVector(WorldDir);
    Dir.Z=0.;
    if(!Dir.Normalize()) return;
    auto* Move=GetCharacterMovement();
    if(!Move) return;
    if(Move->IsMovingOnGround()){
        // Classic UT99 ground dodge: crisp horizontal burst + low hop arc.
        LaunchCharacter(Dir*1020.+FVector(0,0,340.),true,true);
        DodgeCooldownUntil=Now+0.68;
        Feedback(11);
        return;
    }
    if(Move->IsFalling() && !bWallDodgedSinceGround){
        // Classic UT99 wall dodge: trace opposite to desired dodge direction for a nearby wall.
        FHitResult Wall;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(CircuitWallDodge),false,this);
        const FVector Here=GetActorLocation();
        if(GetWorld()->SweepSingleByChannel(Wall,Here,Here-Dir*68.,FQuat::Identity,ECC_Visibility,
               FCollisionShape::MakeCapsule(28.f,60.f),Q) && Wall.bBlockingHit && FMath::Abs(Wall.ImpactNormal.Z)<0.45f){
            FVector Push=(FVector(Wall.ImpactNormal)*0.65+Dir*0.55);
            Push.Z=0.;
            if(Push.Normalize()){
                bWallDodgedSinceGround=true;
                LaunchCharacter(Push*1060.+FVector(0,0,410.),true,true);
                DodgeCooldownUntil=Now+0.52;
                Feedback(11);
            }
        }
    }
}

void AArenaRunner::ServerDetonateGuided_Implementation()
{
    if(GuidedMissileId==0) return;
    if(auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<AArenaMode>():nullptr)
        Mode->DetonateGuidedMissile(this);
}

void AArenaRunner::ServerPulse_Implementation(bool Heavy,int32 ToolRequest,bool bDuetAttemptOdd)
{
    // Reliable requests can arrive together. Return the parity adjustment
    // even if the cooldown rejects this one. Never use it to validate a shot.
    ON_SCOPE_EXIT {
        if(!IsLocallyControlled())
            if(auto* Gear=FindComponentByClass<UArenaGear>()) Gear->ReconcileDuet(bDuetAttemptOdd);
    };
    auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    float Now=GetWorld()->GetTimeSeconds();
    if(!Mode || Now<LastAccepted || Health<=0) return;
    const auto* MatchState=GetWorld()->GetGameState<AArenaState>();
    if(!MatchState || MatchState->bLobbyOpen || MatchState->Warmup>0 || MatchState->Winner>=0 || !Mode->AllowContact(this)) return;
    if(MatchState->BeamGame()) Heavy=true;
    else if(Heavy){
        const auto Use=ArenaAim::Mode(MatchState);
        if(Use!=ArenaAim::EMode::Alternate && !(Use==ArenaAim::EMode::Sights && ArenaAim::HasUtility(this))) return;
    }
    if(auto* RelayPawn=Cast<ARelayRunner>(this); RelayPawn && RelayPawn->RelayRole==Relay::Kite &&
       !RelayPawn->AcceptKiteShot(Now,Heavy)) return;
    if(auto* RolePawn=Cast<ARelayRunner>(this)){
        if(!RolePawn->SpendRound(Heavy)) return;
    }else if(auto* Salt=Cast<ASaltRunner>(this)){
        if(Salt->ThrowingGrenade() || (Heavy && Salt->Ammo.Reloading())) return;
        if(!Heavy && !Salt->TrySpendAmmo()) return;
    }else if(!UArenaGear::Commit(this,Heavy)) return;
    LastAccepted=ArenaCadence::Deadline(Now,LastAccepted,UArenaGear::Delay(this,Heavy));
#if WITH_EDITOR
    ArenaReactionReel::ObserveShot(this,Heavy);
    if(bGrappling && !Heavy && FParse::Param(FCommandLine::Get(),TEXT("GrapplePeer")))
        UE_LOG(LogTemp,Display,TEXT("HOOKNET accepted fire while latched"));
#endif
    // The opaque ID is only echoed to this owner. All shot validation and
    // resource decisions above are independent of it. Restore it on return.
    if(auto* Relay=Cast<ARelayRunner>(this)){
        TGuardValue<int32> Echo(Relay->ReportingToolId,ToolRequest);
        Mode->Pulse(this,Heavy);
    }else Mode->Pulse(this,Heavy);
}

void AArenaRunner::SetFieldCamera(bool Enabled)
{
    bFieldCamera=Enabled;
    auto& P=Eyes->PostProcessSettings;
    // Optical treatment only. Leave the projection, camera transform and mouse input alone.
    P.bOverride_ColorContrast=P.bOverride_ColorSaturation=P.bOverride_ColorGain=Enabled;
    P.bOverride_VignetteIntensity=P.bOverride_SceneFringeIntensity=P.bOverride_FilmGrainIntensity=Enabled;
    P.ColorContrast=FVector4(1.,1.,1.,1.09);
    P.ColorSaturation=FVector4(1.,1.,1.,.84);
    P.ColorGain=FVector4(.965,1.,1.038,1.);
    P.VignetteIntensity=.51f;
    P.SceneFringeIntensity=.58f;
    P.FilmGrainIntensity=.21f;
    P.BloomIntensity=Enabled?.68f:.48f;
}

namespace { const TCHAR* ViewSection=TEXT("ModArena.View"); }

FString AArenaRunner::SlotHint(int32 Index) const
{
    static const FKey Slots[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::Hyphen,EKeys::Equals};
    return Index>=0 && Index<UE_ARRAY_COUNT(Slots)?Bindings.Hint(Slots[Index]):FString();
}

FString AArenaRunner::MovementHint() const
{
    return Bindings.Hint(EKeys::W)+TEXT(" ")+Bindings.Hint(EKeys::A)+TEXT(" ")+Bindings.Hint(EKeys::S)+TEXT(" ")+Bindings.Hint(EKeys::D);
}

void AArenaRunner::LoadViewSettings(bool Test)
{
    bSettingsLoaded=true;
    if(auto* Game=GetGameInstance<UArenaInstance>()) Game->RefreshScale();
    bool Field=!Test || FParse::Param(FCommandLine::Get(),TEXT("FieldCamera"));
    if(auto* GI=GetGameInstance()){
        if(auto* Settings=GI->GetSubsystem<UArenaSettingsSubsystem>()){
            Settings->ApplyToRunner(*this,Test);
            if(!Test){
                ApplyGraphics(bCompetitive);
                int32 SavedGfx=0;
                if(GConfig && GConfig->GetInt(TEXT("ModArena.Graphics"),TEXT("Saved"),SavedGfx,GGameUserSettingsIni) && SavedGfx!=0){
                    Graphics.ApplyToEngine(GetWorld(),true);
                    if(Graphics.FovDeg>=85 && Graphics.FovDeg<=120) PlayerFov=float(Graphics.FovDeg);
                }
                Field=bFieldCamera;
            }
        }
    }
    if(!Test && !GetGameInstance()){
        Bindings.Load();
        GConfig->GetBool(ViewSection,TEXT("Competitive"),bCompetitive,GGameUserSettingsIni);
        GConfig->GetBool(ViewSection,TEXT("Contrast"),bContrast,GGameUserSettingsIni);
        GConfig->GetBool(ViewSection,TEXT("ContrastReticle"),bContrastReticle,GGameUserSettingsIni);
        GConfig->GetBool(ViewSection,TEXT("StableView"),bStableView,GGameUserSettingsIni);
        GConfig->GetInt(ViewSection,TEXT("Effects"),EffectsPreset,GGameUserSettingsIni);
        GConfig->GetInt(ViewSection,TEXT("GorePreset"),GorePreset,GGameUserSettingsIni);
        GConfig->GetFloat(ViewSection,TEXT("Volume"),Volume,GGameUserSettingsIni);
        EffectsPreset=FMath::Clamp(EffectsPreset,0,3);
        GorePreset=FMath::Clamp(GorePreset,0,3);
        bReduced=EffectsPreset==0;
        Volume=FMath::IsFinite(Volume)?FMath::Clamp(Volume,0.f,1.f):.8f;
        ApplyGraphics(bCompetitive);
        GConfig->GetBool(ViewSection,TEXT("Field"),Field,GGameUserSettingsIni);
        GConfig->GetBool(ViewSection,TEXT("InvertPitch"),bInvertPitch,GGameUserSettingsIni);
        GConfig->GetFloat(ViewSection,TEXT("Sensitivity"),LookScale,GGameUserSettingsIni);
        GConfig->GetFloat(ViewSection,TEXT("Fov"),PlayerFov,GGameUserSettingsIni);
        if(!FMath::IsFinite(LookScale)) LookScale=1.7f;
        LookScale=FMath::Clamp(LookScale,.1f,5.f);
        if(!FMath::IsFinite(PlayerFov) || PlayerFov<80 || PlayerFov>125) PlayerFov=0;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CompetitiveProfile"))){ bCompetitive=true; ApplyGraphics(bCompetitive); }
    SetFieldCamera(Field);
    UE_LOG(LogTemp,Display,TEXT("VIEW field=%d fovOverride=%.0f stable=%d"),Field,PlayerFov,bStableView);
}

bool AArenaRunner::CanFollowFrag(const AArenaRunner* Target,const AArenaState* State) const
{
    return Health<=0 && !Frozen && Target==RespawnFocus.Get() && IsValid(Target) && Target!=this &&
        Target->Health>0 && !Target->Frozen && IsValid(Target->Scorecard()) && !Target->Scorecard()->IsOnlyASpectator() &&
        State && State->bFromLobby && State->Ready && State->PlaylistRules().bAllowsFragCam && !State->bLobbyOpen &&
        State->Winner<0 && !bFrontTravel && !bMenu;
}

void AArenaRunner::UpdateRespawnView(APlayerController* PC,const AArenaState* State)
{
    if(CanFollowFrag(RespawnFocus.Get(),State)){
        if(PC->GetViewTarget()!=RespawnFocus.Get()) PC->SetViewTarget(RespawnFocus.Get());
        bFollowingFrag=true;
    }else if(bFollowingFrag){
        // Don't take the camera back from a separate cinematic or lobby preview.
        if(Cast<AArenaRunner>(PC->GetViewTarget())!=nullptr && PC->GetViewTarget()!=this)
            PC->SetViewTarget(this);
        bFollowingFrag=false;
    }
}

void AArenaRunner::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaTime,OutResult);
    // Use the final eye, including any spectated or guided view.
    ON_SCOPE_EXIT {
        const auto* S=GetWorld()->GetGameState<AArenaState>();
        if(S && Canal::ActiveUnderwater(OutResult.Location,S->Layout==TEXT("2Fort"))){
            Canal::Grade(OutResult.PostProcessSettings);
            OutResult.PostProcessBlendWeight=1;
        }
    };
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(Viewer==this && GuidedMissileId!=0){
        if(const auto* State=GetWorld()->GetGameState<AArenaState>()){
            for(const auto& Orb:State->OrbPositions.Items){
                if(Orb.Id==GuidedMissileId){
                    const float Now=float(State->GetServerWorldTimeSeconds());
                    const FVector Pos=Orb.PredictAt(Now);
                    const FVector Dir=Orb.Velocity.IsNearlyZero()?GetControlRotation().Vector():Orb.Velocity.GetSafeNormal();
                    OutResult.Location=Pos-Dir*24.+FVector(0,0,8.);
                    OutResult.Rotation=Dir.Rotation();
                    OutResult.FOV=98.f;
                    return;
                }
            }
        }
    }
    if(!Viewer || Viewer==this || !Viewer->Eyes || !Eyes || PC->GetViewTarget()!=this){
        if(Viewer==this && FMath::Abs(RecoilPitch)>0.001f){
            OutResult.Rotation.Pitch=FMath::Clamp(OutResult.Rotation.Pitch+RecoilPitch,-89.,89.);
        }
        return;
    }
    // A simulated proxy has no local controller to pitch its camera component.
    // Align its attached model with the replicated view and retain the viewer's optics.
    const FRotator Facing=GetController()?GetControlRotation():GetBaseAimRotation();
    Eyes->SetWorldRotation(Facing);
    OutResult.Rotation=Facing;
    if(const auto* SaltViewer=Cast<ASaltRunner>(Viewer); SaltViewer && SaltViewer->bSpectateThirdPerson){
        const FVector Pivot=GetActorLocation()+FVector(0,0,76);
        FVector CamAt=Pivot-Facing.Vector()*185.+FVector(0,0,22);
        FHitResult CamHit;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(SaltSpec3P),false,this);
        if(GetWorld()->LineTraceSingleByChannel(CamHit,Pivot,CamAt,ECC_Visibility,Q))
            CamAt=FVector(CamHit.ImpactPoint)+FVector(CamHit.ImpactNormal)*12.;
        OutResult.Location=CamAt;
    }
    OutResult.FOV=Viewer->Eyes->FieldOfView;
    OutResult.PostProcessSettings=Viewer->Eyes->PostProcessSettings;
    OutResult.PostProcessBlendWeight=Viewer->Eyes->PostProcessBlendWeight;
}

void AArenaRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State) return;
    // The owner's body is hidden in first person, but a severed branch
    // becomes independently visible. It needs the same outfit as a peer.
    if(State->bFromLobby && Scorecard() && GetNetMode()!=NM_DedicatedServer &&
        (!State->TeamGame() || Scorecard()->Team>=0) && (DressedTeam!=Scorecard()->Team || DressedStyle!=Scorecard()->RookStyle)){
        DressedTeam=Scorecard()->Team;
        DressedStyle=Scorecard()->RookStyle;
        ArenaOpponent::Dress(GetMesh(),DressedStyle>=0?DressedStyle:Scorecard()->GetPlayerId(),DressedTeam);
    }
    if(GetNetMode()!=NM_DedicatedServer){
        if(Wounds.Serial || SeenHit || VisibleWounds || WoundRig.IsValid() || ArenaStains.IsValid()) UpdateWounds(State);
        if(Health<=0 || bHiddenForFall) UpdateFall(State);
        if(Health>0 && !Frozen && !State->bLobbyOpen && State->Winner<0 && GetWorld()->AllowAudioPlayback()){
            const auto* MoveComp=GetCharacterMovement();
            const bool Falling=MoveComp && MoveComp->IsFalling();
            const bool Swimming=MoveComp && MoveComp->IsSwimming();
            const bool Landed=bWasFalling && !Falling;
            bWasFalling=Falling;
            const auto* SaltMove=Cast<ASaltRunner>(this);
            const bool bQuiet=SaltMove && (SaltMove->bSilentWalk || SaltMove->bSaltCrouched);
            const float Speed2D=float(GetVelocity().Size2D());
            if(Swimming) FootstepStride+=FMath::Min(Speed2D,225.f)*Dt;
            else if(!Falling && Speed2D>120.f && !bQuiet) FootstepStride+=Speed2D*Dt;
            else if(const auto* Climb=Cast<UArenaMovement>(MoveComp); Climb && Climb->OnLadder()) FootstepStride+=FMath::Abs(GetVelocity().Z)*2.2f*Dt;
            else if(Falling) FootstepStride=0.f;
            if((Landed && !bQuiet) || FootstepStride>=(Swimming?174.f:215.f)){
                FootstepStride=0.f;
                ++FootstepCount;
                if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()){
                    uint8 Surf=0; // Concrete default
                    FHitResult Floor;
                    FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaFootstep),false,this);
                    const FVector Feet=GetActorLocation()-FVector(0,0,88);
                    if(GetWorld()->LineTraceSingleByChannel(Floor,GetActorLocation(),Feet-FVector(0,0,40),ECC_Visibility,Q)){
                        FString Hint;
                        if(const auto* Comp=Floor.GetComponent()){
                            Hint=Comp->GetName();
                            if(const auto* Mat=Comp->GetMaterial(0)) Hint+=TEXT(" ")+Mat->GetName();
                        }
                        if(Hint.Contains(TEXT("Metal")) || Hint.Contains(TEXT("Grate")) || Hint.Contains(TEXT("Steel")) || Hint.Contains(TEXT("Pipe"))) Surf=1;
                        else if(Hint.Contains(TEXT("Rock")) || Hint.Contains(TEXT("Soil")) || Hint.Contains(TEXT("Crag")) || Hint.Contains(TEXT("Gravel")) || Hint.Contains(TEXT("Cliff"))) Surf=2;
                        else if(Hint.Contains(TEXT("Water")) || Hint.Contains(TEXT("Wet")) || Hint.Contains(TEXT("Puddle")) || Hint.Contains(TEXT("Drain"))) Surf=3;
                    }
                    if(MoveComp && MoveComp->IsSwimming()) Surf=3;
                    if(const auto* Climb=Cast<UArenaMovement>(MoveComp); Climb && Climb->OnLadder()) Surf=1;
                    Pool->PlayFootstep(Feet,IsLocallyControlled(),Surf,Landed?1.35f:1.f);
                }
            }
        }
    }
    // Match Pulse's firing rotation, even when a spectator or review
    // camera is looking at the shooter. Proxies receive remote view pitch.
    const FRotator BodyAim=GetController()?GetControlRotation():GetBaseAimRotation();
    // Tick the same locomotion and grip pose on headless authority and on
    // the hidden owner. First-person camera and controls remain independent.
    if(State->bFromLobby && Health>0 && !Frozen){
        const auto* RunGear=FindComponentByClass<UArenaGear>();
        const uint8 RunSlot=RunGear?RunGear->ConfirmedSlot():0;
        // The third-person grip must match the visible disguise weapon. Keep
        // authoritative weapon selection and the owner's viewmodel unchanged.
        const auto* Masked=Cast<ARelayRunner>(this);
        const bool ShowMask=Masked && Masked->RelayRole==Relay::Spy &&
            Masked->DisguiseTeam>=0 && Masked->DisguiseRole<Relay::Count;
        const auto& RunRow=ArenaCatalog::View(State,RunSlot,ShowMask?Masked->DisguiseRole:ArenaCatalog::Kit(this));
        ArenaBotMotion::Update(GetMesh(),GetVelocity(),GetActorForwardVector(),
            FRotator::NormalizeAxis(BodyAim.Pitch),GetCharacterMovement() && GetCharacterMovement()->IsFalling(),
            RunRow.Form,bIsCrouched,Flash);
    }
    if(State->bFromLobby && !IsLocallyControlled() && GetNetMode()!=NM_DedicatedServer){
        const EArenaFaceLifeState FaceLife=Health<=0?EArenaFaceLifeState::Eliminated:(Frozen?EArenaFaceLifeState::Frozen:EArenaFaceLifeState::Alive);
        const bool bResetFace=bFaceWasInactive && FaceLife==EArenaFaceLifeState::Alive;
        bFaceWasInactive=(FaceLife!=EArenaFaceLifeState::Alive);
        const uint32 FaceStyle=uint32(DressedStyle>=0?DressedStyle:(Scorecard()?Scorecard()->GetPlayerId():0));
        const float GazeYaw=FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,BodyAim.Yaw);
        // The spine and neck already follow the aim. Leave a small eye lead.
        ArenaBotMotion::UpdateFace(GetMesh(),FaceLife,GazeYaw,FRotator::NormalizeAxis(BodyAim.Pitch)*0.08f,
            Hurt,FaceStyle,bResetFace,Scorecard()?Scorecard()->GetPlayerId():1);
    }
    if(Wounds.Serial || ReactionCursor.Serial || !ReactionCursor.bSeen || ReactionCursor.Life!=Wounds.Life){
        ArenaReactionNet::Runner(*this,State->GetServerWorldTimeSeconds(),
            Health>0 && !Frozen && !State->bLobbyOpen && State->bFromLobby && State->Winner<0);
    }
    const auto& R=State->Rules;
#if WITH_EDITOR
    if(GetNetMode()==NM_Client && IsLocallyControlled() && R.IntervalsMS.Num()==ArenaIntervals::Count &&
       FParse::Param(FCommandLine::Get(),TEXT("IntervalLoginProof"))){
        static TWeakObjectPtr<AArenaState> Reported;
        if(Reported.Get()!=State){
            Reported=State;
            UE_LOG(LogTemp,Display,TEXT("PACK peer mask=%d starter=%d:%d fan=%d:%d burst=%d:%d prediction=%d:%d"),
                R.CatalogMask,R.IntervalsMS[0],R.IntervalsMS[1],R.IntervalsMS[2],R.IntervalsMS[3],
                R.IntervalsMS[4],R.IntervalsMS[5],FMath::RoundToInt(UArenaGear::Delay(this,false)*1000),
                FMath::RoundToInt(UArenaGear::Delay(this,true)*1000));
        }
    }
#endif
    auto* Move=GetCharacterMovement();
    if(Move && Move->IsMovingOnGround()) bWallDodgedSinceGround=false;
    if(QuadTime>0.f) QuadTime=FMath::Max(0.f,QuadTime-Dt);
    if(HasteTime>0.f) HasteTime=FMath::Max(0.f,HasteTime-Dt);
    if(RegenTime>0.f){
        RegenTime=FMath::Max(0.f,RegenTime-Dt);
        if(HasAuthority() && Health>0 && Health<200 && State->Warmup<=0 && !State->bLobbyOpen && State->Winner<0){
            RegenAccum+=Dt;
            while(RegenAccum>=0.25f && Health<200){
                Health=FMath::Min(200,Health+4);
                RegenAccum-=0.25f;
            }
        }
    }else RegenAccum=0.f;
    if(InvisTime>0.f){
        InvisTime=FMath::Max(0.f,InvisTime-Dt);
        if(GetMesh() && !IsLocallyControlled()) GetMesh()->SetVisibility(false,true);
    }else if(GetMesh() && !IsLocallyControlled() && !bHiddenForFall && !GetMesh()->IsVisible()){
        GetMesh()->SetVisibility(true,true);
    }
    if(BattleSuitTime>0.f) BattleSuitTime=FMath::Max(0.f,BattleSuitTime-Dt);
    if(HasAuthority() && Health>100 && !IsA<ARelayRunner>() && !State->ClanArenaGame() && RegenTime<=0.f && State->Warmup<=0 && !State->bLobbyOpen && State->Winner<0){
        OverhealDecayAccum+=Dt;
        while(OverhealDecayAccum>=1.f && Health>100){
            --Health;
            OverhealDecayAccum-=1.f;
        }
    }else if(Health<=100){
        OverhealDecayAccum=0.f;
    }
    Move->MaxWalkSpeed=R.Speed*MovementScale()*(HasteTime>0.f?1.35f:1.f);
    Move->GravityScale=R.EffectiveGravity()*State->MapGravityScale();
    JumpMaxCount=(R.Switches&FArenaRules::DoubleJump)?2:1;
    Move->JumpZVelocity=R.JumpSpeed;
    UpdateGrapple(State,Dt);
    UpdateGrappleVisual(State);
    Eyes->SetFieldOfView(PlayerFov>0?PlayerFov:R.Fov);
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !PC->IsLocalController()) return;
    if(Dt>0.f && Dt<0.5f) SmoothedFrameMs=FMath::Lerp(SmoothedFrameMs,Dt*1000.f,0.08f);
    for(int32 I=State->ChatLog.Num()-1;I>=0;--I){
        State->ChatLog[I].Age+=Dt;
        if(State->ChatLog[I].Age>11.f) State->ChatLog.RemoveAt(I);
    }
    if(LastWarmupSeen>0.f && State->Warmup<=0.f && !State->bLobbyOpen && State->Winner<0 && Graphics.AnnouncerEnabled()){
        ArenaAnnouncer::Speak(GetWorld(),TEXT("FIGHT"),Volume);
    }
    LastWarmupSeen=State->Warmup;
    ArenaAnnouncer::UpdateMusic(GetWorld(),State,Volume,Graphics.MusicVolumeScale());
    if(GetNetMode()==NM_ListenServer && Scorecard()){
        ArenaLanDiscovery::BroadcastHost(Scorecard()->GetPlayerName(),State->Layout,State->Playlist,LocalPort,
            State->PlayerArray.Num(),8,GetWorld()->GetTimeSeconds());
    }
#if !UE_BUILD_SHIPPING
    static const bool bSaltExitProof=FParse::Param(FCommandLine::Get(),TEXT("SaltExitProof"));
    if(GetNetMode()==NM_Standalone && bSaltExitProof &&
       State->Ready && State->Layout=="PumpHouse" && Scorecard()){
        if(State->Playlist!="DM" || R.Switches || R.Title!="FOUNDRY" || R.Speed!=820 || R.Goal!=12 ||
           State->TeamScores!=FIntPoint::ZeroValue || Scorecard()->Frags || Scorecard()->Deaths ||
           GetClass()!=AArenaRunner::StaticClass() || State->GetClass()!=AArenaState::StaticClass())
            UE_LOG(LogTemp,Error,TEXT("SESSION salt rules leaked"));
        UE_LOG(LogTemp,Display,TEXT("SESSION salt unloaded to PumpHouse"));
        PC->ConsoleCommand(TEXT("quit"));
        return;
    }
    static const bool bNetProofFlag=FParse::Param(FCommandLine::Get(),TEXT("NetProof"));
    if(GetNetMode()==NM_Client && !bSettingsLoaded) LoadViewSettings(bNetProofFlag);
#else
    if(GetNetMode()==NM_Client && !bSettingsLoaded) LoadViewSettings(false);
#endif
    Flash=FMath::Max(Flash-Dt,0.f); Confirm=FMath::Max(Confirm-Dt,0.f); Hurt=FMath::Max(Hurt-Dt,0.f);
    HitMarkerTime=FMath::Max(HitMarkerTime-Dt,0.f);
    if(HitMarkerTime<=0.f) HitMarkerTier=0;
    MedalTime=FMath::Max(MedalTime-Dt,0.f);
    ShakeTrauma=FMath::Max(ShakeTrauma-Dt*3.2f,0.f);
    FMath::SpringDamper(RecoilPitch,RecoilPitchVel,0.f,0.f,FMath::Clamp(Dt,0.f,0.05f),5.2f,0.88f);
    if(FMath::Abs(RecoilPitch)<0.005f && FMath::Abs(RecoilPitchVel)<0.05f){ RecoilPitch=0.f; RecoilPitchVel=0.f; }
    if(Eyes){
        if(ShakeTrauma>0.01f && !bStableView && !bReduced && EffectsPreset!=0){
            ShakePhase+=Dt*54.f;
            const float Amp=ShakeTrauma*ShakeTrauma;
            const FVector ShakeOffset(0.f,FMath::Sin(ShakePhase*1.3f)*Amp*4.2f,FMath::Cos(ShakePhase*1.7f)*Amp*3.6f);
            Eyes->SetRelativeLocation(FVector(0,0,66)+ShakeOffset);
        }else{
            Eyes->SetRelativeLocation(FVector(0,0,66));
        }
    }
    CueTime=FMath::Max(0.f,CueTime-Dt);
    DamageCue=FMath::Max(0.f,DamageCue-Dt);
    SupplyCue=FMath::Max(0.f,SupplyCue-Dt);
    FragCue=FMath::Max(0.f,FragCue-Dt);
    for(int32 I=DamageArcs.Num()-1;I>=0;--I){
        DamageArcs[I].Age+=Dt;
        if(DamageArcs[I].Age>=DamageArcs[I].Duration) DamageArcs.RemoveAtSwap(I,EAllowShrinking::No);
    }
#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
    // This proof drives the standard player bindings below, including prediction.
    static const bool HookPeer=FParse::Param(FCommandLine::Get(),TEXT("GrapplePeer"));
    if(GetNetMode()==NM_Client && bNetProofFlag && HookPeer){
        ArenaHookNet::Client(*this,*State,*PC);
    }else
#endif
    if(GetNetMode()==NM_Client && bNetProofFlag){
        if(!State->Ready || !Scorecard()) return;
        if(FParse::Param(FCommandLine::Get(),TEXT("DmProof")) && State->Notice!="test-complete"){
            if(State->PlayerArray.Num()!=2 || State->BotCards.IsEmpty()) return;
            bReduced=FParse::Param(FCommandLine::Get(),TEXT("LowEffects"));
            EffectsPreset=bReduced?0:2;
            if(State->RemoteBots.IsEmpty() || !State->Window) return;
            auto* Target=State->RemoteBots[0].Get();
            bSawOrb|=!State->RemoteOrbs.IsEmpty();
            if(State->Notice=="dm-ready" && ProofPresses==0 && State->Snapshot.Num()==4 &&
               State->Lives[0]>0 && bSawOrb && State->PickupAvailable){
                ProofPresses=-1; ServerProofAck();
            }
            if(State->Notice=="bot-tie" && State->BotCards[0]==FIntPoint(1,1) && State->Winner<0 && ProofPresses==-1){
                if(!State->PaneBroken || State->Window->Released!=80 || !Target->Fallen || Target->Removed.IsEmpty()) return;
                if(Target->SoftPieces.Num()!=24) UE_LOG(LogTemp,Error,TEXT("SESSION DM visual preset mismatch"));
                for(auto& PS:State->PlayerArray){
                    auto* C=Cast<AArenaPlayer>(PS);
                    if(!C || C->Frags!=1 || C->Deaths!=1) return;
                }
                if(Target->Removed.Num()!=5) UE_LOG(LogTemp,Error,TEXT("SESSION DM missing region"));
                UE_LOG(LogTemp,Display,TEXT("SESSION DM impact reduced=%d soft=%d regions=%d glass=%d"),bReduced,Target->SoftPieces.Num(),Target->Removed.Num(),State->Window->Released);
                ProofPresses=1; ServerProofAck();
            }
            if(State->Notice=="bot-win" && State->BotCards[0].X==2 && State->Winner==AArenaState::BotId(0) && ProofPresses==1){
                ProofPresses=2; ServerProofAck();
            }
            if(State->Notice=="dm-clean" && State->RoundNumber==2 && State->Winner<0 && State->BotCards[0]==FIntPoint::ZeroValue &&
               !Scorecard()->Frags && !Scorecard()->Deaths && Health==100 && ProofPresses==2){
                if(State->PaneBroken || State->Window->Released || Target->Fallen || !Target->Removed.IsEmpty() || !Target->SoftPieces.IsEmpty()) return;
                ProofPresses=3; ServerProofAck();
            }
            if(State->Notice=="player-win" && State->Winner>=0 && State->Winner!=AArenaState::BotId(0) && ProofPresses==3){
                for(auto& PS:State->PlayerArray) if(auto* C=Cast<AArenaPlayer>(PS); C && C->GetPlayerId()==State->Winner && C->Frags==2){
                    UE_LOG(LogTemp,Display,TEXT("SESSION DM rematch client verified"));
                    ProofPresses=4; ServerProofAck();
                }
            }
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("JumpProof"))){
            if(State->Notice=="jump-required"){ObserveJumpProof(Dt,true); return;}
        }else if(!FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && FMath::Abs(GetActorLocation().X)>945) AddMovementInput(PC->GetControlRotation().Vector());
        const bool Stress=FParse::Param(FCommandLine::Get(),TEXT("SessionStress"));
        const bool Return=FParse::Param(FCommandLine::Get(),TEXT("ReturnProof"));
        bReduced=FParse::Param(FCommandLine::Get(),TEXT("LowEffects"));
        bSawSnapshot|=State->RemoteBots.Num()==4 && State->Snapshot.Num()==4;
        bSawOrb|=!State->RemoteOrbs.IsEmpty();
        if(FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && State->Notice!="test-complete"){
            const bool Flag=State->Playlist=="CTF";
            if(State->Notice=="handoff" && State->PlayerArray.Num()==3 && !bProofAck){
                bool Found=false;
                for(auto& PS:State->PlayerArray){
                    auto* P=Cast<AArenaRunner>(PS->GetPawn());
                    if(Flag && State->Flags.Num()==2 && State->Flags[1].Carrier==PS->GetPlayerId()) Found=true;
                    if(!Flag && P && P->Frozen) Found=true;
                }
                if(Found){bProofAck=true;ServerProofAck();}
            }
            if(State->Notice=="exit-carrier" && ((Flag && State->Flags.Num()==2 && State->Flags[1].Carrier==Scorecard()->GetPlayerId()) || (!Flag && Frozen))){
                UE_LOG(LogTemp,Display,TEXT("SESSION handoff leaving"));
                PC->ConsoleCommand(TEXT("quit"));
            }
            if(State->Notice=="rejoined" && State->PlayerArray.Num()==3 && !bProofAck &&
               FParse::Param(FCommandLine::Get(),TEXT("ReturnProof")) && (!Flag ||
               (State->Flags.Num()==2 && State->Flags[1].Home()))){
                bProofAck=true;
                ServerProofAck();
            }
            return;
        }
#if WITH_EDITOR
        if(State->Playlist==TEXT("INSTAFREEZECTF") && State->Notice!=TEXT("test-complete")){
            ArenaIceCaptureProof::Observe(*this,*State);
            return;
        }
        if(State->Notice=="pulse-ready" && FParse::Param(FCommandLine::Get(),TEXT("PulseProof"))){
            if(!bProofAck && State->PlayerArray.Num()==3 && State->Winner<0){bProofAck=true; ServerProofAck();}
            return;
        }
        if(State->Notice.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("PulseProof"))) bProofAck=false;
#endif
        if(State->Notice=="ice-series" && State->PlayerArray.Num()==3 && State->Winner<0 &&
           State->RoundNumber>ProofPresses && State->RoundNumber>=2 && State->Rules.Goal>=3 &&
           State->TeamScores==FIntPoint(0,State->RoundNumber-2)){
            for(auto& Base:State->PlayerArray){
                auto* P=Cast<AArenaRunner>(Base->GetPawn());
                if(!P || P->Health!=100 || P->Frozen || P->Thaw || !P->Scorecard() ||
                   P->Scorecard()->Deaths || P->Scorecard()->Frags) return;
            }
            UE_LOG(LogTemp,Display,TEXT("SESSION ice reset round=%d blue=%d goal=%d clean=3"),
                State->RoundNumber,State->TeamScores.Y,State->Rules.Goal);
            ProofPresses=State->RoundNumber;
            bProofAck=false;
            ServerProofAck();
            return;
        }
        if(State->Notice=="ice-ready" && !bProofAck && State->PlayerArray.Num()==3 && State->Winner==1 &&
            State->TeamScores==FIntPoint(0,State->Rules.Goal) && State->Rules.Goal>=3 &&
            Scorecard()->Team>=0 && Frozen==(Scorecard()->Team==0) && !Scorecard()->Frags){
            UE_LOG(LogTemp,Display,TEXT("SESSION ice client team=%d frozen=%d"),Scorecard()->Team,Frozen);
            bProofAck=true;
            ServerProofAck();
        }
        if(State->Notice=="team-ready" && !bProofAck && State->PlayerArray.Num()==2 && Scorecard()->Team>=0 &&
            State->Winner==0 && State->TeamScores.Y==0 && State->TeamScores.X==State->Rules.Goal &&
            (State->Playlist=="TDM" || State->Playlist=="SALTRUN" || (State->Flags.Num()==2 && State->Flags[0].Home() && State->Flags[1].Home() && State->Banners.Num()==4))){
            UE_LOG(LogTemp,Display,TEXT("SESSION team client %d %s"),Scorecard()->Team,*State->Playlist);
            bProofAck=true;
            ServerProofAck();
        }
        if(State->Notice=="return-window"){
            if(Return && bSawSnapshot && State->PlayerArray.Num()==2){
                if(!bProofAck){ServerReturnProof(); bProofAck=true;}
            }else if(!Return && GetActorLocation().X>0){
                UE_LOG(LogTemp,Display,TEXT("SESSION client reconnecting"));
                PC->ConsoleCommand(TEXT("quit"));
            }
            return;
        }
        if(State->Notice=="test-complete"){
            int32 Expected=0;
            if(FParse::Value(FCommandLine::Get(),TEXT("ExpectSwitches="),Expected) &&
               (Expected!=R.Switches || JumpMaxCount!=((Expected&2)?2:1) ||
                !FMath::IsNearlyEqual(Move->GravityScale,R.Gravity*((Expected&1)?.55f:1.f))))
                UE_LOG(LogTemp,Error,TEXT("SESSION rule switches not synchronized"));
            UE_LOG(LogTemp,Display,TEXT("SESSION client complete id=%d score=%d deaths=%d snapshots=%d orb=%d reduced=%d"),Scorecard()->GetPlayerId(),Scorecard()->Frags,Scorecard()->Deaths,bSawSnapshot,bSawOrb,bReduced);
            if(State->Playlist=="SALTRUN" && FParse::Param(FCommandLine::Get(),TEXT("SaltExitProof")))
                UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse"));
            else PC->ConsoleCommand(TEXT("quit"));
            return;
        }
        if(State->Notice=="scores-ready" && !bProofAck && State->PlayerArray.Num()==2 && State->HealthItem && State->Elapsed>1 && Health==100){
            bool Done=true;
            for(auto& Base:State->PlayerArray){
                auto* Card=Cast<AArenaPlayer>(Base.Get());
                if(!Card || Card->Frags!=1 || Card->Deaths!=1) Done=false;
            }
            if(Done && (!Stress || (bSawSnapshot && bSawOrb))){bProofAck=true; ServerProofAck();}
        }
        return;
    }
#endif
    // Menus, frozen rounds, respawns, shopping and spectators must all
    // leave the camera at the player's saved field of view.
    bool AcceptedLook=false;
    const int32 PreviousBio=CircuitTrigger.BioChargeCount;
    const int32 PreviousRockets=CircuitTrigger.LoadedCount;
    bool HoldingBio=false,HoldingRockets=false;
    ON_SCOPE_EXIT {
        // Menu, loss of control and direct switching between charged
        // weapons cancel the old hold, including its tight-volley modifier.
        if(!HoldingBio){
            CircuitTrigger.BioChargeCount=0;
            CircuitTrigger.BioChargeSec=0.f;
        }
        if(!HoldingRockets){
            CircuitTrigger.LoadedCount=0;
            CircuitTrigger.ChargeSec=0.f;
            CircuitTrigger.bTightVolley=false;
        }
        if(PreviousBio!=CircuitTrigger.BioChargeCount || PreviousRockets!=CircuitTrigger.LoadedCount){
            if(auto* LoadGear=FindComponentByClass<UArenaGear>()){
                if(PreviousBio!=CircuitTrigger.BioChargeCount)
                    LoadGear->PublishCircuitHold(CircuitPlay::Vault,uint8(CircuitTrigger.BioChargeCount));
                if(PreviousRockets!=CircuitTrigger.LoadedCount)
                    LoadGear->PublishCircuitHold(CircuitPlay::Wisp,uint8(CircuitTrigger.LoadedCount));
            }
        }
        if(!AcceptedLook) WeaponFocus.Reset();
        if(State->bFromLobby && !bPractice && !bSessionTest) UpdateViewModel(State,Dt);
    };
    if(bFollowingFrag || RespawnFocus) UpdateRespawnView(PC,State);
    if(GetNetMode()==NM_Client && WatchListing(PC)) return;
    if(bSessionTest){CheckLocalSession(Dt);return;}
    if(bPractice) return;
    auto* ArenaPC=Cast<AArenaPlayerController>(PC);
    if(State->bFromLobby){
#if !UE_BUILD_SHIPPING && !UE_SERVER
        static const bool bRoomProof=FParse::Param(FCommandLine::Get(),TEXT("RoomProof"));
        if(bRoomProof) CheckRoomClient(Dt,State);
#if WITH_EDITOR
        static const bool bPartyProof=FParse::Param(FCommandLine::Get(),TEXT("PartyProof"));
        static const bool bHostToolsProof=FParse::Param(FCommandLine::Get(),TEXT("HostToolsProof"));
        static const bool bListenRivalsProof=FParse::Param(FCommandLine::Get(),TEXT("ListenRivalsProof"));
        static const bool bReturnVoteProof=FParse::Param(FCommandLine::Get(),TEXT("ReturnVoteProof"));
        static const bool bDedicatedReplayProof=FParse::Param(FCommandLine::Get(),TEXT("DedicatedReplayProof"));
        if(bPartyProof) CheckPartyClient(Dt,State);
        if(bHostToolsProof) CheckHostTools(Dt,State);
        if(bListenRivalsProof) CheckListenRivals(Dt,State);
        if(bReturnVoteProof) CheckReturnVote(Dt,State);
        if(bDedicatedReplayProof) CheckDedicatedReplay(Dt,State);
#endif
#endif
        if(FrontInput(PC,State)){
            if(ArenaPC) ArenaPC->SetInputLayer(EArenaInputLayer::Lobby);
            return;
        }
    }
    auto Key=[&](FKey K){return PC->WasInputKeyJustPressed(Bindings.Key(K));};
    if(bTypingChat){
        // Chat owns the letter keys. Release an existing pull so a Q
        // release in the editor cannot leave the player latched.
        if(bLocalGrappleWanted){
            bLocalGrappleWanted=false;
            bGrappling=false;
            ServerSetGrapple(false,FVector::ZeroVector,FVector::ForwardVector);
            UpdateGrappleVisual(State);
        }
        auto RawKey=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
        const bool Shift=PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        if(RawKey(EKeys::Escape)){
            bTypingChat=false;
            ChatDraft.Reset();
            return;
        }
        if(RawKey(EKeys::Enter)){
            const FString Clean=ArenaLanDiscovery::SanitizeChat(ChatDraft);
            if(!Clean.IsEmpty()) ServerSendChat(Clean,bChatTeamOnly);
            bTypingChat=false;
            ChatDraft.Reset();
            return;
        }
        if(RawKey(EKeys::BackSpace)){
            if(!ChatDraft.IsEmpty()) ChatDraft.LeftChopInline(1);
            return;
        }
        auto AppendChar=[&](TCHAR C){ if(ChatDraft.Len()<120) ChatDraft.AppendChar(C); };
        if(RawKey(EKeys::SpaceBar)){ AppendChar(' '); return; }
        static const FKey Letters[]={EKeys::A,EKeys::B,EKeys::C,EKeys::D,EKeys::E,EKeys::F,EKeys::G,EKeys::H,EKeys::I,EKeys::J,
            EKeys::K,EKeys::L,EKeys::M,EKeys::N,EKeys::O,EKeys::P,EKeys::Q,EKeys::R,EKeys::S,EKeys::T,
            EKeys::U,EKeys::V,EKeys::W,EKeys::X,EKeys::Y,EKeys::Z};
        for(int32 I=0;I<26;++I) if(RawKey(Letters[I])){ AppendChar(TCHAR((Shift?'A':'a')+I)); return; }
        static const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        static const FKey NumPad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
        static const TCHAR ShiftDigits[]=TEXT(")!@#$%^&*(");
        for(int32 I=0;I<10;++I){
            if(RawKey(Digits[I])){ AppendChar(Shift?ShiftDigits[I]:TCHAR('0'+I)); return; }
            if(RawKey(NumPad[I])){ AppendChar(TCHAR('0'+I)); return; }
        }
        if(RawKey(EKeys::Period) || RawKey(EKeys::Decimal)){ AppendChar(Shift?'>':'.'); return; }
        if(RawKey(EKeys::Comma)){ AppendChar(Shift?'<':','); return; }
        if(RawKey(EKeys::Slash) || RawKey(EKeys::Divide)){ AppendChar(Shift?'?':'/'); return; }
        if(RawKey(EKeys::Semicolon)){ AppendChar(Shift?':':';'); return; }
        if(RawKey(EKeys::Apostrophe)){ AppendChar(Shift?'"':'\''); return; }
        if(RawKey(EKeys::Hyphen) || RawKey(EKeys::Subtract)){ AppendChar(Shift?'_':'-'); return; }
        if(RawKey(EKeys::Equals)){ AppendChar(Shift?'+':'='); return; }
        return;
    }
    if(auto* Salt=Cast<ASaltRunner>(this); Salt && Salt->bBuyMenuOpen && Key(EKeys::Escape)){
        Salt->DismissBuyMenu(*PC);
        if(ArenaPC) ArenaPC->SetInputLayer(EArenaInputLayer::Gameplay);
        return;
    }
    if(Key(EKeys::Escape) || Key(EKeys::F10)){ToggleMenu(); return;}
    if(bMenu){
        if(ArenaPC) ArenaPC->SetInputLayer(EArenaInputLayer::Pause);
        MenuInput(PC);
        return;
    }
    const bool bSaltShopUp=Cast<ASaltRunner>(this) && Cast<ASaltRunner>(this)->bBuyMenuOpen;
    if(!State->bLobbyOpen && !bFrontFocus && !bResultsFocus && !bSaltShopUp){
        auto ChatKeyFree=[&](FKey K){
            for(const FKey& Act:FArenaBindings::Actions())
                if(Bindings.Key(Act)==K) return false;
            return true;
        };
        if(ChatKeyFree(EKeys::T) && PC->WasInputKeyJustPressed(EKeys::T)){
            bTypingChat=true; bChatTeamOnly=false; ChatDraft.Reset();
            return;
        }
        if(!State->ReturnVote.Active() && ChatKeyFree(EKeys::Y) && PC->WasInputKeyJustPressed(EKeys::Y)){
            bTypingChat=true; bChatTeamOnly=State->TeamGame(); ChatDraft.Reset();
            return;
        }
    }
    SettingsTimer=FMath::Max(0.f,SettingsTimer-Dt);
    if(Key(EKeys::F7)) bCleanView=!bCleanView;
    if(Key(EKeys::F8)) SettingsTimer=SettingsTimer>0?0.f:12.f;
    if(PC->WasInputKeyJustPressed(EKeys::F9)){
        Graphics.bShowStatsHUD=!Graphics.bShowStatsHUD;
        GraphicsDraft.bShowStatsHUD=Graphics.bShowStatsHUD;
#if !UE_BUILD_SHIPPING
        if(!FParse::Param(FCommandLine::Get(),TEXT("ArenaTest")))
#endif
            Graphics.SaveToDisk();
    }
    const int ViewStep=int(Key(EKeys::RightBracket))-int(Key(EKeys::LeftBracket));
    const int LookStep=int(Key(EKeys::Equals))-int(Key(EKeys::Hyphen));
    if(Key(EKeys::F6) || ViewStep || LookStep || Key(EKeys::I) || Key(EKeys::BackSpace)){
        if(Key(EKeys::F6)) SetFieldCamera(!bFieldCamera);
        if(Key(EKeys::I)) bInvertPitch=!bInvertPitch;
        if(ViewStep) PlayerFov=FMath::Clamp((PlayerFov>0?PlayerFov:R.Fov)+2*ViewStep,80.f,125.f);
        LookScale=FMath::Clamp(LookScale+.1f*LookStep,.1f,5.f);
        if(Key(EKeys::BackSpace)){
            PlayerFov=0;
            LookScale=1.7f;
            bInvertPitch=false;
            SetFieldCamera(true);
        }
        SettingsTimer=Key(EKeys::F6)?2.5f:6.f;
#if !UE_BUILD_SHIPPING
        static const bool bArenaTest=FParse::Param(FCommandLine::Get(),TEXT("ArenaTest"));
        if(!bArenaTest)
#endif
        {
            GConfig->SetBool(ViewSection,TEXT("Field"),bFieldCamera,GGameUserSettingsIni);
            GConfig->SetBool(ViewSection,TEXT("InvertPitch"),bInvertPitch,GGameUserSettingsIni);
            GConfig->SetFloat(ViewSection,TEXT("Sensitivity"),LookScale,GGameUserSettingsIni);
            GConfig->SetFloat(ViewSection,TEXT("Fov"),PlayerFov,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
    }
    const bool bCircuit=ArenaCatalog::IsCircuit(State);
    const bool NextMap=Key(EKeys::F4), SwitchRules=!bCircuit && Key(EKeys::F3), ChangePractice=Key(EKeys::F5);
    const bool StartLab=Key(EKeys::F2);
    if((Key(EKeys::R) && State->Playlist!="SALTRUN" && !IsA<ARelayRunner>()) || NextMap || SwitchRules || ChangePractice || StartLab){
        const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        if(!Mode || GetNetMode()!=NM_Standalone) return;
        FString Map=State->Layout, Profile=R.Title;
        if(NextMap) Map=Map==TEXT("Foundry")?TEXT("PumpHouse"):(Map==TEXT("PumpHouse")?TEXT("Spillway"):TEXT("Foundry"));
        if(SwitchRules) Profile=Profile==TEXT("ORBIT")?TEXT("Foundry"):TEXT("Orbit");
        const bool ExitConversion=(State->Playlist=="SALTRUN" && (NextMap || SwitchRules || ChangePractice)) ||
            (State->Layout=="Conduit" && (NextMap || SwitchRules));
        if(ExitConversion){
            Map=TEXT("PumpHouse");
            if(!SwitchRules) Profile=TEXT("Foundry");
        }
        const FString Options=FString::Printf(TEXT("?Arena=%s?Profile=%s?Practice=%d?Mode=%s?Switches=%d"),*Map,*Profile,State->FreeRun!=ChangePractice,ExitConversion?TEXT("DM"):*State->Playlist,ExitConversion?0:R.Switches);
        const bool BuiltIn=(NextMap && !bCircuit) || SwitchRules || StartLab || (State->Playlist=="SALTRUN" && ChangePractice);
        const FString Class=StartLab?TEXT("/Script/ModArena.GoreLab"):(BuiltIn?FString(TEXT("/Script/ModArena.ArenaMode")):Mode->GetClass()->GetPathName());
        const FName Level=BuiltIn?FName(TEXT("/Engine/Maps/Entry")):FName(*UGameplayStatics::GetCurrentLevelName(this));
        UGameplayStatics::OpenLevel(this,Level,true,TEXT("game=")+Class+Options+(State->bFromLobby?TEXT("?Front=Match"):TEXT("")));
        return;
    }
    if(State->Winner>=0 || Health<=0 || Frozen){
        CircuitTrigger.Reset();
        if(bLocalGrappleWanted || bGrappling){
            bLocalGrappleWanted=false;
            bGrappling=false;
            ServerSetGrapple(false,FVector::ZeroVector,FVector::ForwardVector);
        }
        if(ArenaPC) ArenaPC->SetInputLayer(EArenaInputLayer::Spectator);
        return;
    }
    if(ConsumePlayInput(PC,State)){
        if(ArenaPC){
            const auto* SaltPawn=Cast<ASaltRunner>(this);
            const bool bModal=SaltPawn ? SaltPawn->bBuyMenuOpen : true;
            ArenaPC->SetInputLayer(bModal
                ? (State->PlaylistRules().IsTacticalPlaylist() ? EArenaInputLayer::Shop : EArenaInputLayer::ClassMenu)
                : EArenaInputLayer::Gameplay);
        }
        return;
    }
    if(Key(EKeys::B) && State->FreeRun && GetNetMode()==NM_Standalone)
        if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()) Mode->BreakWindow();
    FArenaGameplayInputSample Input;
    if(ArenaPC){
        Input=ArenaPC->SampleGameplayInput(Bindings);
    }else{
        auto Down=[&](FKey K){return int(PC->IsInputKeyDown(Bindings.Key(K)));};
        Input.MoveForward=float(Down(EKeys::W)-Down(EKeys::S));
        Input.MoveRight=float(Down(EKeys::D)-Down(EKeys::A));
        Input.bJumpPressed=Key(EKeys::SpaceBar);
        Input.bJumpHeld=Down(EKeys::SpaceBar)!=0;
        Input.bPrimaryHeld=Down(EKeys::LeftMouseButton)!=0;
        Input.bSecondaryPressed=Key(EKeys::RightMouseButton);
        Input.bSecondaryHeld=Down(EKeys::RightMouseButton)!=0;
        Input.bUtilityPressed=PC->WasInputKeyJustPressed(EKeys::V);
        bool bThumbFree=true;
        for(const FKey& Act:FArenaBindings::Actions())
            if(Bindings.Key(Act)==EKeys::ThumbMouseButton){ bThumbFree=false; break; }
        Input.bGrappleHeld=PC->IsInputKeyDown(EKeys::Q) || (bThumbFree && PC->IsInputKeyDown(EKeys::ThumbMouseButton));
        Input.bGrapplePressed=PC->WasInputKeyJustPressed(EKeys::Q) || (bThumbFree && PC->WasInputKeyJustPressed(EKeys::ThumbMouseButton));
    }
    const auto Use=ArenaAim::Mode(State);
    const bool Tactical=Use==ArenaAim::EMode::Sights;
    const bool Live=!Tactical || State->Flow.Phase=="Live";
    const bool Right=Input.bSecondaryHeld;
    // Needle still sends the alternate firing command. Only its local lens
    // uses the same hold-to-zoom camera as the base arena.
    auto* CircuitGear=bCircuit?FindComponentByClass<UArenaGear>():nullptr;
    const bool NeedleZoom=CircuitGear && CircuitGear->DisplaySlot()==CircuitPlay::Needle;
    auto* RolePawn=Cast<ARelayRunner>(this);
    const bool Rifle=RolePawn && RolePawn->RelayRole==Relay::Kite;
    const bool Lens=Rifle && Right && !RolePawn->ReloadEnd && State->Warmup<=0;
    if(RolePawn) RolePawn->SampleHandling(Input.bPrimaryHeld && !Right && State->Warmup<=0,Lens);
    const float NormalFov=PlayerFov>0?PlayerFov:R.Fov;
    AcceptedLook=Live && PC->GetViewTarget()==this && !PC->bShowMouseCursor;
    const float CurrentFov=AcceptedLook?WeaponFocus.Step((NeedleZoom || Rifle)?ArenaAim::EMode::Zoom:Use,Tactical?ArenaCatalog::Kit(this):0,
        Rifle?Lens:Right,Input.bSecondaryPressed,Dt,NormalFov,bStableView):NormalFov;
    Eyes->SetFieldOfView(CurrentFov);
    const float AimScale=LookScale*ArenaAim::FFocus::MouseRatio(CurrentFov,NormalFov);
    float X=0,Y=0;
    PC->GetInputMouseDelta(X,Y);
    constexpr float GamepadTurnRate=140.f;
    X+=Input.GamepadLook.X*GamepadTurnRate*Dt;
    Y+=Input.GamepadLook.Y*GamepadTurnRate*Dt;
    FRotator View=PC->GetControlRotation().GetNormalized();
    View.Yaw+=X*AimScale;
    View.Pitch=FMath::Clamp(View.Pitch+Y*AimScale*(bInvertPitch?-1.f:1.f),-87.,87.);
    PC->SetControlRotation(View);
    FRotator Facing(0,View.Yaw,0);
    if(GuidedMissileId!=0){
        if(PC->WasInputKeyJustPressed(Bindings.Key(EKeys::LeftMouseButton)) || Input.bSecondaryPressed){
            ServerDetonateGuided();
        }
        return;
    }
    if(const auto* Feet=Cast<UArenaMovement>(GetCharacterMovement()); Feet && Feet->OnLadder()){
        AddMovementInput(View.Vector(),Input.MoveForward);     // look down and walk on to climb down
    }else if(GetCharacterMovement()->IsSwimming()){
        // Use normal predicted movement input for pitch, dive and rise.
        AddMovementInput(View.Vector(),Input.MoveForward);
        const bool Dive=PC->IsInputKeyDown(Bindings.Key(EKeys::LeftControl));
        if(Input.bJumpHeld || Dive) AddMovementInput(FVector::UpVector,Input.bJumpHeld?1.f:-1.f);
    }else AddMovementInput(Facing.Vector(),Input.MoveForward);
    AddMovementInput(Facing.RotateVector(FVector::RightVector),Input.MoveRight);
    // UT99 Circuit double-tap directional ground & wall dodging (W/A/S/D within 240 ms).
    if(bCircuit && AcceptedLook && State->Warmup<=0){
        static const FKey MoveKeys[4]={EKeys::W,EKeys::S,EKeys::A,EKeys::D};
        const double TapNow=GetWorld()->GetTimeSeconds();
        for(int32 DirIdx=0;DirIdx<4;++DirIdx){
            if(Key(MoveKeys[DirIdx])){
                if(LastTapDir==DirIdx && (TapNow-LastTapTime)<=0.24 && TapNow>=DodgeCooldownUntil){
                    FVector DodgeVec=DirIdx==0?Facing.Vector():DirIdx==1?-Facing.Vector():
                        DirIdx==2?-Facing.RotateVector(FVector::RightVector):Facing.RotateVector(FVector::RightVector);
                    DodgeVec.Z=0.;
                    if(DodgeVec.Normalize()){
                        LastTapDir=-1;
                        LastTapTime=0.;
                        if(!HasAuthority()){
                            // Crisp client-side dodge prediction matching authoritative impulse.
                            if(Move->IsMovingOnGround()){
                                LaunchCharacter(DodgeVec*1020.+FVector(0,0,340.),true,true);
                                DodgeCooldownUntil=TapNow+0.68;
                            }else if(Move->IsFalling() && !bWallDodgedSinceGround){
                                FHitResult Wall;
                                FCollisionQueryParams Q(SCENE_QUERY_STAT(CircuitWallDodgePred),false,this);
                                const FVector Here=GetActorLocation();
                                if(GetWorld()->SweepSingleByChannel(Wall,Here,Here-DodgeVec*68.,FQuat::Identity,ECC_Visibility,
                                       FCollisionShape::MakeCapsule(28.f,60.f),Q) && Wall.bBlockingHit && FMath::Abs(Wall.ImpactNormal.Z)<0.45f){
                                    FVector Push=(FVector(Wall.ImpactNormal)*0.65+DodgeVec*0.55);
                                    Push.Z=0.;
                                    if(Push.Normalize()){
                                        bWallDodgedSinceGround=true;
                                        LaunchCharacter(Push*1060.+FVector(0,0,410.),true,true);
                                        DodgeCooldownUntil=TapNow+0.52;
                                    }
                                }
                            }
                        }
                        ServerDodge(DodgeVec);
                    }
                }else{
                    LastTapDir=DirIdx;
                    LastTapTime=TapNow;
                }
                break;
            }
        }
    }
    const bool bGrappleSwitch=(R.Switches&FArenaRules::OffhandGrapple)!=0 && AcceptedLook && State->Warmup<=0;
    if(bGrappleSwitch){
        if(Input.bGrapplePressed && !bLocalGrappleWanted){
            bLocalGrappleWanted=true;
            const FVector Origin=Eyes?Eyes->GetComponentLocation():(GetActorLocation()+FVector(0,0,66));
            const FVector AimDir=View.Vector();
            ServerSetGrapple(true,Origin,AimDir,false,++GrappleRequest);
            if(!HasAuthority()){
                // Zero-latency client prediction for crisp feel on networked servers.
                FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaGrapplePred),false,this);
                FHitResult PredHit;
                if(GetWorld()->LineTraceSingleByChannel(PredHit,Origin,Origin+AimDir*2800.0,ECC_Visibility,Query) &&
                   PredHit.bBlockingHit && !Cast<APawn>(PredHit.GetActor()) && !Cast<AImpactRig>(PredHit.GetActor())){
                    bGrappling=true;
                    GrappleAnchor=FVector(PredHit.ImpactPoint)+FVector(PredHit.ImpactNormal)*4.;
                    GrappleNormal=PredHit.ImpactNormal;
                }
            }
        }else if(!Input.bGrappleHeld && bLocalGrappleWanted){
            bLocalGrappleWanted=false;
            bGrappling=false;
            ServerSetGrapple(false,FVector::ZeroVector,FVector::ForwardVector);
            UpdateGrappleVisual(State);
        }else if(bGrappling && Input.bJumpPressed){
            // Classic Quake grapple-jump: pressing Space while hooked releases with an upward vault boost!
            bLocalGrappleWanted=false;
            bGrappling=false;
            ServerSetGrapple(false,FVector::ZeroVector,FVector::ForwardVector,true);
            UpdateGrappleVisual(State);
            LaunchCharacter(FVector(0,0,420),false,false);
            Input.bJumpPressed=false;
        }
    }else if(bLocalGrappleWanted || bGrappling){
        bLocalGrappleWanted=false;
        bGrappling=false;
        ServerSetGrapple(false,FVector::ZeroVector,FVector::ForwardVector);
    }
    ApplyJumpInput(Dt,Input.bJumpPressed,Input.bJumpHeld);
    NextPulse-=Dt;
    if(!AcceptedLook) return;
    auto* Salt=Tactical?Cast<ASaltRunner>(this):nullptr;
    if(Salt){
        if(PC->IsInputKeyDown(Bindings.Key(EKeys::Tab))) return;
        // CS-style multi-slot weapon switching: 1=Primary, 2=Sidearm, 3=Knife, Q=Quick-switch, Wheel=Cycle.
        if(!Salt->bBuyMenuOpen){
            if(Key(EKeys::One) && Salt->PrimaryKit!=INDEX_NONE && Salt->ActiveSlot!=0){ Salt->ServerSelectSlot(0); return; }
            if(Key(EKeys::Two) && Salt->ActiveSlot!=1){ Salt->ServerSelectSlot(1); return; }
            if(Key(EKeys::Three) && Salt->ActiveSlot!=2){ Salt->ServerSelectSlot(2); return; }
            if(Key(EKeys::Q)){
                uint8 Target=Salt->PreviousSlot;
                if(Target==0 && Salt->PrimaryKit==INDEX_NONE) Target=Salt->ActiveSlot==1?2:1;
                if(Target!=Salt->ActiveSlot){ Salt->ServerSelectSlot(Target); return; }
            }
            const int32 WheelDir=Key(EKeys::MouseScrollUp)?-1:Key(EKeys::MouseScrollDown)?1:0;
            if(WheelDir!=0){
                uint8 Slots[3];
                int32 NumSlots=0;
                if(Salt->PrimaryKit!=INDEX_NONE) Slots[NumSlots++]=0;
                Slots[NumSlots++]=1;
                Slots[NumSlots++]=2;
                int32 Cur=0;
                for(int32 I=0;I<NumSlots;++I) if(Slots[I]==Salt->ActiveSlot) Cur=I;
                const uint8 Next=Slots[(Cur+WheelDir+NumSlots)%NumSlots];
                if(Next!=Salt->ActiveSlot){ Salt->ServerSelectSlot(Next); return; }
            }
        }
        // These actions are live-play only. Keep G/E reserved for drop, pickup, and defusal interact.
        if(Key(EKeys::H) || Key(EKeys::Gamepad_DPad_Right)){
            const uint8 Next=Salt->AvailableGrenade(true);
            if(Next<4) Salt->SelectedGrenade=Next;
        }
        if(Salt->ThrowingGrenade()) return;
        if(Key(EKeys::C) || Key(EKeys::Gamepad_DPad_Up)){
            const uint8 Kind=Salt->AvailableGrenade();
            if(Kind<4 && !Salt->Ammo.Reloading()) Salt->ServerThrowGrenade(Kind,State->Flow.Serial);
            return;
        }
        if(Salt->Kit==SaltShop::M4A1S && Input.bSecondaryPressed){
            Salt->ServerToggleSuppressor();
            return;
        }
        if(Key(EKeys::R) || Key(EKeys::Gamepad_DPad_Down)){
            if(Salt->Ammo.CanReload()) Salt->ServerReload(State->Flow.Serial,Salt->Kit);
            return;
        }
    }
    const bool Utility=Tactical && ArenaAim::HasUtility(this) && Input.bUtilityPressed;
    if(Salt && (Salt->Ammo.Kit!=Salt->Kit || (Utility ? Salt->Ammo.Reloading() : !Salt->Ammo.CanFire()))) return;
    // UT99 Eightball (Wisp) 1-6 multi-rocket charge-load (LMB hold loads 1..6; RMB while loading selects tight cluster).
    if(bCircuit && CircuitGear){
        const uint8 ActiveSlot=CircuitGear->DisplaySlot();
        if(ActiveSlot==CircuitPlay::Wisp && (Input.bPrimaryHeld || CircuitTrigger.LoadedCount>0)){
            if(Input.bSecondaryPressed || Input.bSecondaryHeld) CircuitTrigger.bTightVolley=true;
            const int32 MaxAmmo=FMath::Min(CircuitPlay::FTriggerState::MaxRocketLoad,FMath::Max(0,CircuitGear->Charges(CircuitPlay::Wisp)));
            if(Input.bPrimaryHeld){
                if(CircuitTrigger.LoadedCount==0 && NextPulse<=0.f && MaxAmmo>=1){
                    CircuitTrigger.ActiveSlot=ActiveSlot;
                    CircuitTrigger.LoadedCount=1;
                    CircuitTrigger.ChargeSec=0.f;
                }else if(CircuitTrigger.LoadedCount>0 && CircuitTrigger.LoadedCount<MaxAmmo){
                    CircuitTrigger.ChargeSec+=Dt;
                    while(CircuitTrigger.ChargeSec>=CircuitPlay::FTriggerState::RocketLoadIntervalSec && CircuitTrigger.LoadedCount<MaxAmmo){
                        CircuitTrigger.ChargeSec-=CircuitPlay::FTriggerState::RocketLoadIntervalSec;
                        ++CircuitTrigger.LoadedCount;
                    }
                }
            }
            if(CircuitTrigger.LoadedCount>0 && (!Input.bPrimaryHeld || CircuitTrigger.LoadedCount>=MaxAmmo)){
                const uint8 FireCount=uint8(CircuitTrigger.LoadedCount);
                const bool bTight=CircuitTrigger.bTightVolley;
                CircuitTrigger.LoadedCount=0;
                CircuitTrigger.ChargeSec=0.f;
                CircuitTrigger.bTightVolley=false;
                Flash=.085f;
                AddCameraShake(FMath::Clamp(0.42f+0.06f*FireCount,0.42f,0.78f));
                if(!bStableView && !bReduced && EffectsPreset!=0) RecoilPitchVel+=FMath::Min(28.f,16.f+FireCount*2.8f);
                LocalPulsePeriod=UArenaGear::Delay(this,bTight);
                NextPulse=LocalPulsePeriod;
                if(GetNetMode()==NM_Client){
                    CircuitGear->ShowLoadRelease(ActiveSlot,FireCount);
                    if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()) Pool->PredictLocalAction(this,bTight);
                }
                ServerCircuitVolley(CircuitPlay::Wisp,bTight,FireCount);
            }else HoldingRockets=CircuitTrigger.LoadedCount>0;
            return;
        }
        // UT99 GES Bio-Rifle (Vault) progressive RMB charge 1..5 -> Mega-Glob splitting into 1..5 sticky droplets!
        if(ActiveSlot==CircuitPlay::Vault && (Input.bSecondaryHeld || CircuitTrigger.BioChargeCount>0)){
            const int32 MaxBio=FMath::Min(CircuitPlay::FTriggerState::MaxBioCharge,
                FMath::Max(0,CircuitGear->Charges(CircuitPlay::Vault))*2);
            if(Input.bSecondaryHeld){
                if(CircuitTrigger.BioChargeCount==0 && NextPulse<=0.f && CircuitGear->Charges(CircuitPlay::Vault)>=1){
                    CircuitTrigger.ActiveSlot=ActiveSlot;
                    CircuitTrigger.BioChargeCount=1;
                    CircuitTrigger.BioChargeSec=0.f;
                }else if(CircuitTrigger.BioChargeCount>0 && CircuitTrigger.BioChargeCount<MaxBio){
                    CircuitTrigger.BioChargeSec+=Dt;
                    while(CircuitTrigger.BioChargeSec>=CircuitPlay::FTriggerState::BioChargeIntervalSec && CircuitTrigger.BioChargeCount<MaxBio){
                        CircuitTrigger.BioChargeSec-=CircuitPlay::FTriggerState::BioChargeIntervalSec;
                        ++CircuitTrigger.BioChargeCount;
                    }
                }
            }
            if(CircuitTrigger.BioChargeCount>0 && (!Input.bSecondaryHeld || CircuitTrigger.BioChargeCount>=MaxBio)){
                const uint8 FireBio=uint8(FMath::Clamp(CircuitTrigger.BioChargeCount,1,CircuitPlay::FTriggerState::MaxBioCharge));
                CircuitTrigger.BioChargeCount=0;
                CircuitTrigger.BioChargeSec=0.f;
                Flash=.085f;
                AddCameraShake(FMath::Clamp(0.26f+0.05f*FireBio,0.26f,0.52f));
                if(!bStableView && !bReduced && EffectsPreset!=0) RecoilPitchVel+=FMath::Min(18.f,9.f+FireBio*1.8f);
                LocalPulsePeriod=UArenaGear::Delay(this,true);
                NextPulse=LocalPulsePeriod;
                if(GetNetMode()==NM_Client){
                    CircuitGear->ShowLoadRelease(ActiveSlot,FireBio);
                    if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()) Pool->PredictLocalAction(this,true);
                }
                ServerCircuitVolley(CircuitPlay::Vault,true,FireBio);
            }else HoldingBio=CircuitTrigger.BioChargeCount>0;
            return;
        }
    }
    const bool Secondary=Rifle?PC->IsInputKeyDown(EKeys::Z):(!NeedleZoom && ((Use==ArenaAim::EMode::Alternate && Right) || Utility));
    bool Heavy=Secondary || State->BeamGame() || (NeedleZoom && Right);
    if(auto* RelayPawn=Cast<ARelayRunner>(this); RelayPawn && RelayPawn->RelayRole==Relay::Kite){
        const bool Charged=RelayPawn->SampleKiteCharge(Input.bPrimaryHeld && !Heavy && !RelayPawn->ReloadEnd && State->Warmup<=0);
        if(!Charged || State->Warmup>0) return;
    }
    if(!Secondary && !Input.bPrimaryHeld) return;
    if(RolePawn && (RolePawn->bFeigning || !RolePawn->CanPredictShot(Heavy))) return;
    auto* Gear=FindComponentByClass<UArenaGear>();
    if(bCircuit && Secondary && Gear){
        const auto Selected=Gear->DisplaySlot();
        if(Gear->Charges(Selected)==1 && CircuitPlay::Rule(Selected,true).Cost>1){
            // Leave the final charge available for primary immediately.
            if(!Input.bPrimaryHeld) return;
            Heavy=false;
        }
    }
    const bool SameHold=Gear && Gear->SampleHold(Heavy);
    if(CircuitGear && CircuitGear->DisplaySlot()==CircuitPlay::Duet && !Heavy && SameHold) return;
    const auto& Handling=SaltBallistics::Profile(Tactical?ArenaCatalog::Kit(this):0);
    if(Tactical && !Secondary && Handling.SinglePress && SameHold) return;
    if(NextPulse<=0){
        int32 ToolRequest=0;
        const bool Blade=Salt && Salt->Kit==SaltShop::Knot;
        if(Blade) Salt->StartBladeThrust();
        else if(RolePawn && RolePawn->HasContactTool()) ToolRequest=RolePawn->PredictToolContact();
        // V is a utility request. Even rejection reaches here before the
        // server answers. Neither outcome is a predicted muzzle discharge.
        else if(!Utility){
            Flash=.085f;
            if(Salt && !Heavy) Salt->LocalShotFrame=GFrameCounter;
            float KickTrauma=Heavy?0.24f:Tactical?.18f*Handling.Kick:.18f;
            float KickDeg=Tactical?0.75f*Handling.Kick:0.65f;
            if(bCircuit && CircuitGear){
                switch(CircuitGear->DisplaySlot()){
                case CircuitPlay::Chorus:
                    if(Heavy) ChorusBeamFrame=GFrameCounter;
                    KickTrauma=0.22f; KickDeg=0.8f;
                    break;
                case CircuitPlay::Bloom: KickTrauma=Heavy?0.60f:0.55f; KickDeg=Heavy?3.1f:2.8f; break;
                case CircuitPlay::Crown: KickTrauma=0.68f; KickDeg=3.4f; break;
                case CircuitPlay::Wisp:  KickTrauma=0.48f; KickDeg=2.2f; break;
                case CircuitPlay::Needle: KickTrauma=0.42f; KickDeg=2.0f; break;
                case CircuitPlay::Nexus: KickTrauma=0.34f; KickDeg=1.4f; break;
                case CircuitPlay::Vault: KickTrauma=0.32f; KickDeg=1.3f; break;
                default: KickTrauma=0.22f; KickDeg=0.8f; break;
                }
            }else if(!Tactical && Gear){
                const auto Form=ArenaCatalog::View(State,Gear->DisplaySlot(),ArenaCatalog::Kit(this)).Form;
                if(Heavy && Form==ArenaCatalog::EForm::Flux) FluxHeavyFrame=GFrameCounter;
                if(Form==ArenaCatalog::EForm::Tide || Form==ArenaCatalog::EForm::Fold){ KickTrauma=0.44f; KickDeg=2.1f; }
                else if(Form==ArenaCatalog::EForm::Vortex){ KickTrauma=0.48f; KickDeg=2.2f; }
                else if(Form==ArenaCatalog::EForm::Prism || Form==ArenaCatalog::EForm::SaltPrism){ KickTrauma=0.42f; KickDeg=2.0f; }
                else if(Form==ArenaCatalog::EForm::Comet){ KickTrauma=0.34f; KickDeg=1.4f; }
            }
            AddCameraShake(KickTrauma);
            if(!bStableView && !bReduced && EffectsPreset!=0) RecoilPitchVel+=KickDeg*9.f;
        }
        LocalPulsePeriod=UArenaGear::Delay(this,Heavy);
        NextPulse=ArenaCadence::Restart(LocalPulsePeriod,NextPulse,Dt,SameHold);
        if(GetNetMode()==NM_Client){
            if(CircuitGear && !Utility) CircuitGear->PredictDuetShot();
            if(CircuitGear && CircuitGear->DisplaySlot()==CircuitPlay::Vault && CircuitGear->Charges(CircuitPlay::Vault)>0)
                CircuitGear->ShowLoadRelease(CircuitPlay::Vault,1);
            if(CircuitGear && CircuitGear->DisplaySlot()==CircuitPlay::Wisp && Heavy){
                const auto Alt=CircuitPlay::Rule(CircuitPlay::Wisp,true);
                if(CircuitGear->Charges(CircuitPlay::Wisp)>=Alt.Cost)
                    CircuitGear->ShowLoadRelease(CircuitPlay::Wisp,Alt.Count,true);
            }
            if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()) Pool->PredictLocalAction(this,Heavy);
        }
        if(Salt && !Blade && !Heavy && !HasAuthority())
            Salt->Spray.Fire(View.Vector(),GetWorld()->GetTimeSeconds(),Salt->Kit,State->Flow.Serial);
        ServerPulse(Heavy,ToolRequest,CircuitGear && CircuitGear->DuetAttemptOdd());
    }
}

float AArenaRunner::EffectScale(float Default) const
{
    if(bReduced || EffectsPreset==0) return .1f;
    if(EffectsPreset==3) return .75f;
    return EffectsPreset==2?3.f:Default;
}

void AArenaRunner::ApplyJumpInput(float Dt,bool Pressed,bool Held)
{
    auto* Move=GetCharacterMovement();
    JumpQueue=FMath::Max(0.f,JumpQueue-Dt);
    if(Pressed) JumpQueue=.12f;
    if((Held || JumpQueue>0) && Move->IsMovingOnGround()){
        JumpQueue=0;
        Jump();
    }else if(Pressed && JumpMaxCount==2 && Move->IsFalling() && JumpCurrentCount<JumpMaxCount){
        JumpQueue=0;
        Jump();
    }else StopJumping();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaOffhandGrappleTest,"ModArena.Gameplay.OffhandGrapple",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaOffhandGrappleTest::RunTest(const FString&)
{
    TestEqual(TEXT("OffhandGrapple bit is 16"),int32(FArenaRules::OffhandGrapple),16);
    bool Reached=false;
    const FVector Pulled=AArenaRunner::ComputeGrappleVelocity(FVector::ZeroVector,FVector::ZeroVector,FVector(1000,0,500),0.05f,Reached);
    TestFalse(TEXT("Not yet reached at 1118 cm"),Reached);
    TestTrue(TEXT("Pull accelerates strongly toward anchor"),Pulled.X>400. && Pulled.Z>200.);

    const FVector Braked=AArenaRunner::ComputeGrappleVelocity(FVector(800,0,400),FVector(960,0,480),FVector(1000,0,500),0.05f,Reached);
    TestTrue(TEXT("Close to anchor enters hang/perch state"),Reached);
    TestTrue(TEXT("Hang damps velocity cleanly"),Braked.Size()<500.);
    return !HasAnyErrors();
}

#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGrappleLatchTest,"ModArena.Gear.GrappleLatch",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaGrappleLatchTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    if(!State || !PC || !Hero || !Hero->Eyes) return false;
    World->SetGameState(State);
    World->TimeSeconds=5.;
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Warmup=0;
    State->Winner=-1;
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Hero->Health=100;
    Hero->bReduced=Hero->bStableView=false;
    Hero->EffectsPreset=1;
    auto* Move=Hero->GetCharacterMovement();
    if(!Move) return false;

    // Aim obliquely so a hub aligned to the cable instead of the wall fails.
    const FVector Eye=Hero->Eyes->GetComponentLocation();
    const FVector Contact=Eye+FVector(520.,155.,90.);
    const FVector Normal(-1.,0.,0.),Anchor=Contact+Normal*4.;
    const FVector Aim=(Contact-Eye).GetSafeNormal();
    auto* Wall=NewObject<UBoxComponent>(State);
    Wall->SetBoxExtent(FVector(15.,96.,96.));
    Wall->SetWorldLocation(Contact-Normal*15.);
    Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Wall->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->RegisterComponent();
    auto Show=[&](){ Hero->UpdateGrappleVisual(State); };
    auto Clear=[&](){ return !Hero->bGrappling && !Hero->GrappleAnchorNode &&
        !Hero->GrappleBeam && Hero->GrappleShoes.IsEmpty(); };
    auto Fire=[&](const FVector& Dir){
        Hero->ServerSetGrapple(true,FVector_NetQuantize10(Eye),FVector_NetQuantizeNormal(Dir),false);
        Show();
    };
    auto Release=[&](bool Vault){
        Hero->ServerSetGrapple(false,FVector_NetQuantize10(Eye),FVector_NetQuantizeNormal(Aim),Vault);
        Show();
    };
    State->Rules.Switches=0;
    Fire(Aim);
    TestTrue(TEXT("Switch off suppresses a valid wall latch"),Clear());
    State->Rules.Switches=FArenaRules::OffhandGrapple;
    Fire(-Aim);
    TestTrue(TEXT("Miss creates no traversal rig"),Clear());
    Fire(Aim);
    auto Mesh=[](UStaticMeshComponent* Part,const TCHAR* Name){
        return IsValid(Part) && Part->IsRegistered() && Part->IsVisible() && !Part->bHiddenInGame &&
            !Part->IsCollisionEnabled() && Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName()==FName(Name);
    };
    auto* Hub=Hero->GrappleAnchorNode.Get();
    auto* Cable=Cast<UInstancedStaticMeshComponent>(Hero->GrappleBeam.Get());
    if(!TestTrue(TEXT("Authority stores surface normal and movement target independently"),
        Hero->bGrappling && FVector(Hero->GrappleAnchor).Equals(Anchor,.15) &&
        FVector(Hero->GrappleNormal).Equals(Normal,.001))) return false;
    if(!TestTrue(TEXT("Real grapple hub and instanced cable"),
        Mesh(Hub,TEXT("SM_Grapple158")) && Mesh(Cable,TEXT("SM_Grapple158_Cable")) &&
        Hero->GrappleShoes.Num()==3)) return false;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Parts;
    Parts.Add(Hub);
    Parts.Add(Cable);
    for(auto* Part:{Hero->GrappleShoes[0].Get(),Hero->GrappleShoes[1].Get(),Hero->GrappleShoes[2].Get()}){
        if(!TestTrue(TEXT("Three independent ceramic shoes"),Mesh(Part,TEXT("SM_Grapple158_Shoe")) &&
            !Parts.ContainsByPredicate([Part](const auto& Ref){return Ref.Get()==Part;}))) return false;
        Parts.Add(Part);
    }
    const auto Before=Parts[2]->GetComponentQuat();
    Move->Velocity=FVector::ZeroVector;
    Hero->UpdateGrapple(State,.05f);
    const auto Pull=(Anchor-Hero->GetActorLocation()).GetSafeNormal()*888.;
    TestTrue(TEXT("Authoritative pull uses the stored target and light gravity"),
        Move->Velocity.Equals(Pull,.5) && FMath::IsNearlyEqual(Move->GravityScale,.08f));
    World->TimeSeconds+=.16;
    Show();
    if(!TestTrue(TEXT("Update reuses all five registered parts"),
        Hero->GrappleAnchorNode==Hub && Hero->GrappleBeam==Cable && Hero->GrappleShoes.Num()==3 &&
        !Parts.ContainsByPredicate([](const auto& Ref){return !Ref.IsValid() || !Ref->IsVisible();}))) return false;
    TestTrue(TEXT("Hub seats on actual wall with socket facing away"),
        Hub->GetComponentLocation().Equals(Anchor,.15) && Hub->GetForwardVector().Equals(Normal,.001) &&
        Hub->GetComponentTransform().TransformPosition(FVector(-4,0,0)).Equals(Contact,.15));
    TestTrue(TEXT("Latch unfolds the shoes"),Before.AngularDistance(Parts[2]->GetComponentQuat())>.7);
    for(int32 I=0;I<3;++I){
        const auto Shoe=Parts[I+2]->GetComponentTransform();
        const FVector Pivot=Shoe.GetLocation()-Anchor+Normal;
        const FVector Neighbor=Parts[2+(I+1)%3]->GetComponentLocation()-Anchor+Normal;
        TestTrue(TEXT("Open shoes at radius 5.2, spaced 120 degrees, touch the plane"),
            FMath::IsNearlyEqual(Pivot.Size(),5.2,.15) &&
            FMath::IsNearlyEqual(FVector::DotProduct(Pivot.GetSafeNormal(),Neighbor.GetSafeNormal()),-.5,.02) &&
            Shoe.GetUnitAxis(EAxis::X).Equals(Normal,.001) &&
            FMath::Abs(FVector::DotProduct(Shoe.TransformPosition(FVector(-3,0,0))-Contact,Normal))<.15);
    }
    const FVector Start=Eye+Hero->Eyes->GetComponentRotation().RotateVector(FVector(6,-24,-22));
    const FVector Socket=Anchor+Normal*4.10;
    const int32 Count=FMath::RoundToInt((Socket-Start).Size()/100.);
    if(!TestEqual(TEXT("One braid per metre of visible cable"),Cable->GetInstanceCount(),Count)) return false;
    FVector Last=Start;
    for(int32 I=0;I<Cable->GetInstanceCount();++I){
        FTransform Segment;
        if(!Cable->GetInstanceTransform(I,Segment,true)) return false;
        TestTrue(TEXT("Consecutive braids meet"),Segment.TransformPosition(FVector(-50,0,0)).Equals(Last,.15));
        Last=Segment.TransformPosition(FVector(50,0,0));
    }
    TestTrue(TEXT("Instanced braid ends inside the actual socket"),Last.Equals(Socket,.15));
    Move->PendingLaunchVelocity=FVector::ZeroVector;
    const FVector BeforeVault=Hero->GetVelocity();
    Release(true);
    TestTrue(TEXT("One release adds a single upward vault"),
        Move->PendingLaunchVelocity.Equals(BeforeVault+FVector(0,0,420),.01));
    TestTrue(TEXT("Release immediately hides the cable"),!Hero->bGrappling && Cable && !Cable->IsVisible());
    World->TimeSeconds+=.045;
    Show();
    TestTrue(TEXT("Shoes fold back before retirement"),Hub->IsVisible() &&
        Parts[2]->GetForwardVector().Dot(Normal)<.9);
    World->TimeSeconds+=.055;
    Show();
    TestTrue(TEXT("Release retires all registered parts"),Clear() &&
        !Parts.ContainsByPredicate([](const auto& Ref){return Ref.IsValid() && Ref->IsRegistered();}));
    Move->PendingLaunchVelocity=FVector::ZeroVector;
    Release(true);
    TestTrue(TEXT("Repeated release cannot vault again"),Clear() && Move->PendingLaunchVelocity.IsZero());
    Hero->bReduced=true;
    Fire(Aim);
    TestTrue(TEXT("Reduced reattachment opens without motion"),Hero->bGrappling && Hero->GrappleShoes.Num()==3 &&
        Hero->GrappleShoes[0] && Hero->GrappleShoes[0]->GetForwardVector().Equals(Normal,.001));
    Fire(-Aim);
    TestTrue(TEXT("Retarget miss clears old visuals"),Clear());
    Hero->bLocalGrappleWanted=true;
    Hero->GrappleRequest=7;
    Fire(Aim);
    Hero->ClientGrappleReply(6,false,FVector_NetQuantize10(Eye),FVector_NetQuantizeNormal(Aim));
    TestTrue(TEXT("Stale rejection cannot cancel the current prediction"),Hero->bGrappling);
    Hero->ClientGrappleReply(7,false,FVector_NetQuantize10(Eye),FVector_NetQuantizeNormal(Aim));
    TestTrue(TEXT("Unchanged server miss still removes a predicted latch"),Clear() && !Hero->bGrappling);
    Fire(Aim);
    Hero->Health=0;
    Hero->UpdateGrapple(State,.016f);
    Show();
    TestTrue(TEXT("Death removes every part and cancels pull"),Clear());
    return !HasAnyErrors();
}
#endif
