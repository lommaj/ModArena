#include "ArenaTimbre.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "Audio.h"
#include "HAL/FileManager.h"
#include "Hash/Blake3.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace ArenaTimbreProof
{
constexpr int32 Rate=ArenaTimbre::SampleRate;
constexpr int32 PerMS=Rate/1000;

struct FTimbreClip
{
    FString Action,Label;
    bool Alternate=false;
    const int16* Address=nullptr;
    TArray<int16> PCM;
    int32 Peak=0,LongestQuiet=0;
    double RMS=0;

    void Capture(TConstArrayView<int16> Samples)
    {
        // Preserve independent bytes in case a later query reuses scratch memory.
        Address=Samples.GetData();
        PCM.Append(Address,Samples.Num());
        int32 Quiet=0;
        double Energy=0;
        for(int16 S:PCM){
            const int32 Magnitude=FMath::Abs(int32(S)); // -32768 must also fail headroom.
            Peak=FMath::Max(Peak,Magnitude);
            Quiet=Magnitude<=65?Quiet+1:0;
            LongestQuiet=FMath::Max(LongestQuiet,Quiet);
            Energy+=double(S)*S;
        }
        RMS=FMath::Sqrt(Energy/PCM.Num())/32768.;
    }
};

// Absolute cosine similarity over the shared sample range catches scaling,
// inverted polarity, integer rounding and added trailing silence.
static double Similarity(const TArray<int16>& A,const TArray<int16>& B)
{
    double AB=0,AA=0,BB=0;
    const int32 Count=FMath::Min(A.Num(),B.Num());
    for(int32 I=0;I<Count;++I){
        const double X=A[I],Y=B[I];
        AB+=X*Y;
        AA+=X*X;
        BB+=Y*Y;
    }
    return AA>0 && BB>0?FMath::Abs(AB)/FMath::Sqrt(AA*BB):1.;
}

static bool ExportReview(const TArray<FTimbreClip>& Clips)
{
    const FString Directory=FPaths::ProjectDir()/TEXT("Saved/Reviews");
    if(!IFileManager::Get().MakeDirectory(*Directory,true)) return false;
    const FString Stem=Directory/TEXT("ModArena-ActionAudio");
    TArray<int16> Mix;
    FString Cues=TEXT("start_seconds\tend_seconds\tlabel\tstart_sample\tend_sample_exclusive\n");
    for(const auto& Clip:Clips){
        // Group the two articulations together, leaving the original gain intact.
        if(!Mix.IsEmpty()) Mix.AddZeroed((Clip.Alternate?70:160)*PerMS);
        const int32 Begin=Mix.Num();
        Mix.Append(Clip.PCM);
        const int32 End=Mix.Num();
        Cues+=FString::Printf(TEXT("%.6f\t%.6f\t%s\t%d\t%d\n"),double(Begin)/Rate,double(End)/Rate,*Clip.Label,Begin,End);
        UE_LOG(LogTemp,Display,TEXT("ACTION_AUDIO_CUE %.6f-%.6f %s peak=%d rms=%.4f"),
            double(Begin)/Rate,double(End)/Rate,*Clip.Label,Clip.Peak,Clip.RMS);
    }
    TArray<uint8> Wave;
    SerializeWaveFile(Wave,reinterpret_cast<const uint8*>(Mix.GetData()),Mix.Num()*int32(sizeof(int16)),1,Rate);
    if(!FFileHelper::SaveArrayToFile(Wave,*(Stem+TEXT(".wav"))) ||
       !FFileHelper::SaveStringToFile(Cues,*(Stem+TEXT(".tsv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
    UE_LOG(LogTemp,Display,TEXT("ACTION_AUDIO_REVIEW file=%s.wav seconds=%.3f clips=%d"),*Stem,double(Mix.Num())/Rate,Clips.Num());
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaActionAudioTest,"ModArena.Gear.ActionAudio",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaActionAudioTest::RunTest(const FString& Parameters)
{
    using namespace ArenaTimbreProof;
    TestEqual(TEXT("Mono PCM sample rate"),Rate,24000);
    TArray<FTimbreClip> Clips;
    TSet<FString> Actions;
    TSet<FBlake3Hash> Hashes;
    // Audio events replicate the committed slot. A catalog reorder must not
    // silently swap the sound heard by a remote listener.
    const TCHAR* SaltActions[]={TEXT("spark"),TEXT("wave"),TEXT("saltprism"),
        TEXT("skip"),TEXT("reach"),TEXT("fold"),TEXT("chime"),TEXT("knot"),TEXT("veil"),
        TEXT("m4a1s"),TEXT("deagle")};
    const auto Salt=ArenaCatalog::Rows(TEXT("salt"));
    TestEqual(TEXT("Salt audio slots"),Salt.Num(),int32(UE_ARRAY_COUNT(SaltActions)));
    for(int32 I=0;I<Salt.Num() && I<UE_ARRAY_COUNT(SaltActions);++I){
        TestTrue(FString::Printf(TEXT("Salt slot %d plays %s"),I,SaltActions[I]),
            Salt[I].Action && FString(Salt[I].Action).Equals(SaltActions[I],ESearchCase::CaseSensitive));
    }
    auto CheckRow=[&](const FString& PackLabel,const ArenaCatalog::FRow& Row){
        if(!Row.Action || !*Row.Action){ AddError(PackLabel+TEXT(" has no action ID")); return; }
        const FString Action=Row.Action;
        Actions.Add(Action);
        for(bool Alternate:{false,true}){
            const FString Label=FString::Printf(TEXT("%s/%s.%s"),*PackLabel,*Action,Alternate?TEXT("alternate"):TEXT("primary"));
            const auto Samples=ArenaTimbre::Samples(Action,Alternate);
            if(!TestTrue(FString::Printf(TEXT("%s duration 75-500 ms (%d samples)"),*Label,Samples.Num()),
                Samples.Num()>=75*PerMS && Samples.Num()<=500*PerMS)) continue;
            auto& Clip=Clips.AddDefaulted_GetRef();
            Clip.Action=Action;
            Clip.Label=Label;
            Clip.Alternate=Alternate;
            Clip.Capture(Samples);
            TestTrue(FString::Printf(TEXT("%s peak with headroom (%d)"),*Label,Clip.Peak),Clip.Peak>=3277 && Clip.Peak<=32112);
            TestTrue(FString::Printf(TEXT("%s usable RMS (%.5f)"),*Label,Clip.RMS),Clip.RMS>=.012 && Clip.RMS<=.55);
            TestTrue(Label+TEXT(" silent endpoints"),Clip.PCM[0]==0 && Clip.PCM.Last()==0);
            TestTrue(FString::Printf(TEXT("%s silence below -54 dBFS (%.2f ms)"),*Label,double(Clip.LongestQuiet)/PerMS),
                Clip.LongestQuiet<=60*PerMS);
            const auto Hash=FBlake3::HashBuffer(Samples.GetData(),Samples.Num()*sizeof(int16));
            TestFalse(Label+TEXT(" PCM duplicates an earlier clip"),Hashes.Contains(Hash));
            Hashes.Add(Hash);
        }
    };
    const TCHAR* Packs[]={TEXT("arena"),TEXT("beam"),TEXT("freeze"),TEXT("instafreeze"),TEXT("salt"),TEXT("surge"),TEXT("relay"),TEXT("circuit")};
    for(const TCHAR* Pack:Packs){
        const auto Rows=ArenaCatalog::Rows(Pack);
        TestTrue(FString(Pack)+TEXT(" has a catalog"),!Rows.IsEmpty());
        for(const auto& Row:Rows) CheckRow(Pack,Row);
    }
    for(const auto& Row:ArenaCatalog::RelaySidearms()) CheckRow(TEXT("relay_sidearm"),Row);
    TestEqual(TEXT("Distinct action IDs"),Actions.Num(),49);
    TestEqual(TEXT("All primary and alternate clips"),Clips.Num(),98);
    TestEqual(TEXT("Distinct PCM hashes"),Hashes.Num(),98);
    for(bool Alternate:{false,true}){
        for(const TCHAR* Invalid:{TEXT(""),TEXT("unregistered"),TEXT("PULSE"),TEXT("pulse ")}){
            TestTrue(FString::Printf(TEXT("Reject '%s' alternate=%d"),Invalid,int32(Alternate)),
                ArenaTimbre::Samples(Invalid,Alternate).IsEmpty());
        }
    }
    double Closest=0;
    for(int32 I=0;I<Clips.Num();++I){
        const auto& Clip=Clips[I];
        const auto Again=ArenaTimbre::Samples(Clip.Action,Clip.Alternate);
        TestTrue(Clip.Label+TEXT(" stable cached address, length and bytes"),
            Again.GetData()==Clip.Address && Again.Num()==Clip.PCM.Num() &&
            FMemory::Memcmp(Again.GetData(),Clip.PCM.GetData(),Again.Num()*sizeof(int16))==0);
        for(int32 J=0;J<I;++J){
            const double Score=Similarity(Clip.PCM,Clips[J].PCM);
            Closest=FMath::Max(Closest,Score);
            if(Score>=.9999) AddError(FString::Printf(TEXT("Gain-equivalent clips %s and %s (%.7f)"),*Clip.Label,*Clips[J].Label,Score));
        }
    }
    if(HasAnyErrors()) return false;
    UE_LOG(LogTemp,Display,TEXT("ACTION_AUDIO actions=%d clips=%d hashes=%d closest=%.7f"),Actions.Num(),Clips.Num(),Hashes.Num(),Closest);
    if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioReview")))
        return TestTrue(TEXT("Write audio review and cue sheet"),ExportReview(Clips));
    return true;
}
#endif
