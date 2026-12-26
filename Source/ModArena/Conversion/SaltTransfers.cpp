#include "SaltRun.h"
#include "SaltShop.h"
#include "../ArenaCatalog.h"
#include "../ArenaCollector.h"
#include "../ArenaMechanism.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

ASaltRunState::ASaltRunState()
{
#if WITH_EDITOR
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=FParse::Param(FCommandLine::Get(),TEXT("SaltTransferProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltFollowProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltRejoinProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltSeriesNet"));
#endif
}

#if WITH_EDITOR
namespace SaltFollowProof {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
namespace SaltSeriesNet {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
namespace SaltRejoinProof {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
namespace SaltTransferProof {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
void ASaltRunState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltFollowProof")))
        SaltFollowProof::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltSeriesNet")))
        SaltSeriesNet::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltRejoinProof")))
        SaltRejoinProof::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltTransferProof")))
        SaltTransferProof::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
}
#endif

void ASaltRunState::OnRep_Drops()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    for(auto It=FloorModels.CreateIterator();It;++It){
        if(Drops.ContainsByPredicate([&](const FSaltDrop& D){return D.Id==It.Key();})) continue;
        if(IsValid(It.Value())){
            ArenaView::FMechanism::Remove(It.Value());
            It.Value()->DestroyComponent();
        }
        It.RemoveCurrent();
    }
    const auto Kits=ArenaCatalog::Rows(TEXT("salt"));
    for(const auto& D:Drops){
        if(FloorModels.Contains(D.Id) || !Kits.IsValidIndex(D.Kit) || D.Kit<1) continue;
        SetActorHiddenInGame(false);
        FloorModels.Add(D.Id,ArenaView::CreateDrop(this,Kits[D.Kit],D.Location));
    }
}

void ASaltRunState::SetCoreMarker(UStaticMeshComponent& Model,bool Armed,bool Pulse,bool Reduced)
{
    const int32 Slot=Model.GetMaterialIndex(TEXT("Ion"));
    if(Slot==INDEX_NONE) return;
    auto* Display=Cast<UMaterialInstanceDynamic>(Model.GetMaterial(Slot));
    if(!Display) Display=Model.CreateDynamicMaterialInstance(Slot);
    if(!Display) return;
    const FLinearColor Hue=Armed?FLinearColor(1.f,.003f,.001f):FLinearColor(.16f,.19f,.21f);
    const float Level=!Armed?1.f:Reduced?.7f:Pulse?2.6f:1.25f;
    Display->SetVectorParameterValue(TEXT("Tint"),Hue);
    Display->SetVectorParameterValue(TEXT("Signal"),FLinearColor(Hue.R*Level,Hue.G*Level,Hue.B*Level));
}

void ASaltRunState::OnRep_DefusalNet()
{
    if(GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender() || GUsingNullRHI) return;
    const bool bVisible=DefusalNet.bEnabled &&
        (DefusalNet.Phase==uint8(ESaltCorePhase::Dropped) ||
         DefusalNet.Phase==uint8(ESaltCorePhase::Planted) ||
         DefusalNet.Phase==uint8(ESaltCorePhase::Defusing));
    if(!bVisible)
    {
        if(IsValid(CoreModel)) CoreModel->SetVisibility(false);
        if(IsValid(CoreBlink)) CoreBlink->SetVisibility(false);
        return;
    }
    if(!IsValid(CoreModel))
    {
        UStaticMesh* C4Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pickups/Armory/SM_SaltC4158"));
        if(!C4Mesh) return;
        CoreModel=NewObject<UStaticMeshComponent>(this);
        CoreModel->SetMobility(EComponentMobility::Movable);
        CoreModel->SetStaticMesh(C4Mesh);
        CoreModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        CoreModel->SetGenerateOverlapEvents(false);
        CoreModel->SetCanEverAffectNavigation(false);
        CoreModel->SetCastShadow(true);
        CoreModel->SetWorldScale3D(FVector(1.15f));
        CoreModel->RegisterComponent();

        CoreBlink=NewObject<UPointLightComponent>(this);
        CoreBlink->SetMobility(EComponentMobility::Movable);
        CoreBlink->SetLightColor(FLinearColor(1.f,0.08f,0.04f));
        CoreBlink->SetIntensity(0.f);
        CoreBlink->SetAttenuationRadius(160.f);
        CoreBlink->SetCastShadows(false);
        CoreBlink->SetupAttachment(CoreModel);
        CoreBlink->SetRelativeLocation(FVector(0.f,0.f,10.f));
        CoreBlink->RegisterComponent();
    }
    FVector GroundLoc(DefusalNet.CoreLocation);
    GroundLoc.Z=FMath::Max(0.0,GroundLoc.Z-88.0);
    if(UWorld* World=GetWorld())
    {
        FHitResult Hit;
        // Saltworks builds solid floors on this state. The marker itself has no collision.
        FCollisionQueryParams Params(SCENE_QUERY_STAT(SaltC4Ground),false);
        // A carrier or defuser on the marker must never become its floor.
        for(TActorIterator<AArenaRunner> It(World);It;++It) Params.AddIgnoredActor(*It);
        if(World->LineTraceSingleByChannel(Hit,FVector(DefusalNet.CoreLocation)+FVector(0,0,10),
           FVector(DefusalNet.CoreLocation)-FVector(0,0,160),ECC_Visibility,Params))
        {
            GroundLoc=Hit.ImpactPoint;
        }
    }
    SetActorHiddenInGame(false);
    CoreModel->SetWorldLocation(GroundLoc);
    CoreModel->SetVisibility(true);
    if(IsValid(CoreBlink))
    {
        const bool bPlanted=DefusalNet.Phase==uint8(ESaltCorePhase::Planted) ||
            DefusalNet.Phase==uint8(ESaltCorePhase::Defusing);
        const float Rate=DefusalNet.FuseRemaining<10.f?18.f:8.f;
        const bool bPulse=bPlanted && FMath::Sin(DefusalNet.FuseRemaining*Rate)>0.f;
        const auto* PC=GetWorld()->GetFirstPlayerController();
        const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        const bool Reduced=!Viewer || Viewer->bReduced || Viewer->bStableView || Viewer->EffectsPreset==0;
        SetCoreMarker(*CoreModel,bPlanted,bPulse,Reduced);
        CoreBlink->SetIntensity(Reduced?0.f:(bPulse?42.f:0.f));
        CoreBlink->SetVisibility(bPlanted);
    }
}

void ASaltRunner::UpdateDefuseKit(const ASaltRunState* State)
{
    const auto* PC=Cast<APlayerController>(GetController());
    const auto* Card=Scorecard();
    const auto* Core=State?State->CoreModel.Get():nullptr;
    // The public core reports who is holding. Kit ownership stays private,
    // including on a listen server where the host knows every inventory.
    const bool Active=bHasDefuseKit && Health>0 && !bMenu && !bFrontTravel && !bBuyMenuOpen &&
        PC && PC->IsLocalController() && PC->GetPawn()==this && PC->GetViewTarget()==this &&
        State && !State->bLobbyOpen && State->ReconnectUntil<=0 && State->Winner<0 && State->Flow.Phase=="Live" &&
        State->DefusalNet.bEnabled && State->DefusalNet.Phase==uint8(ESaltCorePhase::Defusing) &&
        State->DefusalNet.DefuserId>=0 && Card && Card->GetPlayerId()==State->DefusalNet.DefuserId &&
        !Card->IsOnlyASpectator() && Card->Team==1-State->Attacking &&
        IsValid(Core) && Core->IsVisible() && Core->GetStaticMesh();
    if(Active && DefuseKitSite.IsSet() && DefuseKitSite.GetValue().Equals(Core->GetComponentLocation(),.1)) return;
    if(IsValid(DefuseKitModel)) DefuseKitModel->DestroyComponent();
    DefuseKitModel=nullptr;
    DefuseKitSite.Reset();
    if(!Active) return;

    // Pick once per hold. The pouch stays on the level as the defender
    // turns or steps around it. Never substitute a screen-space prop.
    const FVector Site=Core->GetComponentLocation();
    DefuseKitSite=Site;
    auto* Pouch=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pickups/Salt/Props/SM_Salt_DefuseKit"));
    if(!Pouch) return;
    const FBox Box=Pouch->GetBoundingBox();
    const FVector Half=Box.GetExtent();
    const FVector CoreHalf=Core->GetStaticMesh()->GetBoundingBox().GetExtent()*Core->GetComponentScale();
    const double Radius=CoreHalf.Size2D()+Half.Size2D()+2.;
    const FRotator Facing(0.,PC->GetControlRotation().Yaw,0.);
    const FVector Left=Facing.RotateVector(-FVector::RightVector);
    const FVector Ahead=Facing.Vector();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltKitSupport),false);
    for(TActorIterator<AArenaRunner> It(GetWorld());It;++It) Query.AddIgnoredActor(*It);
    for(const FVector& Direction:{Left,-Left,Ahead,-Ahead}){
        const FVector Base=Site+Direction*Radius;
        const auto Supported=[&](FVector Point){
            FHitResult Hit;
            const FVector Lift(0,0,3);
            return GetWorld()->LineTraceSingleByChannel(Hit,Point+Lift,Point-Lift,ECC_Visibility,Query) &&
                Hit.ImpactNormal.Z>.99 && FMath::Abs(Hit.ImpactPoint.Z-Base.Z)<.2;
        };
        const FVector X=Ahead*Half.X,Y=Left*Half.Y;
        if(!Supported(Base) || !Supported(Base+X+Y) || !Supported(Base+X-Y) ||
           !Supported(Base-X+Y) || !Supported(Base-X-Y)) continue;
        const FVector Center=Base+FVector(0,0,Half.Z+.25);
        if(GetWorld()->OverlapBlockingTestByChannel(Center,Facing.Quaternion(),ECC_Visibility,
            FCollisionShape::MakeBox(Half),Query)) continue;

        DefuseKitModel=NewObject<UStaticMeshComponent>(this);
        DefuseKitModel->SetMobility(EComponentMobility::Movable);
        DefuseKitModel->SetStaticMesh(Pouch);
        DefuseKitModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        DefuseKitModel->SetGenerateOverlapEvents(false);
        DefuseKitModel->SetCanEverAffectNavigation(false);
        DefuseKitModel->SetOnlyOwnerSee(true);
        DefuseKitModel->SetHiddenInSceneCapture(true);
        DefuseKitModel->SetCastShadow(false);
        DefuseKitModel->SetVisibleInRayTracing(false);
        DefuseKitModel->SetAffectDistanceFieldLighting(false);
        DefuseKitModel->SetAffectDynamicIndirectLighting(false);
        DefuseKitModel->SetWorldLocationAndRotation(Base-Facing.RotateVector(FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z)),Facing);
        DefuseKitModel->RegisterComponent();
        return;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltCoreArtTest,"ModArena.Gear.SignalCore",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltCoreArtTest::RunTest(const FString&)
{
    if(!FApp::CanEverRender() || GUsingNullRHI){
        AddWarning(TEXT("Signal core visual test requires a rendering client"));
        return true;
    }
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Core presentation world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ASaltRunState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    if(!TestTrue(TEXT("Core test viewer"),State && PC && Viewer)) return false;
    World->SetGameState(State);
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    auto& Net=State->DefusalNet;
    Net.bEnabled=true;
    Net.CoreLocation=FVector(340,310,88);
    using E=ESaltCorePhase;
    const auto Phase=[&](E P){ Net.Phase=uint8(P); State->OnRep_DefusalNet(); };
    Phase(E::Dropped);
    auto* Body=State->FindComponentByClass<UStaticMeshComponent>();
    auto* Light=State->FindComponentByClass<UPointLightComponent>();
    if(!TestTrue(TEXT("Reviewed nonblocking, grounded Signal Core"),Body && Light && Body->IsVisible() &&
        !Body->IsCollisionEnabled() && Body->GetStaticMesh() && Body->GetStaticMesh()->GetName()==TEXT("SM_SaltC4158") &&
        Body->GetComponentLocation().Equals(FVector(340,310,0),.01) &&
        Body->GetComponentScale().Equals(FVector(1.15),.001))) return false;
    const int32 Slot=Body->GetMaterialIndex(TEXT("Ion"));
    auto* Panel=Slot==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Slot));
    if(!TestNotNull(TEXT("Objective diamond"),Panel)) return false;
    const auto Tone=[Panel](){ return Panel->K2_GetVectorParameterValue(TEXT("Signal")); };
    const auto Tint=[Panel](){ return Panel->K2_GetVectorParameterValue(TEXT("Tint")); };
    TestTrue(TEXT("Dropped standby"),!Light->IsVisible() && Tone().Equals(FLinearColor(.16f,.19f,.21f)) && Tint().Equals(Tone()));
    auto* Floor=NewObject<UBoxComponent>(State);
    Floor->SetBoxExtent(FVector(100,100,10));
    Floor->SetWorldLocation(FVector(340,310,32));
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Floor->SetCollisionResponseToAllChannels(ECR_Block);
    Floor->RegisterComponent();
    Viewer->SetActorLocation(FVector(340,310,130));
    // Fallback would place the marker at 17, so only the floor trace can pass.
    Net.CoreLocation=FVector(340,310,105);
    Net.FuseRemaining=10.4f;
    Phase(E::Planted);
    TestTrue(TEXT("Marker rests on raised platform under carrier"),Body->GetComponentLocation().Equals(FVector(340,310,42),.1));
    TestTrue(TEXT("Armed pulse"),Light->IsVisible() && Light->Intensity>0 && Tone().R>2.f &&
        Tint().Equals(FLinearColor(1.f,.003f,.001f)));
    Net.FuseRemaining=10.f;
    Phase(E::Defusing);
    TestTrue(TEXT("Defuser cannot lift the marker"),FMath::IsNearlyEqual(Body->GetComponentLocation().Z,42.,.1));
    TestTrue(TEXT("Between pulses the defusing marker stays red"),Light->Intensity==0 && Tone().R>1.f && Tone().G<.1f);
    Viewer->bReduced=true;
    Net.FuseRemaining=10.4f;
    Phase(E::Planted);
    TestTrue(TEXT("Reduced marker stays red without light flash"),Light->Intensity==0 && FMath::IsNearlyEqual(Tone().R,.7f));
    for(auto P:{E::Defused,E::Detonated,E::Carried,E::Planting}){
        Phase(E::Dropped);
        TestTrue(TEXT("Disarmed standby clears the red base"),Tint().Equals(FLinearColor(.16f,.19f,.21f)));
        Phase(P);
        TestTrue(TEXT("Hide inactive objective"),!Body->IsVisible() && !Light->IsVisible());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltDefuseKitArtTest,"ModArena.Gear.DefuseKit",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltDefuseKitArtTest::RunTest(const FString&)
{
    if(!FApp::CanEverRender() || GUsingNullRHI){
        AddWarning(TEXT("Defuse kit visual test requires a rendering client"));
        return true;
    }
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Kit presentation world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ASaltRunState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<ASaltRunner>(FVector(240,310,140),FRotator::ZeroRotator);
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!TestTrue(TEXT("Kit viewer"),State && PC && Viewer && Card)) return false;
    World->SetGameState(State);
    State->Flow.Phase="Live";
    State->Attacking=0;
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    PC->SetControlRotation(FRotator::ZeroRotator);
    Card->SetPlayerId(20);
    Card->Team=1;
    Viewer->SetPlayerState(Card);
    Viewer->Health=100;
    auto* Floor=NewObject<UBoxComponent>(State);
    Floor->SetBoxExtent(FVector(160,100,10));
    Floor->SetWorldLocation(FVector(340,310,32));
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Floor->SetCollisionResponseToAllChannels(ECR_Block);
    Floor->RegisterComponent();
    auto& Net=State->DefusalNet;
    Net.bEnabled=true;
    Net.CoreLocation=FVector(340,310,130);
    Net.FuseRemaining=28.f;
    using E=ESaltCorePhase;
    const auto Show=[&](E Phase,int32 Id=20){
        Net.Phase=uint8(Phase);
        Net.DefuserId=Id;
        State->OnRep_DefusalNet();
        Viewer->UpdateDefuseKit(State);
        return Viewer->DefuseKitModel.Get();
    };
    TestNull(TEXT("Standard defuse has no pouch"),Show(E::Defusing));
    Viewer->bHasDefuseKit=true;
    TestNull(TEXT("Purchase alone does not reveal a kit"),Show(E::Planted));
    auto* Bag=Show(E::Defusing);
    if(!TestTrue(TEXT("Private stock PBR pouch"),Bag && Bag->IsRegistered() && Bag->IsVisible() &&
        Bag->GetOwner()==Viewer && Bag->bOnlyOwnerSee && !Bag->GetIsReplicated() &&
        !Bag->IsCollisionEnabled() && !Bag->GetGenerateOverlapEvents() && !Bag->CastShadow &&
        Bag->GetStaticMesh() && Bag->GetStaticMesh()->GetName()==TEXT("SM_Salt_DefuseKit") &&
        Bag->GetMaterial(0) && Bag->GetMaterial(0)->GetName()==TEXT("MI_Salt_DefuseKit"))) return false;
    const auto Pose=Bag->GetComponentTransform();
    const auto Bounds=Bag->GetStaticMesh()->GetBoundingBox().TransformBy(Pose);
    TestTrue(TEXT("Grounded left of core on raised deck"),FMath::IsNearlyEqual(Bounds.Min.Z,42.,.01) &&
        Bounds.Max.Y<310.-7.02*1.15 && Bounds.Min.Y>210.);
    PC->SetControlRotation(FRotator(-35,80,0));
    Viewer->bReduced=true;
    TestTrue(TEXT("Turning and reduced FX keep the same resting pose"),
        Show(E::Defusing)==Bag && Bag->GetComponentTransform().Equals(Pose,.001));
    TestTrue(TEXT("Handoff destroys the old component"),!Show(E::Defusing,21) && !IsValid(Bag));
    TestNotNull(TEXT("Return to owner"),Show(E::Defusing));
    TestNull(TEXT("Release clears kit"),Show(E::Planted));
    Card->Team=0;
    TestNull(TEXT("Attacker never gets a kit model"),Show(E::Defusing));
    Card->Team=1;
    PC->SetViewTarget(State);
    TestNull(TEXT("Alternate camera hides kit"),Show(E::Defusing));
    PC->SetViewTarget(Viewer);
    TestNotNull(TEXT("Resume owner view"),Show(E::Defusing));
    Viewer->Health=0;
    TestNull(TEXT("Death clears kit before state update"),Show(E::Defusing));
    Viewer->Health=100;
    for(auto End:{E::Defused,E::Detonated,E::Carried}){
        TestNotNull(TEXT("New active defuse"),Show(E::Defusing));
        TestNull(TEXT("Resolved or reset"),Show(End));
    }
    Floor->SetBoxExtent(FVector(16,12,10));
    TestNull(TEXT("No floating kit on a narrow ledge"),Show(E::Defusing));
    return !HasAnyErrors();
}
#endif

void ASaltRunState::ClearDrops()
{
    if(Drops.IsEmpty()) return;
    Drops.Reset();
    OnRep_Drops();
    ForceNetUpdate();
}

namespace
{
static FCollisionQueryParams SaltTrace(const ASaltRunState& State,const ASaltRunner& P)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltTransfer),false,&P);
    for(const auto& Card:State.PlayerArray) if(Card && Card->GetPawn()) Query.AddIgnoredActor(Card->GetPawn());
    return Query;
}

static double SaltDistanceSquared(const ASaltRunner& P,const FSaltDrop& D)
{
    const double Below=P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-SaltShop::Hover;
    return FVector::DistSquared(P.GetActorLocation()-FVector(0,0,Below),D.Location);
}

static bool SaltVisible(const ASaltRunState& State,const ASaltRunner& P,const FSaltDrop& D)
{
    return !P.GetWorld()->LineTraceTestByChannel(P.GetActorLocation(),D.Location,ECC_Visibility,SaltTrace(State,P));
}
}

const FSaltDrop* ASaltRunState::Nearest(const ASaltRunner& Player) const
{
    const FSaltDrop* Best=nullptr;
    double Limit=FMath::Square(double(SaltShop::PickupRadius));
    for(const auto& D:Drops){
        const double Dist=SaltDistanceSquared(Player,D);
        if(Dist>Limit || (Best && Dist==Limit && D.Id>Best->Id) || !SaltVisible(*this,Player,D)) continue;
        Best=&D;
        Limit=Dist;
    }
    return Best;
}

// A swap reuses the floor position, never the identity. A second request
// for the original item must fail even if it arrives in the same tick.
bool ASaltRunState::Publish(ASaltRunner& P,const FSaltDrop* Taken)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    if(!Mode || !HasAuthority()) return false;
    if(!Taken && (!P.Kit || SaltShop::IsKnifeKit(P.Kit))) return false;
    P.SaveActiveSlotAmmo();
    const int32 IncomingKit=Taken?Taken->Kit:INDEX_NONE;
    const bool bIncomingPrimary=Taken && SaltShop::IsPrimaryKit(IncomingKit);
    const bool bIncomingSidearm=Taken && SaltShop::IsSidearmKit(IncomingKit);
    int32 Old=0;
    FSaltAmmo OldAmmo;
    if(Taken){
        if(bIncomingPrimary){
            Old=P.PrimaryKit!=INDEX_NONE?P.PrimaryKit:0;
            OldAmmo=P.PrimaryAmmo;
        }else if(bIncomingSidearm){
            Old=P.SidearmKit!=0?P.SidearmKit:0;
            OldAmmo=P.SidearmAmmo;
        }else{
            Old=P.Kit;
            OldAmmo=P.Ammo;
        }
    }else{
        Old=P.Kit;
        OldAmmo=P.Ammo;
    }
    const int32 Next=Taken?IncomingKit:0;
    // Taken points inside Drops and may be overwritten by this swap.
    const FSaltAmmo Incoming=Taken?Taken->Ammo:P.StowedStarter;
    if(Taken && Incoming.Kit!=Next) return false;
    if(!Taken && OldAmmo.Kit!=Old) return false;
    FSaltDrop Replacement;
    if(Old){
        if(LastDrop==MAX_int32) return false;
        if(Taken) Replacement.Location=Taken->Location;
        else{
            if(Drops.Num()>=SaltShop::MaxDrops) return false;
            FHitResult Floor;
            const FVector Start=P.GetActorLocation();
            if(!GetWorld()->LineTraceSingleByChannel(Floor,Start,Start-FVector(0,0,3000),ECC_Visibility,SaltTrace(*this,P))
               || Floor.ImpactNormal.Z<.5f) return false;
            Replacement.Location=Floor.ImpactPoint+FVector(0,0,SaltShop::Hover);
        }
        Replacement.Kit=Old;
        Replacement.Ammo=OldAmmo;
        Replacement.Ammo.Cancel();
        Replacement.Id=++LastDrop;
    }
    if(Taken){
        const int32 Slot=int32(Taken-Drops.GetData());
        if(Old) Drops[Slot]=Replacement;
        else Drops.RemoveAt(Slot);
    }else Drops.Add(Replacement);
    if(Taken){
        if(bIncomingPrimary){
            if(P.ActiveSlot!=0) P.PreviousSlot=P.ActiveSlot;
            P.PrimaryKit=Next;
            P.PrimaryAmmo=Incoming;
            P.PrimaryPaidThisRound=0;
            P.ActiveSlot=0;
            P.Kit=Next;
            P.Ammo=Incoming;
        }else if(bIncomingSidearm){
            if(P.ActiveSlot!=1) P.PreviousSlot=P.ActiveSlot;
            P.SidearmKit=Next;
            P.SidearmAmmo=Incoming;
            if(P.SidearmKit==0) P.StowedStarter=Incoming;
            P.SidearmPaidThisRound=0;
            P.ActiveSlot=1;
            P.Kit=Next;
            P.Ammo=Incoming;
        }else{
            P.Kit=Next;
            P.Ammo=Incoming;
        }
    }else{
        if(SaltShop::IsPrimaryKit(Old)){
            P.PreviousSlot=1;
            P.PrimaryKit=INDEX_NONE;
            P.PrimaryPaidThisRound=0;
            P.ActiveSlot=1;
            P.Kit=P.SidearmKit;
            P.Ammo=P.SidearmAmmo.Kit==P.SidearmKit?P.SidearmAmmo:P.StowedStarter;
            if(P.Ammo.Kit!=P.Kit) P.Ammo.Equip(P.Kit);
            P.SidearmAmmo=P.Ammo;
            if(P.SidearmKit==0) P.StowedStarter=P.SidearmAmmo;
        }else{
            P.SidearmKit=0;
            P.SidearmPaidThisRound=0;
            P.ActiveSlot=1;
            P.Kit=0;
            P.Ammo=P.StowedStarter;
            if(P.Ammo.Kit!=0) P.Ammo.Equip(0);
            P.SidearmAmmo=P.Ammo;
            P.StowedStarter=P.SidearmAmmo;
        }
    }
    if(P.Health>0 && !P.ThrowingGrenade()) P.Ammo.Advance(GetServerWorldTimeSeconds());
    P.bCarriedKit=(P.PrimaryKit!=INDEX_NONE) || (P.SidearmKit!=0);
    if(Old) Mode->Record(TEXT("salt.drop"),&P,Old);
    if(Next) Mode->Record(TEXT("salt.take"),&P,Next);
    P.ForceNetUpdate();
    OnRep_Drops();
    ForceNetUpdate();
    return true;
}

void ASaltRunner::ServerTransfer_Implementation(int32 DropId,int32 Phase)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!Mode || !State || !Mode->Players.Contains(this) || !Scorecard()) return;
    const bool bAllowPhase=State->Flow.Phase=="Buy" || Mode->AllowContact(this);
    if(Phase!=State->Flow.Serial || State->Winner>=0 || !bAllowPhase)
        return ShopReply(TEXT("Round changed"));
    if(Health<=0 || (State->Flow.Phase=="Live" && !bPlayedRound) || Scorecard()->IsOnlyASpectator() || !FMath::IsWithinInclusive(Scorecard()->Team,0,1))
        return ShopReply(TEXT("Active players only"));
    if(!DropId){
        if(!Kit || SaltShop::IsKnifeKit(Kit)) return ShopReply(TEXT("Keep your starter"));
        return ShopReply(State->Publish(*this)?TEXT("Dropped"):TEXT("Cannot drop here"));
    }
    const auto* Item=State->Drops.FindByPredicate([DropId](const FSaltDrop& D){return D.Id==DropId;});
    if(!Item) return ShopReply(TEXT("Item gone"));
    if(SaltDistanceSquared(*this,*Item)>FMath::Square(double(SaltShop::PickupRadius))) return ShopReply(TEXT("Too far away"));
    if(!SaltVisible(*State,*this,*Item)) return ShopReply(TEXT("Path blocked"));
    if(State->Nearest(*this)!=Item) return ShopReply(TEXT("Closer item first"));
    const bool Swap=(SaltShop::IsPrimaryKit(Item->Kit) && PrimaryKit!=INDEX_NONE) ||
        (SaltShop::IsSidearmKit(Item->Kit) && SidearmKit!=0);
    if(!State->Publish(*this,Item)) return ShopReply(TEXT("Cannot swap here"));
    ShopReply(Swap?TEXT("Swapped"):TEXT("Collected"));
}
