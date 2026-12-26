#include "ArenaReactionNet.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaLagComp.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "Core/ArenaRunner.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReactionCursorTest,"ModArena.Reactions.Net.Ordering",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaReactionCursorTest::RunTest(const FString&)
{
    using E=FArenaReactionCursor::EAction;
    FArenaReactionCursor C;
    FArenaWounds W;
    W.Life=65535;
    W.Serial=65533;
    W.Region=0;
    W.Energy=2;
    W.At=10.f;
    TestTrue(TEXT("Initial hit"),C.Consume(W,10.1,true)==E::Strike);
    TestTrue(TEXT("Duplicate"),C.Consume(W,10.15,true)==E::None);
    W.Serial=65535;
    TestTrue(TEXT("Packet gap"),C.Consume(W,10.17,true)==E::Strike);
    W.Serial=65534;
    TestTrue(TEXT("Out of order"),C.Consume(W,10.15,true)==E::None);
    W.Serial=1;
    TestTrue(TEXT("Serial wrapped"),C.Consume(W,10.19,true)==E::Strike);
    W.Serial=2;
    TestTrue(TEXT("Freeze or death clears"),C.Consume(W,10.2,false)==E::Clear);
    TestTrue(TEXT("No replay on thaw"),C.Consume(W,10.25,true)==E::None);
    W.Serial=3;
    W.Missing=1;
    TestTrue(TEXT("Lost limb cancels"),C.Consume(W,10.3,true)==E::Clear);
    W.Serial=4;
    TestTrue(TEXT("Expired hit ignored"),C.Consume(W,10.6,true)==E::None);
    const FArenaWounds Previous=W;
    W.Serial=1;
    W.Life=0;
    W.Missing=0;
    W.At=11.f;
    TestTrue(TEXT("Respawn with immediate contact"),C.Consume(W,11.1,true)==E::ClearAndStrike);
    TestTrue(TEXT("Old life never restored"),C.Consume(Previous,10.31,true)==E::None && C.Life==0 && C.Serial==1);
    W.Serial=2;
    W.Region=2;
    TestTrue(TEXT("Server clock slightly ahead"),C.Consume(W,10.94,true)==E::Strike);
    W.Serial=3;
    TestTrue(TEXT("Future hit ignored"),C.Consume(W,10.2,true)==E::None);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReactionBurstClearTest,"ModArena.Reactions.Net.BurstAndSegment",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaReactionBurstClearTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Burst world"),World)) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Victim=World->SpawnActor<AArenaRunner>(FVector(0,0,88),FRotator::ZeroRotator,Spawn);
    if(!TestNotNull(TEXT("Victim"),Victim)) return false;
    auto* Mesh=Victim->GetMesh();
    ArenaOpponent::Dress(Mesh,0,0,false,TEXT("/Game/Rigs/Roster/SK_Q3_Ranger"));
    ArenaBotMotion::Update(Mesh,FVector::ZeroVector,FVector::ForwardVector,0.f,false,ArenaCatalog::EForm::Pulse);
    auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
    if(!TestNotNull(TEXT("Locomotion instance"),Anim)) return false;
    for(int32 I=0;I<24;++I){ Mesh->TickAnimation(1.f/60.f,false); Mesh->RefreshBoneTransforms(); }

    // REACT-2: Proximal flag differentiates upperarm vs lowerarm through cursor + PlayCombatImpact replay.
    FArenaReactionCursor Cursor;
    FArenaWounds Event;
    Event.Life=3;
    Event.Serial=1;
    Event.Region=0;
    Event.Proximal=1;
    Event.Energy=2;
    Event.At=10.f;
    auto& Hit1=Event.Recent.AddDefaulted_GetRef();
    Hit1.At=10.f; Hit1.Region=0; Hit1.Proximal=1; Hit1.Strength=85; Hit1.Support=2;
    Hit1.LocalDirection=FVector(0,-1,0);
    TestTrue(TEXT("Accept proximal arm hit"),Cursor.Consume(Event,10.08,true)==FArenaReactionCursor::EAction::Strike);
    Anim->PlayCombatImpact(Event,10.08);
    const float ProxShoulder=Anim->GetReaction().Shoulder[0].Angle.Size();
    const float ProxElbow=Anim->GetReaction().Elbow[0].Angle.Size();
    Anim->ClearReactions();
    Hit1.Proximal=0; Event.Proximal=0; Event.Serial=2; Event.At=10.2f; Hit1.At=10.2f;
    TestTrue(TEXT("Accept distal arm hit"),Cursor.Consume(Event,10.28,true)==FArenaReactionCursor::EAction::Strike);
    Anim->PlayCombatImpact(Event,10.28);
    const float DistShoulder=Anim->GetReaction().Shoulder[0].Angle.Size();
    const float DistElbow=Anim->GetReaction().Elbow[0].Angle.Size();
    TestTrue(TEXT("Proximal vs distal preserved across network replay"),
        ProxShoulder>DistShoulder && DistElbow>ProxElbow);
    Anim->ClearReactions();

    // REACT-5: kneel -> second-limb hit -> freeze/death clear -> missing-limb override -> respawn clear.
    Event.Recent.Reset();
    Event.Serial=3; Event.Region=2; Event.Proximal=1; Event.At=12.f;
    auto& LegHit=Event.Recent.AddDefaulted_GetRef();
    LegHit.At=12.f; LegHit.Region=2; LegHit.Proximal=1; LegHit.Strength=90; LegHit.Support=2;
    LegHit.LocalDirection=FVector(0,-1,0);
    TestTrue(TEXT("Accept planted heavy thigh hit"),Cursor.Consume(Event,12.0,true)==FArenaReactionCursor::EAction::Strike);
    Anim->PlayCombatImpact(Event,12.0);
    for(int32 I=0;I<24;++I){ Mesh->TickAnimation(1.f/60.f,false); Mesh->RefreshBoneTransforms(); }
    const int32 SupportSide=Anim->GetReaction().KneeSide;
    TestTrue(TEXT("Kneeling entered on left leg"),SupportSide==-1 && Anim->GetReaction().Knee>.8f);

    Event.Serial=4; Event.Region=1; Event.Proximal=1; Event.At=12.4f;
    auto& FollowArm=Event.Recent.AddDefaulted_GetRef();
    FollowArm.At=12.4f; FollowArm.Region=1; FollowArm.Proximal=1; FollowArm.Strength=85; FollowArm.Support=2;
    FollowArm.LocalDirection=FVector(0,-1,0);
    TestTrue(TEXT("Accept follow-up arm hit while kneeling"),Cursor.Consume(Event,12.45,true)==FArenaReactionCursor::EAction::Strike);
    Anim->PlayCombatImpact(Event,12.45);
    TestTrue(TEXT("Interrupted kneel keeps support side without pose lock"),
        Anim->GetReaction().KneeSide==SupportSide && Anim->GetReaction().Knee>.7f &&
        Anim->GetReaction().Shoulder[1].Angle.Size()>3.f);

    // Freeze or elimination clears active reaction.
    Event.Serial=5; Event.At=12.5f;
    TestTrue(TEXT("Freeze/death clears reaction"),Cursor.Consume(Event,12.5,false)==FArenaReactionCursor::EAction::Clear);
    Anim->ClearReactions();
    TestFalse(TEXT("Reaction inactive after freeze/death"),Anim->GetReaction().Active());

    // Missing arm cancels prior reaction and cannot restart its guard.
    Event.Serial=6; Event.Missing=1; Event.Region=0; Event.At=13.f;
    Event.Recent.Reset();
    auto& LostArm=Event.Recent.AddDefaulted_GetRef();
    LostArm.At=13.f; LostArm.Region=0; LostArm.Proximal=1; LostArm.Strength=85; LostArm.Support=2;
    LostArm.LocalDirection=FVector(0,-1,0);
    const auto MissAction=Cursor.Consume(Event,13.05,true);
    TestTrue(TEXT("Missing limb triggers clear"),
        MissAction==FArenaReactionCursor::EAction::Clear || MissAction==FArenaReactionCursor::EAction::ClearAndStrike);
    Anim->ClearReactions();
    Anim->PlayCombatImpact(Event,13.05);
    TestTrue(TEXT("Severed arm cannot drive guard or elbow recoil"),
        Anim->GetReaction().Guard[0]==0.f && Anim->GetReaction().Elbow[0].Angle.IsNearlyZero());

    // Missing leg suppresses knee drop.
    Event.Serial=7; Event.Missing=4; Event.Region=2; Event.At=13.5f;
    Event.Recent.Reset();
    auto& LostLeg=Event.Recent.AddDefaulted_GetRef();
    LostLeg.At=13.5f; LostLeg.Region=2; LostLeg.Proximal=1; LostLeg.Strength=92; LostLeg.Support=2;
    LostLeg.LocalDirection=FVector(0,-1,0);
    Cursor.Consume(Event,13.55,true);
    Anim->ClearReactions();
    Anim->PlayCombatImpact(Event,13.55);
    for(int32 I=0;I<20;++I){ Mesh->TickAnimation(1.f/60.f,false); Mesh->RefreshBoneTransforms(); }
    TestTrue(TEXT("Missing leg cannot drive knee drop"),
        Anim->GetReaction().Knee==0.f && Anim->GetReaction().KneeSide==0);

    // Respawn resets life and clears stale state, allowing immediate clean hit.
    Event.Life=4; Event.Serial=1; Event.Missing=0; Event.Region=1; Event.Proximal=1; Event.At=14.f;
    Event.Recent.Reset();
    auto& Fresh=Event.Recent.AddDefaulted_GetRef();
    Fresh.At=14.f; Fresh.Region=1; Fresh.Proximal=1; Fresh.Strength=60; Fresh.Support=2;
    Fresh.LocalDirection=FVector(0,-1,0);
    TestTrue(TEXT("Respawn triggers ClearAndStrike"),
        Cursor.Consume(Event,14.05,true)==FArenaReactionCursor::EAction::ClearAndStrike);
    Anim->ResetCombatMotion();
    Anim->PlayCombatImpact(Event,14.05);
    TestTrue(TEXT("Fresh life accepts reaction cleanly"),
        Anim->GetReaction().Active() && Anim->GetReaction().Knee==0.f &&
        Anim->GetReaction().Shoulder[1].Angle.Size()>1.f);
    Anim->ClearReactions();
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReactionRewindTest,"ModArena.Reactions.Net.RewindRegions",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaReactionRewindTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("World"),World)) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(0,0,92),FRotator::ZeroRotator,Spawn);
    auto* Victim=World->SpawnActor<AArenaRunner>(FVector(800,0,92),FRotator::ZeroRotator,Spawn);
    if(!TestNotNull(TEXT("Victim"),Victim) || !TestNotNull(TEXT("Shooter"),Shooter)) return false;
    Victim->Health=100;
    Victim->Wounds.Life=7;
    FArenaLagComp History;
    TArray<TObjectPtr<AArenaRunner>> Roster={Shooter,Victim};
    for(int I=0;I<=15;++I){
        Victim->SetActorLocation(FVector(800,I*16.,92),false,nullptr,ETeleportType::TeleportPhysics);
        History.Record(1.+I*.02,Roster);
    }
    const FVector Before=Victim->GetActorLocation();
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaReactionTrace),false,Shooter);
    // Ordinary upright movement retains the existing capsule fallback.
    // GrazingHits exercises the evaluated reaction pose separately.
    for(double Rewind:{.05,.15,.25}){
        {
            FArenaLagComp::FScope Scope(&History,1.30,Shooter,Roster,Rewind);
            const double Expected=(.30-Rewind)*800.;
            for(const FVector& Offset:{FVector(0,0,70),FVector::ZeroVector,FVector(0,-19,25),
                FVector(0,19,-35),FVector(0,72,22)}){
                const FVector A(0,Expected+Offset.Y,92+Offset.Z);
                FHitResult Hit;
                World->LineTraceSingleByChannel(Hit,A,A+FVector(1200,0,0),ECC_Visibility,Params);
                if(Offset.Y>50){TestFalse(TEXT("Empty lane stays empty"),Hit.bBlockingHit);continue;}
                TestTrue(TEXT("Rewound capsule contact"),Hit.GetActor()==Victim && Hit.GetComponent()==Victim->GetCapsuleComponent());
                TestEqual(TEXT("Head threshold"),FArenaLagComp::IsHeadHit(Hit),Offset.Z>60);
                FArenaWounds Marker;
                int32 Progress=0;
                Marker.Contact(Victim,Hit,6,false,false,1.3f,Progress,true);
                const uint8 Region=Offset.Z>60?4:Offset.Y<0?0:Offset.Y>0?3:5;
                TestEqual(TEXT("Contact side follows the rewound pawn"),Marker.Region,Region);
            }
        }
        TestTrue(TEXT("Pose restored"),Victim->GetActorLocation().Equals(Before,.01));
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReactionGrazingTest,"ModArena.Reactions.Net.GrazingHits",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaReactionGrazingTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("World"),World)) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(800,0,88),FRotator::ZeroRotator,Spawn);
    auto* Victim=World->SpawnActor<AArenaRunner>(FVector(0,0,88),FRotator::ZeroRotator,Spawn);
    if(!TestNotNull(TEXT("Shooter"),Shooter) || !TestNotNull(TEXT("Victim"),Victim)) return false;
    auto* Mesh=Victim->GetMesh();
    ArenaOpponent::Dress(Mesh,0,0,false,TEXT("/Game/Rigs/Roster/SK_Q3_Ranger"));
    Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    ArenaBotMotion::Update(Mesh,FVector::ZeroVector,FVector::ForwardVector,0.f,false,ArenaCatalog::EForm::Pulse);
    auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
    if(!TestNotNull(TEXT("Locomotion instance"),Anim)) return false;
    for(int32 I=0;I<36;++I){
        Mesh->TickAnimation(1.f/60.f,false);
        Mesh->RefreshBoneTransforms();
    }
    Victim->Health=100;
    Victim->Wounds.Life=4;
    const TArray<TObjectPtr<AArenaRunner>> Roster={Shooter,Victim};
    FArenaLagComp History;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaReactionGrazing),false,Shooter);
    auto Trace=[&](const FVector& A,const FVector& B){
        FHitResult Hit;
        FArenaLagComp::Trace(World,Roster,&History,A,B,Shooter,Hit,Query);
        return Hit;
    };
    const FVector HighA(300,0,162),HighB(-300,0,162);
    TestTrue(TEXT("Standing capsule still resolves"),Trace(HighA,HighB).GetActor()==Victim);
    // Sample each live stance at its own loaded and rising phases. End on
    // the kneel for the penetration and stand-up probes below.
    const FVector Root=Victim->GetActorLocation();
    const double HeadZ=Mesh->GetBoneLocation("head").Z;
    struct FProbe { FVector A,B,Point; FName Bone; };
    TArray<FProbe> Previous;
    double LastTime=0.;
    int32 Outside=0;
    for(const int32 Stance : {1,2,0}){
        Previous.Reset();
        const float Start=LastTime+.5;
        ++Victim->Wounds.Serial;
        Victim->Wounds.At=Start;
        Victim->Wounds.Recent.Reset();
        auto& Sample=Victim->Wounds.Recent.AddDefaulted_GetRef();
        Sample.Region=2; Sample.At=Start; Sample.Strength=88; Sample.Support=2;
        Sample.Style=Stance*4;
        Sample.LocalDirection=FVector(0,-1,0);
        Anim->PlayCombatImpact(Victim->Wounds,Start);
        const int32 Peak=Stance==0?46:Stance==1?28:18;
        const int32 Rise=Peak+(Stance==0?14:13);
        AddInfo(FString::Printf(TEXT("Probing combat stance=%d"),Stance));
        for(int32 Frame=1;Frame<=Rise+10;++Frame){
            Mesh->TickAnimation(1.f/60.f,false);
            Mesh->RefreshBoneTransforms();
            const double Time=Start+Frame/60.;
            History.Record(Time,Roster);
            if(Frame!=Peak && Frame!=Rise && Frame!=Rise+10) continue;
            // Make direct Chaos traces an independent oracle for the evaluated pose.
            Mesh->UpdateKinematicBonesToAnim(Mesh->GetComponentSpaceTransforms(),ETeleportType::TeleportPhysics,
                false,EAllowKinematicDeferral::DisallowDeferral);
            if(Frame==Peak && Stance!=0){
                TestTrue(TEXT("Loaded standing reaction"),Anim->GetReaction().Stance==Stance &&
                    Anim->GetReaction().Knee>.9f && Mesh->GetBoneLocation("head").Z<HeadZ-10.);
            }
            if(Frame==Peak && Stance==0){
                TestTrue(TEXT("Knee down and head lowered"),Anim->GetReaction().Knee>.9f &&
                    Mesh->GetBoneLocation("head").Z<HeadZ-15.);
                TestFalse(TEXT("Standing head lane now empty"),Trace(HighA,HighB).bBlockingHit);
            }
            if(Frame==Rise) TestTrue(TEXT("Rising through recovery"),Anim->GetReaction().Knee>0.f && Anim->GetReaction().Knee<.9f);
            auto Check=[&](const TArray<FProbe>& Rays,const TCHAR* Phase){
                int32 Changed=0;
                double Error=0.;
                for(const auto& P:Rays){
                    const FHitResult Hit=Trace(P.A,P.B);
                    if(P.Bone.IsNone()){
                        if(Hit.bBlockingHit) ++Changed;
                        continue;
                    }
                    if(!Hit.bBlockingHit || Hit.GetActor()!=Victim || Hit.BoneName!=P.Bone ||
                        FArenaLagComp::IsHeadHit(Hit)!=(P.Bone=="head")) ++Changed;
                    Error=FMath::Max(Error,FVector::Dist(P.Point,Hit.ImpactPoint));
                }
                AddInfo(FString::Printf(TEXT("GRAZING phase=%s frame=%d rays=%d changed=%d maxError=%.5f cm"),
                    Phase,Frame,Rays.Num(),Changed,Error));
                TestEqual(TEXT("Correct region or empty space"),Changed,0);
                TestTrue(TEXT("Impact points within half a millimetre"),Error<=.05);
            };
            if(!Previous.IsEmpty()){
                // A fixed root must still rewind the entire body, including the head.
                FArenaLagComp::FScope Scope(&History,Time,Shooter,Roster,Time-LastTime);
                TestTrue(TEXT("Pose-only rewind"),Scope.Active());
                Check(Previous,TEXT("rewound"));
            }
            Previous.Reset();
            LastTime=Time;
            int32 Heads=0,Torsos=0,Limbs=0,Empty=0;
            for(int32 Side=0;Side<2;++Side){
                for(int32 Y=-78;Y<=78;Y+=3){
                    for(int32 Z=2;Z<185;Z+=3){
                        const FVector A=Side?FVector(Y+.25,300,Z+.25):FVector(300,Y+.25,Z+.25);
                        const FVector B=Side?FVector(Y+.25,-300,Z+.25):FVector(-300,Y+.25,Z+.25);
                        FHitResult Body;
                        if(Mesh->LineTraceComponent(Body,A,B,Query)){
                            if(Body.BoneName=="head") ++Heads;
                            else if(Body.BoneName=="pelvis" || Body.BoneName.ToString().StartsWith(TEXT("spine"))) ++Torsos;
                            else ++Limbs;
                            if(FMath::Abs(Y)>35) ++Outside;
                        }else if(FMath::Abs(Y)<25 && Z<150) ++Empty;
                        Previous.Add(FProbe{A,B,Body.ImpactPoint,Body.BoneName});
                    }
                }
            }
            AddInfo(FString::Printf(TEXT("POSE frame=%d knee=%.3f heads=%d torso=%d limbs=%d empty=%d outside=%d"),
                Frame,Anim->GetReaction().Knee,Heads,Torsos,Limbs,Empty,Outside));
            TestTrue(TEXT("Head, torso, limbs and empty capsule sampled"),Heads>4 && Torsos>10 && Limbs>20 && Empty>10);
            Check(Previous,TEXT("live"));
        }
    }
    TestTrue(TEXT("Hits beyond the capsule"),Outside>5);
    TestTrue(TEXT("No movement during rewind"),Root.Equals(Victim->GetActorLocation(),.001));

    auto* Wall=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Wall);
    Box->InitBoxExtent(FVector(5,125,125));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetRootComponent(Box);
    Box->RegisterComponent();
    Box->SetWorldLocation(FVector(120,0,95));
    const FProbe* Head=Previous.FindByPredicate([](const FProbe& P){return P.Bone=="head" && P.A.X==300.;});
    if(!TestNotNull(TEXT("Frontal head ray"),Head)) return false;
    TestTrue(TEXT("Solid cover stops a posed hit"),Trace(Head->A,Head->B).GetActor()==Wall);
    FCollisionQueryParams Through=Query;
    Through.AddIgnoredComponent(Box);
    FHitResult Behind;
    FArenaLagComp::Trace(World,Roster,&History,Head->A,Head->B,Shooter,Behind,Through);
    TestTrue(TEXT("Approved penetration reaches the head"),Behind.GetActor()==Victim && Behind.BoneName=="head");
    Through.AddIgnoredActor(Victim);
    FArenaLagComp::Trace(World,Roster,&History,Head->A,Head->B,Shooter,Behind,Through);
    TestFalse(TEXT("Rail skips previously struck target"),Behind.bBlockingHit);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Anim->ClearReactions();
    Mesh->TickAnimation(0.f,false);
    Mesh->RefreshBoneTransforms();
    History.Record(LastTime+.1,Roster);
    TestTrue(TEXT("Standing behavior restored"),Trace(HighA,HighB).GetActor()==Victim);
    {
        FArenaLagComp::FScope Scope(&History,LastTime+.1,Shooter,Roster,.1);
        const FHitResult Old=Trace(Head->A,Head->B);
        TestTrue(TEXT("Recovery still available after standup"),Old.GetActor()==Victim &&
            Old.BoneName=="head" && FVector::Dist(Head->Point,Old.ImpactPoint)<.05);
    }
    return !HasAnyErrors();
}
#endif
