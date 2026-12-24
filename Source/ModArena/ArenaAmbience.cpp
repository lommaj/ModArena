#include "ArenaAmbience.h"

#if !UE_SERVER || WITH_DEV_AUTOMATION_TESTS
namespace ArenaAmbience::Private
{
// Broad air, room modes and fine textures. Width controls the level of
// independent side energy. Depth follows slow, overlapping air currents.
struct FBand { double Hz,Q,Level,Width,Depth; };
struct FSpace
{
    const TCHAR *Layout,*Name;
    uint32 Seed;
    FBand Bands[4];
    double HumHz,HumLevel,OvertoneHz,OvertoneLevel;
};

static constexpr FSpace Spaces[]={
    {TEXT("PumpHouse"),TEXT("Turbine gallery"),1817,
        {{84,3.3,.69,.19,.12},{182,7.6,.42,.36,.14},{410,1.4,.36,.54,.23},{1130,.87,.18,.73,.21}},
        61.25,.48,122.75,.24},
    {TEXT("Spillway"),TEXT("White water"),3911,
        {{98,.86,.62,.41,.16},{253,.81,.68,.58,.18},{748,.82,.44,.75,.26},{1970,.92,.38,.84,.31}},
        0,0,0,0},
    {TEXT("Foundry"),TEXT("Furnace draft"),5297,
        {{66,1.6,.87,.16,.19},{145,1.9,.53,.31,.16},{288,4.8,.28,.47,.14},{695,1.1,.27,.61,.38}},
        93.5,.18,187.125,.09},
    {TEXT("Sunlock"),TEXT("Courtyard breeze"),7129,
        {{131,1.1,.68,.32,.29},{335,2.7,.42,.62,.35},{547,5.3,.14,.52,.38},{1250,.72,.22,.75,.22}},
        0,0,0,0},
    {TEXT("Cableworks"),TEXT("Span in the wind"),8389,
        {{104,1.4,.66,.28,.27},{221,5.8,.33,.45,.39},{443,16,.17,.62,.44},{906,1.2,.24,.83,.36}},
        110.625,.17,332.25,.06},
    {TEXT("Saltworks"),TEXT("Dry louvers"),10037,
        {{154,1.8,.44,.35,.28},{385,1.2,.37,.56,.36},{821,3.1,.16,.72,.41},{1690,.74,.23,.84,.39}},
        0,0,0,0},
    {TEXT("Conduit"),TEXT("Induction vault"),11909,
        {{78,4.8,.49,.17,.08},{157,3.6,.36,.34,.19},{319,7.2,.24,.44,.16},{1225,1.6,.15,.71,.25}},
        78.625,.42,235.625,.16},
    {TEXT("Orbital"),TEXT("Orbital void hum"),13721,
        {{58,5.2,.52,.14,.09},{118,4.1,.34,.28,.15},{244,6.4,.22,.42,.18},{940,1.9,.14,.65,.22}},
        64.5,.38,193.5,.14},
    {TEXT("LongestYard"),TEXT("Void jump-pad drift"),15101,
        {{52,4.6,.58,.22,.16},{132,3.4,.36,.38,.22},{312,5.1,.24,.54,.24},{1080,1.4,.16,.72,.28}},
        58.0,.32,174.0,.11},
    {TEXT("CampingGrounds"),TEXT("Stone atrium echo"),16217,
        {{74,2.8,.64,.26,.18},{168,4.2,.44,.42,.20},{390,3.1,.28,.56,.24},{1140,1.2,.18,.70,.26}},
        0,0,0,0},
    {TEXT("SpaceCTF"),TEXT("Orbital twin-station"),17389,
        {{60,5.0,.54,.18,.12},{126,3.9,.35,.32,.18},{278,6.0,.23,.48,.20},{990,1.7,.15,.68,.24}},
        66.0,.35,198.0,.12},
    {TEXT("Deck16"),TEXT("Acid smelting deck"),18413,
        {{68,1.9,.82,.20,.22},{154,2.4,.52,.34,.18},{340,4.2,.30,.50,.22},{820,1.3,.25,.64,.34}},
        88.0,.24,176.0,.11},
    {TEXT("FacingWorlds"),TEXT("Asteroid wind shear"),19531,
        {{92,1.6,.62,.36,.28},{214,2.8,.42,.54,.30},{510,4.0,.22,.66,.32},{1320,1.1,.20,.78,.28}},
        54.0,.26,162.0,.09},
    {TEXT("Morpheus"),TEXT("High-altitude spire wind"),20611,
        {{112,1.3,.68,.40,.32},{268,2.5,.46,.58,.34},{620,3.8,.26,.70,.36},{1540,.95,.22,.82,.30}},
        0,0,0,0},
    {TEXT("DustII"),TEXT("Desert bazaar breeze"),21737,
        {{148,1.9,.46,.38,.30},{360,1.4,.38,.56,.34},{790,2.8,.18,.70,.38},{1620,.82,.24,.82,.36}},
        0,0,0,0},
    {TEXT("Inferno"),TEXT("Courtyard stone air"),22853,
        {{136,1.7,.48,.34,.28},{330,1.8,.36,.52,.32},{740,3.2,.18,.68,.36},{1480,.90,.22,.78,.32}},
        0,0,0,0},
    {TEXT("Nuke"),TEXT("Reactor containment hum"),23977,
        {{72,4.4,.58,.18,.12},{146,3.8,.38,.32,.18},{310,6.2,.24,.46,.18},{1020,1.6,.16,.68,.24}},
        60.0,.44,180.0,.16},
    {TEXT("Office"),TEXT("Winter HVAC vent"),25111,
        {{96,3.2,.52,.22,.16},{210,4.8,.36,.38,.20},{460,2.6,.22,.52,.24},{1180,1.3,.16,.66,.22}},
        59.5,.28,119.0,.10},
    {TEXT("2Fort"),TEXT("Bridge water culvert"),26209,
        {{108,1.2,.66,.38,.24},{264,1.6,.54,.54,.26},{680,1.8,.34,.70,.28},{1720,.96,.28,.80,.30}},
        0,0,0,0},
    {TEXT("Well"),TEXT("Rail yard canal"),27329,
        {{94,1.5,.64,.34,.22},{228,2.2,.48,.48,.24},{560,2.6,.28,.64,.28},{1420,1.1,.24,.76,.28}},
        74.0,.20,148.0,.08},
    {TEXT("Badlands"),TEXT("Canyon dry gust"),28447,
        {{142,1.5,.56,.42,.32},{344,1.9,.42,.60,.34},{780,3.4,.20,.72,.38},{1580,.88,.24,.84,.34}},
        0,0,0,0},
    {TEXT("Dustbowl"),TEXT("Gorge canyon draft"),29569,
        {{128,1.6,.58,.38,.30},{308,2.1,.44,.56,.32},{710,3.6,.22,.68,.36},{1440,.92,.22,.80,.32}},
        0,0,0,0}
};

static const FSpace* Find(const FString& Layout)
{
    for(const FSpace& Space:Spaces) if(Layout==Space.Layout) return &Space;
    return nullptr;
}

// Each sine completes an integer number of cycles in the loop. The
// second-order recurrence keeps trigonometry out of the per-sample path.
struct FOscillator
{
    double Now,Previous,Factor;
    FOscillator(double Hz,double Phase)
    {
        const double Step=2*UE_DOUBLE_PI*Hz/SampleRate;
        Now=FMath::Sin(Phase);
        Previous=FMath::Sin(Phase-Step);
        Factor=2*FMath::Cos(Step);
    }
    double Next()
    {
        const double Value=Now;
        Now=Factor*Now-Previous;
        Previous=Value;
        return Value;
    }
};

static void AddBand(float* Mix,const FBand& Band,uint32 Seed,int32 Index,bool Side)
{
    const double Angle=2*UE_DOUBLE_PI*Band.Hz/SampleRate;
    const double Alpha=FMath::Sin(Angle)/(2*Band.Q);
    const double Pole=2*FMath::Cos(Angle)/(1+Alpha),Back=(1-Alpha)/(1+Alpha);
    // Normalize the constant-peak bandpass for white input. Narrow
    // resonances can then be mixed independently of their bandwidth.
    const double Feed=FMath::Sqrt(3*Alpha/(1+Alpha))*Band.Level*(Side?Band.Width:1.);
    FOscillator A((Index+1)*.125,Index*1.41+(Side?.62:0.));
    FOscillator B((5-Index)*.125,Index*.89+2.13);
    double X1=0,X2=0,Y1=0,Y2=0;
    uint32 State=Seed;
    // Run the final second through the filter first. Replaying that exact
    // noise at the tail gives the next lap the same filter state at frame 0.
    for(int32 I=-SampleRate;I<Frames;++I){
        if(I==Frames-SampleRate) State=Seed;
        State^=State<<13;
        State^=State>>17;
        State^=State<<5;
        const double X=double(State)/2147483648.-1.;
        const double Y=Feed*(X-X2)+Pole*Y1-Back*Y2;
        X2=X1; X1=X; Y2=Y1; Y1=Y;
        if(I<0) continue;
        const float Air=float(Y*(1+Band.Depth*(.68*A.Next()+.32*B.Next())));
        Mix[2*I]+=Air;
        Mix[2*I+1]+=Side?-Air:Air;
    }
}

static void Finish(float* Mix,int16* Out,int32 Channel)
{
    // Keep the low rumble off the subsonic floor and roll off the hiss.
    // Both filters warm up on the same circular buffer as the resonators.
    double Low=0,Air=0,Body=0,Energy=0;
    for(int32 I=-SampleRate;I<Frames;++I){
        const int32 J=2*(I<0?Frames+I:I)+Channel;
        Low+=.008*(Mix[J]-Low);
        Air+=.46*(Mix[J]-Low-Air);
        Body+=.46*(Air-Body);
        if(I>=0){
            Mix[J]=float(Body);
            Energy+=Body*Body;
        }
    }
    const double Gain=500./FMath::Sqrt(FMath::Max(1.e-10,Energy/Frames));
    for(int32 J=Channel;J<Frames*Channels;J+=Channels){
        double Value=Mix[J]*Gain;
        // Linear to 3.2 times RMS, then a smooth knee for rare excursions.
        const double Excess=FMath::Abs(Value)-1600;
        if(Excess>0) Value=FMath::Sign(Value)*(1600+Excess/FMath::Sqrt(1+Excess*Excess/490000.));
        Out[J]=int16(FMath::RoundToInt(Value));
    }
}
}

const TCHAR* ArenaAmbience::Theme(const FString& Layout)
{
    const auto* Space=Private::Find(Layout);
    return Space?Space->Name:TEXT("");
}

void ArenaAmbience::Generate(const FString& Layout,TArray<int16>& Stereo)
{
    Stereo.Reset();
    const auto* Space=Private::Find(Layout);
    if(!Space) return;
    TArray<float> Mix;
    Mix.SetNumZeroed(Frames*Channels);
    for(int32 I=0;I<4;++I){
        const uint32 Seed=Space->Seed+uint32(I)*0x9e3779b9u;
        Private::AddBand(Mix.GetData(),Space->Bands[I],Seed,I,false);
        Private::AddBand(Mix.GetData(),Space->Bands[I],Seed^0xaab76129u,I,true);
    }
    if(Space->HumLevel>0){
        Private::FOscillator Motor(Space->HumHz,.52),Overtone(Space->OvertoneHz,1.8),Drift(.25,.83);
        for(int32 I=0;I<Frames;++I){
            const float Hum=float((Motor.Next()*Space->HumLevel+Overtone.Next()*Space->OvertoneLevel)*(1+.08*Drift.Next()));
            Mix[2*I]+=Hum;
            Mix[2*I+1]+=Hum;
        }
    }
    Stereo.SetNumUninitialized(Frames*Channels);
    for(int32 Ch=0;Ch<Channels;++Ch) Private::Finish(Mix.GetData(),Stereo.GetData(),Ch);
}
#else
const TCHAR* ArenaAmbience::Theme(const FString&){return TEXT("");}
void ArenaAmbience::Generate(const FString&,TArray<int16>& Stereo){Stereo.Reset();}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAmbienceTest,"ModArena.Audio.Ambience",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaAmbienceTest::RunTest(const FString&)
{
    using namespace ArenaAmbience;
    static_assert(Frames==192000 && Channels==2 && SampleRate==24000);
    const TCHAR* Layouts[]={TEXT("Foundry"),TEXT("PumpHouse"),TEXT("Spillway"),TEXT("Sunlock"),
        TEXT("Cableworks"),TEXT("Saltworks"),TEXT("Conduit")};
    TArray<TArray<int16>> Loops;
    TSet<FString> Names;
    TArray<int16> Replay;
    for(const TCHAR* Layout:Layouts){
        const FString Id(Layout);
        const FString Name=Theme(Id);
        TestTrue(Id+TEXT(" distinct theme"),!Name.IsEmpty() && !Names.Contains(Name));
        Names.Add(Name);
        TArray<int16> PCM;
        Generate(Id,PCM);
        if(!TestEqual(Id+TEXT(" eight stereo seconds"),PCM.Num(),Frames*Channels)) return false;
        Generate(Id,Replay);
        TestTrue(Id+TEXT(" reproducible PCM and no append"),Replay==PCM);
        double Product=0,Power[Channels]={};
        for(int32 Ch=0;Ch<Channels;++Ch){
            const FString Label=Id+(Ch==0?TEXT(" left "):TEXT(" right "));
            constexpr int32 Window=SampleRate/8;
            double Sum=0,DeltaEnergy=0,Block=0,MinBlock=1.e9,MaxBlock=0;
            int32 Peak=0,MaxStep=0;
            int32 Previous=PCM[PCM.Num()-Channels+Ch];
            const int32 Seam=FMath::Abs(PCM[Ch]-Previous);
            for(int32 I=0;I<Frames;++I){
                const int32 J=Channels*I+Ch;
                const int32 Value=PCM[J],Step=Value-Previous;
                Sum+=Value;
                Peak=FMath::Max(Peak,FMath::Abs(Value));
                MaxStep=FMath::Max(MaxStep,FMath::Abs(Step));
                DeltaEnergy+=double(Step)*Step;
                Power[Ch]+=double(Value)*Value;
                if(Ch==0) Product+=double(Value)*PCM[J+1];
                Block+=double(Value)*Value;
                if((I+1)%Window==0){
                    const double Level=FMath::Sqrt(Block/Window);
                    MinBlock=FMath::Min(MinBlock,Level);
                    MaxBlock=FMath::Max(MaxBlock,Level);
                    Block=0;
                }
                Previous=Value;
            }
            const double RMS=FMath::Sqrt(Power[Ch]/Frames),StepRMS=FMath::Sqrt(DeltaEnergy/Frames);
            AddInfo(FString::Printf(TEXT("%sRMS=%.2f peak=%d step=%.2f wrap=%d windows=%.1f..%.1f"),
                *Label,RMS,Peak,StepRMS,Seam,MinBlock,MaxBlock));
            TestTrue(Label+TEXT("mix headroom and DC"),RMS>=490 && RMS<=501 && Peak<=2300 && FMath::Abs(Sum/Frames)<.5);
            TestTrue(Label+TEXT("continuous bed"),MinBlock>275 && MaxBlock<780);
            TestTrue(Label+TEXT("smooth including wrap"),MaxStep<700 && StepRMS<130 && Seam<4*StepRMS);
        }
        const double Correlation=Product/FMath::Sqrt(FMath::Max(1.,Power[0]*Power[1]));
        TestTrue(Id+TEXT("stereo image survives mono"),Correlation>.2 && Correlation<.95);
        for(int32 I=0;I<Loops.Num();++I){
            double Cross=0,Energy=0;
            for(int32 J=0;J<PCM.Num();++J){
                Cross+=double(PCM[J])*Loops[I][J];
                Energy+=double(Loops[I][J])*Loops[I][J];
            }
            TestTrue(Id+TEXT(" distinct from ")+Layouts[I],
                FMath::Abs(Cross)<.25*FMath::Sqrt(Energy*(Power[0]+Power[1])));
        }
        Loops.Add(MoveTemp(PCM));
    }
    Generate(TEXT("Unknown"),Replay);
    TestTrue(TEXT("Unrecognized layout clears the old loop"),Replay.IsEmpty() && !*Theme(TEXT("Unknown")));
    return !HasAnyErrors();
}
#endif
