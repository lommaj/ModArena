#if WITH_EDITOR
#include "Engine/World.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"

void AArenaMode::CheckMatchFeed(float Dt)
{
    if(!Match || Match->Warmup>0 || Match->bLobbyOpen || Players.IsEmpty()) return;
    static bool Done=false;
    if(Done) return;
    auto* P=Players[0].Get();
    auto* Me=P->Scorecard();
    if(!Me) return;
    auto& S=*Match;
    static int Step=0;
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("FeedFilm"));
    auto Stop=[&](bool Good){
        Done=true;
        if(Good){UE_LOG(LogTemp,Display,TEXT("FEED verified %s step=%d serial=%d"),*S.Playlist,Step,S.LastAnnouncement);}
        else {UE_LOG(LogTemp,Error,TEXT("FEED failed %s step=%d elapsed=%.2f serial=%d"),*S.Playlist,Step,S.Elapsed,S.LastAnnouncement);}
        FPlatformMisc::RequestExit(false);
    };
    auto Has=[&](FName Kind){
        for(int I:ArenaFeed::Visible(S.Announcements,S.Elapsed,Me->FeedAfter))
            if(S.Announcements[I].Kind==Kind) return true;
        return false;
    };
    auto Shot=[&](int N){
        if(Film){
            const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/FeedFilm")/FString::Printf(TEXT("Frame%02d.png"),N));
            FScreenshotRequest::RequestScreenshot(Path,false,false);
        }
        ++Step;
    };
    if(S.Elapsed>30 || S.Winner>=0){Stop(false);return;}
    if(S.Playlist=="CTF"){
        if(FParse::Param(FCommandLine::Get(),TEXT("FeedLayout"))){
            static bool Pressed=false,SettingsKey=false;
            // Leave F8 active through Standings and Clean View, then close
            // it with the same keyboard control used to open the panel.
            const bool SettingsTap=(S.Elapsed>.21f && S.Elapsed<.32f) ||
                (S.Elapsed>3.6f && S.Elapsed<3.72f);
            if(SettingsTap!=SettingsKey){
                auto* PC=GetWorld()->GetFirstPlayerController();
                PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::F8,
                    SettingsTap?IE_Pressed:IE_Released,SettingsTap?1.f:0.f,false,FPlatformTime::Cycles64()));
                SettingsKey=SettingsTap;
            }
            if((S.Elapsed>.5f && S.Elapsed<3.5f && P->SettingsTimer<=0) ||
               (S.Elapsed>3.95f && P->SettingsTimer>0)){Stop(false);return;}
            const bool Hold=S.Elapsed>1.38f && S.Elapsed<1.95f;
            if(Hold!=Pressed){
                auto* PC=GetWorld()->GetFirstPlayerController();
                PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Tab,
                    Hold?IE_Pressed:IE_Released,Hold?1.f:0.f,false,FPlatformTime::Cycles64()));
                Pressed=Hold;
            }
            P->bCleanView=S.Elapsed>2.32f && S.Elapsed<2.88f;
            P->bContrast=S.Elapsed>1.08f;
        }
        const int Team=Me->Team,Enemy=1-Team;
        auto Place=[&](FVector Target){
            P->SetActorLocation(Target+FVector(0,0,88),false,nullptr,ETeleportType::TeleportPhysics);
            P->GetController()->SetControlRotation(FRotator(-4,(HomeFlags[Team]-P->GetActorLocation()).Rotation().Yaw,0));
            UpdateObjectives(0);
        };
        if(Step==0 && S.Elapsed>.36f){
            if(!Has("Live") || !ArenaFeed::Objective(S,*P,*Me).Directed){Stop(false);return;}
            Shot(1);
        }else if(Step==1 && S.Elapsed>1.2f){
            Place(HomeFlags[Enemy]);
            auto Task=ArenaFeed::Objective(S,*P,*Me);
            if(!Has("objective.take") || !Task.At.Equals(CaptureZones[Team])){Stop(false);return;}
            Shot(2);
        }else if(Step==2 && S.Elapsed>2.1f){
            ReleaseFlags(Me->GetPlayerId(),false);
            P->SetActorLocation((HomeFlags[Enemy]+HomeFlags[Team])*.5+FVector(0,0,120));
            if(!Has("objective.drop") || !ArenaFeed::Objective(S,*P,*Me).Title.Contains("DROPPED")){Stop(false);return;}
            Shot(3);
        }else if(Step==3 && S.Elapsed>3.f){
            Place(S.Flags[Enemy].Position);
            Place(CaptureZones[Team]);
            if(S.TeamScores[Team]!=1 || !Has("objective.capture") || !S.Flags[Enemy].Home()){Stop(false);return;}
            Shot(4);
        }else if(Step==4 && S.Elapsed>4.f){
            ResetRunner(P);
            if(!ArenaFeed::Visible(S.Announcements,S.Elapsed,Me->FeedAfter).IsEmpty()){Stop(false);return;}
            ++Step;
        }else if(Step==5 && S.Elapsed>8.4f){
            Stop(ArenaFeed::Visible(S.Announcements,S.Elapsed,0).IsEmpty());
        }
    }else if(S.FreezeGame() && Players.Num()==4){
        auto* Ally=Players[2].Get();
        P->Shield=Ally->Shield=30;
        if(Step==0 && S.Elapsed>.35f){
            P->SetActorLocation({-950,0,92});
            Ally->SetActorLocation({-820,0,92});
            P->GetController()->SetControlRotation({0,0,0});
            FreezeRunner(Ally,Players[1].Get());
            if(!Has("objective.freeze") || !ArenaFeed::Objective(S,*P,*Me).Directed){Stop(false);return;}
            Shot(5);
        }else if(Step==1 && S.Elapsed>2.5f){
            if(!Has("objective.thaw") || Ally->Frozen || ArenaFeed::Objective(S,*P,*Me).Directed){Stop(false);return;}
            Shot(6);
        }else if(Step==2 && S.Elapsed>3.f) Stop(true);
    }else if(S.Playlist=="SALTRUN"){
        if(Step==0 && S.Elapsed>.4f && S.Flow.Phase=="Buy"){
            if(!Has("Buy")){Stop(false);return;}
            P->bCleanView=true;
            Shot(7);
        }else if(Step==1 && S.Elapsed>1.f){
            P->bCleanView=false;
            if(S.Flow.Phase=="Live"){
                if(!Has("Live") || Has("Buy")){Stop(false);return;}
                Shot(8);
            }
        }else if(Step==2 && S.Elapsed>20.7f) Stop(true);
    }
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFlagReadoutTest,"ModArena.Lobby.FlagReadout",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFlagReadoutTest::RunTest(const FString& Parameters)
{
    using namespace ArenaLiveLayout;
    for(int32 Team:{0,1}){
        TArray<FArenaFlag> Flags;
        Flags.SetNum(2);
        auto& Own=Flags[Team];
        auto& Away=Flags[1-Team];
        Own.Capture=FVector(20,30,40);
        Own.Position=FVector(-190,30,0);
        Away.Position=FVector(700,60,0);
        auto Task=[&](){return Route(Flags,Team,42);};
        TestTrue(TEXT("route to opposing flag"),Task().At==Away.Position && Task().Title.Contains(Team?TEXT("RED"):TEXT("BLUE")));
        TestEqual(TEXT("home state"),Status(Own,3,42),FString(TEXT("HOME")));
        Away.Carrier=42;
        TestTrue(TEXT("deliver to distinct capture zone"),Task().At==Own.Capture && Task().Title==TEXT("DELIVER TO BASE"));
        TestEqual(TEXT("you hold enemy flag"),Status(Away,3,42),FString(TEXT("YOU CARRY")));
        Own.Carrier=123;
        TestTrue(TEXT("both carried, stop opponent"),Task().At==Own.Position && Task().Title==TEXT("STOP THEIR CARRIER"));
        Own.Carrier=-1;
        Own.ReturnAt=20;
        TestTrue(TEXT("both away, recover first"),Task().At==Own.Position && Task().Title==TEXT("RETURN OUR FLAG"));
        TestEqual(TEXT("round up last second"),Status(Own,19.99f,42),FString(TEXT("DROPPED  /  1s")));
        TestEqual(TEXT("late update never implies home"),Status(Own,20.1f,42),FString(TEXT("RETURNING")));
        Own.ReturnAt=0;
        Away.Carrier=7;
        TestTrue(TEXT("escort"),Task().At==Away.Position && Task().Title==TEXT("ESCORT OUR CARRIER"));
        Away.Carrier=-1;
        Away.ReturnAt=25;
        TestTrue(TEXT("recover opposing drop"),Task().At==Away.Position && Task().Title.Contains(TEXT("DROPPED")));
        TestFalse(TEXT("unassigned spectator has no route"),Route(Flags,-1,42).Directed);
        TestFalse(TEXT("no player ID never implies possession"),Route(Flags,Team,-1).Directed);
        Flags.Reset();
        TestFalse(TEXT("before replication"),Route(Flags,Team,42).Directed);
    }
    auto Fits=[](const FString& Name){return Name.Len()<=16;};
    const auto Short=Carrier(TEXT("WWWWWWWWWWWWWWWWW #2"),Fits);
    TestTrue(TEXT("preserve duplicate name suffix"),Fits(Short) && Short.StartsWith(TEXT("WITH  W")) && Short.EndsWith(TEXT(" #2")));
    for(FIntPoint Size:{FIntPoint(1024,768),FIntPoint(1280,720),FIntPoint(1920,1080),FIntPoint(2560,1080),FIntPoint(3840,2160)}){
        const ArenaFeed::FLayout L(Size.X,Size.Y);
        const float Mid=L.Width*.5f;
        TestTrue(TEXT("clock and profile above objectives and settings"),ObjectiveY>73 && SettingsTop>73);
        TestTrue(TEXT("flag readout, controls and feed stay separate"),
            ObjectiveX+ObjectiveW<Mid-CenterHalf && Mid+CenterHalf<L.FeedLeft && ObjectiveY+ObjectiveH<=160);
        TestTrue(TEXT("notice below settings"),NoticeTop(true)>SettingsTop+SettingsHeight && NoticeTop(true)+NoticeHeight<=180);
        TestTrue(TEXT("readable status height"),17*L.Scale>=12.f);
        TestTrue(TEXT("vote above live standings"),VoteCenter(L.Height,true)-17>0 &&
            VoteCenter(L.Height,true)+17<(L.Height-810)*.5f+55);
        TestFalse(TEXT("ally marker clears notice"),MarkerClear(L.Width,L.Height,Mid,170,89,true,true));
        TestTrue(TEXT("ally marker resumes"),MarkerClear(L.Width,L.Height,Mid,190,89,true,true));
        TestFalse(TEXT("long marker clears feed"),MarkerClear(L.Width,L.Height,L.FeedLeft-50,215,89,false,false));
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFeedTest,"ModArena.Lobby.MatchFeed",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFeedTest::RunTest(const FString& Parameters)
{
    using namespace ArenaFeed;
    TArray<FArenaAnnouncement> Events;
    auto Post=[&](int N,FName Kind){
        FArenaAnnouncement E; E.Serial=N; E.Kind=Kind; E.At=1;
        return Insert(Events,E);
    };
    TestTrue(TEXT("first event"),Post(1,"objective.capture"));
    TestFalse(TEXT("repeated serial"),Post(1,"frag"));
    Post(2,"objective.thaw"); Post(3,"Buy");
    for(int I=4;I<=80;++I) Post(I,"frag");
    TestEqual(TEXT("server cap"),Events.Num(),MaxEvents);
    auto Order=Visible(Events,1,0);
    TestEqual(TEXT("client cap"),Order.Num(),Rows);
    if(Order.Num()!=Rows) return false;
    TestTrue(TEXT("critical notices retained, newest first on ties"),
        Events[Order[0]].Kind=="Buy" && Events[Order[1]].Kind=="objective.thaw" && Events[Order[2]].Kind=="objective.capture");
    TestTrue(TEXT("respawn barrier"),Visible(Events,1,80).IsEmpty());
    TestTrue(TEXT("opacity during fade"),Events[0].Opacity(5.7f)>0 && Events[0].Opacity(5.7f)<1);
    TestTrue(TEXT("expired notices removed"),Visible(Events,6,0).IsEmpty());
    for(FIntPoint Size:{FIntPoint(1024,768),FIntPoint(1440,810),FIntPoint(1920,1080),FIntPoint(2560,1080),FIntPoint(3840,2160)}){
        const FLayout L(Size.X,Size.Y);
        TestTrue(TEXT("safe feed area"),L.FeedLeft+366<=L.Width-24 && L.FeedTop>132 &&
            L.FeedLeft>L.Width*.5f+240 && L.FeedTop+Rows*L.Pitch<L.Height*.5f-100);
    }
    return true;
}
#endif
