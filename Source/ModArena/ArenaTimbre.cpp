#include "ArenaTimbre.h"

#if !UE_SERVER || WITH_DEV_AUTOMATION_TESTS
#include "Math/RandomStream.h"
#include <mutex>

namespace ArenaTimbre::Private
{
// A gesture starts after Onset ms and glides exponentially from StartHz
// toward EndHz. Bend and Decay are independent time constants in ms.
struct FGesture
{
    int32 Onset,StartHz,EndHz,Bend,Decay;
    float Gain;
};

struct FVoice
{
    const TCHAR* Action;
    int32 LengthMS,AirHz;
    float AirGain,AlternatePitch;
    FGesture Body,Resonance,PrimaryReply,AlternateReply;
};

// Hand-scored parts in catalog order. The reply can overlap the initial
// gesture as a chord, or arrive later as a second, independently bent note.
static constexpr FVoice Voices[]={
    // Pulse: a soft hollow pluck that curls back up on the second beat.
    {TEXT("pulse"),136,2900,.53f,.75f,
        {0,760,202,8,37,.95f},{1,1350,604,7,23,.42f},
        {20,266,404,14,33,.42f},{32,610,151,10,38,.66f}},
    // Tide: a spreading chord under a wash of air.
    {TEXT("fan"),320,1540,1.12f,.84f,
        {0,438,106,19,86,.90f},{2,496,322,48,90,.54f},
        {5,524,645,58,75,.40f},{63,815,211,24,82,.76f}},
    // Nova: tightly damped bright staccato.
    {TEXT("burst"),86,3850,.74f,1.26f,
        {0,568,147,4,22,1.04f},{0,1880,890,3,9,.55f},
        {9,733,295,6,16,.43f},{21,942,185,4,17,.65f}},
    // Flux: crossing glissandi with a high, orbiting return.
    {TEXT("orbit"),233,1150,.73f,1.20f,
        {0,112,365,39,76,.81f},{2,1160,180,40,61,.52f},
        {58,368,728,33,52,.36f},{78,430,90,21,58,.78f}},
    // Comet: elastic double bounce.
    {TEXT("bounce"),324,1980,.60f,.80f,
        {0,525,85,10,59,1.10f},{3,287,438,29,45,.49f},
        {102,550,171,12,56,.61f},{71,261,352,28,74,.71f}},
    // Vortex: low swirl with a long descending wake.
    {TEXT("splash"),387,860,1.21f,.80f,
        {0,371,80,27,110,1.08f},{0,795,135,53,93,.44f},
        {29,470,78,91,104,.58f},{40,111,400,86,112,.65f}},
    // Arc: close-pitched beating and a short continuous ribbon of noise.
    {TEXT("channel"),79,4790,.83f,1.33f,
        {0,422,302,6,40,.78f},{0,468,339,6,33,.52f},
        {1,1580,918,6,18,.27f},{8,987,411,14,28,.46f}},
    // Prism: clear, ringing fifth over a quick downward flick.
    {TEXT("focus"),368,4320,.49f,.75f,
        {0,1280,260,8,57,.87f},{1,2310,1047,6,91,.39f},
        {22,752,784,15,121,.47f},{67,2260,1175,13,93,.48f}},
    // Eclipse: a low foundation with a slowly opening crown.
    {TEXT("field"),485,1380,.96f,1.12f,
        {0,405,98,12,146,1.03f},{6,219,294,76,148,.54f},
        {76,310,493,66,137,.46f},{96,772,220,53,116,.70f}},

    // Salt Run: copper snap, liquid swell and faceted high chime.
    {TEXT("spark"),116,5390,.91f,.79f,
        {0,957,238,5,26,.92f},{0,3187,1217,4,15,.42f},
        {16,1208,718,9,20,.36f},{24,482,1038,14,26,.45f}},
    {TEXT("wave"),144,2070,.97f,.75f,
        {0,243,136,27,49,.92f},{0,961,408,16,28,.45f},
        {23,210,541,22,35,.44f},{39,904,204,14,34,.58f}},
    {TEXT("saltprism"),149,3410,.52f,1.20f,
        {0,809,329,5,36,.82f},{1,2056,1648,9,30,.35f},
        {12,772,989,12,41,.47f},{32,1473,493,16,37,.55f}},
    // Skip: two bright ticks on a wheel spinning up or braking.
    {TEXT("skip"),166,4130,.44f,1.33f,
        {0,298,737,24,43,.91f},{6,609,1475,24,29,.49f},
        {51,523,1109,18,40,.65f},{37,1378,310,13,35,.72f}},
    // Reach: two nearly tuned tines leave a slow beat behind the attack.
    {TEXT("reach"),431,5120,.22f,.84f,
        {0,1540,698,5,151,.75f},{1,1396,706,7,135,.54f},
        {16,2390,2095,21,85,.39f},{82,879,1175,30,113,.59f}},
    // Fold: three low copper leaves opening in a staggered rush of air.
    {TEXT("fold"),258,2250,1.33f,.72f,
        {0,511,142,12,62,.9f},{27,794,223,18,58,.66f},
        {58,1071,355,21,63,.59f},{43,592,104,11,70,.79f}},
    // Chime: a warm, ascending E major bell arpeggio for the team.
    {TEXT("chime"),448,3150,.20f,1.26f,
        {0,702,659,4,143,.76f},{66,879,831,5,120,.67f},
        {133,1046,988,4,109,.68f},{113,769,784,8,99,.72f}},
    // Knot: a short, dry double tug in the lower register.
    {TEXT("knot"),107,955,.92f,1.39f,
        {0,287,74,6,30,1.12f},{3,539,183,5,19,.51f},
        {28,245,109,4,23,.77f},{17,93,260,10,22,.69f}},
    // Veil: a brushed glass swell whose upper partial opens or folds in.
    {TEXT("veil"),364,6210,.75f,.74f,
        {0,293,440,72,102,.79f},{9,1924,1320,58,83,.36f},
        {79,806,1760,64,96,.44f},{103,2047,653,49,77,.53f}},

    // Relay: a skipping, light two-step and a broad, grounded reply.
    {TEXT("swift"),108,3700,.46f,1.25f,
        {0,197,393,14,29,.82f},{0,1576,1182,6,14,.43f},
        {24,443,592,8,26,.49f},{30,830,247,9,28,.58f}},
    {TEXT("bastion"),223,1280,.80f,.84f,
        {0,482,111,8,69,1.08f},{1,890,275,11,41,.54f},
        {35,242,165,15,62,.54f},{63,368,93,11,48,.75f}},

    {TEXT("mender"),254,2900,.21f,1.07f,
        {0,659,988,11,47,.82f},{7,1318,1976,9,32,.38f},
        {48,988,1175,20,67,.58f},{70,1760,2290,17,50,.29f}},
    {TEXT("anchor"),312,1090,.64f,.75f,
        {0,365,82,10,87,1.1f},{4,1440,388,21,56,.39f},
        {58,136,66,12,89,.84f},{93,242,132,11,70,.4f}},
    {TEXT("kite"),116,4190,.54f,1.38f,
        {0,1222,3020,6,21,.65f},{0,694,200,7,28,.76f},
        {13,4130,1361,5,22,.28f},{45,784,1660,8,17,.58f}},
    {TEXT("weaver"),204,2480,.43f,1.11f,
        {0,291,698,10,39,.76f},{11,734,349,10,34,.55f},
        {45,1024,422,19,42,.58f},{71,523,880,10,43,.43f}},

    // Lance sings downward. Rime and Glacier share icy upper partials,
    // with Glacier carrying a longer, rising crystalline tail.
    {TEXT("lance"),302,2800,.70f,.80f,
        {0,1850,225,18,68,.90f},{1,2793,882,13,54,.36f},
        {25,662,330,45,88,.50f},{41,452,984,31,72,.46f}},
    {TEXT("rime"),145,5880,.78f,1.33f,
        {0,1254,374,8,39,.80f},{2,2368,2247,7,27,.32f},
        {18,1124,1498,12,32,.39f},{35,2875,748,13,33,.44f}},
    {TEXT("glacier"),392,5080,.83f,.75f,
        {0,998,187,16,86,.97f},{5,2968,1498,14,88,.31f},
        {50,560,1124,46,104,.39f},{84,1684,562,23,95,.51f}},
    // Surge: a rising, tightly spaced pair with a springy offbeat.
    {TEXT("surge"),148,2510,.67f,1.50f,
        {0,111,247,28,49,.94f},{0,188,521,22,40,.44f},
        {24,346,740,19,32,.42f},{45,996,185,11,31,.64f}},
    // Circuit. The secondary notes echo the two orbital lanes, the return
    // of the loop and the chord of three resonators.
    {TEXT("duet"),194,4700,.25f,1.26f,
        {0,429,482,25,59,.9f},{3,640,724,25,57,.64f},
        {63,954,735,28,33,.48f},{42,317,211,19,45,.65f}},
    {TEXT("loop"),345,3370,.51f,.67f,
        {0,1208,264,28,81,.84f},{0,399,131,42,105,.29f},
        {99,212,905,51,102,.84f},{134,331,1513,32,72,.87f}},
    {TEXT("vault"),406,1660,.74f,1.43f,
        {0,204,84,56,128,.88f},{13,937,301,31,68,.48f},
        {112,189,250,34,64,.67f},{103,1457,308,39,92,.63f}},
    {TEXT("chorus"),248,3600,.36f,.72f,
        {0,892,542,12,65,.7f},{30,1055,650,9,63,.72f},
        {60,1510,818,11,65,.78f},{62,824,310,14,67,.78f}},
    {TEXT("needle"),282,5510,.40f,.81f,
        {0,2923,697,15,56,.82f},{9,1960,2219,21,64,.39f},
        {8,651,406,7,59,.74f},{55,3472,1128,24,46,.76f}},
    {TEXT("nexus"),335,1350,.58f,.62f,
        {0,153,620,40,98,.86f},{0,251,930,35,72,.42f},
        {48,1260,469,18,72,.42f},{61,289,114,44,90,.66f}},
    {TEXT("bloom"),271,5800,.93f,1.37f,
        {0,1241,362,8,66,.79f},{17,798,1597,14,55,.52f},
        {41,1674,1173,12,61,.4f},{66,2480,1930,6,51,.6f}},
    {TEXT("wisp"),372,4160,.47f,.68f,
        {0,255,1061,94,110,.79f},{12,511,2200,62,88,.36f},
        {125,1940,1289,53,53,.4f},{96,1114,1897,76,81,.55f}},
    {TEXT("crown"),496,1320,.45f,1.32f,
        {0,328,164,32,143,.89f},{18,865,494,45,142,.57f},
        {146,1287,987,14,99,.6f},{79,644,316,27,116,.68f}}
};

constexpr int32 FramesPerMS=SampleRate/1000;
constexpr float RadiansPerHz=UE_TWO_PI/SampleRate;

static void AddGesture(TArrayView<float> Mix,const FGesture& Part,float Pitch)
{
    float Phase=0,Step=RadiansPerHz*Pitch*Part.StartHz;
    const float Target=RadiansPerHz*Pitch*Part.EndHz;
    const float Bend=1.f-FMath::Exp(-1.f/(FramesPerMS*Part.Bend));
    const float Decay=FMath::Exp(-1.f/(FramesPerMS*Part.Decay));
    const int32 Start=Part.Onset*FramesPerMS;
    const float Attack=Part.Onset>5?2.5f*FramesPerMS:.65f*FramesPerMS;
    float Gain=Part.Gain;
    for(int32 I=Start;I<Mix.Num();++I){
        Mix[I]+=Gain*FMath::Min(1.f,(I-Start)/Attack)*FMath::Sin(Phase);
        // Integrate instantaneous pitch, so even wide bends stay continuous.
        Phase+=Step;
        if(Phase>=UE_TWO_PI) Phase-=UE_TWO_PI;
        Step+=(Target-Step)*Bend;
        Gain*=Decay;
    }
}

static void AddAir(TArrayView<float> Mix,const FVoice& Voice,bool Alternate)
{
    // A resonant band of noise excites both a short click and a softer
    // sustained texture. Each articulation has a private repeatable stream.
    FRandomStream Stream(Voice.AirHz*31+(Alternate?13:7));
    const float Angle=RadiansPerHz*Voice.AirHz*(Alternate?.80f:1.f);
    const float Alpha=.42f*FMath::Sin(Angle);
    const float Feed=Alpha/(1.f+Alpha);
    const float Pole=2.f*FMath::Cos(Angle)/(1.f+Alpha);
    const float Back=(1.f-Alpha)/(1.f+Alpha);
    float X1=0,X2=0,Y1=0,Y2=0;
    float Snap=Voice.AirGain*1.55f,Air=Voice.AirGain*.42f;
    const float SnapDecay=FMath::Exp(-1.f/(FramesPerMS*5.4f));
    const float AirDecay=FMath::Exp(-4.f/Mix.Num());
    for(float& Sample:Mix){
        const float X=Stream.FRandRange(-1.f,1.f);
        const float Y=Feed*(X-X2)+Pole*Y1-Back*Y2;
        Sample+=Y*(Snap+Air);
        X2=X1; X1=X; Y2=Y1; Y1=Y;
        Snap*=SnapDecay;
        Air*=AirDecay;
    }
}

static TArray<int16> Render(const FVoice& Voice,bool Alternate)
{
    TArray<float> Mix;
    Mix.SetNumZeroed(Voice.LengthMS*FramesPerMS);
    const float Pitch=Alternate?Voice.AlternatePitch:1.f;
    AddGesture(Mix,Voice.Body,Pitch);
    AddGesture(Mix,Voice.Resonance,Pitch);
    AddGesture(Mix,Alternate?Voice.AlternateReply:Voice.PrimaryReply,1.f);
    AddAir(Mix,Voice,Alternate);

    // Add sub-bass mechanical punch and brief striker snap for tactile weight
    // without obscuring each weapon's distinct harmonic fingerprint.
    const FGesture SubPunch={0,FMath::Clamp(Voice.Body.StartHz/4,72,145),
        FMath::Clamp(Voice.Body.EndHz/3,42,68),9,FMath::Clamp(Voice.LengthMS/6,18,46),.44f};
    AddGesture(Mix,SubPunch,1.f);

    // Two quiet early reflections add depth without a long wash on fast
    // repeats. Reading backwards keeps these taps free of feedback.
    const int32 Early=FramesPerMS*Voice.LengthMS/11;
    const int32 Late=FramesPerMS*Voice.LengthMS/6;
    for(int32 I=Mix.Num()-1;I>=Early;--I)
        Mix[I]+=.14f*Mix[I-Early]-(I>=Late?.09f*Mix[I-Late]:0.f);

    float Peak=0,Energy=0,DC=0;
    for(int32 I=0;I<Mix.Num();++I){
        DC+=.008f*(Mix[I]-DC);
        const float X=Mix[I]-DC;
        const float Fade=FMath::Min(1.f,FMath::Min(I/(.5f*FramesPerMS),(Mix.Num()-1-I)/(8.f*FramesPerMS)));
        const float Y=Fade*X/FMath::Sqrt(1.f+X*X);
        Mix[I]=Y;
        Peak=FMath::Max(Peak,FMath::Abs(Y));
        Energy+=Y*Y;
    }
    // Match average level while reserving peak headroom for overlaps and
    // the separate score / hit feedback bus.
    const float Gain=FMath::Clamp(4100.f/FMath::Sqrt(Energy/Mix.Num()),15500.f/Peak,22600.f/Peak);
    TArray<int16> PCM;
    PCM.Reserve(Mix.Num());
    for(const float Sample:Mix) PCM.Add(int16(FMath::RoundToInt(Sample*Gain)));
    return PCM;
}
}

TConstArrayView<int16> ArenaTimbre::Samples(const FString& Action,bool Alternate)
{
    struct FClip
    {
        std::once_flag Once;
        TArray<int16> PCM;
    };
    static FClip Cache[UE_ARRAY_COUNT(Private::Voices)][2];
    for(int32 I=0;I<UE_ARRAY_COUNT(Private::Voices);++I){
        const auto& Voice=Private::Voices[I];
        if(!Action.Equals(Voice.Action,ESearchCase::CaseSensitive)) continue;
        auto& Clip=Cache[I][Alternate?1:0];
        std::call_once(Clip.Once,[&]{ Clip.PCM=Private::Render(Voice,Alternate); });
        return Clip.PCM;
    }
    return {};
}

TConstArrayView<int16> ArenaTimbre::FootstepSamples(EFootstepSurface Surface,uint8 Variant)
{
    struct FFootClip
    {
        std::once_flag Once;
        TArray<int16> PCM;
    };
    static FFootClip Cache[int32(EFootstepSurface::Count)][2];
    const int32 SIdx=FMath::Clamp(int32(Surface),0,int32(EFootstepSurface::Count)-1);
    const int32 VIdx=Variant&1;
    auto& Clip=Cache[SIdx][VIdx];
    std::call_once(Clip.Once,[&]{
        using namespace Private;
        const int32 LenMS=SIdx==int32(EFootstepSurface::Wet)?115:SIdx==int32(EFootstepSurface::Metal)?105:92;
        TArray<float> Mix;
        Mix.SetNumZeroed(LenMS*FramesPerMS);
        const float Pitch=VIdx?1.07f:.94f;
        FRandomStream Rand(911+SIdx*137+VIdx*29);

        // Heel thump foundation
        const FGesture Heel=SIdx==int32(EFootstepSurface::Metal)?FGesture{0,155,68,8,28,.85f}:
            SIdx==int32(EFootstepSurface::Gravel)?FGesture{0,122,56,7,22,.65f}:
            SIdx==int32(EFootstepSurface::Wet)?FGesture{0,96,48,10,24,.72f}:
            FGesture{0,118,52,7,24,.95f};
        AddGesture(Mix,Heel,Pitch);

        // Surface signature layer
        if(SIdx==int32(EFootstepSurface::Metal)){
            AddGesture(Mix,{1,640,590,14,38,.42f},Pitch);
            AddGesture(Mix,{2,1520,1410,12,26,.28f},Pitch);
        }else if(SIdx==int32(EFootstepSurface::Concrete)){
            AddGesture(Mix,{2,320,180,6,14,.32f},Pitch);
        }else if(SIdx==int32(EFootstepSurface::Wet)){
            AddGesture(Mix,{3,480,290,12,22,.34f},Pitch);
        }

        // Surface scuff / grit / splash noise
        const float CenterHz=SIdx==int32(EFootstepSurface::Gravel)?3400.f:
            SIdx==int32(EFootstepSurface::Wet)?3800.f:
            SIdx==int32(EFootstepSurface::Metal)?2400.f:1550.f;
        const float NoiseGain=SIdx==int32(EFootstepSurface::Gravel)?1.05f:
            SIdx==int32(EFootstepSurface::Wet)?.95f:
            SIdx==int32(EFootstepSurface::Metal)?.45f:.55f;
        const float Angle=RadiansPerHz*CenterHz*Pitch;
        const float Alpha=.38f*FMath::Sin(Angle);
        const float Feed=Alpha/(1.f+Alpha), Pole=2.f*FMath::Cos(Angle)/(1.f+Alpha), Back=(1.f-Alpha)/(1.f+Alpha);
        float X1=0,X2=0,Y1=0,Y2=0;
        const float DecayMs=SIdx==int32(EFootstepSurface::Wet)?34.f:SIdx==int32(EFootstepSurface::Gravel)?26.f:14.f;
        const float NDecay=FMath::Exp(-1.f/(FramesPerMS*DecayMs));
        float Env=NoiseGain;
        for(int32 I=0;I<Mix.Num();++I){
            const float X=Rand.FRandRange(-1.f,1.f);
            const float Y=Feed*(X-X2)+Pole*Y1-Back*Y2;
            float Grain=1.f;
            if(SIdx==int32(EFootstepSurface::Gravel) && (I%96)<18) Grain=1.55f;
            Mix[I]+=Y*Env*Grain;
            X2=X1; X1=X; Y2=Y1; Y1=Y;
            Env*=NDecay;
        }

        float Peak=0.001f;
        for(int32 I=0;I<Mix.Num();++I){
            const float Fade=FMath::Min(1.f,FMath::Min(I/(.8f*FramesPerMS),(Mix.Num()-1-I)/(8.f*FramesPerMS)));
            Mix[I]=Fade*Mix[I]/FMath::Sqrt(1.f+Mix[I]*Mix[I]);
            Peak=FMath::Max(Peak,FMath::Abs(Mix[I]));
        }
        const float Scale=14000.f/Peak;
        Clip.PCM.Reserve(Mix.Num());
        for(const float S:Mix) Clip.PCM.Add(int16(FMath::RoundToInt(S*Scale)));
    });
    return Clip.PCM;
}
#endif
