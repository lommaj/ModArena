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
    {TEXT("bloom"),390,4600,.95f,1.22f,
        {0,118,34,14,96,1.15f},{8,290,74,18,72,.82f},
        {32,1260,540,16,74,.56f},{150,2480,1420,10,48,.58f}},
    {TEXT("wisp"),372,4160,.47f,.68f,
        {0,255,1061,94,110,.79f},{12,511,2200,62,88,.36f},
        {125,1940,1289,53,53,.4f},{96,1114,1897,76,81,.55f}},
    {TEXT("crown"),496,1320,.45f,1.32f,
        {0,328,164,32,143,.89f},{18,865,494,45,142,.57f},
        {146,1287,987,14,99,.6f},{79,644,316,27,116,.68f}},
    // 1.5.1 Circuit & Relay expansion weapons.
    {TEXT("impacthammer"),245,1800,.95f,1.18f,
        {0,185,48,14,82,1.12f},{6,420,98,18,64,.62f},
        {28,96,36,24,78,.72f},{44,540,1280,16,52,.54f}},
    {TEXT("minigun"),102,4250,.82f,1.22f,
        {0,340,118,5,24,.96f},{2,1480,580,6,14,.52f},
        {12,480,210,7,18,.44f},{24,760,310,6,16,.58f}},
    {TEXT("translocator"),192,3800,.42f,1.36f,
        {0,520,1180,16,54,.84f},{14,1240,2240,22,48,.48f},
        {48,1680,840,18,46,.56f},{32,240,1860,26,64,.74f}},
    {TEXT("flamethrower"),140,1120,1.25f,.92f,
        {0,192,94,24,62,.86f},{8,410,196,32,54,.44f},
        {16,320,148,28,58,.48f},{24,148,620,18,44,.62f}},
    {TEXT("incendiary"),344,1040,1.18f,.84f,
        {0,352,78,24,96,1.08f},{4,760,142,42,78,.48f},
        {38,440,92,68,88,.60f},{52,138,420,64,92,.66f}},
    {TEXT("tranquilizer"),156,5200,.48f,1.18f,
        {0,880,210,7,32,.84f},{4,2180,920,8,24,.38f},
        {18,560,1120,12,28,.40f},{34,1140,420,14,32,.46f}},
    {TEXT("wrench"),118,1640,.62f,1.24f,
        {0,440,136,5,28,.96f},{2,1860,720,6,22,.56f},
        {22,280,118,8,26,.64f},{18,620,240,6,24,.58f}},
    {TEXT("injector"),238,3640,.38f,.86f,
        {0,810,190,5,19,.64f},{1,2140,810,4,11,.42f},
        {117,380,147,9,28,.46f},{144,494,165,11,23,.53f}},
    {TEXT("railpistol"),218,4650,.56f,.88f,
        {0,1420,285,10,48,.88f},{2,2480,1120,9,58,.42f},
        {20,880,960,14,72,.44f},{44,1960,1040,12,68,.48f}},
    // 1.5.4 Roadmap weapons: BFG10K, M4A1-S, Desert Eagle.
    {TEXT("bfg10k"),340,2600,.82f,1.28f,
        {0,420,92,18,118,1.12f},{6,960,240,22,86,.62f},
        {32,1480,620,28,94,.54f},{48,220,1480,36,88,.68f}},
    {TEXT("m4a1s"),138,4400,.42f,.82f,
        {0,640,170,6,28,.72f},{2,1820,640,7,20,.34f},
        {14,520,210,8,24,.36f},{24,920,380,6,22,.38f}},
    {TEXT("deagle"),265,3800,.98f,1.15f,
        {0,220,62,10,74,1.18f},{3,1180,290,12,56,.68f},
        {18,540,180,14,62,.54f},{32,1640,720,10,48,.48f}}
};

constexpr int32 FramesPerMS=SampleRate/1000;
constexpr float RadiansPerHz=UE_TWO_PI/SampleRate;

enum class EWeaponArchetype : uint8 { Ballistic, Shotgun, Explosive, Rail, Energy };

static EWeaponArchetype ClassifyAction(const TCHAR* Action)
{
    const FStringView A(Action);
    if(A==TEXT("fan") || A==TEXT("fold")) return EWeaponArchetype::Shotgun;
    if(A==TEXT("splash") || A==TEXT("bounce") || A==TEXT("wisp") || A==TEXT("vault") || A==TEXT("anchor") || A==TEXT("crown") || A==TEXT("incendiary") || A==TEXT("impacthammer") || A==TEXT("bfg10k")) return EWeaponArchetype::Explosive;
    if(A==TEXT("focus") || A==TEXT("lance") || A==TEXT("rime") || A==TEXT("glacier") ||
       A==TEXT("saltprism") || A==TEXT("reach") || A==TEXT("needle") || A==TEXT("channel") || A==TEXT("surge") || A==TEXT("railpistol")) return EWeaponArchetype::Rail;
    if(A==TEXT("pulse") || A==TEXT("burst") || A==TEXT("spark") || A==TEXT("wave") || A==TEXT("m4a1s") || A==TEXT("deagle") ||
       A==TEXT("knot") || A==TEXT("swift") || A==TEXT("bastion") || A==TEXT("duet") || A==TEXT("minigun") || A==TEXT("wrench") || A==TEXT("tranquilizer")) return EWeaponArchetype::Ballistic;
    return EWeaponArchetype::Energy;
}

static void AddGesture(TArrayView<float> Mix,const FGesture& Part,float Pitch,float Drive=0.f,float Harm2=0.f,float Harm3=0.f)
{
    float Phase=0,Step=RadiansPerHz*Pitch*Part.StartHz;
    const float Target=RadiansPerHz*Pitch*Part.EndHz;
    const float Bend=1.f-FMath::Exp(-1.f/(FramesPerMS*Part.Bend));
    const float Decay=FMath::Exp(-1.f/(FramesPerMS*Part.Decay));
    const int32 Start=Part.Onset*FramesPerMS;
    const float Attack=Part.Onset>5?2.5f*FramesPerMS:.45f*FramesPerMS;
    float Gain=Part.Gain;
    for(int32 I=Start;I<Mix.Num();++I){
        float Raw=FMath::Sin(Phase);
        if(Harm2>0.f) Raw+=Harm2*FMath::Sin(2.f*Phase);
        if(Harm3>0.f) Raw+=Harm3*FMath::Sin(3.f*Phase);
        if(Drive>0.f) Raw=tanhf(Raw*(1.f+Drive))/(1.f+0.35f*Drive);
        Mix[I]+=Gain*FMath::Min(1.f,(I-Start)/Attack)*Raw;
        // Integrate instantaneous pitch, so even wide bends stay continuous.
        Phase+=Step;
        if(Phase>=UE_TWO_PI) Phase-=UE_TWO_PI;
        Step+=(Target-Step)*Bend;
        Gain*=Decay;
    }
}

static void AddBlastNoise(TArrayView<float> Mix,uint32 Seed,float StartCutHz,float EndCutHz,float SweepMS,float DecayMS,float Gain,float AttackMS=0.6f,int32 OnsetMS=0)
{
    FRandomStream Stream(Seed);
    const int32 Start=OnsetMS*FramesPerMS;
    const float Attack=FMath::Max(1.f,AttackMS*FramesPerMS);
    const float Decay=FMath::Exp(-1.f/(FramesPerMS*FMath::Max(1.f,DecayMS)));
    const float Sweep=1.f-FMath::Exp(-1.f/(FramesPerMS*FMath::Max(1.f,SweepMS)));
    float Cut=StartCutHz;
    float Env=Gain;
    float LP1=0.f, LP2=0.f;
    for(int32 I=Start;I<Mix.Num();++I){
        const float W=Stream.FRandRange(-1.f,1.f);
        const float A=FMath::Clamp(RadiansPerHz*Cut,0.01f,0.92f);
        LP1+=A*(W-LP1);
        LP2+=A*(LP1-LP2);
        Mix[I]+=LP2*Env*FMath::Min(1.f,(I-Start)/Attack);
        Cut+=(EndCutHz-Cut)*Sweep;
        Env*=Decay;
    }
}

static void AddMechClick(TArrayView<float> Mix,uint32 Seed,int32 OnsetMS,float CenterHz,float DecayMS,float Gain)
{
    const int32 Start=OnsetMS*FramesPerMS;
    if(Start>=Mix.Num()) return;
    FRandomStream Stream(Seed);
    const float Angle=RadiansPerHz*CenterHz;
    const float Alpha=.28f*FMath::Sin(Angle);
    const float Feed=Alpha/(1.f+Alpha), Pole=2.f*FMath::Cos(Angle)/(1.f+Alpha), Back=(1.f-Alpha)/(1.f+Alpha);
    float X1=0,X2=0,Y1=0,Y2=0;
    float Env=Gain;
    const float Decay=FMath::Exp(-1.f/(FramesPerMS*FMath::Max(1.f,DecayMS)));
    for(int32 I=Start;I<Mix.Num();++I){
        const float X=Stream.FRandRange(-1.f,1.f);
        const float Y=Feed*(X-X2)+Pole*Y1-Back*Y2;
        Mix[I]+=Y*Env;
        X2=X1; X1=X; Y2=Y1; Y1=Y;
        Env*=Decay;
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
    const EWeaponArchetype Kind=ClassifyAction(Voice.Action);
    const uint32 Seed=uint32(Voice.AirHz*97+Voice.LengthMS*31+(Alternate?7919:1013));

    // Harmonic saturation profile per weapon class so guns punch like real ordnance
    // instead of bare sine beeps while retaining each weapon's distinct voice.
    const float Drive=Kind==EWeaponArchetype::Rail?2.2f:Kind==EWeaponArchetype::Shotgun?1.9f:
        Kind==EWeaponArchetype::Ballistic?1.6f:Kind==EWeaponArchetype::Explosive?1.5f:1.1f;
    const float Harm2=Kind==EWeaponArchetype::Rail?.48f:Kind==EWeaponArchetype::Energy?.42f:.30f;
    const float Harm3=Kind==EWeaponArchetype::Rail?.36f:Kind==EWeaponArchetype::Ballistic?.24f:.18f;

    AddGesture(Mix,Voice.Body,Pitch,Drive,Harm2,Harm3);
    AddGesture(Mix,Voice.Resonance,Pitch,Drive*.65f,Harm2*.5f,0.f);
    AddGesture(Mix,Alternate?Voice.AlternateReply:Voice.PrimaryReply,1.f,Drive*.5f,Harm2*.4f,0.f);
    AddAir(Mix,Voice,Alternate);

    // Archetype-specific acoustic layers: muzzle crack, chest thud, propellant roar, or rail discharge.
    const FStringView Action(Voice.Action);
    if(!Alternate && Action==TEXT("veil")){
        Mix.Reset();
        Mix.SetNumZeroed(134*FramesPerMS);
        AddBlastNoise(Mix,Seed,1800.f,330.f,10.f,20.f,.78f);
        AddGesture(Mix,{0,280,95,7,18,.74f},1.f);
        AddMechClick(Mix,Seed+19,29,2680.f,8.f,.49f);
    }else if(Action==TEXT("injector")){
        // Spring latch, pneumatic release and the plunger returning home.
        Mix.Reset();
        Mix.SetNumZeroed(Voice.LengthMS*FramesPerMS);
        AddMechClick(Mix,Seed,0,3450.f,9.f,.88f);
        AddBlastNoise(Mix,Seed+17,6200.f,960.f,52.f,64.f,1.5f,6.f,9);
        AddGesture(Mix,Alternate?Voice.AlternateReply:Voice.PrimaryReply,Pitch);
        AddMechClick(Mix,Seed+29,Alternate?153:127,2180.f,15.f,.53f);
    }else if(Action==TEXT("knot")){
        Mix.Reset();
        Mix.SetNumZeroed(Voice.LengthMS*FramesPerMS);
        AddBlastNoise(Mix,Seed,4100.f,900.f,45.f,38.f,1.08f,16.f,0);
        AddMechClick(Mix,Seed+29,46,5200.f,14.f,.36f);
    }else if(Action==TEXT("bloom")){
        // Heavy UT99 industrial Flak Cannon: hydraulic chest THUNK + pneumatic blast + molten shrapnel hiss + breech clack!
        Mix.Reset();
        Mix.SetNumZeroed((Alternate?410:390)*FramesPerMS);
        if(!Alternate){
            AddGesture(Mix,{0,98,28,16,110,1.95f},1.f,2.5f,.36f,.18f);
            AddGesture(Mix,{2,240,62,14,68,1.55f},1.f,2.1f,.28f,0.f);
            AddBlastNoise(Mix,Seed,6200.f,340.f,38.f,115.f,2.65f,0.4f,0);
            AddBlastNoise(Mix,Seed+43,3800.f,1450.f,65.f,90.f,1.25f,2.0f,10);
            AddMechClick(Mix,Seed+71,150,2400.f,14.f,.82f);
            AddMechClick(Mix,Seed+97,205,3450.f,12.f,.74f);
        }else{
            // Deep mortar canister CHUNK + pressurized launch whoosh + latch clack.
            AddGesture(Mix,{0,84,26,20,125,2.05f},1.f,2.4f,.34f,.15f);
            AddBlastNoise(Mix,Seed,2600.f,210.f,82.f,155.f,2.15f,6.f,2);
            AddMechClick(Mix,Seed+107,0,1650.f,11.f,.92f);
            AddMechClick(Mix,Seed+131,185,2950.f,13.f,.72f);
        }
    }else if(Action==TEXT("loop")){
        // Mechanical rotary disc-launcher snap + titanium sawblade high-speed whir!
        Mix.Reset();
        Mix.SetNumZeroed((Alternate?360:330)*FramesPerMS);
        AddMechClick(Mix,Seed,0,2850.f,12.f,1.35f);
        AddBlastNoise(Mix,Seed+29,4800.f,1900.f,45.f,75.f,1.15f,1.5f,0);
        AddGesture(Mix,{4,1650,2600,32,92,.85f},Alternate?.84f:1.f,1.4f,.35f,.22f);
        AddGesture(Mix,{0,132,48,10,40,1.15f},1.f,1.9f,.22f,0.f);
        if(Alternate) AddBlastNoise(Mix,Seed+67,2200.f,320.f,70.f,140.f,1.55f,8.f,6);
    }else if(Action==TEXT("crown")){
        // Massive Redeemer tactical nuclear warhead ignition + deep thruster roar.
        Mix.Reset();
        Mix.SetNumZeroed(496*FramesPerMS);
        AddGesture(Mix,{0,76,24,28,220,2.15f},Alternate?.92f:1.f,2.6f,.42f,.22f);
        AddBlastNoise(Mix,Seed,3200.f,160.f,120.f,260.f,2.45f,18.f,0);
        AddMechClick(Mix,Seed+59,0,1450.f,14.f,.95f);
    }else if(Action==TEXT("saltprism") || Action==TEXT("reach")){
        const bool Bolt=Action==TEXT("saltprism");
        Mix.Reset();
        Mix.SetNumZeroed((Bolt?470:245)*FramesPerMS);
        AddBlastNoise(Mix,Seed,8600.f,600.f,17.f,42.f,2.3f);
        AddBlastNoise(Mix,Seed+51,1900.f,145.f,55.f,Bolt?126.f:72.f,1.85f,2.f,3);
        AddGesture(Mix,{0,145,38,14,74,1.32f},Bolt?1.f:1.38f,2.f,.25f);
        AddMechClick(Mix,Seed+38,Bolt?260:44,3200.f,18.f,.75f);
        if(Bolt) AddMechClick(Mix,Seed+23,344,2200.f,19.f,.68f);
    }else if(Kind==EWeaponArchetype::Ballistic || (!Alternate && (Action==TEXT("skip") || Action==TEXT("chime")))){
        // Sharp gunpowder crack + tight low-end chamber punch + metallic bolt cycle click.
        AddBlastNoise(Mix,Seed,6800.f*(Alternate?.85f:1.f),680.f,14.f,FMath::Clamp(Voice.LengthMS*.28f,18.f,48.f),1.75f,0.35f,0);
        AddGesture(Mix,{0,148,46,6,24,.95f},Alternate?.92f:1.f,1.8f,.25f,0.f);
        AddMechClick(Mix,Seed+19,FMath::Min(Voice.LengthMS/3,34),4200.f*(Alternate?1.12f:1.f),9.f,.72f);
    }else if(Kind==EWeaponArchetype::Shotgun){
        // Heavy 12-gauge chest boom + wide broadband blast roar + delayed pump-action rack clack.
        AddBlastNoise(Mix,Seed,5400.f,360.f,32.f,FMath::Clamp(Voice.LengthMS*.42f,68.f,140.f),2.35f,0.4f,0);
        AddBlastNoise(Mix,Seed+53,920.f,160.f,55.f,FMath::Clamp(Voice.LengthMS*.50f,85.f,165.f),1.45f,1.2f,2);
        AddGesture(Mix,{0,115,36,11,56,1.25f},Alternate?.88f:1.f,2.2f,.35f,.15f);
        if(Voice.LengthMS>=220){
            AddMechClick(Mix,Seed+101,Voice.LengthMS/2,2650.f,14.f,.58f);
            AddMechClick(Mix,Seed+131,Voice.LengthMS/2+28,3450.f,12.f,.52f);
        }
    }else if(Kind==EWeaponArchetype::Explosive){
        // Resonant launch tube 'thoomp' + rising pressurized rocket/propellant whoosh.
        AddGesture(Mix,{0,165,42,14,68,1.35f},Alternate?.90f:1.f,1.9f,.30f,0.f);
        AddBlastNoise(Mix,Seed,2200.f,280.f,90.f,FMath::Clamp(Voice.LengthMS*.52f,110.f,210.f),1.85f,14.f,4);
        AddMechClick(Mix,Seed+71,0,1850.f,10.f,.85f);
    }else if(Action==TEXT("focus") || Action==TEXT("lance") || Action==TEXT("glacier")){
        // Iconic Q3A-inspired Railgun: punchy sub-bass electromagnetic thump (68 -> 34 Hz),
        // sharp supersonic crack (1.2-6 kHz), and resonant magnetic discharge ring (75-500 ms safe).
        const bool bIce=Action==TEXT("glacier");
        const float P=Action==TEXT("lance")?1.08f:bIce?.94f:1.f;
        AddGesture(Mix,{0,68,34,18,128,1.95f},P,2.5f,.42f,.24f);
        AddGesture(Mix,{0,320,86,10,58,1.35f},P,2.1f,.35f,.18f);
        AddBlastNoise(Mix,Seed,6000.f,1200.f,22.f,82.f,2.35f,0.22f,0);
        AddMechClick(Mix,Seed+37,2,bIce?5600.f:4400.f*P,14.f,1.15f);
        AddGesture(Mix,{8,bIce?1860:1420,bIce?920:640,42,165,.78f},P,1.5f,.30f,.16f);
        AddMechClick(Mix,Seed+79,28,2850.f*P,38.f,.58f);
    }else if(Kind==EWeaponArchetype::Rail){
        // Supersonic electromagnetic crack + high-voltage capacitor discharge tail.
        AddBlastNoise(Mix,Seed,8200.f,1100.f,18.f,FMath::Clamp(Voice.LengthMS*.30f,24.f,78.f),1.95f,0.25f,0);
        AddGesture(Mix,{0,240,52,8,44,1.10f},Alternate?.93f:1.f,2.4f,.45f,.30f);
        AddMechClick(Mix,Seed+37,6,5200.f*(Alternate?.86f:1.f),28.f,.75f);
    }else{
        // Plasma / sci-fi energy pulse with sub-weight and sizzling arc air.
        AddBlastNoise(Mix,Seed,4600.f,950.f,42.f,FMath::Clamp(Voice.LengthMS*.38f,38.f,115.f),1.15f,2.0f,0);
        AddGesture(Mix,{0,FMath::Clamp(Voice.Body.StartHz/4,72,145),
            FMath::Clamp(Voice.Body.EndHz/3,42,68),9,FMath::Clamp(Voice.LengthMS/5,22,56),.72f},1.f,1.3f,.25f,0.f);
    }

    // Two quiet early reflections add industrial arena room depth without muddying rapid fire.
    const int32 Early=FramesPerMS*Voice.LengthMS/11;
    const int32 Late=FramesPerMS*Voice.LengthMS/6;
    for(int32 I=Mix.Num()-1;I>=Early;--I)
        Mix[I]+=.16f*Mix[I-Early]-(I>=Late?.10f*Mix[I-Late]:0.f);

    float Peak=0,Energy=0,DC=0;
    for(int32 I=0;I<Mix.Num();++I){
        DC+=.008f*(Mix[I]-DC);
        const float X=Mix[I]-DC;
        const float Fade=FMath::Min(1.f,FMath::Min(I/(.45f*FramesPerMS),(Mix.Num()-1-I)/(8.f*FramesPerMS)));
        const float Y=Fade*tanhf(X*1.15f);
        Mix[I]=Y;
        Peak=FMath::Max(Peak,FMath::Abs(Y));
        Energy+=Y*Y;
    }
    // Guarantee exact silent endpoints for click-free playback and test compliance.
    if(!Mix.IsEmpty()){ Mix[0]=0.f; Mix.Last()=0.f; }
    // Match average level while reserving peak headroom for overlaps and the hit/medal bus.
    const float Gain=FMath::Clamp(5400.f/FMath::Max(.0001f,FMath::Sqrt(Energy/Mix.Num())),17500.f/FMath::Max(.001f,Peak),26500.f/FMath::Max(.001f,Peak));
    TArray<int16> PCM;
    PCM.Reserve(Mix.Num());
    for(const float Sample:Mix) PCM.Add(int16(FMath::Clamp(FMath::RoundToInt(Sample*Gain),-31800,31800)));
    if(!PCM.IsEmpty()){ PCM[0]=0; PCM.Last()=0; }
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

TConstArrayView<int16> ArenaTimbre::ReloadSamples(EReload Cue)
{
    if(Cue>=EReload::Count) return {};
    struct FClip {std::once_flag Once; TArray<int16> PCM;};
    static FClip Cache[int32(EReload::Count)];
    auto& Clip=Cache[int32(Cue)];
    std::call_once(Clip.Once,[&]{
        using namespace Private;
        TArray<float> Mix;
        Mix.SetNumZeroed((Cue==EReload::Bolt?168:Cue==EReload::Eject?128:106)*FramesPerMS);
        // A latch, the magazine floorplate, the bolt stroke and the shell gate.
        switch(Cue){
        case EReload::Eject:
            AddMechClick(Mix,731,0,4650.f,7.f,1.7f);
            AddBlastNoise(Mix,733,3050.f,740.f,28.f,34.f,.72f,6.f,8);
            AddMechClick(Mix,739,34,2190.f,14.f,.98f);
            break;
        case EReload::Insert:
            AddGesture(Mix,{0,360,99,4,16,.77f},1.f,1.f,.24f);
            AddBlastNoise(Mix,741,2500.f,540.f,9.f,19.f,1.5f);
            AddMechClick(Mix,743,12,3300.f,12.f,1.64f);
            break;
        case EReload::Bolt:
            AddBlastNoise(Mix,751,1800.f,5100.f,37.f,43.f,.74f,4.f);
            AddMechClick(Mix,753,2,2750.f,14.f,1.22f);
            AddMechClick(Mix,757,77,3840.f,15.f,1.8f);
            AddGesture(Mix,{77,450,152,6,17,.42f},1.f,.74f);
            break;
        case EReload::Shell:
            AddMechClick(Mix,773,1,1600.f,10.f,1.26f);
            AddBlastNoise(Mix,775,1400.f,300.f,12.f,17.f,.88f);
            AddMechClick(Mix,779,25,5100.f,10.f,1.4f);
            break;
        default:break;
        }
        Clip.PCM.Reserve(Mix.Num());
        for(int32 I=0;I<Mix.Num();++I){
            const float Fade=FMath::Min(1.f,FMath::Min(I/(.35f*FramesPerMS),(Mix.Num()-1-I)/(9.f*FramesPerMS)));
            Clip.PCM.Add(int16(FMath::RoundToInt(24600.f*Fade*tanhf(1.6f*Mix[I]))));
        }
    });
    return Clip.PCM;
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

TConstArrayView<int16> ArenaTimbre::ExplosionSamples(uint8 Variant,EBlast Kind)
{
    struct FBlastClip
    {
        std::once_flag Once;
        TArray<int16> PCM;
    };
    if(Kind>=EBlast::Count) return {};
    static FBlastClip Cache[int32(EBlast::Count)][2];
    const int32 V=Variant&1;
    auto& Clip=Cache[int32(Kind)][V];
    std::call_once(Clip.Once,[&]{
        using namespace Private;
        const int32 LenMS=Kind==EBlast::Eclipse?146:Kind==EBlast::Comet?372:Kind==EBlast::Vortex?680:440;
        TArray<float> Mix;
        Mix.SetNumZeroed(LenMS*FramesPerMS);
        const uint32 Seed=V?54321u:12345u;
        const float Pitch=V?.94f:1.05f;
        if(Kind==EBlast::Eclipse){
            // A short falling ion squeal leaves space between rapid shots.
            AddBlastNoise(Mix,Seed,8200.f,1800.f,11.f,21.f,.82f);
            AddGesture(Mix,{0,2050,405,14,32,.86f},Pitch,1.1f,.16f);
            AddGesture(Mix,{2,640,128,22,38,.52f},Pitch);
            AddMechClick(Mix,Seed+41,26,3400.f,8.f,.24f);
        }else if(Kind==EBlast::Comet){
            // Sharp crack followed by separated fragment strikes.
            AddBlastNoise(Mix,Seed,8800.f,810.f,15.f,51.f,2.3f);
            AddGesture(Mix,{1,190,58,18,91,1.65f},Pitch,2.1f,.22f);
            AddBlastNoise(Mix,Seed+23,2150.f,230.f,48.f,96.f,1.4f,2.f,4);
            for(int32 I=0;I<5;++I)
                AddMechClick(Mix,Seed+I*17,18+I*I*10,(4550.f-I*485.f)*Pitch,18.f,.87f-.12f*I);
        }else{
            // 1) Initial supersonic crack transient
            AddBlastNoise(Mix,Seed,7600.f,420.f,22.f,58.f,2.6f,0.25f,0);
            // 2) Deep chest-rattling shockwave punch (110 Hz -> 32 Hz)
            AddGesture(Mix,{0,112,32,26,155,1.85f},Pitch,2.4f,.35f,.18f);
            AddGesture(Mix,{4,68,26,48,220,1.25f},Pitch,1.8f,.20f,0.f);
            // 3) Roaring fireball rumble sweeping downward
            AddBlastNoise(Mix,Seed+37,1450.f,135.f,110.f,210.f,2.2f,6.f,4);
            // 4) High-frequency shrapnel/debris crackle bursts
            AddMechClick(Mix,Seed+101,18,3200.f*Pitch,24.f,.85f);
            AddMechClick(Mix,Seed+149,64,2150.f*Pitch,36.f,.55f);
            if(Kind==EBlast::Vortex){
                AddGesture(Mix,{27,96,29,57,212,1.5f},Pitch,1.6f,.25f);
                AddBlastNoise(Mix,Seed+51,980.f,95.f,120.f,270.f,1.9f,16.f,48);
            }
        }
        // Early industrial echo
        const int32 Echo=FramesPerMS*42;
        for(int32 I=Mix.Num()-1;I>=Echo;--I) Mix[I]+=.22f*Mix[I-Echo];
        float Peak=0.001f;
        for(int32 I=0;I<Mix.Num();++I){
            const float Fade=FMath::Min(1.f,FMath::Min(I/(.4f*FramesPerMS),(Mix.Num()-1-I)/(28.f*FramesPerMS)));
            Mix[I]=Fade*tanhf(Mix[I]*1.3f);
            Peak=FMath::Max(Peak,FMath::Abs(Mix[I]));
        }
        const float Scale=26500.f/Peak;
        Clip.PCM.Reserve(Mix.Num());
        for(const float S:Mix) Clip.PCM.Add(int16(FMath::Clamp(FMath::RoundToInt(S*Scale),-31800,31800)));
        if(!Clip.PCM.IsEmpty()){ Clip.PCM[0]=0; Clip.PCM.Last()=0; }
    });
    return Clip.PCM;
}

TConstArrayView<int16> ArenaTimbre::RicochetSamples(uint8 Variant)
{
    struct FRicoClip { std::once_flag Once; TArray<int16> PCM; };
    static FRicoClip Cache[3];
    const int32 V=int32(Variant%3);
    auto& Clip=Cache[V];
    std::call_once(Clip.Once,[&]{
        using namespace Private;
        const int32 LenMS=160;
        TArray<float> Mix;
        Mix.SetNumZeroed(LenMS*FramesPerMS);
        const uint32 Seed=9103u+uint32(V)*1337u;
        const float Pitch=V==0?1.0f:V==1?1.14f:0.89f;
        AddMechClick(Mix,Seed,0,4600.f*Pitch,9.f,1.45f);
        AddGesture(Mix,{0,2650,1840,18,58,.92f},Pitch,1.2f,.32f,.20f);
        AddGesture(Mix,{2,4380,3120,22,42,.56f},Pitch,1.0f,.18f,0.f);
        AddBlastNoise(Mix,Seed+19,6400.f,2200.f,24.f,28.f,.58f,.25f,0);
        float Peak=0.001f;
        for(int32 I=0;I<Mix.Num();++I){
            const float Fade=FMath::Min(1.f,FMath::Min(I/(.35f*FramesPerMS),(Mix.Num()-1-I)/(10.f*FramesPerMS)));
            Mix[I]=Fade*tanhf(Mix[I]*1.2f);
            Peak=FMath::Max(Peak,FMath::Abs(Mix[I]));
        }
        const float Scale=21000.f/Peak;
        Clip.PCM.Reserve(Mix.Num());
        for(const float S:Mix) Clip.PCM.Add(int16(FMath::Clamp(FMath::RoundToInt(S*Scale),-31800,31800)));
        if(!Clip.PCM.IsEmpty()){ Clip.PCM[0]=0; Clip.PCM.Last()=0; }
    });
    return Clip.PCM;
}

TConstArrayView<int16> ArenaTimbre::RailRechargeSamples(uint8 Variant)
{
    struct FChargeClip { std::once_flag Once; TArray<int16> PCM; };
    static FChargeClip Cache[2];
    const int32 V=int32(Variant&1);
    auto& Clip=Cache[V];
    std::call_once(Clip.Once,[&]{
        using namespace Private;
        const int32 LenMS=1250;
        TArray<float> Mix;
        Mix.SetNumZeroed(LenMS*FramesPerMS);
        const float P=V?1.04f:1.f;
        // Rising magnetic capacitor hum from 190 Hz -> 680 Hz across 1.12s.
        const int32 HumEnd=1120*FramesPerMS;
        float Phase=0.f, SubPhase=0.f;
        for(int32 I=0;I<HumEnd;++I){
            const float T=float(I)/float(HumEnd);
            const float Hz=(190.f+490.f*T*T)*P;
            const float Env=FMath::Min(1.f,I/(40.f*FramesPerMS))*(0.18f+0.68f*T)*(T>0.94f?(1.f-T)/0.06f:1.f);
            Mix[I]+=Env*(0.65f*FMath::Sin(Phase)+0.28f*FMath::Sin(2.f*Phase)+0.35f*FMath::Sin(SubPhase));
            Phase+=RadiansPerHz*Hz;
            SubPhase+=RadiansPerHz*Hz*0.5f;
            if(Phase>=UE_TWO_PI) Phase-=UE_TWO_PI;
            if(SubPhase>=UE_TWO_PI) SubPhase-=UE_TWO_PI;
        }
        // Crisp dual-tone capacitor-ready chime at 1080 ms (1320 Hz + 1760 Hz).
        AddGesture(Mix,{1080,1320,1310,60,72,.58f},P,0.f,.12f,0.f);
        AddGesture(Mix,{1105,1760,1748,60,68,.44f},P,0.f,.08f,0.f);
        AddMechClick(Mix,4401u+uint32(V)*97u,1080,3600.f*P,8.f,.36f);
        float Peak=0.001f;
        for(int32 I=0;I<Mix.Num();++I){
            const float Fade=FMath::Min(1.f,FMath::Min(I/(4.f*FramesPerMS),(Mix.Num()-1-I)/(20.f*FramesPerMS)));
            Mix[I]=Fade*tanhf(Mix[I]*1.1f);
            Peak=FMath::Max(Peak,FMath::Abs(Mix[I]));
        }
        const float Scale=16000.f/Peak;
        Clip.PCM.Reserve(Mix.Num());
        for(const float S:Mix) Clip.PCM.Add(int16(FMath::Clamp(FMath::RoundToInt(S*Scale),-31800,31800)));
        if(!Clip.PCM.IsEmpty()){ Clip.PCM[0]=0; Clip.PCM.Last()=0; }
    });
    return Clip.PCM;
}
#endif
