#include "ArenaRoomLayout.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRoomReadability,"ModArena.Lobby.RoomReadability",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaRoomReadability::RunTest(const FString&)
{
    if(!GEngine || !TestNotNull(TEXT("Lobby font"),GEngine->GetMediumFont())) return false;
    UCanvas* Metrics=NewObject<UCanvas>();
    const FIntPoint Sizes[]={{1024,768},{1920,1080},{2560,1080},{3840,2160}};
    struct FCase { int32 Count,Bots; bool Teams; };
    const FCase Cases[]={{1,4,false},{4,4,true},{6,2,true},{7,1,false},{8,0,true},{8,0,false},{2,-1,true},{9,0,true}};
    for(const FIntPoint Size:Sizes) for(const FCase C:Cases){
        const FString Id=FString::Printf(TEXT("%dx%d seats=%d bots=%d teams=%d "),Size.X,Size.Y,C.Count,C.Bots,C.Teams);
        const float K=FMath::Min(Size.X/1440.f,Size.Y/810.f);
        const FVector2D Origin((Size.X-1440*K)*.5f,(Size.Y-810*K)*.5f);
        TArray<ArenaRoomLayout::FSeat> Seats;
        for(int32 I=0;I<C.Count;++I){
            const FString Name=I==0?FString::ChrN(20,'W'):FString::ChrN(17,'W')+FString::Printf(TEXT(" #%d"),I+1);
            Seats.Add({Name,C.Teams?I%2:-1,I==0,I%2==1,I==C.Count-1});
        }
        TArray<FBox2D> Rows,Labels;
        TArray<FString> Values;
        auto Box=[&](float X,float Y,float W,float H,FLinearColor){
            const FBox2D Rect(Origin+FVector2D(X,Y)*K,Origin+FVector2D(X+W,Y+H)*K);
            TestTrue(Id+TEXT("roster clears match card and notices"),Y>=424 && Y+H<=670 && X>=784 && X+W<=1350);
            if(!Rows.IsEmpty()) TestTrue(Id+TEXT("separate rows"),Rows.Last().Max.Y<Rect.Min.Y);
            Rows.Add(Rect);
        };
        auto Text=[&](const FString& Value,float X,float Y,float Height,float Width,FLinearColor,bool Right=false){
            // Match AArenaHUD::DrawLobby's font and its height/width constraints.
            float W=0,H=0;
            Metrics->TextSize(GEngine->GetMediumFont(),Value,W,H,1,1);
            const float FontScale=FMath::Min(Height/FMath::Max(1.f,H),Width/FMath::Max(1.f,W));
            const FVector2D TopLeft=Origin+FVector2D(X-(Right?W*FontScale:0),Y-H*FontScale*.5f)*K;
            const FBox2D Rect(TopLeft,TopLeft+FVector2D(W,H)*FontScale*K);
            const FString Label=Id+Value;
            TestTrue(Label+TEXT(" readable line height"),Rect.GetSize().Y>=12 && W>0);
            const FBox2D Bounds=Rows.IsEmpty()?FBox2D(Origin+FVector2D(784,185)*K,Origin+FVector2D(1350,422)*K):Rows.Last();
            TestTrue(Label+TEXT(" contained by panel and viewport"),Bounds.IsInside(Rect.Min) && Bounds.IsInside(Rect.Max)
                && Rect.Min.X>0 && Rect.Min.Y>0 && Rect.Max.X<Size.X && Rect.Max.Y<Size.Y);
            for(int32 I=0;I<Labels.Num();++I) if(Labels[I].Intersect(Rect))
                AddError(Label+TEXT(" intersects ")+Values[I]);
            Labels.Add(Rect);
            Values.Add(Value);
        };
        ArenaRoomLayout::Draw(*Metrics,{},Seats,C.Bots,15,C.Teams?TEXT("TDM"):TEXT("DM"),
            TEXT("FOUNDRY    /    30 frags    /    10:00"),TEXT("LONGESTYARD"),Box,Text);
        const int32 Visible=FMath::Min(C.Count,8);
        TestEqual(Id+TEXT("roster count"),Rows.Num(),Visible);
        TestTrue(Id+TEXT("active rules"),Values.Contains(TEXT("Low gravity / Double jump / Rocket jump / Penetration")));
        if(C.Bots>=0) TestTrue(Id+TEXT("reservation"),Values.Contains(C.Bots?
            FString::Printf(TEXT("Reserved bot slots  /  %d"),C.Bots):FString(TEXT("Humans only"))));
        TestTrue(Id+TEXT("local marker"),Values.Contains(TEXT("YOU")));
        if(C.Count>8) TestTrue(Id+TEXT("overflow indicated"),Values.Contains(TEXT("SHOWING 8 / 9")));
        for(int32 I=0;I<Visible;++I){
            const auto& Seat=Seats[I==Visible-1?C.Count-1:I];
            auto InRow=[&](const FString& Value,bool Suffix=false){
                if(!Rows.IsValidIndex(I)) return false;
                for(int32 J=0;J<Values.Num();++J) if(Rows[I].IsInside(Labels[J].GetCenter())
                    && (Suffix?Values[J].EndsWith(Value):Values[J]==Value)) return true;
                return false;
            };
            TestTrue(Id+Seat.Name,InRow(Seat.Name.Right(3),true) && InRow(TEXT("YOU"))==Seat.Local);
            TestTrue(Id+TEXT("ready status"),InRow(Seat.Host?TEXT("HOST"):Seat.Ready?TEXT("READY"):TEXT("WAITING")));
            if(C.Teams) TestTrue(Id+TEXT("team label"),InRow(Seat.Team==0?TEXT("RED"):TEXT("BLUE")));
        }
    }
    return !HasAnyErrors();
}
#endif
