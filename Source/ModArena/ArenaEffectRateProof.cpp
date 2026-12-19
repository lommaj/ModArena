#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaGear.h"
#include "ArenaTeamBots.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// One standalone world per process. A standard runner outside the tactical
// AI roster stays still. The local player uses the regular inventory and
// input path. Nothing below applies damage, changes clocks or awards points.
namespace ArenaEffectRateProof
{
static void Place(AArenaRunner* P,const FVector& At)
{
    P->GetCharacterMovement()->StopMovementImmediately();
    P->GetCharacterMovement()->DisableMovement();
    P->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
}

static AArenaRunner* AddTarget(AArenaMode& Mode)
{
    auto* Bot=Mode.GetWorld()->SpawnActor<AArenaTeamController>();
    if(!Bot || !Bot->Prepare(10001,-1,TEXT("Receiver"))) return nullptr;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* P=Mode.GetWorld()->SpawnActor<AArenaRunner>(Mode.RunnerClass,Mode.Spawn,FRotator::ZeroRotator,Params);
    if(!P) return nullptr;
    Bot->Possess(P);
    if(Bot->GetPawn()!=P || !P->Scorecard()) return nullptr;
    P->Slot=1;
    Mode.Players.Add(P);
    Mode.Record(TEXT("participant.join"),P,-1);
    Mode.ResetRunner(P);
    return P;
}

enum class EPhase { Start, Collect, Select, Launch, Flight, Direct, Respawn, Open, Clear, Done };

void Check(AArenaMode& Mode,float Dt)
{
    static EPhase Phase=EPhase::Start;
    auto& S=*Mode.Match;
    if(Phase==EPhase::Done || S.Warmup>0) return;
    static int32 Hz=0,Index=0,VortexFrames=0,EclipseFrames=0,FieldFrames=0,Pulses=0;
    static double Distance=0;
    static bool Marks=false,Cluster=false,FieldMarks=false,Switched=false;
    static FVector Eye;
    static float Age=0;
    static FKey Held;
    static TWeakObjectPtr<AArenaRunner> Receiver;
    const uint8 Slots[]={5,2,8};
    const uint8 Slot=Slots[Index];
    const FVector Loft(0,0,4200);
    auto* PC=Mode.GetWorld()->GetFirstPlayerController();
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* Gear=Hero?Hero->FindComponentByClass<UArenaGear>():nullptr;
    auto* Other=Receiver.Get();
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("EFFECT_RATE failed hz=%d phase=%d t=%.4f dt=%.6f slot=%d hp=%d pulses=%d reason=%s"),
            Hz,int32(Phase),S.Elapsed,Dt,int32(Slot),Other?int32(Other->Health):-1,Pulses,Reason);
        Phase=EPhase::Done;
        FPlatformMisc::RequestExit(false);
    };
    if(!Hz) FParse::Value(FCommandLine::Get(),TEXT("FPS="),Hz);
    if(Hz<30 || Hz>1000 || !FMath::IsNearlyEqual(Dt,1.f/Hz,.000001f) || S.Elapsed>15 ||
        Mode.GetNetMode()!=NM_Standalone || S.Layout!="PumpHouse" || S.Playlist!="DM" ||
        !S.bFromLobby || S.bLobbyOpen || S.FreeRun || S.Winner>=0 || S.BotSlots || S.Rules.Goal!=3)
        return Fail(TEXT("invalid scenario, clock or timeout"));
    if(S.Elapsed<.2f) return;
    if(!Gear || !Hero->Scorecard() || Hero->Health!=100 || PC->GetViewTarget()!=Hero ||
        (Phase!=EPhase::Start && (!Other || !Other->Scorecard() || Mode.Players.Num()!=2)))
        return Fail(TEXT("roster"));
    PC->SetControlRotation(FRotator::ZeroRotator);
    auto Input=[&](FKey Key,bool Pressed){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Pressed?IE_Pressed:IE_Released,Pressed?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Input(Held,false); Held=FKey();}
    auto Tap=[&](FKey Key){Input(Key,true); Held=Key;};
    auto Next=[](EPhase Stage){Age=0; Phase=Stage;};
    Age+=Dt;

    // Read the same projection used for remote orbs. Standalone games do
    // not publish snapshots, so leave the state's normal array untouched.
    FArenaOrbView View;
    if(!S.OrbPositions.IsEmpty()) return Fail(TEXT("unexpected standalone snapshots"));
    Mode.AppendCoreOrbs();
    const int32 Orbs=S.OrbPositions.Num();
    if(Orbs==1) View=S.OrbPositions[0];
    S.OrbPositions.Reset();
    if(Orbs>1 || (Orbs && (View.Kind!=Slot || (View.Field && Slot!=8)))) return Fail(TEXT("unexpected moving cue"));

    // The isolated lane above the map contains only item effects owned by
    // the state. Inspect actual registered meshes, even under NullRHI.
    int32 Visible=0,Points=0,Moving=0;
    if(Phase>=EPhase::Launch){
        TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
        for(auto* Part:Parts){
            if(!Part->IsRegistered() || !Part->IsVisible()) continue;
            const FVector Offset=Part->GetComponentLocation()-Eye;
            if(Offset.SizeSquared()>FMath::Square(2000.)) continue;
            const FVector Scale=Part->GetComponentScale();
            if(Part->GetStaticMesh()!=S.Sphere || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               Scale.GetAbsMax()>.76) return Fail(TEXT("beam or colliding effect"));
            ++Visible;
            if(Orbs && Part->GetComponentLocation().Equals(View.Location,.15) &&
               Scale.Equals(FVector(View.Field?.75:(View.Kind==8?.36:.24)),.001)) ++Moving;
            if((Phase==EPhase::Direct || (Phase==EPhase::Launch && Index==1)) && Offset.X>30 && Offset.X<Distance-30 &&
               Scale.X>.08 && Scale.X<.225 && Scale.Y<.024) ++Points;
            if(Offset.X>Distance-35 && Offset.X<Distance+8 && Scale.GetAbsMax()<.1){
                if(Phase==EPhase::Flight && Other->Health==12) Marks=true;
            }
            if(View.Field && Offset.Y>180 && Offset.Y<270 && Scale.GetAbsMax()<.1) FieldMarks=true;
        }
        if(Orbs && Moving!=1) return Fail(TEXT("moving mesh and snapshot differ"));
        if(Points>=1) Cluster=true;
    }
    switch(Phase){
    case EPhase::Start:
        if(Mode.Players.Num()!=1 || !Mode.Bots.IsEmpty() || !(Other=AddTarget(Mode))) return Fail(TEXT("create receiver"));
        Receiver=Other;
        Place(Other,Loft+FVector(1800,0,0));
        Place(Hero,ArenaGear::Point(S.Layout,Slot-1)+FVector(0,0,20));
        Next(EPhase::Collect);
        break;
    case EPhase::Collect:
        if(Gear->Charges(Slot)<=0) break;
        if(Index<2){
            ++Index;
            Place(Hero,ArenaGear::Point(S.Layout,Slots[Index]-1)+FVector(0,0,20));
            break;
        }
        if(Gear->Charges(5)!=10 || Gear->Charges(2)!=52 || Gear->Charges(8)!=2)
            return Fail(TEXT("initial charges"));
        Place(Hero,Loft);
        Eye=Hero->Eyes->GetComponentLocation();
        Place(Other,Eye+FVector(920,0,0));
        Index=0;
        Tap(EKeys::Six);
        Next(EPhase::Select);
        break;
    case EPhase::Select:{
        if(Age<.1f || Other->ProtectedNow() || Hero->ProtectedNow() || Hero->NextPulse>0) break;
        if(Gear->ConfirmedSlot()!=Slot || Gear->DisplaySlot()!=Slot) return Fail(TEXT("selection"));
        FHitResult Contact;
        Mode.TraceArenaPulse(Eye,Eye+FVector(1500,0,0),Hero,Contact);
        if(!Index){
            Distance=Contact.Distance;
            if(Contact.GetActor()!=Other || Distance<850 || Distance>920) return Fail(TEXT("direct lane"));
        }else if(Index==2 && Contact.bBlockingHit) return Fail(TEXT("field lane"));
        Tap(EKeys::LeftMouseButton);
        Next(EPhase::Launch);
        break;}
    case EPhase::Launch:
        if(Age>.2f) return Fail(TEXT("input not accepted"));
        if(Gear->Charges(Slot)==(Index==0?10:Index==1?52:2)) break;
        if(Gear->Charges(Slot)!=(Index==0?9:Index==1?51:1)) return Fail(TEXT("cost"));
        if(Index==1){
            if(Orbs || Other->Health || Hero->Scorecard()->Frags!=1 || Hero->FragCue<=0)
                return Fail(TEXT("immediate Nova"));
            Next(EPhase::Direct);
        }else{
            if(!Orbs || View.Field || Other->Health!=100) return Fail(TEXT("instant delayed effect"));
            if(!Index) Tap(EKeys::Three); // Nova must not replace the airborne Vortex.
            Next(EPhase::Flight);
        }
        break;
    case EPhase::Flight:
        if(Orbs && !View.Field){
            const FVector Delta=FVector(View.Location)-Eye;
            const double Speed=Index?1150.:1750.;
            if(FMath::Abs(Delta.Y)>.2 || FMath::Abs(Delta.Z)>.2 ||
               FMath::Abs(Delta.X/Speed-Age)>Dt+.0085 || Other->Health!=100 || Hero->Confirm>0)
                return Fail(TEXT("travel time, direction or premature contact"));
            if(Index) ++EclipseFrames;
            else{
                ++VortexFrames;
                Switched|=Gear->ConfirmedSlot()==2 && Delta.X<Distance*.6;
            }
        }else if(!Index){
            if(!Switched || Other->Health!=12 || (Hero->Confirm<=0 && Age<.6f) ||
               Hero->Scorecard()->Frags || Other->Scorecard()->Deaths) return Fail(TEXT("Vortex contact"));
            if(Age<.95f || Hero->NextPulse>0) break;
            if(!Marks || Visible) return Fail(TEXT("contact marks or retirement"));
            Index=1;
            Next(EPhase::Select);
        }else{
            if(!Orbs || !View.Field || !FVector(View.Location).Equals(Eye+FVector(1380,0,0),.1) ||
               FMath::Abs(Age-1.2f)>Dt+.0085f) return Fail(TEXT("field opening"));
            Next(EPhase::Open);
            // A low-rate frame may contain both the final travel step
            // and the first field pulse. Observe that pulse here too.
            if(Other->Health==83) ++Pulses;
            else if(Other->Health!=100) return Fail(TEXT("field onset"));
        }
        break;
    case EPhase::Direct:
        if(Age<.45f) break;
        if(!Cluster || Visible || Other->Health || Other->Scorecard()->Deaths!=1) return Fail(TEXT("Nova marks or retirement"));
        Next(EPhase::Respawn);
        break;
    case EPhase::Respawn:
        if(Other->Health<=0) break;
        if(Other->Health!=100 || !Other->ProtectedNow()) return Fail(TEXT("respawn"));
        // The receiver is beside the endpoint, away from the flight path.
        Place(Other,Eye+FVector(1380,250,0));
        Index=2;
        Tap(EKeys::Nine);
        Next(EPhase::Select);
        break;
    case EPhase::Open:
        if(Orbs){
            if(!View.Field || !FVector(View.Location).Equals(Eye+FVector(1380,0,0),.1)) return Fail(TEXT("field drift"));
            ++FieldFrames;
            if(Other->Health!=FMath::Max(0,100-17*Pulses)){
                ++Pulses;
                if(Pulses>6 || Other->Health!=FMath::Max(0,100-17*Pulses) || Hero->Confirm<=0)
                    return Fail(TEXT("field pulse"));
            }
        }else{
            if(Pulses!=6 || !FieldMarks || FMath::Abs(Age-1.5f)>Dt+.0085f || Hero->FragCue<=0)
                return Fail(TEXT("field lifetime or feedback"));
            Next(EPhase::Clear);
        }
        break;
    case EPhase::Clear:
        if(Age<1.25f) break;
        if(Visible || Orbs || Mode.CoreSim || Hero->Confirm>0 || Hero->FragCue>0 ||
           Hero->Scorecard()->Frags!=2 || Other->Scorecard()->Deaths!=2 || Other->Health!=100 ||
           Gear->Charges(5)!=9 || Gear->Charges(2)!=51 || Gear->Charges(8)!=1)
            return Fail(TEXT("duplicate score, stale effect or wrong balance"));
        UE_LOG(LogTemp,Display,TEXT("EFFECT_RATE passed hz=%d range=%.3f vortex=%d eclipse=%d field=%d pulses=%d"),
            Hz,Distance,VortexFrames,EclipseFrames,FieldFrames,Pulses);
        Phase=EPhase::Done;
        FPlatformMisc::RequestExit(false);
        break;
    case EPhase::Done:break;
    }
}
}
#endif
