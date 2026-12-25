#include "RelayMenu.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

// Only the mouse sample is synthetic. Buttons traverse PlayerController input,
// the live conversion hook, role/support requests and normal authority checks.
void ARelayRunner::CheckRelayMenu(APlayerController* PC,const AArenaState& State)
{
    if(GetNetMode()!=NM_Standalone || !State.bFromLobby || !State.Ready || State.bLobbyOpen ||
       State.Warmup>0 || !Scorecard() || State.Elapsed<.1f || State.Winner>=0) return;
    static const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/RelayMenu"));
    static const FString Out=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    if(!FPaths::IsUnderDirectory(Out,Root) ||
       !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::GeneratedConfigDir()),Out)) return;
    static const bool Render=FParse::Param(FCommandLine::Get(),TEXT("RelayMenuRender"));
    static int32 Step=0,Frames=0;
    static float Deadline=0,Accepted=0;
    static FKey Held;
    if(Step<0 || FScreenshotRequest::IsScreenshotRequested()) return;
    auto Input=[PC](FKey Key,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    ++Frames;
    if(Step==20 && Frames<=6){
        // Hold the click before, during and after Tab dismisses the chooser.
        if(Frames==2) Input(EKeys::Tab,true);
        if(Frames==4 || Frames==6){
            const bool Board=Frames==4;
            if(bRoleMenu || bFrontFocus || !bRoleRelease || !PC->IsInputKeyDown(EKeys::LeftMouseButton) ||
               PC->IsInputKeyDown(EKeys::Tab)!=Board || LastAccepted!=Accepted || Flash>0){
                UE_LOG(LogTemp,Error,TEXT("RELAY_MENU failed held click board=%d"),int(Board));
                Step=-1;
                FPlatformMisc::RequestExit(false);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("RELAY_MENU held click board=%d blocked=1"),int(Board));
            if(Board) Input(EKeys::Tab,false);
        }
        return;
    }
    if(Frames<3) return;
    if(Held.IsValid()){
        Input(Held,false);
        Held=FKey();
        return;
    }
    if(Frames<6) return;
    if(!Step){
        Accepted=LastAccepted;
        ProofViewport=Render?FIntPoint(1440,810):State.Layout=="Sunlock"?FIntPoint(1024,768):FIntPoint(3440,1440);
    }
    struct FStep { const TCHAR* Name; int32 Role; bool Open; FKey Next; int32 Click=INDEX_NONE; };
    static const FStep Steps[]={
        {TEXT("Spawn"),0,false,EKeys::MiddleMouseButton},
        {TEXT("Courier"),0,true,EKeys::LeftMouseButton,1},
        {TEXT("Warden"),1,true,EKeys::LeftMouseButton,2},
        {TEXT("Mender"),2,true,EKeys::LeftMouseButton,RelayMenu::Support},
        {TEXT("Full"),2,true,EKeys::LeftMouseButton,3},
        {TEXT("Anchor"),3,true,EKeys::LeftMouseButton,4},
        {TEXT("Kite"),4,true,EKeys::LeftMouseButton,5},
        {TEXT("Weaver"),5,true,EKeys::LeftMouseButton,RelayMenu::Support},
        {TEXT("Shield"),5,true,EKeys::LeftMouseButton,RelayMenu::Support},
        {TEXT("Cooldown"),5,true,EKeys::LeftMouseButton,0},
        {TEXT("Shared"),0,true,EKeys::LeftMouseButton,99},
        {TEXT("Miss"),0,true,EKeys::LeftMouseButton,RelayMenu::Close},
        {TEXT("Closed"),0,false,EKeys::C},
        {TEXT("Contrast"),0,true,EKeys::Escape},
        {TEXT("Escape"),0,false,EKeys::C},
        {TEXT("Keyboard"),0,true,EKeys::Two},
        {TEXT("Bound"),1,true,EKeys::RightMouseButton},
        {TEXT("Right"),1,false,EKeys::MiddleMouseButton},
        {TEXT("Rebound"),1,false,EKeys::C},
        {TEXT("Fallback"),1,true,EKeys::LeftMouseButton,99},
        {TEXT("Standings"),1,false,FKey()}
    };
    const auto& Phase=Steps[Step];
    const bool Full=Step==4,Protected=Step==8 || Step==9;
    if(Step==8 && !Deadline) Deadline=ReadyAt;
    const bool Good=bRoleMenu==Phase.Open && bool(PC->bShowMouseCursor)==Phase.Open &&
        bFrontFocus==Phase.Open && !bMenu && !bRoleRelease && !WaitingForRole() &&
        RelayRole==Phase.Role && LastAccepted==Accepted && Flash<=0 && Health==MaxHP() &&
        (!Full || (DeniedReason==Relay::TeamFull && DeniedUntil>GetWorld()->GetTimeSeconds())) &&
        (Step<8?SupportReady():(!SupportReady() && ReadyAt==Deadline)) &&
        (Protected?(Barrier==12 && BarrierUntil>State.Elapsed):Barrier==0) &&
        (Step!=11 || RoleHover==INDEX_NONE) && (Step<18 || !MiddleOpensRoles());
    if(!Good){
        if(Frames<18) return;
        UE_LOG(LogTemp,Error,TEXT("RELAY_MENU failed phase=%s role=%d open=%d cursor=%d focus=%d denied=%d barrier=%d deadline=%.2f fired=%d"),
            Phase.Name,int(RelayRole),int(bRoleMenu),int(PC->bShowMouseCursor),int(bFrontFocus),
            int(DeniedReason),int(Barrier),ReadyAt,int(LastAccepted!=Accepted || Flash>0));
        Step=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("RELAY_MENU phase=%s role=%d open=%d ready=%d barrier=%d"),Phase.Name,
        int(RelayRole),int(bRoleMenu),int(SupportReady()),int(Barrier));
    if(Render && (Step==1 || Step==4 || Step==7 || Step==8 || Step==10 || Step==13)){
        FScreenshotRequest::RequestScreenshot(Out/FString::Printf(TEXT("%02d-%s.png"),Step,Phase.Name),false,false);
    }
    if(Step==12) bContrast=true;
    if(Step==17){
        FString Notice;
        Bindings.Assign(EKeys::E,EKeys::MiddleMouseButton,Notice);
    }
    // Use independently specified target centers and an inter-row gap.
    float U=720,V=284.5f;
    if(Phase.Click==RelayMenu::Close){U=956; V=201;}
    else if(Phase.Click==RelayMenu::Support) V=618;
    else if(Phase.Click>=0 && Phase.Click<Relay::Count) V=266.5f+36.f*Phase.Click;
    const float Scale=FMath::Min(ProofViewport.X/1440.f,ProofViewport.Y/810.f);
    ProofPointer=FVector2D(ProofViewport.X*.5f+(U-720)*Scale,ProofViewport.Y*.5f+(V-405)*Scale);
    Held=Phase.Next;
    if(Held.IsValid()) Input(Held,true);
    Frames=0;
    if(++Step==UE_ARRAY_COUNT(Steps)){
        UE_LOG(LogTemp,Display,TEXT("RELAY_MENU passed map=%s size=%dx%d"),*State.Layout,ProofViewport.X,ProofViewport.Y);
        Step=-1;
        FPlatformMisc::RequestExit(false);
    }
}
#endif
