#include "ArenaMode.h"

#if WITH_EDITOR
#include "ArenaTeamBots.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ArenaRivalFilm
{
// The existing ActiveBotMatch observer has no pawn. Only the broadcast
// camera, score strip and frame requests belong to this standalone take.
struct FTake
{
    static constexpr int32 Count=4, Frames=360;
    TWeakObjectPtr<ACameraActor> Camera;
    FDelegateHandle Tick,Draw;
    FString Folder;
    int32 Frame=0,Shared=0,SeenFrags=0,Frags=0,LastSerial=0;
    int32 Together[Count][Count]={};
    float LastTime=-1;
    bool Done=false;
    FVector Focus={0,0,95};

    void Stop(const TCHAR* Error=nullptr)
    {
        Done=true;
        if(Error) UE_LOG(LogTemp,Error,TEXT("RIVALFILM frame=%d shared=%d frags=%d witnessed=%d error=%s"),
            Frame,Shared,Frags,SeenFrags,Error);
        FPlatformMisc::RequestExit(false);
    }

    void Direct(UWorld* World,ELevelTick,float Dt)
    {
        if(Done || !World || World->WorldType!=EWorldType::Game) return;
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        auto* S=World->GetGameState<AArenaState>();
        if(!Mode || !S || !S->Ready) return;
        auto* PC=World->GetFirstPlayerController();
        auto* Card=PC?PC->GetPlayerState<AArenaPlayer>():nullptr;
        if(!Card || PC->GetPawn() || !Card->IsOnlyASpectator() || !ArenaTeams::ActiveBenchmark(*Mode) ||
           !ArenaTeams::SoloDeathmatch(*Mode) || S->Layout!="Foundry" || S->Winner>=0)
            return Stop(TEXT("expected a standalone Foundry DM observer"));
        if(!Camera.IsValid()){
            FString Id;
            if(!FParse::Value(FCommandLine::Get(),TEXT("RivalTake="),Id) || Id.IsEmpty() || Id.Len()>32)
                return Stop(TEXT("missing take ID"));
            for(TCHAR C:Id) if(!FChar::IsDigit(C)) return Stop(TEXT("invalid take ID"));
            Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/RivalFilm")/Id);
            auto* Cam=World->SpawnActor<ACameraActor>();
            if(!Cam) return Stop(TEXT("camera"));
            Camera=Cam;
            auto* Lens=Cam->GetCameraComponent();
            Lens->bConstrainAspectRatio=false;
            Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
            Lens->PostProcessSettings.MotionBlurAmount=0;
            PC->bAutoManageActiveCameraTarget=false;
            PC->SetViewTarget(Cam);
        }
        if(S->Elapsed>13.f) return Stop(TEXT("missing rendered frames"));

        // Drift along the two open galleries below the overhead ring. Bias the
        // center toward live, unprotected runners. Hold a wide establishing
        // shot before moving in, then cut once to the opposite gallery.
        FVector Sum=FVector::ZeroVector;
        double Weight=0;
        for(const AArenaRunner* P:Mode->Players){
            if(!IsValid(P) || P->Health<=0) continue;
            const double W=P->ProtectedNow()?.35:1.;
            Sum+=P->GetActorLocation()*W;
            Weight+=W;
        }
        if(Weight>0) Focus=FMath::VInterpTo(Focus,Sum/Weight,Dt,3.);
        const double Time=S->Elapsed;
        const double Side=Time<6.?-1.:1.;
        const double T=FMath::SmoothStep(0.,1.,(Time<6.?Time:Time-6.)/6.);
        const FVector At(.8*Focus.X,FMath::Clamp(.7*Focus.Y,-325.,325.),FMath::Clamp(Focus.Z,88.,220.));
        const FVector Eye(.65*At.X+Side*(185.-340.*T),Side*(915.-112.*T),535.-135.*T);
        Camera->SetActorLocationAndRotation(Eye,(At-Eye).Rotation());
        Camera->GetCameraComponent()->SetFieldOfView(float(81.-10.*T));
    }

    void Record(AHUD* HUD,UCanvas*)
    {
        if(Done || !Camera.IsValid() || !HUD || HUD->GetWorld()!=Camera->GetWorld()) return;
        auto* World=HUD->GetWorld();
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        auto* S=World->GetGameState<AArenaState>();
        auto* PC=HUD->GetOwningPlayerController();
        if(!S || S->Warmup>0 || S->Elapsed<.2f || S->Elapsed==LastTime) return;
        if(!PC || PC->GetViewTarget()!=Camera.Get() || PC->GetPawn() || !Mode ||
           Mode->Players.Num()!=Count || !S->BotCards.IsEmpty() || !FMath::IsNearlyEqual(World->GetDeltaSeconds(),1.f/60.f,.00001f))
            return Stop(TEXT("camera, roster or fixed clock"));
        if(Frame==Frames){
            if(Shared<45 || Frags<2 || SeenFrags<1) return Stop(TEXT("insufficient shared action"));
            const FString Result=FString::Printf(TEXT("Foundry frames=%d shared=%d frags=%d witnessed=%d"),Frame,Shared,Frags,SeenFrags);
            if(!FFileHelper::SaveStringToFile(Result,*(Folder/TEXT("Complete.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                return Stop(TEXT("completion marker"));
            return Stop();
        }
        if(LastTime>=0 && S->Elapsed-LastTime<.025f) return;
        if(LastTime>=0 && S->Elapsed-LastTime>.04f) return Stop(TEXT("missed simulation step"));
        LastTime=S->Elapsed;
        int32 Width,Height;
        PC->GetViewportSize(Width,Height);
        if(Width!=1280 || Height!=720) return Stop(TEXT("viewport"));
        const FLinearColor Ink(.004f,.009f,.017f,.94f),White=FLinearColor::White;
        const FLinearColor Colors[Count]={{.19f,1,.77f},{1,.66f,.17f},{.28f,.73f,1},{1,.38f,.55f}};
        auto Text=[HUD](const FString& Value,float X,float Y,float W,float H,FLinearColor Color){
            auto* Font=GEngine->GetMediumFont();
            float TW,TH;
            HUD->GetTextSize(Value,TW,TH,Font);
            const float Scale=FMath::Min(W/FMath::Max(1.f,TW),H/FMath::Max(1.f,TH));
            HUD->DrawText(Value,Color,X-TW*Scale*.5f,Y-TH*Scale*.5f,Font,Scale);
        };
        HUD->DrawRect(Ink,22,16,1236,64);
        Text(TEXT("FOUNDRY  /  DM"),137,48,201,30,White);
        Text(FString::Printf(TEXT("%02d:%02d"),S->SecondsLeft()/60,S->SecondsLeft()%60),1187,48,105,34,White);
        FVector2D Centers[Count];
        bool Visible[Count]={},Pair=false;
        FString Names[Count];
        int32 Total=0;
        for(int32 I=0;I<Count;++I){
            const AArenaRunner* P=Mode->Players[I];
            const auto* Card=IsValid(P)?P->Scorecard():nullptr;
            const auto* Body=Card?P->GetMesh():nullptr;
            if(!Card || !Card->IsABot() || Card->GetPlayerId()!=10001+I || !Body ||
               !Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Rook"))
                return Stop(TEXT("missing live Rook roster"));
            const float X=260.f+214.f*I;
            Names[I]=Card->GetPlayerName().ToUpper();
            Total+=Card->Frags;
            Text(Names[I],X+66,44,125,32,Colors[I]);
            Text(FString::FromInt(Card->Frags),X+163,44,52,39,White);
            HUD->DrawRect({.044f,.063f,.085f},X+5,68,185,5);
            if(P->Health<=0 || P->IsHidden() || !Body->IsVisible()) continue;
            HUD->DrawRect(Colors[I],X+5,68,1.85f*FMath::Min(P->Health,100),5);
            FVector2D Top(0.,0.),Bottom(0.,0.);
            const FVector Pos=P->GetActorLocation();
            if(!PC->ProjectWorldLocationToScreen(Pos,Centers[I]) ||
               !PC->ProjectWorldLocationToScreen(Pos+FVector(0,0,95),Top) ||
               !PC->ProjectWorldLocationToScreen(Pos-FVector(0,0,82),Bottom) ||
               Centers[I].X<42 || Centers[I].X>1238 || Top.Y<102 || Bottom.Y>640 || Bottom.Y-Top.Y<53 ||
               World->LineTraceTestByChannel(Camera->GetActorLocation(),Pos,ECC_Visibility,
                   FCollisionQueryParams(SCENE_QUERY_STAT(RivalCamera),false,P))) continue;
            Visible[I]=true;
            HUD->DrawRect(Ink,Top.X-16,Top.Y-12,32,10);
            HUD->DrawRect(Colors[I],Top.X-14,Top.Y-10,28,6);
            for(int32 J=0;J<I;++J){
                if(!Visible[J] || FVector2D::Distance(Centers[I],Centers[J])<82.) continue;
                Together[I][J]=Together[J][I]=Frame+1;
                Pair=true;
            }
        }
        if(Pair) ++Shared;
        const FArenaAnnouncement* Latest=nullptr;
        for(const auto& E:S->Announcements){
            if(E.Kind!=TEXT("frag")) continue;
            const int32 A=E.PlayerId-10001,B=E.Detail-10001;
            if(A<0 || A>=Count || B<0 || B>=Count || A==B) return Stop(TEXT("unknown scoring pair"));
            if(!Latest || E.Serial>Latest->Serial) Latest=&E;
            if(E.Serial>LastSerial){
                ++Frags;
                // A death hides the victim's live mesh. Require both contestants
                // together on a recorded frame in the preceding quarter second.
                if(Together[A][B] && Frame+1-Together[A][B]<=7) ++SeenFrags;
            }
        }
        if(Total!=Frags) return Stop(TEXT("score and announcements disagree"));
        LastSerial=S->LastAnnouncement;
        if(Latest && S->Elapsed-Latest->At<2.f){
            const int32 A=Latest->PlayerId-10001,B=Latest->Detail-10001;
            HUD->DrawRect(Ink,370,648,540,52);
            Text(Names[A],465,674,158,32,Colors[A]);
            Text(TEXT("FRAGGED"),640,674,142,25,White);
            Text(Names[B],815,674,158,32,Colors[B]);
        }
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("concurrent capture"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frame++),false,false);
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("RivalFilm")) || !FParse::Param(Args,TEXT("game")) ||
       !FParse::Param(Args,TEXT("RenderOffscreen")) || !FParse::Param(Args,TEXT("ActiveBotMatch"))) return;
    static FTake Take;
    Take.Tick=FWorldDelegates::OnWorldPreActorTick.AddRaw(&Take,&FTake::Direct);
    Take.Draw=AHUD::OnHUDPostRender.AddRaw(&Take,&FTake::Record);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{
        FWorldDelegates::OnWorldPreActorTick.Remove(Take.Tick);
        AHUD::OnHUDPostRender.Remove(Take.Draw);
    });
});
}
#endif
