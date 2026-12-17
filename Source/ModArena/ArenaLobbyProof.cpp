#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaInstance.h"
#include "ArenaModBrowser.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

namespace ArenaEnvironmentProof {void Check(AArenaState& State,float Dt);}
namespace ArenaActionMixerProof {void Tick(AArenaState& State,float Dt);}
namespace ArenaPackProof { void Check(AArenaState& S,float Dt); }
namespace ArenaControlsProof { void Check(AArenaState& S,float Dt); }
namespace ArenaReticleProof { void Check(AArenaState& S,float Dt); }
namespace ArenaProfileProof { void Check(AArenaState& S,float Dt); bool Click(AArenaRunner& Player,float U,float V); }
namespace ArenaPlaylistProof { void Check(AArenaState& S,float Dt); }
namespace ArenaWearReview { void Check(AArenaState& S,float Dt); }
namespace ArenaCatalogProof { void Tick(AArenaState& S,float Dt); }
namespace ArenaCommunityProof { void Check(AArenaState& S,float Dt); }
namespace ArenaLoadoutProof { void Check(AArenaState& S,float Dt); }
namespace ArenaHeldCadenceProof { void Check(AArenaState& S,float Dt); }
namespace ArenaAimProof { void Check(AArenaState& S,float Dt); }
namespace ArenaWoundsProof { void Check(AArenaMode& Mode,float Dt); }
namespace ArenaDuelProof { void Check(AArenaState& S,float Dt); }

// Follow ordinary menus through nine separate matches. Keep this journey
// separate from LobbyFilm so its install never touches a preview user's store.
namespace ArenaModLaunchProof
{
enum class EStage { Setup, Browse, OpenFiles, Files, File, Review, Pages, Install, Installed,
    Customize, Configured, GameMode, Preview, Direct, Live, Pause, Restore, Base, Done };

static void Check(AArenaState& S,float Dt)
{
    static EStage Stage=EStage::Setup;
    if(Stage==EStage::Done) return;
    static int Index=0;
    static float Age=0,Delay=0;
    static FKey Held;
    static FString Pin;
    static const FString Id=TEXT("CadenceDuel");
    const TCHAR* Packs[]={TEXT("beam"),TEXT("freeze"),TEXT("instafreeze"),TEXT("salt"),
        TEXT("surge"),TEXT("relay"),TEXT("circuit"),TEXT("arena"),TEXT("arena")};
    const TCHAR* Modes[]={TEXT("INSTAGIB"),TEXT("FREEZE"),TEXT("INSTAFREEZE"),TEXT("SALTRUN"),
        TEXT("DM"),TEXT("CTF"),TEXT("DM"),TEXT("TDM"),TEXT("DM")};
    const int ExpectedMode=Index<7?Index+3:Index==7?1:0;
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* G=S.GetGameInstance<UArenaInstance>();
    auto Stop=[&](const TCHAR* Why){
        if(Why){
            UE_LOG(LogTemp,Error,TEXT("MOD_LAUNCH failed case=%d stage=%d mode=%s profile=%s page=%d row=%d selected=%d pending=%s reason=%s"),
                Index,int(Stage),*S.Playlist,*S.Rules.Title,P?P->FrontPage:-1,P?P->FrontRow:-1,P?P->ModIndex:-1,
                P && P->ModBrowser?*P->ModBrowser->Message:TEXT("none"),Why);
        }else UE_LOG(LogTemp,Display,TEXT("MOD_LAUNCH passed bundled=7 local=1 base=1"));
        Stage=EStage::Done;
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>12.f || !G || S.GetNetMode()!=NM_Standalone) return Stop(TEXT("timeout or context"));
    if(!P || !P->Scorecard() || P->bFrontTravel) return;
    auto Input=[PC](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Input(Held,false);Held=FKey();}
    if((Delay-=Dt)>0) return;
    auto Go=[](EStage Next){if(Next!=Stage) Age=0; Stage=Next; Delay=.16f;};
    auto Press=[&](FKey K,EStage Next){ Input(K,true); Held=K; Go(Next); };
    const auto B=P->ModBrowser;
    const bool Mods=P->FrontPage==6 && B.IsValid() && S.bLobbyOpen;
    auto Isolated=[](){
        const FString Saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        return FPaths::IsUnderDirectory(Saved,FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/LobbyTest"))) &&
            Saved.Contains(TEXT("/ModLaunch/Saved"));
    };
    switch(Stage){
    case EStage::Setup:
        if(!P->bFrontFocus || !S.bLobbyOpen || Age<.4f) return;
        if(!Isolated() || P->FrontPage || P->FrontRow || P->ChoiceMode!=(Index?Index+2:0) || !G->LobbyProfile.IsEmpty())
            return Stop(TEXT("isolated setup or retained mode"));
        Press(EKeys::M,EStage::Browse); break;
    case EStage::Browse:
        if(!Mods || P->FrontRow || P->ModIndex!=(Index?Index-1:0) || !B->Installed.IsEmpty() || !B->Inactive.IsEmpty())
            return Stop(TEXT("bundled selection"));
        if(Index==7){Press(EKeys::Up,EStage::OpenFiles);break;}
        if(Index) Press(EKeys::Right,EStage::Direct);
        else Go(EStage::Direct);
        break;
    case EStage::OpenFiles: Press(EKeys::Up,EStage::Files); break;
    case EStage::Files: Press(EKeys::Enter,EStage::File); break;
    case EStage::File:
        if(!Mods || !B->BrowsingFiles || !B->SelectedFile() || !B->SelectedFile()->Example) return Stop(TEXT("local example"));
        if(B->SelectedFile()->Id!=Id){Press(EKeys::Right,EStage::File);break;}
        Press(EKeys::Down,EStage::Review); break;
    case EStage::Review: Press(EKeys::Enter,EStage::Pages); break;
    case EStage::Pages:
        if(!Mods || B->PendingId!=Id || !B->Installed.IsEmpty() || !G->LobbyProfile.IsEmpty()) return Stop(TEXT("premature activation"));
        if(!B->ReviewReady){Press(EKeys::Enter,EStage::Pages);break;}
        if(B->Page+1<B->PageCount()){Press(EKeys::Right,EStage::Pages);break;}
        if(!B->CanConfirm()) return Stop(TEXT("review"));
        Press(EKeys::Down,EStage::Install); break;
    case EStage::Install:
        if(!Isolated() || !Mods || !B->CanConfirm() || P->FrontRow!=1 || B->PendingId!=Id) return Stop(TEXT("approval"));
        Press(EKeys::Enter,EStage::Installed); break;
    case EStage::Installed:
        Pin=FModBrowser::NetworkPin(Id);
        if(!Mods || B->Installed.Num()!=1 || B->Installed[0]!=Id || !G->LobbyProfile.IsEmpty() ||
           P->FrontRow || P->ModIndex!=7 || Pin.IsEmpty()) return Stop(TEXT("install"));
        Press(EKeys::Down,EStage::Customize); break;
    case EStage::Customize: Press(EKeys::Enter,EStage::Configured); break;
    case EStage::Configured:
        if(!S.bLobbyOpen || P->FrontPage || P->FrontRow || P->ChoiceMode || G->LobbyProfile!=Id) return Stop(TEXT("customize"));
        Press(EKeys::Down,EStage::GameMode); break;
    case EStage::GameMode: Press(EKeys::Right,EStage::Preview); break;
    case EStage::Preview:
        if(P->ChoiceMode!=1 || G->LobbyProfile!=Id) return Stop(TEXT("selected team mode"));
        Press(EKeys::M,EStage::Direct); break;
    case EStage::Direct:
        if(!Mods || P->FrontRow || P->ModIndex!=Index) return Stop(TEXT("preview selection"));
        if(Index%2){
            const bool Twin=Index==5 && !FParse::Param(FCommandLine::Get(),TEXT("SunlockLaunch"));
            if(!ArenaProfileProof::Click(*P,390,Index==5?(Twin?344:296):200) || !P->bFrontTravel || P->ChoiceMode!=ExpectedMode) return Stop(TEXT("play button"));
            Go(EStage::Live);
        }else Press(EKeys::Enter,EStage::Live);
        break;
    case EStage::Live:
        if(S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.15f) return;
        if(!S.bFromLobby || S.FreeRun || S.Winner>=0 || G->LobbyMode!=ExpectedMode ||
           S.Playlist!=Modes[Index] || ArenaCatalog::Profile(&S)!=Packs[Index]) return Stop(TEXT("wrong match"));
        if((Index==3 && S.Layout!="Saltworks") || (Index==5 && S.Layout!=(FParse::Param(FCommandLine::Get(),TEXT("SunlockLaunch"))?TEXT("Sunlock"):TEXT("Cableworks"))))
            return Stop(TEXT("wrong conversion map"));
        if(Index==7){
            if(G->LobbyProfile!=Id || FModBrowser::NetworkPin(Id)!=Pin || S.Rules.Title!="COMMUNITY_CADENCEDUEL" ||
               S.Rules.Speed!=950 || S.Rules.CatalogMask!=7 || S.Rules.CatalogArt.IsEmpty() ||
               S.Rules.IntervalsMS.Num()==0) return Stop(TEXT("local profile lost"));
        }else if(!G->LobbyProfile.IsEmpty()) return Stop(TEXT("profile leak"));
        if(Index==8 && (S.Rules.Title!="FOUNDRY" || S.Rules.CatalogMask!=511 || !S.Rules.CatalogArt.IsEmpty() ||
           !S.Rules.IntervalsMS.IsEmpty() || FModBrowser::NetworkPin(Id)!=Pin)) return Stop(TEXT("stock rules or retained install"));
        UE_LOG(LogTemp,Display,TEXT("MOD_LAUNCH live index=%d pack=%s mode=%s profile=%s input=%s"),
            Index,Packs[Index],*S.Playlist,*S.Rules.Title,Index==8?TEXT("setup"):Index%2?TEXT("pointer"):TEXT("enter"));
        if(Index==8) return Stop(nullptr);
        Press(EKeys::Escape,EStage::Pause); break;
    case EStage::Pause:
        if(!P->bMenu || P->FrontPage!=3) return Stop(TEXT("pause menu"));
        if(P->FrontRow<2){Press(EKeys::Down,EStage::Pause);break;}
        if(++Index==8) Press(EKeys::Enter,EStage::Restore);
        else Press(EKeys::Enter,EStage::Setup);
        break;
    case EStage::Restore:
        if(!S.bLobbyOpen || !P->bFrontFocus) return;
        if(G->LobbyProfile!=Id || P->ChoiceMode!=1) return Stop(TEXT("lost profile after leave"));
        if(P->FrontPage==0){Press(EKeys::M,EStage::Restore);break;}
        if(!Mods || P->ModIndex!=7) return Stop(TEXT("restore active selection"));
        if(P->FrontRow<2){Press(EKeys::Down,EStage::Restore);break;}
        Press(EKeys::Enter,EStage::Base); break;
    case EStage::Base:
        if(!S.bLobbyOpen || P->FrontPage || P->FrontRow || P->ChoiceMode || !G->LobbyProfile.IsEmpty()) return Stop(TEXT("base setup"));
        Press(EKeys::Enter,EStage::Live); break;
    default: break;
    }
}
}

void AArenaMode::CheckLobby(float Dt)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("AimProof"))){ArenaAimProof::Check(*Match,Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("ModLaunchProof"))){
        ArenaModLaunchProof::Check(*Match,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("WoundsProof"))){
        ArenaWoundsProof::Check(*this,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ReticleProof"))){
        ArenaReticleProof::Check(*Match,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("HeldCadenceProof"))){
        ArenaHeldCadenceProof::Check(*Match,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RoomMixerProof"))){
        ArenaEnvironmentProof::Check(*Match,Dt);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RunnerDuelProof"))){
        ArenaDuelProof::Check(*Match,Dt);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ActionMixerProof"))){
        ArenaActionMixerProof::Tick(*Match,Dt);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("WearFilm"))){
        ArenaWearReview::Check(*Match,Dt);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PackProof"))){
        ArenaPackProof::Check(*Match,Dt);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ControlsProof"))){
        ArenaControlsProof::Check(*Match,Dt);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ProfileProof"))){
        ArenaProfileProof::Check(*Match,Dt);
        return;
    }
    FString DeadlineCase;
    if(FParse::Value(FCommandLine::Get(),TEXT("DeadlineProof="),DeadlineCase)){
        CheckDeadline(DeadlineCase);return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("LoadoutProof"))){
        ArenaLoadoutProof::Check(*Match,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CommunityProof"))){
        ArenaCommunityProof::Check(*Match,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CatalogProof"))){
        ArenaCatalogProof::Tick(*Match,Dt); return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PlaylistProof"))){
        ArenaPlaylistProof::Check(*Match,Dt); return;
    }
    static int Step=0;
    static float Pending=0;
    static FKey Held;
    static float Age=0;
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto Stop=[&](bool Good){
        if(Good){UE_LOG(LogTemp,Display,TEXT("LOBBY journey passed"));}
        else UE_LOG(LogTemp,Error,TEXT("LOBBY failed step=%d age=%.1f"),Step,Age);
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>85){Stop(false);return;}
    if(!P || !P->Scorecard() || P->bFrontTravel) return;
    auto Key=[&](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Key(Held,false); Held=FKey();}
    if((Pending-=Dt)>0) return;
    auto Next=[&](FKey K=FKey(),int Shot=0){
        if(Shot && FParse::Param(FCommandLine::Get(),TEXT("LobbyFilm"))){
            const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/LobbyFilm")/FString::Printf(TEXT("Frame%02d.png"),Shot));
            FScreenshotRequest::RequestScreenshot(Path,false,false);
        }
        UE_LOG(LogTemp,Display,TEXT("LOBBY step=%d mode=%s open=%d row=%d page=%d goal=%d warmup=%.1f frags=%d winner=%d"),Step,*Match->Playlist,
            Match->bLobbyOpen,P->FrontRow,P->FrontPage,Match->Rules.Goal,Match->Warmup,P->Scorecard()->Frags,Match->Winner);
        if(K.IsValid()){Key(K,true); Held=K;}
        Pending=.24f; ++Step;
    };
    switch(Step){
    case 0: if(P->bFrontFocus && Match->bLobbyOpen && Match->Elapsed==0 && Match->Opponents.IsEmpty() && Age>1) Next(FKey(),1); break;
    case 1:{
        const bool WasHard=bHard;
        P->OpenFrontPage(1);
        P->FrontAction(1,1);
        if(bHard==WasHard){Stop(false); return;}
        P->FrontAction(1,1);
        if(bHard!=WasHard){Stop(false); return;}
        P->OpenFrontPage(0);
        Next(EKeys::M); break;
    }
    case 2: if(P->FrontPage==6) Next(FKey(),2); break;
    case 3: Next(EKeys::Down); break;
    case 4: Next(EKeys::Enter); break;
    case 5: if(!P->FrontPage && P->ChoiceMode==3) Next(EKeys::M); break;
    case 6: case 7: Next(EKeys::Down); break;
    case 8: Next(EKeys::Enter); break;
    case 9: if(!P->ChoiceMode && !P->FrontPage) Next(EKeys::G); break;
    case 10: Next(EKeys::Right); break;
    case 11: if(P->ChoiceBits==1) Next(FKey(),3); break;
    case 12: Next(EKeys::Left); break;
    case 13: if(!P->ChoiceBits) Next(EKeys::Escape); break;
    case 14: case 15: case 16: case 17: Next(EKeys::Down); break;
    case 18: Next(EKeys::Right); break;
    case 19: if(P->GoalChoice==1) Next(FKey(),4);break;
    case 20: case 21: case 22: case 23: Next(EKeys::Up); break;
    case 24: Next(EKeys::Enter); break;
    case 25: if(!Match->bLobbyOpen && Match->Warmup>0 && Match->Rules.Goal==1 && Match->BotCards.IsEmpty() && Match->PlayerArray.Num()==1) Next(FKey(),5); break;
    case 26: if(Match->Elapsed>.5f && Match->Winner<0 && TeamBots && Match->PlayerArray.Num()==5) Next(FKey(),6); break;
    case 27: Next(EKeys::Tab); break;
    case 28: Award(P); Next(); break;
    case 29: if(P->bResultsFocus && Match->Winner==P->Scorecard()->GetPlayerId()) Next(FKey(),7);break;
    case 30: Next(EKeys::R); break;
    case 31: if(Match->Winner<0 && Match->Warmup>0 && Match->Rules.Goal==1 && P->Scorecard()->Frags==0) Next();break;
    case 32: if(Match->Elapsed>.1f){Match->TimeLimit=1; Match->Elapsed=1; Next();}break;
    case 33: if(Match->Overtime && Match->Winner<0){Award(P); Next();}break;
    case 34: if(P->bResultsFocus) Next(EKeys::Escape);break;
    case 35: if(Match->bLobbyOpen && P->bFrontFocus && P->GoalChoice==1 && !P->bResultsFocus) Next(FKey(),8);break;
    // Play directly, leave for setup, then change mods from the active mod row.
    case 36: Next(EKeys::M); break;
    case 37: if(P->FrontPage==6 && !P->FrontRow && !P->ModIndex) Next(EKeys::Enter); break;
    case 38:
        if(!Match->bLobbyOpen && Match->Playlist=="INSTAGIB" && !Match->FreeRun && Match->Elapsed>.1f){
            UE_LOG(LogTemp,Display,TEXT("LOBBY direct play by Enter INSTAGIB"));
            Next(EKeys::Escape);
        }
        break;
    case 39: if(P->bMenu && P->FrontPage==3) Next(EKeys::Down); break;
    case 40: Next(EKeys::Down); break;
    case 41: if(P->FrontRow==2) Next(EKeys::Enter); break;
    case 42: if(Match->bLobbyOpen && P->bFrontFocus && !P->FrontPage && P->ChoiceMode==3) Next(EKeys::Down); break;
    case 43: if(P->FrontRow==1) Next(EKeys::Right); break;
    case 44: if(!P->FrontPage && P->ChoiceMode==3) Next(EKeys::Enter); break;
    case 45:
        if(P->FrontPage==6 && P->ChoiceMode==3 && !P->ModIndex){
            if(!ArenaProfileProof::Click(*P,680,200) || P->bFrontTravel || P->ModIndex!=1 || P->ChoiceMode!=3){
                Stop(false); return;
            }
            Next();
        }
        break;
    case 46:
        if(!ArenaProfileProof::Click(*P,390,200) || !P->bFrontTravel || P->ChoiceMode!=4){Stop(false);return;}
        Next(); break;
    case 47:
        if(!Match->bLobbyOpen && Match->Playlist=="FREEZE" && !Match->FreeRun && Match->Elapsed>.1f){
            UE_LOG(LogTemp,Display,TEXT("LOBBY direct play by pointer FREEZE"));
            Stop(true); ++Step;
        }
        break;
    }
}
#endif
