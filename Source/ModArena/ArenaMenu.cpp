#include "ArenaMode.h"
#include "UI/ArenaUIStyle.h"
#include "UI/ArenaBuildLabel.h"
#include "ArenaReflex.h"
#include "ArenaInstance.h"
#include "Engine/Engine.h"
#include "InputKeyEventArgs.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/IConsoleManager.h"

namespace {
const TCHAR* Maps[]={TEXT("PumpHouse"),TEXT("Spillway"),TEXT("Foundry"),TEXT("Sunlock"),TEXT("Cableworks"),TEXT("Orbital"),
    TEXT("LongestYard"),TEXT("CampingGrounds"),TEXT("SpaceCTF"),TEXT("Deck16"),TEXT("FacingWorlds"),TEXT("Morpheus")};
const TCHAR* Profiles[]={TEXT("Foundry"),TEXT("Orbit"),TEXT("Surge")};
const TCHAR* ArenaMenuSettings=TEXT("ModArena.View");
const TCHAR* ArenaMenuLabels[]={TEXT("Resume"),TEXT("Arena"),TEXT("Rules"),TEXT("Play"),TEXT("Free run"),TEXT("Damage lab"),
    TEXT("Camera"),TEXT("Reticle"),TEXT("Flashes & impact detail"),TEXT("Volume"),TEXT("Graphics"),TEXT("Match"),TEXT("NVIDIA Reflex"),TEXT("Practice bots"),TEXT("Render scale"),TEXT("Quit")};
constexpr int MainRowHeight=33;
constexpr int DifficultyRow=13;
constexpr int ArenaMenuRowCount=UE_ARRAY_COUNT(ArenaMenuLabels);
}

FString AArenaRunner::MenuPlaylist() const
{
    // Bundled conversions share existing playlists but travel to distinct game classes.
    if(ChoiceMode==7 || ChoiceMode==9) return TEXT("DM");
    if(ChoiceMode==8 || ChoiceMode==13) return TEXT("CTF");
    if(ChoiceMode==10) return TEXT("INSTAFREEZECTF");
    if(ChoiceMode==11) return TEXT("DUEL");
    if(ChoiceMode==12) return TEXT("CLANARENA");
    if(ChoiceMode==14) return TEXT("DOM");
    static const TCHAR* Modes[]={TEXT("DM"),TEXT("TDM"),TEXT("CTF"),TEXT("INSTAGIB"),TEXT("FREEZE"),TEXT("INSTAFREEZE"),TEXT("SALTRUN")};
    return Modes[FMath::Clamp(ChoiceMode,0,6)];
}

void AArenaRunner::ToggleMenu()
{
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC) return;
    bMenu=!bMenu;
    bSessionMenu=false;
    bSwitchMenu=false;
    if(auto* ArenaPC=Cast<AArenaPlayerController>(PC)){
        ArenaPC->ApplyUiInputMode(bMenu);
    }else{
        PC->bShowMouseCursor=bMenu;
        if(!bMenu) PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
        else PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    }
    if(!bMenu) return;
    StopJumping();
    JumpQueue=0;
    MenuRow=0;
    if(auto* State=GetWorld()->GetGameState<AArenaState>()){
        ChoiceMap=State->Layout=="PumpHouse"?0:State->Layout=="Spillway"?1:State->Layout=="Sunlock"?3:State->Layout=="Cableworks"?4:State->Layout=="Orbital"?5:2;
        ChoiceBits=State->Rules.Switches;
        ChoiceMode=0;
        while(ChoiceMode<6 && MenuPlaylist()!=State->Playlist) ++ChoiceMode;
        ChoiceRules=State->Rules.Title=="ORBIT"?1:State->Rules.Title=="SURGE"?2:0;
    }
}

void AArenaRunner::Travel(FString Map,FString Profile,bool Practice,bool Lab)
{
    if(GetNetMode()!=NM_Standalone) return;
    const bool Salt=MenuPlaylist()=="SALTRUN" && !Practice && !Profile.Equals(TEXT("Surge"),ESearchCase::IgnoreCase);
    if(Salt) Map=TEXT("Saltworks");
    const FString Mode=Salt && !Lab?TEXT("SaltRunMode"):Lab?TEXT("GoreLab"):Profile.Equals(TEXT("Surge"),ESearchCase::IgnoreCase)?TEXT("SurgeMode"):TEXT("ArenaMode");
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,FString::Printf(
        TEXT("game=/Script/ModArena.%s?Arena=%s?Profile=%s?Practice=%d?Mode=%s?Switches=%d"),*Mode,*Map,*Profile,Practice,*MenuPlaylist(),ChoiceBits));
}

void AArenaRunner::SaveSettings()
{
    if(auto* GI=GetGameInstance()){
        if(auto* Settings=GI->GetSubsystem<UArenaSettingsSubsystem>()){
            Settings->SyncFromRunner(*this);
            Settings->SaveToDisk();
            return;
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ArenaTest"))) return;
    GConfig->SetBool(ArenaMenuSettings,TEXT("Field"),bFieldCamera,GGameUserSettingsIni);
    GConfig->SetBool(ArenaMenuSettings,TEXT("Contrast"),bContrast,GGameUserSettingsIni);
    GConfig->SetBool(ArenaMenuSettings,TEXT("ContrastReticle"),bContrastReticle,GGameUserSettingsIni);
    GConfig->SetBool(ArenaMenuSettings,TEXT("StableView"),bStableView,GGameUserSettingsIni);
    GConfig->SetInt(ArenaMenuSettings,TEXT("Effects"),EffectsPreset,GGameUserSettingsIni);
    GConfig->SetInt(ArenaMenuSettings,TEXT("GorePreset"),GorePreset,GGameUserSettingsIni);
    GConfig->SetFloat(ArenaMenuSettings,TEXT("Volume"),Volume,GGameUserSettingsIni);
    GConfig->SetBool(ArenaMenuSettings,TEXT("Competitive"),bCompetitive,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void AArenaRunner::ApplyGraphics(bool Competitive)
{
    // Per-session overrides only. Retain the user's original rendering values.
    // Competitive disables Lumen GI, Lumen Reflections, Hardware Ray Tracing,
    // Virtual Shadow Maps and Volumetric Fog for a high-FPS raster path while
    // keeping cheap SSR reflections so wet surfaces stay readable.
    auto Apply=[&](const TCHAR* Name,int Low,int& Original){
        if(auto* C=IConsoleManager::Get().FindConsoleVariable(Name)){
            if(Original<0) Original=C->GetInt();
            C->Set(Competitive?Low:Original,ECVF_SetByGameOverride);
        }
    };
    static int GI=-1,Reflection=-1,Shadows=-1;
    static int GIMethod=-1,ReflMethod=-1,LumenHWRT=-1,VSM=-1,VolFog=-1;
    Apply(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),32,GI);
    Apply(TEXT("r.Lumen.Reflections.DownsampleFactor"),2,Reflection);
    Apply(TEXT("r.ShadowQuality"),2,Shadows);
    Apply(TEXT("r.DynamicGlobalIlluminationMethod"),0,GIMethod);
    Apply(TEXT("r.ReflectionMethod"),2,ReflMethod);
    Apply(TEXT("r.Lumen.HardwareRayTracing"),0,LumenHWRT);
    Apply(TEXT("r.Shadow.Virtual.Enable"),0,VSM);
    Apply(TEXT("r.VolumetricFog"),0,VolFog);
}

FString AArenaMode::PracticeDifficultyLabel() const
{
    if(GetNetMode()!=NM_Standalone) return TEXT("Host managed");
    if(!Match || (Match->FreeRun && !Match->bLobbyOpen)) return TEXT("Off");
    if(Bots.IsEmpty() && !Match->bLobbyOpen && !(TeamBots && (Match->Playlist=="TDM" || Match->Playlist=="DM"))) return TEXT("Mode default");
    return bHard?TEXT("Hard"):TEXT("Normal");
}

void AArenaMode::TogglePracticeDifficulty()
{
    if(GetNetMode()!=NM_Standalone || !Match || (Match->FreeRun && !Match->bLobbyOpen)) return;
    if(Bots.IsEmpty() && !Match->bLobbyOpen && !(TeamBots && (Match->Playlist=="TDM" || Match->Playlist=="DM"))) return;
    bHard=!bHard;
    if(auto* Instance=GetGameInstance<UArenaInstance>()) Instance->HardPractice=bHard;
    for(auto& Guide:Guides) if(Guide) Guide->GetCharacterMovement()->MaxWalkSpeed=GuidePace();
    UE_LOG(LogTemp,Display,TEXT("PRACTICE difficulty=%s"),*PracticeDifficultyLabel());
}

void AArenaRunner::SelectMenu(int32 Row,int32 Step)
{
    if(bSwitchMenu){
        if(Row==0){bSwitchMenu=false;MenuRow=0;}
        else if(GetNetMode()==NM_Standalone && Row>0 && Row<6) ChoiceBits^=1<<(Row-1);
        return;
    }
    if(bSessionMenu){ LocalAction(Row,Step); return; }
    switch(Row){
    case 0: ToggleMenu(); return;
    case 1: ChoiceMap=(ChoiceMap+Step+int32(UE_ARRAY_COUNT(Maps)))%int32(UE_ARRAY_COUNT(Maps)); if(ChoiceMap==3 || ChoiceMap==4 || ChoiceMap==8 || ChoiceMap==10) ChoiceMode=2; return;
    case 2:
        ChoiceRules=(ChoiceRules+Step+3)%3;
        if(ChoiceRules==2) ChoiceBits|=FArenaRules::DoubleJump;
        return;
    case 3: case 4: case 5: Travel(Maps[ChoiceMap],Profiles[ChoiceRules],Row==4,Row==5); return;
    case 6: SetFieldCamera(!bFieldCamera); break;
    case 7: bContrast=!bContrast; break;
    case 8: EffectsPreset=(EffectsPreset+Step+4)%4; bReduced=EffectsPreset==0; break;
    case 9: Volume=FMath::Clamp(Volume+Step*.1f,0.f,1.f); if(Volume<.01f) Volume=0; break;
    case 10: bCompetitive=!bCompetitive; ApplyGraphics(bCompetitive); break;
    case 11: ChoiceMode=(ChoiceMode+Step+7)%7; return;
    case ArenaReflex::MenuIndex: ArenaReflex::Toggle(); return;
    case DifficultyRow:
        if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()) Mode->TogglePracticeDifficulty();
        return;
    case UArenaInstance::ScaleRow:
        if(auto* Game=GetGameInstance<UArenaInstance>()) Game->ChangeScale(Step);
        return;
    case 16: bStableView=!bStableView; break;
    case 17: bContrastReticle=!bContrastReticle; break;
    case 18: GorePreset=(GorePreset+Step+4)%4; break;
    case 19: ReticleStyle=(ReticleStyle+Step+5)%5; break;
    case 20: ReticleColor=(ReticleColor+Step+5)%5; break;
    case 21: bShowCGaz=!bShowCGaz; break;
    case 15: if(GetWorld()->WorldType==EWorldType::Game) CastChecked<APlayerController>(GetController())->ConsoleCommand(TEXT("quit")); return;
    default:return;
    }
    SaveSettings();
}

void AArenaRunner::MenuInput(APlayerController* PC)
{
    auto Key=[&](FKey K){return PC->WasInputKeyJustPressed(K);};
    if(Key(EKeys::G)){
        bSwitchMenu=!bSwitchMenu;
        bSessionMenu=false;
        MenuRow=0;
        return;
    }
    if(Key(EKeys::F9) && SupportsLocalSession()){
        bSwitchMenu=false;
        bSessionMenu=!bSessionMenu;
        if(bSessionMenu) RefreshListings();
        MenuRow=0;
        return;
    }
    if(bSessionMenu && GetWorld()->GetTimeSeconds()>=NextRefresh) RefreshListings();
    const int RowCount=bSessionMenu?7:bSwitchMenu?6:ArenaMenuRowCount;
    int W,H;
    PC->GetViewportSize(W,H);
    const float S=FMath::Min(W/1440.f,H/810.f);
    float X,Y;
    if(S>0 && PC->GetMousePosition(X,Y)){
        const FVector2D Here(X,Y);
        int Row=FMath::FloorToInt(((Y-H*.5f)/S+250)/((bSessionMenu || bSwitchMenu)?44:MainRowHeight));
        if(FMath::Abs(X-W*.5f)<=295*S && Row>=0 && Row<RowCount){
            const bool Click=Key(EKeys::LeftMouseButton) || Key(EKeys::RightMouseButton);
            if(Here!=MenuMouse || Click) MenuRow=Row;
            if(Click) SelectMenu(Row,Key(EKeys::RightMouseButton)?-1:1);
        }
        MenuMouse=Here;
    }
    if(Key(EKeys::Up)) MenuRow=(MenuRow+RowCount-1)%RowCount;
    if(Key(EKeys::Down)) MenuRow=(MenuRow+1)%RowCount;
    const bool bLR=Key(EKeys::Left)||Key(EKeys::Right);
    if(Key(EKeys::Enter) ||
       (!bSessionMenu && !bSwitchMenu && (MenuRow>=6 && MenuRow<=UArenaInstance::ScaleRow) && bLR) ||
       ((bSwitchMenu || (bSessionMenu && MenuRow==5) || (!bSessionMenu && !bSwitchMenu && (MenuRow==1 || MenuRow==2))) && bLR))
        SelectMenu(MenuRow,Key(EKeys::Left)?-1:1);
}

void AArenaHUD::DrawMenu(AArenaRunner* Hero,const AArenaState* State)
{
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    const float X=W*.5f,Y=H*.5f;
    const bool High=Hero->bContrast;
    const FLinearColor Mint=High?FLinearColor::Yellow:FLinearColor(.15f,.93f,.79f);
    const FLinearColor Light=High?FLinearColor::White:FLinearColor(.86f,.91f,.97f);
    const FLinearColor Grey=High?FLinearColor(.81f,.89f,1):FLinearColor(.44f,.56f,.68f);
    const FLinearColor Selection=High?FLinearColor(.063f,.055f,.004f):FLinearColor(.026f,.135f,.159f);
    DrawRect({.002f,.006f,.014f,.63f},0,0,W,H);
    DrawRect(High?FLinearColor::Black:FLinearColor(.008f,.016f,.028f,.98f),X-312*S,Y-355*S,624*S,710*S);
    DrawRect(Mint,X-312*S,Y-355*S,624*S,4*S);
    auto Text=[&](FString V,float L,float T,FLinearColor Color,float Scale=1.28f){
        DrawText(V,Color,X+S*L,Y+S*T,FArenaUIStyle::CanvasFont(),Scale*S);
    };
    Text(TEXT("MODARENA"),-272,-325,Light,2.15f);
    if(bShowHUD){
        float TW,TH;
        GetTextSize(ArenaBuildLabel::Full(),TW,TH,FArenaUIStyle::CanvasFont(),1);
        const float Fit=FMath::Min(24.f/FMath::Max(TH,1.f),282.f/FMath::Max(TW,1.f));
        Text(ArenaBuildLabel::Full(),272-TW*Fit,-306-TH*Fit*.5f,Mint,Fit);
    }
    Text(State->Layout.ToUpper()+TEXT("   /   ")+State->Rules.Title,-272,-281,Grey,1.1f);
    if(Hero->bSwitchMenu){
        const TCHAR* Actions[]={TEXT("Back"),TEXT("Low gravity"),TEXT("Double jump"),TEXT("Rocket jump"),TEXT("Bullet penetration"),TEXT("Offhand grapple")};
        for(int i=0;i<6;i++){
            const float Top=-250+i*44;
            if(Hero->MenuRow==i) DrawRect(Selection,X-295*S,Y+Top*S,590*S,39*S);
            Text(Actions[i],-271,Top+10,Hero->MenuRow==i?Mint:Light);
            if(i>0) Text((Hero->ChoiceBits&(1<<(i-1)))?TEXT("ON"):TEXT("OFF"),190,Top+10,Light);
        }
        Text(GetNetMode()==NM_Standalone?TEXT("Select Play or Host to apply."):TEXT("The server sets these rules."),-271,53,Mint);
        Text(TEXT("G   Back to match settings"),-271,297,Grey);
        return;
    }
    if(Hero->bSessionMenu){
        const FString Link=FString::Printf(TEXT("127.0.0.1   /   %d"),Hero->LocalPort);
        const FString Actions[]={TEXT("Back"),TEXT("Port"),TEXT("Host this arena"),TEXT("Join local host"),TEXT("Leave session"),TEXT("Listed match"),TEXT("Join listed match")};
        const auto* Entry=Hero->SelectedListing();
        for(int i=0;i<7;i++){
            float Top=-250+i*44;
            if(Hero->MenuRow==i) DrawRect(Selection,X-295*S,Y+Top*S,590*S,39*S);
            Text(Actions[i],-271,Top+10,Hero->MenuRow==i?Mint:Light);
            if(i==1) Text(Link,30,Top+10,Grey);
            if(i==5) Text(Entry?Entry->Map.Left(16)+TEXT("  /  ")+FString::FromInt(Entry->Port):TEXT("None"),-30,Top+10,Grey,1.12f);
        }
        if(Entry){
            Text(Entry->Mode.Left(15)+TEXT("     ")+Entry->Profile.Left(18),-271,83,Mint);
            Text(Entry->Population+TEXT(" players      Score  ")+Entry->Score,-271,119,Light);
            Text(Entry->Problem.IsEmpty()?TEXT("Compatible"):Entry->Problem,-271,156,Grey);
        }else Text(TEXT("No local hosts advertising yet."),-271,90,Grey);
        if(!State->Notice.IsEmpty()) Text(State->Notice.Left(50),-271,214,Light,1.f);
        Text(TEXT("LEFT / RIGHT  Select      F9  Back"),-271,297,Grey);
        return;
    }
    if(Hero->MenuRow==8) Text(TEXT("Gore stays on at every setting."),-271,281,Mint,.97f);
    else if(!State->Notice.IsEmpty()) Text(State->Notice.Left(48),-271,281,Grey,.87f);
    const TCHAR* Presets[]={TEXT("Minimal"),TEXT("Default"),TEXT("Maximum"),TEXT("Reduced")};
    const auto* Host=GetWorld()->GetAuthGameMode<AArenaMode>();
    const auto* Game=GetGameInstance<UArenaInstance>();
    const FString Values[]={TEXT("Esc"),Hero->ChoiceRules==2?TEXT("Conduit"):Hero->ChoiceMode==6?TEXT("Saltworks"):Maps[Hero->ChoiceMap],
        Profiles[Hero->ChoiceRules],TEXT("New round"),TEXT("No opponents"),TEXT("F2"),
        Hero->bFieldCamera?TEXT("Field"):TEXT("Clear"),Hero->bContrast?TEXT("Contrast"):TEXT("Classic"),
        Presets[Hero->EffectsPreset],FString::Printf(TEXT("%d %%"),FMath::RoundToInt(100*Hero->Volume)),
        Hero->bCompetitive?TEXT("Competitive"):TEXT("Quality"),Hero->ChoiceRules==2?FString(TEXT("Surge")):Hero->ChoiceMode==6?FString(TEXT("Modern Strike")):Hero->MenuPlaylist(),ArenaReflex::Label(),
        Host?Host->PracticeDifficultyLabel():FString(TEXT("Host managed")),Game?Game->ScaleLabel():FString(TEXT("Unavailable")),TEXT("")};
    static_assert(UE_ARRAY_COUNT(Values)==ArenaMenuRowCount);
    for(int i=0;i<ArenaMenuRowCount;++i){
        const float Top=-250+MainRowHeight*i;
        bool Active=i==Hero->MenuRow;
        if(Active){
            DrawRect(Selection,X-295*S,Y+Top*S,590*S,(MainRowHeight-2)*S);
            DrawRect(Mint,X-295*S,Y+Top*S,4*S,(MainRowHeight-2)*S);
        }
        Text(i==7?TEXT("HUD and reticle"):ArenaMenuLabels[i],-271,Top+10,Active?Mint:Light);
        Text(Values[i],99,Top+10,Active?Mint:Grey);
    }
    Text(Hero->SupportsLocalSession()?TEXT("G  Switches     F9  Local     ENTER  Select     ESC  Resume"):TEXT("G  Switches     ARROWS  Adjust     ENTER  Select     ESC  Resume"),-271,301,Grey,1.05f);
}

void AArenaMode::RunMenuTest(float Dt)
{
    static int Phase=0;
    CheckTime+=Dt;
    if(CheckTime<.28f) return;
    CheckTime=0;
    auto* P=Players[0].Get();
    auto* PC=CastChecked<APlayerController>(P->GetController());
    auto Escape=[&](bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Escape,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    switch(Phase++){
    case 0: Escape(true); break;
    case 1:
        if(!P->bMenu || !PC->bShowMouseCursor) UE_LOG(LogTemp,Error,TEXT("MENU focus failed"));
        Escape(false);break;
    case 2: Escape(true); break;
    case 3:
        if(P->bMenu || PC->bShowMouseCursor) UE_LOG(LogTemp,Error,TEXT("MENU resume failed"));
        Escape(false);
        P->ToggleMenu();
        if(bHard) P->SelectMenu(DifficultyRow);
        P->SelectMenu(DifficultyRow);
        if(!bHard || !Guides.IsValidIndex(1) || !Guides[1] || Guides[1]->GetCharacterMovement()->MaxWalkSpeed!=GuidePace())
            UE_LOG(LogTemp,Error,TEXT("MENU difficulty switch failed"));
        P->ChoiceMap=1; P->ChoiceRules=1;
        P->SelectMenu(3);
        break;
    case 4:
        if(!bHard) UE_LOG(LogTemp,Error,TEXT("MENU difficulty lost on travel"));
        if(Match->Layout!="Spillway" || Match->Rules.Title!="ORBIT") UE_LOG(LogTemp,Error,TEXT("MENU play travel failed"));
        P->ToggleMenu();
        P->SelectMenu(5);
        break;
    case 5:
        if(!bHard) UE_LOG(LogTemp,Error,TEXT("MENU difficulty lost in lab"));
        if(Match->Layout!="Spillway" || Match->Rules.Title!="ORBIT") UE_LOG(LogTemp,Error,TEXT("MENU lab return failed"));
        P->ToggleMenu(); P->ChoiceMap=0; P->ChoiceRules=0; P->SelectMenu(4); break;
    case 6:
        P->SelectMenu(DifficultyRow);
        if(!bHard || PracticeDifficultyLabel()!="Off") UE_LOG(LogTemp,Error,TEXT("MENU free run bots enabled"));
        if(Match->Layout!="PumpHouse" || !Match->FreeRun || Match->Rules.Title!="FOUNDRY" || !Bots.IsEmpty())
            UE_LOG(LogTemp,Error,TEXT("MENU practice failed"));
        UE_LOG(LogTemp,Display,TEXT("MENU complete"));
        FPlatformMisc::RequestExit(false);break;
    }
}
