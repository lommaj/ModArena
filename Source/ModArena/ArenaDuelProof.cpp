#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaInstance.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

// Only send normal game input. Never set transforms, inventory, sight, health
// or points. A fresh process selects the same settings a player would use.
namespace ArenaDuelProof
{
enum class EStep { Setup, Options, Slots, Travel, Play, Results, Return, Done };
struct FJourney
{
    EStep Step=EStep::Setup;
    TWeakObjectPtr<AArenaState> Old;
    TArray<FKey> Keys;
    FKey Held;
    int32 Cursor=0,Round=0,Clicks=0,Axes=0;
    float Age=0,Delay=0;
    bool Back=false,Right=false;
    FVector Spawn=FVector::ZeroVector;
    double Travelled=0;

    void Tick(AArenaState& S,float Dt)
    {
        if(Step==EStep::Done) return;
        auto* PC=S.GetWorld()->GetFirstPlayerController();
        auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        auto* G=S.GetGameInstance<UArenaInstance>();
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("DUELINPUT failed reason=%s step=%d cursor=%d round=%d time=%.2f row=%d slots=%d hp=%d travel=%.1f axes=%d clicks=%d"),
                Why,int32(Step),Cursor,Round,S.Elapsed,P?P->FrontRow:-1,G?G->SoloRivals:-1,
                P?P->Health:-1,Travelled,Axes,Clicks);
            Step=EStep::Done;
            FPlatformMisc::RequestExit(false);
        };
        if((Age+=Dt)>15.f || S.GetNetMode()!=NM_Standalone) return Fail(TEXT("timeout or wrong world"));
        if(!P || !G || !P->Scorecard() || P->bFrontTravel) return;
        auto Go=[&](EStep Next){Step=Next;Age=0;Cursor=0;};
        const auto Device=FInputDeviceId::CreateFromInternalId(0);
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,Device,K,Down?IE_Pressed:IE_Released,
                Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        auto Tap=[&](FKey K){Key(K,true); Held=K; Delay=.1f;};
        if(Held.IsValid()){Key(Held,false);Held=FKey();}
        if((Delay-=Dt)>0) return;
        auto* Me=P->Scorecard();
        switch(Step){
        case EStep::Setup:
            if(!P->bFrontFocus || Age<.5f) return;
            if(!S.bLobbyOpen || P->FrontPage || P->FrontRow || P->ChoiceMode || P->ChoiceMap ||
               P->GoalChoice || G->SoloRivals!=4) return Fail(TEXT("default lobby"));
            Keys={EKeys::Down,EKeys::Down,EKeys::Right,EKeys::Right,EKeys::Down,EKeys::Down,
                EKeys::Right,EKeys::Up,EKeys::Up,EKeys::Up,EKeys::Up,
                EKeys::G,EKeys::Down,EKeys::Down,EKeys::Down,EKeys::Down,EKeys::Down};
            Go(EStep::Options); break;
        case EStep::Options:
            if(Keys.IsValidIndex(Cursor)){Tap(Keys[Cursor++]);return;}
            if(P->FrontPage!=2 || P->FrontRow!=5 || P->ChoiceMap!=2 || P->GoalChoice!=1)
                return Fail(TEXT("options"));
            Go(EStep::Slots); break;
        case EStep::Slots:{
            constexpr int32 Counts[]={4,3,2,1,0,4,0,1};
            if(Cursor<UE_ARRAY_COUNT(Counts)){
                if(G->SoloRivals!=Counts[Cursor] || P->ChoiceBots!=4 || P->ChoiceBits ||
                   !P->LobbyOptions(true,false).Contains(TEXT("?BotSlots=4"))) return Fail(TEXT("count or hosted leak"));
                UE_LOG(LogTemp,Display,TEXT("DUELINPUT slots=%d"),G->SoloRivals);
                Tap(Cursor<5?EKeys::Left:Cursor<7?EKeys::Right:EKeys::Escape);
                ++Cursor;
                return;
            }
            if(P->FrontPage || P->FrontRow || P->ChoiceMode || !P->LobbyOptions(false,false).Contains(TEXT("?BotSlots=1")))
                return Fail(TEXT("launch settings"));
            Old=&S; Tap(EKeys::Enter); Go(EStep::Travel); break;}
        case EStep::Travel:
            if(Old.Get()==&S) return;
            if(S.bLobbyOpen || S.Playlist!="DM" || S.Layout!="Foundry" || S.BotSlots!=1 || S.Rules.Goal!=1 ||
               S.Warmup<=0 || S.Elapsed || S.Winner!=-1 || P->bResultsFocus || Me->Deaths || Me->Frags ||
               S.PlayerArray.Num()!=1 || !S.BotCards.IsEmpty() || P->Health!=100) return Fail(TEXT("fresh duel"));
            Spawn=P->GetActorLocation(); Travelled=0; Clicks=Axes=0;
            ++Round;
            UE_LOG(LogTemp,Display,TEXT("DUELINPUT warmup round=%d slots=%d"),Round,S.BotSlots);
            Go(EStep::Play);break;
        case EStep::Play:{
            if(S.Warmup>0 || S.Elapsed<.033f) return;
            AArenaRunner* Rival=nullptr;
            for(const auto& Card:S.PlayerArray) if(Card && Card->IsABot()) Rival=Cast<AArenaRunner>(Card->GetPawn());
            if(S.PlayerArray.Num()!=2 || !Rival || !Rival->Scorecard() || Rival->Scorecard()->GetPlayerId()!=10001 ||
               Me->IsABot() || Me->Team!=-1 || Rival->Scorecard()->Team!=-1) return Fail(TEXT("participants"));
            auto Hold=[&](FKey K,bool& Was,bool Down){if(Was!=Down){Key(K,Down); Was=Down;}};
            Hold(EKeys::S,Back,S.Elapsed<.28f);
            Hold(EKeys::D,Right,S.Elapsed<.18f);
            Travelled=FMath::Max(Travelled,FVector::Dist2D(Spawn,P->GetActorLocation()));
            if(S.Winner>=0){
                if(S.Winner!=Me->GetPlayerId() || Me->Frags!=1 || Me->Deaths || Rival->Scorecard()->Deaths!=1 ||
                   Rival->Scorecard()->Frags || !Clicks || !Axes || Travelled<70) return Fail(TEXT("player did not win"));
                UE_LOG(LogTemp,Display,TEXT("DUELINPUT win round=%d player=%d travel=%.1f axes=%d clicks=%d"),
                    Round,S.Winner,Travelled,Axes,Clicks);
                Go(EStep::Results); return;
            }
            if(S.Elapsed<.35f) return;
            const FVector Eye=P->Eyes->GetComponentLocation(),At=Rival->GetActorLocation();
            const FRotator View=PC->GetControlRotation();
            const auto Error=((At-Eye).Rotation()-View).GetNormalized();
            // Inject mouse deltas through the configured 0.07 sensitivity.
            // Observe the actual view next frame and close any remaining gap.
            auto Aim=[&](FKey Axis,double Angle){
                if(FMath::Abs(Angle)<.05) return;
                const float Delta=float(FMath::Clamp(Angle*.45,-8.,8.))/(.07f*P->LookScale);
                PC->InputKey(FInputKeyEventArgs(nullptr,Device,Axis,Delta,Dt,1,FPlatformTime::Cycles64()));
                ++Axes;
            };
            Aim(EKeys::MouseX,Error.Yaw);
            Aim(EKeys::MouseY,Error.Pitch*(P->bInvertPitch?-1:1));
            if(Rival->ProtectedNow() || S.Elapsed<1.08f) return;
            FHitResult Visible;
            S.GetWorld()->LineTraceSingleByChannel(Visible,Eye,Eye+View.Vector()*4000.,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(RunnerDuel),false,P));
            if(Visible.GetActor()==Rival){Tap(EKeys::LeftMouseButton);++Clicks;}
            break;}
        case EStep::Results:
            if(!P->bResultsFocus || Age<.35f) return;
            if(P->ResultsRow || S.Winner!=Me->GetPlayerId()) return Fail(TEXT("results"));
            Old=&S;
            Tap(Round==1?EKeys::Enter:EKeys::Escape);
            Go(Round==1?EStep::Travel:EStep::Return); break;
        case EStep::Return:
            if(Old.Get()==&S || !P->bFrontFocus) return;
            if(!S.bLobbyOpen || P->FrontPage || P->FrontRow || G->SoloRivals!=1 || S.Winner>=0 ||
               P->ChoiceMap!=2 || P->GoalChoice!=1 || Me->Deaths || Me->Frags || S.PlayerArray.Num()!=1)
                return Fail(TEXT("return"));
            UE_LOG(LogTemp,Display,TEXT("DUELINPUT complete rounds=%d slots=%d"),Round,G->SoloRivals);
            Go(EStep::Done);
            FPlatformMisc::RequestExit(false);break;
        default: break;
        }
    }
};
void Check(AArenaState& S,float Dt)
{
    static FJourney Journey;
    Journey.Tick(S,Dt);
}
}
#endif
