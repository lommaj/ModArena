#include "ArenaMode.h"
#include "FacingWorlds.h"
#include "ArenaLagComp.h"
#include "Conversion/RelayMode.h"
#include "ArenaLimits.h"
#include "Fortress.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

void AArenaMode::ConfigureMatch()
{
    if(FFortressMap::IsFortressLayout(Match->Layout)){
        Fortress=MakeShared<FFortressMap>();
        if(!FFortressMap::Load(Match->Layout,*Fortress)){
            Fortress.Reset();
            Match->Notice=TEXT("Fortress data unavailable. Loading Foundry.");
            Match->Layout=TEXT("Foundry");
        }
    }
    FString Mode=UGameplayStatics::ParseOption(OptionsString,TEXT("Mode")).ToUpper();
    if(Mode==TEXT("CA")) Mode=TEXT("CLANARENA");
    if(Mode==TEXT("DOMINATION")) Mode=TEXT("DOM");
    if(Mode==TEXT("ATTACKDEFEND")) Mode=TEXT("AD");
    if(Fortress && Fortress->bAttackDefend && (Mode.IsEmpty() || Mode==TEXT("CTF"))) Mode=TEXT("AD");
    if(Mode.IsEmpty()) Mode=(Fortress || Match->Layout==TEXT("SpaceCTF") || Match->Layout==TEXT("FacingWorlds"))?TEXT("CTF"):TEXT("DM");
    if(Mode!="CTF" && Mode!="TDM" && Mode!="DM" && Mode!="INSTAGIB" && Mode!="FREEZE" && Mode!="INSTAFREEZE" && Mode!="INSTAFREEZECTF" &&
       Mode!="DUEL" && Mode!="CLANARENA" && Mode!="DOM" && Mode!="AD"){
        Match->Notice=TEXT("Unknown match mode. Loading Deathmatch.");
        Mode=TEXT("DM");
    }
    Match->Playlist=(Match->FreeRun || Match->Rules.Title=="SURGE")?TEXT("DM"):Mode;
    if(Match->DuelGame()){
        bool Invalid=false;
        const int32 ReqGoal=ArenaLimits::Read(OptionsString,TEXT("Target"),0,30,Invalid);
        Match->Rules.Goal=ReqGoal>0?ReqGoal:10;
        const FString Seconds=UGameplayStatics::ParseOption(OptionsString,TEXT("TimeLimit"));
        int32 Limit=0;
        Match->TimeLimit=(!Seconds.IsEmpty() && LexTryParseString(Limit,*Seconds) && Limit>=0 && Limit<=86400)?Limit:600;
        if(Match->BotSlots>1) Match->BotSlots=1;
        return;
    }
    if(Match->ClanArenaGame()){
        bool Invalid=false;
        const int32 ReqGoal=ArenaLimits::Read(OptionsString,TEXT("Target"),1,30,Invalid);
        Match->Rules.Goal=(!UGameplayStatics::ParseOption(OptionsString,TEXT("Target")).IsEmpty() && !Invalid && ReqGoal>0)?ReqGoal:10;
        Match->TimeLimit=0;
        return;
    }
    if(Match->AttackDefendGame() && Fortress && !Fortress->ControlPoints.IsEmpty()){
        Match->ControlPoints.Reset();
        const int32 MapAtkTeam=(Fortress->AttackerTeam==0 || Fortress->AttackerTeam==1)?Fortress->AttackerTeam:0;
        for(int32 I=0;I<Fortress->ControlPoints.Num();++I){
            int32 StageAtkTeam=MapAtkTeam;
            if(const FFortressStage* StageCfg=Fortress->Stages.FindByPredicate(
                [I](const FFortressStage& S){ return S.Index==I; })){
                if(StageCfg->AttackerTeam==0 || StageCfg->AttackerTeam==1) StageAtkTeam=StageCfg->AttackerTeam;
            }
            FArenaControlPoint CP;
            CP.Label=Fortress->ControlPoints[I].Label;
            CP.Position=Fortress->ControlPoints[I].Position;
            CP.OwnerTeam=1-StageAtkTeam; // Default: Blue(1) defends, Red(0) attacks; overridable via attackerTeam
            CP.Radius=Fortress->ControlPoints[I].Radius;
            CP.Stage=uint8(I);
            Match->ControlPoints.Add(CP);
        }
        Match->Rules.Goal=Match->ControlPoints.Num();
        Match->TimeLimit=600;
        Match->OnControlPoints();
        Match->ForceNetUpdate();
        return;
    }
    if(Match->DominationGame()){
        bool Invalid=false;
        const int32 ReqGoal=ArenaLimits::Read(OptionsString,TEXT("Target"),1,300,Invalid);
        Match->Rules.Goal=(!UGameplayStatics::ParseOption(OptionsString,TEXT("Target")).IsEmpty() && !Invalid && ReqGoal>0)?ReqGoal:100;
        const FString Seconds=UGameplayStatics::ParseOption(OptionsString,TEXT("TimeLimit"));
        int32 Limit=0;
        Match->TimeLimit=(!Seconds.IsEmpty() && LexTryParseString(Limit,*Seconds) && Limit>=0 && Limit<=86400)?Limit:600;
        Match->ControlPoints.Reset();
        auto AddCP=[&](FName Name,FVector Pos){
            FArenaControlPoint CP;
            CP.Label=Name; CP.Position=Pos; CP.OwnerTeam=-1; CP.Radius=160.f;
            Match->ControlPoints.Add(CP);
        };
        if(Match->Layout==TEXT("2Fort")){
            AddCP(TEXT("ALPHA"),{-3140,0,448});
            AddCP(TEXT("BRAVO"),{0,0,360});
            AddCP(TEXT("CHARLIE"),{3140,0,448});
        }else if(Match->Layout==TEXT("FacingWorlds")){
            AddCP(TEXT("ALPHA"),{-3160,0,0});
            AddCP(TEXT("BRAVO"),{0,0,FacingWorlds::Crest});
            AddCP(TEXT("CHARLIE"),{3160,0,0});
        }else if(Match->Layout==TEXT("Deck16")){
            AddCP(TEXT("ALPHA"),{-1240,0,260});
            AddCP(TEXT("BRAVO"),{0,1120,260});
            AddCP(TEXT("CHARLIE"),{1240,0,260});
        }else if(Match->Layout==TEXT("Morpheus")){
            AddCP(TEXT("ALPHA"),{480,-950,120});
            AddCP(TEXT("BRAVO"),{250,900,120});
            AddCP(TEXT("CHARLIE"),{-1250,-650,700});
        }else if(Match->Layout==TEXT("PumpHouse")){
            AddCP(TEXT("ALPHA"),{-1200,0,0});
            AddCP(TEXT("BRAVO"),{0,1200,300});
            AddCP(TEXT("CHARLIE"),{1200,0,0});
        }else if(Match->Layout==TEXT("Spillway")){
            AddCP(TEXT("ALPHA"),{-1250,0,0});
            AddCP(TEXT("BRAVO"),{0,-1100,312});
            AddCP(TEXT("CHARLIE"),{1250,0,0});
        }else if(Match->Layout==TEXT("Orbital") || Match->Layout==TEXT("LongestYard")){
            AddCP(TEXT("ALPHA"),{-1150,0,200});
            AddCP(TEXT("BRAVO"),{0,0,520});
            AddCP(TEXT("CHARLIE"),{1150,0,200});
        }else{
            AddCP(TEXT("ALPHA"),{-900,0,0});
            AddCP(TEXT("BRAVO"),{0,900,280});
            AddCP(TEXT("CHARLIE"),{900,0,0});
        }
        Match->OnControlPoints();
        return;
    }
    if(Match->FreezeGame() && !Match->CaptureGame()){
        bool Invalid=false;
        Match->Rules.Goal=FMath::Max(3,ArenaLimits::Read(OptionsString,TEXT("Target"),3,30,Invalid));
        Match->TimeLimit=0;
        if(Invalid) Match->Notice=TEXT("Invalid Freeze target. First to 3 points.");
    }
    if(!Match->CaptureGame()) return;
    Match->Rules.Goal=3;
    const FString Seconds=UGameplayStatics::ParseOption(OptionsString,TEXT("TimeLimit"));
    int32 Limit=0;
    if(Seconds.IsEmpty()) Match->TimeLimit=600;
    else if(LexTryParseString(Limit,*Seconds) && Limit>=0 && Limit<=86400) Match->TimeLimit=Limit;
    else {Match->TimeLimit=600;Match->Notice=TEXT("Invalid time limit. Using 10 minutes.");}
    const double Base=Match->Layout=="PumpHouse"?1800.:Match->Layout=="Spillway"?1750.:960.;
    Match->Flags.SetNum(2);
    for(int32 T=0;T<2;++T){
        if(Fortress){
            HomeFlags[T]=Fortress->Flags[T];
            CaptureZones[T]=Fortress->Captures[T];
        }else if(Match->Layout==TEXT("SpaceCTF")){
            HomeFlags[T]=FVector(T?2620.:-2620.,0.,280.);
            CaptureZones[T]=HomeFlags[T];
        }else if(Match->Layout==TEXT("FacingWorlds")){
            HomeFlags[T]=FacingWorlds::Flag(T?1.:-1.);
            CaptureZones[T]=HomeFlags[T];
        }else{
            HomeFlags[T]=FVector(T?Base:-Base,0,0);
            CaptureZones[T]=HomeFlags[T];
        }
        Match->Flags[T].Capture=CaptureZones[T];
        CaptureRange[T]=Fortress?Fortress->CaptureRadii[T]:140;
        ReturnFlag(T);
    }
}

void AArenaState::OnFlags()
{
    if(!Ready && !HasAuthority()) return;
    static const TCHAR* FlagPath=TEXT("/Game/Pickups/Roster/SM_Obj_Flag");
    static TWeakObjectPtr<UStaticMesh> CachedFlagMesh;
    static bool bFlagProbed=false;
    if(!bFlagProbed){
        bFlagProbed=true;
        CachedFlagMesh=FPackageName::DoesPackageExist(FlagPath)?LoadObject<UStaticMesh>(nullptr,FlagPath):nullptr;
    }
    UStaticMesh* AuthoredFlag=CachedFlagMesh.Get();
    for(int32 T=0;T<Flags.Num();++T){
        const auto& Flag=Flags[T];
        if(!Banners.IsValidIndex(T*2)){
            const FLinearColor Color=T?FLinearColor(.08f,.50f,1.f):FLinearColor(1.f,.12f,.06f);
            if(AuthoredFlag){
                auto* FlagMesh=NewObject<UStaticMeshComponent>(this);
                FlagMesh->SetMobility(EComponentMobility::Movable);
                FlagMesh->SetStaticMesh(AuthoredFlag);
                // The shared flag art is blue; the red team gets its own cloth.
                static const TCHAR* RedPath=TEXT("/Game/Pickups/Roster/M_SM_Obj_FlagRed");
                if(!T && FPackageName::DoesPackageExist(RedPath)){
                    if(auto* Red=LoadObject<UMaterialInterface>(nullptr,RedPath)) FlagMesh->SetMaterial(0,Red);
                }
                FlagMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                FlagMesh->SetGenerateOverlapEvents(false);
                FlagMesh->SetCanEverAffectNavigation(false);
                FlagMesh->SetCastShadow(false);
                FlagMesh->RegisterComponent();
                if(auto* MID=FlagMesh->CreateDynamicMaterialInstance(0)){
                    MID->SetVectorParameterValue(TEXT("TeamTint"),Color);
                    MID->SetScalarParameterValue(TEXT("TeamMix"),0.65f);
                }
                Banners.Add(FlagMesh);
                auto* Dummy=Panel(Flag.Position,{1,1,1},Color,0.f,false);
                if(Dummy) Dummy->SetVisibility(false);
                Banners.Add(Dummy);
            }else{
                Banners.Add(Panel(Flag.Position,{5,5,169},Color,1.2f,false));
                Banners.Add(Panel(Flag.Position,{7,72,44},Color,2.8f,false));
            }
        }
        if(AuthoredFlag){
            Banners[T*2]->SetWorldLocation(Flag.Position);
            Banners[T*2+1]->SetWorldLocation(Flag.Position);
        }else{
            Banners[T*2]->SetWorldLocation(Flag.Position+FVector(0,0,85));
            Banners[T*2+1]->SetWorldLocation(Flag.Position+FVector(0,36,144));
        }
    }
}

void AArenaMode::ReturnFlag(int32 Team)
{
    auto& Flag=Match->Flags[Team];
    Flag.Carrier=-1;
    Flag.ReturnAt=0;
    Flag.Position=HomeFlags[Team];
}

bool FacingWorlds::FindDrop(UWorld& World,const FCollisionQueryParams& Query,FVector& Position)
{
    FHitResult Floor;
    const FVector End(Position.X,Position.Y,-320.);
    if(!World.LineTraceSingleByChannel(Floor,Position,End,ECC_WorldStatic,Query) ||
       Floor.bStartPenetrating || Floor.ImpactNormal.Z<.7) return false;
    Position=Floor.ImpactPoint;
    return true;
}

void AArenaMode::ReleaseFlags(int32 PlayerId,bool bReturn)
{
    if(!Match || PlayerId<0) return;
    for(int32 T=0;T<Match->Flags.Num();++T){
        auto& Flag=Match->Flags[T];
        if(Flag.Carrier!=PlayerId) continue;
        if(bReturn || Flag.Position.Z<-100){
            ReturnFlag(T);
            Record(TEXT("objective.return"),nullptr,T,PlayerId);
        }else{
            FHitResult FloorHit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FlagDrop),false);
            for(const auto& P:Players) if(IsValid(P.Get())) Query.AddIgnoredActor(P.Get());
            const FVector TraceStart=Flag.Position;
            const FVector TraceEnd=TraceStart-FVector(0,0,2000.);
            bool bUnsupported=false;
            if(Match->Layout==TEXT("FacingWorlds")){
                bUnsupported=!FacingWorlds::FindDrop(*GetWorld(),Query,Flag.Position);
            }else if(GetWorld()->LineTraceSingleByChannel(FloorHit,TraceStart,TraceEnd,ECC_WorldStatic,Query) && FloorHit.bBlockingHit){
                Flag.Position=FloorHit.ImpactPoint;
            }else{
                Flag.Position.Z-=88.;
            }
            bool bInHazard=bUnsupported || Flag.Position.Z<-100.;
            for(const auto& Z:Match->HazardZones)
                if(Z.bReturnFlags && Z.Bounds.IsInside(Flag.Position)){ bInHazard=true; break; }
            if(bInHazard){
                ReturnFlag(T);
                Record(TEXT("objective.return"),nullptr,T,PlayerId);
            }else{
                Flag.Carrier=-1;
                Flag.ReturnAt=Match->Elapsed+15;
                Record(TEXT("objective.drop"),nullptr,T,PlayerId);
            }
        }
        Match->OnFlags();
        Match->ForceNetUpdate();
    }
}

void AArenaMode::ScoreTeam(AArenaRunner* Player)
{
    if(Match->Winner>=0 || !Player->Scorecard()) return;
    const int32 Team=Player->Scorecard()->Team;
    if(Team!=0 && Team!=1) return;
    const int32 Total=++Match->TeamScores[Team];
    Record(TEXT("score.team"),Player,Total);
    if(Total>=Match->Rules.Goal || Match->Overtime){
        Match->Winner=Team;
        Record(TEXT("round.win"),Player,Total);
        OnRoundComplete();
    }
    Match->ForceNetUpdate();
}

void AArenaMode::UpdateObjectives(float Dt)
{
    if(Fortress){
        for(auto& P:Players){
            if(P->Health<=0 || P->PadDelay>0) continue;
            for(const auto& Pad:Fortress->Pads){
                const FVector At=P->GetActorLocation();
                if(FVector::Dist2D(At,Pad.Start)>Pad.Radius || FMath::Abs(At.Z-Pad.Start.Z-88)>36) continue;
                const double Flight=Pad.FlightSeconds;
                FVector V=(Pad.End+FVector(0,0,88)-At)/Flight;
                V.Z-=.5*P->GetCharacterMovement()->GetGravityZ()*Flight;
                P->LaunchCharacter(V,true,true);
                P->PadDelay=Pad.FlightSeconds+.35f;
                P->Feedback(6);
                Record(TEXT("movement.pad"),P);
                break;
            }
        }
    }
    if(Match->Flags.Num()!=2) return;
    ResolveDeadline();
    if(Match->Winner>=0) return;
    for(int32 T=0;T<2;++T){
        auto& Flag=Match->Flags[T];
        if(Flag.ReturnAt>0 && Match->Elapsed>=Flag.ReturnAt){
            ReturnFlag(T);
            Record(TEXT("objective.return"),nullptr,T);
        }
        if(Flag.Carrier>=0){
            bool Found=false;
            for(const auto& P:Players){
                if(P->Scorecard() && P->Scorecard()->GetPlayerId()==Flag.Carrier){
                    Flag.Position=P->GetActorLocation();
                    Found=true;
                    break;
                }
            }
            if(!Found) ReturnFlag(T);
        }
    }
    // Resolve friendly returns before enemy touches and score last, in join order.
    for(int32 Phase=0;Phase<3;++Phase){
        for(auto& P:Players){
            auto* Card=P->Scorecard();
            if(!Card || !Match->Flags.IsValidIndex(Card->Team) || P->Health<=0 || Match->Winner>=0) continue;
            auto* Spy=Cast<ARelayRunner>(P.Get());
            if(Spy && Spy->bFeigning) continue;
            const int32 Team=Card->Team, Enemy=1-Team;
            auto& Own=Match->Flags[Team];
            auto& Away=Match->Flags[Enemy];
            const FVector Feet=P->GetActorLocation()-FVector(0,0,88);
            const auto Near=[&](FVector Point,double Radius){
                return FMath::Abs(Feet.Z-Point.Z)<105 && FVector::Dist2D(Feet,Point)<Radius;
            };
            if(Phase==0 && Own.ReturnAt>0 && Near(Own.Position,105)){
                if(Spy) Spy->BreakDisguise();
                ReturnFlag(Team);
                Record(TEXT("objective.return"),P,Team);
            }
            if(Phase==1 && Away.Carrier<0 && Near(Away.Position,105)){
                if(Spy) Spy->BreakDisguise();
                Away.Carrier=Card->GetPlayerId();
                Away.ReturnAt=0;
                Away.Position=P->GetActorLocation();
                P->ClientMedal(TEXT("FLAG TAKEN"),TEXT("RETURN TO YOUR BASE"),1);
                Record(TEXT("objective.take"),P,Enemy);
            }
            if(Phase==2 && Away.Carrier==Card->GetPlayerId() && Own.Home() && Near(CaptureZones[Team],CaptureRange[Team])){
                if(Spy) Spy->BreakDisguise();
                ReturnFlag(Enemy);
                P->ClientMedal(TEXT("FLAG CAPTURED"),TEXT("TEAM POINT SCORED"),0);
                Record(TEXT("objective.capture"),P,Enemy);
                ScoreTeam(P);
            }
        }
    }
    Match->OnFlags();
}

void AArenaState::OnControlPoints()
{
    if(!Ready && !HasAuthority()) return;
    for(int32 I=0;I<ControlPoints.Num();++I){
        const auto& CP=ControlPoints[I];
        const FLinearColor Col=CP.OwnerTeam==0?FLinearColor(1.f,.16f,.08f):
            CP.OwnerTeam==1?FLinearColor(.10f,.54f,1.f):FLinearColor(1.f,.82f,.22f);
        if(!ControlBeacons.IsValidIndex(I*2)){
            ControlBeacons.Add(Panel(CP.Position+FVector(0,0,4.),{220,220,8},Col,3.5f,false));
            ControlBeacons.Add(Panel(CP.Position+FVector(0,0,120.),{22,22,220},Col,6.f,false));
        }
        for(int32 K=0;K<2;++K){
            if(UStaticMeshComponent* Comp=ControlBeacons[I*2+K].Get()){
                if(auto* MID=Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(0)))
                    MID->SetVectorParameterValue(TEXT("Tint"),Col);
            }
        }
    }
}

void AArenaMode::UpdateDomination(float Dt)
{
    if(!Match || !Match->DominationGame() || Match->Winner>=0 || Match->ControlPoints.IsEmpty()) return;
    bool bChanged=false;
    for(int32 I=0;I<Match->ControlPoints.Num();++I){
        auto& CP=Match->ControlPoints[I];
        int32 TouchingTeam=-1;
        bool bContested=false;
        AArenaRunner* Capturer=nullptr;
        for(auto& P:Players){
            if(!IsValid(P) || P->Health<=0 || !P->Scorecard()) continue;
            const FVector Feet=P->GetActorLocation()-FVector(0,0,88);
            if(FMath::Abs(Feet.Z-CP.Position.Z)<115. && FVector::Dist2D(Feet,CP.Position)<CP.Radius){
                const int32 Team=P->Scorecard()->Team;
                if(Team!=0 && Team!=1) continue;
                if(TouchingTeam<0){ TouchingTeam=Team; Capturer=P; }
                else if(TouchingTeam!=Team){ bContested=true; break; }
            }
        }
        if(!bContested && TouchingTeam>=0 && TouchingTeam!=CP.OwnerTeam){
            CP.OwnerTeam=TouchingTeam;
            CP.CaptureProgress=1.f;
            bChanged=true;
            if(Capturer){
                Capturer->Feedback(7);
                Capturer->ClientMedal(FString::Printf(TEXT("%s CAPTURED"),*CP.Label.ToString()),TEXT("CONTROL POINT SECURED"),TouchingTeam==0?2:0);
                Match->Announce(TEXT("objective.control"),Capturer->Scorecard()->GetPlayerId(),I);
                Record(TEXT("objective.control"),Capturer,I);
            }
        }
    }
    if(bChanged){
        Match->OnControlPoints();
        Match->ForceNetUpdate();
    }
    DominationTickAccum+=Dt;
    if(DominationTickAccum>=2.0f){
        DominationTickAccum-=2.0f;
        int32 Owned[2]={0,0};
        for(const auto& CP:Match->ControlPoints)
            if(CP.OwnerTeam==0 || CP.OwnerTeam==1) ++Owned[CP.OwnerTeam];
        for(int32 T=0;T<2;++T){
            if(Owned[T]<=0) continue;
            Match->TeamScores[T]+=Owned[T];
            if(Match->TeamScores[T]>=Match->Rules.Goal || Match->Overtime){
                Match->Winner=T;
                Record(TEXT("round.win"),nullptr,Match->TeamScores[T]);
                OnRoundComplete();
                break;
            }
        }
        Match->ForceNetUpdate();
    }
}

void AArenaMode::UpdateClanArena(float Dt)
{
    if(!Match || !Match->ClanArenaGame() || Match->Winner>=0 || Match->Warmup>0) return;
    int32 Present[2]={0,0}, Alive[2]={0,0};
    AArenaRunner* Survivor[2]={nullptr,nullptr};
    for(auto& P:Players){
        if(!IsValid(P) || !P->Scorecard() || P->Scorecard()->IsOnlyASpectator()) continue;
        const int32 T=P->Scorecard()->Team;
        if(T!=0 && T!=1) continue;
        ++Present[T];
        if(P->Health>0){ ++Alive[T]; Survivor[T]=P; }
    }
    if(Present[0]==0 || Present[1]==0) return;
    int32 RoundWin=-1;
    if(Alive[0]==0 && Alive[1]>0) RoundWin=1;
    else if(Alive[1]==0 && Alive[0]>0) RoundWin=0;
    else if(Alive[0]==0 && Alive[1]==0) RoundWin=0; // simultaneous draw defaults round reset
    else return;

    if(Survivor[RoundWin]) ScoreTeam(Survivor[RoundWin]);
    else{
        ++Match->TeamScores[RoundWin];
        if(Match->TeamScores[RoundWin]>=Match->Rules.Goal || Match->Overtime){
            Match->Winner=RoundWin;
            OnRoundComplete();
        }
    }
    if(Match->Winner>=0) return;
    ++Match->RoundNumber;
    Match->Warmup=3.f;
    Match->Notice=RoundWin==0?TEXT("RED TEAM WINS THE ROUND"):TEXT("BLUE TEAM WINS THE ROUND");
    for(auto& P:Players) if(IsValid(P)) ResetRunner(P);
    Match->ForceNetUpdate();
}

void AArenaMode::UpdateHazardsAndTeleporters(float Dt)
{
    if(!Match || Match->Winner>=0) return;
    for(auto& P:Players){
        if(!IsValid(P) || P->Health<=0 || P->Frozen) continue;
        P->TeleportCooldown=FMath::Max(0.f,P->TeleportCooldown-Dt);
        const FVector Loc=P->GetActorLocation();
        // 1. World Portal Teleporters (with exit telefragging!)
        if(P->TeleportCooldown<=0.f && !Match->Teleporters.IsEmpty()){
            for(const auto& Tel:Match->Teleporters){
                if(FVector::Dist2D(Loc,Tel.Entry)<Tel.Radius && FMath::Abs(Loc.Z-Tel.Entry.Z-88.)<115.){
                    const FVector Dest=Tel.Exit+FVector(0,0,92.);
                    // An ally or a protected enemy may survive an exit contact. Queue at
                    // the entry until both upright capsules fit, including in mid-jump.
                    const auto* Body=P->GetCapsuleComponent();
                    auto OccupiesExit=[&](const TObjectPtr<AArenaRunner>& Other){
                        if(!IsValid(Other) || Other==P || Other->Health<=0) return false;
                        const auto* Capsule=Other->GetCapsuleComponent();
                        const FVector Delta=Other->GetActorLocation()-Dest;
                        const double Radii=Body->GetScaledCapsuleRadius()+Capsule->GetScaledCapsuleRadius();
                        const double Ends=Body->GetScaledCapsuleHalfHeight()+Capsule->GetScaledCapsuleHalfHeight()-Radii;
                        return Delta.SizeSquared2D()+FMath::Square(FMath::Max(0.,FMath::Abs(Delta.Z)-Ends))<Radii*Radii;
                    };
                    if(Match->TeamGame() && Players.ContainsByPredicate([&](const auto& Other){
                        return OccupiesExit(Other) && P->Scorecard() && Other->Scorecard() &&
                            P->Scorecard()->Team==Other->Scorecard()->Team;
                    })) break;
                    for(auto& Other:Players){
                        if(!IsValid(Other) || Other==P || Other->Health<=0) continue;
                        if(FVector::DistSquared(Other->GetActorLocation(),Dest)<92.*92.)
                            HurtPlayer(Other,500,P,nullptr,true,true,true,EArenaFatalSource::Explosion);
                    }
                    if(Players.ContainsByPredicate(OccupiesExit)) break;
                    const double Speed2D=FMath::Max(460.,P->GetVelocity().Size2D());
                    const FVector ExitDir=FRotator(0.f,Tel.ExitYaw,0.f).Vector();
                    if(!P->SetActorLocation(Dest,false,nullptr,ETeleportType::TeleportPhysics)) break;
                    // Another entrant can kill this carrier before the next objective tick.
                    if(const auto* Card=P->Scorecard()){
                        for(auto& Flag:Match->Flags)
                            if(Flag.Carrier>=0 && Flag.Carrier==Card->GetPlayerId()) Flag.Position=P->GetActorLocation();
                    }
                    P->LaunchCharacter(ExitDir*Speed2D+FVector(0,0,120.),true,true);
                    if(LagComp) LagComp->Clear(P);
                    if(auto* PC=Cast<APlayerController>(P->GetController())){
                        const FRotator Rot(0.f,Tel.ExitYaw,0.f);
                        PC->SetControlRotation(Rot);
                        PC->ClientSetRotation(Rot,true);
                    }
                    P->TeleportCooldown=0.55f;
                    P->Feedback(6);
                    Record(TEXT("movement.teleport"),P);
                    break;
                }
            }
        }
        // 2. Hazard Volumes (Void / Acid / Lava)
        if(!Match->HazardZones.IsEmpty() && !Automated){
            const FVector CurLoc=P->GetActorLocation();
            for(const auto& Zone:Match->HazardZones){
                if(!Zone.Bounds.IsInside(CurLoc)) continue;
                if(Zone.bInstantKill){
                    if(P->Scorecard() && Zone.bReturnFlags) ReleaseFlags(P->Scorecard()->GetPlayerId(),true);
                    HurtPlayer(P,999,nullptr,nullptr,false,false,true,EArenaFatalSource::Ordinary);
                    break;
                }
                // Non-instant hazards (Acid/Lava) are absorbed by Q3A Battle Suit!
                if(P->BattleSuitTime>0.f) break;
                P->HazardTickAccum+=Dt;
                if(P->HazardTickAccum>=FMath::Max(0.1f,Zone.TickInterval)){
                    P->HazardTickAccum=0.f;
                    HurtPlayer(P,Zone.DamagePerTick,nullptr,nullptr,false,false,true,EArenaFatalSource::Ordinary);
                }
                break;
            }
        }
    }
}

bool AArenaMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    if(A->Scorecard()->Team!=0 || B->Scorecard()->Team!=1) return false;
    HurtPlayer(A,100,A);
    if(A->Health!=100) return false;
    if(Match->Playlist=="TDM"){
        Match->Rules.Goal=2;
        HurtPlayer(B,110,A);
        HurtPlayer(B,110,A);
        if(Match->TeamScores!=FIntPoint(1,0) || B->Scorecard()->Deaths!=1) return false;
        ResetRunner(B);
        if(B->GetActorLocation().X<=0 || B->Health!=100) return false;
        HurtPlayer(B,110,A);
        Award(B);
        return Match->Winner==0 && Match->TeamScores==FIntPoint(2,0);
    }
    if(Match->Flags.Num()!=2) return false;
    auto Place=[](AArenaRunner* P,FVector Surface){
        P->SetActorLocation(Surface+FVector(0,0,88),false,nullptr,ETeleportType::TeleportPhysics);
        P->GetCharacterMovement()->StopMovementImmediately();
    };
    Place(A,HomeFlags[1]); Place(B,HomeFlags[0]);
    UpdateObjectives(0);
    if(Match->Flags[0].Carrier!=B->Scorecard()->GetPlayerId() || Match->Flags[1].Carrier!=A->Scorecard()->GetPlayerId()) return false;
    Place(A,CaptureZones[0]);
    UpdateObjectives(0);
    if(Match->TeamScores!=FIntPoint::ZeroValue) return false;
    HurtPlayer(A,120,B);
    if(Match->Flags[1].ReturnAt<=0 || Match->TeamScores!=FIntPoint::ZeroValue) return false;
    Place(B,CaptureZones[0]);
    UpdateObjectives(0);
    if(!Match->Flags[1].Home()) return false;
    ReleaseFlags(B->Scorecard()->GetPlayerId(),true);
    ResetRunner(A);
    ResetRunner(B);
    if(!Match->Flags[0].Home()) return false;
    for(int32 Count=1;Count<=3;++Count){
        Place(A,HomeFlags[1]); UpdateObjectives(0);
        Place(A,CaptureZones[0]); UpdateObjectives(0);
        if(Match->TeamScores.X!=Count || Match->TeamScores.Y || !Match->Flags[1].Home()) return false;
    }
    return Match->Winner==0;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Conversion/SurgeMode.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaModeBoundariesTest,
    "ModArena.Rules.ModeBoundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaModeBoundariesTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ModArenaMode5TestWorld"));
    TestNotNull(TEXT("Transient world created"), World);
    if (!World) return false;

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    auto MakeRunner = [&](int32 Id, int32 Team, const FVector& Loc) -> AArenaRunner*
    {
        AArenaRunner* R = World->SpawnActor<AArenaRunner>(AArenaRunner::StaticClass(), Loc, FRotator::ZeroRotator, SP);
        AArenaPlayer* PS = World->SpawnActor<AArenaPlayer>(AArenaPlayer::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        PS->SetPlayerId(Id);
        PS->Team = Team;
        R->SetPlayerState(PS);
        R->Health = 100;
        R->Grace = 0.f;
        return R;
    };

    // 1. Surge 404 / 405 / 406 cm boundary, Z-independence, and triple-point overshoot.
    {
        ASurgeMode* Surge = World->SpawnActor<ASurgeMode>(ASurgeMode::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        ASurgeState* SState = World->SpawnActor<ASurgeState>(ASurgeState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        Surge->Match = SState;
        SState->Playlist = TEXT("DM");
        SState->Rules.Goal = 12;
        SState->Warmup = 0.f;
        SState->Winner = -1;

        AArenaRunner* Shooter = MakeRunner(101, -1, FVector(404.f, 0.f, 92.f));
        TestEqual(TEXT("Surge 404 cm awards 3 pts"), Surge->PointsForFrag(Shooter), 3);

        Shooter->SetActorLocation(FVector(405.f, 0.f, 92.f));
        TestEqual(TEXT("Surge exact 405 cm boundary awards 3 pts"), Surge->PointsForFrag(Shooter), 3);

        Shooter->SetActorLocation(FVector(405.f, 0.f, 650.f));
        TestEqual(TEXT("Surge 405 cm elevated ignores Z height (3 pts)"), Surge->PointsForFrag(Shooter), 3);

        Shooter->SetActorLocation(FVector(406.f, 0.f, 92.f));
        TestEqual(TEXT("Surge 406 cm awards 1 pt"), Surge->PointsForFrag(Shooter), 1);

        // Standing inside awards 0 without a frag; triple-point overshoot locks single win.
        Shooter->SetActorLocation(FVector(200.f, 0.f, 92.f));
        Shooter->Scorecard()->Frags = 10;
        Surge->Award(Shooter, 202);
        TestEqual(TEXT("Surge triple-point overshoot reaches 13 (> Goal 12)"), Shooter->Scorecard()->Frags, 13);
        TestEqual(TEXT("Surge winner locked to shooter on overshoot"), SState->Winner, 101);
        Surge->Award(Shooter, 203);
        TestEqual(TEXT("Post-win award ignored (single win)"), Shooter->Scorecard()->Frags, 13);
    }

    // 2. CTF & TDM rules: warmup guard, same-team immunity, hazard/self death, elevated zone, simultaneous return+capture, 15s drop expiry, sudden death.
    {
        AArenaMode* Mode = World->SpawnActor<AArenaMode>(AArenaMode::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AArenaState* State = World->SpawnActor<AArenaState>(AArenaState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        Mode->Match = State;
        State->Playlist = TEXT("CTF");
        State->Rules.Goal = 3;
        State->Flags.SetNum(2);
        Mode->HomeFlags[0] = FVector(-1000.f, 0.f, 0.f);
        Mode->HomeFlags[1] = FVector(1000.f, 0.f, 0.f);
        Mode->CaptureZones[0] = FVector(-1000.f, 0.f, 300.f); // Elevated gallery (Cableworks-style)
        Mode->CaptureZones[1] = FVector(1000.f, 0.f, 0.f);
        Mode->CaptureRange[0] = 130.f;
        Mode->CaptureRange[1] = 130.f;
        Mode->ReturnFlag(0);
        Mode->ReturnFlag(1);

        AArenaRunner* Red1 = MakeRunner(1, 0, FVector(-1000.f, 0.f, 88.f));
        AArenaRunner* Red2 = MakeRunner(2, 0, FVector(-800.f, 0.f, 88.f));
        AArenaRunner* Blue1 = MakeRunner(3, 1, FVector(1000.f, 0.f, 88.f));
        Mode->Players = { Red1, Red2, Blue1 };

        // Warmup guard blocks damage & scoring.
        State->Warmup = 2.f;
        Mode->HurtPlayer(Blue1, 100, Red1);
        TestEqual(TEXT("Warmup blocks damage"), Blue1->Health, 100);
        State->Warmup = 0.f;

        // Same-team hit deals 0 damage.
        Mode->HurtPlayer(Red2, 50, Red1);
        TestEqual(TEXT("Same-team hit blocked"), Red2->Health, 100);

        // Hazard / environmental death increments Deaths only (no frag or team score).
        Mode->HurtPlayer(Blue1, 120, nullptr);
        TestEqual(TEXT("Hazard death sets HP=0"), Blue1->Health, 0);
        TestEqual(TEXT("Hazard death increments victim Deaths"), Blue1->Scorecard()->Deaths, 1);
        TestEqual(TEXT("Hazard death awards 0 team points"), State->TeamScores, FIntPoint::ZeroValue);
        Blue1->Health = 100;

        // Elevated zone false-capture prevention: Red1 carries Blue flag directly underneath elevated Red capture zone (Z=0 vs Z=300).
        State->Flags[1].Carrier = 1;
        Red1->SetActorLocation(FVector(-1000.f, 0.f, 88.f)); // Feet at Z=0
        Mode->UpdateObjectives(0.f);
        TestEqual(TEXT("Standing underneath elevated capture zone cannot score"), State->TeamScores, FIntPoint::ZeroValue);

        // Home flag missing blocks capture even at exact elevated capture zone.
        State->Flags[0].Carrier = -1;
        State->Flags[0].Position = FVector(-400.f, 0.f, 0.f);
        State->Flags[0].ReturnAt = 15.f;
        Red1->SetActorLocation(FVector(-1000.f, 0.f, 388.f)); // Feet at Z=300
        Mode->UpdateObjectives(0.f);
        TestEqual(TEXT("Capture blocked while home flag is dropped away"), State->TeamScores, FIntPoint::ZeroValue);

        // Simultaneous flag return (Red2 touches dropped Red flag) + capture (Red1 on Red zone) on same tick!
        Red2->SetActorLocation(FVector(-400.f, 0.f, 88.f));
        Mode->UpdateObjectives(0.f);
        TestTrue(TEXT("Simultaneous tick returned Red home flag"), State->Flags[0].Home());
        TestTrue(TEXT("Simultaneous tick returned Blue flag after capture"), State->Flags[1].Home());
        TestEqual(TEXT("Simultaneous tick awarded Red capture (1-0)"), State->TeamScores, FIntPoint(1, 0));

        // Dropped flag 15-second expiry.
        State->Elapsed = 10.f;
        State->Flags[1].Carrier = 1;
        State->Flags[1].Position = FVector(200.f, 0.f, 88.f);
        Mode->ReleaseFlags(1, false);
        TestEqual(TEXT("Dropped flag sets 15s return deadline"), State->Flags[1].ReturnAt, 25.f);
        State->Elapsed = 24.9f;
        Mode->UpdateObjectives(0.f);
        TestFalse(TEXT("Flag stays dropped before 15s expiry"), State->Flags[1].Home());
        State->Elapsed = 25.0f;
        Mode->UpdateObjectives(0.f);
        TestTrue(TEXT("Flag auto-returns at exact 15s expiry"), State->Flags[1].Home());

        // Sudden death (Overtime): next capture wins immediately.
        State->TeamScores = FIntPoint(1, 1);
        State->Overtime = true;
        State->Flags[0].Carrier = 3; // Blue1 carries Red flag
        Blue1->SetActorLocation(FVector(1000.f, 0.f, 88.f));
        Mode->UpdateObjectives(0.f);
        TestEqual(TEXT("Overtime capture awards 1-2"), State->TeamScores, FIntPoint(1, 2));
        TestEqual(TEXT("Overtime capture immediately locks Blue winner"), State->Winner, 1);
    }

    World->DestroyWorld(false);
    return true;
}
#endif
