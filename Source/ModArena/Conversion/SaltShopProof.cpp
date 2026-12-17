#include "SaltRun.h"
#if WITH_EDITOR
#include "SaltShopLayout.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Offscreen clients have no OS cursor. Supply its viewport position only.
// Buttons, axes and keys use PlayerInput. Orders follow the normal shop RPC.
void ASaltRunner::CheckShopPointer(ASaltRunState& State,APlayerController& PC,float Dt)
{
    static int32 Step=0;
    static float Age=0,Wait=0;
    static FRotator Start;
    static FKey Tapped;
    static const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("SaltShopCapture"));
    if(Step<0) return;
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("SHOP_INPUT failed step=%d phase=%s credits=%d kit=%d armor=%d hover=%d cursor=%d notice=%s reason=%s"),
            Step,*State.Flow.Phase.ToString(),Credits,Kit,Armor,HoveredCard,int32(PC.bShowMouseCursor),*ShopNotice,Why);
        Step=-1;
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>27 || State.GetNetMode()!=NM_Standalone || !State.bFromLobby) return Fail(TEXT("timeout or wrong mode"));
    const auto Device=FInputDeviceId::CreateFromInternalId(0);
    auto Key=[&](FKey K,bool Press){
        PC.InputKey(FInputKeyEventArgs(nullptr,Device,K,Press?IE_Pressed:IE_Released,
            Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Tapped.IsValid()){Key(Tapped,false); Tapped=FKey();}
    if((Wait-=Dt)>0) return;
    if(!Scorecard()) return;
    // Front=Match adds its own 3 s warmup before the mode lifecycle starts.
    // Wait for both teams, the real Buy transition and settled local focus.
    if(!Step && (State.Warmup>0 || State.Flow.Phase!="Buy" || State.Elapsed<.5f)){
        if(Age>7.f) return Fail(TEXT("Buy never started"));
        return;
    }
    int32 W=0,H=0;
    PC.GetViewportSize(W,H);
    if(!Capture && (W<=0 || H<=0)){W=1440;H=810;}
    if(W<=0 || H<=0) return Fail(TEXT("viewport"));
    const SaltShop::FLayout Layout(W,H,SettingsTimer>0,bListingMissing || !State.Notice.IsEmpty());
    auto Hover=[&](int32 Card){
        TestShopPointer=Layout.Corner(Card)+FVector2D(100,44)*Layout.Scale;
    };
    auto Tap=[&](FKey K){Key(K,true);Tapped=K;};
    auto Click=[&](int32 Card){Hover(Card);Tap(EKeys::LeftMouseButton);};
    const bool Attack=Scorecard()->Team==State.Attacking;
    if(Step<16 && State.Flow.Phase!="Buy") return Fail(TEXT("early close"));
    if(Step && Step<16 && !PC.GetControlRotation().Equals(Start,.01)) return Fail(TEXT("shop moved aim"));
    if(Step<19 && (LastAccepted>=0 || Flash>0)) return Fail(TEXT("shop click became a live action"));
    auto Shot=[](const TCHAR* Name){
        if(Capture) FScreenshotRequest::RequestScreenshot(
            FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Name),false,false);
    };
    if(Capture && FScreenshotRequest::IsScreenshotRequested()) return;
    switch(Step){
    case 0:{
        if(!bShopCursor || !PC.bShowMouseCursor || Credits!=4 || Kit || Armor) return Fail(TEXT("fresh Buy focus"));
        if(Capture && !TestShopPointer.IsSet()){
            Hover(1); Wait=.1f; return;
        }
        if(Capture && TestShopPointer.IsSet() && HoveredCard==1){
            Shot(TEXT("Shop.png"));
            TestShopPointer=FVector2D(-1,-1);
            Wait=.1f; return;
        }
        Start=PC.GetControlRotation();
        FString Message;
        if(!Bindings.Assign(EKeys::Five,EKeys::F,Message) || SlotHint(4)!=TEXT("F")) return Fail(TEXT("rebind"));
        PC.InputKey(FInputKeyEventArgs(nullptr,Device,EKeys::MouseX,24.f,Dt,1,FPlatformTime::Cycles64()));
        Tap(EKeys::Five); break;}
    case 1:
        if(Kit || Credits!=4) return Fail(TEXT("retired key"));
        Tap(EKeys::F); break;
    case 2:
        if(Kit!=3 || Credits!=3) return Fail(TEXT("bound key"));
        Bindings=FArenaBindings();
        TestShopPointer=Layout.Corner(0)+FVector2D(204,44)*Layout.Scale;
        Tap(EKeys::LeftMouseButton); break;
    case 3:
        if(HoveredCard!=INDEX_NONE || Kit!=3 || Credits!=3) return Fail(TEXT("gutter purchase"));
        Key(EKeys::Tab,true); break;
    case 4:
        if(!PC.IsInputKeyDown(EKeys::Tab)) return Fail(TEXT("standings"));
        Click(1); break;
    case 5:
        if(Kit!=3 || Credits!=3 || HoveredCard!=INDEX_NONE) return Fail(TEXT("standings click"));
        Key(EKeys::Tab,false);
        Tap(EKeys::Escape); break;
    case 6:
        if(!bMenu || bShopCursor || !PC.bShowMouseCursor) return Fail(TEXT("menu ownership"));
        Tap(EKeys::Escape); break;
    case 7:
        if(bMenu || !bShopCursor || !PC.bShowMouseCursor) return Fail(TEXT("resume focus"));
        UE_LOG(LogTemp,Display,TEXT("SHOP_INPUT rebind=F gap=clean standings=clean pause=restored"));
        Click(Attack?7:9); break;
    case 8:
        if(Kit!=3 || Credits!=3 || ShopNotice!=(Attack?TEXT("Defenders only"):TEXT("Attackers only")))
            return Fail(TEXT("role lock"));
        UE_LOG(LogTemp,Display,TEXT("SHOP_INPUT denied=%s"),*ShopNotice);
        Hover(1); Key(EKeys::LeftMouseButton,true); Tap(EKeys::Three); break;
    case 9:
        if(Kit!=1 || Credits!=2 || !ShopNotice.IsEmpty()) return Fail(TEXT("simultaneous input"));
        Hover(2); break;
    case 10:
        if(HoveredCard!=2 || Kit!=1 || Credits!=2 || !PC.IsInputKeyDown(EKeys::LeftMouseButton))
            return Fail(TEXT("drag purchase"));
        Key(EKeys::LeftMouseButton,false); break;
    case 11:{
        FString Error;
        if(!Bindings.Assign(EKeys::Tab,EKeys::LeftMouseButton,Error)) return Fail(TEXT("scoreboard binding"));
        Click(3); break;
    }
    case 12:
        if(Kit!=1 || Credits || Armor!=25) return Fail(TEXT("armor"));
        Bindings=FArenaBindings();
        Shot(TEXT("Confirmed.png"));
        Click(3); break;
    case 13:
        if(ShopNotice!=TEXT("Armor already equipped") || Credits || Armor!=25) return Fail(TEXT("duplicate"));
        UE_LOG(LogTemp,Display,TEXT("SHOP_INPUT denied=%s"),*ShopNotice);
        Tap(EKeys::F8); break;
    case 14:
        if(SettingsTimer<=0) return Fail(TEXT("settings"));
        Click(2); break;
    case 15:
        if(Kit!=1 || Credits || Armor!=25 || ShopNotice!=TEXT("Not enough credits") || HoveredCard!=2)
            return Fail(TEXT("insufficient credits"));
        UE_LOG(LogTemp,Display,TEXT("SHOP_INPUT denied=%s width=%d height=%d columns=%d"),*ShopNotice,W,H,Layout.Columns);
        Shot(TEXT("Buy.png"));
        break;
    case 16:
        if(State.Flow.Phase!="Buy") return Fail(TEXT("missed countdown"));
        if(State.PhaseSecondsLeft()>1 || (Capture && FScreenshotRequest::IsScreenshotRequested())) return;
        Hover(1); Key(EKeys::LeftMouseButton,true); break;
    case 17:
        if(State.Flow.Phase=="Buy") return;
        if(State.Flow.Phase!="Live" || ShopNotice!=TEXT("Already equipped")) return Fail(TEXT("held final click"));
        break;
    case 18:
        if(!PC.IsInputKeyDown(EKeys::LeftMouseButton) || !bWaitForShopRelease || PC.bShowMouseCursor || bShopCursor ||
           Kit!=1 || Armor!=25 || Credits) return Fail(TEXT("live click guard"));
        UE_LOG(LogTemp,Display,TEXT("SHOP_INPUT held=blocked cursor=hidden kit=1 credits=0 armor=25"));
        Key(EKeys::LeftMouseButton,false); break;
    case 19:
        if(LastAccepted>=0 || bWaitForShopRelease) return Fail(TEXT("release"));
        Tap(EKeys::LeftMouseButton); break;
    case 20:
        if(LastAccepted<0 || State.Flow.Phase!="Live" || PC.bShowMouseCursor) return Fail(TEXT("new primary"));
        UE_LOG(LogTemp,Display,TEXT("SHOP_INPUT passed owner=%d fresh=wave time=%.3f"),Scorecard()->GetPlayerId(),State.Elapsed);
        Step=-1; FPlatformMisc::RequestExit(false); return;
    }
    ++Step;
    Wait=.17f;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltShopLayoutTest,"ModArena.Salt.ShopLayout",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltShopLayoutTest::RunTest(const FString&)
{
    for(const FIntPoint Size:{FIntPoint(720,1280),FIntPoint(1024,768),FIntPoint(1280,720),
        FIntPoint(1920,1080),FIntPoint(3840,2160),FIntPoint(3440,1440)}){
        for(int32 Flags=0;Flags<4;++Flags){
            const SaltShop::FLayout L(Size.X,Size.Y,Flags&1,Flags&2);
            const float Base=FMath::Min(Size.X/1440.f,Size.Y/810.f);
            const float Bottom=L.Top+(L.Below()+32)*L.Scale;
            TestTrue(TEXT("Shop and feedback between header and return vote"),L.Origin>0 &&
                L.Top>=(Flags&2?ArenaLiveLayout::NoticeTop(Flags&1)+ArenaLiveLayout::NoticeHeight:Flags&1?154.f:80.f)*Base &&
                Bottom<Size.Y-216*Base);
            for(int32 I=0;I<10;++I){
                const auto A=L.Corner(I);
                TestTrue(TEXT("Inside corners and key label map to one card"),L.Hit(A+FVector2D(1,1))==I &&
                    L.Hit(A+FVector2D(198,86)*L.Scale)==I && L.Hit(A+FVector2D(18,21)*L.Scale)==I);
                TestTrue(TEXT("Gutters don't activate"),L.Hit(A+FVector2D(204,44)*L.Scale)==INDEX_NONE &&
                    L.Hit(A+FVector2D(100,91)*L.Scale)==INDEX_NONE);
            }
        }
    }
    return !HasAnyErrors();
}
#endif
#endif
