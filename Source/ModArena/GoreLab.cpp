#include "GoreLab.h"
#include "ArenaOpponent.h"
#include "ArenaAnimInstance.h"
#include "Core/ArenaRules.h"
#include "LabSound.h"
#include "LabRigProfile.h"
#include "ProceduralMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "UnrealClient.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/ConstructorHelpers.h"

namespace {
const FLinearColor Blood(.33f,.003f,.009f), Clot(.085f,.001f,.004f);

}

// Keep the current pose of one branch. Collapse the other vertices at the cut.
void ULabFragment::Capture(USkeletalMeshComponent* Source, FName Joint)
{
    SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
    ArenaOpponent::SnapshotMaterials(this,Source);
    SetWorldTransform(Source->GetComponentTransform());
    SetComponentSpaceTransformsDoubleBuffering(false);
    SetComponentTickEnabled(false);
    auto& Pose = GetEditableComponentSpaceTransforms();
    Pose = Source->GetComponentSpaceTransforms();
    const FTransform Closed(FQuat::Identity, Pose[GetBoneIndex(Joint)].GetLocation(), FVector::ZeroVector);
    for(int32 i=0;i<Pose.Num();++i){
        const FName Name = GetBoneName(i);
        if(Name!=Joint && !BoneIsChildOf(Name,Joint)) Pose[i]=Closed;
    }
    MarkRenderDynamicDataDirty();
    UpdateBounds();
}

AGoreLab::AGoreLab()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    DefaultPawnClass=nullptr;
    HUDClass=ALabHUD::StaticClass();
}

AImpactRig::AImpactRig()
{
    PrimaryActorTick.bCanEverTick=true;
    Ball=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere")).Object;
    Box=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube")).Object;
    Paint=ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Engine/BasicShapes/BasicShapeMaterial")).Object;
    Models.Add(ConstructorHelpers::FObjectFinder<USkeletalMesh>(RelayRig::Primary).Object);
    Models.Add(ConstructorHelpers::FObjectFinder<USkeletalMesh>(RelayRig::Alternate).Object);
    for(const auto& Clip:RelayRig::Clips)
        Clips.Add(ConstructorHelpers::FObjectFinder<UAnimSequence>(Clip.Path).Object);
    Idle=Clips[0];
}

UStaticMeshComponent* AImpactRig::Shape(FVector At,FVector Size,FLinearColor Color,bool Permanent)
{
    auto* C=NewObject<UStaticMeshComponent>(this);
    C->SetStaticMesh(Permanent ? Box : Ball);
    C->SetCollisionEnabled(Permanent ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    C->SetWorldLocation(At);
    C->SetWorldScale3D(Size/100.);
    auto* Mat=UMaterialInstanceDynamic::Create(Paint,this);
    Mat->SetVectorParameterValue(TEXT("Color"),Color);
    C->SetMaterial(0,Mat);
    C->RegisterComponent();
    if(!Permanent) Effects.Add(C);
    return C;
}

void AGoreLab::BeginPlay()
{
    Super::BeginPlay();
    SetActorHiddenInGame(false);
    Rig=GetWorld()->SpawnActor<AImpactRig>();
    PC=GetWorld()->GetFirstPlayerController();
    if(!PC) return;
    PC->bAutoManageActiveCameraTarget=false;
    auto* Cam=GetWorld()->SpawnActor<ACameraActor>(FVector(-410,0,130),FRotator(-5,0,0));
    Cam->GetCameraComponent()->SetFieldOfView(60);
    Cam->GetCameraComponent()->bConstrainAspectRatio=false;
    Cam->GetCameraComponent()->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
    Cam->GetCameraComponent()->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
    Cam->GetCameraComponent()->PostProcessSettings.AutoExposureMinBrightness=0;
    Cam->GetCameraComponent()->PostProcessSettings.AutoExposureMaxBrightness=0;
    PC->SetViewTarget(Cam);
    PC->bShowMouseCursor=true;
    PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    Rig->Shape({0,0,-6},{1400,1500,12},{.16f,.19f,.23f},true);
    Rig->Shape({195,0,220},{10,1500,500},{.044f,.065f,.09f},true);
    for(int i=-8;i<=8;i++)
        Rig->Shape({189.,i*50.,175},{.5,.65,350},{.13f,.18f,.22f},true);
    for(int i=1;i<=7;i++)
        Rig->Shape({189.,0,i*50.},{.5,1000,.65},{.13f,.18f,.22f},true);
    for(int i=0;i<3;i++){
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(i==0?FVector(-175,-105,235):i==1?FVector(-120,160,135):FVector(95,30,225));
        L->SetLightColor(i==0?FLinearColor(1,.87f,.76f):FLinearColor(.48f,.75f,1));
        L->SetIntensity(i==0?4200:(i==1?1900:1750));
        L->SetAttenuationRadius(650);
        L->SetCastShadows(i==0);
        L->RegisterComponent();
    }
    Preview=FParse::Param(FCommandLine::Get(),TEXT("LabPreview"));
    if(Preview){
        PC->bShowMouseCursor=false;
        auto& Post=Cam->GetCameraComponent()->PostProcessSettings;
        Post.bOverride_MotionBlurAmount=true;
        Post.MotionBlurAmount=0;
    }
    Survey=FParse::Param(FCommandLine::Get(),TEXT("LabSurvey"));
    Testing=Survey || FParse::Param(FCommandLine::Get(),TEXT("LabTest"));
    // The generated profile is optional. Keep template-only installs playable.
    const bool RequestCourier=FParse::Param(FCommandLine::Get(),TEXT("Courier"));
    for(const TCHAR* Package:{TEXT("/Game/Rigs/Courier/SK_Courier_Distance"),RelayRig::CourierPackage}){
        if(!FPackageName::DoesPackageExist(Package)) continue;
        auto* Model=LoadObject<USkeletalMesh>(nullptr,Package);
        if(Model && Model->GetSkeleton()==Rig->Models[0]->GetSkeleton() && Model->GetPhysicsAsset()){
            Rig->Models.Add(Model);
            UE_LOG(LogTemp,Display,TEXT("COURIER mesh=%s levels=%d"),*Model->GetName(),Model->GetLODNum());
            break;
        }
    }
    if(RequestCourier && Rig->Models.Num()==3){
        Rig->Model=2;
        if(Preview) UE_LOG(LogTemp,Display,TEXT("PREVIEW courier"));
    }else if(RequestCourier && Preview){
        UE_LOG(LogTemp,Error,TEXT("PREVIEW courier unavailable"));
    }
    Rig->LabMode=true;
    const bool StressRun=FParse::Param(FCommandLine::Get(),TEXT("LabStress"));
    Rig->bLocomotionLab=!Preview && !Testing && !StressRun;
    Rig->bLegacyImpulse=FParse::Param(FCommandLine::Get(),TEXT("NoArenaReactions"));
    Rig->Intensity=3.f;
    Rig->Rebuild();
    if(StressRun) StartLabStress();
#if !UE_BUILD_SHIPPING
    if(Rig->bLocomotionLab && FParse::Param(FCommandLine::Get(),TEXT("ReactionReplay"))) StartReactionReplay();
#endif
}

void AImpactRig::Rebuild()
{
    ReleaseFallControl();
    Shards.Reset(); Glass.Reset(); WaveBody=WavePane=false; WaveRadius=0; Sparks.Reset(); Flare.Reset();
    ReactionBone=NAME_None;
    ReactionTime=MarkerTime=RingTime=0;
    Health=100; Embedded=LooseHits=0; Blasted=false;
    Timber.Reset(); Cover.Reset(); BrokenPlanks=0;
    Flying.Reset(); Cases.Reset(); CaseContacts=LimbContacts=0;
    LimbBloodHits=GibBloodHits=0;
    Leaks.Reset();
    ResetSurfaces();
    ResetSoftPieces();
    bEliminationPresented=false;
    bIntactFall=false;
    FallStartedAt=0.;
    RemainsHits=0;
    FallSource.Reset();
    if(WoundedPose) WoundedPose->DestroyComponent();
    WoundedPose=nullptr;
    VisibleCuts=0;
    Sleeves.Reset();
    LastSocket.Reset();
    for(auto& C:Effects) if(IsValid(C)) C->DestroyComponent();
    Effects.Reset();
    if(Body) Body->DestroyComponent();
    Body=NewObject<USkeletalMeshComponent>(this);
    Body->SetSkeletalMesh(Models[Model]);
    Body->SetWorldLocation(Origin);
    Body->SetWorldRotation(FRotator(0,90,0));
    Body->SetCollisionProfileName(TEXT("Ragdoll"));
    if(LabMode) Body->SetCollisionObjectType(ECC_Pawn);
    Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->RegisterComponent();
    SetMotion(0);
    if(bRelay) BuildGauntlets();
    Removed.Reset();
    Fallen=false;
    Hits=0;
    if(LabMode) BuildGlass();
    if(LabMode && bCases) BuildCases();
    if(LabMode && bTimber) BuildTimber();
    UE_LOG(LogTemp,Display,TEXT("LAB ready %s bones=%d physics=%s idle=%s"),*GetNameSafe(Models[Model]),Body->GetNumBones(),*GetNameSafe(Body->GetPhysicsAsset()),*GetNameSafe(Idle));
}

FName AImpactRig::SelectJoint(FName Bone) const
{
    if(!Body || Bone.IsNone() || Body->GetBoneIndex(Bone)==INDEX_NONE) return NAME_None;
    for(FName Gone:Removed) if(Bone==Gone || Body->BoneIsChildOf(Bone,Gone)) return NAME_None;
    for(FName B=Bone;!B.IsNone();B=Body->GetParentBone(B))
        for(FName Joint:RelayRig::Regions) if(Joint==B) return Joint;
    return NAME_None;
}

void AImpactRig::Strike(FName Bone,FVector At,bool Cut,FVector Direction)
{
    if(Direction.IsNearlyZero()) Direction=LabMode?-FVector::ForwardVector:FVector::ForwardVector;
    const uint32 Next=LastSequence+1;
    PresentImpact({Bone,At,Direction,Intensity,Next*2654435761u,Next,Cut});
}

bool AImpactRig::PresentImpact(const FArenaImpact& Event)
{
    if(!Event.Sequence || Event.Sequence<=LastSequence || !Body ||
        Event.Position.ContainsNaN() || Event.Direction.ContainsNaN() || !FMath::IsFinite(Event.Intensity)) return false;
    const FName Bone=Event.Region;
    const bool Cut=Event.Cut;
    FVector At=Event.Position;
    if(Hits>=32 && (!Blasted || !Cut || Removed.Num()>=5)){Status=TEXT("PRESS R TO RESET"); return false;}
    if(Bone.IsNone() || Body->GetBoneIndex(Bone)<0) return false;
    for(FName Gone:Removed) if(Bone==Gone || Body->BoneIsChildOf(Bone,Gone)) return false;
    LastSequence=Event.Sequence;
    ImpactRandom.Initialize(int32(Event.Seed));
    const float Amount=FMath::Clamp(Event.Intensity,0.f,3.f);
    FName Joint=SelectJoint(Bone);
    const bool Sever=Cut && !Joint.IsNone();
    const FVector TracedContact=At;
    ++Hits;
    Status=FString::Printf(TEXT("%s   /   %s"),Sever?TEXT("SEVER"):TEXT("IMPACT"),*Bone.ToString().ToUpper());
    if(Sever){
        if(auto* Pose=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance())) Pose->ClearReactions();
        At=Body->GetBoneLocation(Joint);
        auto* Part=NewObject<ULabFragment>(this);
        Part->RegisterComponent();
        // On supported forearms only the glove comes from the mannequin.
        // The authored shell and any attached marks transfer before the bone hides.
        auto* Sleeve=Sleeves.FindRef(Joint).Get();
        auto* Coupling=Sleeve?BuildCoupling(Joint,true):nullptr;
        const FName Wrist=Joint=="lowerarm_l"?FName("hand_l"):FName("hand_r");
        Part->Capture(Body,Coupling?Wrist:Joint);
        Effects.Add(Part);
        const float Side=At.Y>=Body->GetComponentLocation().Y?1.f:-1.f;
        Flying.Add({Part,FVector(25,Side*145,170),At-Part->GetComponentLocation(),9});
        // Use the furthest joint in this branch to fit the collision capsule.
        FVector Axis=FVector::ZeroVector;
        for(int32 i=0;i<Body->GetNumBones();i++){
            FName Child=Body->GetBoneName(i);
            if(!Body->BoneIsChildOf(Child,Joint)) continue;
            FVector Offset=Body->GetBoneLocation(Child)-At;
            if(Offset.SizeSquared()>Axis.SizeSquared()) Axis=Offset;
        }
        if(Coupling){
            LastSocket=Coupling;
            const FVector Reach=Body->GetBoneLocation(Wrist)-At;
            Axis=Reach+Reach.GetSafeNormal()*7;
            Flying.Last().Radius=7.5f;
            Flying.Last().Authored=true;
        }
        if(Axis.Size()>10){
            Flying.Last().LongAxis=Axis.GetSafeNormal();
            Flying.Last().Length=Axis.Size();
        }
        // Preserve decals and embedded shards on the detached side of the cut.
        for(auto& Item:Effects){
            if(!IsValid(Item) || Item->GetAttachParent()!=Body) continue;
            FName Socket=Item->GetAttachSocketName();
            if(Socket==Joint || Body->BoneIsChildOf(Socket,Joint))
                Item->AttachToComponent(Part,FAttachmentTransformRules::KeepWorldTransform);
        }
        Removed.Add(Joint);
        Body->HideBoneByName(Joint,PBO_Term);
        const float Size=Joint.ToString().StartsWith(TEXT("thigh"))?17.f:11.f;
        const bool DoubleBone=Joint==TEXT("lowerarm_l") || Joint==TEXT("lowerarm_r") || Joint==TEXT("calf_l") || Joint==TEXT("calf_r");
        const FVector CutAxis=!Axis.IsNearlyZero()?Axis.GetSafeNormal():FVector::UpVector;
        USceneComponent* Cap=Coupling;
        if(!Coupling){
            Cap=CreateStumpCap(At,CutAxis,Size,DoubleBone,Event.Seed,false);
            Cap->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Body->GetParentBone(Joint));
            auto* End=CreateStumpCap(At,-CutAxis,Size*.92f,DoubleBone,Event.Seed^0x51u,true);
            End->AttachToComponent(Part,FAttachmentTransformRules::KeepWorldTransform);
        }
        Leaks.Add({Cap,nullptr,0,.1f,42.f*FMath::Sqrt(Amount)});
        if(LabMode && Amount>0) ExtraFragments(At,Cap,Event.Seed,Blasted?3:5);
        if(!Fallen && (Joint=="head" || Joint.ToString().StartsWith(TEXT("thigh")) || Joint.ToString().StartsWith(TEXT("calf")))){
            Body->SetSimulatePhysics(true);
            Body->AddImpulse(FVector(85,Side*40,0),TEXT("pelvis"),true);
            Fallen=true;
        }
        SimulatePart(Flying.Last());
        if(LabMode && !Blasted) Gibs(At,3);
    }else if(Effects.Num()<CosmeticLimit){
        auto* Mark=CreateWoundMark(At,Event.Direction.GetSafeNormal(),Event.Seed);
        Mark->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Bone);
    }
    Spray(TracedContact,Event.Direction.GetSafeNormal(),FMath::RoundToInt(Amount*(Sever?25:10)),Amount);
    OnImpact(Bone,TracedContact,Sever);
    UE_LOG(LogTemp,Display,TEXT("LAB %s removed=%d hits=%d"),*Status,Removed.Num(),Hits);
    return true;
}

void AImpactRig::Advance(float Delta)
{
    if(FallControl) AdvanceFallControl();
    if(WoundedPose && Body) WoundedPose->Follow(Body,VisibleCuts);
    // A live arena wound owns detached cosmetics only. It must never use a
    // contestant's actual skeletal mesh as a laboratory physics body.
    if(!Body && (LabMode || (Flying.IsEmpty() && Drops.IsEmpty()))){
        if(Blasted) AnimateLab(Delta); else TickGlass(Delta);
        return;
    }
    if(LabMode) AnimateLab(Delta);
    else AdvanceSoftPieces(Delta);
    AdvanceDrops(Delta);
    for(int32 i=Flying.Num()-1;i>=0;--i){
        auto& M=Flying[i];
        auto* C=M.Part.Get();
        if(!C){ Flying.RemoveAtSwap(i); continue; }
        auto* Rigid=M.Rigid.Get();
        if(!Rigid){ Flying.RemoveAtSwap(i); continue; }
        M.Age+=Delta;
        // Save the incoming velocity. Chaos reports contacts after applying
        // its collision impulse, when the body may already be rebounding.
        if(!LabMode && !M.bBloodMarked) M.Velocity=Rigid->GetPhysicsLinearVelocity();
        // Arena cosmetics never collide with players or influence movement.
        if(LabMode && M.Age>=.16f && M.Age-Delta<.16f)
            Rigid->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        if(Rigid->GetComponentLocation().Z<Origin.Z-3500){
            C->SetVisibility(false,true);
            Rigid->DestroyComponent();
            Flying.RemoveAtSwap(i);
        }
    }
}

void AImpactRig::Collapse(FVector Impulse)
{
    if(auto* Pose=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance())) Pose->ClearReactions();
    if(!Fallen) Body->SetSimulatePhysics(true);
    Fallen=true;
    Body->AddImpulse(Impulse,TEXT("pelvis"),true);
}

void AImpactRig::Tick(float Delta)
{
    Super::Tick(Delta);
    Advance(Delta);
}


void AImpactRig::Hurt(int32 Amount)
{
    Health=FMath::Max(0,Health-Amount);
    if(!Health && !Fallen) Collapse({43,0,17});
}

void AImpactRig::EndReaction()
{
    if(!ReactionBone.IsNone() && !Fallen){
        Body->SetAllBodiesBelowPhysicsBlendWeight(ReactionBone,0.f);
        Body->SetAllBodiesBelowSimulatePhysics(ReactionBone,false);
    }
    ReactionBone=NAME_None;
    ReactionTime=0;
}

void AImpactRig::AnimateLab(float Dt)
{
    MarkerTime=FMath::Max(0.f,MarkerTime-Dt);
    RingTime=FMath::Max(0.f,RingTime-Dt);
    if(Flare.IsValid()){
        float Bright=FMath::Max(0.f,(RingTime-.20f)/.35f);
        Flare->SetIntensity(15000*WaveStrength*Bright*Bright);
        if(Bright<=0){ Flare->DestroyComponent(); Flare.Reset(); }
    }
    for(int i=Sparks.Num()-1;i>=0;--i){
        auto& S=Sparks[i];
        const float Age=.55f-RingTime;
        if(!S.Mesh.IsValid() || Age>=S.Lifetime){
            if(S.Mesh.IsValid()) S.Mesh->DestroyComponent();
            Sparks.RemoveAtSwap(i);
            continue;
        }
        const FVector P=BlastCenter+S.Velocity*Age-FVector(0,0,210*Age*Age);
        S.Mesh->SetWorldLocation(P);
        float Size=(1-Age/S.Lifetime);
        S.Mesh->SetWorldScale3D(FVector(.019,.019,.17)*Size);
    }
    if(ReactionTime>0){
        ReactionTime-=Dt;
        if(ReactionTime<=0 || Fallen) EndReaction();
        else Body->SetAllBodiesBelowPhysicsBlendWeight(ReactionBone,.8f*FMath::Min(1.f,ReactionTime/.21f));
    }
    Wave(Dt);
    TickGlass(Dt);
    AdvanceSoftPieces(Dt);
}

void AImpactRig::Gibs(FVector At,int32 Count,float Scale)
{
    // Spread the initial volumes over a sphere to avoid explosive overlap correction.
    const double Spread=(Count>6?16.:10.)*Scale;
    for(int i=0;i<Count && Effects.Num()+2<=(Blasted?MaxEffects:CosmeticLimit);++i){
        const double D=ImpactRandom.FRandRange(3.f,8.f)*Scale;
        const double Z=1.-(2.*i+1.)/Count;
        const double R=FMath::Sqrt(1.-Z*Z);
        const FVector Dir(R*FMath::Cos(i*2.399963),R*FMath::Sin(i*2.399963),Z);
        FVector Spawn=At+Dir*Spread;
        Spawn.Z=FMath::Max(Spawn.Z,D*.6);
        auto* Piece=CreateGibChunk(Spawn,D,i%4,uint32(ImpactRandom.GetUnsignedInt()));
        const FVector Kick=Dir*ImpactRandom.FRandRange(120.f,250.f)*Scale+FVector(0,0,170*Scale);
        Flying.Add({Piece,Kick,FVector::ZeroVector,float(D*.6)});
        SimulatePart(Flying.Last());
    }
}

void AImpactRig::Blast()
{
    if(Body) BlastAt(Body->GetBoneLocation(TEXT("spine_03")));
}

void AImpactRig::BlastAt(FVector Center)
{
    if((!Body && !Glass.IsValid()) || RingTime>0) return;
    ActiveSize=WaveSize;
    WaveRange=ActiveSize==1?195:ActiveSize==2?360:580;
    WaveStrength=ActiveSize==1?.83f:ActiveSize==2?1.17f:1.58f;
    CutLimit=ActiveSize==1?1:ActiveSize==2?2:5;
    WaveRadius=0; WavePane=WaveBody=false;
    for(auto& M:Flying) M.WaveHit=false;
    for(auto& Item:Cases) Item.WaveHit=false;
    for(auto& S:Shards) S.WaveHit=false;
    Effects.RemoveAll([](const auto& C){return !IsValid(C.Get());});
    if(Effects.Num()>MaxEffects-44){ Status=TEXT("PRESS R TO RESET"); return; }
    PlayLabSound(GetWorld(),ELabSound::Blast);
    Blasted=true;
    if(Body) if(auto* Pose=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance())) Pose->ClearReactions();
    EndReaction();
    BlastCenter=Center;
    CaptureCover();
    RingTime=.55f;

    auto* Flash=NewObject<UPointLightComponent>(this);
    Flash->SetMobility(EComponentMobility::Movable);
    Flash->SetWorldLocation(BlastCenter-FVector(34,0,0));
    Flash->SetLightColor(FLinearColor(1,.19f,.037f));
    Flash->SetIntensity(15000*WaveStrength);
    Flash->SetAttenuationRadius(485);
    Flash->SetSourceRadius(37);
    Flash->SetCastShadows(false);
    Flash->RegisterComponent();
    Flare=Flash; Effects.Add(Flash);
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Foundry/M_Alloy.M_Alloy"));
    auto* Fire=Glow?UMaterialInstanceDynamic::Create(Glow,this):nullptr;
    if(Fire){
        Fire->SetVectorParameterValue(TEXT("Tint"),FLinearColor(1,.31f,.04f));
        Fire->SetScalarParameterValue(TEXT("Glow"),13);
    }
    FRandomStream Burst(1704);
    for(int i=0;i<30 && Effects.Num()<MaxEffects;++i){
        const FVector Dir=Burst.VRand();
        auto* C=Shape(BlastCenter,{2,2,18},{1,.28f,.07f});
        C->SetWorldRotation(FQuat::FindBetweenNormals(FVector::UpVector,Dir));
        C->SetCastShadow(false);
        if(Fire) C->SetMaterial(0,Fire);
        Sparks.Add({C,Dir*Burst.FRandRange(147.f,302.f)*WaveStrength,float(Burst.FRandRange(.28f,.51f))});
    }
    Status=TEXT("SHOCKWAVE");
}

int32 AImpactRig::LooseCount() const
{
    int32 Count=0;
    for(const auto& M:Flying) if(M.Part.IsValid()) ++Count;
    return Count;
}

bool AImpactRig::HitLoose(FVector Start,FVector End,bool Break)
{
    int32 Pick=INDEX_NONE;
    double Best=FVector::DistSquared(Start,End);
    FVector At{};
    for(int i=0;i<Flying.Num();++i){
        const auto& M=Flying[i];
        if(!M.Part.IsValid()) continue;
        const FVector A=M.JointPosition();
        const FVector Axis=M.Rigid.IsValid()?M.Rigid->GetUpVector():M.LongAxis;
        FVector OnRay,OnPart;
        FMath::SegmentDistToSegmentSafe(Start,End,A,A+Axis*M.Length,OnRay,OnPart);
        if(FVector::DistSquared(OnRay,OnPart)>FMath::Square(M.Radius+2.f)) continue;
        const double Range=FVector::DistSquared(Start,OnRay);
        if(Range<Best){ Best=Range; Pick=i; At=OnPart; }
    }
    if(Pick==INDEX_NONE) return false;
    auto& M=Flying[Pick];
    ++LooseHits; MarkerTime=.25f; Contact=At;
    if(Break){
        const bool Large=M.Length>0 || Cast<ULabFragment>(M.Part.Get())!=nullptr;
        M.Part->SetVisibility(false,true);
        if(M.Rigid.IsValid()) M.Rigid->DestroyComponent();
        Flying.RemoveAtSwap(Pick);
        Gibs(At,Large?6:0);
        ExtraFragments(At,nullptr,LastSequence+uint32(LooseHits)*17u,Large?6:2);
        Spray(At,(Start-End).GetSafeNormal(),12);
        Status=TEXT("FRAGMENT   /   BREAK");
    }else{
        M.Launch((End-Start).GetSafeNormal()*147+FVector(0,FMath::FRandRange(-121.f,121.f),262),FVector(3,6,1));
        Status=TEXT("FRAGMENT   /   KICK");
    }
    return true;
}

void AImpactRig::ImpactAt(const FHitResult& Hit,bool Cut,FVector Travel,float Strength,bool Planted,bool Finish)
{
    if(!Body || Hit.ImpactPoint.ContainsNaN() || Hit.ImpactNormal.ContainsNaN() ||
       Travel.ContainsNaN() || !FMath::IsFinite(Strength)) return;
    Strength=FMath::Clamp(Strength,0.f,1.f);
    if(!Travel.Normalize()) Travel=-Hit.ImpactNormal.GetSafeNormal();
    const int32 Previous=Hits;
    EndReaction();
    Strike(Hit.BoneName,Hit.ImpactPoint,Cut,Hit.ImpactNormal);
    if(Hits==Previous) return;
    if(Fallen && Cut) ReleaseFallControlForBranch(Hit.BoneName);
    PlayLabSound(GetWorld(),ELabSound::Impact);
    Contact=Hit.ImpactPoint; MarkerTime=.29f;
    if(!Fallen && LabMode && bLocomotionLab && !bLegacyImpulse && !Cut && Removed.IsEmpty() &&
        (Health<=9 || Finish)){
        FArenaWounds Final;
        int32 Progress=0;
        Final.Contact(nullptr,Hit,FMath::RoundToInt(Strength*80),false,false,
            float(GetWorld()->GetTimeSeconds()),Progress,false,Body,0);
        Final.Fatal.Velocity=LabVelocity;
        Final.Fatal.Airborne=MotionIndex>=4;
        FallIntact(Travel,Final.Region,0,0,0.,&Final.Fatal);
        if(Fallen){
            Health=0;
            Status=TEXT("PHYSICAL FALL   /   R RESET");
            return;
        }
    }
    Hurt(Cut?25:9);
    if(Fallen){
        if(Body->IsSimulatingPhysics(Hit.BoneName))
            Body->AddImpulseAtLocation(-Hit.ImpactNormal*4100,Contact,Hit.BoneName);
        return;
    }
    if(Cut) return;
    if(!bLegacyImpulse){
        if(auto* Pose=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance())){
            if(Removed.IsEmpty() && RingTime<=0.f)
                Pose->ReactToHit(Hit.BoneName,Contact,Travel,Strength,true,Planted);
            return;
        }
    }
    const FName Joint=SelectJoint(Hit.BoneName);
    ReactionBone=Joint.IsNone()?FName("spine_03"):Joint;
    Body->SetAllBodiesBelowSimulatePhysics(ReactionBone,true);
    Body->SetAllBodiesBelowPhysicsBlendWeight(ReactionBone,.8f);
    Body->AddImpulseToAllBodiesBelow(-Hit.ImpactNormal*135,ReactionBone,true);
    ReactionTime=.32f;
}

void AGoreLab::Tick(float Delta)
{
    Super::Tick(Delta);
    if(!PC || !Rig || !Rig->Body) return;
    if(Stress){ TickLabStress(); return; }
#if !UE_BUILD_SHIPPING
    if(ReactionReplay){ TickReactionReplay(Delta); return; }
#endif
    if(Preview){ CapturePreview(); return; }
    const bool ReturnProbe=FParse::Param(FCommandLine::Get(),TEXT("MenuTest")) && GetWorld()->GetTimeSeconds()>.5f;
    const bool Desktop=!UGameplayStatics::ParseOption(OptionsString,TEXT("Front")).IsEmpty();
    if(ReturnProbe || PC->WasInputKeyJustPressed(EKeys::F1) || (Desktop && PC->WasInputKeyJustPressed(EKeys::Escape))){
        if(ReturnProbe) UE_LOG(LogTemp,Display,TEXT("MENU lab visited"));
        UGameplayStatics::SetGlobalTimeDilation(this,1.f);
        const bool Surge=UGameplayStatics::ParseOption(OptionsString,TEXT("Profile")).Equals(TEXT("Surge"),ESearchCase::IgnoreCase);
        FString Options=Surge?TEXT("game=/Script/ModArena.SurgeMode"):TEXT("game=/Script/ModArena.ArenaMode");
        for(const TCHAR* Name:{TEXT("Arena"),TEXT("Profile"),TEXT("Practice")}){
            const FString Value=UGameplayStatics::ParseOption(OptionsString,Name);
            if(!Value.IsEmpty()) Options+=FString::Printf(TEXT("?%s=%s"),Name,*Value);
        }
        if(Desktop) Options=TEXT("game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup");
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,Options);
        return;
    }
    if(Testing){
        Clock+=Delta;
        const float Delay=Step%30==29?1.55f:Step%30==25?1.05f:Step%30==9?.16f:(Survey && (Step==0 || Step==5)?1.5f:.45f);
        if(Clock<Delay) return;
        Clock=0;
        const int Phase=Step++%30;
        auto Shot=[&](const TCHAR* Label){
            if(Survey) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Lab_%s.png"),Label),true,false);
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("LabShots")))
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Lab_%d.png"),Step),true,false);
        if(Phase==0){
            Shot(TEXT("Ready"));
            for(const FName Joint:RelayRig::Regions)
                if(Rig->Body->GetBoneIndex(Joint)==INDEX_NONE || Rig->SelectJoint(Joint)!=Joint)
                    UE_LOG(LogTemp,Error,TEXT("LAB joint failed %s"),*Joint.ToString());
            if(Rig->Removed.Num() || Rig->Flying.Num() || Rig->Hits || !Rig->Glass.IsValid() || Rig->Health!=100 || Rig->Embedded || Rig->Effects.Num()>16)
                UE_LOG(LogTemp,Error,TEXT("LAB reset failed"));
            FHitResult Hit;
            bool Found=GetWorld()->LineTraceSingleByChannel(Hit,{-250,0,110},{150,0,110},ECC_Visibility);
            UE_LOG(LogTemp,Display,TEXT("LAB ray %s %s"),*GetNameSafe(Hit.GetComponent()),*Hit.BoneName.ToString());
            if(!Found || Hit.GetComponent()!=Rig->Body || Hit.BoneName.IsNone() || !Rig->Idle) UE_LOG(LogTemp,Error,TEXT("LAB invalid target"));
            Rig->ImpactAt(Hit,false);
            if(Rig->Health!=91 || !Rig->Contact.Equals(Hit.ImpactPoint,.01)) UE_LOG(LogTemp,Error,TEXT("LAB impact precision failed"));
        }else if(Phase==1){
            Rig->Strike("lowerarm_l",Rig->Body->GetBoneLocation("lowerarm_l"),true);
        }else if(Phase==2){
            Rig->Strike("lowerarm_l",Rig->Body->GetBoneLocation("lowerarm_l"),true);
            for(const auto& M:Rig->Flying){
                if(!M.Part.IsValid() || !Cast<ULabFragment>(M.Part.Get())) continue;
                const FVector P=M.JointPosition();
                Rig->HitLoose(P-FVector(50,0,0),P+FVector(50,0,0),false);
                break;
            }
            if(Rig->LooseHits!=1) UE_LOG(LogTemp,Error,TEXT("LAB loose hit failed"));
        }else if(Phase==3){
            FVector Pick;
            bool FoundPiece=false;
            for(const auto& M:Rig->Flying){
                if(!M.Part.IsValid() || !Cast<ULabFragment>(M.Part.Get())) continue;
                Pick=M.JointPosition();
                FoundPiece=true;
                break;
            }
            if(!FoundPiece || !Rig->HitLoose(Pick-FVector(2,0,0),Pick+FVector(2,0,0),true) || Rig->LooseHits!=2){
                UE_LOG(LogTemp,Error,TEXT("LAB loose break failed"));
            }else{
                UE_LOG(LogTemp,Display,TEXT("LAB kick and break passed loose=%d"),Rig->LooseCount());
            }
            Rig->Strike("head",Rig->Body->GetBoneLocation("head"),true);
        }else if(Phase==4){
            if(Rig->Hits!=3 || Rig->Removed.Num()!=2 || Rig->Leaks.Num()!=2 || !Rig->Leaks[0].Pool.IsValid() || !Rig->Body->IsBoneHiddenByName("lowerarm_l") || !Rig->Body->IsBoneHiddenByName("head") || !Rig->Body->IsSimulatingPhysics("pelvis")) UE_LOG(LogTemp,Error,TEXT("LAB state failed"));
            Rig->Rebuild();
        }else if(Phase==5){
            Rig->Shatter();
        }else if(Phase==6){
            UE_LOG(LogTemp,Display,TEXT("LAB Chaos released=%d body=%d embedded=%d floor=%d frame=%d"),Rig->Released,Rig->BodyHits,Rig->Embedded,Rig->GroundHits,Rig->FrameHits);
            if(Rig->Glass.IsValid() || Rig->Released!=Rig->Shards.Num() || Rig->Embedded<1 || Rig->Health!=100-2*(Rig->GlassCuts+Rig->Embedded) || Rig->Embedded>8 || Rig->GlassCuts>12)
                UE_LOG(LogTemp,Error,TEXT("LAB shard damage failed"));
            UE_LOG(LogTemp,Display,TEXT("LAB surface anchors=%d updates=%d cuts=%d"),Rig->Anchors.Num(),Rig->FollowUpdates,Rig->GlassCuts);
            if(Rig->Anchors.Num()>0 && Rig->FollowUpdates==0) UE_LOG(LogTemp,Error,TEXT("LAB surface tracking failed"));
            Shot(TEXT("Glass"));
        }else if(Phase==7){
            Rig->Rebuild();
        }else if(Phase==8){
            Rig->Blast();
            if(Rig->Sparks.Num()!=30 || !Rig->Flare.IsValid())
                UE_LOG(LogTemp,Error,TEXT("LAB world blast failed"));
        }else if(Phase==9){
            Shot(TEXT("Shockwave"));
        }else if(Phase==10){
            if(!Rig->Fallen || Rig->Health!=0 || Rig->Removed.Num()!=5 || Rig->LooseCount()<20 || Rig->Effects.Num()>AImpactRig::MaxEffects)
                UE_LOG(LogTemp,Error,TEXT("LAB blast failed"));
            Shot(TEXT("Fragments"));
        }else if(Phase==11){
            if(Rig->Flare.IsValid() || Rig->Sparks.Num() || !Rig->Released || Rig->GroundHits<1) UE_LOG(LogTemp,Error,TEXT("LAB effect cleanup failed"));
            Rig->bOffsetPane=true;
            Rig->Rebuild();
        }else if(Phase==12){
            Rig->BreakPane(Rig->PaneCenter+FVector(0,0,37),false);
        }else if(Phase==13){
            if(Rig->Released<1 || Rig->Released>=Rig->Shards.Num())
                UE_LOG(LogTemp,Error,TEXT("LAB local fracture failed"));
            Shot(TEXT("Crack"));
        }else if(Phase==14){
            Rig->Shatter();
        }else if(Phase==15){
            Shot(TEXT("Miss"));
        }else if(Phase==16){
            UE_LOG(LogTemp,Display,TEXT("LAB offset released=%d body=%d embedded=%d floor=%d health=%d"),Rig->Released,Rig->BodyHits,Rig->Embedded,Rig->GroundHits,Rig->Health);
            if(Rig->Released!=Rig->Shards.Num() || Rig->GroundHits<4 || Rig->Health!=100 || Rig->Embedded)
                UE_LOG(LogTemp,Error,TEXT("LAB offset failed"));
            Rig->bOffsetPane=false;
            Rig->Rebuild();
            Rig->SetWaveSize(1);
        }else if(Phase==17){
            Rig->BlastAt(Rig->PaneCenter-Rig->PaneNormal*78);
        }else if(Phase==18){
            if(Rig->Shards.IsEmpty() || Rig->Released || Rig->Removed.Num()>1)
                UE_LOG(LogTemp,Error,TEXT("LAB low stress crack failed"));
            Shot(TEXT("Stress"));
        }else if(Phase==19){
            Rig->BlastAt(Rig->PaneCenter-Rig->PaneNormal*78);
        }else if(Phase==20){
            if(!Rig->Released) UE_LOG(LogTemp,Error,TEXT("LAB repeat wave failed"));
            Rig->Rebuild();
        }else if(Phase==21){
            Rig->SetWaveSize(2);
            Rig->Blast();
        }else if(Phase==22){
            if(Rig->Removed.Num()!=2) UE_LOG(LogTemp,Error,TEXT("LAB medium wave failed"));
        }else if(Phase==23){
            Rig->bCases=true;
            Rig->Rebuild();
        }else if(Phase==24){
            const auto Arm=Rig->NearCaseArm();
            Rig->Strike(Arm,Rig->Body->GetBoneLocation(Arm),true);
            int Bodies=0;
            for(const auto& M:Rig->Flying)
                if(M.Rigid.IsValid() && M.Rigid->IsSimulatingPhysics()) ++Bodies;
            if(Bodies!=4 || Rig->Cases.Num()!=3) UE_LOG(LogTemp,Error,TEXT("LAB missing loose bodies"));
        }else if(Phase==25){
            if(Rig->Cases.Num()!=3) return;
            const auto* Top=Rig->Cases.Last().Mesh.Get();
            UE_LOG(LogTemp,Display,TEXT("LAB case contacts=%d limb=%d top=%s"),
                Rig->CaseContacts,Rig->LimbContacts,*Top->GetComponentLocation().ToCompactString());
            if(!Rig->LimbContacts) UE_LOG(LogTemp,Error,TEXT("LAB missing limb collision"));
            Rig->SetWaveSize(3);
            Rig->BlastAt({-25,58,0});
        }else if(Phase==26){
            int Moved=0;
            for(const auto& Item:Rig->Cases)
                if(Item.WaveHit && Item.Mesh.IsValid() && Item.Mesh->GetComponentLocation().Y>120) ++Moved;
            if(!Moved) UE_LOG(LogTemp,Error,TEXT("LAB case wave failed"));
            Rig->Rebuild();
        }else if(Phase==27){
            FHitResult Hit;
            if(!GetWorld()->LineTraceSingleByChannel(Hit,{-270,109,76},{80,109,76},ECC_Visibility) ||
                !Rig->PushCase(Hit,FVector::ForwardVector))
                UE_LOG(LogTemp,Error,TEXT("LAB case cursor trace failed"));
        }else if(Phase==28){
            if(Rig->Cases.Num()!=3 || Rig->Cases.Last().Mesh->GetComponentLocation().X<5)
                UE_LOG(LogTemp,Error,TEXT("LAB case push failed"));
            Rig->bCases=false;
            Rig->Rebuild();
            Rig->TestSoftPieces();
            Rig->TestImpacts();
            Rig->TestTimber();
            Rig->TestRigProfile();
            Rig->StartSettleChecks();
        }else{
            Rig->FinishSettleChecks();
            if(!Rig->Cases.IsEmpty() || Rig->LooseCount() || Rig->Effects.Num()>16)
                UE_LOG(LogTemp,Error,TEXT("LAB physics reset failed"));
            Rig->SetWaveSize(3);
            UE_LOG(LogTemp,Display,TEXT("LAB repeated waves checked"));
            if(!Survey && Rig->Models.IsValidIndex(Rig->Model+1)){++Rig->Model; Rig->Rebuild();}
            else{UE_LOG(LogTemp,Display,TEXT("LAB test complete")); FPlatformMisc::RequestExit(false);}
        }
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::T)){
        Slow=!Slow;
        UGameplayStatics::SetGlobalTimeDilation(this,Slow?.2f:1.f);
    }
    if(PC->WasInputKeyJustPressed(EKeys::Z)){
        FVector Position, Direction;
        if(PC->DeprojectMousePositionToWorld(Position,Direction)) SetLabView(Slow,!Zoom,Direction);
    }
    if(PC->WasInputKeyJustPressed(EKeys::Tab)){ Rig->Model=(Rig->Model+1)%Rig->Models.Num(); Rig->Rebuild(); return; }
    if(PC->WasInputKeyJustPressed(EKeys::R)){ ++Rig->Pattern; Rig->Rebuild(); return; }
    if(PC->WasInputKeyJustPressed(EKeys::C)){
        Rig->bCases=!Rig->bCases;
        Rig->Rebuild();
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::J)){
        Rig->bRelay=!Rig->bRelay;
        Rig->Rebuild();
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::M)){
        const int32 Next=(Rig->MotionIndex+1)%Rig->Clips.Num();
        Rig->Rebuild();
        Rig->SetMotion(Next);
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::H)){
        Rig->bTimber=!Rig->bTimber;
        Rig->Rebuild();
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::V)){
        Rig->bOffsetPane=!Rig->bOffsetPane;
        Rig->Rebuild();
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::One)) Rig->SetWaveSize(1);
    if(PC->WasInputKeyJustPressed(EKeys::Two)) Rig->SetWaveSize(2);
    if(PC->WasInputKeyJustPressed(EKeys::Three)) Rig->SetWaveSize(3);
    if(PC->WasInputKeyJustPressed(EKeys::B)){
        FHitResult Target;
        if(PC->IsInputKeyDown(EKeys::LeftShift) && PC->GetHitResultUnderCursor(ECC_Visibility,false,Target))
            Rig->BlastAt(Target.ImpactPoint);
        else Rig->Blast();
    }
    if(PC->WasInputKeyJustPressed(EKeys::G)) Rig->Shatter();
    bool Cut=PC->WasInputKeyJustPressed(EKeys::RightMouseButton);
    if(Cut || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        FVector Start,Ray;
        if(!PC->DeprojectMousePositionToWorld(Start,Ray)) return;
        FHitResult H;
        const FVector End=Start+Ray*2500;
        const bool Hit=GetWorld()->LineTraceSingleByChannel(H,Start,End,ECC_Visibility);
        if(Rig->HitLoose(Start,Hit?H.ImpactPoint:End,Cut)) return;
        if(Hit && Rig->PushCase(H,Ray)) return;
        if(Hit && Rig->HitTimber(H,Cut,Ray)) return;
        if(Hit && Rig->IsPane(H.GetComponent())) Rig->BreakPane(H.ImpactPoint,Cut,false,!Cut && Rig->Glass.IsValid());
        else if(Hit && H.GetComponent()==Rig->Body){
            const FName Foot=H.BoneName.ToString().EndsWith(TEXT("_l"))?FName("foot_l"):FName("foot_r");
            const bool Planted=!Rig->MotionIndex ||
                (Rig->MotionIndex<4 && Rig->Body->GetBoneLocation(Foot).Z-Rig->Origin.Z<14.);
            const bool Light=PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
            const bool Finish=PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
            Rig->ImpactAt(H,Cut,Ray,Planted?(Light?.6f:.9f):.55f,Planted,Finish);
        }
    }
}
