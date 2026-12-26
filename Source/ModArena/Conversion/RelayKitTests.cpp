#include "RelayMode.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../ArenaCatalog.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayKitTest,"ModArena.Fortress.Loadouts",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRelayKitTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    auto* S=World->SpawnActor<ARelayState>();
    auto* P=World->SpawnActor<ARelayRunner>();
    if(!S || !P) return false;
    World->SetGameState(S);
    S->GameModeClass=ARelayMode::StaticClass();
    S->Ready=S->bFromLobby=true;
    S->Warmup=0;
    S->Winner=-1;
    S->bLobbyOpen=false;
    S->Playlist=TEXT("CTF");
    S->Layout=TEXT("2Fort");
    World->TimeSeconds=5.;
    constexpr int32 Clips[]={36,6,32,4,6,100,80,12,16};
    constexpr int32 Life[]={100,100,100,125,90,150,115,95,100};
    constexpr int32 Plates[]={0,35,15,55,10,100,40,10,25};
    for(uint8 I=0;I<Relay::Count;++I){
        P->RelayRole=I;
        P->RelayWeaponSlot=0;
        P->ResetKit();
        const FString Key=FString::Printf(TEXT("kit %d "),int32(I));
        TestTrue(Key+TEXT("spawn"),P->Health==Life[I] && P->RelayArmor==Plates[I] && P->Magazine==Clips[I]);
        const int32 Block=FMath::Min(Plates[I],20);
        TestTrue(Key+TEXT("armor budget"),P->AbsorbArmor(40)==40-Block && P->RelayArmor==Plates[I]-Block);
        if(I==Relay::Weaver){
            P->ServerHandling(true,false);
            TestFalse(TEXT("no instant rotary shot"),P->SpendRound(false));
            World->TimeSeconds+=.5;
            TestTrue(TEXT("heavy braced"),P->SpinFraction()==1.f && P->MovementScale()<.5f);
        }
        if(I==Relay::Kite){
            P->ServerHandling(false,true);
            const int32 Base=P->RifleDamage(false);
            World->TimeSeconds+=.65;
            const int32 Partial=P->RifleDamage(false);
            World->TimeSeconds+=1.;
            TestTrue(TEXT("smooth optical charge"),Base==62 && Partial>Base && Partial<110 &&
                P->RifleDamage(false)==110 && P->RifleDamage(true)==210);
        }
        const int32 Initial=P->Reserve;
        for(int32 J=0;J<Clips[I];++J) TestTrue(Key+TEXT("accept funded shot"),P->SpendRound(false));
        TestFalse(Key+TEXT("empty magazine"),P->SpendRound(false));
        TestTrue(Key+TEXT("timed reload"),P->ReloadEnd>S->GetServerWorldTimeSeconds() && P->Loaded()==0);
        TestFalse(Key+TEXT("cannot shoot during load"),P->SpendRound(true));
        World->TimeSeconds+=3.;
        P->UpdateKit(.01f);
        TestTrue(Key+TEXT("conservation"),P->Magazine==Clips[I] && P->Reserve==Initial-Clips[I] && !P->ReloadEnd);
        P->Magazine=0;
        P->Reserve=0;
        TestFalse(Key+TEXT("dry"),P->SpendRound(false));
        P->RefillKit(false);
        TestTrue(Key+TEXT("dispenser"),P->Reserve==Clips[I] && P->ReloadEnd>0);
        if(P->HasSecondaryWeapon()){
            P->ServerSelectWeaponSlot(1);
            TestTrue(Key+TEXT("switch cancels reload"),P->RelayWeaponSlot && !P->ReloadEnd && P->Magazine==0);
            const int32 Before=P->Backup;
            TestTrue(Key+TEXT("independent backup"),P->SpendRound(false) && P->Backup==FMath::Max(0,Before-1));
            if(I==Relay::Mender){
                TestEqual(TEXT("injector kit"),ArenaCatalog::Kit(P),int32(Relay::Count+4));
                const auto& Tool=ArenaCatalog::View(S,0,ArenaCatalog::Kit(P));
                TestEqual(TEXT("Injector HUD name"),Tool.Name().ToString(),FString(TEXT("INJECTOR")));
                TestNotEqual(TEXT("Distinct primary and tool names"),Tool.Name().ToString(),
                    ArenaCatalog::View(S,0,Relay::Mender).Name().ToString());
            }
        }
    }
    return !HasAnyErrors();
}
#endif
