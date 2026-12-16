#include "ArenaMode.h"
#include "Fortress.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

void AArenaMode::ConfigureMatch()
{
    if(Match->Layout=="Sunlock" || Match->Layout=="Cableworks"){
        Fortress=MakeShared<FFortressMap>();
        if(!FFortressMap::Load(Match->Layout,*Fortress)){
            Fortress.Reset();
            Match->Notice=TEXT("Fortress data unavailable. Loading Foundry.");
            Match->Layout=TEXT("Foundry");
        }
    }
    FString Mode=UGameplayStatics::ParseOption(OptionsString,TEXT("Mode")).ToUpper();
    if(Mode.IsEmpty()) Mode=Fortress?TEXT("CTF"):TEXT("DM");
    if(Mode!="CTF" && Mode!="TDM" && Mode!="DM" && Mode!="INSTAGIB" && Mode!="FREEZE" && Mode!="INSTAFREEZE"){
        Match->Notice=TEXT("Unknown match mode. Loading Deathmatch.");
        Mode=TEXT("DM");
    }
    Match->Playlist=(Match->FreeRun || Match->Rules.Title=="SURGE")?TEXT("DM"):Mode;
    if(Match->FreezeGame()) Match->Rules.Goal=1;
    if(Match->Playlist!="CTF") return;
    Match->Rules.Goal=3;
    const FString Seconds=UGameplayStatics::ParseOption(OptionsString,TEXT("TimeLimit"));
    int32 Limit=0;
    if(Seconds.IsEmpty()) Match->TimeLimit=600;
    else if(LexTryParseString(Limit,*Seconds) && Limit>=0 && Limit<=86400) Match->TimeLimit=Limit;
    else {Match->TimeLimit=600;Match->Notice=TEXT("Invalid time limit. Using 10 minutes.");}
    const double Base=Match->Layout=="PumpHouse"?1800.:Match->Layout=="Spillway"?1750.:960.;
    Match->Flags.SetNum(2);
    for(int32 T=0;T<2;++T){
        HomeFlags[T]=Fortress?Fortress->Flags[T]:FVector(T?Base:-Base,0,0);
        CaptureZones[T]=Fortress?Fortress->Captures[T]:HomeFlags[T];
        CaptureRange[T]=Fortress?Fortress->CaptureRadii[T]:130;
        ReturnFlag(T);
    }
}

void AArenaState::OnFlags()
{
    if(!Ready && !HasAuthority()) return;
    for(int32 T=0;T<Flags.Num();++T){
        const auto& Flag=Flags[T];
        if(!Banners.IsValidIndex(T*2)){
            const FLinearColor Color=T?FLinearColor(.02f,.45f,1):FLinearColor(1,.035f,.008f);
            Banners.Add(Panel(Flag.Position,{5,5,169},Color,1.2f,false));
            Banners.Add(Panel(Flag.Position,{7,72,44},Color,2.8f,false));
        }
        Banners[T*2]->SetWorldLocation(Flag.Position+FVector(0,0,85));
        Banners[T*2+1]->SetWorldLocation(Flag.Position+FVector(0,36,144));
    }
}

void AArenaMode::ReturnFlag(int32 Team)
{
    auto& Flag=Match->Flags[Team];
    Flag.Carrier=-1;
    Flag.ReturnAt=0;
    Flag.Position=HomeFlags[Team];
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
            Flag.Carrier=-1;
            Flag.ReturnAt=Match->Elapsed+15;
            Flag.Position.Z-=88;
            Record(TEXT("objective.drop"),nullptr,T,PlayerId);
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
    if(Match->TimeLimit>0 && Match->Elapsed>=Match->TimeLimit && !Match->Overtime && Match->Winner<0){
        if(Match->TeamScores.X==Match->TeamScores.Y){
            Match->Overtime=true;
            Record(TEXT("round.overtime"));
        }else{
            Match->Winner=Match->TeamScores.X>Match->TeamScores.Y?0:1;
            Record(TEXT("round.win"),nullptr,FMath::Max(Match->TeamScores.X,Match->TeamScores.Y));
            OnRoundComplete();
            Match->ForceNetUpdate();
            return;
        }
    }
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
            const int32 Team=Card->Team, Enemy=1-Team;
            auto& Own=Match->Flags[Team];
            auto& Away=Match->Flags[Enemy];
            const FVector Feet=P->GetActorLocation()-FVector(0,0,88);
            const auto Near=[&](FVector Point,double Radius){
                return FMath::Abs(Feet.Z-Point.Z)<105 && FVector::Dist2D(Feet,Point)<Radius;
            };
            if(Phase==0 && Own.ReturnAt>0 && Near(Own.Position,105)){
                ReturnFlag(Team);
                Record(TEXT("objective.return"),P,Team);
            }
            if(Phase==1 && Away.Carrier<0 && Near(Away.Position,105)){
                Away.Carrier=Card->GetPlayerId();
                Away.ReturnAt=0;
                Away.Position=P->GetActorLocation();
                Record(TEXT("objective.take"),P,Enemy);
            }
            if(Phase==2 && Away.Carrier==Card->GetPlayerId() && Own.Home() && Near(CaptureZones[Team],CaptureRange[Team])){
                ReturnFlag(Enemy);
                Record(TEXT("objective.capture"),P,Enemy);
                ScoreTeam(P);
            }
        }
    }
    Match->OnFlags();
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
