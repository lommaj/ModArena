#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaAmbience.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UObjectIterator.h"

namespace ArenaEnvironmentProof
{
void Check(AArenaState& State,float Dt)
{
    static int32 Step=0;
    static double Age=0,Settled=0,Elapsed=0,Full=0;
    static bool Recording=false,Done=false;
    static float SavedVolume=0;
    static FString Map;
    static TWeakObjectPtr<UAudioComponent> Previous;
    static TWeakObjectPtr<UWorld> PreviousWorld;
    if(Done) return;
    auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("ROOM_MIX failed step=%d at %.2f reason=%s"),Step,Age,Why);
        Done=true;
        FPlatformMisc::RequestExit(false);
    };
    auto* World=State.GetWorld();
    auto Device=World->GetAudioDevice();
    if(World->GetNetMode()!=NM_Standalone || !World->AllowAudioPlayback() || !Device.IsValid() ||
       !Device->IsNonRealtime() || Device->GetRenderMode()!=Audio::EDeviceRenderMode::Deterministic)
        return Fail(TEXT("only the offline deterministic device is permitted"));
    if((Age+=Dt)>55.) return Fail(TEXT("timeout"));
    auto* PC=World->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!P || !P->IsLocallyControlled() || !P->Scorecard()) return;
    if(Step==4 && PreviousWorld.Get()==World) return;
    if(Step==4 && !State.bLobbyOpen) return Fail(TEXT("did not reach setup"));
    if(Step<4 && (!State.FreeRun || State.bLobbyOpen || !*ArenaAmbience::Theme(State.Layout)))
        return Fail(TEXT("expected a known practice map"));
    if(Map.IsEmpty()){
        SavedVolume=P->Volume;
        Map=State.Layout;
        PreviousWorld=World;
    }
    PC->SetAudioListenerOverride(nullptr,FVector::ZeroVector,FRotator::ZeroRotator);
    Device->SetListener(World,0,FTransform::Identity,0.f);
    const float Gain[]={1.f,.5f,0.f,1.f,SavedVolume};
    P->Volume=Gain[Step];
    if(!Recording){
        if((Settled+=Dt)<.55) return;
        int32 Voices=0;
        for(TObjectIterator<UAudioComponent> It;It;++It){
            if(It->GetWorld()==World && It->ComponentHasTag(TEXT("ArenaEnvironment")) && It->IsPlaying()){
                ++Voices;
                Previous=*It;
            }
        }
        if(Voices>1) return Fail(TEXT("duplicate environments"));
        if(Step<4 && Step!=2 && !Voices) return;
        if(Step==4 && (Voices || (Previous.IsValid() && Previous->IsPlaying()))) return Fail(TEXT("leaked voice after return"));
        Device->StartRecording(nullptr,Step==0?9.f:2.f);
        Recording=true;
        Elapsed=0;
        return;
    }
    Elapsed+=Dt;
    if(Elapsed<(Step==0?8.999:1.999)) return;
    float Channels=0,Rate=0;
    const auto& Data=Device->StopRecording(nullptr,Channels,Rate);
    Recording=false;
    Settled=0;
    const int32 Frames=Data.Num()/2;
    if(Channels!=2 || Rate<8000 || Rate>192000 || FMath::Abs(Frames-Elapsed*Rate)>.05*Rate)
        return Fail(TEXT("invalid stereo format or duration"));
    double Energy[2]={},Peak=0,MinWindow=1;
    const int32 Block=FMath::RoundToInt(.1f*Rate);
    for(int32 I=0;I<Frames;I+=Block){
        double Sum=0;
        for(int32 J=I;J<FMath::Min(I+Block,Frames);++J) for(int32 C=0;C<2;++C){
            const double Value=Data[J*2+C];
            if(!FMath::IsFinite(Value)) return Fail(TEXT("nonfinite sample"));
            Energy[C]+=Value*Value;
            Sum+=Value*Value;
            Peak=FMath::Max(Peak,FMath::Abs(Value));
        }
        if(I+Block<=Frames) MinWindow=FMath::Min(MinWindow,FMath::Sqrt(Sum/(2*Block)));
    }
    const double RMS=FMath::Sqrt((Energy[0]+Energy[1])/(2.*Frames));
    UE_LOG(LogTemp,Display,TEXT("ROOM_MIX stage=%d map=%s frames=%d rate=%.0f rms=%.7f peak=%.7f min100ms=%.7f"),
        Step,*Map,Frames,Rate,RMS,Peak,MinWindow);
    if(Step==2 || Step==4){
        if(Peak>1.e-5) return Fail(TEXT("nonzero mute or setup audio"));
    }else{
        if(MinWindow<.0001 || Peak>.12 || Energy[0]<=0 || Energy[1]<=0)
            return Fail(TEXT("silence, dropout or excessive output"));
        if(!Step) Full=RMS;
        if(Step==1 && (RMS/Full<.3 || RMS/Full>.7)) return Fail(TEXT("half volume"));
        if(Step==3 && (RMS/Full<.65 || RMS/Full>1.35)) return Fail(TEXT("restored volume"));
    }
    if(++Step==4){
        P->Volume=SavedVolume;
        P->ReturnToLobby();
    }else if(Step==5){
        UE_LOG(LogTemp,Display,TEXT("ROOM_MIX passed map=%s loop=1 volume=1 mute=1 restored=1 teardown=1"),*Map);
        Done=true;
        FPlatformMisc::RequestExit(false);
    }
}
}
#endif
