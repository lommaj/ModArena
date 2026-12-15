#include "GoreLab.h"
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
    Testing=FParse::Param(FCommandLine::Get(),TEXT("LabTest"));
    Rig->Rebuild();
}

void AImpactRig::Rebuild()
{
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
    if(Hits>=32){Status=TEXT("PRESS R TO RESET"); return;}
    if( Bone.IsNone() || Body->GetBoneIndex(Bone)<0) return;
    for(FName Gone:Removed) if(Bone==Gone || Body->BoneIsChildOf(Bone,Gone)) return;
    FName Joint=SelectJoint(Bone);
    const bool Sever=Cut && !Joint.IsNone();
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
        if(Axis.Size()>10) Flying.Last().LongAxis=Axis.GetSafeNormal();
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
    }else{
        auto* Mark=Shape(At,{3,8,7},Clot);
        Mark->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Bone);
    }
    OnImpact(Bone,At,Sever);
    for(int i=0;i<FMath::RoundToInt(Intensity*(Sever?25:10));i++){
        float D=FMath::FRandRange(.65f,2.4f);
        auto* Drop=Shape(At,FVector(D,D,1.6*D),i%3?Blood:Clot);
        FVector V=FMath::VRand()*FMath::FRandRange(60.f,205.f)*FMath::Sqrt(Intensity)+FVector(35,0,65);
        Flying.Add({Drop,V,FVector::ZeroVector,.2f,0,true});
    }
    UE_LOG(LogTemp,Display,TEXT("LAB %s removed=%d hits=%d"),*Status,Removed.Num(),Hits);
}

void AImpactRig::Advance(float Delta)
{
    for(auto& Leak:Leaks){
        auto* Source=Leak.Source.Get();
        if(!Source || Leak.Age>=5) continue;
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
                    C->AddWorldRotation(Settle);
                    P.Z=6;
                }
            }
        }
        C->SetWorldLocation(P-M.Pivot);
        if(Rest) Flying.RemoveAtSwap(i);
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
        if(Clock<.45f) return;
        Clock=0;
        const int Phase=Step++%5;
        if(FParse::Param(FCommandLine::Get(),TEXT("LabShots")))
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Lab_%d.png"),Step),true,false);
        if(Phase==0){
            for(const FName Joint:Joints)
                if(Rig->Body->GetBoneIndex(Joint)==INDEX_NONE || Rig->SelectJoint(Joint)!=Joint)
                    UE_LOG(LogTemp,Error,TEXT("LAB joint failed %s"),*Joint.ToString());
            if(Rig->Removed.Num() || Rig->Flying.Num() || Rig->Effects.Num() || Rig->Hits) UE_LOG(LogTemp,Error,TEXT("LAB reset failed"));
        }
        if(Phase==0){
            FHitResult Hit;
            bool Found=GetWorld()->LineTraceSingleByChannel(Hit,{-250,0,110},{150,0,110},ECC_Visibility);
            UE_LOG(LogTemp,Display,TEXT("LAB ray %s %s"),*GetNameSafe(Hit.GetComponent()),*Hit.BoneName.ToString());
            if(!Found || Hit.GetComponent()!=Rig->Body || Hit.BoneName.IsNone() || !Rig->Idle) UE_LOG(LogTemp,Error,TEXT("LAB invalid target"));
            Rig->Strike(Hit.BoneName,Hit.ImpactPoint,false);
        }else if(Phase<=2) Rig->Strike("lowerarm_l",{},true);
        else if(Phase==3) Rig->Strike("head",{},true);
        else{
            if(Rig->Hits!=3 || Rig->Removed.Num()!=2 || Rig->Leaks.Num()!=2 || !Rig->Leaks[0].Pool.IsValid() || !Rig->Body->IsBoneHiddenByName("lowerarm_l") || !Rig->Body->IsBoneHiddenByName("head") || !Rig->Body->IsSimulatingPhysics("pelvis")) UE_LOG(LogTemp,Error,TEXT("LAB state failed"));
            if(!Rig->Model){Rig->Model=1; Rig->Rebuild();}
            else{UE_LOG(LogTemp,Display,TEXT("LAB test complete")); FPlatformMisc::RequestExit(false);}
        }
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::Tab)){ Rig->Model=1-Rig->Model; Rig->Rebuild(); }
    if(PC->WasInputKeyJustPressed(EKeys::R)) Rig->Rebuild();
    bool Cut=PC->WasInputKeyJustPressed(EKeys::RightMouseButton);
    if(Cut || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        FHitResult H;
        if(PC->GetHitResultUnderCursor(ECC_Visibility,false,H) && H.GetComponent()==Rig->Body)
            Rig->Strike(H.BoneName,H.ImpactPoint,Cut);
    }
}

void ALabHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Lab=GetWorld()->GetAuthGameMode<AGoreLab>();
    if(!Canvas || !Lab) return;
    const float S=FMath::Clamp(Canvas->SizeX/1440.f,.65f,2.f);
    const FLinearColor Accent(.16f,.82f,.76f), Dark(.008f,.015f,.03f,.88f);
    DrawRect(Dark,0,0,Canvas->SizeX,60*S);
    DrawRect(Accent,22*S,18*S,4*S,24*S);
    DrawText(TEXT("MODARENA    /    DAMAGE LAB"),FLinearColor::White,40*S,18*S,GEngine->GetMediumFont(),1.45f*S);
    DrawText(Lab->Rig->Status,Accent,Canvas->SizeX-300*S,20*S,GEngine->GetMediumFont(),1.25f*S);
    DrawRect(Dark,0,Canvas->SizeY-54*S,Canvas->SizeX,54*S);
    DrawText(TEXT("LEFT CLICK   Impact        RIGHT CLICK   Sever limb or head      TAB   Swap      R   Reset      F1   Arena"),FLinearColor::White,28*S,Canvas->SizeY-38*S,GEngine->GetMediumFont(),1.18f*S);
}
