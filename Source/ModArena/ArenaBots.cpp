#include "ArenaMode.h"
#include "GoreLab.h"
#include "ArenaTeamBots.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

bool AArenaMode::UseDuelAI() const
{
    if(!Match || Match->FreeRun || Match->TeamGame() || Automated || bNetProof ||
        bBotTest || bMenuTest || bSwitchTest || bDMReview || bFxTest) return false;
#if WITH_EDITOR
    if(bCueReview) return false;
#endif
    // Retain the fixed first target for the historical balance fixture only.
    return !bBotMatch || FParse::Param(FCommandLine::Get(),TEXT("DuelBotTest"));
}

TArray<FVector> AArenaMode::Circuit() const
{
    if(Match->Layout=="PumpHouse") return {{-1970,-1390,92},{1400,-1390,92},{1400,1390,92},{-1970,1390,92}};
    if(Match->Layout=="Spillway") return {{-2040,-1110,92},{2040,-1110,92},{2040,1110,92},{-2040,1110,92}};
    if(Match->Layout=="Orbital") return {{-500,-520,92},{500,-520,92},{500,520,92},{-500,520,92}};
    if(Match->Layout=="LongestYard") return {{-720,-340,92},{720,-340,92},{720,340,92},{-720,340,92}};
    if(Match->Layout=="CampingGrounds") return {{-860,-540,92},{860,-540,92},{860,540,92},{-860,540,92}};
    if(Match->Layout=="SpaceCTF") return {{-1520,-380,92},{1520,-380,92},{1520,380,92},{-1520,380,92}};
    if(Match->Layout=="Deck16") return {{-920,-440,92},{920,-440,92},{920,440,92},{-920,440,92}};
    if(Match->Layout=="FacingWorlds") return {{-3160,-760,92},{3160,-760,92},{3160,760,92},{-3160,760,92}};
    if(Match->Layout=="Morpheus") return {{-1380,-380,92},{1380,-380,92},{1380,380,92},{-1380,380,92}};
    return {{-965,-285,92},{965,-285,92},{965,285,92},{-965,285,92}};
}

void AArenaMode::SetupGuide(int32 Index)
{
    // A real character capsule owns navigation. The impact rig is its visible body.
    auto& G=Guides[Index];
    if(!G){
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        G=GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(),Bots[Index]->Origin+FVector(0,0,92),FRotator::ZeroRotator,Params);
        G->SetReplicates(false);
        G->SetActorHiddenInGame(true);
        G->GetCapsuleComponent()->InitCapsuleSize(34,88);
        G->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        G->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
        auto* M=G->GetCharacterMovement();
        M->bRunPhysicsWithNoController=true;
        M->MaxWalkSpeed=GuidePace();
        M->MaxStepHeight=42;
        M->bUseFlatBaseForFloorChecks=true;
        M->MaxAcceleration=4200;
        M->AirControl=.6f;
        M->GravityScale=Match->Rules.Gravity*Match->MapGravityScale();
        M->JumpZVelocity=Match->Rules.JumpSpeed;
    }
    G->GetCharacterMovement()->StopMovementImmediately();
    G->SetActorLocation(Bots[Index]->Origin+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
    G->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    Stats[Index].Last=G->GetActorLocation();
    Stats[Index].Watch=Stats[Index].Excursion=0;
    Stats[Index].Waypoint=Index%4;
}

void AArenaMode::DriveGuide(ACharacter* Guide,FVector Goal,float Dt,FBot& S)
{
    FVector P=Guide->GetActorLocation();
    S.Pad-=Dt;
    if(Match && !Match->PadLaunches.IsEmpty()){
        auto* Move=Guide->GetCharacterMovement();
        for(const auto& PL:Match->PadLaunches){
            if(S.Pad<=0 && PL.Touches(Move->GetActorFeetLocation())){
                Guide->LaunchCharacter(PL.Velocity(Move->GetActorFeetLocation(),Move->GetGravityZ()),true,true);
                S.Pad=PL.Duration(Move->GetGravityZ())+.2f;
                break;
            }
        }
    }else for(FVector Pad:Pads){
        if(S.Pad<=0 && P.Z<Pad.Z+120 && FVector::Dist2D(Pad,P)<105){
            Guide->LaunchCharacter({0,FMath::Sign(Pad.Y)*480,1270},true,true);
            S.Pad=1.4f;
        }
    }
    if(FVector::Dist2D(P,Goal)>50 && (!Match || Match->GetServerWorldTimeSeconds()>=S.KnockUntil))
        Guide->AddMovementInput((Goal-P).GetSafeNormal2D(),1,true);
    if(!S.Watch) S.WatchGoal=Goal;
    S.Excursion=FMath::Max(S.Excursion,float(FVector::Dist2D(P,S.Last)));
    if((S.Watch+=Dt)<.65f) return;
    if(FVector::Dist2D(P,S.Last)<32 && FVector::Dist2D(P,Goal)>125 && Guide->GetCharacterMovement()->IsMovingOnGround()){
        // A bot can cross a pickup and turn back inside one sampling window.
        // Preserve recovery for oscillation against an unchanged goal.
        const bool Turned=S.Excursion>65 && FVector::Dist2D(S.WatchGoal,Goal)>200;
        if(bBotMatch){
            FHitResult Block;
            const FVector Ahead=P+(Goal-P).GetSafeNormal2D()*200;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(PracticeRecovery),false,Guide);
            GetWorld()->SweepSingleByChannel(Block,P,Ahead,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(33),Q);
            UE_LOG(LogTemp,Display,TEXT("PRACTICE %s excursion=%.1f time=%.2f intent=%d pos=%s goal=%s obstacle=%s normal=%s"),
                Turned?TEXT("turn"):TEXT("stall"),S.Excursion,Match->Elapsed,int32(S.Intent),*P.ToCompactString(),*Goal.ToCompactString(),
                *GetNameSafe(Block.GetComponent()),*Block.ImpactNormal.ToCompactString());
        }
        if(Turned){S.Last=P;S.Watch=S.Excursion=0;return;}
        ++S.Recoveries; ++BotRecoveries;
        StuckTime+=S.Watch;
        S.Escape=.7f;
        S.Intent=EIntent::Escape;
        const FVector Forward=(Goal-P).GetSafeNormal2D();
        const FVector Across=FVector::UpVector^Forward;
        S.Goal=P+Across*(S.Recoveries%2?380.:-380.);
        if(UseDuelAI()){
            // Back out of concave corners and give up the stale sighting.
            S.Goal-=Forward*165.;
            S.Lost=0;
            S.Reposition=0;
            if(S.Recoveries%3==0) S.Goal=Circuit()[(S.Waypoint+2)%4];
        }
        if(S.Recoveries%2==0) Guide->Jump();
        S.Waypoint=(S.Waypoint+1)%4;
        S.Retry=3;
    }
    S.Last=P;
    S.Watch=S.Excursion=0;
}

bool AArenaMode::Steer(int32 Index,AArenaRunner* Target,float Dt)
{
    auto& S=Stats[Index];
    ACharacter* G=Guides[Index];
    const auto P=G?G->GetActorLocation():Bots[Index]->Origin+FVector(0,0,90);
    const FVector Player=Target?Target->GetActorLocation():P;
    S.Escape-=Dt;
    S.Retry-=Dt;
    if((S.Think-=Dt)<=0){
        S.Think=bHard?.08f:.12f;
        const bool HadSight=S.Sees;
        if(Target){
            FCollisionQueryParams Q;
            for(auto& Rig:Bots) Q.AddIgnoredActor(Rig);
            FHitResult H;
            S.Sees=!GetWorld()->LineTraceSingleByChannel(H,P+FVector(0,0,30),Player,ECC_Visibility,Q) || H.GetActor()==Target;
        }else{
            S.Sees=false;
        }
        if(!G) return S.Sees;
        const bool Duel=UseDuelAI();
        if(Duel){
            S.Lost=S.Sees?1.4f:FMath::Max(0.f,S.Lost-S.Think);
            if(S.Sees){
                S.LastSeen=Player;
                if(!HadSight) S.Next=FMath::Max(S.Next,bHard?.15f:.32f);
            }
            if(PickupTime>0 || S.HP>=70) S.Unreachable=0;
            S.Reposition-=S.Think;
        }
        if(S.Escape<=0){
            // Projectile threat evasion: dynamically sidestep & vault incoming enemy rockets/grenades.
            bool bDodgedRocket=false;
            for(const auto& Orb:Orbs){
                if(!Orb.Visual.IsValid() || Orb.OwnerIndex==Index) continue;
                const FVector OrbPos=Orb.Visual->GetComponentLocation();
                const FVector ToBot=P-OrbPos;
                const double Dist=ToBot.Size();
                if(Dist>950. || Dist<20.) continue;
                const FVector OrbDir=Orb.Velocity.GetSafeNormal();
                if(FVector::DotProduct(ToBot/Dist,OrbDir)>0.78){
                    const FVector SideDir=(FVector::UpVector^OrbDir).GetSafeNormal2D();
                    const double Sign=FVector::DotProduct(ToBot,SideDir)>=0.?1.:-1.;
                    S.StepSide=Sign>0.?1:-1;
                    S.Goal=P+SideDir*(Sign*360.);
                    S.Intent=EIntent::Escape;
                    S.Escape=0.28f;
                    if(G->GetCharacterMovement()->IsMovingOnGround() && (bHard || (Index+S.Life)%2==0)) G->Jump();
                    bDodgedRocket=true;
                    break;
                }
            }
            const auto Route=Circuit();
            if(bDodgedRocket){
            }else if(S.HP<(Duel?70:60) && HealthItem && PickupTime<=0 && S.Retry<=0){
                S.Intent=EIntent::Recover;
                S.Goal=HealthItem->GetComponentLocation();
                if((S.Unreachable+=S.Think)>5.f){S.Unreachable=0;S.Retry=5;}
            }else if(Duel && S.Sees && Target){
                // Vary spacing and briefly plant before reversing. Pursuit is
                // based on the opponent's current velocity and visible pose.
                S.Intent=EIntent::Pursue;
                const double Range=FVector::Dist2D(P,Player);
                const FVector Forward=(Player-P).GetSafeNormal2D();
                const FVector Across=FVector::UpVector^Forward;
                const double Desired=(S.HP<45?615.:425.)+55.*(Index%3);
                if(S.Reposition<=0){
                    S.StepSide=S.StepSide?-S.StepSide:((Index+S.Life)%2?1:-1);
                    S.Reposition=Decisions.FRandRange(.62f,1.28f);
                }
                if(Range>Desired+300.){
                    S.Goal=Player+Target->GetVelocity().GetClampedToMaxSize2D(860.)*.22+
                        Across*(S.StepSide*125.);
                }else if(S.Reposition<.19f && FMath::Abs(Range-Desired)<185.){
                    S.Goal=P;
                }else{
                    const double Radial=FMath::Clamp(Range-Desired,-245.,220.);
                    const FVector Base=P+Forward*Radial;
                    const FVector Offset=Across*(S.StepSide*245.);
                    S.Goal=Base+Offset;
                    // Pick the open side at a wall. Ignore decorative geometry,
                    // other participants and our own skeletal presentation.
                    FCollisionQueryParams Probe(SCENE_QUERY_STAT(BotDodge),false,G);
                    for(auto& Other:Guides) if(Other) Probe.AddIgnoredActor(Other);
                    for(auto& Other:Bots) Probe.AddIgnoredActor(Other);
                    for(auto& Other:Players) Probe.AddIgnoredActor(Other);
                    auto Blocked=[&](FVector End){
                        return GetWorld()->SweepTestByChannel(P,End,FQuat::Identity,ECC_Pawn,
                            FCollisionShape::MakeSphere(34),Probe);
                    };
                    if(Blocked(S.Goal)){
                        if(!Blocked(Base-Offset)){
                            S.StepSide=-S.StepSide;
                            S.Goal=Base-Offset;
                            S.Reposition=.58f;
                        }else S.Goal=Blocked(Base)?P:Base;
                    }
                }
            }else if(Duel && S.Lost>0 && FVector::Dist2D(P,S.LastSeen)>115){
                S.Intent=EIntent::Pursue;
                S.Goal=S.LastSeen;
            }else if(Target && S.Sees && FVector::Dist2D(Player,P)>530 && S.HP>=60){
                S.Intent=EIntent::Pursue;
                S.Goal=Player;
            }else if(Target && S.Sees && S.HP>=60){
                // Stay in the encounter instead of abruptly switching to a
                // distant patrol point whenever the player comes close.
                S.Intent=EIntent::Pursue;
                const FVector Radial=(P-Player).GetSafeNormal2D();
                const FVector Tangent=FVector::UpVector^Radial;
                S.Goal=Player+Radial*390.+Tangent*(Index%2?230.:-230.);
            }else if(S.Sees && S.HP<60){
                S.Intent=EIntent::Cover;
                S.Goal=Route[S.Waypoint];
            }else{
                S.Intent=EIntent::Patrol;
                if(FVector::Dist2D(P,Route[S.Waypoint])<90) S.Waypoint=(S.Waypoint+1)%4;
                S.Goal=Route[S.Waypoint];
            }
        }
    }
    if(!G) return S.Sees;
    if(S.Intent==EIntent::Recover && PickupTime<=0 && HealthItem &&
        FVector::Distance(P,HealthItem->GetComponentLocation())<100){
        S.HP+=ArenaGear::SupplyGain(Match->Layout,S.HP);
        PickupTime=ArenaGear::SupplyDelay(Match->Layout);
        ++S.Pickups; ++BotPickups;
    }
    FVector Steering=S.Goal;
    if(UseDuelAI() && Match->bFromLobby && Match->Playlist=="DM" &&
       S.Intent!=EIntent::Recover && S.Intent!=EIntent::Escape && S.Escape<=0){
        if(const auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
            Pool->BotDetour(G,Steering,Dt,S.Supply,&S.Bag,Bots[Index]);
    }else S.Supply.Stop();
    DriveGuide(G,Steering,Dt,S);
    return S.Sees;
}

void AArenaMode::RunBotTest(float Dt)
{
    if(Guides.Num()<2 || !Guides[1] || Players.IsEmpty() || Pads.IsEmpty()) return;
    auto* Guide=Guides[1].Get();
    auto& S=Stats[1];
    const FVector P=Guide->GetActorLocation();
    auto Route=Circuit();
    auto Place=[&](FVector At){
        Guide->GetCharacterMovement()->StopMovementImmediately();
        Guide->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        Guide->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        S.Last=At;
        S.Watch=S.Excursion=0;
        ++Stage; Lap=0; MaxZ=0;
    };
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("BOT %s seed=%d map=%s stage=%d leg=%d at=%s"),Reason,Seed,*Match->Layout,Stage,Leg,*P.ToString());
        FPlatformMisc::RequestExit(false);
    };
    Lap+=Dt;
    if(Lap>55){ Fail(TEXT("timeout")); return; }
    if(Stage==0){Place(Route[0]); Leg=1; return;}
    if(Lap<.2f) return;
    MaxZ=FMath::Max(MaxZ,float(P.Z));
    if(Stage==1){
        if(FVector::Dist2D(P,Route[Leg%4])<80){
            if(++Leg==5){
                if(Match->Layout=="Spillway" && MaxZ<370) Fail(TEXT("ridge"));
                UE_LOG(LogTemp,Display,TEXT("BOT loop time=%.2f high=%.0f"),Lap,MaxZ);
                Place(Pads[0]+FVector(0,0,92)); S.Pad=0;return;
            }
        }
        DriveGuide(Guide,S.Escape>0?S.Goal:Route[Leg%4],Dt,S);
        S.Escape-=Dt;
    }else if(Stage==2){
        DriveGuide(Guide,P,Dt,S);
        if(MaxZ>270){Place(Spawn+FVector(350,0,0));return;}
        if(Lap>2) Fail(TEXT("launch pad"));
    }else if(Stage==3){
        auto* P1=Players[0].Get();
        P1->SetActorLocation(P+FVector(650,0,0));
        S.Think=S.Escape=0;
        if(!Steer(1,P1,Dt) || S.Intent!=EIntent::Pursue){ Fail(TEXT("pursuit")); return; }
        auto* Barrier=Panel(P+FVector(320,0,0),{30,300,230},FLinearColor::Gray);
        S.Think=0;
        if(Steer(1,P1,Dt) || S.Intent==EIntent::Pursue){Fail(TEXT("lost target"));return;}
        Barrier->DestroyComponent();
        S.Think=0;
        S.HP=45; PickupTime=0;
        Steer(1,Players[0],Dt);
        if(S.Intent!=EIntent::Recover) Fail(TEXT("pickup decision"));
        S.Last=P; S.Watch=.7f; S.Escape=S.Excursion=0;
        S.WatchGoal=P+FVector(800,0,0);
        DriveGuide(Guide,P+FVector(800,0,0),Dt,S);
        if(S.Intent!=EIntent::Escape || S.Retry<=0) Fail(TEXT("blocked route"));
        S.Think=0;S.Escape=0;
        Steer(1,P1,Dt);
        if(S.Intent!=EIntent::Cover){Fail(TEXT("cover"));return;}
        if(Guides[0] || Bots[0]->Origin!=Match->Opponents[0]) Fail(TEXT("stationary target"));
        UE_LOG(LogTemp,Display,TEXT("BOT complete seed=%d map=%s hard=%d"),Seed,*Match->Layout,bHard);
        FPlatformMisc::RequestExit(false);
    }
}

void AArenaMode::RunBotMatch(float Dt)
{
    // Keep the original stationary regression intact. The alternate fixture
    // crosses the home lane repeatedly and gives opponents time to respond.
    static const bool Patrol=FParse::Param(FCommandLine::Get(),TEXT("BotPatrol"));
    auto* P=Players[0].Get();
    P->bPractice=true;
    const bool Duel=UseDuelAI();
    if(Duel && Match->Warmup<=0){
        if(Guides.IsEmpty() || !Guides[0]){
            UE_LOG(LogTemp,Error,TEXT("DUEL missing first guide"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        // Observe actual travel and changes of lateral direction on bot zero
        // while the player repeatedly crosses the starting lane. No warps.
        const auto* Guide=Guides[0].Get();
        const FVector At=Guide->GetActorLocation();
        const FVector Lateral=FVector::UpVector^(P->GetActorLocation()-At).GetSafeNormal2D();
        const double Drift=Guide->GetVelocity()|Lateral;
        if(Stats[0].Sees && P->Health>0){
            if(Drift>110) CheckTime+=Dt;
            if(Drift<-110) Lap+=Dt;
        }
        MaxZ=FMath::Max(MaxZ,float(FVector::Dist2D(At,Bots[0]->Origin)));
        if(Match->Elapsed>=12 || Match->Winner>=0){
            UE_LOG(LogTemp,Display,TEXT("DUEL map=%s crossings=%d excursion=%.0f left=%.2f right=%.2f"),
                *Match->Layout,Leg,MaxZ,Lap,CheckTime);
            if(!Patrol || !Leg || MaxZ<180 || Lap<.16f || CheckTime<.16f){
                UE_LOG(LogTemp,Error,TEXT("DUEL movement failed"));
            }else{ UE_LOG(LogTemp,Display,TEXT("DUEL movement complete")); }
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    if(Match->Winner>=0 || Match->Elapsed>100){
        UE_LOG(LogTemp,Display,TEXT("BOT result map=%s profile=%s hard=%d seed=%d time=%.2f score=%d deaths=%d recoveries=%d stuck=%.2f pickups=%d"),
            *Match->Layout,*Match->Rules.Title,bHard,Seed,Match->Elapsed,P->Scorecard()->Frags,P->Scorecard()->Deaths,BotRecoveries,StuckTime,BotPickups);
        if(Patrol){
            UE_LOG(LogTemp,Display,TEXT("BOT patrol crossings=%d"),Leg);
            if(!Leg) UE_LOG(LogTemp,Error,TEXT("BOT patrol did not leave start"));
        }
        if(Match->Winner<0 || (!Patrol && P->Scorecard()->Frags!=Match->Rules.Goal)) UE_LOG(LogTemp,Error,TEXT("BOT match goal failed"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(Match->Warmup>0 || P->Health<=0) return;
    if(Patrol){
        const float Side=Leg%2?-1.f:1.f;
        const float Offset=P->GetActorLocation().Y-Spawn.Y;
        if(Side*Offset>=650.f) ++Leg;
        // Brief pauses at each end create repeatable turns and exposure.
        const float Direction=Leg%2?-1.f:1.f;
        if(Side!=Direction) Stage=36;
        if(Stage>0) --Stage;
        else P->AddMovementInput(FVector(0,Direction,0),1,true);
    }
    if(Duel) return;
    if((CheckTime-=Dt)>0) return;
    CheckTime=Patrol?.86f:.36f;
    const FVector Eye=P->Eyes->GetComponentLocation();
    for(int i=0;i<Bots.Num();++i){
        if(Stats[i].HP<=0) continue;
        const auto Aim=Bots[i]->Body->GetBoneLocation(TEXT("spine_03"));
        FHitResult H;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(BotMatch),false,P);
        if(!GetWorld()->LineTraceSingleByChannel(H,Eye,Aim,ECC_Visibility,Q) || H.GetActor()!=Bots[i]) continue;
        P->GetController()->SetControlRotation((Aim-Eye).Rotation());
        P->ServerPulse(false);
        break;
    }
}
