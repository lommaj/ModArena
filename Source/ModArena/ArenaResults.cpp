#include "ArenaMode.h"
#include "UI/ArenaUIStyle.h"
#include "UI/ArenaBuildLabel.h"
#include "ArenaLiveLayout.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

namespace ArenaResults
{
constexpr int32 PerPage=16;
constexpr float Left=168, Width=1104;
enum class EResultAction { None, Rematch, Leave, Quit };

int32 PageCount(int32 Rows) {return FMath::Max(1,FMath::DivideAndRoundUp(Rows,PerPage));}

struct FRankPage
{
    int32 Pages,Page,Start,Count,Columns,Stride;
    FRankPage(int32 Rows,int32 Requested,bool Live)
        : Pages(PageCount(Rows)), Page(Live?0:FMath::Clamp(Requested,0,Pages-1)),
          Start(Page*PerPage), Count(FMath::Min(Rows-Start,Live?32:PerPage)),
          Columns(Rows>8?2:1), Stride(FMath::Max(1,FMath::DivideAndRoundUp(Count,Columns))) {}
};

struct FResultBox
{
    float X,Y,W,H;
    bool Contains(float Px,float Py) const {return Px>=X && Px<X+W && Py>=Y && Py<Y+H;}
};

struct FResultScreen
{
    float S,Ox,Oy;
    ENetMode Mode;
    int32 Actions;
    FResultScreen(float W,float H,ENetMode Net)
        : S(FMath::Min(W/1440.f,H/810.f)), Ox((W-1440*S)*.5f), Oy((H-810*S)*.5f),
          Mode(Net), Actions(Net==NM_Standalone || Net==NM_ListenServer ? 3 : 2) {}
    EResultAction Action(int32 Index) const
    {
        if(Index==Actions-1) return EResultAction::Quit;
        if(Index==Actions-2) return EResultAction::Leave;
        if(Index==0 && Actions==3) return EResultAction::Rematch;
        return EResultAction::None;
    }
    const TCHAR* Label(int32 Index) const
    {
        switch(Action(Index)){
        case EResultAction::Rematch: return Mode==NM_ListenServer?TEXT("REOPEN ROOM"):TEXT("REMATCH");
        case EResultAction::Leave:
            if(Mode==NM_ListenServer) return TEXT("CLOSE ROOM");
            return Mode==NM_Client?TEXT("LEAVE FOR LOBBY"):TEXT("RETURN TO LOBBY");
        case EResultAction::Quit: return TEXT("QUIT GAME");
        default: return TEXT("");
        }
    }
    FResultBox Button(int32 Index) const
    {
        constexpr float Gap=14;
        const float Step=(Width+Gap)/Actions;
        return {Left+Step*Index,622,Step-Gap,62};
    }
    FResultBox Page(int32 Dir) const {return {Dir<0?1074.f:1224.f,566,48,38};}

    // Read one frame. Hit testing and the HUD share both geometry and authority.
    EResultAction Input(int32& Row,int32& PageIndex,int32 Rows,bool Opening,
        const FVector2D* Pointer,FVector2D& Previous,TFunctionRef<bool(FKey)> Key) const
    {
        if(Opening){
            // Swallow the shot that ended play, including a held pointer over Quit.
            Row=PageIndex=0;
            if(Pointer) Previous=*Pointer;
            return EResultAction::None;
        }
        const int32 Last=PageCount(Rows)-1;
        if(Row<0 || Row>=Actions) Row=0;
        PageIndex=FMath::Clamp(PageIndex,0,Last);
        if(Key(EKeys::Escape)) return EResultAction::Leave;
        if(Key(EKeys::R) && Actions==3) return EResultAction::Rematch;
        if(Pointer && S>0){
            const bool Click=Key(EKeys::LeftMouseButton),Moved=*Pointer!=Previous;
            Previous=*Pointer;
            if(Click || Moved){
                const float U=(Pointer->X-Ox)/S,V=(Pointer->Y-Oy)/S;
                for(int32 I=0;I<Actions;++I) if(Button(I).Contains(U,V)){
                    Row=I;
                    if(Click) return Action(I);
                }
                if(Click){
                    if(Last>0) for(int32 Dir:{-1,1}) if(Page(Dir).Contains(U,V))
                        PageIndex=FMath::Clamp(PageIndex+Dir,0,Last);
                    // A click on standings cannot also activate a focused button.
                    return EResultAction::None;
                }
            }
        }
        if(Key(EKeys::PageUp) || Key(EKeys::MouseScrollUp)) PageIndex=FMath::Max(0,PageIndex-1);
        if(Key(EKeys::PageDown) || Key(EKeys::MouseScrollDown)) PageIndex=FMath::Min(Last,PageIndex+1);
        if(Key(EKeys::Left) || Key(EKeys::Up) || Key(EKeys::A)) Row=(Row+Actions-1)%Actions;
        if(Key(EKeys::Right) || Key(EKeys::Down) || Key(EKeys::D) || Key(EKeys::Tab)) Row=(Row+1)%Actions;
        return (Key(EKeys::Enter) || Key(EKeys::SpaceBar))?Action(Row):EResultAction::None;
    }
};

struct FResultEntry
{
    FString Label;
    int32 Id,Team,Score,Deaths;
    bool Bot,Local,Frozen;
};

TArray<FResultEntry> Roster(const AArenaState* State,const AArenaPlayer* Me)
{
    TArray<FResultEntry> Out;
    for(const auto& Base:State->PlayerArray){
        const auto* Card=Cast<AArenaPlayer>(Base.Get());
        if(!Card || Card->IsOnlyASpectator()) continue;
        FString Label=Card->GetPlayerName().TrimStartAndEnd();
        Label.ReplaceInline(TEXT("\r"),TEXT(" "));
        Label.ReplaceInline(TEXT("\n"),TEXT(" "));
        Label.ReplaceInline(TEXT("\t"),TEXT(" "));
        if(Label.IsEmpty()) Label=FString::Printf(TEXT("Player %d"),Card->GetPlayerId());
        const auto* Pawn=Cast<AArenaRunner>(Card->GetPawn());
        Out.Add({Label,Card->GetPlayerId(),Card->Team,Card->Frags,Card->Deaths,
                 Card->IsABot(),Card==Me,Pawn && Pawn->Frozen});
    }
    // Solo and network deathmatch opponents have no APlayerState.
    for(int32 I=0;I<State->BotCards.Num();++I){
        const FIntPoint& Bot=State->BotCards[I];
        Out.Add({FString::Printf(TEXT("BOT %02d"),I+1),AArenaState::BotId(I),-1,Bot.X,Bot.Y,true,false,false});
    }
    return Out;
}

void Rank(TArray<FResultEntry>& Rows,int32 Winner,bool Teams,bool Freeze,bool Live)
{
    Rows.Sort([&](const FResultEntry& A,const FResultEntry& B){
        // The mode resolves ties. Never infer the winner from the frag column.
        if(!Live){
            const bool AW=(Teams?A.Team:A.Id)==Winner, BW=(Teams?B.Team:B.Id)==Winner;
            if(AW!=BW) return AW;
        }
        if(Teams && A.Team!=B.Team) return A.Team<B.Team;
        if(Freeze && A.Frozen!=B.Frozen) return !A.Frozen;
        if(A.Score!=B.Score) return A.Score>B.Score;
        if(A.Deaths!=B.Deaths) return A.Deaths<B.Deaths;
        return A.Id<B.Id;
    });
}

FString ModeName(const AArenaState* State)
{
    if(State->FreeRun) return TEXT("FREE RUN");
    if(State->GameModeClass && State->GameModeClass->GetName()=="CircuitMode") return TEXT("UNREAL SHOOTER");
    if(State->GameModeClass && State->GameModeClass->GetName()=="RelayMode") return TEXT("SQUAD FORTRESS");
    if(State->Rules.Title=="SURGE") return TEXT("SURGE");
    if(State->Playlist=="DM") return TEXT("DEATHMATCH");
    if(State->Playlist=="CTF") return TEXT("CAPTURE THE FLAG");
    if(State->Playlist=="TDM") return TEXT("TEAM DEATHMATCH");
    if(State->Playlist=="INSTAFREEZE") return TEXT("INSTA FREEZE");
    if(State->Playlist=="INSTAFREEZECTF") return TEXT("INSTAFREEZE CTF");
    if(State->Playlist=="SALTRUN") return TEXT("MODERN STRIKE");
    return State->Playlist.ToUpper();
}
}

bool AArenaRunner::ResultsInput(APlayerController* PC,const AArenaState* State)
{
    using namespace ArenaResults;
    if(!PC || !State || !State->bFromLobby || State->Winner<0 || bMenu) return false;
    const bool Opening=!bResultsFocus;
    if(Opening){
        bResultsFocus=true;
        bFrontFocus=false;
        StopJumping();
        JumpQueue=0;
        if(auto* ArenaPC=Cast<AArenaPlayerController>(PC)){
            ArenaPC->ApplyUiInputMode(true);
        }else{
            PC->bShowMouseCursor=true;
            PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        }
    }
    int32 W,H;
    PC->GetViewportSize(W,H);
    const FResultScreen Screen(W,H,GetNetMode());
    int32 Rows=State->PlayerArray.Num()+State->BotCards.Num();
    if(Rows>PerPage) Rows=Roster(State,Scorecard()).Num();
    float X=0,Y=0;
    const bool HasPointer=PC->GetMousePosition(X,Y);
    const FVector2D Pointer(X,Y);
    const auto Action=Screen.Input(ResultsRow,ResultsPage,Rows,Opening,HasPointer?&Pointer:nullptr,
        MenuMouse,[PC](FKey K){return PC->WasInputKeyJustPressed(K);});
    switch(Action){
    case EResultAction::Rematch: Rematch(); break;
    case EResultAction::Leave: ReturnToLobby(); break;
    case EResultAction::Quit: PC->ConsoleCommand(TEXT("quit")); break;
    case EResultAction::None: break;
    }
    return true;
}

void AArenaHUD::DrawResults(AArenaRunner* Hero,const AArenaState* State,bool bLive)
{
    using namespace ArenaResults;
    if(!Canvas || !Hero || !State || !GEngine) return;
#if WITH_EDITOR
    if(bLive && FParse::Param(FCommandLine::Get(),TEXT("FeedLayout"))){
        UE_LOG(LogTemp,Display,TEXT("FEED layout standings %dx%d"),Canvas->SizeX,Canvas->SizeY);
    }
#endif
    const FResultScreen Screen(Canvas->SizeX,Canvas->SizeY,GetNetMode());
    const float S=Screen.S;
    if(S<=0) return;
    const auto* Me=Hero->Scorecard();
    const bool Teams=State->TeamGame(), Freeze=State->FreezeGame(), Points=State->Rules.Title=="SURGE";
    const bool Won=!bLive && Me && (Teams?Me->Team:Me->GetPlayerId())==State->Winner;
    auto Rows=Roster(State,Me);
    Rank(Rows,State->Winner,Teams,Freeze,bLive);

    const bool High=Hero->bContrast;
    const FLinearColor Ink=High?FLinearColor::Black:FLinearColor(.005f,.011f,.022f,.98f);
    const FLinearColor Tile(.014f,.026f,.044f), Rule(.046f,.071f,.102f);
    const FLinearColor White=High?FLinearColor::White:FLinearColor(.91f,.95f,1);
    const FLinearColor Grey=High?FLinearColor(.81f,.89f,1):FLinearColor(.39f,.51f,.64f);
    const FLinearColor Mint=High?FLinearColor::Yellow:FLinearColor(.08f,.96f,.68f), Amber(1,.55f,.105f);
    const FLinearColor Red=High?FLinearColor(1,.47f,.33f):FLinearColor(1,.24f,.19f);
    const FLinearColor Blue=High?FLinearColor(.31f,.77f,1):FLinearColor(.16f,.6f,1);
    const FLinearColor Accent=bLive || Won?Mint:Amber;
    auto Box=[&](float X,float Y,float W,float H,FLinearColor Tint){
        DrawRect(Tint,Screen.Ox+X*S,Screen.Oy+Y*S,W*S,H*S);
    };
    // All anchors are vertically centered and constrained to the column width.
    auto Text=[&](const FString& Value,float X,float Y,float Height,float MaxWidth,FLinearColor Tint,float Align=0.f){
        if(Value.IsEmpty()) return;
        float TW,TH;
        auto* Font=FArenaUIStyle::CanvasFont();
        GetTextSize(Value,TW,TH,Font,1);
        const float Scale=S*FMath::Min(Height/FMath::Max(1.f,TH),MaxWidth/FMath::Max(1.f,TW));
        DrawText(Value,Tint,Screen.Ox+S*X-TW*Scale*Align,Screen.Oy+S*Y-TH*Scale*.5f,Font,Scale);
    };
    const int32 Time=FMath::Max(0,FMath::FloorToInt(State->Elapsed));
    const FString Place=State->Layout=="PumpHouse"?FString(TEXT("PUMP HOUSE")):State->Layout.ToUpper();
    DrawRect({.001f,.003f,.009f,bLive?.45f:.68f},0,0,Canvas->SizeX,Canvas->SizeY);
    Box(130,55,1180,700,Ink);
    Box(130,55,1180,4,Accent);
    for(int32 I=0;I<3;++I) Box(Left+I*9,89-I*4,5,10+I*4,Mint);
    Text(TEXT("MODARENA"),204,90,21,155,White);
    if(bShowHUD && !Hero->bCleanView) Text(ArenaBuildLabel::Full(),370,90,23,272,Mint);
    Text(ModeName(State)+TEXT("     /     ")+Place,1110,90,19,450,Grey,1);
    Box(1134,79,1,22,Rule);
    Text(FString::Printf(TEXT("%02d:%02d"),Time/60,Time%60),1272,90,24,115,White,1);
    Box(Left,120,Width,1,Rule);

    const bool Flags=bLive && Teams && State->CaptureGame() && State->Flags.Num()==2;
    Text(bLive?TEXT("LIVE STANDINGS"):TEXT("MATCH COMPLETE"),Left,151,17,335,Grey);
    if(Flags){
        const bool Playing=Me && !Me->IsOnlyASpectator();
        const auto Task=ArenaLiveLayout::Route(State->Flags,Playing?Me->Team:-1,Playing?Me->GetPlayerId():-1);
        Text(Task.Directed && Hero->Health>0?Task.Title:FString(TEXT("FLAG STATUS")),Left,183,28,365,Accent);
        const FString Goal=State->Overtime?FString(TEXT("NEXT CAPTURE WINS")):
            FString::Printf(TEXT("FIRST TO %d %s"),State->Rules.Goal,State->Rules.Goal==1?TEXT("CAPTURE"):TEXT("CAPTURES"));
        Text(Goal,Left,214,18,365,Grey);
    }else if(Freeze && bLive){
        Text(FString::Printf(TEXT("ROUND %d"),State->RoundNumber),Left,183,28,365,Accent);
        Text(FString::Printf(TEXT("FIRST TO %d TEAM POINTS"),State->Rules.Goal),Left,214,18,365,Grey);
    }else Text(bLive?TEXT("SCORES"):Won?TEXT("VICTORY"):TEXT("DEFEAT"),Left,193,59,365,Accent);
    Box(554,149,1,68,Rule);
    const TCHAR* Metric=Points?TEXT("POINTS"):TEXT("FRAGS");
    if(Teams){
        Text(TEXT("RED TEAM"),601,151,18,155,Red);
        Text(FString::FromInt(State->TeamScores.X),601,Flags?183:193,Flags?36:48,155,White);
        Text(TEXT("BLUE TEAM"),809,151,18,155,Blue);
        Text(FString::FromInt(State->TeamScores.Y),809,Flags?183:193,Flags?36:48,155,White);
        if(Flags){
            for(int32 I=0;I<2;++I){
                const FString Status=ArenaLiveLayout::Status(State->Flags[I],State->Elapsed,Me?Me->GetPlayerId():-1);
                Text(Status==TEXT("YOU CARRY")?FString(TEXT("YOU CARRY FLAG")):TEXT("FLAG  ")+Status,
                    601+208*I,218,17,190,I?Blue:Red);
            }
        }
        Text(bLive?TEXT("YOUR TEAM"):TEXT("WINNER"),1272,151,17,244,Grey,1);
        const int32 Side=bLive?(Me && !Me->IsOnlyASpectator()?Me->Team:-1):State->Winner;
        Text(Side==0?TEXT("RED TEAM"):Side==1?TEXT("BLUE TEAM"):TEXT("--"),1272,193,36,244,Side==0?Red:Side==1?Blue:Grey,1);
    }else{
        const FResultEntry* Top=bLive?(Rows.IsEmpty()?nullptr:&Rows[0]):
            Rows.FindByPredicate([&](const FResultEntry& Entry){return Entry.Id==State->Winner;});
        Text(bLive?TEXT("LEADING"):TEXT("WINNER"),601,151,17,355,Grey);
        Text(Top?Top->Label.Left(32):bLive?FString(TEXT("--")):FString::Printf(TEXT("Player %d"),State->Winner),601,193,36,430,White);
        Text(Metric,1272,151,17,170,Grey,1);
        Text(Top?FString::FromInt(Top->Score):FString(TEXT("--")),1272,193,48,170,Accent,1);
    }

    const auto [Pages,Page,Start,Count,Columns,Stride]=FRankPage(Rows.Num(),Hero->ResultsPage,bLive);
    const float ColW=(Width-22*(Columns-1))/Columns;
    const float Step=FMath::Min(55.f,(bLive?397.f:Pages>1?274.f:316.f)/Stride);
    const float Body=FMath::Min(23.f,Step*.68f);
    for(int32 Col=0;Col<Columns && Col*Stride<Count;++Col){
        const float X=Left+Col*(ColW+22), End=X+ColW;
        const float SideX=End-(Columns==1?390:228), ScoreX=End-(Columns==1?192:110);
        const float NameX=X+62;
        Box(X,246,ColW,36,Rule);
        Text(TEXT("#"),X+27,264,16,36,Grey,.5f);
        Text(TEXT("PLAYER"),NameX,264,16,115,White);
        if(Teams) Text(TEXT("TEAM"),SideX,264,16,68,White);
        if(!Freeze) Text(Metric,ScoreX,264,16,78,White,1);
        Text(Freeze?TEXT("STATUS"):TEXT("DEATHS"),End-18,264,16,84,White,1);
        for(int32 R=0;R<Stride && Col*Stride+R<Count;++R){
            const int32 I=Start+Col*Stride+R;
            const FResultEntry& Entry=Rows[I];
            const bool Victor=!bLive && (Teams?Entry.Team:Entry.Id)==State->Winner;
            const float Top=284+R*Step, Y=Top+Step*.5f;
            const float TagX=Teams?SideX-58:ScoreX-145;
            const FLinearColor LocalTile=High?FLinearColor(.063f,.055f,.004f):FLinearColor(.012f,.095f,.092f);
            Box(X,Top,ColW,Step-2,Entry.Local?LocalTile:Tile);
            if(Victor || Entry.Local) Box(X,Top,4,Step-2,Entry.Local?Mint:Amber);
            Text(FString::Printf(TEXT("%02d"),I+1),X+27,Y,Body*.8f,36,Victor?Amber:Grey,.5f);
            Text(Entry.Label.Left(28),NameX,Y,Body,TagX-NameX-8,Entry.Local?Mint:White);
            if(Entry.Local || (Entry.Bot && Teams)) Text(Entry.Local?TEXT("YOU"):TEXT("BOT"),TagX,Y,16,42,Entry.Local?Mint:Grey);
            if(Teams) Text(Entry.Team==0?TEXT("RED"):Entry.Team==1?TEXT("BLUE"):TEXT("--"),SideX,Y,Body*.83f,65,Entry.Team==0?Red:Blue);
            if(Freeze) Text(Entry.Frozen?TEXT("FROZEN"):TEXT("ACTIVE"),End-18,Y,Body,126,Entry.Frozen?Blue:Mint,1);
            else {
                Text(FString::FromInt(Entry.Score),ScoreX,Y,Body,85,White,1);
                Text(FString::FromInt(Entry.Deaths),End-18,Y,Body,80,Grey,1);
            }
        }
    }
    Box(Left,702,Width,1,Rule);
    if(bLive){
        Text(TEXT("RELEASE ")+Hero->Bindings.Hint(EKeys::Tab)+TEXT(" TO RETURN"),Left,728,17,395,Grey);
        Text(FString::Printf(TEXT("%d / %d PLAYERS"),Count,Rows.Num()),1272,728,17,350,Grey,1);
        return;
    }
    if(Pages>1){
        Text(TEXT("PAGE UP / DOWN    STANDINGS"),Left,585,16,400,Grey);
        Text(FString::Printf(TEXT("%d / %d"),Page+1,Pages),1173,585,18,96,White,.5f);
        for(int32 Dir:{-1,1}){
            const FResultBox B=Screen.Page(Dir);
            Box(B.X,B.Y,B.W,B.H,Rule);
            Text(Dir<0?TEXT("<"):TEXT(">"),B.X+B.W*.5f,B.Y+B.H*.5f,22,30,Page+Dir>=0 && Page+Dir<Pages?Mint:Grey,.5f);
        }
    }
    for(int32 I=0;I<Screen.Actions;++I){
        const FResultBox B=Screen.Button(I);
        const bool Selected=I==Hero->ResultsRow;
        Box(B.X,B.Y,B.W,B.H,Selected?(I==Screen.Actions-1?Amber:Mint):Rule);
        Text(Screen.Label(I),B.X+B.W*.5f,B.Y+B.H*.5f,24,B.W-44,Selected?Ink:White,.5f);
    }
    Text(TEXT("LEFT / RIGHT    SELECT         ENTER    CONFIRM"),Left,728,17,550,Grey);
    Text(Screen.Mode==NM_ListenServer?TEXT("R    REOPEN ROOM         ESC    CLOSE ROOM"):
         Screen.Actions==3?TEXT("R    REMATCH         ESC    LOBBY"):TEXT("ESC    LEAVE FOR LOBBY"),1272,728,17,445,Grey,1);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ArenaResultsTests.inl"
#endif
