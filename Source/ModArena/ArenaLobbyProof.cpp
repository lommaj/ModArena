#include "ArenaMode.h"
#if WITH_EDITOR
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
namespace ArenaProfileProof { void Check(AArenaState& S,float Dt); }
namespace ArenaPlaylistProof { void Check(AArenaState& S,float Dt); }
namespace ArenaWearReview { void Check(AArenaState& S,float Dt); }
namespace ArenaCatalogProof { void Tick(AArenaState& S,float Dt); }
namespace ArenaCommunityProof { void Check(AArenaState& S,float Dt); }
namespace ArenaLoadoutProof { void Check(AArenaState& S,float Dt); }
namespace ArenaHeldCadenceProof { void Check(AArenaState& S,float Dt); }
namespace ArenaDuelProof { void Check(AArenaState& S,float Dt); }

void AArenaMode::CheckLobby(float Dt)
{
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
    case 36: Stop(true); ++Step; break;
    }
}
#endif
