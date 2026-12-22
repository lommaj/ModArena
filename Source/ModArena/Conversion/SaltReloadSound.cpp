#include "SaltRun.h"
#include "../ArenaGear.h"
#include "../ArenaTimbre.h"

namespace SaltReloadSound
{
// Mirror the pull, seating and rack beats of ArenaView::ReloadPose. Advance
// monotonically through a cycle even if the client's server clock adjusts.
static ArenaTimbre::EReload Next(const FSaltAmmo& Ammo,double Now,double& LastStart,uint8& LastBeat)
{
    using ArenaTimbre::EReload;
    if(!Ammo.Reloading()){
        LastStart=-1.;
        LastBeat=0;
        return EReload::Count;
    }
    if(LastStart!=Ammo.ReloadStart){
        LastStart=Ammo.ReloadStart;
        LastBeat=0;
    }
    const float Progress=Ammo.Progress(Now);
    const bool Shell=Ammo.Kit==SaltShop::Fold;
    const uint8 Beat=Shell ? (Progress>=.64f?1:0) :
        Progress>=.785f?3:Progress>=.64f?2:Progress>=.18f?1:0;
    if(Beat<=LastBeat) return EReload::Count;
    LastBeat=Beat;
    // Discard stale events on a delayed packet instead of playing a burst.
    const float At=Shell?.64f:Beat==1?.18f:Beat==2?.64f:.785f;
    if(Progress>=1.f || (Progress-At)*(Ammo.ReloadEnd-Ammo.ReloadStart)>.15) return EReload::Count;
    return Shell?EReload::Shell:Beat==1?EReload::Eject:Beat==2?EReload::Insert:EReload::Bolt;
}
}

void ASaltRunner::UpdateReloadSound(ASaltRunState* State)
{
#if !UE_SERVER
    if(!State) return;
    const auto ReloadCue=SaltReloadSound::Next(Ammo,State->GetServerWorldTimeSeconds(),LastReloadSoundStart,ReloadBeat);
    if(ReloadCue==ArenaTimbre::EReload::Count || bMenu || State->bLobbyOpen || State->Winner>=0 ||
        Health<=0 || State->Flow.Phase!="Live" || State->ReconnectUntil>0 || Ammo.Kit!=Kit) return;
    if(auto* Pool=State->FindComponentByClass<UArenaGearPool>()) Pool->PlayReload(ReloadCue,Volume);
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltReloadSoundTest,"ModArena.Salt.ReloadSound",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSaltReloadSoundTest::RunTest(const FString&)
{
    using ArenaTimbre::EReload;
    for(auto Cue:{EReload::Eject,EReload::Insert,EReload::Bolt,EReload::Shell}){
        const auto PCM=ArenaTimbre::ReloadSamples(Cue);
        if(!TestTrue(TEXT("Short one-shot"),PCM.Num()>1000 && PCM.Num()<ArenaTimbre::SampleRate/5)) return false;
        int32 Peak=0;
        for(const int16 S:PCM) Peak=FMath::Max(Peak,FMath::Abs(int32(S)));
        TestTrue(TEXT("Audible with silent edges"),Peak>1000 && PCM[0]==0 && PCM.Last()==0);
    }
    FSaltAmmo Ammo;
    double Start=-1;
    uint8 Beat=0;
    auto At=[&](double T){
        return SaltReloadSound::Next(Ammo,Ammo.ReloadStart+(Ammo.ReloadEnd-Ammo.ReloadStart)*T,Start,Beat);
    };
    Ammo.Spend(0);
    Ammo.StartReload(1.);
    TestTrue(TEXT("Latch once"),At(.19)==EReload::Eject && At(.20)==EReload::Count);
    TestTrue(TEXT("Insert then bolt"),At(.65)==EReload::Insert && At(.8)==EReload::Bolt);
    Ammo.Equip(SaltShop::Fold);
    Ammo.Loaded=1;
    Ammo.StartReload(4.);
    TestTrue(TEXT("Only shell"),At(.2)==EReload::Count && At(.65)==EReload::Shell && At(.8)==EReload::Count);
    Ammo.Advance(Ammo.ReloadEnd);
    TestTrue(TEXT("Next shell"),At(.65)==EReload::Shell);
    Ammo.Cancel();
    TestTrue(TEXT("No trailing cue"),At(.8)==EReload::Count);
    return true;
}
#endif
