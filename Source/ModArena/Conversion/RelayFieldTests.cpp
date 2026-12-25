#include "RelayField.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "RelayMode.h"
#include "../ArenaAnimInstance.h"
#include "../ArenaLagComp.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayFieldTest,"ModArena.Cast.RelayField",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FRelayFieldTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<ARelayMode>();
    auto* State=World->SpawnActor<ARelayState>();
    if(!Mode || !State) return false;
    World->SetGameState(State);
    Mode->Match=State;
    State->GameModeClass=ARelayMode::StaticClass();
    State->Layout=TEXT("2Fort");
    State->Playlist=TEXT("CTF");
    State->Ready=State->bFromLobby=true;
    State->Flags.SetNum(2);
    auto Make=[&](uint8 Role,int32 Side,double X){
        auto* P=World->SpawnActor<ARelayRunner>(FVector(X,0,88),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!P || !Card) return static_cast<ARelayRunner*>(nullptr);
        Card->SetPlayerId(Mode->Players.Num()+1);
        Card->Team=Side;
        P->SetPlayerState(Card);
        P->Volume=0;
        P->Grace=P->Shield=0;
        P->RelayRole=Role;
        P->ResetKit();
        Mode->Players.Add(P);
        return P;
    };
    auto* Spy=Make(Relay::Spy,1,170.);
    auto* Scout=Make(Relay::Courier,0,0.);
    auto* Medic=Make(Relay::Mender,0,600.);
    if(!Spy || !Scout || !Medic) return false;
    Spy->ServerSelectDisguise(Relay::Count);
    TestEqual(TEXT("Invalid disguise rejected"),Spy->DisguiseTeam,-1);
    State->Flags[0].Carrier=Spy->Scorecard()->GetPlayerId();
    Spy->ServerToggleDisguise();
    Spy->ServerToggleFeign();
    TestTrue(TEXT("Carrier cannot hide"),Spy->DisguiseTeam<0 && !Spy->bFeigning);
    State->Flags[0].Carrier=-1;
    Spy->ServerSelectDisguise(Relay::Engineer);
    TestTrue(TEXT("Visual role leaves server team and role intact"),Spy->DisguiseRole==Relay::Engineer &&
        Spy->DisguiseTeam==0 && Spy->Scorecard()->Team==1 && Spy->RelayRole==Relay::Spy);

    auto* Wall=World->SpawnActor<AActor>();
    if(!Wall) return false;
    auto* Cover=NewObject<UBoxComponent>(Wall);
    Cover->InitBoxExtent(FVector(8,175,175));
    Cover->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Cover->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetRootComponent(Cover);
    Cover->RegisterComponent();
    Wall->SetActorLocation(FVector(85,0,88));
    TestEqual(TEXT("Solid cover blocks scan"),RelayField::Scan(*Mode,*Scout,900.),0);
    Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestEqual(TEXT("Outside contact range"),RelayField::Scan(*Mode,*Scout,120.),0);
    Mode->TickField(*Scout,1.);
    Spy->ServerToggleDisguise();
    TestTrue(TEXT("Scout forces reveal and lockout"),Spy->DisguiseTeam<0 && Spy->NextMaskAt>=4.);

    Spy->NextMaskAt=0.;
    Spy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Spy->ServerToggleFeign();
    TestTrue(TEXT("Feign immobilizes without killing"),Spy->bFeigning && Spy->MovementScale()==0.f && Spy->Health>0);
    State->Flags[0].Position=FVector(170,0,0);
    State->Flags[1].Position=FVector(2200,0,0);
    Mode->CaptureZones[1]=State->Flags[1].Position;
    Mode->CaptureRange[1]=110.f;
    Mode->UpdateObjectives(0.f);
    TestEqual(TEXT("Feigned spy cannot take flag"),State->Flags[0].Carrier,-1);
    auto* Mesh=Spy->GetMesh();
    Mesh->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
    Spy->UpdateFeign(.8f);
    Mesh->TickAnimation(.016f,false);
    Mesh->RefreshBoneTransforms();
    const auto Joint=[&](FName Name){return Mesh->GetBoneLocation(Name,EBoneSpaces::ComponentSpace);};
    const auto Head=Joint(TEXT("head"));
    const auto Knee=Joint(TEXT("calf_r"));
    TestTrue(TEXT("Head grounded behind hips and one flexed knee"),Head.Z<40. && Head.Z>0. &&
        Head.Y<-35. && Knee.Z>Joint(TEXT("foot_r")).Z+8.);
    FArenaLagComp::FBodyPose Body;
    Body.Capture(*Spy);
    TestTrue(TEXT("Feigned body participates in server rewind"),Body.Reacting && !Body.Bodies.IsEmpty());
    TestEqual(TEXT("Scout exposes feigned body"),RelayField::Scan(*Mode,*Scout,215.),1);
    Spy->UpdateFeign(.8f);
    TestTrue(TEXT("Movement restored after reveal"),!Spy->bFeigning && Spy->MovementScale()>0.f && Spy->bUseControllerRotationYaw);
    Spy->NextMaskAt=0.;
    Spy->ServerSelectDisguise(Relay::Mender);
    Mode->UpdateObjectives(0.f);
    TestTrue(TEXT("Flag pickup forcibly unmasks spy"),State->Flags[0].Carrier==Spy->Scorecard()->GetPlayerId() &&
        Spy->DisguiseTeam<0 && Spy->DisguiseRole==255);
    State->Flags[0].Carrier=-1;
    Spy->SetActorLocation(FVector(800,0,88));
    Spy->RelayWeaponSlot=1;
    Spy->ContactStartedAt=World->GetTimeSeconds()-.08;
    TestTrue(TEXT("Third-person knife follows accepted hit only"),Spy->ContactWeight()>.95f && Spy->ContactWeight(true)==0.f);
    Spy->LocalContactAt=World->GetTimeSeconds()-.19;
    TestTrue(TEXT("Owner recovery independent of confirmation"),Spy->ContactWeight(true)<.5f);
    Spy->RelayWeaponSlot=0;
    TestEqual(TEXT("Switching off knife cancels thrust"),Spy->ContactWeight(),0.f);

    Medic->RelayWeaponSlot=1;
    auto Tool=[&](){ Mode->MedicalContact(Medic,Medic->GetActorLocation(),-FVector::ForwardVector); };
    Scout->SetActorLocation(FVector(100,0,88));
    Scout->Health=55;
    Tool();
    TestEqual(TEXT("Out-of-range patient"),Scout->Health,55);
    Scout->SetActorLocation(FVector(470,0,88));
    Cover->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Wall->SetActorLocation(FVector(530,0,88));
    Tool();
    TestEqual(TEXT("Medical tool cannot pass wall"),Scout->Health,55);
    Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Scout->BurningUntil=Scout->InfectedUntil=Scout->SlowUntil=Scout->ConcussedUntil=30.f;
    Tool();
    TestTrue(TEXT("Aimed treatment heals and cures"),Scout->Health==85 && !Scout->BurningUntil &&
        !Scout->InfectedUntil && !Scout->SlowUntil && !Scout->ConcussedUntil);
    Tool(); Tool(); Tool();
    TestEqual(TEXT("Tool overheal cap"),Scout->Health,Scout->MaxHP()+25);
    Mode->TickField(*Scout,Scout->NextOverhealDecay+1.);
    TestEqual(TEXT("Overheal decays"),Scout->Health,Scout->MaxHP()+23);
    RelayField::Treat(*Scout,35,false,20.);
    TestEqual(TEXT("Pulse preserves existing overheal"),Scout->Health,Scout->MaxHP()+23);
    Scout->Scorecard()->Team=1;
    Scout->Grace=1.f;
    Tool();
    TestEqual(TEXT("Protected enemy immune"),Scout->InfectedUntil,0.f);
    Scout->Grace=0.f;
    Tool();
    TestTrue(TEXT("Enemy contact infects"),Scout->InfectedUntil>0.f && Scout->Infector.Get()==Medic);
    const double Due=Scout->NextInfectTick;
    RelayField::Infect(*Medic,*Scout,Due-.1,Due+9.);
    TestEqual(TEXT("Repeat contact cannot postpone damage"),Scout->NextInfectTick,Due);
    Spy->SetActorLocation(FVector(350,0,88));
    Mode->TickInfection(*Scout,Due);
    TestTrue(TEXT("Infection tick and bounded contagion"),Scout->Health==Scout->MaxHP()+17 &&
        Spy->InfectedUntil>0.f && Spy->InfectedUntil<=Scout->InfectedUntil && Spy->Infector.Get()==Medic);
    Spy->RelayRole=Relay::Weaver;
    Mode->ResetModeEffects(Spy,true);
    TestTrue(TEXT("Respawn restores kit and clears infection"),Spy->Health==Spy->MaxHP() &&
        Spy->RelayArmor==Spy->MaxArmor() && !Spy->InfectedUntil && !Spy->Infector.IsValid());
    Spy->Barrier=8;
    Spy->BarrierUntil=State->Elapsed+3.f;
    TestTrue(TEXT("Spend barrier before armor"),Mode->FilterDamage(Spy,28)==10 &&
        !Spy->Barrier && Spy->RelayArmor==Spy->MaxArmor()-10);
    return !HasAnyErrors();
}
#endif
