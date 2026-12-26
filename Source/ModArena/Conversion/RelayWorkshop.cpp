#include "RelayBuildables.h"
#include "RelayMode.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// The root is a stationary gameplay collider. Rigid parts use Blender's
// mechanical origins, including the two independent rotary axes.
void ARelayBuildable::RebuildVisual(AArenaState* State)
{
    for(UStaticMeshComponent* Part:Parts) if(Part) Part->DestroyComponent();
    Parts.Reset();
    Lamps=nullptr;
    Coat=nullptr;
    BuiltVisualLevel=Level;
    VisualKind=Kind;
    VisualTeam=Team;
    TurnYaw=TurretYaw;
    TurnPitch=TurretPitch;
    SeenShot=FiringSerial;
    HitBox->SetBoxExtent(Kind>=ERelayBuildKind::TeleEntrance?FVector(40,40,10):FVector(36,36,44));
    auto Add=[&](const TCHAR* Key){
        const FString Path=FString::Printf(TEXT("/Game/Pickups/Relay/Workshop/SM_Rig_%s.SM_Rig_%s"),Key,Key);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        auto* Part=NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(HitBox);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetStaticMesh(Mesh);
        Part->ComponentTags.Add(FName(Key));
        Part->RegisterComponent();
        Parts.Add(Part);
        auto Bind=[&](FName Slot,TObjectPtr<UMaterialInstanceDynamic>& Shared){
            const int32 Index=Part->GetMaterialIndex(Slot);
            if(Index<0) return;
            if(!Shared) Shared=Part->CreateDynamicMaterialInstance(Index);
            else Part->SetMaterial(Index,Shared);
        };
        Bind(TEXT("Ion"),Lamps);
        Bind(TEXT("Signal"),Coat);
    };
    if(Kind==ERelayBuildKind::Sentry){
        Add(TEXT("Stand")); Add(TEXT("Cradle")); Add(TEXT("Receiver"));
        if(Level==1) Add(TEXT("Cannon"));
        else { Add(TEXT("Rotary")); Add(TEXT("Rotary")); }
        if(Level==3) Add(TEXT("Pods"));
    }else if(Kind==ERelayBuildKind::Dispenser) Add(TEXT("Station"));
    else {
        Add(TEXT("Pad"));
        Add(Kind==ERelayBuildKind::TeleEntrance?TEXT("Inbound"):TEXT("Outbound"));
    }
}

void ARelayBuildable::Present(AArenaState& State,float Dt)
{
    if(Parts.IsEmpty() || BuiltVisualLevel!=Level || VisualKind!=Kind || VisualTeam!=Team)
        RebuildVisual(&State);
    const double Now=State.GetServerWorldTimeSeconds();
    const float Progress=FMath::Clamp(1.f-float(ReadyAt-Now)/AssemblyTime,0.f,1.f);
    const float Worn=1.f-Health/float(FMath::Max(MaxHealth,1));
    const FLinearColor Paint=Team?FLinearColor(.022f,.22f,.65f):FLinearColor(.65f,.042f,.015f);
    const bool Critical=Health*3<MaxHealth || (Kind==ERelayBuildKind::Sentry && (Ammo==0 || (Level==3 && Rockets==0)));
    FLinearColor Status=Critical?FLinearColor(1,.044f,.008f)*(3.f+1.6f*FMath::Sin(float(Now*7.))):
        Progress<1?FLinearColor(2,.59f,.04f):Kind==ERelayBuildKind::TeleExit?
            FLinearColor(3,1.15f,.12f):FLinearColor(.08f,2.2f,3.2f);
    if(!Critical && Progress>=1 && (Kind==ERelayBuildKind::TeleEntrance || Kind==ERelayBuildKind::TeleExit)){
        if(!Linked(State)) Status=FLinearColor(.07f,.10f,.12f);
        else if(!PadAvailable(State)) Status*=.18f;
    }
    if(Coat){
        Coat->SetVectorParameterValue(TEXT("Tint"),Paint*(1.f-Worn*.76f));
        Coat->SetScalarParameterValue(TEXT("Rough"),.28f+.57f*Worn);
    }
    if(Lamps){
        Lamps->SetVectorParameterValue(TEXT("Signal"),Status);
        Lamps->SetVectorParameterValue(TEXT("Tint"),Status*.34f);
    }
    auto Pose=[&](int32 Index,FVector At,FRotator R,float Lift){
        auto* Part=Parts[Index].Get();
        const bool Visible=Lift>0;
        if(Part->IsVisible()!=Visible) Part->SetVisibility(Visible);
        if(Visible) Part->SetRelativeTransform(FTransform(R,At,FVector(1,1,FMath::Max(.02f,Lift))));
    };
    const FRotator Idle=FRotator::ZeroRotator;
    if(Kind!=ERelayBuildKind::Sentry){
        const bool Pad=Kind!=ERelayBuildKind::Dispenser;
        Pose(0,{0,0,Pad?-10.:-44.},Idle,FMath::SmoothStep(0.f,.9f,Progress));
        if(Pad) Pose(1,{0,0,0},Idle,FMath::SmoothStep(.8f,1.f,Progress));
        return;
    }
    if(SeenShot!=FiringSerial){
        SpinSpeed=1130.f;
        SeenShot=FiringSerial;
        Kick=2.7f;
    }
    Spin=FMath::Fmod(Spin+SpinSpeed*Dt,360.f);
    SpinSpeed=FMath::FInterpConstantTo(SpinSpeed,0.f,Dt,1340.f);
    Kick=FMath::FInterpConstantTo(Kick,0.f,Dt,28.f);
    TurnYaw=FMath::FixedTurn(TurnYaw,TurretYaw,500.f*Dt);
    TurnPitch=FMath::FInterpConstantTo(TurnPitch,TurretPitch,Dt,320.f);
    const float Yaw=TurnYaw-GetActorRotation().Yaw;
    const FRotator Tilt(FMath::Clamp(TurnPitch,-20.f,20.f),Yaw,0);
    const float Base=FMath::SmoothStep(0.f,.45f,Progress);
    const float Yoke=FMath::SmoothStep(.4f,.68f,Progress);
    const float Head=FMath::SmoothStep(.62f,.88f,Progress);
    const float Slide=FMath::SmoothStep(.78f,1.f,Progress);
    const FVector Pivot(0,0,4+25*Yoke);
    Pose(0,{0,0,-44},Idle,Base);
    Pose(1,{0,0,4},FRotator(0,Yaw,0),Yoke);
    Pose(2,Pivot,Tilt,Head);
    for(int32 Side=0;Side<(Level==1?1:2);++Side){
        const bool Fired=(SeenShot&1)==Side || Level==1;
        const double X=13.-(Fired?Kick:0.f)-14.*(1.-Slide);
        auto Roll=Tilt;
        if(Level>1) Roll.Roll=Side?Spin:-Spin;
        Pose(3+Side,Pivot+Tilt.RotateVector({X,Level==1?0.:Side?9.:-9.,0}),Roll,Slide);
    }
    if(Level==3) Pose(5,Pivot,Tilt,Slide);
}

