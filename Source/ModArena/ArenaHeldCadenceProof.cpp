#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

// Offline practice only. Move to the real floor items and drive a single press
// and release per interval. No grants, cooldown writes or synthetic use RPCs.
namespace ArenaHeldCadenceProof
{
enum class EPhase { Start, Nova, Arc, Select, Settle, Hold, Pause, Repeat, Rest, Done };

void Check(AArenaState& S,float Dt)
{
    static EPhase Phase=EPhase::Start;
    if(Phase==EPhase::Done) return;
    static int32 Hz=0,Frames=0,Index=0,Actor=-1;
    static float Age=0;
    static FVector Home;
    const int32 Slots[]={0,6,2},Delay[]={100,50,75},Stock[]={-1,100,80};
    const FKey Keys[]={EKeys::One,EKeys::Seven,EKeys::Three};
    const int32 Slot=Slots[Index];
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* Gear=P?P->FindComponentByClass<UArenaGear>():nullptr;
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("CADENCE failed slot=%d phase=%d frame=%d charges=%d reason=%s"),
            Slot,int32(Phase),Frames,Gear?Gear->Charges(Slot):0,Why);
        Phase=EPhase::Done;
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>32.f) return Fail(TEXT("timeout"));
    if(Phase==EPhase::Start){
        if(!Gear || !P->Scorecard() || Age<.5f) return;
        if(!FParse::Value(FCommandLine::Get(),TEXT("FPS="),Hz) || (Hz!=30 && Hz!=60 && Hz!=144 && Hz!=480))
            return Fail(TEXT("unsupported rate"));
        Actor=P->Scorecard()->GetPlayerId();
    }
    if(!Gear || !P->Scorecard() || P->Scorecard()->GetPlayerId()!=Actor || Actor<0 ||
       !S.FreeRun || !S.bFromLobby || S.bLobbyOpen || S.Winner>=0 || S.Warmup>0 || S.GetNetMode()!=NM_Standalone ||
       S.Playlist!="DM" || S.Layout!="PumpHouse" || P->Health<=0 || P->bPractice || P->bMenu ||
       PC->GetViewTarget()!=P || !FMath::IsNearlyEqual(Dt*Hz,1.f,.0001f))
        return Fail(TEXT("local free practice or fixed timestep"));
    auto Key=[PC](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Visit=[P](FVector At){
        P->GetCharacterMovement()->StopMovementImmediately();
        P->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Next=[](EPhase To){Phase=To; Frames=0;};
    auto Mark=[&](const TCHAR* Edge){
        UE_LOG(LogTemp,Display,TEXT("CADENCE slot=%d edge=%s frames=%d ms=%d charges=%d"),
            Slot,Edge,Frames,FMath::RoundToInt(S.Elapsed*1000.f),Gear->Charges(Slot));
    };
    ++Frames;
    if(Phase>=EPhase::Hold && (Gear->ConfirmedSlot()!=Slot || Gear->DisplaySlot()!=Slot ||
       !Gear->Charges(Slot))) return Fail(TEXT("lost selection or empty"));
    switch(Phase){
    case EPhase::Start:
        if(Gear->Charges(0)!=-1 || Gear->Charges(2) || Gear->Charges(6)) return Fail(TEXT("unexpected starting kit"));
        UE_LOG(LogTemp,Display,TEXT("CADENCE start hz=%d actor=%d map=PumpHouse mode=DM practice=1"),Hz,Actor);
        Home=P->GetActorLocation();
        Visit(ArenaGear::Point(S.Layout,1)+FVector(0,0,20));
        Next(EPhase::Nova); break;
    case EPhase::Nova:
        if(Gear->Charges(2)!=Stock[2]) return;
        Visit(ArenaGear::Point(S.Layout,5)+FVector(0,0,20));
        Next(EPhase::Arc); break;
    case EPhase::Arc:
        if(Gear->Charges(6)!=Stock[1]) return;
        Visit(Home);
        Next(EPhase::Select); break;
    case EPhase::Select:
        Key(Keys[Index],true);
        Next(EPhase::Settle); break;
    case EPhase::Settle:
        if(Frames==1) Key(Keys[Index],false);
        if(Frames<Hz/4) return;
        if(Gear->ConfirmedSlot()!=Slot || Gear->DisplaySlot()!=Slot || Gear->Charges(Slot)!=Stock[Index] ||
           ArenaCatalog::View(&S,Slot,0).DelayMS!=Delay[Index]) return Fail(TEXT("wrong active item"));
        Mark(TEXT("down"));
        Key(EKeys::LeftMouseButton,true); Next(EPhase::Hold); break;
    case EPhase::Hold:
        // Four seconds plus the restart stays below both finite reserves.
        if(Frames<(Slot ? Hz*4 : Hz*11/2)) return;
        Mark(TEXT("up"));
        Key(EKeys::LeftMouseButton,false); Next(EPhase::Pause); break;
    case EPhase::Pause:
        if(Frames<Hz) return;
        Mark(TEXT("restart"));
        Key(EKeys::LeftMouseButton,true); Next(EPhase::Repeat); break;
    case EPhase::Repeat:
        if(Frames<Hz/2) return;
        Mark(TEXT("release"));
        Key(EKeys::LeftMouseButton,false); Next(EPhase::Rest); break;
    case EPhase::Rest:
        if(Frames<Hz/2) return;
        Mark(TEXT("end"));
        if(Index<2){ ++Index; Next(EPhase::Select); break; }
        UE_LOG(LogTemp,Display,TEXT("CADENCE passed hz=%d holds=3 restarts=3"),Hz);
        Phase=EPhase::Done;
        FPlatformMisc::RequestExit(false); break;
    case EPhase::Done: break;
    }
}
}
#endif
