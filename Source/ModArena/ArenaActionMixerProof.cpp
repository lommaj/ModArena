#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace ArenaActionMixerProof
{
enum EWindow { Left, Right, Far, Half, Muted, Alternate, Local, Count=Local+ArenaCatalog::Size };

struct FMeasure
{
    double L=0,R=0,Peak=0;
    double Shape[10]={};

    void Measure(const Audio::FAlignedFloatBuffer& Data)
    {
        const int32 Frames=Data.Num()/2;
        for(int32 I=0;I<Frames;++I){
            const double A=Data[I*2],B=Data[I*2+1];
            L+=A*A;
            R+=B*B;
            Peak=FMath::Max(Peak,FMath::Max(FMath::Abs(A),FMath::Abs(B)));
            // Normalized autocorrelation at octave-spaced lags distinguishes
            // timbres without counting changes to gain or onset as new cues.
            for(int32 K=0;K<UE_ARRAY_COUNT(Shape);++K){
                const int32 J=I-(1<<K);
                if(J>=0) Shape[K]+=A*Data[J*2]+B*Data[J*2+1];
            }
        }
        if(L+R>0) for(double& V:Shape) V/=(L+R);
        L=FMath::Sqrt(L/Frames);
        R=FMath::Sqrt(R/Frames);
    }

    bool Differs(const FMeasure& Other) const
    {
        for(int32 K=0;K<UE_ARRAY_COUNT(Shape);++K)
            if(FMath::Abs(Shape[K]-Other.Shape[K])>.005) return true;
        return false;
    }
};

void Tick(AArenaState& State,float Dt)
{
    static int32 Step=0,Rate=0;
    static double Age=0,Elapsed=0;
    static bool Recording=false,Played=false,Done=false;
    static float OriginalVolume=0;
    static FMeasure Mix[Count];
    static TArray<int16> Output;
    if(Done) return;
    UWorld* World=State.GetWorld();
    auto Device=World->GetAudioDevice();
    auto* PC=World->GetFirstPlayerController();
    auto* Player=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("ACTION_MIX failed step=%d time=%.3f reason=%s"),Step,Age,Reason);
        Done=true;
        FPlatformMisc::RequestExit(false);
    };
    // The actual world device must render offline, even if a launch flag was
    // ignored. No platform output, capture input or live session is accepted.
    if(World->GetNetMode()!=NM_Standalone || !World->AllowAudioPlayback() || !Device.IsValid() ||
       !Device->IsNonRealtime() || Device->GetRenderMode()!=Audio::EDeviceRenderMode::Deterministic)
        return Fail(TEXT("requires offline -DeterministicAudio in a standalone game"));
    if(!State.bFromLobby || State.bLobbyOpen || !State.FreeRun || State.Playlist!=TEXT("DM") ||
       State.Layout!=TEXT("PumpHouse") || ArenaCatalog::Profile(&State)!=TEXT("arena"))
        return Fail(TEXT("expected PumpHouse practice DM with base catalog"));
    Age+=Dt;
    if(Age>double(Count)+5.) return Fail(TEXT("timeout"));
    auto* Pool=State.FindComponentByClass<UArenaGearPool>();
    if(!Pool || !Player || !Player->Scorecard() || !Player->IsLocallyControlled()){
        if(Recording || Step) return Fail(TEXT("lost local participant or action presenter"));
        return;
    }
    // NullRHI does not guarantee a viewport draw to initialize the listener.
    PC->SetAudioListenerOverride(nullptr,FVector::ZeroVector,FRotator::ZeroRotator);
    Device->SetListener(World,0,FTransform::Identity,0.f);
    if(Age<.4) return;
    if(!Recording){
        if(!Step) OriginalVolume=Player->Volume;
        Device->StartRecording(nullptr,1.f);
        Recording=true;
        Elapsed=0;
        Played=false;
    }else Elapsed+=Dt;
    const uint8 Slot=Step>=Local?uint8(Step-Local):0;
    if(!Played && Elapsed>=.125){
        const int32 OwnerId=Player->Scorecard()->GetPlayerId();
        const int32 RemoteId=OwnerId==1?2:1;
        Player->Volume=Step==Muted?0.f:Step==Half?.5f:1.f;
        const FVector Point(0,Step==Left?-600:Step==Far?3100:600,0);
        Pool->PresentAction(Point,Step<Half?RemoteId:OwnerId,Slot,Step==Alternate);
        Played=true;
    }
    if(Elapsed<.9999) return;
    Player->Volume=OriginalVolume;
    float Channels=0,SampleRate=0;
    const auto& Data=Device->StopRecording(nullptr,Channels,SampleRate);
    Recording=false;
    UE_LOG(LogTemp,Display,TEXT("ACTION_MIX captured step=%d channels=%.1f hz=%.0f samples=%d"),Step,Channels,SampleRate,Data.Num());
    if(Channels!=2 || !(SampleRate>=8000 && SampleRate<=192000) || Data.Num()%2 ||
       FMath::Abs(Data.Num()/2.-SampleRate)>.05*SampleRate || (Step && Rate!=SampleRate))
        return Fail(TEXT("invalid stereo submix format or duration"));
    Rate=FMath::RoundToInt(SampleRate);
    for(float Sample:Data){
        if(!FMath::IsFinite(Sample) || FMath::Abs(Sample)>1.f) return Fail(TEXT("nonfinite or clipped output"));
        Output.Add(int16(FMath::RoundToInt(Sample*32767.f)));
    }
    auto& M=Mix[Step];
    M.Measure(Data);
    const int32 Active=int32(M.L>.00001)+int32(M.R>.00001);
    UE_LOG(LogTemp,Display,TEXT("ACTION_MIX window=%d action=%s alt=%d channels=%.0f active=%d rate=%d frames=%d left=%.7f right=%.7f peak=%.7f"),
        Step,ArenaCatalog::Base[Slot].Action,int32(Step==Alternate),Channels,Active,Rate,Data.Num()/2,M.L,M.R,M.Peak);
    if(Step==Muted){
        if(Active || M.Peak>.0001) return Fail(TEXT("mute leaked audio"));
    }else{
        if(!Active || M.Peak<.001) return Fail(TEXT("inaudible action"));
        if(Step==Left && M.L<2*M.R) return Fail(TEXT("remote left did not pan left"));
        if((Step==Right || Step==Far) && M.R<2*M.L) return Fail(TEXT("remote right did not pan right"));
        if(Step==Far && M.R>.7*Mix[Right].R) return Fail(TEXT("insufficient distance falloff"));
        if(Step>=Half && (Active!=2 || FMath::Abs(M.L-M.R)>.05*M.L)) return Fail(TEXT("owner cue not centered"));
        if(Step==Local && (Mix[Half].L<.35*M.L || Mix[Half].L>.65*M.L)) return Fail(TEXT("half volume mismatch"));
        for(int32 I=Alternate;I<Step;++I){
            if(!M.Differs(Mix[I])){
                UE_LOG(LogTemp,Error,TEXT("ACTION_MIX indistinguishable windows %d and %d"),I,Step);
                return Fail(TEXT("duplicate action timbre"));
            }
        }
    }
    if(++Step<Count) return;
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ActionMix.wav"));
    TArray<uint8> Wave;
    SerializeWaveFile(Wave,reinterpret_cast<const uint8*>(Output.GetData()),Output.Num()*int32(sizeof(int16)),2,Rate);
    if(!FFileHelper::SaveArrayToFile(Wave,*Path)) return Fail(TEXT("cannot save submix WAV"));
    UE_LOG(LogTemp,Display,TEXT("ACTION_MIX passed windows=%d unique=%d channels=%.0f active=%d rate=%d frames=%d path=%s"),
        Step,Count-Alternate,Channels,Active,Rate,Output.Num()/2,*Path);
    Done=true;
    FPlatformMisc::RequestExit(false);
}
}
#endif
