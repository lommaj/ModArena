#include "ArenaMode.h"
#include "Conversion/SaltRun.h"
#include "UI/ArenaUIStyle.h"
#include "UI/ArenaBuildLabel.h"
#include "ArenaLiveLayout.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "ArenaPointer.h"
#include "Misc/AutomationTest.h"

int32 AArenaState::SecondsLeft() const
{
    return FMath::Max(0,TimeLimit-FMath::FloorToInt(FMath::Max(0.f,Elapsed)));
}

int32 FArenaAnnouncement::Priority() const
{
    if(Kind=="round.overtime" || Kind=="Buy" || Kind=="RoundEnd") return 4;
    if(Kind=="objective.stage" || Kind=="objective.capture" || Kind=="objective.thaw") return 3;
    if(Kind=="frag") return 1;
    return 2;
}
float FArenaAnnouncement::Opacity(float Now) const
{
    const float Lifetime=Priority()>=3?5.f:Kind=="Live"?1.7f:3.6f;
    return FMath::Clamp((At+Lifetime-Now)/.65f,0.f,1.f);
}

namespace ArenaFeed
{
constexpr int MaxEvents=6;
constexpr int Rows=3;
bool Earlier(const FArenaAnnouncement& A,const FArenaAnnouncement& B)
{
    if(A.Priority()!=B.Priority()) return A.Priority()>B.Priority();
    return A.Serial>B.Serial;
}

bool Insert(FArenaAnnouncementList& Feed,const FArenaAnnouncement& Event)
{
    auto& List=Feed.Items;
    if(List.ContainsByPredicate([&](const auto& E){return E.Serial==Event.Serial;})) return false;
    const int32 Removed=List.RemoveAll([&](const auto& E){return E.Opacity(Event.At)<=0;});
    // Evict only the oldest item at the lowest priority. Stable indices for
    // ordinary appends keep replication deltas small when many players score.
    if(List.Num()>=MaxEvents){
        int Lowest=0;
        for(int I=1;I<List.Num();++I) if(Earlier(List[Lowest],List[I])) Lowest=I;
        if(Earlier(List[Lowest],Event)){
            if(Removed>0) Feed.MarkArrayDirty();
            return false;
        }
        List[Lowest]=Event;
        Feed.MarkItemDirty(List[Lowest]);
    }else{
        List.Add(Event);
        Feed.MarkItemDirty(List.Last());
    }
    if(Removed>0) Feed.MarkArrayDirty();
    return true;
}

using FVisible=TArray<int32,TInlineAllocator<MaxEvents>>;
FVisible Visible(const FArenaAnnouncementList& Feed,float Now,int32 After)
{
    const auto& Items=Feed.Items;
    FVisible Out;
    for(int I=0;I<Items.Num();++I){
        const auto& E=Items[I];
        if(E.Serial<=After || E.Opacity(Now)<=0) continue;
        if(Out.ContainsByPredicate([&](int J){return Items[J].Serial==E.Serial;})) continue;
        Out.Add(I);
    }
    Out.Sort([&](int A,int B){return Earlier(Items[A],Items[B]);});
    if(Out.Num()>Rows) Out.SetNum(Rows);
    return Out;
}

FString Display(const AArenaState& S,const AArenaPlayer& Viewer,int32 Id,int32 Limit=18)
{
    if(Id==Viewer.GetPlayerId()) return TEXT("You");
    if(Id<0) return TEXT("Arena");
    if(S.BotCards.IsValidIndex(MAX_int32-Id)) return FString::Printf(TEXT("Bot %02d"),MAX_int32-Id+1);
    for(const auto& Card:S.PlayerArray){
        if(!Card || Card->GetPlayerId()!=Id) continue;
        FString Name=Card->GetPlayerName().TrimStartAndEnd().Left(Limit);
        Name.ReplaceInline(TEXT("\n"),TEXT(" "));
        Name.ReplaceInline(TEXT("\r"),TEXT(" "));
        Name.ReplaceInline(TEXT("\t"),TEXT(" "));
        if(!Name.IsEmpty()) return Name;
    }
    return FString::Printf(TEXT("Player %d"),Id);
}

struct FLine {FString Tag,Text; FString Second{};};
FLine Describe(const FArenaAnnouncement& E,const AArenaState& S,const AArenaPlayer& Me)
{
    if(E.Kind=="frag" && E.Detail>=0){
        const FString Tag=E.Weapon.IsEmpty()?FString(TEXT("FRAG")):E.Weapon.ToUpper().Left(10);
        return {Tag,Display(S,Me,E.PlayerId,20),Display(S,Me,E.Detail,20)};
    }
    const FString Who=Display(S,Me,E.PlayerId);
    const FString Flag=E.Detail==0?TEXT("red flag"):TEXT("blue flag");
    if(E.Kind=="frag") return {TEXT("FRAG"),Who+TEXT(" scored")};
    if(E.Kind=="objective.stage") return {TEXT("CAPTURED"),E.Weapon.Left(30)};
    if(E.Kind=="objective.take") return {TEXT("TAKEN"),Who+TEXT(" took the ")+Flag};
    if(E.Kind=="objective.drop") return {TEXT("DROP"),Who+TEXT(" dropped the ")+Flag};
    if(E.Kind=="objective.return") return {TEXT("HOME"),E.PlayerId<0?Flag+TEXT(" reset"):Who+TEXT(" returned the ")+Flag};
    if(E.Kind=="objective.capture") return {TEXT("SCORE"),Who+TEXT(" captured the ")+Flag};
    if(E.Kind=="ice.point") return {TEXT("POINT"),E.Detail==0?TEXT("Red won the round"):TEXT("Blue won the round")};
    if(E.Kind=="ice.draw") return {TEXT("DRAW"),TEXT("Both teams frozen. No point.")};
    if(E.Kind=="objective.freeze") return {TEXT("ICE"),Who+TEXT(" froze")};
    if(E.Kind=="objective.thaw") return {TEXT("SAVE"),Who+TEXT(" returned to play")};
    if(E.Kind=="Buy") return {TEXT("BUY"),TEXT("Choose your kit")};
    if(E.Kind=="RoundEnd") return {TEXT("END"),TEXT("Switching sides")};
    if(E.Kind=="round.overtime") return {TEXT("OT"),TEXT("Sudden death")};
    if(E.Kind=="Live") return {TEXT("LIVE"),TEXT("Match underway")};
    return {};
}

using FTask=ArenaLiveLayout::FRoute;
FTask Objective(const AArenaState& S,const AArenaRunner& Viewer,const AArenaPlayer& Me)
{
    const int Team=Me.Team;
    if(S.Flags.Num()==2) return ArenaLiveLayout::Route(S.Flags,Team,Me.GetPlayerId());
    if(S.FreezeGame()){
        if(Viewer.Frozen) return {TEXT("WAIT FOR A TEAMMATE")};
        const APawn* Closest=nullptr;
        double Best=MAX_dbl;
        for(const auto& Base:S.PlayerArray){
            const auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->Team!=Team || Card==&Me) continue;
            const auto* Ally=Cast<AArenaRunner>(Card->GetPawn());
            if(!Ally || !Ally->Frozen) continue;
            const double D=FVector::DistSquared(Ally->GetActorLocation(),Viewer.GetActorLocation());
            if(D<Best){Best=D;Closest=Ally;}
        }
        if(Closest) return {TEXT("THAW ALLY   /   STAY CLOSE 3s"),Closest->GetActorLocation(),true};
        return {TEXT("FREEZE THE OTHER TEAM")};
    }
    return {};
}

FString Standing(const AArenaState& S,const AArenaPlayer& Me)
{
    if(S.TeamGame()){
        const int Delta=S.TeamScores.X-S.TeamScores.Y;
        if(!Delta) return TEXT("TEAMS TIED");
        return FString::Printf(TEXT("%s LEADS BY %d"),Delta>0?TEXT("RED"):TEXT("BLUE"),FMath::Abs(Delta));
    }
    int Top=-1,Count=0,Best=-1;
    auto Include=[&](int Id,int Score){
        if(Score>Best){Best=Score;Top=Id;Count=1;}
        else if(Score==Best) ++Count;
    };
    for(const auto& Base:S.PlayerArray){
        if(const auto* Card=Cast<AArenaPlayer>(Base.Get());Card && !Card->IsOnlyASpectator()) Include(Card->GetPlayerId(),Card->Frags);
    }
    for(int I=0;I<S.BotCards.Num();++I) Include(AArenaState::BotId(I),S.BotCards[I].X);
    if(Count>1) return FString::Printf(TEXT("TIED AT %d"),Best);
    if(Top==Me.GetPlayerId()) return TEXT("YOU LEAD");
    return FString::Printf(TEXT("%s LEADS   %d"),*Display(S,Me,Top).ToUpper(),Best);
}

struct FLayout
{
    float Scale,Width,Height,FeedLeft,FeedTop;
    FLayout(float W,float H):Scale(FMath::Min(W/1440.f,H/810.f)),Width(W/Scale),Height(H/Scale),
        FeedLeft(Width-390),FeedTop(148){}
    static constexpr float Pitch=39,RowHeight=35,BodyWidth=270,BodyHeight=18;
    float NameHeight() const {return FMath::Clamp(12.f/Scale,15.f,BodyHeight);}
};

// Measure at the minimum readable height. A short name gives the other
// player its unused space. Keep the final digits of otherwise similar aliases.
static FString NamePair(const FString& First,const FString& Second,TFunctionRef<float(const FString&)> Measure)
{
    const FString Separator=TEXT("  /  ");
    const FString Full=First+Separator+Second;
    if(Measure(Full)<=FLayout::BodyWidth) return Full;
    const float Space=FLayout::BodyWidth-Measure(Separator);
    const float FirstWidth=Measure(First),SecondWidth=Measure(Second);
    auto Fit=[&](const FString& Name,float Width,float OtherWidth){
        const float Budget=Space-FMath::Min(Space*.5f,OtherWidth);
        if(Width<=Budget || Name.Len()<=3) return Name;
        auto Short=[&](int32 Keep){return Name.Left(Keep)+TEXT("...")+Name.Right(2);};
        int32 Low=1,High=Name.Len()-3;
        while(Low<High){
            const int32 Mid=(Low+High+1)/2;
            if(Measure(Short(Mid))<=Budget) Low=Mid;
            else High=Mid-1;
        }
        return Short(Low);
    };
    return Fit(First,FirstWidth,SecondWidth)+Separator+Fit(Second,SecondWidth,FirstWidth);
}
}

void AArenaState::Announce(FName Kind,int32 PlayerId,int32 Detail,const FString& Weapon)
{
    if(!HasAuthority() || bLobbyOpen || FreeRun || Winner>=0) return;
    FArenaAnnouncement E;
    E.Kind=Kind; E.At=Elapsed; E.Serial=++LastAnnouncement; E.PlayerId=PlayerId; E.Detail=Detail; E.Weapon=Weapon;
    if(ArenaFeed::Insert(Announcements,E)) ForceNetUpdate();
}

void AArenaHUD::DrawMatchInfo(const AArenaRunner* Hero,const AArenaState* State)
{
    using namespace ArenaFeed;
    if(!Canvas || Canvas->SizeX<=0 || Canvas->SizeY<=0 || !Hero || !State || !Hero->Scorecard() ||
       Hero->bMenu || Hero->bFrontTravel || State->bLobbyOpen || State->Winner>=0 ||
       (ArenaPointer::Standings(PlayerOwner,Hero->Bindings.Key(EKeys::Tab)))) return;
    const auto& Me=*Hero->Scorecard();
    const FLayout Layout(Canvas->SizeX,Canvas->SizeY);
    const float S=Layout.Scale,Center=Layout.Width*.5f;
    const bool High=Hero->bContrast;
    const FLinearColor Ink(.004f,.009f,.019f,High?1.f:.93f), White=FLinearColor::White;
    const FLinearColor Mint=High?FLinearColor::Yellow:FLinearColor(.16f,1.f,.72f);
    const FLinearColor Amber(1.f,.67f,.2f), Sky(.35f,.83f,1.f), Coral(1.f,.39f,.3f);
#if WITH_EDITOR
    const bool Inspect=FParse::Param(FCommandLine::Get(),TEXT("FeedLayout"));
    TArray<FBox2D,TInlineAllocator<24>> Drawn;
#endif
    auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){
#if WITH_EDITOR
        if(Inspect && (X<20 || Y<20 || X+W>Layout.Width-20 || Y+H>Layout.Height-20)){
            UE_LOG(LogTemp,Error,TEXT("FEED panel outside safe area"));
        }
#endif
        DrawRect(Color,X*S,Y*S,W*S,H*S);
    };
    auto Text=[&](const FString& Value,float X,float Y,float H,float W,FLinearColor Color,float Align=0.f){
        if(Value.IsEmpty()) return;
        auto* Font=FArenaUIStyle::CanvasFont();
        float TW,TH;
        GetTextSize(Value,TW,TH,Font,1);
        const float Scale=S*FMath::Min(H/FMath::Max(TH,1.f),W/FMath::Max(TW,1.f));
#if WITH_EDITOR
        if(Inspect){
            const FVector2D Pos(X*S-TW*Scale*Align,Y*S-TH*Scale*.5f);
            const FBox2D Bounds(Pos,Pos+FVector2D(TW*Scale,TH*Scale));
            if(Bounds.Min.X<16*S || Bounds.Max.X>Canvas->SizeX-16*S || Bounds.Min.Y<16*S ||
               Bounds.Max.Y>Canvas->SizeY-16*S || Drawn.ContainsByPredicate([&](const FBox2D& B){return B.Intersect(Bounds);})){
                UE_LOG(LogTemp,Error,TEXT("FEED text geometry conflict %s"),*Value);
            }
            Drawn.Add(Bounds);
            if(High && Color.A>.99f && (Ink.A<1 || (Color.GetLuminance()+.05f)/(Ink.GetLuminance()+.05f)<4.5f)){
                UE_LOG(LogTemp,Error,TEXT("FEED contrast ratio failed %s"),*Value);
            }
        }
#endif
        DrawText(Value,Color,X*S-TW*Scale*Align,Y*S-TH*Scale*.5f,Font,Scale);
    };
    if(Hero->bCleanView){
#if WITH_EDITOR
        if(Inspect && State->Elapsed>2.4f && State->Elapsed<2.8f){
            UE_LOG(LogTemp,Display,TEXT("FEED layout clean"));
        }
#endif
        if(State->Warmup>0) Text(FString::Printf(TEXT("READY   %d"),FMath::CeilToInt(State->Warmup)),Center,66,28,220,White,.5f);
        return;
    }
    const bool Surge=State->Rules.Title=="SURGE";
    // The map ends at 358 and the clock starts at 480 on the narrowest
    // layout. Keep this inside that gutter, above the flag and class panels.
    if(bShowHUD){
        const float Left=Surge?350.f:364.f;
        const float Width=Surge?124.f:110.f;
        const bool Review=!ArenaBuildLabel::Iteration().IsEmpty();
        Box(Left,24,Width,49,Ink);
        Text(ArenaBuildLabel::Version(),Left+Width*.5f,Review?38.f:48.5f,Review?25.f:27.f,Width-8,Mint,.5f);
        if(Review) Text(ArenaBuildLabel::Iteration(),Left+Width*.5f,60,18,Width-8,White,.5f);
    }
    const auto& Playlist=State->PlaylistRules();
    if(!State->FreeRun){
        const bool Countdown=State->Warmup>0,OT=State->Overtime;
        const bool Salt=Playlist.IsTacticalPlaylist();
        const int Left=State->SecondsLeft();
        const bool bRoundFreeze=Playlist.IsFreezePlaylist() && !State->CaptureGame();
        const FString Time=Countdown?FString::Printf(TEXT("READY   %d"),FMath::CeilToInt(State->Warmup)):
            OT?FString(TEXT("OVERTIME")):bRoundFreeze?FString::Printf(TEXT("ROUND %d"),State->RoundNumber):
            Salt?State->Flow.Phase.ToString().ToUpper():
            State->TimeLimit?FString::Printf(TEXT("%02d:%02d"),Left/60,Left%60):FString(TEXT("UNTIMED"));
        const FString Limit=OT?FString(Playlist.OvertimeBanner):
            bRoundFreeze?FString::Printf(TEXT("FIRST TO %d TEAM POINTS"),State->Rules.Goal):Salt?FString(TEXT("MODERN STRIKE")):
            FString::Printf(TEXT("FIRST TO %d %s"),State->Rules.Goal,
                Surge?(State->Rules.Goal==1?TEXT("POINT"):TEXT("POINTS")):Playlist.ScoreUnit(State->Rules.Goal));
        const FLinearColor Accent=OT || (State->TimeLimit>0 && Left<11 && !Countdown)?Amber:Mint;
        Box(Center-240,24,480,49,Ink);
        Box(Center-240,24,480,3,Accent);
        Box(Center-68,33,1,31,FLinearColor(.13f,.2f,.27f));
        Text(Time,Center-154,49,24,150,Accent,.5f);
        Text(Limit,Center+84,41,15,284,White,.5f);
        Text(Standing(*State,Me),Center+84,59,15,284,Accent,.5f);
#if WITH_EDITOR
        if(Inspect && State->Elapsed>0){
            UE_LOG(LogTemp,Display,TEXT("FEED layout %dx%d clock=%s target=%s high=%d competitive=%d score=%d"),
                Canvas->SizeX,Canvas->SizeY,*Time,*Limit,High,Hero->bCompetitive,State->TeamScores.X+State->TeamScores.Y);
        }
#endif
    }
    if(!Surge){
        const float R=Layout.Width-24;
        Box(R-302,24,302,49,Ink);
        if(State->TeamGame()){
            const bool Red=Me.Team==0 && !Me.IsOnlyASpectator(), Blue=Me.Team==1 && !Me.IsOnlyASpectator();
            if(Red || Blue) Box(R-(Red?302:151),70,151,3,Red?Coral:Sky);
            Text(Red?TEXT("RED   /   YOU"):TEXT("RED"),R-285,48,16,88,Coral);
            Text(FString::FromInt(State->TeamScores.X),R-164,48,26,42,White,1);
            Text(Blue?TEXT("BLUE   /   YOU"):TEXT("BLUE"),R-138,48,16,88,Sky);
            Text(FString::FromInt(State->TeamScores.Y),R-12,48,26,42,White,1);
        }else{
            Text(State->FreeRun?FString(TEXT("FREE RUN")):FString::Printf(TEXT("%d   FRAGS       %d   DOWN"),Me.Frags,Me.Deaths),R-151,48,21,274,White,.5f);
        }
    }
    auto Task=Objective(*State,*Hero,Me);
    const bool Flags=Playlist.IsCapturePlaylist() && State->Flags.Num()==2;
    if(Flags && (Hero->Health<=0 || Me.IsOnlyASpectator() || Task.Title.IsEmpty()))
        Task={TEXT("FLAG STATUS")};
    if(!Task.Title.IsEmpty() && (Flags || Hero->Health>0 || Hero->Frozen) && !State->FreeRun){
        using namespace ArenaLiveLayout;
        const float X=ObjectiveX,Y=Flags?ObjectiveY:103,Height=Flags?ObjectiveH:52;
        const float Top=Y+(Flags?15:26);
        Box(X,Y,ObjectiveW,Height,Ink);
        Box(X,Y,3,Height,Mint);
        if(Task.Directed){
            const FVector Dir=Task.At-Hero->GetActorLocation();
            const float Delta=FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(float(Hero->GetControlRotation().Yaw),float(Dir.Rotation().Yaw)));
            const FVector2D Forward(FMath::Sin(Delta),-FMath::Cos(Delta)),Side(-Forward.Y,Forward.X),Mid(X+28,Top);
            const FVector2D Tip=Mid+Forward*12,Base=Mid-Forward*8;
            for(float Sign:{-1.f,1.f}){
                const auto End=Base+Side*(Sign*9);
                DrawLine(Tip.X*S,Tip.Y*S,End.X*S,End.Y*S,Mint,3*S);
            }
            DrawLine(Tip.X*S,Tip.Y*S,Base.X*S,Base.Y*S,Mint,3*S);
            Text(FString::Printf(TEXT("%.0f m"),Dir.Size()/100.),X+338,Top,18,62,Mint,1);
        }
        Text(Task.Title,X+(Flags?50:56),Top,18,Task.Directed?218:280,White);
        if(Flags){
            for(int32 Side=0;Side<2;++Side){
                const auto& Flag=State->Flags[Side];
                const float At=Y+42+24*Side;
                Text(Side?TEXT("BLUE FLAG"):TEXT("RED FLAG"),X+15,At,17,99,Side?Sky:Coral);
                FString Detail=Status(Flag,State->Elapsed,Me.GetPlayerId());
                if(Flag.Carrier>=0 && Flag.Carrier!=Me.GetPlayerId()){
                    Detail=Carrier(Display(*State,Me,Flag.Carrier,24),[&](const FString& Value){
                        float W,H;
                        GetTextSize(Value,W,H,FArenaUIStyle::CanvasFont(),1);
                        return 17*W<=216*H;
                    });
                }
                Text(Detail,X+338,At,17,216,Flag.Home()?White:Flag.Carrier==Me.GetPlayerId()?Mint:Amber,1);
#if WITH_EDITOR
                if(Inspect && State->Elapsed>0)
                    UE_LOG(LogTemp,Display,TEXT("FEED flag side=%d status=%s task=%s"),Side,*Detail,*Task.Title);
#endif
            }
        }
    }
    int Row=0;
    const auto* Shopper=Cast<ASaltRunner>(Hero);
    for(int I:Visible(State->Announcements,State->Elapsed,Me.FeedAfter)){
        const auto& E=State->Announcements[I];
        if(E.Kind=="Buy" && Shopper && Shopper->bBuyMenuOpen) continue;
        FLine Line=Describe(E,*State,Me);
        if(Line.Tag.IsEmpty()) continue;
#if WITH_EDITOR
        // Exercise the actual font, fit and draw path without adding a fake
        // score, player or announcement to the match.
        const bool WidePair=Inspect && Row==0 && State->Elapsed>.5f && State->Elapsed<.9f;
        if(WidePair) Line={TEXT("FRAG"),TEXT("WWWWWWWWWWWWWWWWWW01"),TEXT("WWWWWWWWWWWWWWWWWW02")};
#endif
        if(!Line.Second.IsEmpty()){
            Line.Text=NamePair(Line.Text,Line.Second,[&](const FString& Value){
                float TW,TH;
                GetTextSize(Value,TW,TH,FArenaUIStyle::CanvasFont(),1);
                return TW*Layout.NameHeight()/FMath::Max(1.f,TH);
            });
        }
#if WITH_EDITOR
        if(WidePair){
            float W,H;
            GetTextSize(Line.Text,W,H,FArenaUIStyle::CanvasFont(),1);
            const float Pixels=S*FMath::Min(FLayout::BodyHeight,H*FLayout::BodyWidth/FMath::Max(1.f,W));
            if(H<=0 || W<=0 || Pixels<11.99f || !Line.Text.Contains(TEXT("01  /  W")) || !Line.Text.EndsWith(TEXT("02"))){
                UE_LOG(LogTemp,Error,TEXT("FEED wide pair unreadable %.2f px %s"),Pixels,*Line.Text);
            }else{
                UE_LOG(LogTemp,Display,TEXT("FEED pair %dx%d height=%.2f px %s"),Canvas->SizeX,Canvas->SizeY,Pixels,*Line.Text);
            }
        }
#endif
        const float Alpha=E.Opacity(State->Elapsed);
        auto Fade=[&](FLinearColor C){C.A*=Alpha;return C;};
        const float X=Layout.FeedLeft,Y=Layout.FeedTop+FLayout::Pitch*Row++;
        const auto Hue=E.Priority()>=3?Amber:E.PlayerId==Me.GetPlayerId()?Mint:Sky;
        Box(X,Y,366,FLayout::RowHeight,Fade(Ink));
        Box(X,Y,3,FLayout::RowHeight,Fade(Hue));
        Text(Line.Tag,X+14,Y+17,15,61,Fade(Hue));
        Text(Line.Text,X+83,Y+17,FLayout::BodyHeight,FLayout::BodyWidth,Fade(White));
    }
}

#include "ArenaFeedProof.inl"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFeedNamesTest,"ModArena.Lobby.FeedNames",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFeedNamesTest::RunTest(const FString& Parameters)
{
    using namespace ArenaFeed;
    const FString A=TEXT("WWWWWWWWWWWWWWWWWW01"),B=TEXT("WWWWWWWWWWWWWWWWWW02");
    for(FIntPoint Size:{FIntPoint(1024,768),FIntPoint(1440,810),FIntPoint(2560,1080)}){
        const FLayout Layout(Size.X,Size.Y);
        auto Measure=[&](const FString& Value){
            float Width=0;
            for(TCHAR Ch:Value) Width+=(Ch==TEXT('W') ? .95f : .4f)*Layout.NameHeight();
            return Width;
        };
        const auto Pair=NamePair(A,B,Measure);
        TestTrue(TEXT("wide names fit with both suffixes"),Pair.Contains(TEXT("...01  /  W")) &&
            Pair.EndsWith(TEXT("...02")) && Measure(Pair)<=FLayout::BodyWidth && Layout.NameHeight()*Layout.Scale>=11.99f);
        TestEqual(TEXT("short pair unchanged"),NamePair(TEXT("You"),TEXT("Bot 02"),Measure),FString(TEXT("You  /  Bot 02")));
        const auto Local=NamePair(A,TEXT("You"),Measure);
        TestTrue(TEXT("unused width goes to longer name"),Local.EndsWith(TEXT("01  /  You")) &&
            Local.Find(TEXT("..."))>Pair.Find(TEXT("...")) && Measure(Local)<=FLayout::BodyWidth);
        const auto Other=NamePair(TEXT("You"),A,Measure);
        TestTrue(TEXT("local label stays in first position"),Other.StartsWith(TEXT("You  /  W")) &&
            Other.EndsWith(TEXT("...01")) && Other.Len()==Local.Len());
    }
    return true;
}
#endif
