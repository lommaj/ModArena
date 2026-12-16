#include "ArenaMode.h"
#include "ArenaGear.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
namespace ArenaBenchmark {bool ObserveCanvas(int32 Width,int32 Height);}
#endif

void AArenaHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    auto* Hero=Cast<AArenaRunner>(GetOwningPawn());
    if(!State || !Hero || !Hero->Scorecard() || !Canvas) return;
    if(State->bFromLobby){
        if(Hero->bFrontTravel || State->bLobbyOpen || Hero->bMenu){ DrawLobby(Hero,State); return; }
        if(State->Winner>=0){ DrawResults(Hero,State); return; }
        if(PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::Tab)){ DrawResults(Hero,State,true); return; }
    }
    if(Hero->bCleanView && !Hero->bMenu) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("Survey"))){
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if(!ArenaBenchmark::ObserveCanvas(Canvas->SizeX,Canvas->SizeY)) return;
#else
        return;
#endif
    }
    if(Hero->bMenu){DrawMenu(Hero,State);return;}
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    const FLinearColor Ice(.08f,.85f,1), Red(1,.12f,.035f), White(1,1,1), Ink(.004f,.009f,.018f,.8f);
    auto Label=[&](FString T,float X,float Y,float Size,FLinearColor Color,bool Center=false){
        float Width,Height;
        GetTextSize(T,Width,Height,GEngine->GetMediumFont(),Size*S);
        DrawText(T,Color,X-(Center?Width*.5f:0),Y,GEngine->GetMediumFont(),Size*S);
    };
    float X=W*.5f,Y=H*.5f;
    if(Hero->Hurt>0) DrawRect({1,0,0,Hero->Hurt*.48f},0,0,W,H);
    DrawRect(Ink,24*S,24*S,334*S,49*S);
    DrawRect(Ice,24*S,24*S,4*S,49*S);
    FString Place=State->Layout==TEXT("PumpHouse")?TEXT("PUMP HOUSE"):State->Layout.ToUpper();
    Label(Place,43*S,37*S,1.38f,White);
    Label(State->Rules.Title==TEXT("ORBIT")?TEXT("LOW GRAVITY"):State->Rules.Title==TEXT("FOUNDRY")?FString(TEXT("STANDARD")):State->Rules.Title.Left(12),229*S,41*S,1.02f,Ice);
    DrawRect(Ink,W-302*S,24*S,278*S,49*S);
    if(State->TeamGame()){
        const int32 Side=Hero->Scorecard()->Team;
        Label(FString::Printf(TEXT("%s    RED  %d     BLUE  %d"),*State->Playlist,State->TeamScores.X,State->TeamScores.Y),W-163*S,39*S,1.14f,White,true);
        FString Task=Side==0?TEXT("RED TEAM"):TEXT("BLUE TEAM");
        if(State->Flags.IsValidIndex(Side)){
            if(State->Flags[1-Side].Carrier==Hero->Scorecard()->GetPlayerId()) Task+=TEXT("  /  CARRYING FLAG");
            if(!State->Flags[Side].Home()) Task+=TEXT("  /  RECOVER FLAG");
        }
        DrawRect(Ink,X-192*S,24*S,384*S,49*S);
        Label(Task,X,39*S,1.06f,Side==0?Red:Ice,true);
        for(auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card==Hero->Scorecard() || Card->Team!=Side || !Card->GetPawn()) continue;
            const auto Here=Project(Card->GetPawn()->GetActorLocation()+FVector(0,0,115));
            const auto* Mate=Cast<AArenaRunner>(Card->GetPawn());
            if(Here.Z>0) Label(Mate && Mate->Frozen?TEXT("THAW"):TEXT("ALLY"),Here.X,Here.Y,.85f,Side==0?Red:Ice,true);
        }
    }
    else if(State->FreeRun) Label(TEXT("FREE RUN"),W-163*S,39*S,1.2f,Ice,true);
    else Label(FString::Printf(TEXT("%02d / %02d    %s     %02d  DOWN"),Hero->Scorecard()->Frags,State->Rules.Goal,
        State->Rules.Title=="SURGE"?TEXT("PTS"):TEXT("FRAGS"),Hero->Scorecard()->Deaths),W-163*S,39*S,1.2f,White,true);
    DrawRect(Ink,24*S,H-108*S,268*S,84*S);
    Label(FString::FromInt(Hero->Health),42*S,H-105*S,3.25f,White);
    Label(TEXT("VITALS"),170*S,H-84*S,1.1f,Ice);
    for(int i=0;i<10;i++) DrawRect(i*10<Hero->Health?(Hero->Health>30?Ice:Red):FLinearColor(.12f,.15f,.18f), (43+23*i)*S,H-47*S,20*S,8*S);
    DrawRect(Ink,X-70*S,H-80*S,140*S,40*S);
    Label(FString::Printf(TEXT("%.1f  m/s"),Hero->GetVelocity().Size2D()/100.),X,H-71*S,1.4f,White,true);
    if(!UArenaGear::Draw(this,Hero,State)){
        DrawRect(Ink,W-304*S,H-108*S,280*S,84*S);
        Label(TEXT("F4  NEXT MAP      F5  FREE RUN"),W-286*S,H-92*S,1.16f,Ice);
        Label(TEXT("F2 LAB    F3 RULES    R RESTART"),W-286*S,H-62*S,1.08f,White);
    }
    if(Hero->SettingsTimer>0){
        DrawRect(Ink,X-288*S,83*S,576*S,92*S);
        DrawRect(Ice,X-288*S,83*S,4*S,92*S);
        Label(FString::Printf(TEXT("%s     FOV %.0f     MOUSE %.1f     %s"),
            Hero->bFieldCamera?TEXT("FIELD"):TEXT("CLEAR"),
            Hero->PlayerFov>0?Hero->PlayerFov:State->Rules.Fov,Hero->LookScale,
            Hero->bInvertPitch?TEXT("INVERTED"):TEXT("NORMAL")),X,94*S,1.28f,Ice,true);
        Label(TEXT("F6  LOOK      F7  HIDE HUD      [  ]  FOV      -  =  SENSITIVITY"),X,123*S,1.06f,White,true);
        Label(TEXT("I  INVERT Y       BACKSPACE  RESET       F8  CLOSE"),X,146*S,1.06f,White,true);
    }
    if(!State->bFromLobby && State->Elapsed<10){
        DrawRect(Ink,X-331*S,H-137*S,662*S,40*S);
        Label(TEXT("WASD MOVE    SPACE HOP    LMB PULSE    RMB BURST    ESC MENU"),X,H-126*S,1.16f,White,true);
    }
    if(State->Winner<0 && !Hero->bListingMissing && !Hero->SettingsTimer && !State->FreeRun &&
       (State->TimeLimit>0 || State->Playlist=="CTF" || State->Playlist=="TDM")){
        const int32 Left=FMath::Max(0,State->TimeLimit-FMath::FloorToInt(State->Elapsed));
        FString Clock=State->TimeLimit>0?FString::Printf(TEXT("%02d:%02d"),Left/60,Left%60):FString(TEXT("UNTIMED"));
        if(State->Overtime){
            Clock=State->Playlist=="CTF"?TEXT("OVERTIME    /    NEXT CAPTURE WINS"):
                State->Playlist=="TDM"?TEXT("OVERTIME    /    NEXT TEAM FRAG WINS"):TEXT("OVERTIME    /    TAKE THE LEAD TO WIN");
        }else if(State->Playlist=="CTF" || State->Playlist=="TDM"){
            Clock+=FString::Printf(TEXT("    /    FIRST TO %d %s"),State->Rules.Goal,
                State->Playlist=="CTF"?(State->Rules.Goal==1?TEXT("CAPTURE"):TEXT("CAPTURES")):(State->Rules.Goal==1?TEXT("FRAG"):TEXT("FRAGS")));
        }
        Label(Clock,X,104*S,1.18f,White,true);
    }
    if(Hero->bListingMissing) Label(TEXT("HOST LISTING EXPIRED     /     L  LEAVE MATCH"),X,106*S,1.12f,Red,true);
    if(!State->Notice.IsEmpty()) Label(State->Notice,X,82*S,1.14f,Red,true);
    if(State->Warmup>0) Label(FString::Printf(TEXT("READY    %d"),FMath::CeilToInt(State->Warmup)),X,Y-112*S,2,Ice,true);
    if(State->Playlist=="SALTRUN" && Hero->Health<=0) Label(TEXT("OUT THIS ROUND"),X,Y-72*S,1.45f,Red,true);
    else if(Hero->Frozen) Label(FString::Printf(TEXT("FROZEN   /   THAW  %d%%"),int32(Hero->Thaw)),X,Y-72*S,1.4f,Ice,true);
    else if(Hero->Health<=0) Label(TEXT("RESPAWNING"),X,Y-72*S,1.45f,Red,true);
    auto CueLabel=[&](const TCHAR* Name,float Left,float Top,FLinearColor Color){
        DrawRect(Ink,Left-60*S,Top-6*S,120*S,32*S);
        Label(Name,Left,Top,1.2f,Color,true);
    };
    if(Hero->DamageCue>0) CueLabel(TEXT("DAMAGE"),88*S,H-141*S,Red);
    if(Hero->SupplyCue>0) CueLabel(TEXT("+ HEALTH"),228*S,H-141*S,Ice);
    if(Hero->FragCue>0) CueLabel(TEXT("FRAG"),W-163*S,86*S,Ice);
    if(Hero->CueTime>0 && Hero->Cue<9){
        // Only an explicit server miss should display MISS.
        const TCHAR* Names[]={TEXT(""),TEXT("HIT"),TEXT(""),TEXT(""),TEXT("PULSE"),TEXT("BURST"),TEXT("LIFT"),TEXT(""),TEXT("MISS")};
        CueLabel(Names[Hero->Cue],X,Y+48*S,Hero->Cue==8?White:Ice);
    }
    if(Hero->bContrast){
        DrawRect(FLinearColor::Black,X-5*S,Y-5*S,10*S,10*S);
        DrawRect(FLinearColor::Yellow,X-3*S,Y-3*S,6*S,6*S);
    }
    float Gap=(6+Hero->Flash*90)*S;
    for(float D:{-1.f,1.f}){
        // Keep both reticle styles visible against sunlit concrete and pale suits.
        DrawLine(X+D*(Gap-S),Y,X+D*(Gap+8*S),Y,Ink,4*S);
        DrawLine(X,Y+D*(Gap-S),X,Y+D*(Gap+8*S),Ink,4*S);
        DrawLine(X+D*Gap,Y,X+D*(Gap+7*S),Y,White,2*S);
        DrawLine(X,Y+D*Gap,X,Y+D*(Gap+7*S),White,2*S);
        if(Hero->Confirm>0) for(float E:{-1.f,1.f}) DrawLine(X+D*10*S,Y+E*10*S,X+D*18*S,Y+E*18*S,Red,3*S);
    }
    DrawRect(Ice,X-S,Y-S,2*S,2*S);
    if(!State->BotCards.IsEmpty() && PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::Tab)){
        struct FStanding {FString Name; int32 Frags,Deaths; bool Local;};
        TArray<FStanding> Rows;
        for(const auto& PS:State->PlayerArray) if(auto* C=Cast<AArenaPlayer>(PS.Get())){
            const bool Me=C==Hero->Scorecard();
            Rows.Add({Me?FString(TEXT("YOU")):FString::Printf(TEXT("PLAYER  %d"),C->GetPlayerId()),C->Frags,C->Deaths,Me});
        }
        for(int32 I=0;I<State->BotCards.Num();++I){
            const auto& Card=State->BotCards[I];
            Rows.Add({FString::Printf(TEXT("BOT  %02d"),I+1),Card.X,Card.Y,false});
        }
        Rows.StableSort([](const FStanding& A,const FStanding& B){return A.Frags==B.Frags?A.Deaths<B.Deaths:A.Frags>B.Frags;});
        const int32 Count=FMath::Min(12,Rows.Num());
        float Top=Y-(Count*18+42)*S;
        DrawRect(Ink,X-243*S,Top,486*S,(Count*36+80)*S);
        Label(FString::Printf(TEXT("ROUND   %02d"),State->RoundNumber),X-208*S,Top+19*S,1.38f,Ice);
        Label(TEXT("FRAGS      DOWN"),X+40*S,Top+19*S,1.2f,White);
        for(int32 I=0;I<Count;++I){
            const auto& Row=Rows[I];
            const auto Tint=Row.Local?Ice:White;
            const float At=Top+(60+36*I)*S;
            Label(Row.Name,X-208*S,At,1.28f,Tint);
            Label(FString::FromInt(Row.Frags),X+72*S,At,1.28f,Tint,true);
            Label(FString::FromInt(Row.Deaths),X+179*S,At,1.28f,Tint,true);
        }
        return;
    }
    if(State->Winner>=0){
        DrawRect(Ink,0,Y-80*S,W,160*S);
        Label(State->Winner==(State->TeamGame()?Hero->Scorecard()->Team:Hero->Scorecard()->GetPlayerId())?TEXT("ROUND CLEAR"):TEXT("ROUND OVER"),X,Y-57*S,3.4f,Ice,true);
        const bool Network=GetNetMode()!=NM_Standalone;
        const FString Hint=Network?(!State->BotCards.IsEmpty()?TEXT("TAB   STANDINGS"):TEXT("WAITING FOR HOST")):TEXT("R   PLAY AGAIN");
        Label(FString::Printf(TEXT("%.1f SECONDS      /      %s"),State->Elapsed,*Hint),X,Y+22*S,1.4f,White,true);
    }
}
