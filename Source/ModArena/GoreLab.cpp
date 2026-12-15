#include "GoreLab.h"
#include "LabSound.h"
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
#include "Misc/Parse.h"
#include "UObject/ConstructorHelpers.h"

namespace {
const FLinearColor Blood(.33f,.003f,.009f), Clot(.085f,.001f,.004f);
const FName Joints[] = {"head","upperarm_l","upperarm_r","lowerarm_l","lowerarm_r",
    "hand_l","hand_r","thigh_l","thigh_r","calf_l","calf_r","foot_l","foot_r"};
}

// Keep the current pose of one branch. Collapse the other vertices at the cut.
void ULabFragment::Capture(USkeletalMeshComponent* Source, FName Joint)
{
    SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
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
    Models.Add(ConstructorHelpers::FObjectFinder<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")).Object);
    Models.Add(ConstructorHelpers::FObjectFinder<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple")).Object);
    Idle=ConstructorHelpers::FObjectFinder<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")).Object;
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
    Survey=FParse::Param(FCommandLine::Get(),TEXT("LabSurvey"));
    Testing=Survey || FParse::Param(FCommandLine::Get(),TEXT("LabTest"));
    Rig->LabMode=true;
    Rig->Rebuild();
}

void AImpactRig::Rebuild()
{
    Shards.Reset(); Glass.Reset(); Reflections.Reset(); Sparks.Reset(); Flare.Reset();
    ReactionBone=NAME_None;
    ReactionTime=MarkerTime=RingTime=0;
    Health=100; Embedded=LooseHits=0; Blasted=false;
    Flying.Reset();
    Leaks.Reset();
    for(auto& C:Effects) if(IsValid(C)) C->DestroyComponent();
    Effects.Reset();
    if(Body) Body->DestroyComponent();
    Body=NewObject<USkeletalMeshComponent>(this);
    Body->SetSkeletalMesh(Models[Model]);
    Body->SetWorldLocation(Origin);
    Body->SetWorldRotation(FRotator(0,90,0));
    Body->SetCollisionProfileName(TEXT("Ragdoll"));
    Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->RegisterComponent();
    Body->PlayAnimation(Idle,true);
    Removed.Reset();
    Fallen=false;
    Hits=0;
    if(LabMode) BuildGlass();
    Status=Model?TEXT("QUINN   /   READY"):TEXT("MANNY   /   READY");
    UE_LOG(LogTemp,Display,TEXT("LAB ready %s bones=%d physics=%s idle=%s"),*GetNameSafe(Models[Model]),Body->GetNumBones(),*GetNameSafe(Body->GetPhysicsAsset()),*GetNameSafe(Idle));
}

FName AImpactRig::SelectJoint(FName Bone) const
{
    for(FName Gone:Removed) if(Bone==Gone || Body->BoneIsChildOf(Bone,Gone)) return NAME_None;
    for(FName B=Bone;!B.IsNone();B=Body->GetParentBone(B))
        for(FName Joint:Joints) if(Joint==B) return Joint;
    return NAME_None;
}

void AImpactRig::Strike(FName Bone,FVector At,bool Cut)
{
    if(Hits>=32 && (!Blasted || !Cut || Removed.Num()>=5)){Status=TEXT("PRESS R TO RESET"); return;}
    if( Bone.IsNone() || Body->GetBoneIndex(Bone)<0) return;
    for(FName Gone:Removed) if(Bone==Gone || Body->BoneIsChildOf(Bone,Gone)) return;
    FName Joint=SelectJoint(Bone);
    const bool Sever=Cut && !Joint.IsNone();
    const FVector TracedContact=At;
    ++Hits;
    Status=FString::Printf(TEXT("%s   /   %s"),Sever?TEXT("SEVER"):TEXT("IMPACT"),*Bone.ToString().ToUpper());
    if(Sever){
        At=Body->GetBoneLocation(Joint);
        auto* Part=NewObject<ULabFragment>(this);
        Part->RegisterComponent();
        Part->Capture(Body,Joint);
        Effects.Add(Part);
        const float Side=At.Y>=Body->GetComponentLocation().Y?1.f:-1.f;
        Flying.Add({Part,FVector(25,Side*145,170),At-Part->GetComponentLocation(),9});
        // Use the furthest joint in this branch as the long axis for floor contact.
        FVector Axis=FVector::ZeroVector;
        for(int32 i=0;i<Body->GetNumBones();i++){
            FName Child=Body->GetBoneName(i);
            if(!Body->BoneIsChildOf(Child,Joint)) continue;
            FVector Offset=Body->GetBoneLocation(Child)-At;
            if(Offset.SizeSquared()>Axis.SizeSquared()) Axis=Offset;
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
        auto* Cap=Shape(At,FVector(Size),Clot);
        Cap->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Body->GetParentBone(Joint));
        Leaks.Add({Cap,nullptr});
        auto* End=Shape(At,FVector(Size*.92f),Blood);
        End->AttachToComponent(Part,FAttachmentTransformRules::KeepWorldTransform);
        if(!Fallen && (Joint=="head" || Joint.ToString().StartsWith(TEXT("thigh")) || Joint.ToString().StartsWith(TEXT("calf")))){
            Body->SetSimulatePhysics(true);
            Body->AddImpulse(FVector(85,Side*40,0),TEXT("pelvis"),true);
            Fallen=true;
        }
        if(LabMode && !Blasted) Gibs(At,3);
    }else if(Effects.Num()<CosmeticLimit){
        auto* Mark=Shape(At,{4,7,7},Clot);
        Mark->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Bone);
    }
    OnImpact(Bone,TracedContact,Sever);
    Spray(LabMode?TracedContact:At,LabMode?-FVector::ForwardVector:FVector::ForwardVector,
        FMath::RoundToInt(Intensity*(Sever?25:10)));
    UE_LOG(LogTemp,Display,TEXT("LAB %s removed=%d hits=%d"),*Status,Removed.Num(),Hits);
}

void AImpactRig::Advance(float Delta)
{
    if(LabMode) AnimateLab(Delta);
    for(auto& Leak:Leaks){
        auto* Source=Leak.Source.Get();
        if(!Source || Leak.Age>=5 || Effects.Num()>=CosmeticLimit) continue;
        Leak.Age+=Delta;
        FVector LeakPos=Source->GetComponentLocation();
        if(Leak.Age>=Leak.NextDrop && Leak.Age<3){
            Leak.NextDrop=Leak.Age+.1f+Leak.Age*.12f;
            auto* Drop=Shape(LeakPos,{1.3,1.3,3},Blood);
            Flying.Add({Drop,FMath::VRand()*30+FVector(0,0,-30),FVector::ZeroVector,.2f,0,true});
        }
        if(Leak.Age<.85f) continue;
        if(!Leak.Pool.IsValid()){
            LeakPos.Z=.48;
            Leak.Pool=Shape(LeakPos,{1,1,.24},Clot);
        }
        float Width=FMath::Sqrt(Leak.Age-.85f)*.22f*FMath::Sqrt(Intensity);
        Leak.Pool->SetWorldScale3D({Width,Width*.7,.003});
    }
    for(int32 i=Flying.Num()-1;i>=0;--i){
        auto& M=Flying[i];
        auto* C=M.Part.Get();
        if(!C){ Flying.RemoveAtSwap(i); continue; }
        if(M.Resting) continue;
        M.Age+=Delta;
        FVector P=C->GetComponentLocation()+M.Pivot;
        M.Velocity.Z-=980*Delta;
        P+=M.Velocity*Delta;
        if(!M.Droplet){
            FQuat Spin(FVector::ForwardVector,Delta*(M.Velocity.Y>0?4.:-4.));
            M.Pivot=Spin.RotateVector(M.Pivot);
            M.LongAxis=Spin.RotateVector(M.LongAxis);
            C->AddWorldRotation(Spin);
        }
        bool Rest=false;
        if(P.Z<=M.Radius){
            P.Z=M.Radius;
            if(M.Droplet){
                P.Z=.43;
                float Width=FMath::FRandRange(2.f,9.f)*FMath::Sqrt(Intensity);
                C->SetWorldScale3D(FVector(Width,Width*.65,.36)/100.);
                C->SetWorldRotation(FRotator(0,M.Velocity.Rotation().Yaw,0));
                Rest=true;
            }else{
                M.Velocity*=.48;
                M.Velocity.Z*=-.52;
                Rest=M.Velocity.Z<35 || M.Age>2;
                if(Rest && !M.LongAxis.IsNearlyZero()){
                    FVector Flat=M.LongAxis.GetSafeNormal2D();
                    if(Flat.IsNearlyZero()) Flat=FVector::RightVector;
                    const FQuat Settle=FQuat::FindBetweenNormals(M.LongAxis,Flat);
                    M.Pivot=Settle.RotateVector(M.Pivot);
                    // Keep the clickable segment aligned with the part after it lands.
                    M.LongAxis=Flat;
                    C->AddWorldRotation(Settle);
                    P.Z=6;
                }
            }
        }
        C->SetWorldLocation(P-M.Pivot);
        if(Rest){
            if(M.IsGlass) C->SetWorldRotation(FRotator(0,M.Velocity.Rotation().Yaw,90));
            if(LabMode && !M.Droplet && !M.IsGlass) M.Resting=true;
            else Flying.RemoveAtSwap(i);
        }
    }
}


void AImpactRig::Collapse(FVector Impulse)
{
    if(!Fallen) Body->SetSimulatePhysics(true);
    Fallen=true;
    Body->AddImpulse(Impulse,TEXT("pelvis"),true);
}

void AImpactRig::Tick(float Delta)
{
    Super::Tick(Delta);
    Advance(Delta);
}


// Glass is a visual prop with a thin query collider. The bar and frame survive
// shattering and never occlude a cursor trace against the character.
void AImpactRig::BuildGlass()
{
    const FVector Center(-45,-114,101);
    auto BoxAt=[&](FVector At,FVector Size,FLinearColor Tint){
        auto* C=Shape(At,Size,Tint);
        C->SetStaticMesh(Box);
        return C;
    };
    const FLinearColor Frame(.09f,.15f,.20f), Rim(.32f,.93f,1.f);
    BoxAt({-45,-114,3},{37,97,6},Frame);
    for(double Sign:{-1.,1.}){
        BoxAt(Center+FVector(0,Sign*40,-6),{4,3,185},Frame);
        BoxAt(Center+FVector(0,0,Sign*84),{4,82,3},Frame);
        BoxAt(Center+FVector(-2,Sign*38,0),{.6,1.1,166},Rim);
    }
    auto* Pane=BoxAt(Center,{1,77,165},{.07f,.48f,.56f});
    if(auto* GlassMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/M_SimpleTranslucent.M_SimpleTranslucent"))){
        auto* Mat=UMaterialInstanceDynamic::Create(GlassMat,this);
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.14f,.59f,.78f,.32f));
        Mat->SetScalarParameterValue(TEXT("Opacity"),.32f);
        Pane->SetMaterial(0,Mat);
    }
    Pane->SetCastShadow(false);
    Pane->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Pane->SetCollisionResponseToAllChannels(ECR_Ignore);
    Pane->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Glass=Pane;
    for(int i=0;i<3;++i){
        auto* Streak=BoxAt(Center+FVector(-1,14-i*9.,37),{.32,i==1?2.1:.75,53.-i*6},Rim);
        Streak->SetWorldRotation(FRotator(0,0,-28));
        Reflections.Add(Streak);
    }
}

void AImpactRig::Shatter()
{
    if(!Glass.IsValid()) return;
    PlayLabSound(GetWorld(),ELabSound::Glass);
    const FVector Center=Glass->GetComponentLocation();
    Glass->DestroyComponent();
    Glass.Reset();
    for(auto& Streak:Reflections) if(Streak.IsValid()) Streak->DestroyComponent();
    Reflections.Reset();
    auto* Wedge=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone"));
    FRandomStream Random(557);
    const FName Samples[]={"spine_03","pelvis","head","lowerarm_r","thigh_r","spine_01","upperarm_r","calf_r"};
    for(int i=0;i<43 && Effects.Num()<MaxEffects;i++){
        const FVector Start=Center+FVector(0,Random.FRandRange(-35.f,35.f),Random.FRandRange(-77.f,77.f));
        const bool TestContact=!Blasted && i<int32(UE_ARRAY_COUNT(Samples));
        const float Length=TestContact?21.f:Random.FRandRange(7.f,19.f);
        auto* Shard=Shape(Start,{5.4,1.8,Length},i%2?FLinearColor(.13f,.71f,1):FLinearColor(.72f,.96f,1));
        Shard->SetStaticMesh(Wedge?Wedge:Box.Get());
        Shard->SetCastShadow(false);
        if(TestContact){
            const FVector To=Body->GetBoneLocation(Samples[i]);
            FHitResult Hit;
            // Cast against the current animated physics shapes. Only a traced
            // contact creates a damage event. A missed shard falls to the floor.
            if(Body->LineTraceComponent(Hit,Start,To+(To-Start).GetSafeNormal()*20,FCollisionQueryParams::DefaultQueryParam)
                && !Hit.BoneName.IsNone() && !Body->IsBoneHiddenByName(Hit.BoneName)){
                const FVector Local=Body->GetSocketTransform(Hit.BoneName).InverseTransformPosition(Hit.ImpactPoint);
                Shards.Add({Shard,Start,Local,Hit.BoneName,0,.18f+.018f*i});
                continue;
            }
        }
        Shard->SetWorldRotation(Random.VRand().Rotation());
        const FVector Kick(Random.FRandRange(-100.f,155.f),Random.FRandRange(-120.f,221.f),Random.FRandRange(20.f,180.f));
        FMotion M{Shard,Blasted?Kick+FVector(-24,-132,65):Kick,FVector::ZeroVector,1};
        M.IsGlass=true;
        Flying.Add(M);
    }
    Status=TEXT("GLASS   /   FRACTURE");
    UE_LOG(LogTemp,Display,TEXT("LAB glass shatter contacts=%d"),Shards.Num());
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
        Flare->SetIntensity(24600*Bright*Bright);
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
    for(int i=Shards.Num()-1;i>=0;--i){
        auto& Shard=Shards[i];
        auto* C=Shard.Mesh.Get();
        if(!C){ Shards.RemoveAtSwap(i); continue; }
        if(Body->IsBoneHiddenByName(Shard.Bone)){
            FMotion M{C,FVector(0,90,25),FVector::ZeroVector,1}; M.IsGlass=true;
            Flying.Add(M); Shards.RemoveAtSwap(i); continue;
        }
        Shard.Age+=Dt;
        const float T=FMath::Min(Shard.Age/Shard.Duration,1.f);
        const FVector Point=Body->GetSocketTransform(Shard.Bone).TransformPosition(Shard.LocalContact);
        const FVector Dir=(Point-Shard.Start).GetSafeNormal();
        C->SetWorldLocationAndRotation(FMath::Lerp(Shard.Start,Point-Dir*7.,T),FQuat::FindBetweenNormals(FVector::UpVector,Dir));
        if(T>=1.f){
            C->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Shard.Bone);
            ++Embedded;
            Hurt(6);
            Spray(Point,-Dir,5);
            OnImpact(Shard.Bone,Point,false);
            MarkerTime=.2f;
            Contact=Point;
            Status=FString::Printf(TEXT("GLASS   /   %d EMBEDDED"),Embedded);
            UE_LOG(LogTemp,Display,TEXT("LAB glass embedded %s hp=%d"),*Shard.Bone.ToString(),Health);
            Shards.RemoveAtSwap(i);
        }
    }
}

void AImpactRig::Spray(FVector Point,FVector Normal,int32 Count)
{
    for(int i=0;i<Count && Effects.Num()<CosmeticLimit;++i){
        float D=FMath::FRandRange(.65f,2.4f);
        auto* Drop=Shape(Point,FVector(D,D,1.6*D),i%3?Blood:Clot);
        FVector V=FMath::VRand()*FMath::FRandRange(60.f,205.f)*FMath::Sqrt(Intensity)+Normal*70+FVector(0,0,65);
        Flying.Add({Drop,V,FVector::ZeroVector,.2f,0,true});
    }
}

void AImpactRig::Gibs(FVector At,int32 Count)
{
    for(int i=0;i<Count && Effects.Num()<(Blasted?MaxEffects:CosmeticLimit);++i){
        const double D=FMath::FRandRange(3.f,8.f);
        auto* Piece=Shape(At,{D,D*.76,D*1.6},i%3?Blood:Clot);
        Piece->SetWorldRotation(FMath::VRand().Rotation());
        const FVector Kick=FMath::VRand()*FMath::FRandRange(120.f,250.f)+FVector(0,0,170);
        Flying.Add({Piece,Kick,FVector::ZeroVector,float(D*.6)});
    }
}

void AImpactRig::Blast()
{
    if(Blasted) return;
    PlayLabSound(GetWorld(),ELabSound::Blast);
    Blasted=true;
    EndReaction();
    BlastCenter=Body->GetBoneLocation(TEXT("spine_03"));
    RingTime=.55f;
    if(Glass.IsValid()) Shatter();
    auto* Flash=NewObject<UPointLightComponent>(this);
    Flash->SetMobility(EComponentMobility::Movable);
    Flash->SetWorldLocation(BlastCenter-FVector(34,0,0));
    Flash->SetLightColor(FLinearColor(1,.19f,.037f));
    Flash->SetIntensity(24600);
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
        Sparks.Add({C,Dir*Burst.FRandRange(215.f,465.f),float(Burst.FRandRange(.28f,.51f))});
    }
    for(FName Bone:{FName("upperarm_l"),FName("upperarm_r"),FName("thigh_l"),FName("thigh_r"),FName("head")})
        Strike(Bone,Body->GetBoneLocation(Bone),true);
    for(auto& M:Flying){
        if(M.Droplet || M.IsGlass || !M.Part.IsValid()) continue;
        const auto Point=M.Part->GetComponentLocation()+M.Pivot;
        M.Resting=false; M.Age=0;
        M.Velocity=(Point-BlastCenter).GetSafeNormal()*240+FVector(45,0,220);
    }
    Gibs(BlastCenter,20);
    Collapse({116,0,190});
    Health=0;
    Status=TEXT("SHOCKWAVE   /   RESET  R");
    UE_LOG(LogTemp,Display,TEXT("LAB shockwave removed=%d loose=%d"),Removed.Num(),LooseCount());
}

int32 AImpactRig::LooseCount() const
{
    int32 Count=0;
    for(const auto& M:Flying) if(!M.IsGlass && !M.Droplet && M.Part.IsValid()) ++Count;
    return Count;
}

bool AImpactRig::HitLoose(FVector Start,FVector End,bool Break)
{
    int32 Pick=INDEX_NONE;
    double Best=FVector::DistSquared(Start,End);
    FVector At{};
    for(int i=0;i<Flying.Num();++i){
        const auto& M=Flying[i];
        if(M.Droplet || M.IsGlass || !M.Part.IsValid()) continue;
        const FVector A=M.Part->GetComponentLocation()+M.Pivot;
        FVector OnRay,OnPart;
        FMath::SegmentDistToSegmentSafe(Start,End,A,A+M.LongAxis*M.Length,OnRay,OnPart);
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
        Flying.RemoveAtSwap(Pick);
        Gibs(At,Large?6:0);
        Spray(At,(Start-End).GetSafeNormal(),12);
        Status=TEXT("FRAGMENT   /   BREAK");
    }else{
        M.Resting=false;
        M.Age=0;
        M.Velocity=(End-Start).GetSafeNormal()*147+FVector(0,FMath::FRandRange(-121.f,121.f),262);
        Status=TEXT("FRAGMENT   /   KICK");
    }
    return true;
}

void AImpactRig::ImpactAt(const FHitResult& Hit,bool Cut)
{
    const int32 Previous=Hits;
    EndReaction();
    Strike(Hit.BoneName,Hit.ImpactPoint,Cut);
    if(Hits==Previous) return;
    PlayLabSound(GetWorld(),ELabSound::Impact);
    Contact=Hit.ImpactPoint; MarkerTime=.29f;
    Hurt(Cut?25:9);
    if(Fallen){
        if(Body->IsSimulatingPhysics(Hit.BoneName))
            Body->AddImpulseAtLocation(-Hit.ImpactNormal*4100,Contact,Hit.BoneName);
        return;
    }
    if(Cut) return;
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
    if(PC->WasInputKeyJustPressed(EKeys::F1)){
        FString Options=TEXT("game=/Script/ModArena.ArenaMode");
        for(const TCHAR* Name:{TEXT("Arena"),TEXT("Profile"),TEXT("Practice")}){
            const FString Value=UGameplayStatics::ParseOption(OptionsString,Name);
            if(!Value.IsEmpty()) Options+=FString::Printf(TEXT("?%s=%s"),Name,*Value);
        }
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,Options);
        return;
    }
    if(Testing){
        Clock+=Delta;
        const float Delay=Step%12==9?.16f:(Survey && (Step==0 || Step==5)?1.5f:.45f);
        if(Clock<Delay) return;
        Clock=0;
        const int Phase=Step++%12;
        auto Shot=[&](const TCHAR* Label){
            if(Survey) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Lab_%s.png"),Label),true,false);
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("LabShots")))
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Lab_%d.png"),Step),true,false);
        if(Phase==0){
            Shot(TEXT("Ready"));
            for(const FName Joint:Joints)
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
                const FVector P=M.Part->GetComponentLocation()+M.Pivot;
                Rig->HitLoose(P-FVector(50,0,0),P+FVector(50,0,0),false);
                break;
            }
            if(Rig->LooseHits!=1) UE_LOG(LogTemp,Error,TEXT("LAB loose hit failed"));
        }else if(Phase==3){
            FVector Pick;
            bool FoundPiece=false;
            for(const auto& M:Rig->Flying){
                if(!M.Part.IsValid() || !Cast<ULabFragment>(M.Part.Get())) continue;
                Pick=M.Part->GetComponentLocation()+M.Pivot;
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
            if(Rig->Glass.IsValid() || Rig->Embedded<1 || Rig->Health!=100-6*Rig->Embedded)
                UE_LOG(LogTemp,Error,TEXT("LAB shard damage failed"));
            Shot(TEXT("Glass"));
        }else if(Phase==7){
            Rig->Rebuild();
        }else if(Phase==8){
            Rig->Blast();
            if(Rig->Glass.IsValid() || Rig->Sparks.Num()!=30 || !Rig->Flare.IsValid())
                UE_LOG(LogTemp,Error,TEXT("LAB world blast failed"));
        }else if(Phase==9){
            Shot(TEXT("Shockwave"));
        }else if(Phase==10){
            if(!Rig->Fallen || Rig->Health!=0 || Rig->Removed.Num()!=5 || Rig->LooseCount()<20 || Rig->Effects.Num()>AImpactRig::MaxEffects)
                UE_LOG(LogTemp,Error,TEXT("LAB blast failed"));
            Shot(TEXT("Fragments"));
        }else{
            if(Rig->Flare.IsValid() || Rig->Sparks.Num() || Rig->Shards.Num()) UE_LOG(LogTemp,Error,TEXT("LAB effect cleanup failed"));
            if(!Rig->Model && !Survey){Rig->Model=1; Rig->Rebuild();}
            else{UE_LOG(LogTemp,Display,TEXT("LAB test complete")); FPlatformMisc::RequestExit(false);}
        }
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::Tab)){ Rig->Model=1-Rig->Model; Rig->Rebuild(); return; }
    if(PC->WasInputKeyJustPressed(EKeys::R)){ Rig->Rebuild(); return; }
    if(PC->WasInputKeyJustPressed(EKeys::B)) Rig->Blast();
    if(PC->WasInputKeyJustPressed(EKeys::G)) Rig->Shatter();
    bool Cut=PC->WasInputKeyJustPressed(EKeys::RightMouseButton);
    if(Cut || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        FVector Start,Ray;
        if(!PC->DeprojectMousePositionToWorld(Start,Ray)) return;
        FHitResult H;
        const FVector End=Start+Ray*2500;
        const bool Hit=GetWorld()->LineTraceSingleByChannel(H,Start,End,ECC_Visibility);
        if(Rig->HitLoose(Start,Hit?H.ImpactPoint:End,Cut)) return;
        if(Hit && Rig->Glass.IsValid() && H.GetComponent()==Rig->Glass.Get()) Rig->Shatter();
        else if(Hit && H.GetComponent()==Rig->Body) Rig->ImpactAt(H,Cut);
    }
}

void ALabHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Lab=GetWorld()->GetAuthGameMode<AGoreLab>();
    if(!Canvas || !Lab || !Lab->Rig) return;
    auto* Rig=Lab->Rig.Get();
    const float S=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const FLinearColor Accent(.16f,.82f,.76f), Dark(.008f,.015f,.03f,.88f), Hot(1,.32f,.13f);
    DrawRect(Dark,0,0,W,60*S);
    DrawRect(Accent,22*S,18*S,4*S,24*S);
    DrawText(TEXT("MODARENA    /    DAMAGE LAB"),FLinearColor::White,40*S,18*S,GEngine->GetMediumFont(),1.45f*S);
    DrawText(Rig->Status,Accent,W-340*S,20*S,GEngine->GetMediumFont(),1.25f*S);
    DrawRect(Dark,W-215*S,89*S,192*S,122*S);
    const auto Stats=FString::Printf(TEXT("%s    /    %03d HP"),Rig->Model?TEXT("QUINN"):TEXT("MANNY"),Rig->Health);
    DrawText(Stats,FLinearColor::White,W-198*S,104*S,GEngine->GetMediumFont(),1.12f*S);
    DrawRect({.14f,.2f,.27f},W-198*S,133*S,156*S,6*S);
    DrawRect(Rig->Health>40?Accent:Hot,W-198*S,133*S,1.56f*Rig->Health*S,6*S);
    DrawText(FString::Printf(TEXT("LOOSE      %02d"),Rig->LooseCount()),Accent,W-198*S,151*S,GEngine->GetMediumFont(),1.06f*S);
    DrawText(FString::Printf(TEXT("SHARDS    %02d"),Rig->Embedded),Accent,W-198*S,177*S,GEngine->GetMediumFont(),1.06f*S);
    DrawRect(Dark,0,H-54*S,W,54*S);
    DrawText(TEXT("LMB  Hit / kick      RMB  Sever / break      G  Shatter glass      B  Shockwave      TAB  Swap      R  Reset      F1  Arena"),FLinearColor::White,28*S,H-38*S,GEngine->GetMediumFont(),1.18f*S);
    FVector2D Center;
    auto* Controller=GetOwningPlayerController();
    if(!Controller) return;
    if(Rig->MarkerTime>0 && Controller->ProjectWorldLocationToScreen(Rig->Contact,Center)){
        for(float X:{-1.f,1.f}) for(float Y:{-1.f,1.f})
            DrawLine(Center.X+X*6*S,Center.Y+Y*6*S,Center.X+X*12*S,Center.Y+Y*12*S,Hot,2*S);
    }
    if(Rig->RingTime>0 && Controller->ProjectWorldLocationToScreen(Rig->BlastCenter,Center)){
        const float Time=1-Rig->RingTime/.55f;
        const float Radius=(.06f+.6f*Time)*H;
        DrawRect({1,.55f,.18f,FMath::Max(.0f,.27f-Time)},0,0,W,H);
        for(int i=0;i<2;i++){
            const float R=Radius*(1-i*.15f);
            for(int k=0;k<72;++k){
                const float A=k*UE_TWO_PI/72.f, B=(k+1)*UE_TWO_PI/72.f;
                DrawLine(Center.X+R*FMath::Cos(A),Center.Y+R*FMath::Sin(A),Center.X+R*FMath::Cos(B),Center.Y+R*FMath::Sin(B),
                    FLinearColor(1,.64f,.27f,.8f*(1-Time)),(6-i*4)*S);
            }
        }
    }
}
