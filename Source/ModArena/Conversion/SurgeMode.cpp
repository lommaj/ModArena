#include "SurgeMode.h"
#include "SurgeRing.h"
#include "../Skyline.h"
#include "UI/ArenaUIStyle.h"
#include "../ArenaReticle.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

namespace Surge
{
    const FLinearColor Lime(.49f,1.f,.105f), Violet(.54f,.18f,1.f);
    bool Charged(const AArenaRunner* Player)
    {
        return Player && Multiplier(Player->GetActorLocation())==3;
    }
}

ASurgeMode::ASurgeMode()
{
    GameStateClass=ASurgeState::StaticClass();
    RunnerClass=ASurgeRunner::StaticClass();
    HUDClass=ASurgeHUD::StaticClass();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurgeConduitCue,"ModArena.Gear.SurgeConduitCue",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSurgeConduitCue::RunTest(const FString&)
{
    for(double Z:{0.,610.,-30.}){
        TestEqual(TEXT("Inside ring"),Surge::Multiplier({0.,0.,Z}),3);
        TestEqual(TEXT("Edge inclusive"),Surge::Multiplier({0.,-405.,Z}),3);
        TestEqual(TEXT("Outside ring"),Surge::Multiplier({405.01,0.,Z}),1);
        TestEqual(TEXT("Diagonal outside"),Surge::Multiplier({300.,300.,Z}),1);
    }
    return true;
}
#endif

int32 ASurgeMode::PointsForFrag(AArenaRunner* Player) const
{
    return Surge::Charged(Player)?3:1;
}

ASurgeRunner::ASurgeRunner(const FObjectInitializer& Init) : Super(Init)
{
    JumpMaxCount=2;
}


void ASurgeState::BuildGeometry()
{
    Layout=TEXT("Conduit");
    const FLinearColor Coal(.028f,.032f,.052f), Slate(.10f,.125f,.17f), Ice(.74f,.84f,1.f);
    Spawn={-1190,0,92};
    Panel({0,0,-25},{3300,2760,50},Coal);
    Panel({0,0,850},{3400,2880,80},Coal);
    for (int X=-5; X<=5; ++X)
        for (int Y=-4; Y<=4; ++Y)
            Panel({X*288.,Y*288.,-4.9},{286,286,10},(X+Y)%2?Slate:FLinearColor(.085f,.094f,.14f),0,false);
    for (double S : {-1.,1.})
    {
        Panel({S*1640,0,400},{100,2800,900},Coal);
        Panel({0,S*1370,400},{3400,100,900},Coal);
        Panel({0,S*1130,240},{1820,345,50},Slate);
        Panel({0,S*954,249},{1810,9,11},Surge::Violet,6,false);
        for (int J=-5;J<=5;J++)
        {
            const double A=J*266.;
            Panel({A,1290*S,431},{255,62,750},Slate);
            Panel({A,1253*S,508},{218,6,8},Surge::Violet,4,false);
            Panel({1565*S,A*.86,400},{60,218,775},Slate);
            Panel({1530*S,A*.86,350},{8,11,490},J%2?Surge::Violet:Ice,4,false);
            Panel({A,654*S,776},{34,1297,65},Coal,0,false);
            Panel({A,650*S,737},{15,995,11},Ice,3.5f,false);
        }
        for (double D : {-1.,1.})
        {
            Panel({785*D,750*S,141},{165,200,282},Slate);
            Panel({785*D,750*S,245},{172,209,17},Surge::Violet,4,false);
            Panel({785*D,750*S,255},{188,213,7},Coal,0,false);
            auto* Light=NewObject<UPointLightComponent>(this);
            Light->SetWorldLocation({740*D,620*S,600});
            Light->SetLightColor(Ice);
            Light->SetIntensity(37500.f);
            Light->SetAttenuationRadius(1600.f);
            Light->SetSourceRadius(80);
            Light->SetCastShadows(D>0);
            Light->RegisterComponent();
        }
        Pads.Add({0,S*755,0});
        Skyline::LaunchPad(*this,Pads.Last(),{0,S*1500.,0},115.f,Ice);
    }
    for (int I=0;I<48;++I)
    {
        double Angle=I*2*PI/48;
        FVector Axis(FMath::Cos(Angle),FMath::Sin(Angle),0);
        auto Arc=[&](double Distance,double Z,FVector Size,FLinearColor Tint,float Glow){
            Panel(Axis*Distance+FVector(0,0,Z),Size,Tint,Glow,false)->SetWorldRotation(FRotator(0,Angle*180/PI,0));
        };
        Arc(Surge::Radius,1,{17,52,1},Surge::Lime,4);
        Arc(Surge::Radius-29,1,{19,4,1},Ice,2);
        Arc(Surge::Radius,640,{54,55,92},Slate,0);
        Arc(Surge::Radius,589,{44,52,10},Surge::Lime,6);
        if (I%4==0) Arc(Surge::Radius,747,{25,22,125},Coal,0);
    }
    BuildHealthItem();
    AddOpponent({-380,0,0});
    AddOpponent({150,-519,0});
    AddOpponent({290,495,0});
    AddOpponent({1190,0,0});
    UE_LOG(LogTemp,Display,TEXT("SURGE Conduit built with %d opponents"),Opponents.Num());
}

void ASurgeHUD::DrawHUD()
{
    const auto* State=GetWorld()->GetGameState<ASurgeState>();
    const auto* Player=Cast<ASurgeRunner>(GetOwningPawn());
    if (!Canvas || !State || !Player) return;
    if(State->bFromLobby && (State->bLobbyOpen || Player->bMenu || State->Winner>=0 ||
       (PlayerOwner && PlayerOwner->IsInputKeyDown(Player->Bindings.Key(EKeys::Tab))))){Super::DrawHUD();return;}
    if(Player->Health<=0 && State->Playlist==TEXT("DM") && State->Winner<0){Super::DrawHUD();return;}
    if(Player->bCleanView) return;
    if (Player->bMenu || Player->SettingsTimer>0) { Super::DrawHUD(); return; }
    AHUD::DrawHUD();
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    if (Player->Hurt>0) DrawRect({1,.04f,.02f,Player->Hurt*.43f},0,0,W,H);
    DrawReturnVote(Player,State);
    DrawMatchInfo(Player,State);
    DrawSharedCombatOverlays(const_cast<ASurgeRunner*>(Player),State);
    const bool High=Player->bContrast;
    const FLinearColor Ink=High?FLinearColor::Black:FLinearColor(.008f,.009f,.025f,.88f), White=FLinearColor::White;
    const bool Charged=Surge::Charged(Player);
    const FLinearColor Accent=High?FLinearColor::Yellow:Charged?Surge::Lime:FLinearColor(.76f,.57f,1.f);
    auto Label=[&](const FString& Text,float X,float Y,float Scale,FLinearColor Color){
        float Width,Height;
        GetTextSize(Text,Width,Height,FArenaUIStyle::CanvasFont(),Scale*S);
        DrawText(Text,Color,X-Width*.5f,Y-Height*.5f,FArenaUIStyle::CanvasFont(),Scale*S);
    };
    const auto* Card=Player->Scorecard();
    const int32 Points=Card?Card->Frags:0;
    DrawRect(Ink,24*S,24*S,318*S,68*S);
    DrawRect(Accent,24*S,24*S,5*S,68*S);
    Label(TEXT("SURGE    /    CONDUIT"),184*S,58*S,1.66f,White);
    DrawRect(Ink,W-347*S,24*S,323*S,68*S);
    Label(FString::Printf(TEXT("%02d   /   %02d    POINTS"),Points,State->Rules.Goal),W-185*S,58*S,1.7f,White);
    DrawRect(Ink,W*.5f-316*S,H-108*S,632*S,77*S);
    Label(Charged?TEXT("3x    CHARGED     /     HOLD THE LIME RING"):TEXT("1x    ENTER THE LIME RING FOR TRIPLE POINTS"),W*.5f,H-83*S,1.41f,Accent);
    Label(FString::Printf(TEXT("HP %d      %s      R   RESTART      F4   EXIT MODE"),Player->Health,*(Player->Bindings.Hint(EKeys::SpaceBar)+(Player->JumpMaxCount==2?TEXT(" x2   AIR JUMP"):TEXT("   JUMP")))),W*.5f,H-51*S,1.04f,White);
    if (State->Warmup>0 || State->Winner>=0 || Player->Health<=0)
    {
        DrawRect(Ink,0,H*.5f-48*S,W,96*S);
        const FString Banner=State->Winner>=0?TEXT("ROUND COMPLETE    /    R   REPLAY"):Player->Health<=0?TEXT("RECHARGING"):TEXT("SURGE    /    CONTROL THE CENTER");
        Label(Banner,W*.5f,H*.5f,2.15f,Accent);
    }
    else
    {
        const FLinearColor Dot=Player->Confirm>0?Surge::Lime:White;
        for (float Sign : {-1.f,1.f})
        {
            if(High){
                DrawLine(W*.5f+Sign*4*S,H*.5f,W*.5f+Sign*14*S,H*.5f,Ink,4*S);
                DrawLine(W*.5f,H*.5f+Sign*4*S,W*.5f,H*.5f+Sign*14*S,Ink,4*S);
            }
            DrawLine(W*.5f+Sign*5*S,H*.5f,W*.5f+Sign*13*S,H*.5f,Dot,2*S);
            DrawLine(W*.5f,H*.5f+Sign*5*S,W*.5f,H*.5f+Sign*13*S,Dot,2*S);
        }
        if(High) DrawRect(Ink,W*.5f-5*S,H*.5f-5*S,10*S,10*S);
        const float Radius=(High?3:1)*S;
        DrawRect(Accent,W*.5f-Radius,H*.5f-Radius,2*Radius,2*Radius);
        if(Player->Confirm>0 || Player->HitMarkerTime>0.f){
            ArenaReticle::Draw(*this,W*.5f,H*.5f,S,High,Player->bContrastReticle,Player->Flash,true,Player->HitMarkerTier);
        }
    }
}
void ASurgeMode::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!FParse::Param(FCommandLine::Get(),TEXT("SurgeTest")) || GetNetMode()!=NM_Standalone) return;
    // The test persists one flag across actual map travel, not any match data.
    static bool RestartRequested=false;
    TestClock+=Dt;
    auto Fail=[](const TCHAR* Message){
        UE_LOG(LogTemp,Error,TEXT("SURGE test failed %s"),Message);
        FPlatformMisc::RequestExit(false);
    };
    if (TestClock>12) { Fail(TEXT("travel timeout")); return; }
    if (!Match || Match->Warmup>0.f || Players.IsEmpty() || TestClock<.35f) return;
    auto* Hero=Cast<ASurgeRunner>(Players[0].Get());
    auto* PC=Hero?Cast<APlayerController>(Hero->GetController()):nullptr;
    if (!PC || !Hero->Scorecard() || !Cast<ASurgeState>(Match.Get()) || !Cast<ASurgeHUD>(PC->GetHUD())
        || Bots.Num()!=4 || Match->Rules.Title!=TEXT("SURGE") || Match->Rules.Goal!=16 || Hero->JumpMaxCount!=2)
    {
        Fail(TEXT("mode, profile, level, pawn or HUD mismatch")); return;
    }
    if (TestStep!=0) return;
    ++TestStep;
    if (RestartRequested)
    {
        if (Hero->Scorecard()->Frags!=0 || Match->Winner>=0) { Fail(TEXT("round not reset")); return; }
        UE_LOG(LogTemp,Display,TEXT("SURGE test complete map=Conduit pawn=SurgeRunner hud=SurgeHUD points=1+3 restart=pass"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    Award(Hero);
    if (Hero->Scorecard()->Frags!=1) { Fail(TEXT("outer score")); return; }
    Hero->SetActorLocation(FVector(0,0,94));
    Award(Hero);
    if (Hero->Scorecard()->Frags!=4) { Fail(TEXT("inner score")); return; }
    for (int32 I=0; I<4; ++I) Award(Hero);
    if (Match->Winner<0 || Hero->Scorecard()->Frags!=16) { Fail(TEXT("winner")); return; }
    RestartRequested=true;
    PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::R,IE_Pressed,1.f,false,FPlatformTime::Cycles64()));
}
