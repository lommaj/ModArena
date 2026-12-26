#include "RelayMode.h"
#include "RelayBuildables.h"
#include "RelayGrenades.h"
#include "EngineUtils.h"
#include "UI/ArenaUIStyle.h"
#include "RelayMenu.h"
#include "../ArenaCatalog.h"
#include "../Fortress.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "../ArenaPointer.h"
#if WITH_EDITOR
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#endif

namespace RelayHUD
{
struct FRoleHint { const TCHAR* Key; const TCHAR* Support; const TCHAR* Alternate; };
constexpr FRoleHint Hints[]={
    {TEXT("Courier"),TEXT("Haste +20% / sweep 9 m"),TEXT("Hit to cut cooldown 2s")},
    {TEXT("Warden"), TEXT("Team shield 25   5s"), TEXT("Launch sticky / Z detonate")},
    {TEXT("Mender"), TEXT("Heal team +35 HP"),    TEXT("Siphon / Q injector")},
    {TEXT("Anchor"), TEXT("Shield 40   6s"),      TEXT("Hit to strip 10 shield")},
    {TEXT("Kite"),   TEXT("Haste +20%   5s"),     TEXT("Scope / Z pierce")},
    {TEXT("Weaver"), TEXT("Shield 12 / Ally CD -4s"),TEXT("Delay enemy ability 2s")},
    {TEXT("Pyro"),   TEXT("Thermal shield 20   4s"),TEXT("Airblast / Incendiary [Q]")},
    {TEXT("Spy"),    TEXT("Sprint surge +20%   5s"),TEXT("Slow dart / Backstab [Q]")},
    {TEXT("Engineer"),TEXT("Shield 25 / Ally CD -3s"),TEXT("Rail Pistol / Wrench [Q]")}
};
static_assert(UE_ARRAY_COUNT(Hints)==Relay::Count);

const TCHAR* Refusal(uint8 Reason)
{
    switch(Reason){
    case Relay::InvalidRole:    return TEXT("Choose a role with keys 1 to 9");
    case Relay::ReturnToSpawn:  return TEXT("Return to your spawn to switch");
    case Relay::NeedFullHealth: return TEXT("Restore HP to switch");
    case Relay::CarryingFlag:   return TEXT("Deliver the flag before switching");
    case Relay::TeamFull:       return TEXT("Team at full health / Heal kept");
    case Relay::OutOfReach:     return TEXT("Heal within 6 m and clear sight");
    default:                    return TEXT("");
    }
}

FString Detail(const ARelayRunner& P,float Now)
{
    FString Buffs;
    if(P.HasteUntil>Now) Buffs=FString::Printf(TEXT("Haste %ds"),FMath::CeilToInt(P.HasteUntil-Now));
    if(P.Barrier && P.BarrierUntil>Now){
        if(!Buffs.IsEmpty()) Buffs+=TEXT("   /   ");
        Buffs+=FString::Printf(TEXT("Shield %d   %ds"),int32(P.Barrier),FMath::CeilToInt(P.BarrierUntil-Now));
    }
    if(!Buffs.IsEmpty()) return Buffs;
    if(P.RelayRole==Relay::Warden) return TEXT("Heal allies at home / +5 HP/s");
    if(P.RelayRole==Relay::Mender) return TEXT("Heal in sight within 6 m");
    if(P.RelayRole==Relay::Kite){
        if(!P.LocalKiteCharge.Active()) return TEXT("Hold primary to charge rifle");
        const float Duration=ArenaCatalog::Rows(TEXT("relay"))[Relay::Kite].DelayMS*.001f;
        const double Elapsed=P.GetWorld()->GetTimeSeconds()-P.LocalKiteCharge.Started;
        const float Fraction=P.NextPulse>0?1.f-P.NextPulse/Duration:float(Elapsed/Duration);
        return FString::Printf(TEXT("Rifle charge  %d%%"),FMath::Clamp(FMath::FloorToInt(100.f*Fraction),0,100));
    }
    return TEXT("Full HP at spawn to switch");
}

bool Denied(const ARelayRunner& P)
{
    const bool Heal=P.DeniedReason==Relay::TeamFull || P.DeniedReason==Relay::OutOfReach;
    return P.DeniedRole==P.RelayRole && P.DeniedUntil>P.GetWorld()->GetTimeSeconds() && (!Heal || P.SupportReady());
}

#if WITH_EDITOR
void Observe(ARelayRunner& P,const AArenaState& State,int32 W,int32 H,float MinHeight,
             const FString& Status,const FString& DetailText,bool Denied);
#endif
}

void ARelayHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* P=Cast<ARelayRunner>(GetOwningPawn());
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(Canvas && Canvas->SizeX>0 && Canvas->SizeY>0 && P && P->bRoleMenu && State &&
       State->Winner<0 && !P->bFrontTravel && !State->bLobbyOpen && !P->bMenu && P->Health>0 && !P->Frozen)
        DrawRoles(*P,*State);
    if(!Canvas || Canvas->SizeX<=0 || Canvas->SizeY<=0 || !P || P->SettingsTimer>0 || P->bMenu ||
       P->bCleanView || P->Health<=0 || P->Frozen || !State || State->Winner>=0 || State->bLobbyOpen ||
       P->bFrontTravel || P->bListingMissing || !State->Notice.IsEmpty() ||
       (ArenaPointer::Standings(PlayerOwner,P->Bindings.Key(EKeys::Tab)))) return;
    const auto Crew=ArenaCatalog::Rows(TEXT("relay"));
    const uint8 I=P->RelayRole;
    if(I>=Relay::Count || !Crew.IsValidIndex(I)) return;
    // At minimum width the objective ends at 376 and the feed starts at 1050.
    // Keep all three rows between the clock (73) and world labels (161).
    const float S=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float X=Canvas->SizeX*.5f-320*S;
    const auto& Hint=RelayHUD::Hints[I];
    const FLinearColor Accent=P->bContrast?FLinearColor::Yellow:Crew[I].Tint;
    const FLinearColor Ink(.005f,.013f,.025f,P->bContrast?1.f:.95f);
    const float Now=State->Elapsed;
    const int32 Wait=FMath::Max(0,FMath::CeilToInt(P->ReadyAt-Now));
    const bool Ready=P->SupportReady();
    const FString Charge=Ready?FString(TEXT("READY")):Wait?FString::Printf(TEXT("%ds"),Wait):FString(TEXT("WAIT"));
    // A successful heal or role change supersedes any previous refusal.
    const bool Denied=RelayHUD::Denied(*P);
    const FString Context=Denied?FString(RelayHUD::Refusal(P->DeniedReason)):RelayHUD::Detail(*P,Now);
    float MinHeight=MAX_flt;
    auto Label=[&](const FString& T,float Left,float CenterY,float Width,FLinearColor Tint,bool Center=false){
        float W,H;
        GetTextSize(T,W,H,FArenaUIStyle::CanvasFont(),1);
        const float Scale=S*FMath::Min(19.f/FMath::Max(1.f,H),Width/FMath::Max(1.f,W));
        const float Offset=Center?(Width*S-W*Scale)*.5f:0.f;
        MinHeight=FMath::Min(MinHeight,H*Scale);
        DrawText(T,Tint,X+Left*S+Offset,CenterY*S-H*Scale*.5f,FArenaUIStyle::CanvasFont(),Scale);
    };
    DrawRect(Ink,X,80*S,640*S,80*S);
    DrawRect(Accent,X,80*S,4*S,80*S);
    const auto& Active=ArenaCatalog::View(State,0,ArenaCatalog::Kit(P));
    Label(FString::Printf(TEXT("%s   %s"),*P->Bindings.Hint(EKeys::LeftMouseButton),Active.Label),15,94,155,Accent);
    Label(P->Bindings.Hint(EKeys::E)+TEXT("   ")+Hint.Support,180,94,250,FLinearColor::White);
    Label(Charge,438,94,82,Accent,true);
    DrawRect(FLinearColor(.06f,.12f,.17f),X+530*S,91*S,96*S,6*S);
    DrawRect(Accent,X+530*S,91*S,96*S*(Wait || Ready?P->SupportFraction(Now):0.f),6*S);
    const TCHAR* Alt=P->RelayWeaponSlot?(I==Relay::Mender?TEXT("Treat / infect within 2 m"):
        I==Relay::Spy?TEXT("Strike from behind"):I==Relay::Engineer?TEXT("Service friendly gear"):
        I==Relay::Pyro?TEXT("Incendiary rocket"):TEXT("Backup shotgun")):Hint.Alternate;
    const FString Swap=P->GrappleTakesSwapKey(*State)?FString(TEXT("WHEEL")):P->Bindings.Hint(EKeys::Q);
    const FString SwapHint=FString::Printf(TEXT("[%s]"),*Swap);
    Label(P->Bindings.Hint(EKeys::RightMouseButton)+TEXT("   ")+FString(Alt).Replace(TEXT("[Q]"),*SwapHint),15,119,290,FLinearColor::White);
    const float Burn=P->BurningUntil-State->GetServerWorldTimeSeconds();
    if(Burn>0 && !Denied){
        Label(FString::Printf(TEXT("BURNING   %.1fs"),Burn),318,119,309,
              P->bContrast?FLinearColor::Yellow:FLinearColor(1.f,.34f,.09f));
        if(!P->bReduced && !P->bStableView && P->EffectsPreset!=0){
            for(int32 J=0;J<12;++J){
                const FLinearColor Ember(1.f,.11f,.006f,.22f*(1-J/12.f)*FMath::Min(Burn*3.f,1.f));
                DrawRect(Ember,J*3*S,0,3*S,Canvas->SizeY);
                DrawRect(Ember,Canvas->SizeX-(J+1)*3*S,0,3*S,Canvas->SizeY);
            }
        }
    }else Label(Context,318,119,309,Denied?FLinearColor::Yellow:FLinearColor::White);
    constexpr const TCHAR* Short[]={TEXT("SCT"),TEXT("DEM"),TEXT("MED"),TEXT("SOL"),
        TEXT("SNP"),TEXT("HVY"),TEXT("PYR"),TEXT("SPY"),TEXT("ENG")};
    static_assert(UE_ARRAY_COUNT(Short)==Relay::Count);
    for(uint8 Slot=0;Slot<Relay::Count;++Slot){
        const float Left=8+70*Slot;
        Label(P->SlotHint(Slot)+TEXT(" ")+Short[Slot],Left,143,66,Slot==I?Accent:FLinearColor::White,true);
        if(Slot==I) DrawRect(Accent,X+(Left+3)*S,155*S,60*S,4*S);
    }
    const FString Load=P->ReloadEnd>0?FString::Printf(TEXT("RELOADING  %d%%"),FMath::RoundToInt(P->LoadProgress()*100)):
        P->ClipSize()?FString::Printf(TEXT("%d / %d   [R]"),P->Loaded(),P->Spare()):TEXT("CONTACT");
    const float Strip=Canvas->SizeY/S-110.f;
    DrawRect(Ink,X,(Strip-13)*S,640*S,26*S);
    Label(FString::Printf(TEXT("%d / %d HP    %d ARMOR"),P->Health,P->MaxHP(),P->RelayArmor),10,Strip,207,Accent);
    Label(Load,223,Strip,196,P->ReloadEnd?FLinearColor::Yellow:Accent,true);
    if(P->bLocalScope && I==Relay::Kite){
        const float U=Canvas->SizeX*.5f,V=Canvas->SizeY*.5f;
        for(int32 Side:{-1,1}){
            DrawLine(U+Side*15*S,V,U+Side*225*S,V,Ink,1.7f*S);
            DrawLine(U,V+Side*15*S,U,V+Side*155*S,Ink,1.7f*S);
            for(int32 K=1;K<=5;++K){
                const float Mark=Side*K*34.f*S;
                DrawLine(U+Mark,V-5*S,U+Mark,V+5*S,Ink,2*S);
            }
        }
        DrawRect(Ink,U-71*S,V+168*S,142*S,7*S);
        DrawRect(Accent,U-70*S,V+169*S,140*S*P->FocusFraction(),5*S);
        Label(FString::Printf(TEXT("FOCUS  %d%%"),FMath::RoundToInt(P->FocusFraction()*100)),248,V/S+192,144,Accent,true);
    }
    if(P->HasSecondaryWeapon()){
        Label(FString::Printf(TEXT("%s %s (%d/2)"),*SwapHint,Active.Label,int32(P->RelayWeaponSlot)+1),445,Strip,185,Accent,true);
    }
    if(!P->bRoleMenu && State->bFromLobby && State->Ready && State->Warmup<=0 && !State->FreeRun &&
       !State->ReturnVote.Active() && FFortressMap::IsFortressLayout(State->Layout)){
        DrawRect(Ink,X+412*S,Canvas->SizeY-80*S,210*S,40*S);
        Label(P->MiddleOpensRoles()?TEXT("MMB  /  C    ROLES"):TEXT("C    ROLES"),
            419,Canvas->SizeY/S-60,196,Accent,true);
    }
    // Compact bottom-left class gadgets / Engineer metal / Spy disguise / Grenade fuse readout.
    const float ServerNow=float(State->GetServerWorldTimeSeconds());
    float PanelY=Canvas->SizeY-154.f*S;
    if(P->PrimeStartedAt>=0.f){
        const float Left=FMath::Max(0.f,4.0f-(ServerNow-P->PrimeStartedAt));
        DrawRect(Ink,24*S,PanelY,268*S,30*S);
        DrawRect(FLinearColor(1.f,.56f,.08f),24*S,PanelY,4*S,30*S);
        DrawText(FString::Printf(TEXT("GRENADE FUSE   %.1fs"),Left),FLinearColor(1.f,.76f,.16f),38*S,PanelY+6*S,FArenaUIStyle::CanvasFont(),1.05f*S);
        PanelY-=34*S;
    }else if(P->GrenadeStock>0){
        DrawRect(Ink,24*S,PanelY,268*S,26*S);
        DrawText(FString::Printf(TEXT("[G] CLASS GRENADE (%d)"),int32(P->GrenadeStock)),FLinearColor::White,34*S,PanelY+5*S,FArenaUIStyle::CanvasFont(),0.92f*S);
        PanelY-=30*S;
    }
    if(I==Relay::Weaver && !P->RelayWeaponSlot){
        DrawRect(Ink,24*S,PanelY,268*S,24*S);
        DrawRect(Accent,34*S,PanelY+9*S,248*S*P->SpinFraction(),6*S);
        PanelY-=28*S;
    }
    if(P->RelayRole==Relay::Engineer){
        auto Line=[&](const FString& Text,FLinearColor Tint){
            DrawRect(Ink,24*S,PanelY,402*S,27*S);
            DrawText(Text,Tint,34*S,PanelY+5*S,FArenaUIStyle::CanvasFont(),.86f*S);
            PanelY-=29*S;
        };
        Line(FString::Printf(TEXT("METAL %d   HOLD  Z GUN   X DISP   V IN   N OUT"),P->Metal),Accent);
        static const TCHAR* Names[]={TEXT("GUN"),TEXT("DISPENSER"),TEXT("ENTRY"),TEXT("EXIT")};
        if(P->Scorecard()) for(TActorIterator<ARelayBuildable> It(GetWorld());It;++It){
            if(It->OwnerPlayerId!=P->Scorecard()->GetPlayerId() || It->Health<=0) continue;
            FString Detail=FString::Printf(TEXT("%s   %d/%d HP"),Names[int32(It->Kind)],It->Health,It->MaxHealth);
            if(!It->Online(*State)) Detail+=FString::Printf(TEXT("   BUILDING %.1fs"),It->ReadyAt-ServerNow);
            else if(It->Kind==ERelayBuildKind::Sentry){
                Detail+=FString::Printf(TEXT("   L%d   AMMO %d"),It->Level,It->Ammo);
                Detail+=It->Level==3?FString::Printf(TEXT("   ROCKETS %d"),It->Rockets):
                    FString::Printf(TEXT("   UPGRADE %d/200"),It->UpgradeProgress);
            }
            Line(Detail,It->Health*3<It->MaxHealth || It->Ammo<=25 || (It->Level==3 && It->Rockets==0)?FLinearColor::Yellow:FLinearColor::White);
        }
        if(P->PendingBuild>=0 && P->PendingBuild<4 && !P->bRoleMenu){
            const auto Type=ERelayBuildKind(P->PendingBuild);
            const FRotator Yaw(0,P->GetControlRotation().Yaw,0);
            FVector Ground;
            FString Reason;
            const bool OK=ARelayBuildable::Placement(GetWorld(),P,Type,P->GetActorLocation()+Yaw.Vector()*115.,Yaw.Yaw,Ground,Reason);
            const auto Color=OK?FLinearColor(.06f,1,.65f):FLinearColor(1,.27f,.06f);
            const float Radius=P->PendingBuild==0?49:P->PendingBuild==1?32:40;
            auto Outline=[&](FVector A,FVector B){
                FVector2D From,To;
                if(PlayerOwner->ProjectWorldLocationToScreen(A,From,true) && PlayerOwner->ProjectWorldLocationToScreen(B,To,true))
                    DrawLine(From.X,From.Y,To.X,To.Y,Color,2.f*S);
            };
            Ground.Z+=3;
            for(int32 Side:{-1,1}){
                Outline(Ground+Yaw.RotateVector({-Radius,Side*Radius,0}),Ground+Yaw.RotateVector({Radius,Side*Radius,0}));
                Outline(Ground+Yaw.RotateVector({Side*Radius,-Radius,0}),Ground+Yaw.RotateVector({Side*Radius,Radius,0}));
                Outline(Ground+Yaw.RotateVector({0,Side*15.,0}),Ground+Yaw.Vector()*24.);
            }
            Outline(Ground,Ground+FVector(0,0,P->PendingBuild<2?88.:12.));
            Line(FString::Printf(TEXT("%s %d   %s   RMB CANCEL"),Names[P->PendingBuild],
                ARelayBuildable::MetalCost(Type),*Reason),Color);
        }
    }else if(P->RelayRole==Relay::Spy){
        const FString StateTxt=P->bFeigning?TEXT("[X] GET UP"):P->DisguiseTeam>=0 && P->DisguiseRole<Relay::Count?
            FString::Printf(TEXT("%s  [V] NEXT  [Z] OFF"),RelayHUD::Hints[P->DisguiseRole].Key):TEXT("[Z] MASK  [V] NEXT  [X] FEIGN");
        DrawRect(Ink,24*S,PanelY,280*S,28*S);
        DrawText(StateTxt,Accent,34*S,PanelY+6*S,FArenaUIStyle::CanvasFont(),0.92f*S);
        PanelY-=32*S;
    }else if(P->RelayRole==Relay::Warden){
        DrawRect(Ink,24*S,PanelY,280*S,28*S);
        DrawText(FString::Printf(TEXT("%d / 8   [RMB] MINE   [Z] FIRE"),ARelayDetpipe::CountFor(P)),Accent,34*S,PanelY+6*S,FArenaUIStyle::CanvasFont(),0.90f*S);
        PanelY-=32*S;
    }
    if(P->InfectedUntil>ServerNow){
        DrawRect(Ink,24*S,PanelY,240*S,28*S);
        DrawText(FString::Printf(TEXT("BIO-INFECTED  %.1fs"),P->InfectedUntil-ServerNow),FLinearColor(.36f,1.f,.24f),34*S,PanelY+6*S,FArenaUIStyle::CanvasFont(),0.95f*S);
    }else if(P->SlowUntil>ServerNow){
        DrawRect(Ink,24*S,PanelY,240*S,28*S);
        DrawText(FString::Printf(TEXT("TRANQUILIZED  %.1fs"),P->SlowUntil-ServerNow),FLinearColor(.18f,.92f,.64f),34*S,PanelY+6*S,FArenaUIStyle::CanvasFont(),0.95f*S);
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RelayHUDProof")))
        RelayHUD::Observe(*P,*State,Canvas->SizeX,Canvas->SizeY,MinHeight,Charge,Context,Denied);
#endif
}

void ARelayHUD::DrawRoles(const ARelayRunner& P,const AArenaState& State)
{
    const auto Crew=ArenaCatalog::Rows(TEXT("relay"));
    if(Crew.Num()!=Relay::Count || P.RelayRole>=Relay::Count) return;
    const float S=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float X=Canvas->SizeX*.5f-720*S,Y=Canvas->SizeY*.5f-405*S;
    const FLinearColor Ink=P.bContrast?FLinearColor::Black:FLinearColor(.005f,.012f,.022f,.98f);
    const FLinearColor White=FLinearColor::White,Dim=P.bContrast?White:FLinearColor(.59f,.73f,.81f);
    const FLinearColor Accent=P.bContrast?FLinearColor::Yellow:Crew[P.RelayRole].Tint;
    const FLinearColor Hover=P.bContrast?FLinearColor(.14f,.14f,.14f):FLinearColor(.048f,.112f,.154f);
    const FLinearColor Tile(.014f,.031f,.048f);
    auto Box=[&](RelayMenu::FRect R,FLinearColor Color){DrawRect(Color,X+R.X*S,Y+R.Y*S,R.W*S,R.H*S);};
    auto Text=[&](const FString& Value,float Left,float Center,float Width,float Size,FLinearColor Color){
        auto* Font=FArenaUIStyle::CanvasFont();
        float W,H;
        GetTextSize(Value,W,H,Font,1.f);
        const float K=S*FMath::Min(Size/FMath::Max(1.f,H),Width/FMath::Max(1.f,W));
        DrawText(Value,Color,X+Left*S,Y+Center*S-K*H*.5f,Font,K);
    };
    Box({400,170,640,486},Ink);
    Box({400,170,640,3},Accent);
    Text(TEXT("SQUAD FORTRESS   /   CHOOSE A ROLE"),420,201,455,25,White);
    const int32 Focus=P.RoleHover!=INDEX_NONE?P.RoleHover:P.RoleSelected;
    const auto Back=RelayMenu::Target(RelayMenu::Close);
    Box(Back,Focus==RelayMenu::Close?Hover:Tile);
    Text(TEXT("ESC   CLOSE"),Back.X+15,201,106,18,White);
    Text(TEXT("Switch at your spawn with full HP and no flag. Play continues."),421,240,600,18,Dim);
    for(int32 I=0;I<Relay::Count;++I){
        const auto R=RelayMenu::Target(I);
        const float Mid=R.Y+R.H*.5f;
        const bool Selected=P.RelayRole==I,Over=Focus==I;
        const FLinearColor Tint=P.bContrast?FLinearColor::Yellow:Crew[I].Tint;
        Box(R,Over?Hover:Selected?FLinearColor(.033f,.072f,.097f):Tile);
        if(Selected) Box({R.X,R.Y,6,R.H},Tint);
        if(Over) Box({R.X+6,R.Y+R.H-2,R.W-6,2},White);
        Text(P.SlotHint(I),433,Mid,69,17,Dim);
        Text(RelayHUD::Hints[I].Key,505,Mid,93,21,Selected?Tint:White);
        Text(Crew[I].Label,603,Mid,91,17,Tint);
        Text(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Relay::Pace[I]*100.f)),699,Mid,53,17,Dim);
        Text(FString::Printf(TEXT("%d HP  %d AR"),Relay::Hull[I],Relay::Armor[I]),757,Mid,104,15,Dim);
        Text(RelayHUD::Hints[I].Support,868,Mid,144,16,White);
    }
    const bool Denied=RelayHUD::Denied(P);
    const bool Pending=P.WaitingForRole();
    const bool Ready=P.SupportReady() && !Pending;
    const int32 Wait=FMath::Max(0,FMath::CeilToInt(P.ReadyAt-State.Elapsed));
    FString Status=Denied?FString(RelayHUD::Refusal(P.DeniedReason)):RelayHUD::Detail(P,State.Elapsed);
    if(Pending) Status=TEXT("Waiting for server");
    else if(!Denied && P.HasteUntil<=State.Elapsed && !(P.Barrier && P.BarrierUntil>State.Elapsed)){
        if(P.RelayRole==Relay::Kite || P.RelayRole==Relay::Anchor || P.RelayRole==Relay::Spy) Status=TEXT("Support affects only you");
        else if(P.RelayRole!=Relay::Warden) Status=TEXT("Nearby allies need clear sight within 6 m");
    }
    Text(Status,421,582,600,17,Denied?FLinearColor::Yellow:Dim);
    auto Action=RelayMenu::Target(RelayMenu::Support);
    Box(Action,Ready?(Focus==RelayMenu::Support?FLinearColor::White:Accent):Tile);
    const FLinearColor Button=Ready?FLinearColor::Black:White;
    Text(P.Bindings.Hint(EKeys::E)+TEXT("   USE SUPPORT    /    ")+RelayHUD::Hints[P.RelayRole].Key,
        Action.X+16,618,411,20,Button);
    const FString Charge=Ready?FString(TEXT("READY")):Wait?FString::Printf(TEXT("IN %ds"),Wait):FString(TEXT("WAIT"));
    Text(Charge,913,618,98,19,Button);
    if(Wait) Box({Action.X,Action.Y+Action.H-5,Action.W*P.SupportFraction(State.Elapsed),5},Accent);
}

#if WITH_EDITOR
// Drive the normal key bindings only in a separate standalone test profile.
// The script also samples the saved pixels independently of these markers.
void RelayHUD::Observe(ARelayRunner& P,const AArenaState& State,int32 W,int32 H,float MinHeight,
                       const FString& Status,const FString& DetailText,bool Denied)
{
    auto* PC=Cast<APlayerController>(P.GetController());
    if(!PC || !State.bFromLobby || P.GetNetMode()!=NM_Standalone || State.Warmup>0 || !State.Ready) return;
    static const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/RelayHUD"));
    static const FString Output=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    if(!FPaths::IsUnderDirectory(Output,Root) ||
       !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::GeneratedConfigDir()),Output) ||
       FScreenshotRequest::IsScreenshotRequested()) return;
    struct FStep {const TCHAR* Phase; uint8 Role; FKey Next;};
    static const FStep Steps[]={
        {TEXT("Courier"),0,EKeys::Two},{TEXT("Warden"),1,EKeys::Three},{TEXT("Mender"),2,EKeys::E},
        {TEXT("Full"),2,EKeys::Four},{TEXT("Anchor"),3,EKeys::Five},{TEXT("Kite"),4,EKeys::Six},
        {TEXT("Weaver"),5,EKeys::E},{TEXT("Shield"),5,EKeys::One},{TEXT("Shared"),0,FKey()}
    };
    static int32 Step=0,Frames=0;
    static FKey Held;
    static float Deadline=0;
    if(Step<0) return;
    auto Input=[&](FKey Key,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Input(Held,false);Held=FKey();}
    if(++Frames<5) return;
    if(Step==UE_ARRAY_COUNT(Steps)){
        UE_LOG(LogTemp,Display,TEXT("RELAY_HUD complete"));
        Step=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    // The first role is captured in the ordinary palette. Exercise the
    // accessibility palette on subsequent frames without saving a preference.
    if(Step==1 && !P.bContrast){P.bContrast=true;return;}
    const FStep& Expect=Steps[Step];
    const bool Full=Step==3, Shield=Step==7, Shared=Step==8;
    const bool Ready=!(Shield || Shared);
    const float S=FMath::Min(W/1440.f,H/810.f);
    const bool Good=P.RelayRole==Expect.Role && P.SupportReady()==Ready &&
        P.bContrast==(Step!=0) && Denied==Full && MinHeight>=16.85f*S &&
        (Ready?Status==TEXT("READY"):Status==FString::Printf(TEXT("%ds"),FMath::CeilToInt(P.ReadyAt-State.Elapsed))) &&
        (!Full || (P.DeniedReason==Relay::TeamFull && DetailText.Contains(TEXT("full health")))) &&
        (!Shield || (P.Barrier==12 && DetailText.Contains(TEXT("Shield 12")))) &&
        (!Shared || (!P.Barrier && !DetailText.Contains(TEXT("Shield")) && P.ReadyAt==Deadline));
    if(!Good){
        if(Frames<45) return;
        UE_LOG(LogTemp,Error,TEXT("RELAY_HUD failed phase=%s role=%d pixels=%.2f status=%s reason=%d detail=%s"),
            Expect.Phase,int32(P.RelayRole),MinHeight,*Status,int32(P.DeniedReason),*DetailText);
        Step=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(Shield) Deadline=P.ReadyAt;
    UE_LOG(LogTemp,Display,TEXT("RELAY_HUD phase=%s role=%d high=%d size=%dx%d pixels=%.2f status=%s denied=%d detail=%s"),
        Expect.Phase,int32(P.RelayRole),int32(P.bContrast),W,H,MinHeight,*Status,int32(Denied),*DetailText);
    FScreenshotRequest::RequestScreenshot(Output/(FString(Expect.Phase)+TEXT(".png")),false,false);
    Held=Expect.Next;
    if(Held.IsValid()) Input(Held,true);
    ++Step;
    Frames=0;
}
#endif
