#include "ArenaMode.h"
#include "ArenaAnnouncer.h"
#include "ArenaLanDiscovery.h"
#include "ArenaAnimInstance.h"
#include "ArenaOpponent.h"
#include "GoreLab.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "TimerManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace ArenaTrauma
{
// Four independently removable branches. Head and torso are contact
// locations only for a live pawn. The capsule remains its only hit target.
const FName Bones[]={"lowerarm_l","lowerarm_r","calf_l","calf_r","head","spine_03"};
constexpr uint8 Head=4,Core=5;

AArenaRunner* Viewer(const AArenaRunner* Pawn)
{
    auto* PC=Pawn->GetWorld()->GetFirstPlayerController();
    return PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
}

uint8 Region(const AArenaRunner* Target,const FHitResult& Hit)
{
    if(!Hit.BoneName.IsNone()){
        const FString Name=Hit.BoneName.ToString();
        const uint8 Side=Name.EndsWith(TEXT("_r"))?1:0;
        if(Name.Contains(TEXT("arm")) || Name.Contains(TEXT("hand"))) return Side;
        if(Name.Contains(TEXT("thigh")) || Name.Contains(TEXT("calf")) || Name.Contains(TEXT("foot"))) return 2+Side;
        if(Hit.BoneName==Bones[Head]) return Head;
    }
    // Snapshot guides have a bone trace but no runner capsule.
    if(!Target) return Core;
    // Normal hits are visibility traces against a 34 x 88 capsule. Classify
    // its contact in the target frame without changing gameplay traces.
    const FVector Local=Target->GetActorQuat().UnrotateVector(FVector(Hit.ImpactPoint)-Target->GetActorLocation());
    const uint8 Side=Local.Y>0?1:0;
    if(Local.Z>53) return Head;
    if(Local.Z<-12) return 2+Side;
    return FMath::Abs(Local.Y)>=12?Side:Core;
}

void Restore(AArenaRunner* Pawn)
{
    for(int I=0;I<4;++I) if(Pawn->VisibleWounds&(1<<I))
        Pawn->GetMesh()->UnHideBoneByName(Bones[I]);
    Pawn->VisibleWounds=0;
    AArenaState::RetireDebris(Pawn->WoundRig.Get());
    Pawn->WoundRig.Reset();
}

// A single bounded, viewer-owned pool outlives individual respawns. Only
// existing static surfaces receive marks. Don't attach to other players.
AImpactRig* MarksFor(AArenaRunner* Local)
{
    auto* World=Local->GetWorld();
    auto* Rack=Local->ArenaStains.Get();
    if(!Rack){
        Rack=World->SpawnActor<AImpactRig>();
        if(!Rack) return nullptr;
        Rack->SetActorTickEnabled(false);
        Local->ArenaStains=Rack;
    }
    Rack->SetLifeSpan(18.f);
    return Rack;
}

void Stain(AArenaRunner* Local,FVector Point,FVector Push,uint32 Seed,int32 Count)
{
    auto* Rack=MarksFor(Local);
    if(!Rack) return;
    auto* World=Local->GetWorld();
    FRandomStream Stream(int32(Seed^0x14ec03u));
    FCollisionObjectQueryParams Geometry;
    Geometry.AddObjectTypesToQuery(ECC_WorldStatic);
    Geometry.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaTraumaMarks),false,Local);
    for(int I=0;I<Count;++I){
        FHitResult Surface;
        const FVector End=Point+Push*Stream.FRandRange(35.f,210.f)+
            FVector(Stream.FRandRange(-145.f,145.f),Stream.FRandRange(-145.f,145.f),-380);
        if(World->LineTraceSingleByObjectType(Surface,Point,End,Geometry,Params) &&
           !Surface.bStartPenetrating && Surface.GetComponent() && !Surface.GetComponent()->IsSimulatingPhysics()){
            Rack->SurfaceMark(Surface,End-Point,I==0?83.f:Stream.FRandRange(20.f,62.f),false);
        }
    }
}

void LivePart(AImpactRig* FX,USkeletalMeshComponent* Mesh,uint8 Index,FVector Push,bool Strong)
{
    const FName Bone=Bones[Index];
    const FName Tip=Index<2?(Index?"hand_r":"hand_l"):(Index==2?"foot_l":"foot_r");
    const int32 BoneIndex=Mesh->GetBoneIndex(Bone);
    if(!Mesh->GetSkeletalMeshAsset() || !Mesh->GetComponentSpaceTransforms().IsValidIndex(BoneIndex)) return;
    const FVector At=Mesh->GetBoneLocation(Bone);
    auto* Part=NewObject<ULabFragment>(FX);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->RegisterComponent();
    Part->Capture(Mesh,Bone);
    FX->Effects.Add(Part);
    const FVector Axis=Mesh->GetBoneLocation(Tip)-At;
    const FVector Across=FVector::CrossProduct(FVector::UpVector,Push).GetSafeNormal();
    const double Side=(Index&1)?1.:-1.;
    const FVector Velocity=Push*(Strong?335.:205.)+Across*(Side*285.)+FVector(0,0,Strong?395:255);
    FX->Flying.Add({Part,Velocity,At-Part->GetComponentLocation(),8.f});
    auto& Piece=FX->Flying.Last();
    if(Axis.SizeSquared()>1){
        Piece.LongAxis=Axis.GetSafeNormal();
        Piece.Length=Axis.Size();
    }
    FX->SimulatePart(Piece);
    if(!FX->Body) FX->Removed.Add(Bone);
    FX->Gibs(At,Strong?6:4,1.34f);
}
}

void AArenaRunner::ResetWounds()
{
    const uint16 Next=Wounds.Life+1;
    Wounds=FArenaWounds();
    Wounds.Life=Next;
    WoundProgress=0;
    SeenHit=0;
    ArenaTrauma::Restore(this);
}

void FArenaWounds::Contact(const AArenaRunner* Pawn,const FHitResult& Hit,int32 Amount,bool Heavy,bool Burst,
    float Now,int32& Progress,bool Alive)
{
    Region=ArenaTrauma::Region(Pawn,Hit);
    const bool Strong=Heavy || Amount>=60 || Burst;
    if(!++Serial) ++Serial;
    Energy=Burst?3:Strong?2:1;
    At=Now;
    Direction=(FVector(Hit.ImpactPoint)-Hit.TraceStart).GetSafeNormal();
    if(Direction.IsNearlyZero()) Direction=-FVector(Hit.ImpactNormal);
    if(!Alive) return;
    Progress+=FMath::Min(Amount,100);
    const bool Direct=Region<4 && !(Missing&(1<<Region));
    if(!Strong && !(Direct && Amount>=24) && Progress<45) return;
    const int MaxCuts=Burst && Amount>=45?2:1;
    const int Start=Direct?Region:(Serial+Life)%4;
    int Cuts=0;
    for(int Offset=0;Offset<4 && Cuts<MaxCuts && FMath::CountBits64(uint64(Missing))<2;++Offset){
        const uint8 Bit=1<<((Start+Offset)%4);
        if(Missing&Bit) continue;
        Missing|=Bit;
        ++Cuts;
    }
    if(Cuts) Progress=0;
}

void AArenaRunner::RegisterWound(const FHitResult& Contact,int32 Amount,bool Heavy,bool Burst,float Now)
{
    if(!HasAuthority()) return;
    const uint8 Before=Wounds.Missing;
    Wounds.Contact(this,Contact,Amount,Heavy,Burst,Now,WoundProgress,Health>0);
    if(Before!=Wounds.Missing) ForceNetUpdate();
}

namespace ArenaTrauma
{
void PresentBurst(AImpactRig* Rig,AArenaRunner* Local,const FArenaWounds& Wounds,FVector Push,uint32 Seed,float Spray)
{
    const int32 GoreLevel=Local?FMath::Clamp(Local->GorePreset,0,3):2;
    if(GoreLevel==0){
        Rig->bEliminationPresented=true;
        return;
    }
    auto* Body=Rig->Body.Get();
    const bool Strong=Wounds.Energy>=2;
    // Retain cuts from the living pose, without emitting a second copy
    // of a branch severed earlier in this life.
    if(GoreLevel>=2){
        for(int I=0;I<4;++I) if(Wounds.Missing&(1<<I)){
            const FName Bone=ArenaTrauma::Bones[I];
            if(Body->GetBoneIndex(Bone)!=INDEX_NONE) Body->HideBoneByName(Bone,PBO_Term);
        }
    }
    const FVector Center=Body->GetBoneLocation(TEXT("spine_03"));
    const float GoreScale=GoreLevel==1?.65f:GoreLevel==3?1.35f:1.f;
    const float Intensity=FMath::Clamp(Spray*GoreScale,1.f,3.5f);
    const FName Branches[]={"upperarm_l","upperarm_r","thigh_l","thigh_r","head"};
    const int First=Wounds.Region<=ArenaTrauma::Head?int(Wounds.Region):int(Seed%4u);
    const int Limit=GoreLevel==1?1:(Strong?5:3);
    FRandomStream Scatter(int32(Seed^0x371dc2u));
    // Synthetic cuts are local to this burst. Keep issued hit IDs monotonic
    // across respawns, even if the original multicast was lost or delayed.
    // Reserve the first drops for an outward fan before the smaller
    // joint jets fill the capped per-body droplet pool.
    if(Strong && GoreLevel>=2){
        const int DropCount=GoreLevel==3?54:36;
        for(int I=0;I<DropCount;++I){
            const double Angle=I*2.399963;
            const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),Scatter.FRandRange(-.45f,.65f));
            const FVector Launch=Push*185.+Radial*Scatter.FRandRange(260.f,660.f)+FVector(0,0,130);
            Rig->SpawnDrop(Center,Launch,Scatter.FRandRange(1.6f,4.f),Scatter.FRandRange(8.f,23.f));
        }
    }
    TGuardValue<uint32> RestoreSequence(Rig->LastSequence,0u);
    uint32 Sequence=0;
    for(int J=0;J<5 && Rig->Removed.Num()<Limit;++J){
        // Step through both sides and heights before repeating a side.
        const int Index=(First+J*3)%5;
        const FName Joint=Branches[Index];
        if((Wounds.Missing&(1<<Index)) || Body->GetBoneIndex(Joint)==INDEX_NONE) continue;
        const FVector Point=Body->GetBoneLocation(Joint);
        ++Sequence;
        if(!Rig->PresentImpact({Joint,Point,Push,Intensity,Seed+Sequence*7919u,Sequence,true}) ||
           Rig->Flying.IsEmpty()) continue;
        const FVector Side=FVector::CrossProduct(FVector::UpVector,Push).GetSafeNormal();
        const FVector Toss=Push*Scatter.FRandRange(115.f,395.f)+
            Side*((Index&1)?1.:-1.)*Scatter.FRandRange(210.f,465.f)+
            FVector(0,0,Scatter.FRandRange(245.f,475.f));
        Rig->Flying.Last().Launch(Toss*(Strong?1.28:1.),Scatter.VRand()*9.);
    }
    const int GibCount=GoreLevel==1?6:GoreLevel==3?(Strong?40:24):(Strong?28:17);
    const int SoftCount=GoreLevel==1?0:GoreLevel==3?(Strong?32:20):(Strong?24:14);
    const int StainCount=GoreLevel==1?2:GoreLevel==3?(Strong?16:10):(Strong?12:7);
    Rig->Gibs(Center,GibCount,Strong?1.75f:1.5f);
    if(SoftCount>0) Rig->PresentElimination(Seed,SoftCount);
    else Rig->bEliminationPresented=true;
    if(Local) ArenaTrauma::Stain(Local,Center,Push,Seed,StainCount);
}
}

// A piece can outlive the original pawn's current life. Keep its contact
// mark on the viewer's bounded surface pool through ordinary respawns.
AImpactRig* AImpactRig::LandingMarks()
{
    auto* World=GetWorld();
    if(!World || LabMode || World->GetNetMode()==NM_DedicatedServer) return this;
    const auto* State=World->GetGameState<AArenaState>();
    if(!State || !State->bFromLobby || State->bLobbyOpen) return this;
    auto* PC=World->GetFirstPlayerController();
    auto* Viewer=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(Viewer) if(auto* Rack=ArenaTrauma::MarksFor(Viewer)) return Rack;
    return this;
}

// Snapshot opponents expose a skeletal hit target. Keep the unmodified,
// animated source available for traces and mask only this visual copy.
void ULabFragment::Follow(USkeletalMeshComponent* Source,uint8 Mask)
{
    SetWorldTransform(Source->GetComponentTransform());
    auto& Pose=GetEditableComponentSpaceTransforms();
    Pose=Source->GetComponentSpaceTransforms();
    for(int32 I=0;I<4;++I) if(Mask&(1<<I)){
        const FName Joint=ArenaTrauma::Bones[I];
        const int32 Index=GetBoneIndex(Joint);
        if(!Pose.IsValidIndex(Index)) continue;
        const FTransform Closed(FQuat::Identity,Pose[Index].GetLocation(),FVector::ZeroVector);
        for(int32 B=Index;B<Pose.Num();++B)
            if(B==Index || BoneIsChildOf(GetBoneName(B),Joint)) Pose[B]=Closed;
    }
    MarkRenderDynamicDataDirty();
    UpdateBounds();
}

void FArenaWounds::PresentGuide(AImpactRig* Rig,bool Down,float Now,float Spray,uint32 Seed) const
{
    if(!Serial || !Rig || !Rig->Body || Rig->GetNetMode()==NM_DedicatedServer || Rig->bEliminationPresented) return;
    const int Delta=Missing&~Rig->VisibleCuts;
    if(!Down && !Delta) return;
    auto* Body=Rig->Body.Get();
    auto* PC=Rig->GetWorld()->GetFirstPlayerController();
    auto* Local=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const int32 GoreLevel=Local?FMath::Clamp(Local->GorePreset,0,3):2;
    const FVector Push=Direction.IsNearlyZero()?FVector::ForwardVector:FVector(Direction);
    const bool Fresh=Now-At>=-.25f && Now-At<=.75f;
    if(Down){
        if(Rig->WoundedPose){
            Rig->WoundedPose->DestroyComponent();
            Rig->WoundedPose=nullptr;
            Body->SetHiddenInGame(false);
        }
        if(Fresh && GoreLevel>0) ArenaTrauma::PresentBurst(Rig,Local,*this,Push,Seed,Spray);
        else Rig->bEliminationPresented=true;
        return;
    }
    if(GoreLevel<2) return;
    if(!Body->GetSkeletalMeshAsset() || Body->GetComponentSpaceTransforms().IsEmpty()) return;
    if(!Rig->WoundedPose){
        auto* Copy=NewObject<ULabFragment>(Rig);
        Copy->SetCanEverAffectNavigation(false);
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->RegisterComponent();
        Copy->Capture(Body,Body->GetBoneName(0));
        Rig->WoundedPose=Copy;
        Body->SetHiddenInGame(true);
    }
    if(Fresh){
        for(uint8 I=0;I<4;++I) if(Delta&(1<<I))
            ArenaTrauma::LivePart(Rig,Body,I,Push,Energy>=2);
        if(Local) ArenaTrauma::Stain(Local,Body->GetBoneLocation(ArenaTrauma::Bones[FMath::Min(Region,ArenaTrauma::Core)]),Push,Seed+Serial,Energy>=2?4:2);
    }
    Rig->VisibleCuts=Missing;
    Rig->WoundedPose->Follow(Body,Missing);
}

void AArenaRunner::UpdateWounds(const AArenaState* State)
{
    using namespace ArenaTrauma;
    auto* Local=Viewer(this);
    if(!Local || !State || GetNetMode()==NM_DedicatedServer) return;
    // This pooled actor has no physics tick. Retire marks when their
    // receiver disappears, including a pane shattered later in the round.
    if(auto* Marks=ArenaStains.Get()) Marks->AdvanceDrops(0.f);
    if(SeenLife!=Wounds.Life){
        Restore(this);
        SeenHit=0;
        SeenLife=Wounds.Life;
    }
    const int32 GoreLevel=FMath::Clamp(Local->GorePreset,0,3);
    const bool Show=GoreLevel>0 && State->bFromLobby && State->Ready && !State->bLobbyOpen &&
        !Frozen && !State->FreezeGame();
    if(!Show){
        Restore(this);
        if(!State->bFromLobby || State->bLobbyOpen || GoreLevel==0){
            if(auto* Marks=ArenaStains.Get()) Marks->Destroy();
            ArenaStains.Reset();
        }
        SeenHit=Wounds.Serial;
        return;
    }
    if(!Wounds.Serial || Health<=0) return;
    const int DeltaMask=GoreLevel>=2?(Wounds.Missing & ~VisibleWounds):0;
    if(SeenHit==Wounds.Serial && !DeltaMask) return;
    const double Age=State->GetServerWorldTimeSeconds()-Wounds.At;
    const bool NewHit=SeenHit!=Wounds.Serial && Age>=-.25 && Age<=.55;
    SeenHit=Wounds.Serial;
    auto* VictimMesh=GetMesh();
    if(!VictimMesh || !VictimMesh->GetSkeletalMeshAsset()) return;
    auto* FX=WoundRig.Get();
    if(NewHit && !FX){
        FX=GetWorld()->SpawnActor<AImpactRig>();
        if(FX){
            FX->Origin=GetActorLocation();
            WoundRig=FX;
        }
    }
    const FVector Push=Wounds.Direction.IsNearlyZero()?-GetActorForwardVector():FVector(Wounds.Direction);
    const bool Strong=Wounds.Energy>=2;
    if(NewHit && FX){
        const uint32 Seed=uint32(Wounds.Life)*7919u+Wounds.Serial;
        FX->SetLifeSpan(DeltaMask || !FX->Flying.IsEmpty()?AArenaState::RemainsSeconds:3.f);
        FX->ImpactRandom.Initialize(int32(Seed));
        const FVector At=VictimMesh->GetBoneLocation(Bones[FMath::Min(Wounds.Region,Core)]);
        const float GoreScale=GoreLevel==1?.5f:GoreLevel==3?1.35f:1.f;
        const float Amount=FMath::Clamp(State->Rules.Spray*GoreScale,.6f,3.5f);
        FX->Spray(At,-Push,FMath::RoundToInt((DeltaMask?30:10)*Amount),Amount);
        if(DeltaMask) Stain(Local,At,Push,Seed,GoreLevel==3?(Strong?6:3):(Strong?4:2));
    }
    for(uint8 I=0;I<4;++I) if(DeltaMask&(1<<I)){
        if(VictimMesh->GetBoneIndex(Bones[I])==INDEX_NONE) continue;
        if(NewHit && FX) LivePart(FX,VictimMesh,I,Push,Strong);
        // Hiding a render branch is reversible. Never terminate the living
        // pawn's physics bodies, change its speed, aim, loadout or capsule.
        VictimMesh->HideBoneByName(Bones[I],PBO_None);
        VisibleWounds|=1<<I;
    }
}

void AArenaRunner::SetOutCollision(bool Out)
{
    auto* Capsule=GetCapsuleComponent();
    if(Out && !LiveCollision.IsSet()){
        LiveCollision=Capsule->GetCollisionEnabled();
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }else if(!Out && LiveCollision.IsSet()){
        Capsule->SetCollisionEnabled(LiveCollision.GetValue());
        LiveCollision.Reset();
    }
}

namespace ArenaTrauma
{
// Let the fragments make real contacts first. Keep the last rendered poses
// without continuing to solve chains, simulate capsules or tick animations.
void Settle(AImpactRig* Rig)
{
    for(auto& Piece:Rig->SoftPieces) Piece.Active=false;
    bool Moving=false;
    for(auto& Part:Rig->Flying){
        auto* Shape=Part.Rigid.Get();
        if(!Shape || !Shape->IsSimulatingPhysics()) continue;
        if(Shape->GetPhysicsLinearVelocity().SizeSquared()>FMath::Square(60.)){
            Moving=true;
            continue;
        }
        Shape->SetNotifyRigidBodyCollision(false);
        Shape->SetSimulatePhysics(false);
        Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if(Moving && Rig->GetLifeSpan()>AArenaState::RemainsSeconds-7.f){
        FTimerHandle Retry;
        Rig->GetWorldTimerManager().SetTimer(Retry,FTimerDelegate::CreateWeakLambda(Rig,[Rig]{ Settle(Rig); }),.25f,false);
        return;
    }
    // Don't leave a piece suspended if it fell out of the playable space.
    for(auto& Part:Rig->Flying) if(auto* Shape=Part.Rigid.Get();Shape && Shape->IsSimulatingPhysics()){
        if(auto* Mesh=Part.Part.Get()) Mesh->SetVisibility(false,true);
        Shape->DestroyComponent();
    }
    if(auto* Body=Rig->Body.Get()){
        Body->SetComponentTickEnabled(false);
        // Clearing individual bodies leaves the component's simulation flag
        // set. Disable both before removing collision from a settled ragdoll.
        Body->SetSimulatePhysics(false);
        Body->SetAllBodiesSimulatePhysics(false);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    for(auto& Drop:Rig->DropMeshes) if(IsValid(Drop)) Drop->SetVisibility(false);
    Rig->Drops.Reset();
    Rig->SetActorTickEnabled(false);
}
}

void AArenaState::RetireDebris(AImpactRig* Rig)
{
    if(!IsValid(Rig)) return;
    auto* World=Rig->GetWorld();
    if(!World || World->bIsTearingDown) return;
    auto* State=World->GetGameState<AArenaState>();
    if(!State || State->bLobbyOpen || World->GetNetMode()==NM_DedicatedServer ||
       (Rig->Flying.IsEmpty() && Rig->SoftPieces.IsEmpty())){
        Rig->Destroy();
        return;
    }
    if(auto* Body=Rig->Body.Get()){
        // A former snapshot opponent must never absorb another shot.
        Body->SetGenerateOverlapEvents(false);
        Body->SetCanEverAffectNavigation(false);
        Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
        Body->SetCollisionResponseToAllChannels(ECR_Ignore);
        Body->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
        Body->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
        if(!Rig->Fallen) Body->SetHiddenInGame(true);
    }
    if(Rig->WoundedPose) Rig->WoundedPose->SetHiddenInGame(true);
    auto& Queue=Rig->Body?State->Remains:State->LooseCuts;
    Queue.RemoveAll([](const TWeakObjectPtr<AImpactRig>& Item){ return !Item.IsValid(); });
    if(Queue.Num()>=RemainsLimit){
        Queue[0]->Destroy();
        Queue.RemoveAt(0);
    }
    Queue.Add(Rig);
    Rig->SetLifeSpan(RemainsSeconds);
    // Use the burst age because respawn delays vary between playlists.
    const float Age=Rig->SoftPieces.IsEmpty()?0.f:Rig->SoftPieces[0].Age;
    FTimerHandle Timer;
    World->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(Rig,
        [Rig]{ ArenaTrauma::Settle(Rig); }),FMath::Max(.01f,4.f-Age),false);
}

AImpactRig* AArenaState::NextBotRig(AImpactRig* Rig)
{
    if(Rig->GetNetMode()==NM_DedicatedServer || (Rig->Flying.IsEmpty() && Rig->SoftPieces.IsEmpty())) return Rig;
    auto* Next=Rig->GetWorld()->SpawnActor<AImpactRig>(Rig->GetClass());
    if(!Next) return Rig;
    Next->Origin=Rig->Origin;
    Next->Model=Rig->Model;
    Next->bRelay=Rig->bRelay;
    Next->Intensity=Rig->Intensity;
    RetireDebris(Rig);
    return Next;
}

void AArenaRunner::ClearFall()
{
    AArenaState::RetireDebris(FallRig);
    FallRig=nullptr;
}

void AArenaRunner::EndPlay(const EEndPlayReason::Type Reason)
{
    if(IsLocallyControlled()){
        ArenaAnnouncer::StopMusic();
        ArenaLanDiscovery::Shutdown();
    }
    ArenaTrauma::Restore(this);
    if(auto* Marks=ArenaStains.Get()) Marks->Destroy();
    ClearFall();
    ClearGrappleVisual();
    Super::EndPlay(Reason);
}

static void CopyArenaPose(AArenaRunner& Pawn,AImpactRig& RigRef,const AArenaPlayer& CardRef,const FVector& Location)
{
    auto* Rig=&RigRef;
    auto* Card=&CardRef;
    auto* Mesh=Pawn.GetMesh();
    auto Pose=Mesh->GetComponentTransform();
    Pose.AddToTranslation(Location-Pawn.GetActorLocation());
    Rig->Origin=Pose.GetLocation();
    Rig->bRelay=false;
    Rig->Rebuild();
    auto* Body=Rig->Body.Get();
    ArenaOpponent::Dress(Body,Card->RookStyle>=0?Card->RookStyle:Card->GetPlayerId(),Card->Team,true,nullptr,Mesh);
    Body->SetWorldTransform(Pose,false,nullptr,ETeleportType::TeleportPhysics);
    Body->SetCanEverAffectNavigation(false);
    Body->SetGenerateOverlapEvents(false);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    if(const auto* Locomotion=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance())){
        float ClipTime=0.f;
        if(auto* Clip=Locomotion->GetActiveClipAndTime(ClipTime)){
            Body->PlayAnimation(Clip,true);
            Body->SetPosition(ClipTime,false);
        }
    }else if(auto* Animation=Mesh->GetSingleNodeInstance()){
        if(auto* Clip=Animation->GetCurrentAsset()){
            Body->PlayAnimation(Clip,true);
            Body->SetPosition(Mesh->GetPosition(),false);
        }
    }
    Body->TickAnimation(0,false);
    Body->RefreshBoneTransforms();
}

void AArenaRunner::ScatterFrozenBody(const FVector& Center,const FVector& Direction,int32 Seed)
{
    auto* Card=Scorecard();
    if(!Card || !GetMesh()) return;
    auto* Rig=GetWorld()->SpawnActor<AImpactRig>();
    if(!Rig) return;
    LastIceRig=Rig;
    // Independent of the possessed pawn. An immediate round reset can move
    // that pawn across the arena while the fragments are still airborne.
    CopyArenaPose(*this,*Rig,*Card,Center-FVector(0,0,11));
    FArenaWounds Wipe;
    Wipe.Energy=3;
    Wipe.Region=ArenaTrauma::Core;
    FVector Push=Direction.GetSafeNormal2D();
    if(Push.IsNearlyZero()) Push=FVector::ForwardVector;
    ArenaTrauma::PresentBurst(Rig,ArenaTrauma::Viewer(this),Wipe,Push,uint32(Seed),2.6f);
    FRandomStream Scatter(Seed);
    const double Offset=Scatter.FRandRange(-PI,PI);
    int32 I=0;
    for(auto& Limb:Rig->Flying){
        const double Angle=Offset+I++*2.399963;
        const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
        Limb.Launch(Push*245.+Radial*Scatter.FRandRange(460.f,825.f)+
            FVector(0,0,Scatter.FRandRange(370.f,740.f)),Scatter.VRand()*15.);
    }
    Rig->Collapse(Push*480.+FVector(0,0,440));
    AArenaState::RetireDebris(Rig);
}

void AArenaRunner::UpdateFall(const AArenaState* State)
{
    // The runner remains possessed. Never turn its movement or hit capsule into
    // a physics body. An out-of-round spectator has no fall to replay.
    const bool Out=State && State->bFromLobby && State->Ready && !State->bLobbyOpen &&
        Health<=0 && !Frozen && !State->FreezeGame();
    if(!HasAuthority()) SetOutCollision(Out);
    if(Out!=bHiddenForFall){
        GetMesh()->SetHiddenInGame(Out,true);
        bHiddenForFall=Out;
    }
    if(!Out || FallExpires<=0 || State->GetServerWorldTimeSeconds()>=FallExpires){
        if(FallRig) ClearFall();
        if(!Out) PresentedFall=0;
        return;
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Viewer=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(PresentedFall==FallExpires) return;
    auto* Card=Scorecard();
    if(!Viewer || !Card || (State->TeamGame() && Card->Team<0)) return;
    ClearFall();
    // A newly relevant player may already have been out for several seconds.
    // Hide the eliminated pawn without replaying the original burst on late join.
    const double Remaining=FallExpires-State->GetServerWorldTimeSeconds();
    if(Remaining>6.25 || Remaining<5.25) return;
    auto* Rig=GetWorld()->SpawnActor<AImpactRig>();
    if(!Rig) return;
    PresentedFall=FallExpires;
    FallRig=Rig;
    CopyArenaPose(*this,*Rig,*Card,GetActorLocation());
    const uint32 Seed=uint32(Card->GetPlayerId())*7919u+uint32(FallExpires*100.);
    const FVector Push=FallDirection.IsNearlyZero()?-GetActorForwardVector():FVector(FallDirection);
    const bool Strong=Wounds.Energy>=2;
    ArenaTrauma::PresentBurst(Rig,Viewer,Wounds,Push,Seed,State->Rules.Spray);
    Rig->Collapse(Push*(Strong?380:180)+FVector(0,0,Strong?215:90));
}
