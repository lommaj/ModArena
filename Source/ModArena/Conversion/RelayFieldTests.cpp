#include "RelayField.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "RelayMode.h"
#include "RelayBuildables.h"
#include "GameFramework/PlayerController.h"
#include "../Fortress.h"
#include "../ArenaInstance.h"
#include "../ArenaAnimInstance.h"
#include "../ArenaLagComp.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayToolOutcomesTest,"ModArena.Cast.RelayToolOutcomes",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FRelayToolOutcomesTest::RunTest(const FString&)
{
    using E=Relay::EToolOutcome;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<ARelayMode>();
    auto* State=World->SpawnActor<ARelayState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Owner=World->SpawnActor<ARelayRunner>(FVector(0,0,88),FRotator::ZeroRotator);
    auto* Patient=World->SpawnActor<ARelayRunner>(FVector(130,0,88),FRotator::ZeroRotator);
    auto* Gun=World->SpawnActor<ARelayBuildable>(FVector(0,130,88),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    if(!Mode || !State || !PC || !Owner || !Patient || !Gun || !Local || !Other) return false;
    World->SetGameState(State);
    Mode->Match=State;
    State->GameModeClass=ARelayMode::StaticClass();
    State->Layout=TEXT("2Fort");
    State->Playlist=TEXT("CTF");
    State->Ready=State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Warmup=0;
    State->Winner=-1;
    State->Flags.SetNum(2);
    PC->SetAsLocalPlayerController();
    PC->Possess(Owner);
    Local->Team=Other->Team=Gun->Team=0;
    Local->SetPlayerId(1);
    Other->SetPlayerId(2);
    Owner->SetPlayerState(Local);
    Patient->SetPlayerState(Other);
    Mode->Players.Add(Owner);
    Mode->Players.Add(Patient);
    Owner->RelayRole=Relay::Engineer;
    Patient->RelayRole=Relay::Courier;
    Owner->ResetKit();
    Patient->ResetKit();
    Owner->RelayWeaponSlot=1;
    Owner->Volume=Patient->Volume=0.f;
    Owner->Grace=Patient->Grace=Owner->Shield=Patient->Shield=0.f;
    auto Check=[&](const TCHAR* Label,E Expected,FVector Aim){
        const double Predicted=Owner->LocalContactAt;
        TestTrue(Label,Mode->PlayConversionAction(Owner,false,Owner->GetActorLocation(),Aim));
        E Outcome=E::None;
        const float Level=Owner->ToolPulse(Outcome);
        TestTrue(Label,Outcome==Expected && FMath::IsNearlyEqual(Level,Expected==E::None?0.f:1.f));
        TestTrue(TEXT("No victim cue or second predicted swing"),
            Patient->ToolPulse(Outcome)==0.f && Outcome==E::None && Owner->LocalContactAt==Predicted);
    };
    const FVector Structure=FVector::RightVector,Person=FVector::ForwardVector;
    Owner->Metal=200;
    Gun->Health=125;
    Gun->Ammo=0;
    Gun->ReadyAt=30.;
    Check(TEXT("Unfinished sentry stays dark"),E::None,Structure);
    Gun->ReadyAt=0.;
    Check(TEXT("Repair precedes supply"),E::Repair,Structure);
    Check(TEXT("Supply precedes upgrade"),E::Resupply,Structure);
    TestTrue(TEXT("Accepted work consumes real metal"),Owner->Metal==175 && Gun->Health==150 && Gun->Ammo==40);
    Gun->UpgradeProgress=150;
    Check(TEXT("Partial upgrade"),E::Progress,Structure);
    Check(TEXT("Actual level change"),E::LevelUp,Structure);
    TestTrue(TEXT("Level changed with real payment"),Gun->Level==2 && !Gun->UpgradeProgress && Owner->Metal==125);
    Owner->Metal=0;
    Check(TEXT("No payment, no cue"),E::None,Structure);
    Check(TEXT("Friendly barrier"),E::Barrier,Person);
    Check(TEXT("Empty swing clears prior success"),E::None,-Person);
    Check(TEXT("Partial barrier refill"),E::Barrier,Person);
    Check(TEXT("Full barrier"),E::None,Person);
    TestEqual(TEXT("Barrier cap unchanged"),int32(Patient->Barrier),25);

    Owner->RelayRole=Relay::Mender;
    Patient->Health=55;
    Check(TEXT("Restore"),E::Heal,Person);
    Check(TEXT("Cross full health"),E::Overheal,Person);
    Check(TEXT("Overheal to cap"),E::Overheal,Person);
    Check(TEXT("Full and healthy"),E::None,Person);
    Patient->SlowUntil=30.f;
    Check(TEXT("Cure even at cap"),E::Cure,Person);
    TestTrue(TEXT("No change to cap or cure"),Patient->Health==125 && Patient->SlowUntil==0.f);
    Other->Team=1;
    Patient->Grace=1.f;
    Check(TEXT("Protected target"),E::None,Person);
    Patient->Grace=0.f;
    Check(TEXT("Accepted debuff"),E::Debuff,Person);
    E Outcome=E::None;
    Owner->LastToolAt-=.14;
    TestTrue(TEXT("Halfway through owner pulse"),
        FMath::IsNearlyEqual(Owner->ToolPulse(Outcome),.5f,.001f) && Outcome==E::Debuff);
    Owner->LastToolAt-=.15;
    TestTrue(TEXT("Expiry clears outcome"),Owner->ToolPulse(Outcome)==0.f && Outcome==E::None);
    Owner->ClientToolOutcome(uint8(E::Repair),0);
    TestTrue(TEXT("Late wrench confirmation cannot light injector"),Owner->ToolPulse(Outcome)==0.f);
    Owner->ClientToolOutcome(uint8(E::Heal),0);
    Owner->ServerSelectWeaponSlot(0);
    Owner->ServerSelectWeaponSlot(1);
    TestTrue(TEXT("Switch does not replay a success"),Owner->ToolPulse(Outcome)==0.f && Outcome==E::None);
    // Exercise the same owner RPC as network play. Two predictions in a
    // single frame are distinct even if their local timestamps are equal.
    const int32 FirstId=Owner->PredictToolContact();
    const int32 SecondId=Owner->PredictToolContact();
    TestTrue(TEXT("Distinct nonzero contact IDs"),FirstId>0 && SecondId>0 && FirstId!=SecondId);
    Owner->ClientToolOutcome(uint8(E::Heal),FirstId);
    TestTrue(TEXT("Late success cannot light newer swing"),Owner->ToolPulse(Outcome)==0.f);
    Owner->ClientToolOutcome(uint8(E::None),SecondId);
    Owner->ClientToolOutcome(uint8(E::Heal),SecondId);
    TestTrue(TEXT("A miss consumes its own ID"),Owner->ToolPulse(Outcome)==0.f);
    const int32 CurrentId=Owner->PredictToolContact();
    Owner->ClientToolOutcome(uint8(E::Cure),CurrentId);
    Owner->ClientToolOutcome(uint8(E::None),FirstId);
    Owner->ClientToolOutcome(uint8(E::Debuff),CurrentId);
    TestTrue(TEXT("Late miss and duplicate leave cure intact"),Owner->ToolPulse(Outcome)>0.f && Outcome==E::Cure);
    const int32 ExpiredId=Owner->PredictToolContact();
    Owner->LocalContactAt-=.29;
    Owner->ClientToolOutcome(uint8(E::Heal),ExpiredId);
    TestTrue(TEXT("Expired contact stays dark"),Owner->ToolPulse(Outcome)==0.f);
    const int32 OldLife=Owner->PredictToolContact();
    ++Owner->Wounds.Life;
    Owner->ClientToolOutcome(uint8(E::Heal),OldLife);
    TestTrue(TEXT("Old life stays dark"),Owner->ToolPulse(Outcome)==0.f);
    const int32 OldSlot=Owner->PredictToolContact();
    Owner->ServerSelectWeaponSlot(0);
    Owner->ServerSelectWeaponSlot(1);
    Owner->ClientToolOutcome(uint8(E::Heal),OldSlot);
    TestTrue(TEXT("Late return after re-equip stays dark"),Owner->ToolPulse(Outcome)==0.f);
    Owner->RelayRole=Relay::Engineer;
    Owner->NextToolId=MAX_int32;
    const int32 Wrapped=Owner->PredictToolContact();
    TestEqual(TEXT("Rollover skips the untagged ID"),Wrapped,1);
    Owner->ClientToolOutcome(uint8(E::Repair),Wrapped);
    TestTrue(TEXT("Fresh wrench outcome accepted"),Owner->ToolPulse(Outcome)>0.f && Outcome==E::Repair);

    // A shared cooldown increase alone is insufficient for the pistol display.
    Mode->Fortress=MakeShared<FFortressMap>();
    Owner->ServerSelectWeaponSlot(0);
    const double CastTime=State->GetServerWorldTimeSeconds();
    Patient->RelayRole=Relay::Weaver;
    Owner->ReadyAt=State->Elapsed+Relay::Cooldown-1.f;
    Mode->AlternateContact(Patient,Owner);
    TestTrue(TEXT("Enemy counter reaches the same deadline without a signal"),
        Owner->ReadyAt==State->Elapsed+Relay::Cooldown && Owner->RailSupportPulse(CastTime)==0.f);
    Owner->ReadyAt=0.f;
    Owner->Barrier=25;
    Owner->BarrierUntil=State->Elapsed+5.f;
    Mode->Support(Owner);
    TestTrue(TEXT("No benefit leaves the signal and cooldown idle"),
        Owner->SupportReady() && Owner->RailSupportPulse(CastTime)==0.f);
    Owner->Barrier=0;
    Other->Team=0;
    Patient->RelayRole=Relay::Courier;
    Patient->ReadyAt=State->Elapsed+8.f;
    Mode->Support(Owner);
    // The Engineer is also a recipient when the personal shield needs filling.
    // The existing recharge then shortens the newly started cooldown by 3 s.
    TestEqual(TEXT("Actual personal shield"),int32(Owner->Barrier),25);
    TestEqual(TEXT("Personal shield duration"),Owner->BarrierUntil,State->Elapsed+5.f);
    TestEqual(TEXT("Self included in recharge"),Owner->ReadyAt,State->Elapsed+Relay::Cooldown-3.f);
    TestEqual(TEXT("Teammate recharge"),Patient->ReadyAt,State->Elapsed+5.f);
    TestEqual(TEXT("Recipient receives no rail light"),Patient->RailSupportPulse(CastTime),0.f);
    TestTrue(TEXT("Accepted support lights the owner's rail cell"),
        FMath::IsNearlyEqual(Owner->RailSupportPulse(CastTime),1.f,.001f));
    TestTrue(TEXT("Support pulse uses server age, including late receipt"),
        FMath::IsNearlyEqual(Owner->RailSupportPulse(CastTime+.21),.5f,.001f) &&
        Owner->RailSupportPulse(CastTime+.43)==0.f);
    Owner->ServerSelectWeaponSlot(1);
    Owner->ReadyAt=0.f;
    Owner->Barrier=0;
    Mode->Support(Owner);
    Owner->ServerSelectWeaponSlot(0);
    TestTrue(TEXT("Switch plus a real Wrench-slot cast cannot replay a pistol signal"),
        Owner->Barrier==25 && Owner->RailSupportPulse(CastTime)==0.f);
    // A full personal shield excludes the caster. Only a teammate needs aid.
    Owner->ReadyAt=0.f;
    Patient->ReadyAt=State->Elapsed+8.f;
    Mode->Support(Owner);
    TestEqual(TEXT("Ally-only cast spends the full cooldown"),Owner->ReadyAt,State->Elapsed+Relay::Cooldown);
    TestEqual(TEXT("Ally-only cast grants recharge"),Patient->ReadyAt,State->Elapsed+5.f);
    TestTrue(TEXT("Fresh primary-slot cast"),Owner->RailSupportPulse(CastTime)>0.f);
    Owner->ResetKit();
    TestTrue(TEXT("Kit reset clears the signal and retains the cooldown"),
        !Owner->SupportReady() && Owner->RailSupportPulse(CastTime)==0.f);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFortressStagesAndElevatorsTest,"ModArena.Fortress.StagesAndElevators",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFortressStagesAndElevatorsTest::RunTest(const FString&)
{
    // (a) Dustbowl attackerTeam=1 Blue capture, setup-gate lift, and advancing spawns.
    {
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        if(!TestNotNull(TEXT("Dustbowl world"),World)) return false;
        ON_SCOPE_EXIT { World->DestroyWorld(false); };
        World->InitializeActorsForPlay(FURL());
        auto* Mode=World->SpawnActor<ARelayMode>();
        auto* State=World->SpawnActor<ARelayState>();
        if(!TestNotNull(TEXT("Dustbowl RelayMode"),Mode) || !TestNotNull(TEXT("Dustbowl RelayState"),State)) return false;
        World->SetGameState(State);
        State->GameModeClass=ARelayMode::StaticClass();
        Mode->Match=State;
        State->Layout=TEXT("Dustbowl");
        State->Playlist=TEXT("AD");
        State->Ready=State->bFromLobby=true;
        State->bLobbyOpen=false;
        State->Winner=-1;
        State->Warmup=0;

        Mode->Fortress=MakeShared<FFortressMap>();
        if(!TestTrue(TEXT("Load Dustbowl.map.json"),FFortressMap::Load(TEXT("Dustbowl"),*Mode->Fortress))) return false;
        TestEqual(TEXT("Dustbowl attackerTeam is Blue (1)"),Mode->Fortress->AttackerTeam,1);
        TestTrue(TEXT("Build Dustbowl fortress"),State->BuildFortress());

        auto* Motion=State->FindComponentByClass<UFortressMotion>();
        if(!TestNotNull(TEXT("Dustbowl registers UFortressMotion"),Motion)) return false;
        TestTrue(TEXT("Stage 0 setup starts active (30s)"),Motion->IsStageInSetup(0) && FMath::IsNearlyEqual(Motion->SetupRemaining,30.f));
        TestEqual(TEXT("Stage 0 gate closed initially"),Motion->GetGateOpenAlpha(0),0.f);

        // Verify tagged gates exist for stages 0, 1, 2.
        for(int32 S=0;S<3;++S){
            const FName Tag(*FString::Printf(TEXT("FortressStageGate_%d"),S));
            const bool Found=Motion->StageGates.ContainsByPredicate([Tag](const auto& G){
                return G.Mesh.IsValid() && G.Mesh->ComponentHasTag(Tag);
            });
            TestTrue(FString::Printf(TEXT("Found tagged gate %s"),*Tag.ToString()),Found);
        }

        // Seed ControlPoints mirroring ArenaObjectives.cpp initialization.
        State->ControlPoints.Reset();
        for(int32 I=0;I<Mode->Fortress->ControlPoints.Num();++I){
            const int32 StageAtk=Mode->StageAttackerTeam(I);
            FArenaControlPoint CP;
            CP.Label=Mode->Fortress->ControlPoints[I].Label;
            CP.Position=Mode->Fortress->ControlPoints[I].Position;
            CP.OwnerTeam=1-StageAtk;
            CP.Radius=Mode->Fortress->ControlPoints[I].Radius;
            CP.Stage=uint8(I);
            State->ControlPoints.Add(CP);
        }
        TestEqual(TEXT("Stage 0 attacker team is Blue"),Mode->StageAttackerTeam(0),1);
        TestEqual(TEXT("Initial active stage is 0"),Mode->ActiveStageIndex(),0);

        FActorSpawnParameters RunnerSpawn;
        RunnerSpawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Blue=World->SpawnActor<ARelayRunner>(State->ControlPoints[0].Position+FVector(0,0,92),FRotator::ZeroRotator,RunnerSpawn);
        auto* BlueCard=World->SpawnActor<AArenaPlayer>();
        if(!TestNotNull(TEXT("Blue runner"),Blue) || !TestNotNull(TEXT("Blue card"),BlueCard)) return false;
        BlueCard->Team=1;
        BlueCard->SetPlayerId(601);
        Blue->SetPlayerState(BlueCard);
        Blue->Slot=0;
        Blue->Health=100;
        Mode->Players.Add(Blue);

        // While setup is active, capture progress does not advance.
        Mode->AdvanceMode(1.f);
        TestEqual(TEXT("No capture during setup"),State->ControlPoints[0].CaptureProgress,0.f);

        // End setup and step motion -> Stage 0 gate lifts cleanly while Stage 1 stays closed.
        const FVector Gate0Closed=Motion->StageGates[0].ClosedCenter;
        Motion->SetSetupRemaining(0.f);
        Motion->StepMotion(2.f);
        TestTrue(TEXT("Stage 0 gate lifted open"),Motion->GetGateOpenAlpha(0)>=0.99f);
        TestTrue(TEXT("Stage 0 gate moved upward"),Motion->StageGates[0].Mesh.IsValid() &&
            Motion->StageGates[0].Mesh->GetComponentLocation().Z>Gate0Closed.Z+250.f);
        TestEqual(TEXT("Stage 0 gate collision disabled when open"),
            int32(Motion->StageGates[0].Mesh->GetCollisionEnabled()),int32(ECollisionEnabled::NoCollision));
        TestEqual(TEXT("Stage 1 gate remains closed"),Motion->GetGateOpenAlpha(1),0.f);

        // Verify Stage 0 Blue spawn matches stage 0 spawnsTeam1 (+92 Z center offset).
        FVector SpawnLoc=FVector::ZeroVector;
        TestTrue(TEXT("Stage 0 alternate start active"),Mode->UseAlternateStart(Blue,SpawnLoc));
        TestTrue(TEXT("Stage 0 Blue spawn matches JSON"),
            SpawnLoc.Equals(Mode->Fortress->Stages[0].SpawnsTeam1[0]+FVector(0,0,92),1.f));

        // Capture all 3 stages as Blue.
        for(int32 S=0;S<3;++S){
            Blue->SetActorLocation(State->ControlPoints[S].Position+FVector(0,0,92));
            Motion->SetSetupRemaining(0.f);
            Motion->StepMotion(2.f);
            for(int32 Step=0;Step<10 && State->ControlPoints[S].OwnerTeam!=1;++Step){
                Mode->AdvanceMode(0.5f);
            }
            TestEqual(FString::Printf(TEXT("Stage %d captured by Blue"),S),State->ControlPoints[S].OwnerTeam,1);
            TestEqual(FString::Printf(TEXT("Blue score after stage %d"),S),State->TeamScores.Y,S+1);
            TestEqual(TEXT("Red score remains 0"),State->TeamScores.X,0);
            if(S==0){
                TestEqual(TEXT("Active stage advances to 1"),Mode->ActiveStageIndex(),1);
                TestTrue(TEXT("Stage 1 setup activated"),Motion->IsStageInSetup(1));
                TestTrue(TEXT("Stage 1 alternate start active"),Mode->UseAlternateStart(Blue,SpawnLoc));
                TestTrue(TEXT("Stage 1 Blue spawn switched"),
                    SpawnLoc.Equals(Mode->Fortress->Stages[1].SpawnsTeam1[0]+FVector(0,0,92),1.f));
            }
        }
        TestEqual(TEXT("Blue wins after capturing all Dustbowl stages"),State->Winner,1);
    }

    // (b) Well elevator vertical cycle.
    {
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        if(!TestNotNull(TEXT("Well world"),World)) return false;
        ON_SCOPE_EXIT { World->DestroyWorld(false); };
        World->InitializeActorsForPlay(FURL());
        auto* State=World->SpawnActor<ARelayState>();
        if(!TestNotNull(TEXT("Well RelayState"),State)) return false;
        World->SetGameState(State);
        State->GameModeClass=ARelayMode::StaticClass();
        State->Layout=TEXT("Well");
        State->Playlist=TEXT("CTF");
        TestTrue(TEXT("Build Well fortress"),State->BuildFortress());

        auto* Motion=State->FindComponentByClass<UFortressMotion>();
        if(!TestNotNull(TEXT("Well registers UFortressMotion"),Motion)) return false;
        TestEqual(TEXT("Well spawns 4 silo hoists"),Motion->Elevators.Num(),4);

        auto* Hoist=Motion->Elevators[0].Mesh.Get();
        if(!TestNotNull(TEXT("Well hoist mesh valid"),Hoist)) return false;
        const float BottomZ=Hoist->GetComponentLocation().Z;
        const float Period=Motion->Elevators[0].Period;
        Motion->StepMotion(Period*0.5f);
        const float TopZ=Hoist->GetComponentLocation().Z;
        TestTrue(TEXT("Elevator rises smoothly to top"),TopZ>BottomZ+350.f);
        Motion->StepMotion(Period*0.5f);
        const float ReturnZ=Hoist->GetComponentLocation().Z;
        TestTrue(TEXT("Elevator returns smoothly to bottom"),FMath::IsNearlyEqual(ReturnZ,BottomZ,1.f));
    }

    return !HasAnyErrors();
}
#endif
