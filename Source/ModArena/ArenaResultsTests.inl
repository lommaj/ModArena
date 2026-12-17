// Exercise the frame handler directly. No OS cursor, server travel or process exit.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaResultsTest,"ModArena.Lobby.Results",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaResultsTest::RunTest(const FString& Parameters)
{
    using namespace ArenaResults;
    using E=EResultAction;
    for(const ENetMode Mode:{NM_Standalone,NM_ListenServer,NM_Client}){
        const bool Guest=Mode==NM_Client;
        const E First=Guest?E::Leave:E::Rematch;
        // Absolute button centers in a 1440x810 design, then independently
        // scaled to an ultrawide display and a 4:3 display with letterboxing.
        for(const FIntPoint Size:{FIntPoint(1440,810),FIntPoint(2560,1080),FIntPoint(1024,768)}){
            const FResultScreen Screen(Size.X,Size.Y,Mode);
            int32 Row=2,Page=1,Rows=32;
            FVector2D Previous=FVector2D::ZeroVector;
            auto Pixel=[&](float X,float Y){
                const double Scale=FMath::Min(Size.X/1440.,Size.Y/810.);
                return FVector2D(Size.X*.5+(X-720)*Scale,Size.Y*.5+(Y-405)*Scale);
            };
            auto Input=[&](FKey Key,FVector2D Pos,bool Opening=false){
                return Screen.Input(Row,Page,Rows,Opening,&Pos,Previous,[&](FKey K){return K==Key;});
            };
            const FVector2D LeftButton=Pixel(Guest?440:347,653),Quit=Pixel(Guest?1000:1093,653);
            const FVector2D Back=Pixel(1098,585),Next=Pixel(1248,585);
            const FKey Click=EKeys::LeftMouseButton;
            TestEqual(TEXT("button count"),Screen.Actions,Guest?2:3);
            TestTrue(TEXT("finishing shot swallowed"),Input(Click,Quit,true)==E::None && Row==0 && Page==0);
            TestTrue(TEXT("stationary cursor preserves focus"),Input(FKey(),Quit)==E::None && Row==0);
            TestTrue(TEXT("first action by Enter"),Input(EKeys::Enter,Quit)==First);
            TestTrue(TEXT("click first"),Input(Click,LeftButton)==First);
            TestTrue(TEXT("hover quit"),Input(FKey(),Quit)==E::None && Row==Screen.Actions-1);
            TestTrue(TEXT("Tab wraps under stationary pointer"),Input(EKeys::Tab,Quit)==E::None && Row==0);
            TestTrue(TEXT("click without motion selects pointed button"),Input(Click,Quit)==E::Quit);
            TestTrue(TEXT("click gutter inert"),Input(Click,Pixel(Guest?720:534,653))==E::None);
            TestTrue(TEXT("click below button inert"),Input(Click,Pixel(1093,687))==E::None);
            TestTrue(TEXT("next arrow"),Input(Click,Next)==E::None && Page==1);
            TestTrue(TEXT("next arrow clamped"),Input(Click,Next)==E::None && Page==1);
            TestTrue(TEXT("previous arrow"),Input(Click,Back)==E::None && Page==0);
            const auto Combined=Screen.Input(Row,Page,Rows,false,&Next,Previous,
                [](FKey K){return K==EKeys::LeftMouseButton || K==EKeys::Enter;});
            TestTrue(TEXT("paging click absorbs simultaneous confirm"),Combined==E::None && Page==1);
            Input(Click,Back);
            TestTrue(TEXT("PageDown"),Input(EKeys::PageDown,Back)==E::None && Page==1);
            TestTrue(TEXT("scroll up"),Input(EKeys::MouseScrollUp,Back)==E::None && Page==0);
            TestTrue(TEXT("scroll down"),Input(EKeys::MouseScrollDown,Back)==E::None && Page==1);
            TestTrue(TEXT("PageUp"),Input(EKeys::PageUp,Back)==E::None && Page==0);
            Input(Click,Next);
            Rows=16;
            TestTrue(TEXT("departures hide arrows and clamp page"),Input(Click,Next)==E::None && Page==0);
            TestTrue(TEXT("R requires restart authority"),Input(EKeys::R,Next)==(Guest?E::None:E::Rematch));
            TestTrue(TEXT("Escape leaves"),Input(EKeys::Escape,Next)==E::Leave);
            Input(FKey(),LeftButton);
            TestTrue(TEXT("left wraps"),Input(EKeys::Left,LeftButton)==E::None && Row==Screen.Actions-1);
            TestTrue(TEXT("space confirms quit"),Input(EKeys::SpaceBar,LeftButton)==E::Quit);
            TestTrue(TEXT("right wraps"),Input(EKeys::Right,LeftButton)==E::None && Row==0);
            if(!Guest) TestTrue(TEXT("middle button leaves"),Input(Click,Pixel(720,653))==E::Leave);
            if(Mode==NM_ListenServer){
                TestEqual(TEXT("host returns group to room"),FString(Screen.Label(0)),FString(TEXT("REOPEN ROOM")));
                TestEqual(TEXT("host exit closes room"),FString(Screen.Label(1)),FString(TEXT("CLOSE ROOM")));
            }
            if(Guest) for(int32 I=0;I<Screen.Actions;++I)
                TestTrue(TEXT("guest cannot restart"),Screen.Action(I)!=E::Rematch);
        }
    }

    // Traverse each column exactly as the HUD does, including odd final pages.
    for(const int32 Size:{0,1,8,9,16,17,31,32,33}){
        int32 Seen=0;
        for(int32 I=0;I<PageCount(Size);++I){
            const FRankPage P(Size,I,false);
            TestTrue(TEXT("page starts at next unseen rank"),P.Start==Seen && P.Count<=16 && P.Stride<=8);
            for(int32 Col=0;Col<P.Columns;++Col)
                for(int32 R=0;R<P.Stride && Col*P.Stride+R<P.Count;++R)
                    TestEqual(TEXT("rank shown once"),P.Start+Col*P.Stride+R,Seen++);
        }
        TestEqual(TEXT("every participant shown"),Seen,Size);
    }
    const FRankPage Live(32,1,true);
    TestTrue(TEXT("Tab shows full room"),Live.Start==0 && Live.Count==32 && Live.Stride==16);
    TArray<FResultEntry> Rows={
        {TEXT("Viewer"),8,0,25,0,false,true,false},
        {TEXT("Remote"),12,1,1,3,false,false,false},
        {TEXT("Bot"),AArenaState::BotId(0),1,9,1,true,false,true}
    };
    Rank(Rows,12,false,false,false);
    TestTrue(TEXT("server-declared remote winner above viewer"),Rows[0].Id==12 && Rows[1].Local);
    Rank(Rows,1,true,true,false);
    TestTrue(TEXT("winning team first, active before frozen"),Rows[0].Id==12 && Rows[1].Frozen && Rows[2].Local);
    Rank(Rows,12,false,false,true);
    TestTrue(TEXT("live standings rank by score"),Rows[0].Local && Rows[1].Bot);
    return true;
}
