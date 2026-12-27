#include "ArenaFinisher.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "GoreLab.h"
#include "ArenaTeamBots.h"
#include "ArenaCatalog.h"
#include "ArenaOpponent.h"
#include "Conversion/CircuitMode.h"
#include "Conversion/CircuitPlay.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFinisherTest,"ModArena.Reaction.Finisher",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFinisherTest::RunTest(const FString&)
{
    using namespace ArenaFinisher;
    using E=EArenaFatalSource;
    FHitResult Hit;
    Hit.bBlockingHit=true;
    Hit.ImpactPoint=FVector(300,0,0);
    Hit.BoneName="spine_03";
    TestTrue(TEXT("Point-blank pistol stays intact"),Volley(Hit.ImpactPoint,Hit,1)==E::Ordinary);
    TestTrue(TEXT("Shotgun, scatter and primary shard patterns reach three metres"),
        Volley(FVector::ZeroVector,Hit,11)==E::CloseVolley && Volley(FVector::ZeroVector,Hit,8)==E::CloseVolley && Volley(FVector::ZeroVector,Hit,9)==E::CloseVolley);
    TestTrue(TEXT("Use the muzzle, not the last projectile step"),Volley(FVector(-1,0,0),Hit,9)==E::Ordinary);
    const E Close=Volley(FVector::ZeroVector,Hit,11);
    TestTrue(TEXT("Only a lethal unfrozen chest hit breaks up"),
        ArenaShatters(Close,0,false,Chest(Hit)) && !ArenaShatters(Close,1,false,Chest(Hit)) &&
        !ArenaShatters(Close,0,true,Chest(Hit)) && !ArenaShatters(E::Ordinary,0,false,Chest(Hit)));
    Hit.BoneName="lowerarm_l";
    TestFalse(TEXT("Close spread on a limb stays local"),ArenaShatters(Close,0,false,Chest(Hit)));
    TestTrue(TEXT("Quadrupling mass halves launch speed"),LaunchScale(2.)==2.*LaunchScale(8.));
    for(uint8 Power:{1,16,40,100,150}){
        const float Hand=CutChance("hand_l",Power), Forearm=CutChance("lowerarm_r",Power), Arm=CutChance("upperarm_l",Power);
        TestTrue(TEXT("Odds fall toward the core, independent of side"),
            Hand==1.f && Hand==CutChance("foot_r",Power) && Hand>Forearm && Forearm==CutChance("calf_l",Power) &&
            Forearm>Arm && Arm==CutChance("thigh_r",Power) && Arm>0 && !CutChance("spine_03",Power));
    }

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Finisher world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto Fall=[&](FName Bone,int32 Gore,int32 Seed,uint8 Missing=0){
        auto* Rig=World->SpawnActor<AImpactRig>();
        Rig->bRelay=false;
        Rig->Rebuild();
        Rig->Body->TickAnimation(1.f/60.f,false);
        Rig->Body->RefreshBoneTransforms();
        FArenaFatalContact Fatal;
        Fatal.Bone=Bone;
        Fatal.Severity=16;
        Fatal.Velocity=FVector(0,225,0);
        Rig->FallIntact(FVector::ForwardVector,5,Missing,Gore,0.,&Fatal,Seed);
        return Rig;
    };
    int32 Low=0,High=0;
    while(FRandomStream(Low).GetFraction()>.1f) ++Low;
    while(FRandomStream(High).GetFraction()<.99f) ++High;
    double HandSpeed=0.,ArmSpeed=0.,CalfSpeed=0.,LegSpeed=0.;
    for(FName Bone:{"hand_l","lowerarm_r","foot_l","calf_r","upperarm_l","thigh_r"}){
        auto* Rig=Fall(Bone,2,Low);
        TestTrue(*FString::Printf(TEXT("Single killing cut at %s"),*Bone.ToString()),
            Rig->bIntactFall && Rig->Removed.Num()==1 && Rig->Removed.Contains(Bone) && !Rig->RemainsHits);
        auto* Root=Rig->Body->GetBodyInstance("pelvis");
        TestTrue(TEXT("Limb hit preserves the original pelvis velocity"),Root &&
            Root->GetUnrealWorldVelocity().Equals(FVector(0,225,0),1.));
        if(Rig->Flying.IsEmpty() || !Rig->Flying[0].Rigid.IsValid()) return false;
        const auto* Piece=Rig->Flying[0].Rigid.Get();
        const double Speed=Piece->GetPhysicsLinearVelocity().X;
        AddInfo(FString::Printf(TEXT("Detached %s %.2f kg %.1f cm/s"),*Bone.ToString(),Piece->GetMass(),Speed));
        if(Bone=="hand_l") HandSpeed=Speed;
        if(Bone=="lowerarm_r") ArmSpeed=Speed;
        if(Bone=="calf_r") CalfSpeed=Speed;
        if(Bone=="thigh_r") LegSpeed=Speed;
    }
    TestTrue(TEXT("Small pieces launch faster than larger branches"),
        HandSpeed>ArmSpeed && ArmSpeed>CalfSpeed && CalfSpeed>LegSpeed && LegSpeed>0.);
    TestTrue(TEXT("A high roll leaves the limb attached"),Fall("lowerarm_r",2,High)->Removed.IsEmpty());
    TestTrue(TEXT("Reduced and disabled effects suppress cuts"),
        Fall("hand_l",1,Low)->Removed.IsEmpty() && Fall("foot_r",0,Low)->Removed.IsEmpty());
    auto* Missing=Fall("upperarm_l",2,Low,1);
    TestTrue(TEXT("No duplicate limb over an earlier wound"),Missing->Removed.Num()==1 && Missing->Removed.Contains("lowerarm_l"));
    // A follow-up to the torso has no cut joint. It must still impart
    // recoil after an earlier limb loss without querying a missing bone.
    auto* Follow=Fall("lowerarm_l",2,Low);
    if(!TestTrue(TEXT("Follow-up begins after a forearm cut"),
        Follow->Removed.Contains("lowerarm_l") && !Follow->Flying.IsEmpty())) return false;
    Follow->FallStartedAt=World->GetTimeSeconds()-.1;
    const int32 PriorPieces=Follow->Flying.Num(), Drives=Follow->BraceDrives;
    Follow->HitRemains("spine_03",Follow->Body->GetBoneLocation("spine_03"),FVector::ForwardVector,.5f);
    TestTrue(TEXT("Retained chest takes recoil without another cut or lost brace"),
        Follow->RemainsHits==1 && Follow->PeakRemainsImpulse>0.f && Follow->Removed.Num()==1 &&
        Follow->Flying.Num()==PriorPieces && Follow->BraceDrives==Drives);
    auto* Torso=Fall("spine_03",2,Low);
    TestTrue(TEXT("Ordinary chest hit never severs a branch"),Torso->Removed.IsEmpty());
    auto* Hips=Torso->Body->GetBodyInstance("pelvis");
    if(!TestNotNull(TEXT("Simulated pelvis"),Hips)) return false;
    const FVector Velocity=Hips->GetUnrealWorldVelocity();
    AddInfo(FString::Printf(TEXT("Pelvis velocity %s cm/s"),*Velocity.ToString()));
    TestTrue(TEXT("Torso gets a modest push and retains lateral movement"),
        Velocity.X>0. && Velocity.X<120. && FMath::IsNearlyEqual(Velocity.Y,225.,1.) && FMath::Abs(Velocity.Z)<1.);

    auto* Burst=World->SpawnActor<AImpactRig>();
    if(!TestNotNull(TEXT("Chest breakup rig"),Burst)) return false;
    Burst->bRelay=false;
    Burst->Rebuild();
    Burst->Body->TickAnimation(1.f/60.f,false);
    Burst->Body->RefreshBoneTransforms();
    FArenaWounds Fatal;
    Fatal.Serial=1;
    Fatal.bShatter=true;
    Fatal.Region=5;
    Fatal.Energy=3;
    Fatal.Fatal.Severity=40;
    Fatal.Fatal.Bone="spine_04";
    Fatal.Direction=FVector::ForwardVector;
    Fatal.PresentGuide(Burst,true,0.f,1.f,12345);
    TestTrue(TEXT("Both shoulders and both hips separate before the torso launches"),
        Burst->Removed.Contains("upperarm_l") && Burst->Removed.Contains("upperarm_r") &&
        Burst->Removed.Contains("thigh_l") && Burst->Removed.Contains("thigh_r"));
    auto* Pelvis=Burst->Body->GetBodyInstance("pelvis");
    if(!TestNotNull(TEXT("Detached torso"),Pelvis)) return false;
    const double Forward=Pelvis->GetUnrealWorldVelocity().X;
    TestTrue(TEXT("Direct chest blast sends the trunk along the shot line"),Forward>500.);
    int32 Pieces=0;
    for(const auto& Part:Burst->Flying){
        if(!Cast<ULabFragment>(Part.Part.Get())) continue;
        ++Pieces;
        TestTrue(TEXT("Detached limbs receive less speed than the direct hit"),Part.Velocity.Size()<Forward);
    }
    TestEqual(TEXT("Five detached branches"),Pieces,5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFinishingShotTest,"ModArena.Reaction.FinishingShot",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFinishingShotTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Shot world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>();
    auto* State=World->SpawnActor<AArenaState>();
    if(!Mode || !State) return false;
    Mode->Match=State;
    State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Winner=-1;
    State->Warmup=0;
    State->Rules.Goal=99;
    auto SpawnRunner=[&](int32 Id,FVector Place){
        auto* Bot=World->SpawnActor<AArenaTeamController>();
        auto* Player=World->SpawnActor<AArenaRunner>(Place,FRotator(0,Id?180:0,0));
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!Bot || !Player || !Card) return static_cast<AArenaRunner*>(nullptr);
        Bot->Possess(Player);
        Card->Team=Id?1:0;
        Card->SetPlayerId(Id+1);
        Player->SetPlayerState(Card);
        Player->Grace=0;
        Player->Health=Id?8:100;
        ArenaOpponent::Dress(Player->GetMesh(),0,Card->Team);
        Player->GetMesh()->TickAnimation(1.f/60.f,false);
        Player->GetMesh()->RefreshBoneTransforms();
        auto* Mesh=Player->GetMesh();
        Mesh->UpdateKinematicBonesToAnim(Mesh->GetComponentSpaceTransforms(),ETeleportType::TeleportPhysics,false,EAllowKinematicDeferral::DisallowDeferral);
        Mode->Players.Add(Player);
        return Player;
    };
    auto* Shooter=SpawnRunner(0,FVector(0,0,200));
    if(!TestNotNull(TEXT("Shooter"),Shooter)) return false;
    int32 Lane=0;
    auto Shoot=[&](uint8 Slot,bool Circuit,double Distance,bool ExpectBurst,const TCHAR* Label,FName Limb=NAME_None,int32 Health=8,double Strafe=0.){
        ++Lane;
        State->GameModeClass=Circuit?ACircuitMode::StaticClass():AArenaMode::StaticClass();
        auto* Target=SpawnRunner(Lane,FVector(600,Lane*600,200));
        if(!TestNotNull(TEXT("Target"),Target)) return;
        Target->Health=Health;
        const FVector Movement(0,Strafe,0);
        Target->GetCharacterMovement()->Velocity=Movement;
        auto* Mesh=Target->GetMesh();
        const FVector Center=Target->GetActorLocation();
        FVector Aim=FVector::ForwardVector,Point=Center+FVector(0,0,30);
        if(!Limb.IsNone()){
            Point=Mesh->GetBoneLocation(Limb);
            // Aim down the segment, away from the overlapping knee and elbow shapes.
            if(Limb=="foot_r") Point=FMath::Lerp(Point,Mesh->GetBoneLocation("ball_r"),.55);
            if(Limb=="calf_r") Point=FMath::Lerp(Point,Mesh->GetBoneLocation("foot_r"),.62);
            if(Limb=="lowerarm_r") Point=FMath::Lerp(Point,Mesh->GetBoneLocation("hand_r"),.52);
            // Approach the boot and outstretched arm from the outside so
            // the ray also crosses the movement capsule used by the game.
            if(Limb!="calf_r") Aim=(Center-Point).GetSafeNormal2D();
        }
        const FVector Start=Point-Aim*Distance;
        Shooter->SetActorLocation(Start-FVector(60,0,30));
        Mode->PlayCore(Shooter,Slot,false,Start,Aim);
        if(Circuit && Slot==CircuitPlay::Bloom)
            for(int32 I=0;I<30 && Target->Health>0;++I) Mode->TickCores(1.f/60.f);
        const auto& W=Target->Wounds;
        AddInfo(FString::Printf(TEXT("%s HP=%d bone=%s shatter=%d energy=%d carry=%.1f"),Label,Target->Health,
            *W.Fatal.Bone.ToString(),W.bShatter,W.Energy,W.Fatal.Velocity.Size()));
        TestTrue(Label,!Target->Health && Target->Scorecard()->Deaths==1 && W.bShatter==ExpectBurst &&
            (W.Energy==3)==ExpectBurst && W.Serial==(Health>8?4:1));
        TestTrue(TEXT("Killing shot preserves pre-impact motion"),W.Fatal.Velocity.Equals(Movement,.1));
        if(!Limb.IsNone()) TestEqual(Label,W.Fatal.Bone,Limb);
    };
    Shoot(CircuitPlay::Duet,true,100.,false,TEXT("Pistol chest"));
    constexpr uint8 Shotgun=1;
    TestTrue(TEXT("Arena shotgun slot"),ArenaCatalog::Base[Shotgun].Form==ArenaCatalog::EForm::Tide);
    Shoot(Shotgun,false,200.,true,TEXT("Arena shotgun chest"));
    Shoot(Shotgun,false,500.,false,TEXT("Distant shotgun chest"));
    Shoot(Shotgun,false,500.,false,TEXT("Four-pellet kill outside breakup range"),NAME_None,35);
    Shoot(Shotgun,false,500.,false,TEXT("Four pellets while strafing"),NAME_None,35,225.);
    Shoot(CircuitPlay::Bloom,true,500.,false,TEXT("Distant flak spread"));
    Shoot(CircuitPlay::Bloom,true,200.,true,TEXT("Primary flak chest"));
    Shoot(CircuitPlay::Duet,true,200.,false,TEXT("Pistol calf"),"calf_r");
    Shoot(CircuitPlay::Bloom,true,105.,false,TEXT("Primary flak calf"),"calf_r");
    Shoot(CircuitPlay::Duet,true,200.,false,TEXT("Pistol foot"),"foot_r");
    Shoot(CircuitPlay::Duet,true,200.,false,TEXT("Pistol forearm"),"lowerarm_r");
    Shoot(CircuitPlay::Duet,true,200.,false,TEXT("Pistol hand"),"hand_r");
    return true;
}
#endif
