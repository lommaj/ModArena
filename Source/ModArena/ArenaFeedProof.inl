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
            static bool Pressed=false;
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
