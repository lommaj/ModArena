#include "ArenaLifecycle.h"
#include "ArenaMode.h"

bool FArenaLifecycle::Start(const TArray<FArenaPhase>& Phases,double Now,FString& Error)
{
    Error.Reset();
    if(State.Serial || Phases.IsEmpty()){
        Error=TEXT("Lifecycle already started or missing its initial phase");
        return false;
    }
    TMap<FName,FArenaPhase> Checked;
    for(const auto& P:Phases){
        if(P.Name.IsNone() || Checked.Contains(P.Name)){
            Error=FString::Printf(TEXT("Empty or duplicate phase %s"),*P.Name.ToString());
            return false;
        }
        if(P.Seconds<0 || (P.Seconds>0)!=P.Routes.Contains("Timeout")){
            Error=FString::Printf(TEXT("Phase %s needs a positive duration and Timeout together"),*P.Name.ToString());
            return false;
        }
        Checked.Add(P.Name,P);
    }
    for(const auto& P:Phases){
        for(const auto& R:P.Routes){
            if(R.Key.IsNone() || R.Key=="Start" || !Checked.Contains(R.Value)){
                Error=FString::Printf(TEXT("Invalid %s route %s -> %s"),*P.Name.ToString(),*R.Key.ToString(),*R.Value.ToString());
                return false;
            }
        }
    }
    Table=MoveTemp(Checked);
    Enter(Phases[0].Name,"Start",Now);
    return true;
}

void FArenaLifecycle::Enter(FName Name,FName Cause,double Now)
{
    State.Previous=State.Phase;
    State.Phase=Name;
    State.Cause=Cause;
    ++State.Serial;
    State.Seconds=Table.FindChecked(Name).Seconds;
    State.Deadline=State.Seconds>0?Now+State.Seconds:0;
}

bool FArenaLifecycle::Signal(FName Event,double Now)
{
    if(!State.Serial || Event=="Timeout" || State.Expired(Now)) return false;
    const FName* Target=Table.FindChecked(State.Phase).Routes.Find(Event);
    if(!Target) return false;
    Enter(*Target,Event,Now);
    return true;
}

bool FArenaLifecycle::Advance(double Now)
{
    if(!State.Expired(Now)) return false;
    Enter(Table.FindChecked(State.Phase).Routes.FindChecked("Timeout"),"Timeout",Now);
    return true;
}

void AArenaState::OnRep_Flow()
{
    UE_LOG(LogTemp,Display,TEXT("FLOW %s phase=%s cause=%s serial=%d seconds=%d"),
        HasAuthority()?TEXT("server"):TEXT("client"),*Flow.Phase.ToString(),*Flow.Cause.ToString(),Flow.Serial,Flow.Seconds);
    PhaseChanged.Broadcast(Flow);
}

int32 AArenaState::PhaseSecondsLeft() const
{
    return Flow.Seconds?FMath::Clamp(FMath::CeilToInt(Flow.Deadline-GetServerWorldTimeSeconds()),0,Flow.Seconds):0;
}

void AArenaMode::StartLifecycle()
{
    if(Lifecycle.IsEmpty()) return;
    FString Error;
    if(!FlowMachine.Start(Lifecycle,Match->GetServerWorldTimeSeconds(),Error)){
        UE_LOG(LogTemp,Error,TEXT("FLOW rejected %s"),*Error);
        Match->Notice=TEXT("Invalid match lifecycle");
        return;
    }
    PublishPhase();
}

void AArenaMode::NotifyRosterChange(bool Joined)
{
    // A disconnect can arrive after the deadline but before Tick. Resolve that boundary first.
    if(!Match) return;
    if(!SuspendRound() && Match->Flow.Serial) AdvanceLifecycle(Match->GetServerWorldTimeSeconds());
    RosterChanged();
    OnRosterChanged(Players.Num(),Joined);
}

void AArenaMode::PublishPhase()
{
    TGuardValue<bool> Guard(bPublishingPhase,true);
    Match->Flow=FlowMachine.Current();
    PhaseEntered(Match->Flow);
    OnPhaseEntered(Match->Flow);
    if(Match->Flow.Phase=="Buy" || Match->Flow.Phase=="Live" || Match->Flow.Phase=="RoundEnd"){
        Match->Announcements.Reset();
        Match->Announce(Match->Flow.Phase);
    }
    Match->OnRep_Flow();
    Match->ForceNetUpdate();
}

bool AArenaMode::SignalPhase(FName Event)
{
    if(!HasAuthority() || !Match || bPublishingPhase || !FlowMachine.Signal(Event,Match->GetServerWorldTimeSeconds())) return false;
    PublishPhase();
    return true;
}

void AArenaMode::AdvanceLifecycle(double Now)
{
    if(!bPublishingPhase && FlowMachine.Advance(Now)) PublishPhase();
}
