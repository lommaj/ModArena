#include "ArenaAnnouncer.h"
#include "Core/ArenaGameState.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace ArenaAnnouncer
{
struct FCachedClip
{
    TArray<int16> PCM;
    int32 SampleRate = 16000;
};

static TMap<FString, FCachedClip>& ClipCache()
{
    static TMap<FString, FCachedClip> Map;
    return Map;
}

static bool ParseWavPCM(const TArray<uint8>& Bytes, TArray<int16>& OutPCM, int32& OutRate)
{
    if (Bytes.Num() < 44) return false;
    if (FMemory::Memcmp(Bytes.GetData(), "RIFF", 4) != 0 || FMemory::Memcmp(Bytes.GetData() + 8, "WAVE", 4) != 0)
    {
        return false;
    }
    int32 Pos = 12;
    int32 Channels = 1;
    OutRate = 16000;
    while (Pos + 8 <= Bytes.Num())
    {
        const uint32 Sz = *reinterpret_cast<const uint32*>(Bytes.GetData() + Pos + 4);
        if (FMemory::Memcmp(Bytes.GetData() + Pos, "fmt ", 4) == 0 && Pos + 24 <= Bytes.Num())
        {
            Channels = *reinterpret_cast<const uint16*>(Bytes.GetData() + Pos + 10);
            OutRate = int32(*reinterpret_cast<const uint32*>(Bytes.GetData() + Pos + 12));
        }
        else if (FMemory::Memcmp(Bytes.GetData() + Pos, "data", 4) == 0)
        {
            const int32 DataStart = Pos + 8;
            const int32 Avail = FMath::Min<int32>(int32(Sz), Bytes.Num() - DataStart);
            if (Avail < 4 || Channels <= 0) return false;
            const int32 Frames = Avail / (2 * Channels);
            OutPCM.Reset(Frames);
            const int16* Src = reinterpret_cast<const int16*>(Bytes.GetData() + DataStart);
            for (int32 I = 0; I < Frames; ++I)
            {
                OutPCM.Add(Src[I * Channels]);
            }
            return OutPCM.Num() > 0;
        }
        Pos += 8 + int32(Sz) + int32(Sz & 1);
    }
    return false;
}

bool LoadClipPCM(const FString& ClipId, TArray<int16>& OutPCM, int32& OutSampleRate)
{
    if (ClipId.IsEmpty()) return false;
    const FString Key = ClipId.ToUpper();
    if (const FCachedClip* Existing = ClipCache().Find(Key))
    {
        OutPCM = Existing->PCM;
        OutSampleRate = Existing->SampleRate;
        return !OutPCM.IsEmpty();
    }

    const FString Path = FPaths::ProjectContentDir() / TEXT("Audio/Announcer") / (Key + TEXT(".wav"));
    // Medal variants can be absent in the current voice pack. Let the
    // caller use its existing fallback without issuing a failed read.
    if (!FPaths::FileExists(Path)) return false;
    TArray<uint8> Raw;
    FCachedClip Loaded;
    if (FFileHelper::LoadFileToArray(Raw, *Path) && ParseWavPCM(Raw, Loaded.PCM, Loaded.SampleRate))
    {
        ClipCache().Add(Key, Loaded);
        OutPCM = Loaded.PCM;
        OutSampleRate = Loaded.SampleRate;
        return true;
    }
    return false;
}

void Speak(UWorld* World, const FString& ClipId, float Volume)
{
#if !UE_SERVER
    if (!World || !World->AllowAudioPlayback() || Volume <= 0.01f || !FApp::CanEverRender() || IsRunningDedicatedServer())
    {
        return;
    }
    TArray<int16> PCM;
    int32 Rate = 16000;
    if (!LoadClipPCM(ClipId, PCM, Rate) || PCM.IsEmpty()) return;

    static double LastSpokeTime = -10.0;
    const double Now = World->GetTimeSeconds();
    if (Now - LastSpokeTime < 0.25) return;
    LastSpokeTime = Now;

    auto* Wave = NewObject<USoundWaveProcedural>(World);
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    const float Duration = float(PCM.Num()) / float(Rate);
    Wave->Duration = Duration;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16));
    if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(World, Wave, FMath::Clamp(Volume * 0.85f, 0.f, 1.f)))
    {
        Audio->StopDelayed(Duration + 0.08f);
    }
#endif
}

void SpeakForMedal(UWorld* World, const FString& MedalTitle, float Volume)
{
    const FString Upper = MedalTitle.ToUpper();
    auto SpeakOrFallback = [&](const TCHAR* Primary, const TCHAR* Fallback)
    {
        TArray<int16> Check;
        int32 Rate = 16000;
        Speak(World, LoadClipPCM(Primary, Check, Rate) ? Primary : Fallback, Volume);
    };
    if (Upper == TEXT("FIRST BLOOD"))            Speak(World, TEXT("FIRST_BLOOD"), Volume);
    else if (Upper == TEXT("HEADSHOT"))          Speak(World, TEXT("HEADSHOT"), Volume);
    else if (Upper == TEXT("DOUBLE KILL"))       Speak(World, TEXT("DOUBLE_KILL"), Volume);
    else if (Upper == TEXT("TRIPLE KILL"))       Speak(World, TEXT("TRIPLE_KILL"), Volume);
    else if (Upper == TEXT("MULTI KILL"))        SpeakOrFallback(TEXT("MULTI_KILL"), TEXT("TRIPLE_KILL"));
    else if (Upper == TEXT("MEGA KILL"))         Speak(World, TEXT("MEGA_KILL"), Volume);
    else if (Upper == TEXT("ULTRA KILL"))        SpeakOrFallback(TEXT("ULTRA_KILL"), TEXT("MEGA_KILL"));
    else if (Upper == TEXT("MONSTER KILL"))      SpeakOrFallback(TEXT("MONSTER_KILL"), TEXT("UNSTOPPABLE"));
    else if (Upper == TEXT("KILLING SPREE"))     SpeakOrFallback(TEXT("KILLING_SPREE"), TEXT("DOUBLE_KILL"));
    else if (Upper == TEXT("RAMPAGE"))           SpeakOrFallback(TEXT("RAMPAGE"), TEXT("TRIPLE_KILL"));
    else if (Upper == TEXT("DOMINATING"))        SpeakOrFallback(TEXT("DOMINATING"), TEXT("MEGA_KILL"));
    else if (Upper == TEXT("UNSTOPPABLE"))       Speak(World, TEXT("UNSTOPPABLE"), Volume);
    else if (Upper == TEXT("GODLIKE"))           SpeakOrFallback(TEXT("GODLIKE"), TEXT("UNSTOPPABLE"));
    else if (Upper == TEXT("QUAD DAMAGE"))       Speak(World, TEXT("QUAD_DAMAGE"), Volume);
    else if (Upper == TEXT("OVERDRIVE"))         Speak(World, TEXT("OVERDRIVE"), Volume);
    else if (Upper == TEXT("MEGA HEALTH"))       Speak(World, TEXT("MEGA_HEALTH"), Volume);
    else if (Upper == TEXT("REGENERATION"))      SpeakOrFallback(TEXT("REGENERATION"), TEXT("MEGA_HEALTH"));
    else if (Upper == TEXT("INVISIBILITY"))      SpeakOrFallback(TEXT("INVISIBILITY"), TEXT("OVERDRIVE"));
    else if (Upper == TEXT("BATTLE SUIT"))       SpeakOrFallback(TEXT("BATTLE_SUIT"), TEXT("QUAD_DAMAGE"));
    else if (Upper == TEXT("REDEEMER INTERCEPT")) SpeakOrFallback(TEXT("REDEEMER_INTERCEPT"), TEXT("HEADSHOT"));
    else if (Upper == TEXT("DUAL ENFORCERS"))    SpeakOrFallback(TEXT("DUAL_ENFORCERS"), TEXT("OVERDRIVE"));
    else if (Upper == TEXT("FLAG TAKEN"))        Speak(World, TEXT("FLAG_TAKEN"), Volume);
    else if (Upper == TEXT("FLAG CAPTURED"))     Speak(World, TEXT("CAPTURE"), Volume);
}

const TArray<int16>& SynthwaveLoopPCM()
{
    static TArray<int16> Loop;
    if (!Loop.IsEmpty()) return Loop;

    // 136 BPM, 8 bars (32 beats = 14.1176s) seamless dark industrial/synthwave combat loop at 24 kHz.
    constexpr int32 Rate = 24000;
    constexpr float BPM = 136.f;
    constexpr float BeatSec = 60.f / BPM;
    constexpr float StepSec = BeatSec * 0.25f; // 16th-note pulse
    constexpr int32 TotalSteps = 128;          // 8 bars
    const int32 TotalSamples = FMath::RoundToInt(TotalSteps * StepSec * Rate);

    // D minor industrial bassline progression (D2, D2, F2, G2, Bb1, A1, C2, A1)
    static constexpr float BarRootHz[8] = { 73.42f, 73.42f, 87.31f, 98.00f, 58.27f, 55.00f, 65.41f, 55.00f };
    // Cyberpunk lead motif (0 = rest)
    static constexpr float LeadNotes[16] = {
        293.66f, 0.f, 349.23f, 0.f, 440.00f, 0.f, 392.00f, 349.23f,
        329.63f, 0.f, 293.66f, 0.f, 261.63f, 0.f, 220.00f, 0.f
    };

    TArray<float> Mix;
    Mix.SetNumZeroed(TotalSamples);
    FRandomStream Rand(13607);
    float BassPhase = 0.f, LeadPhase = 0.f, BassLP = 0.f, HatHP = 0.f;

    for (int32 I = 0; I < TotalSamples; ++I)
    {
        const float T = float(I) / float(Rate);
        const float StepF = T / StepSec;
        const int32 Step = int32(StepF) % TotalSteps;
        const float StepLocal = (StepF - FMath::FloorToFloat(StepF)) * StepSec;
        const int32 Bar = (Step / 16) % 8;
        const int32 InBar = Step % 16;

        // 1. Driving 16th-note sawtooth sub-bassline with sweeping resonant LPF
        const float BassHz = BarRootHz[Bar] * ((InBar % 4 == 2) ? 2.f : 1.f);
        BassPhase = FMath::Fmod(BassPhase + BassHz / float(Rate), 1.f);
        const float Saw = (2.f * BassPhase - 1.f) + 0.45f * FMath::Sin(UE_TWO_PI * BassPhase);
        const float BassEnv = FMath::Exp(-14.f * StepLocal);
        const float Cut = FMath::Clamp(0.08f + 0.28f * BassEnv, 0.05f, 0.45f);
        BassLP += Cut * (Saw - BassLP);
        float Sample = tanhf(BassLP * 1.9f) * 0.42f * (0.35f + 0.65f * BassEnv);

        // 2. Punchy 4-on-the-floor industrial kick on beats 0, 4, 8, 12
        if (InBar % 4 == 0)
        {
            const float KickFreq = 135.f * FMath::Exp(-34.f * StepLocal) + 42.f;
            const float Kick = tanhf(2.2f * FMath::Sin(UE_TWO_PI * KickFreq * StepLocal)) * FMath::Exp(-18.f * StepLocal);
            Sample += Kick * 0.52f;
        }

        // 3. Tight snare crack on beats 4 and 12
        const float Noise = Rand.FRandRange(-1.f, 1.f);
        if (InBar == 4 || InBar == 12)
        {
            const float Snare = (Noise * 0.72f + 0.28f * FMath::Sin(UE_TWO_PI * 195.f * StepLocal)) * FMath::Exp(-22.f * StepLocal);
            Sample += Snare * 0.34f;
        }

        // 4. Crisp off-beat metallic hi-hat ticks
        HatHP += 0.35f * (Noise - HatHP);
        if (InBar % 2 == 1)
        {
            Sample += (Noise - HatHP) * FMath::Exp(-55.f * StepLocal) * 0.14f;
        }

        // 5. Cyberpunk synth lead motif in bars 4..7
        if (Bar >= 4 && LeadNotes[InBar] > 0.f)
        {
            const float LHz = LeadNotes[InBar];
            LeadPhase = FMath::Fmod(LeadPhase + LHz / float(Rate), 1.f);
            const float Pulse = (LeadPhase < 0.38f ? 1.f : -1.f) * 0.5f + 0.5f * FMath::Sin(UE_TWO_PI * LeadPhase);
            Sample += Pulse * FMath::Exp(-9.f * StepLocal) * 0.16f;
        }

        Mix[I] = tanhf(Sample * 1.15f);
    }

    // Seamless cross-fade at loop boundary (60ms) so looping has zero click
    const int32 FadeN = FMath::Min(TotalSamples / 8, int32(Rate * 0.06f));
    for (int32 I = 0; I < FadeN; ++I)
    {
        const float A = float(I) / float(FadeN);
        Mix[I] *= A;
        Mix[TotalSamples - 1 - I] *= A;
    }

    float Peak = 0.001f;
    for (float V : Mix) Peak = FMath::Max(Peak, FMath::Abs(V));
    const float Gain = 18000.f / Peak;
    Loop.Reserve(TotalSamples);
    for (float V : Mix) Loop.Add(int16(FMath::Clamp(FMath::RoundToInt(V * Gain), -28000, 28000)));
    return Loop;
}

static TWeakObjectPtr<UAudioComponent> ActiveMusicComp;
static TWeakObjectPtr<UWorld> ActiveMusicWorld;

void StopMusic()
{
    if (ActiveMusicComp.IsValid())
    {
        ActiveMusicComp->Stop();
        ActiveMusicComp.Reset();
    }
    ActiveMusicWorld.Reset();
}

void UpdateMusic(UWorld* World, const AArenaState* State, float MasterVolume, float MusicMix)
{
#if !UE_SERVER
    const bool bShouldPlay = World && State && World->AllowAudioPlayback() &&
        !IsRunningDedicatedServer() && !IsRunningCommandlet() &&
        !FParse::Param(FCommandLine::Get(), TEXT("ArenaTest")) &&
        !FParse::Param(FCommandLine::Get(), TEXT("ActionMixerProof")) &&
        State->bFromLobby && !State->bLobbyOpen && State->Winner < 0 &&
        MasterVolume > 0.01f && MusicMix > 0.01f;

    if (!bShouldPlay)
    {
        StopMusic();
        return;
    }

    const float TargetVol = FMath::Clamp(MasterVolume * MusicMix * 0.36f, 0.f, 0.45f);
    if (ActiveMusicComp.IsValid() && ActiveMusicWorld.Get() == World && ActiveMusicComp->IsPlaying())
    {
        ActiveMusicComp->SetVolumeMultiplier(TargetVol);
        return;
    }

    StopMusic();
    const TArray<int16>& PCM = SynthwaveLoopPCM();
    if (PCM.IsEmpty()) return;

    auto* Wave = NewObject<USoundWaveProcedural>(World);
    Wave->SetSampleRate(24000);
    Wave->NumChannels = 1;
    Wave->bLooping = true;
    Wave->Duration = INDEFINITELY_LOOPING_DURATION;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16));
    if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(World, Wave, TargetVol))
    {
        ActiveMusicComp = Audio;
        ActiveMusicWorld = World;
    }
#endif
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAnnouncerAndMusicTest, "ModArena.Audio.AnnouncerAndMusic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaAnnouncerAndMusicTest::RunTest(const FString&)
{
    static constexpr const TCHAR* Clips[] = {
        TEXT("FIGHT"), TEXT("FIRST_BLOOD"), TEXT("HEADSHOT"),
        TEXT("DOUBLE_KILL"), TEXT("TRIPLE_KILL"), TEXT("MEGA_KILL"),
        TEXT("UNSTOPPABLE"), TEXT("QUAD_DAMAGE"), TEXT("OVERDRIVE"),
        TEXT("MEGA_HEALTH"), TEXT("FLAG_TAKEN"), TEXT("CAPTURE")
    };
    for (const TCHAR* Clip : Clips)
    {
        TArray<int16> PCM;
        int32 Rate = 0;
        if (TestTrue(FString::Printf(TEXT("Load announcer WAV %s"), Clip), ArenaAnnouncer::LoadClipPCM(Clip, PCM, Rate)))
        {
            TestEqual(FString::Printf(TEXT("%s sample rate 16kHz"), Clip), Rate, 16000);
            TestTrue(FString::Printf(TEXT("%s non-empty PCM"), Clip), PCM.Num() >= 4000);
        }
    }

    const TArray<int16>& Loop = ArenaAnnouncer::SynthwaveLoopPCM();
    TestTrue(TEXT("Synthwave loop synthesized (~14s @ 24kHz)"), Loop.Num() > 300000);
    int32 Peak = 0;
    for (int16 S : Loop) Peak = FMath::Max(Peak, FMath::Abs(int32(S)));
    TestTrue(TEXT("Synthwave loop healthy headroom"), Peak >= 10000 && Peak <= 30000);
    return !HasAnyErrors();
}
#endif
