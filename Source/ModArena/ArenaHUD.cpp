#include "Core/ArenaHUD.h"
#include "UI/ArenaUIStyle.h"
#include "ArenaMode.h"
#include "ArenaLiveLayout.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
#include "Conversion/SaltRun.h"
#include "Conversion/RelayMode.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "ArenaPortrait.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ArenaPointer.h"
#include "ArenaReticle.h"

#if WITH_EDITOR
namespace ArenaHUDProof {void Observe(AArenaRunner& H,const AArenaState& State,bool Tab,int32 Width,int32 Height);}
#endif

#if !UE_BUILD_SHIPPING && !UE_SERVER
namespace ArenaBenchmark {bool ObserveCanvas(int32 Width,int32 Height);}
#endif

void AArenaHUD::DrawText(const FString& Text,FLinearColor TextColor,float ScreenX,float ScreenY,UFont* Font,float Scale,bool bScalePosition)
{
    if(!IsCanvasValid_WarnIfNot() || Text.IsEmpty()) return;
    if(bScalePosition){ ScreenX*=Scale; ScreenY*=Scale; }
    UFont* UseFont=Font?Font:FArenaUIStyle::CanvasFont();
    if(UseFont && UseFont->FontCacheType==EFontCacheType::Runtime && Scale>0.f){
        const float BasePt=FMath::Max(6.f,static_cast<float>(UseFont->LegacyFontSize));
        const float TargetPt=BasePt*Scale;
        const float ClampedPt=FMath::Clamp(TargetPt,8.f,112.f);
        const FSlateFontInfo FontInfo(UseFont,ClampedPt,NAME_None);
        FCanvasTextItem TextItem(FVector2D(ScreenX,ScreenY),FText::FromString(Text),FontInfo,TextColor);
        const float Residual=TargetPt/ClampedPt;
        TextItem.Scale=FVector2D(Residual,Residual);
        // Subtle drop shadow on light text for crisp contrast over bright geometry; skip on dark ink over bright mint tiles.
        const float Luma=0.299f*TextColor.R+0.587f*TextColor.G+0.114f*TextColor.B;
        if(Luma>0.30f) TextItem.EnableShadow(FLinearColor(0.f,0.f,0.f,0.52f*TextColor.A),FVector2D(1.f,1.f));
        Canvas->DrawItem(TextItem);
        return;
    }
    Super::DrawText(Text,TextColor,ScreenX,ScreenY,UseFont,Scale,false);
}

void AArenaHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    auto* Hero=Cast<AArenaRunner>(GetOwningPawn());
    if(!Hero || !State || !State->bLobbyOpen || Hero->FrontPage!=7 || Hero->bFrontTravel)
        ArenaPortrait::Release(this);
    if(!State || !Hero || !Hero->Scorecard() || !Canvas) return;
#if WITH_EDITOR
    static const bool Probe=FParse::Param(FCommandLine::Get(),TEXT("HUDContrastProof"));
    if(Probe) ArenaHUDProof::Observe(*Hero,*State,ArenaPointer::Standings(PlayerOwner,Hero->Bindings.Key(EKeys::Tab)),Canvas->SizeX,Canvas->SizeY);
#endif
    if(State->bFromLobby){
        if(Hero->bFrontTravel || State->bLobbyOpen || Hero->bMenu){ DrawLobby(Hero,State); return; }
        if(State->Winner>=0){ DrawResults(Hero,State); return; }
        if(ArenaPointer::Standings(PlayerOwner,Hero->Bindings.Key(EKeys::Tab))){ DrawResults(Hero,State,true); DrawReturnVote(Hero,State); return; }
        DrawReturnVote(Hero,State);
    }
    // The camera may follow another runner. Only use their public name here.
    // Keep the viewer's own preferences and do not draw a gameplay reticle,
    // hit cues or resource readouts over another player's view.
    if(State->Playlist==TEXT("DM") && Hero->Health<=0 && State->Winner<0 && !Hero->bMenu){
        DrawMatchInfo(Hero,State);
        if(Hero->bCleanView) return;
        const auto* Target=PlayerOwner?Cast<AArenaRunner>(PlayerOwner->GetViewTarget()):nullptr;
        auto* Card=Hero->CanFollowFrag(Target,State)?Target->Scorecard():nullptr;
        FString Name;
        if(IsValid(Card) && Card!=Hero->Scorecard() && Card->GetPawn()==Target && State->PlayerArray.Contains(Card)){
            Name=Card->GetPlayerName().TrimStartAndEnd().Left(24);
            Name.ReplaceInline(TEXT("\n"),TEXT(" "));
            Name.ReplaceInline(TEXT("\r"),TEXT(" "));
            Name.ReplaceInline(TEXT("\t"),TEXT(" "));
        }
        const FString Caption=Name.IsEmpty()?FString(TEXT("RESPAWNING")):
            FString::Printf(TEXT("WATCHING  %s    /    RESPAWNING"),*Name);
#if WITH_EDITOR
        static bool LoggedWatch=false;
        if(!LoggedWatch && !Name.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("GearProof")) &&
           FParse::Param(FCommandLine::Get(),TEXT("GearFirst")) && FParse::Param(FCommandLine::Get(),TEXT("GearCircuit"))){
            LoggedWatch=true;
            UE_LOG(LogTemp,Display,TEXT("HUD_WATCH viewer=%d target=%d high=%d caption=%s"),
                Hero->Scorecard()->GetPlayerId(),Card->GetPlayerId(),Hero->bContrast,*Caption);
        }
#endif
        const float Scale=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
        const float Center=Canvas->SizeX*.5f, Mid=Canvas->SizeY*.23f;
        float TW,TH;
        auto* Font=FArenaUIStyle::CanvasFont();
        GetTextSize(Caption,TW,TH,Font,1);
        const float Size=Scale*FMath::Min(1.46f,670.f/FMath::Max(1.f,TW));
        const float Width=TW*Size+44*Scale;
        DrawRect(Hero->bContrast?FLinearColor::Black:FLinearColor(.003f,.009f,.018f,.93f),
            Center-Width*.5f,Mid-24*Scale,Width,48*Scale);
        DrawRect(Hero->bContrast?FLinearColor::Yellow:FLinearColor(.08f,.85f,1),
            Center-Width*.5f,Mid-24*Scale,4*Scale,48*Scale);
        DrawText(Caption,FLinearColor::White,Center-TW*Size*.5f,Mid-TH*Size*.5f,Font,Size);
        return;
    }
    if(Hero->bCleanView && !Hero->bMenu){DrawMatchInfo(Hero,State);return;}
#if !UE_BUILD_SHIPPING && !UE_SERVER
    static const bool bSurvey=FParse::Param(FCommandLine::Get(),TEXT("Survey"));
    if(bSurvey && !ArenaBenchmark::ObserveCanvas(Canvas->SizeX,Canvas->SizeY)) return;
#endif
    if(Hero->bMenu){DrawMenu(Hero,State);return;}
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    const bool High=Hero->bContrast;
    const FLinearColor Ice=High?FLinearColor::Yellow:FLinearColor(.08f,.85f,1);
    const FLinearColor Red=High?FLinearColor(1,.47f,.23f):FLinearColor(1,.12f,.035f);
    const FLinearColor White(1,1,1), Ink=High?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.8f);
    auto Label=[&](FString T,float X,float Y,float Size,FLinearColor Color,bool Center=false){
        float Width,Height;
        GetTextSize(T,Width,Height,FArenaUIStyle::CanvasFont(),Size*S);
        const float Left=X-(Center?Width*.5f:0);
        // Floating feedback (including countdown and ally labels) otherwise
        // loses its contrast over sunlit geometry.
        if(High && Center && !T.IsEmpty()) DrawRect(Ink,Left-4*S,Y-1*S,Width+8*S,Height+2*S);
        DrawText(T,Color,Left,Y,FArenaUIStyle::CanvasFont(),Size*S);
    };
    float X=W*.5f,Y=H*.5f;
    if(Hero->Hurt>0) DrawRect({1,0,0,Hero->Hurt*.48f},0,0,W,H);
    if(Hero->QuadTime>0.f && !Hero->bReduced){
        const float Pulse=0.07f+0.04f*FMath::Sin(State->Elapsed*6.f);
        DrawRect(FLinearColor(.58f,.08f,.95f,Pulse),0,0,W,12*S);
        DrawRect(FLinearColor(.58f,.08f,.95f,Pulse),0,H-12*S,W,12*S);
    }
    DrawRect(Ink,24*S,24*S,334*S,49*S);
    DrawRect(Ice,24*S,24*S,4*S,49*S);
    FString Place=State->Layout==TEXT("PumpHouse")?TEXT("PUMP HOUSE"):State->Layout.ToUpper();
    Label(Place,43*S,37*S,1.38f,White);
    Label(State->Rules.Title==TEXT("ORBIT")?TEXT("LOW GRAVITY"):State->Rules.Title==TEXT("FOUNDRY")?FString(TEXT("STANDARD")):State->Rules.Title.Left(12),229*S,41*S,1.02f,Ice);
    DrawMatchInfo(Hero,State);
    if(Hero->Graphics.bShowStatsHUD){
        const float FrameMs=FMath::Max(0.5f,Hero->SmoothedFrameMs);
        const int32 Fps=FMath::Clamp(FMath::RoundToInt(1000.f/FrameMs),1,999);
        const bool bIsClient=GetNetMode()==NM_Client && Hero->Scorecard()!=nullptr;
        const FString StatsStr=bIsClient
            ? FString::Printf(TEXT("%d FPS  /  %.1f ms  /  %d ping"),Fps,FrameMs,FMath::Max(0,FMath::RoundToInt(Hero->Scorecard()->GetPingInMilliseconds())))
            : FString::Printf(TEXT("%d FPS  /  %.1f ms"),Fps,FrameMs);
        const FLinearColor StatCol=Fps>=60?FLinearColor(.18f,.95f,.72f):FLinearColor(1.f,.76f,.18f);
        const float PillW=(bIsClient?298.f:214.f)*S;
        DrawRect(Ink,W-PillW-24*S,82*S,PillW,28*S);
        DrawRect(StatCol,W-PillW-24*S,82*S,4*S,28*S);
        Label(StatsStr,W-PillW-10*S,87*S,.96f,StatCol);
    }
    const bool Settings=Hero->SettingsTimer>0;
    const bool Alert=Hero->bListingMissing || !State->Notice.IsEmpty();
    auto MarkerFree=[&](const FVector& At,float Margin){
        return At.Z>0 && ArenaLiveLayout::MarkerClear(W/S,H/S,At.X/S,At.Y/S,Margin,Alert,Settings);
    };
    if(State->bFromLobby && State->Warmup<=0 && PlayerOwner){
        FVector Camera;
        FRotator View;
        PlayerOwner->GetPlayerViewPoint(Camera,View);
        // Check the body itself before exposing a marker above cover. No
        // traces for unprotected opponents or those outside the play area.
        auto Marker=[&](AActor* Subject,const FVector& Torso){
            if(!IsValid(Subject) || (Torso-Camera).Dot(View.Vector())<=0) return;
            const FVector Here=Project(Torso+FVector(0,0,104));
            if(!MarkerFree(Here,65)) return;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaProtection),false,Hero);
            Query.AddIgnoredActor(Subject);
            if(GetWorld()->LineTraceTestByChannel(Camera,Torso,ECC_Visibility,Query)) return;
            DrawRect(Ink,Here.X-51*S,Here.Y-4*S,102*S,24*S);
            Label(TEXT("PROTECTED"),Here.X,Here.Y,.91f,Ice,true);
        };
        for(const auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card==Hero->Scorecard() || (State->TeamGame() && Card->Team==Hero->Scorecard()->Team)) continue;
            auto* Pawn=Cast<AArenaRunner>(Card->GetPawn());
            if(const auto* Spy=Cast<ARelayRunner>(Pawn); Spy && (Spy->bFeigning ||
               Spy->DisguiseTeam==Hero->Scorecard()->Team)) continue;
            if(Pawn && Pawn->ProtectionTenths && Pawn->Health>0 && !Pawn->Frozen)
                Marker(Pawn,Pawn->GetActorLocation()+FVector(0,0,16));
        }
        const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        const auto& Rigs=Mode?Mode->Bots:State->RemoteBots;
        for(int I=0;I<Rigs.Num();++I){
            const bool Protected=Mode?Mode->ProtectedGuide(I):State->Snapshot.IsValidIndex(I) && State->Snapshot[I].bProtected;
            if(Protected && IsValid(Rigs[I]) && IsValid(Rigs[I]->Body))
                Marker(Rigs[I],Rigs[I]->Body->GetComponentLocation()+FVector(0,0,105));
        }
    }
    if(State->TeamGame() && !Hero->Scorecard()->IsOnlyASpectator() &&
       (Hero->Scorecard()->Team==0 || Hero->Scorecard()->Team==1)){
        const int32 Side=Hero->Scorecard()->Team;
        for(const auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!IsValid(Card) || Card==Hero->Scorecard() || Card->IsOnlyASpectator()) continue;
            const auto* Mate=Cast<AArenaRunner>(Card->GetPawn());
            if(!IsValid(Mate) || Mate->Scorecard()!=Card) continue;
            const auto* Spy=Cast<ARelayRunner>(Mate);
            if(Spy && Spy->bFeigning) continue;
            if(Card->Team!=Side){
                // A disguise borrows an ally marker only in direct sight.
                // Genuine team tracking still works behind walls.
                if(!Spy || Spy->RelayRole!=Relay::Spy || Spy->DisguiseTeam!=Side ||
                    Spy->DisguiseRole>=Relay::Count || !PlayerOwner) continue;
                FVector Eye;
                FRotator Aim;
                PlayerOwner->GetPlayerViewPoint(Eye,Aim);
                FCollisionQueryParams Sight(SCENE_QUERY_STAT(RelayMaskMarker),false,Hero);
                Sight.AddIgnoredActor(Mate);
                if(GetWorld()->LineTraceTestByChannel(Eye,Mate->GetActorLocation(),ECC_Visibility,Sight)) continue;
            }
            // Frozen players can be at zero health and still need a thaw marker.
            if(!Mate->Frozen && (Mate->Health<=0 || Mate->IsHidden())) continue;
            const auto Here=Project(Mate->GetActorLocation()+FVector(0,0,115));
            const bool Shielded=!Mate->Frozen && Mate->ProtectionTenths;
            const float Half=Shielded?89:52;
            if(MarkerFree(Here,Half)){
                const FLinearColor SideTint=Side==0?Red:High?FLinearColor(.31f,.77f,1):Ice;
                Label(Mate->Frozen?TEXT("THAW"):Shielded?TEXT("ALLY  /  PROTECTED"):TEXT("ALLY"),
                    Here.X,Here.Y,.85f,SideTint,true);
            }
        }
    }
    DrawRect(Ink,24*S,H-108*S,268*S,84*S);
    const auto* FieldHero=Cast<ARelayRunner>(Hero);
    const int32 VitalCap=FieldHero?FieldHero->MaxHP():100;
    const bool bOverheal=Hero->Health>VitalCap;
    const FLinearColor Cobalt(.18f,.84f,1.f);
    Label(FString::FromInt(Hero->Health),42*S,H-105*S,3.25f,bOverheal?Cobalt:White);
    Label(bOverheal?TEXT("OVERHEAL"):TEXT("VITALS"),170*S,H-84*S,1.1f,bOverheal?Cobalt:Ice);
    for(int i=0;i<10;i++) DrawRect(i*VitalCap<10*Hero->Health?(10*Hero->Health>3*VitalCap?Ice:Red):FLinearColor(.12f,.15f,.18f), (43+23*i)*S,H-47*S,20*S,8*S);
    if(bOverheal){
        const float Frac=FMath::Clamp((Hero->Health-VitalCap)/(FieldHero?25.f:100.f),0.f,1.f);
        DrawRect(Cobalt,43*S,H-54*S,227*S*Frac,4*S);
    }
    float PowY=H-146*S;
    if(Hero->QuadTime>0.f){
        const FLinearColor Violet(.74f,.24f,1.f);
        DrawRect(Ink,24*S,PowY,228*S,30*S);
        DrawRect(Violet,24*S,PowY,4*S,30*S);
        Label(FString::Printf(TEXT("QUAD DAMAGE   %.1fs"),Hero->QuadTime),38*S,PowY+6*S,1.05f,Violet);
        PowY-=36*S;
    }
    if(Hero->HasteTime>0.f){
        const FLinearColor GoldPow(1.f,.82f,.16f);
        DrawRect(Ink,24*S,PowY,228*S,30*S);
        DrawRect(GoldPow,24*S,PowY,4*S,30*S);
        Label(FString::Printf(TEXT("OVERDRIVE   %.1fs"),Hero->HasteTime),38*S,PowY+6*S,1.05f,GoldPow);
        PowY-=36*S;
    }
    if(Hero->RegenTime>0.f){
        const FLinearColor Emerald(.14f,1.f,.44f);
        DrawRect(Ink,24*S,PowY,228*S,30*S);
        DrawRect(Emerald,24*S,PowY,4*S,30*S);
        Label(FString::Printf(TEXT("REGENERATION   %.1fs"),Hero->RegenTime),38*S,PowY+6*S,1.05f,Emerald);
        PowY-=36*S;
    }
    if(Hero->InvisTime>0.f){
        const FLinearColor Ghost(.62f,.86f,1.f);
        DrawRect(Ink,24*S,PowY,228*S,30*S);
        DrawRect(Ghost,24*S,PowY,4*S,30*S);
        Label(FString::Printf(TEXT("INVISIBILITY   %.1fs"),Hero->InvisTime),38*S,PowY+6*S,1.05f,Ghost);
        PowY-=36*S;
    }
    if(Hero->BattleSuitTime>0.f){
        const FLinearColor Amber(1.f,.58f,.10f);
        DrawRect(Ink,24*S,PowY,228*S,30*S);
        DrawRect(Amber,24*S,PowY,4*S,30*S);
        Label(FString::Printf(TEXT("BATTLE SUIT   %.1fs"),Hero->BattleSuitTime),38*S,PowY+6*S,1.05f,Amber);
    }
    // Domination / Attack-Defend Control Points strip + world markers
    if((State->DominationGame() || State->AttackDefendGame()) && !State->ControlPoints.IsEmpty()){
        const int32 NumCP=State->ControlPoints.Num();
        const float PillW=84.f*S, Gap=10.f*S, TotalW=NumCP*PillW+(NumCP-1)*Gap;
        const float StartX=X-TotalW*0.5f, TopY=82.f*S;
        for(int32 I=0;I<NumCP;++I){
            const auto& CP=State->ControlPoints[I];
            const FLinearColor Col=CP.OwnerTeam==0?Red:CP.OwnerTeam==1?Ice:FLinearColor(.62f,.68f,.74f);
            const float PX=StartX+I*(PillW+Gap);
            DrawRect(Ink,PX,TopY,PillW,32.f*S);
            DrawRect(Col,PX,TopY,PillW,4.f*S);
            const FString Tag=CP.Label.IsNone()?FString::Printf(TEXT("CP %d"),I+1):CP.Label.ToString();
            Label(Tag,PX+PillW*0.5f,TopY+8.f*S,1.08f,Col,true);
            if(PlayerOwner){
                const FVector Proj=Project(CP.Position+FVector(0,0,120));
                if(Proj.Z>0.f && Proj.X>20 && Proj.X<W-20 && Proj.Y>20 && Proj.Y<H-20){
                    DrawRect(Ink,Proj.X-24*S,Proj.Y-14*S,48*S,26*S);
                    Label(Tag,Proj.X,Proj.Y-10*S,1.0f,Col,true);
                }
            }
        }
    }
    // Guided Redeemer Fly-by-Wire camera overlay
    if(Hero->GuidedMissileId!=0){
        const FLinearColor Warn(1.f,.56f,.08f);
        DrawRect(Ink,X-240*S,36*S,480*S,38*S);
        DrawRect(Warn,X-240*S,36*S,4*S,38*S);
        Label(TEXT("REDEEMER GUIDANCE   /   STEER WITH MOUSE   /   LMB DETONATE"),X,45*S,1.04f,Warn,true);
        const float BoxR=110.f*S, Arm=22.f*S;
        for(float DX:{-1.f,1.f}) for(float DY:{-1.f,1.f}){
            DrawLine(X+DX*BoxR,Y+DY*BoxR,X+DX*(BoxR-Arm),Y+DY*BoxR,Warn,2.4f*S);
            DrawLine(X+DX*BoxR,Y+DY*BoxR,X+DX*BoxR,Y+DY*(BoxR-Arm),Warn,2.4f*S);
        }
    }
    // Live in-game chat log + active typing box (T = All, Y = Team)
    DrawSharedCombatOverlays(Hero,State);
    DrawRect(Ink,X-70*S,H-80*S,140*S,40*S);
    Label(FString::Printf(TEXT("%.1f  m/s"),Hero->GetVelocity().Size2D()/100.),X,H-71*S,1.4f,White,true);
    bool bGrappleInRange=false;
    float GrappleRangeM=0.f;
    if((State->Rules.Switches&FArenaRules::OffhandGrapple)!=0 && Hero->Health>0 && !Hero->Frozen){
        bool bThumbFree=true;
        for(const FKey& Act:FArenaBindings::Actions())
            if(Hero->Bindings.Key(Act)==EKeys::ThumbMouseButton){ bThumbFree=false; break; }
        if(Hero->bGrappling){
            bGrappleInRange=true;
            GrappleRangeM=float(FVector::Distance(Hero->GetActorLocation(),FVector(Hero->GrappleAnchor))/100.);
        }else if(PlayerOwner){
            FVector ViewLoc; FRotator ViewRot;
            PlayerOwner->GetPlayerViewPoint(ViewLoc,ViewRot);
            FHitResult GrappleHit;
            FCollisionQueryParams GParams(SCENE_QUERY_STAT(ArenaGrappleRange),false,Hero);
            if(GetWorld()->LineTraceSingleByChannel(GrappleHit,ViewLoc,ViewLoc+ViewRot.Vector()*2800.f,ECC_Visibility,GParams)){
                bGrappleInRange=true;
                GrappleRangeM=GrappleHit.Distance/100.f;
            }
        }
        const FString GrappleText=Hero->bGrappling
            ? FString::Printf(TEXT("GRAPPLE   %.1f m"),GrappleRangeM)
            : bGrappleInRange
                ? (bThumbFree ? FString::Printf(TEXT("Q / M4  HOOK  %.0f m"),GrappleRangeM) : FString::Printf(TEXT("Q  HOOK  %.0f m"),GrappleRangeM))
                : (bThumbFree ? FString(TEXT("Q / M4   GRAPPLE")) : FString(TEXT("Q   GRAPPLE")));
        const FLinearColor MintHook(.12f,1.f,.76f);
        const FLinearColor GrappleTint=Hero->bGrappling?MintHook:bGrappleInRange?MintHook:Ice;
        DrawRect(Ink,X-98*S,H-114*S,196*S,28*S);
        if(Hero->bGrappling || bGrappleInRange) DrawRect(GrappleTint,X-98*S,H-114*S,4*S,28*S);
        Label(GrappleText,X,H-107*S,1.02f,GrappleTint,true);
    }
    const auto* Salt=Cast<ASaltRunner>(Hero);
    if(Salt && Hero->Health>0 && (State->Flow.Phase=="Live" || (State->Flow.Phase=="Buy" && !Salt->bBuyMenuOpen))){
        const auto& Ammo=Salt->Ammo;
        const float Left=W-344*S, Top=H-176*S;
        const bool Knife=Salt->Kit==SaltShop::Knot;
        const bool Low=!Knife && Ammo.Loaded*4<=Ammo.Capacity();
        const FLinearColor Mint=High?Ice:FLinearColor(.15f,1.f,.72f);
        const FLinearColor Gold=FLinearColor(1.f,.84f,.24f);
        const FLinearColor Color=Low?FLinearColor(1.f,.58f,.13f):Mint;
        DrawRect(Ink,Left,Top,320*S,152*S);
        // Loadout slots strip: [1] Primary | [2] Sidearm | [3] Knife
        const bool HasPri=Salt->PrimaryKit!=INDEX_NONE;
        const FString S1=HasPri?FString(TEXT("[1] PRI")):FString(TEXT("[1] ---"));
        const FString S2=TEXT("[2] PISTOL");
        const FString S3=TEXT("[3] KNIFE");
        Label(S1,Left+14*S,Top+7*S,.90f,Salt->ActiveSlot==0?Mint:(HasPri?White:FLinearColor(.34f,.38f,.43f)));
        Label(S2,Left+104*S,Top+7*S,.90f,Salt->ActiveSlot==1?Mint:White);
        Label(S3,Left+214*S,Top+7*S,.90f,Salt->ActiveSlot==2?Mint:White);
        Label(ArenaCatalog::View(State,0,Salt->Kit).Name().ToString(),Left+14*S,Top+27*S,1.08f,White);
        Label(FString::Printf(TEXT("$%d"),Salt->Credits),Left+232*S,Top+27*S,1.08f,Gold);
        if(Knife){
            Label(TEXT("MELEE"),Left+14*S,Top+56*S,1.48f,Mint);
        }else{
            Label(FString::Printf(TEXT("%02d  /  %02d"),Ammo.Loaded,Ammo.Reserve),Left+14*S,Top+51*S,1.70f,Color);
            const bool Busy=Ammo.Reloading();
            const float Ratio=Busy?Ammo.Progress(State->GetServerWorldTimeSeconds()):
                float(Ammo.Loaded)/FMath::Max(1,Ammo.Capacity());
            DrawRect(FLinearColor(.09f,.13f,.17f),Left+14*S,Top+84*S,292*S,4*S);
            DrawRect(Color,Left+14*S,Top+84*S,292*S*Ratio,4*S);
            const TCHAR* Hint=Busy?TEXT("RELOADING"):Ammo.Reserve==0?TEXT("NO RESERVE"):TEXT("R   RELOAD");
            Label(Hint,Left+193*S,Top+58*S,.92f,Busy?Mint:White);
        }
        const uint8 Pick=Salt->AvailableGrenade();
        const TCHAR* Names[]={TEXT("HE"),TEXT("SMOKE"),TEXT("FLASH"),TEXT("MOLO")};
        for(int32 I=0;I<4;++I){
            const bool Ready=(Salt->GrenadeMask & (1<<I))!=0;
            const float At=Left+(14+I*74)*S;
            const FLinearColor Text=Pick==I?Mint:Ready?White:FLinearColor(.34f,.38f,.43f);
            if(Pick==I) DrawRect(Mint,At,Top+96*S,3*S,17*S);
            Label(Names[I],At+8*S,Top+96*S,.96f,Text);
        }
        const FString GearFlags=(Salt->bHasHelmet?TEXT("HELM  "):TEXT(""))+FString(Salt->bHasDefuseKit?TEXT("KIT  "):TEXT(""))+
            FString(Salt->Kit==SaltShop::M4A1S && Salt->bSuppressed?TEXT("SILENCED"):TEXT(""));
        const TCHAR* Prompt=Salt->ThrowingGrenade()?TEXT("THROWING"):Pick>=4?
            TEXT("NO GRENADES"):TEXT("C THROW    H CYCLE");
        Label(Prompt,Left+14*S,Top+121*S,.92f,White);
        if(!GearFlags.IsEmpty()) Label(GearFlags,Left+214*S,Top+121*S,.92f,Mint);
    }else if(!Salt && !Hero->IsA<ARelayRunner>() && !UArenaGear::Draw(this,Hero,State)){
        DrawRect(Ink,W-304*S,H-108*S,280*S,84*S);
        if(State->bFromLobby){
            const auto& Weapon=ArenaCatalog::View(State,0,ArenaCatalog::Kit(Hero));
            Label(Weapon.Name().ToString(),W-286*S,H-92*S,1.28f,Ice);
            Label(State->BeamGame()?TEXT("ONE SHOT     /     RECHARGE"):TEXT("UNLIMITED AMMO"),W-286*S,H-62*S,1.03f,White);
        }else if(GetNetMode()==NM_Standalone){
            Label(TEXT("F4  NEXT MAP      F5  FREE RUN"),W-286*S,H-92*S,1.16f,Ice);
            Label(TEXT("F2 LAB    F3 RULES    R RESTART"),W-286*S,H-62*S,1.08f,White);
        }else{
            Label(Hero->Bindings.Hint(EKeys::Tab)+TEXT("    STANDINGS"),W-286*S,H-92*S,1.16f,Ice);
            Label(TEXT("ESC    MATCH MENU"),W-286*S,H-62*S,1.08f,White);
        }
    }
    if(Settings || Alert){
        using namespace ArenaLiveLayout;
        const auto Panel=[&](float Top,float Height,FLinearColor Accent){
            DrawRect(High?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.96f),X-CenterHalf*S,Top*S,2*CenterHalf*S,Height*S);
            DrawRect(Accent,X-CenterHalf*S,Top*S,4*S,Height*S);
        };
        const auto Caption=[&](const FString& T,float Center,float At,float Height,float Width,FLinearColor Color){
            float TW,TH;
            auto* Font=FArenaUIStyle::CanvasFont();
            GetTextSize(T,TW,TH,Font,1);
            const float K=S*FMath::Min(Height/FMath::Max(1.f,TH),Width/FMath::Max(1.f,TW));
            DrawText(T,Color,Center-TW*K*.5f,At*S-TH*K*.5f,Font,K);
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("FeedLayout")) && Settings && At<NoticeTop(true) &&
               (TH*K<16.85f*S || TW*K>Width*S+.1f)){
                UE_LOG(LogTemp,Error,TEXT("FEED F8 caption does not fit %s"),*T);
            }
#endif
        };
        if(Settings){
            Panel(SettingsTop,SettingsHeight,Ice);
            Caption(FString::Printf(TEXT("%s     FOV %.0f     MOUSE %.1f     %s"),
                Hero->bFieldCamera?TEXT("FIELD"):TEXT("CLEAR"),
                Hero->PlayerFov>0?Hero->PlayerFov:State->Rules.Fov,Hero->LookScale,
                Hero->bInvertPitch?TEXT("INVERTED"):TEXT("NORMAL")),X,SettingsTop+14,20,610,Ice);
            Caption(TEXT("F6  CAMERA     F7  HIDE HUD     [  ]  FOV     -  =  MOUSE"),X,SettingsTop+38,18,610,White);
            Caption(TEXT("I  INVERT Y     BACKSPACE  RESET     F8  CLOSE"),X,SettingsTop+60,18,610,White);
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("FeedLayout")))
                UE_LOG(LogTemp,Display,TEXT("FEED F8 %dx%d"),Canvas->SizeX,Canvas->SizeY);
#endif
        }
        if(Alert){
            const FLinearColor Warning=High?FLinearColor::Yellow:FLinearColor(1,.67f,.2f);
            const bool Both=Hero->bListingMissing && !State->Notice.IsEmpty();
            const float Top=NoticeTop(Settings),At=Top+NoticeHeight*.5f;
            Panel(Top,NoticeHeight,Warning);
            if(Hero->bListingMissing) Caption(TEXT("LISTING EXPIRED   /   L  LEAVE"),X-(Both?160*S:0),At,17,300,Warning);
            if(!State->Notice.IsEmpty()) Caption(State->Notice,X+(Both?160*S:0),At,17,Both?300:610,White);
        }
    }
    if(!State->bFromLobby && State->Elapsed<10){
        DrawRect(Ink,X-331*S,H-137*S,662*S,40*S);
        const FString Help=FString::Printf(TEXT("%s MOVE    %s HOP    %s FIRE    %s %s    ESC MENU"),
            *Hero->MovementHint(),*Hero->Bindings.Hint(EKeys::SpaceBar),
            *Hero->Bindings.Hint(EKeys::LeftMouseButton),*Hero->Bindings.Hint(EKeys::RightMouseButton),ArenaAim::Hint(ArenaAim::Mode(State)));
        float HelpW,HelpH;
        GetTextSize(Help,HelpW,HelpH,FArenaUIStyle::CanvasFont(),1);
        Label(Help,X,H-126*S,FMath::Min(1.16f,640.f/FMath::Max(1.f,HelpW)),White,true);
    }
    if(State->Warmup>0) Label(FString::Printf(TEXT("READY    %d"),FMath::CeilToInt(State->Warmup)),X,Y-112*S,2,Ice,true);
    if((State->Playlist=="SALTRUN" || State->ClanArenaGame()) && Hero->Health<=0) Label(TEXT("OUT THIS ROUND"),X,Y-72*S,1.45f,Red,true);
    else if(Hero->Frozen) Label(FString::Printf(TEXT("FROZEN   /   THAW  %d%%"),int32(Hero->Thaw)),X,Y-72*S,1.4f,Ice,true);
    else if(Hero->Health<=0) Label(TEXT("RESPAWNING"),X,Y-72*S,1.45f,Red,true);
    else if(State->bFromLobby && State->Warmup<=0 && Hero->ProtectionTenths){
        DrawRect(Ink,X-95*S,Y-79*S,190*S,34*S);
        DrawRect(Ice,X-95*S,Y-48*S,19*Hero->ProtectionTenths*S,3*S);
        Label(FString::Printf(TEXT("PROTECTED   %.1f s"),Hero->ProtectionTenths*.1f),X,Y-73*S,1.08f,Ice,true);
    }
    auto CueLabel=[&](const TCHAR* Name,float Left,float Top,FLinearColor Color){
        DrawRect(Ink,Left-60*S,Top-6*S,120*S,32*S);
        Label(Name,Left,Top,1.2f,Color,true);
    };
    if(Hero->DamageCue>0) CueLabel(TEXT("DAMAGE"),88*S,H-141*S,Red);
    if(Hero->SupplyCue>0) CueLabel(TEXT("+ HEALTH"),228*S,H-141*S,Ice);
    if(Hero->FragCue>0) CueLabel(TEXT("FRAG"),W-163*S,86*S,Ice);
    // The correlated owner response also covers a shield grant, which
    // has no generic hit event of its own.
    Relay::EToolOutcome Tool=Relay::EToolOutcome::None;
    if(const auto* Field=Cast<ARelayRunner>(Hero); Field && Field->ToolPulse(Tool)>0.f){
        using E=Relay::EToolOutcome;
        const TCHAR* Caption=nullptr;
        switch(Tool){
        case E::Repair: Caption=TEXT("REPAIR"); break;
        case E::Resupply: Caption=TEXT("RESUPPLY"); break;
        case E::Progress: Caption=TEXT("UPGRADE"); break;
        case E::LevelUp: Caption=TEXT("LEVEL UP"); break;
        case E::Barrier: Caption=TEXT("SHIELD"); break;
        case E::Heal: Caption=TEXT("HEAL"); break;
        case E::Overheal: Caption=TEXT("OVERHEAL"); break;
        case E::Cure: Caption=TEXT("CURE"); break;
        case E::Debuff: Caption=TEXT("INFECT"); break;
        default: break;
        }
        if(Caption) CueLabel(Caption,X,Y+48*S,Ice);
    }else if(Hero->CueTime>0 && Hero->Cue<9){
        // Only an explicit server miss should display MISS.
        const TCHAR* Names[]={TEXT(""),TEXT("HIT"),TEXT(""),TEXT(""),TEXT("PRIMARY"),TEXT("ALT FIRE"),TEXT("LIFT"),TEXT(""),TEXT("MISS")};
        const bool Dual=ArenaCatalog::IsCircuit(State);
        const TCHAR* Text=Dual && Hero->Cue==4?TEXT("PRIMARY"):Dual && Hero->Cue==5?TEXT("ALT"):Names[Hero->Cue];
        if(Hero->Cue==5 && State->BeamGame()) Text=TEXT("RAILGUN");
        if(Hero->Cue==5 && State->Playlist=="SALTRUN") Text=TEXT("UTILITY");
        if(*Text) CueLabel(Text,X,Y+48*S,Hero->Cue==8?White:Ice);
    }
    FVector2D Reticle(X,Y);
    if(Salt && PlayerOwner && PlayerOwner->GetViewTarget()==Hero && State->Flow.Phase=="Live"){
        const auto Offset=Salt->Spray.Offset(GetWorld()->GetTimeSeconds(),Salt->Kit,State->Flow.Serial);
        if(!Offset.IsNearlyZero()){
            FVector Eye; FRotator Facing;
            PlayerOwner->GetPlayerViewPoint(Eye,Facing);
            FVector2D Screen;
            if(PlayerOwner->ProjectWorldLocationToScreen(Eye+FSaltRecoil::Apply(Facing.Vector(),Offset)*2000.,Screen,true))
                Reticle=Screen;
        }
    }
    const float SaltExtraSpread=(Salt && State->Flow.Phase=="Live")?(Salt->CurrentMoveSpreadRad()*280.f):0.f;
    ArenaReticle::Draw(*this,Reticle.X,Reticle.Y,S,High,Hero->bContrastReticle,Hero->Flash,
        Hero->Confirm>0 || Hero->HitMarkerTime>0.f,Hero->HitMarkerTier,Hero->ReticleStyle,Hero->ReticleColor,SaltExtraSpread);
    if(Hero->bShowCGaz && Hero->Health>0 && !Hero->Frozen && Hero->GuidedMissileId==0)
        ArenaReticle::DrawCGaz(*this,X,Y,S,High,*Hero,*State);
    if(bGrappleInRange){
        const FLinearColor HookCol=Hero->bGrappling?FLinearColor(.14f,1.f,.78f,.95f):FLinearColor(.14f,1.f,.78f,.62f);
        const float R=(Hero->bGrappling?24.f:28.f)*S;
        const float Arm=6.f*S;
        const float Thick=(Hero->bGrappling?2.4f:1.6f)*S;
        for(float Side:{-1.f,1.f}){
            const float BX=X+Side*R;
            DrawLine(BX,Y-Arm,BX,Y+Arm,HookCol,Thick);
            DrawLine(BX,Y-Arm,BX-Side*4.f*S,Y-Arm,HookCol,Thick);
            DrawLine(BX,Y+Arm,BX-Side*4.f*S,Y+Arm,HookCol,Thick);
        }
    }
    if(!State->BotCards.IsEmpty() && ArenaPointer::Standings(PlayerOwner,Hero->Bindings.Key(EKeys::Tab))){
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
        const FString Hint=Network?(!State->BotCards.IsEmpty()?Hero->Bindings.Hint(EKeys::Tab)+TEXT("   STANDINGS"):TEXT("WAITING FOR HOST")):TEXT("R   PLAY AGAIN");
        Label(FString::Printf(TEXT("%.1f SECONDS      /      %s"),State->Elapsed,*Hint),X,Y+22*S,1.4f,White,true);
    }
}

void AArenaHUD::DrawSharedCombatOverlays(AArenaRunner* Hero,const AArenaState* State)
{
    if(!Canvas || !Hero || !State) return;
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    const bool High=Hero->bContrast;
    const FLinearColor Ice=High?FLinearColor::Yellow:FLinearColor(.08f,.85f,1);
    const FLinearColor Red=High?FLinearColor(1,.47f,.23f):FLinearColor(1,.12f,.035f);
    const FLinearColor White(1,1,1), Ink=High?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.8f);
    auto Label=[&](FString T,float X,float Y,float Size,FLinearColor Color,bool Center=false){
        float Width,Height;
        GetTextSize(T,Width,Height,FArenaUIStyle::CanvasFont(),Size*S);
        const float Left=X-(Center?Width*.5f:0);
        if(High && Center && !T.IsEmpty()) DrawRect(Ink,Left-4*S,Y-1*S,Width+8*S,Height+2*S);
        DrawText(T,Color,Left,Y,FArenaUIStyle::CanvasFont(),Size*S);
    };
    const int32 TotalChat=State->ChatLog.Num();
    const float ChatBaseY=(Hero->bTypingChat?H-226*S:H-196*S);
    int32 Shown=0;
    for(int32 I=TotalChat-1;I>=0 && Shown<6;--I){
        const auto& Line=State->ChatLog[I];
        if(Line.bTeamOnly && (!Hero->Scorecard() || Line.Team!=Hero->Scorecard()->Team)) continue;
        const float Alpha=FMath::Clamp((11.f-Line.Age)/2.f,0.f,1.f);
        const float RowY=ChatBaseY-Shown*26*S;
        ++Shown;
        const FString Prefix=(Line.bTeamOnly?FString(TEXT("[TEAM] ")):FString())+Line.Sender+TEXT(": ");
        const FString Full=Prefix+Line.Text;
        float TW=0.f,TH=0.f;
        GetTextSize(Full,TW,TH,FArenaUIStyle::CanvasFont(),.96f*S);
        const float BoxW=FMath::Min(540*S,TW+26*S);
        DrawRect(FLinearColor(Ink.R,Ink.G,Ink.B,Ink.A*Alpha),24*S,RowY,BoxW,23*S);
        const FLinearColor TagCol=Line.Team==0?Red:Line.Team==1?Ice:FLinearColor(.18f,.95f,.72f);
        DrawRect(FLinearColor(TagCol.R,TagCol.G,TagCol.B,Alpha),24*S,RowY,3*S,23*S);
        float PW=0.f,PH=0.f;
        GetTextSize(Prefix,PW,PH,FArenaUIStyle::CanvasFont(),.96f*S);
        Label(Prefix,34*S,RowY+3*S,.96f,FLinearColor(TagCol.R,TagCol.G,TagCol.B,Alpha));
        Label(Line.Text,34*S+PW,RowY+3*S,.96f,FLinearColor(1.f,1.f,1.f,Alpha));
    }
    if(Hero->bTypingChat){
        const float BarY=H-194*S;
        const FLinearColor BarCol=Hero->bChatTeamOnly?FLinearColor(1.f,.76f,.18f):FLinearColor(.18f,.95f,.72f);
        DrawRect(FLinearColor(.004f,.011f,.019f,.95f),24*S,BarY,520*S,30*S);
        DrawRect(BarCol,24*S,BarY,4*S,30*S);
        const FString Prompt=(Hero->bChatTeamOnly?FString(TEXT("TEAM: ")):FString(TEXT("SAY: ")))+Hero->ChatDraft+TEXT("_");
        Label(Prompt,36*S,BarY+6*S,1.02f,White);
    }
    if(ArenaCatalog::IsCircuit(State) && Hero->CircuitTrigger.LoadedCount>0 && Hero->Health>0 && State->Winner<0){
        const FString VolleyText=Hero->CircuitTrigger.bTightVolley
            ? FString::Printf(TEXT("ROCKETS  %d / 6  [TIGHT]"),Hero->CircuitTrigger.LoadedCount)
            : FString::Printf(TEXT("ROCKETS  %d / 6"),Hero->CircuitTrigger.LoadedCount);
        const FLinearColor RocketCol=Hero->CircuitTrigger.bTightVolley?FLinearColor(1.f,.56f,.14f):Ice;
        DrawRect(Ink,W*.5f-124*S,H*.5f+78*S,248*S,28*S);
        DrawRect(RocketCol,W*.5f-124*S,H*.5f+78*S,4*S,28*S);
        Label(VolleyText,W*.5f,H*.5f+84*S,1.08f,RocketCol,true);
    }else if(ArenaCatalog::IsCircuit(State) && Hero->CircuitTrigger.BioChargeCount>0 && Hero->Health>0 && State->Winner<0){
        const FString BioText=FString::Printf(TEXT("BIO CHARGE  %d / 5"),Hero->CircuitTrigger.BioChargeCount);
        const FLinearColor BioCol=FLinearColor(.24f,.96f,.34f);
        DrawRect(Ink,W*.5f-124*S,H*.5f+78*S,248*S,28*S);
        DrawRect(BioCol,W*.5f-124*S,H*.5f+78*S,4*S,28*S);
        Label(BioText,W*.5f,H*.5f+84*S,1.08f,BioCol,true);
    }
    const float X=W*.5f,Y=H*.5f;
    if(Hero->MedalTime>0.f && !Hero->MedalTitle.IsEmpty() && State->Winner<0 && State->Warmup<=0){
        const float Alpha=FMath::Clamp(Hero->MedalTime/.35f,0.f,1.f);
        const FLinearColor Accent=Hero->MedalAccent==2?Red:Hero->MedalAccent==1?FLinearColor(1.f,.78f,.16f):FLinearColor(.14f,.96f,.76f);
        const FLinearColor Bg(Ink.R,Ink.G,Ink.B,Ink.A*Alpha);
        const FLinearColor Bar(Accent.R,Accent.G,Accent.B,Alpha);
        const float Top=136.f*S;
        DrawRect(Bg,X-148.f*S,Top,296.f*S,58.f*S);
        DrawRect(Bar,X-148.f*S,Top,296.f*S,3.f*S);
        Label(Hero->MedalTitle,X,Top+9.f*S,1.55f,Bar,true);
        if(!Hero->MedalSub.IsEmpty()) Label(Hero->MedalSub,X,Top+36.f*S,.95f,FLinearColor(1,1,1,Alpha),true);
    }
    if(PlayerOwner && !Hero->DamageArcs.IsEmpty()){
        FVector ViewLoc; FRotator ViewRot;
        PlayerOwner->GetPlayerViewPoint(ViewLoc,ViewRot);
        ArenaReticle::DrawDamageArcs(*this,X,Y,S,High,*Hero,float(ViewRot.Yaw));
    }
}
