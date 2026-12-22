#include "ArenaMode.h"

#if WITH_EDITOR
#include "ArenaInstance.h"
#include "ArenaModBrowser.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace ArenaFront { FString Community(const AArenaRunner* H); }

namespace ArenaCommunityProof
{
constexpr TCHAR PublishedDrift[]=TEXT("https://github.com/lommaj/ModArena/blob/v1.4.0/Mods/Fixtures/Drift.profile.json");

// The checked-out fixture may have Windows line endings. GitHub serves the
// original LF blob. Never rewrite the downloaded recipe or its receipt.
static bool ExpectedDrift(TArray<uint8>& Bytes)
{
    if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectDir()/TEXT("Mods/Fixtures/Drift.profile.json")))) return false;
    if(FParse::Param(FCommandLine::Get(),TEXT("CheckPublicGitHub"))){
        for(int32 I=Bytes.Num()-2;I>=0;--I)
            if(Bytes[I]=='\r' && Bytes[I+1]=='\n') Bytes.RemoveAt(I);
    }
    return true;
}

// The launcher supplies an empty disposable UserDir. Verify UE actually chose
// that specific directory before opening Mods and again before pressing Remove.
static bool Isolated(bool ExpectDrift)
{
    FString Token;
    FGuid Id;
    if(!FParse::Value(FCommandLine::Get(),TEXT("ProofNonce="),Token) ||
       !FGuid::ParseExact(Token,EGuidFormats::Digits,Id) || !Id.IsValid()) return false;
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/CommunityProof"));
    const FString Run=Root/Token, Saved=Run/TEXT("Saved");
    const FString Folder=Saved/TEXT("CommunityMods"), Copy=Folder/TEXT("Drift.profile.json");
    const FString Marker=Folder/TEXT("Proof.sentinel");
    auto& Files=IFileManager::Get();
    FString ActualSaved=FPaths::ProjectSavedDir();
    FPaths::NormalizeDirectoryName(ActualSaved);
    if(!FPaths::IsSamePath(ActualSaved,Saved)) return false;
    for(const auto& Path:{Root,Run,Saved,Folder,Marker,Copy}) if(Files.IsSymlink(*Path)) return false;
    FString Contents;
    if(!FFileHelper::LoadFileToString(Contents,*Marker) || Contents!=Token) return false;
    if(!ExpectDrift) return !Files.FileExists(*Copy);
    TArray<uint8> Actual,Fixture;
    return Files.FileSize(*Copy)>0 && Files.FileSize(*Copy)<65536 &&
        FFileHelper::LoadFileToArray(Actual,*Copy) &&
        ExpectedDrift(Fixture) &&
        Actual==Fixture;
}

enum class EStage { Boot, Browse, Missing, Invalid, Replay, ReviewNew, CycleMode, Select, Activate, Switch, Toggle, Setup, Launch, Play, Run,
    Menu, Leave, Return, Reopen, Remove, CheckRemoved, Back, Clear, Restore, Review, NextPage, Canceled, Approve, Installed, Rollback, Done };

void Check(AArenaState& S,float Dt)
{
    static EStage Stage=EStage::Boot;
    if(Stage==EStage::Done) return;
    static FString Scenario;
    static FKey Held;
    static float Age=0,Delay=0;
    static bool Base=false;
    auto* World=S.GetWorld();
    auto* PC=World->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* G=World->GetGameInstance<UArenaInstance>();
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("COMMUNITY failed case=%s step=%d reason=%s page=%d row=%d profile=%s"),
            *Scenario,int32(Stage),Reason,P?P->FrontPage:-1,P?P->FrontRow:-1,*S.Rules.Title);
        Stage=EStage::Done;
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>75) return Fail(TEXT("timeout"));
    if(!P || !PC || !P->Scorecard() || P->bFrontTravel || !G) return;
    auto Input=[&](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if((Delay-=Dt)>0) return;
    if(Held.IsValid()){Input(Held,false); Held=FKey();}
    auto Key=[&](FKey K,EStage Next){
        Input(K,true);
        Held=K;
        Delay=K==EKeys::W?.32f:.12f;
        Stage=Next;
    };
    auto OneFixture=[&](){
        return P->FrontPage==6 && P->ModBrowser && P->ModBrowser->Installed.Num()==1 &&
            P->ModBrowser->Installed[0]=="Drift" && !P->ModBrowser->Busy && P->ModBrowser->PendingId.IsEmpty();
    };
    auto Pass=[](){
        UE_LOG(LogTemp,Display,TEXT("COMMUNITY passed case=%s"),*Scenario);
        Stage=EStage::Done;
        FPlatformMisc::RequestExit(false);
    };
    switch(Stage){
    case EStage::Boot:
        if(World->GetNetMode()!=NM_Standalone || !S.bLobbyOpen ||
            !FParse::Value(FCommandLine::Get(),TEXT("CommunityCase="),Scenario) ||
            (Scenario!="Import" && Scenario!="Drift" && Scenario!="Upgrade" && Scenario!="Rollback" && Scenario!="Remove" && Scenario!="Clean") || !Isolated(Scenario!="Clean" && Scenario!="Import"))
            return Fail(TEXT("unsafe directory or unexpected fixture"));
        if(!P->bFrontFocus || Age<.35f) return;
        Base=Scenario=="Clean";
        Key(EKeys::M,EStage::Browse); break;
    case EStage::Browse:
        if(P->FrontPage!=6 || !P->ModBrowser) return Fail(TEXT("mods page"));
        if(Scenario=="Import"){
            if(!P->ModBrowser->Installed.IsEmpty()) return Fail(TEXT("expected clean install"));
            if(FParse::Param(FCommandLine::Get(),TEXT("CheckPublicGitHub"))){
                P->ModBrowser->Fetch(TEXT("https://github.com/lommaj/ModArena/blob/v1.4.0/Mods/Fixtures/Missing.profile.json"));
                Stage=EStage::Missing;
            }else Stage=EStage::Replay;
        }else if(Base){
            if(!P->ModBrowser->Installed.IsEmpty() || !G->LobbyProfile.IsEmpty()) return Fail(TEXT("removed profile reappeared"));
            Key(EKeys::Escape,EStage::Launch);
        }else{
            if(!OneFixture() || P->FrontRow!=0) return Fail(TEXT("expected only Drift"));
            // Wrap from the first optional mode to the last installed profile.
            if(P->ModIndex==0) Key(EKeys::Left,EStage::Select);
            else Stage=EStage::Select;
        }
        break;
    case EStage::Missing:
    case EStage::Invalid:{
        auto& B=*P->ModBrowser;
        if(B.Busy) return;
        const bool Missing=Stage==EStage::Missing;
        UE_LOG(LogTemp,Display,TEXT("COMMUNITY github status=%d reason=%s"),B.LastResponse,*B.Message);
        if(!B.PendingId.IsEmpty() || !Isolated(false) || B.LastResponse!=(Missing?404:200) ||
            !(Missing?B.Message.StartsWith(TEXT("Recipe not found")):!B.Message.IsEmpty()))
            return Fail(TEXT("public GitHub negative test"));
        if(Missing){
            B.Fetch(TEXT("https://github.com/lommaj/ModArena/blob/v1.4.0/Mods/Examples/BadPin.mod.json"));
            Stage=EStage::Invalid;
        }else{
            B.Fetch(PublishedDrift);
            Stage=EStage::Replay;
        }
        break;}
    case EStage::Replay:{
        auto& B=*P->ModBrowser;
        if(B.Busy) return;
        TArray<uint8> Bytes;
        if(!ExpectedDrift(Bytes)) return Fail(TEXT("download fixture"));
        if(FParse::Param(FCommandLine::Get(),TEXT("CheckPublicGitHub"))){
            if(B.LastResponse!=200 || !B.MatchesProofRecipe(Bytes,PublishedDrift))
                return Fail(TEXT("published Drift response did not match release"));
        }else B.ReplayDownload(Bytes);
        if(B.PendingId!="Drift" || B.ReviewReady || B.Updating || B.RollingBack) return Fail(TEXT("download review"));
        B.Install();
        if(!Isolated(false) || !B.Installed.IsEmpty()) return Fail(TEXT("premature consent"));
        Key(EKeys::Enter,EStage::ReviewNew);
        break;}
    case EStage::ReviewNew:
        if(!P->ModBrowser->ReviewReady || !P->ModBrowser->Details.Contains(TEXT("Speed=970")) || !Isolated(false))
            return Fail(TEXT("preview before first install"));
        UE_LOG(LogTemp,Display,TEXT("COMMUNITY %s Drift response, independent approval required"),
            FParse::Param(FCommandLine::Get(),TEXT("CheckPublicGitHub"))?TEXT("downloaded"):TEXT("replayed"));
        Key(EKeys::Down,EStage::Approve);
        break;
    case EStage::Select:
        if(!OneFixture() || ArenaFront::Community(P)!="Drift") return Fail(TEXT("browse Drift"));
        if(Scenario=="Upgrade") Stage=EStage::Review;
        else if(Scenario=="Rollback") Stage=EStage::Rollback;
        else Key(EKeys::Down,EStage::Activate);
        break;
    case EStage::Review:
    case EStage::Canceled:{
        if(!OneFixture() || !Isolated(true) || P->ModBrowser->Versions.FindRef(TEXT("Drift"))!="1.0.0")
            return Fail(TEXT("unconfirmed upgrade changed current plan"));
        FString Text;
        if(!FFileHelper::LoadFileToString(Text,*(FPaths::ProjectDir()/TEXT("Mods/Fixtures/Drift.profile.json"))))
            return Fail(TEXT("read recipe"));
        const int32 Pin=Text.Find(TEXT("1.0.0"));
        if(Pin==INDEX_NONE) return Fail(TEXT("fixture version"));
        Text[Pin+2]='1';
        Text.ReplaceInline(TEXT("970"),TEXT("1010"));
        P->ModBrowser->StageTestRecipe(Text);
        if(!P->ModBrowser->Updating || P->ModBrowser->PendingId!="Drift" ||
            !P->ModBrowser->Details.Contains(TEXT("Speed=1010"))) return Fail(TEXT("upgrade review"));
        Key(Stage==EStage::Review?EKeys::Right:EKeys::Down,Stage==EStage::Review?EStage::NextPage:EStage::Approve);
        break;}
    case EStage::NextPage:
        if(Scenario=="Rollback"){Key(EKeys::Down,EStage::Approve);break;}
        if(!P->ModBrowser || P->ModBrowser->Page!=1) return Fail(TEXT("review navigation"));
        Key(EKeys::Escape,EStage::Canceled); break;
    case EStage::Rollback:
        if(!OneFixture() || P->ModBrowser->Versions.FindRef(TEXT("Drift"))!="1.1.0" ||
           P->ModBrowser->Previous.FindRef(TEXT("Drift"))!="1.0.0") return Fail(TEXT("persisted upgrade"));
        if(P->FrontRow<5){Key(EKeys::Down,EStage::Rollback);break;}
        Key(EKeys::Enter,EStage::NextPage); break;
    case EStage::Approve:
        if(P->FrontRow!=1 || !P->ModBrowser || P->ModBrowser->PendingId!="Drift" ||
            P->ModBrowser->RollingBack!=(Scenario=="Rollback")) return Fail(TEXT("review confirmation"));
        Key(EKeys::Enter,EStage::Installed); break;
    case EStage::Installed:
        if(!OneFixture() || ArenaFront::Community(P)!="Drift" || P->FrontRow!=0 ||
            P->ModBrowser->Versions.FindRef(TEXT("Drift"))!=(Scenario=="Upgrade"?TEXT("1.1.0"):TEXT("1.0.0")))
            return Fail(TEXT("installation"));
        Key(EKeys::Down,EStage::Activate); break;
    case EStage::Activate:
        if(P->FrontRow!=1) return Fail(TEXT("use profile row"));
        Key(EKeys::Enter,EStage::Switch); break;
    case EStage::Switch:
        if(P->FrontPage || G->LobbyProfile!="Drift") return Fail(TEXT("profile activation"));
        if(Scenario=="Import"){Key(EKeys::Down,EStage::CycleMode);break;}
        Key(EKeys::G,EStage::Toggle); break;
    case EStage::CycleMode:{
        static int32 Steps=0;
        if(P->FrontRow!=1 || P->ChoiceMode!=Steps%3 || G->LobbyProfile!="Drift") return Fail(TEXT("lost selected rules on mode change"));
        if(Steps++<3) Key(EKeys::Right,EStage::CycleMode);
        else {
            UE_LOG(LogTemp,Display,TEXT("COMMUNITY Drift held through DM TDM CTF DM"));
            Key(EKeys::G,EStage::Toggle);
        }
        break;}
    case EStage::Toggle:
        if(P->FrontPage!=2 || P->FrontRow || P->ChoiceBits) return Fail(TEXT("unexpected starting switches"));
        Key(EKeys::Right,EStage::Setup); break;
    case EStage::Setup:
        if(P->ChoiceBits!=FArenaRules::LowGravity) return Fail(TEXT("low gravity selection"));
        Key(EKeys::Escape,EStage::Launch); break;
    case EStage::Launch:
        if(!S.bLobbyOpen || P->FrontPage || P->FrontRow || P->ChoiceMode || P->ChoiceRules || P->GoalChoice ||
           (Base?!G->LobbyProfile.IsEmpty():G->LobbyProfile!="Drift")) return Fail(TEXT("setup state"));
        Key(EKeys::Enter,EStage::Play); break;
    case EStage::Play:
        if(S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.1f) return;
        if(!S.bFromLobby || S.Playlist!="DM" || !S.BotCards.IsEmpty() || S.PlayerArray.Num()!=5 || S.FreeRun || S.Winner>=0 ||
           P->Scorecard()->Frags || P->Scorecard()->Deaths || P->Health<=0) return Fail(TEXT("new match"));
        Key(EKeys::W,EStage::Run); break;
    case EStage::Run:{
        const auto& R=S.Rules;
        const auto* Move=P->GetCharacterMovement();
        const float Speed=Base?820.f:Scenario=="Upgrade"?1010.f:970.f,Gravity=Base?2.05f:1.55f;
        const double Actual=P->GetVelocity().Size2D();
        if(R.Title!=(Base?TEXT("FOUNDRY"):TEXT("COMMUNITY_DRIFT")) || R.Goal!=(Base?12:15) ||
           R.Speed!=Speed || R.Gravity!=Gravity || R.JumpSpeed!=690 || R.Switches!=(Base?0:1) || R.Digest.IsEmpty() ||
           Move->MaxWalkSpeed!=Speed || !FMath::IsNearlyEqual(Move->GravityScale,Gravity*(Base?1.f:.55f)) ||
           FMath::Abs(Actual-double(Speed))>2.) return Fail(TEXT("runtime movement, score target or switch"));
        // Exercise the ordinary authoritative award path without waiting for a bot.
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        if(!Mode) return Fail(TEXT("authority"));
        Mode->Award(P);
        if(P->Scorecard()->Frags!=1 || S.Winner>=0) return Fail(TEXT("server award"));
        UE_LOG(LogTemp,Display,TEXT("COMMUNITY live id=%s speed=%.1f gravity=%.4f switches=%d score=1/%d digest=%s"),
            *R.Title,Actual,Move->GravityScale,R.Switches,R.Goal,*R.Digest);
        if(Base) return Pass();
        Key(EKeys::Escape,EStage::Menu); break;}
    case EStage::Menu:
        if(!P->bMenu || P->FrontPage!=3) return Fail(TEXT("match menu"));
        Key(EKeys::Down,EStage::Leave); break;
    case EStage::Leave:
        if(P->FrontRow<2){Key(EKeys::Down,EStage::Leave); break;}
        if(P->FrontRow!=2) return Fail(TEXT("return row"));
        Key(EKeys::Enter,EStage::Return); break;
    case EStage::Return:
        if(!S.bLobbyOpen || !P->bFrontFocus) return;
        if(G->LobbyProfile!="Drift" || P->ChoiceBits!=1 || !Isolated(true)) return Fail(TEXT("lost profile on return"));
        Key(EKeys::M,EStage::Reopen); break;
    case EStage::Reopen:
        if(!OneFixture() || ArenaFront::Community(P)!="Drift") return Fail(TEXT("lost selection"));
        if(Scenario!="Remove") return Pass();
        Key(EKeys::Down,EStage::Remove); break;
    case EStage::Remove:
        if(!OneFixture() || ArenaFront::Community(P)!="Drift" || G->LobbyProfile!="Drift") return Fail(TEXT("wrong removal target"));
        if(P->FrontRow<4){Key(EKeys::Down,EStage::Remove);break;}
        if(P->FrontRow!=4 || !Isolated(true)) return Fail(TEXT("unverified removal"));
        Key(EKeys::Enter,EStage::CheckRemoved); break;
    case EStage::CheckRemoved:
        if(!Isolated(false) || !G->LobbyProfile.IsEmpty() || !P->ModBrowser ||
           !P->ModBrowser->Installed.IsEmpty() || P->ModBrowser->Message!="Removed Drift")
            return Fail(TEXT("remove or refresh"));
        UE_LOG(LogTemp,Display,TEXT("COMMUNITY removed Drift via Mods"));
        Key(EKeys::Escape,EStage::Back); break;
    case EStage::Back:
        if(P->FrontPage || P->ChoiceBits!=1) return Fail(TEXT("switch state after removal"));
        Key(EKeys::G,EStage::Clear); break;
    case EStage::Clear:
        if(P->FrontPage!=2 || P->FrontRow) return Fail(TEXT("switch menu"));
        Key(EKeys::Left,EStage::Restore); break;
    case EStage::Restore:
        if(P->ChoiceBits!=0) return Fail(TEXT("switch reset"));
        Base=true; Key(EKeys::Escape,EStage::Launch); break;
    case EStage::Done: break;
    }
}
}
#endif
