#include "ArenaMode.h"
#include "Conversion/RelayMode.h"
#include "ArenaLanDiscovery.h"
#include "UI/ArenaUIStyle.h"
#include "UI/ArenaBuildLabel.h"
#include "ArenaInstance.h"
#include "ArenaIdentity.h"
#include "ArenaPortrait.h"
#include "ArenaRoomLayout.h"
#include "ArenaReticle.h"
#include "Engine/Texture.h"
#include "Camera/CameraComponent.h"
#include "ArenaModBrowser.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/GameplayStatics.h"
#if WITH_EDITOR
#include "UnrealClient.h"
#include "Misc/Paths.h"
#endif

namespace ArenaFront
{
enum EAction { Start,Mode,Arena,Profile,Score,Clock,Switches,Mods,Host,Join,Free,Lab,Settings,Quit,Back,Leave,
    Ready,Port,Connect,Container,Address,Paste,Identity,Alias,Preference,Look,Pick,Enable,Disable,Import,Install,Remove,
    RoomMode,RoomMap,ApplyRoom,CancelRoom,RoomBots,EndMatch,Reopen,RoomProfile,VoteYes=44,VoteNo,Bit=40,Setting=50,
    TurnKit=70,KitView,KitTeam,ApplyKit,DefaultKit,RestoreMod,ReviewPage,RelayCrew,SaltSeries,SaltDefusal,
    Controls,SaveBindings,ResetBindings,ShowInactive,RecoverMod,SoloBots,OpenFiles,PickFile,ReadFile,CheckGitHub,PlayPick,PlaySunlock,PlayCableworks,TypeAddress,
    GraphicsPage,ApplyGraphicsPage,AutoGraphics,ResetGraphics,BrowseAssets,BindAction=100,GraphicsOpt=140 };
constexpr float BrowseWidth=64.f;
constexpr int BindingRows=11;
constexpr int BindingCount=2*BindingRows;
// A local host is bound to loopback. PrivateClient starts a client-only session
// with an OS-selected adapter so that another PC on the LAN is reachable.
static TArray<FArenaLanRoom> DiscoveredLanRooms;
static FString& PendingLANRef(const AArenaRunner* H)
{
    static FString Fallback;
    if(auto* G=H?H->GetGameInstance<UArenaInstance>():nullptr) return G->PendingLAN;
    return Fallback;
}
static bool& PendingExternalRef(const AArenaRunner* H)
{
    static bool Fallback=false;
    if(auto* G=H?H->GetGameInstance<UArenaInstance>():nullptr) return G->bPendingExternal;
    return Fallback;
}
static bool PrivateClient(){return FParse::Param(FCommandLine::Get(),TEXT("PrivateClient"));}
bool ParseAddress(FString In,FString& Out,bool* OutExternal=nullptr)
{
    Out.Reset();
    if(OutExternal) *OutExternal=false;
    In.TrimStartAndEndInline();
    if(In.IsEmpty() || In.Len()>260) return false;
    for(const TCHAR C:In)
        if(C<=32 || C>=127 || C=='/' || C=='\\' || C=='?' || C=='#' || C=='@' || C=='%' || C==';' || C=='"' || C=='\'')
            return false;
    auto Decimal=[](const FString& Value,int MaxCharacters,int Max,int& Result){
        if(Value.IsEmpty() || Value.Len()>MaxCharacters || (Value.Len()>1 && Value[0]=='0')) return false;
        for(const TCHAR C:Value) if(C<'0' || C>'9') return false;
        return LexTryParseString(Result,*Value) && Result>=0 && Result<=Max;
    };
    auto ValidPort=[&](const FString& PortText,int& PortNumber){
        return Decimal(PortText,5,65535,PortNumber) && PortNumber>=1024;
    };
    int PortNumber=7777;
    if(In[0]=='['){
        int32 Close=INDEX_NONE;
        if(!In.FindChar(']',Close) || Close<3 || Close>40) return false;
        const FString V6=In.Mid(1,Close-1).ToLower();
        const FString Tail=In.Mid(Close+1);
        if(!Tail.IsEmpty()){
            if(Tail[0]!=':' || !ValidPort(Tail.Mid(1),PortNumber)) return false;
        }
        int32 Colons=0, DoubleColons=0;
        for(int32 I=0;I<V6.Len();++I){
            const TCHAR C=V6[I];
            const bool Hex=(C>='0' && C<='9') || (C>='a' && C<='f');
            if(C==':'){
                ++Colons;
                if(I>=1 && V6[I-1]==':') ++DoubleColons;
                if(I>=2 && V6[I-1]==':' && V6[I-2]==':') return false;
            }else if(!Hex) return false;
        }
        if(Colons<2 || DoubleColons>1 || V6.Contains(TEXT(":::"))) return false;
        const bool LocalV6=V6==TEXT("::1") || V6.StartsWith(TEXT("fe80:")) || V6.StartsWith(TEXT("fc")) || V6.StartsWith(TEXT("fd"));
        if(OutExternal) *OutExternal=!LocalV6;
        Out=FString::Printf(TEXT("[%s]:%d"),*V6,PortNumber);
        return true;
    }
    FString Host=In, PortText;
    int32 FirstColon=INDEX_NONE, LastColon=INDEX_NONE;
    if(In.FindChar(':',FirstColon)){
        In.FindLastChar(':',LastColon);
        if(FirstColon!=LastColon) return false; // Unbracketed IPv6 is ambiguous with port.
        Host=In.Left(FirstColon);
        PortText=In.Mid(FirstColon+1);
        if(!ValidPort(PortText,PortNumber)) return false;
    }
    if(Host.IsEmpty() || Host.Len()>253 || Host[0]=='.' || Host[Host.Len()-1]=='.') return false;
    TArray<FString> Labels;
    Host.ParseIntoArray(Labels,TEXT("."),false);
    if(Labels.IsEmpty()) return false;
    bool AllNumeric=true;
    for(const FString& Label:Labels){
        if(Label.IsEmpty()) return false;
        for(const TCHAR C:Label) if(C<'0' || C>'9'){ AllNumeric=false; break; }
    }
    if(AllNumeric){
        if(Labels.Num()!=4) return false;
        int Octets[4];
        for(int I=0;I<4;++I) if(!Decimal(Labels[I],3,255,Octets[I])) return false;
        if(Octets[0]==0 || Octets[0]>=224) return false;
        const bool Loopback=Octets[0]==127;
        if(Loopback && Host!=TEXT("127.0.0.1")) return false;
        const bool Private=Octets[0]==10 || (Octets[0]==192 && Octets[1]==168) ||
            (Octets[0]==172 && Octets[1]>=16 && Octets[1]<=31);
        const bool CGNAT=Octets[0]==100 && Octets[1]>=64 && Octets[1]<=127;
        if((Private || Loopback) && (Octets[3]==0 || Octets[3]==255)) return false;
        if(OutExternal) *OutExternal=!(Loopback || Private || CGNAT);
        Out=Host+TEXT(":")+FString::FromInt(PortNumber);
        return true;
    }
    bool LastHasLetter=false;
    for(int32 L=0;L<Labels.Num();++L){
        const FString& Label=Labels[L];
        if(Label.IsEmpty() || Label.Len()>63 || Label[0]=='-' || Label[Label.Len()-1]=='-') return false;
        for(const TCHAR C:Label){
            const bool Alpha=(C>='a' && C<='z') || (C>='A' && C<='Z');
            const bool Digit=(C>='0' && C<='9');
            if(!Alpha && !Digit && C!='-') return false;
            if(L==Labels.Num()-1 && Alpha) LastHasLetter=true;
        }
    }
    if(!LastHasLetter) return false;
    const FString Lower=Host.ToLower();
    const bool LocalName=Lower==TEXT("localhost") || Lower.EndsWith(TEXT(".local")) ||
        Lower.EndsWith(TEXT(".lan")) || Lower.EndsWith(TEXT(".ts.net"));
    if(OutExternal) *OutExternal=!LocalName;
    Out=Lower+TEXT(":")+FString::FromInt(PortNumber);
    return true;
}
struct FOption
{
    int32 Id;
    FString Name,Value;
    float X,Y,W,H;
    bool Adjust;
};
constexpr const TCHAR* Names[]={TEXT("Deathmatch"),TEXT("Team Deathmatch"),TEXT("Capture the Flag"),TEXT("Instagib"),
    TEXT("Freeze Tag"),TEXT("InstaFreeze"),TEXT("Modern Strike"),TEXT("Surge"),TEXT("Squad Fortress"),TEXT("Unreal Shooter"),TEXT("InstaFreeze CTF"),
    TEXT("1v1 Duel"),TEXT("Clan Arena"),TEXT("Unreal CTF"),TEXT("Unreal Domination")};
constexpr int32 FirstMod=3;
constexpr int32 BundledCount=UE_ARRAY_COUNT(Names)-FirstMod;
constexpr const TCHAR* Layouts[]={TEXT("Pump House"),TEXT("Spillway"),TEXT("Foundry"),TEXT("Sunlock"),TEXT("Cableworks"),TEXT("Orbital (Space)"),
    TEXT("Longest Yard (Q3DM17)"),TEXT("Camping Grounds (Q3DM6)"),TEXT("Space CTF (Q3CTF4)"),TEXT("Deck 16 (UT99)"),TEXT("Facing Worlds (CTF-Face)"),TEXT("Morpheus (UT99)"),
    TEXT("2Fort (Q3F)"),TEXT("Well (Q3F)"),TEXT("Badlands (Q3F)"),TEXT("Dustbowl (AD)")};
constexpr const TCHAR* Goals[]={TEXT("Playlist default"),TEXT("1"),TEXT("3"),TEXT("5"),TEXT("10"),TEXT("20"),TEXT("30")};
constexpr const TCHAR* Times[]={TEXT("1 min"),TEXT("5 min"),TEXT("10 min"),TEXT("15 min"),TEXT("20 min"),TEXT("No limit")};
constexpr const TCHAR* Info[]={
    TEXT("Pick up weapons. Hold the aim button to zoom."),
    TEXT("Every frag counts for your team. Cover your allies."),
    TEXT("Bring their flag home while keeping yours safe."),
    TEXT("Railgun only. Hold aim to zoom. One hit, one frag."),
    TEXT("Freeze every opponent for a point. Thaw allies in 3s."),
    TEXT("One hit freezes. Freeze the whole team for a point."),
    TEXT("Buy for 20s. Toggle aim with the zoom button."),
    TEXT("Surge rifle and double jumps. Hold the high ground."),
    TEXT("Class-based CTF. Pick a class and steal their flag."),
    TEXT("12 UT99 weapons, double-tap dodge & alt fire."),
    TEXT("One-hit freeze railgun + Two Forts CTF. Thaw allies & cap."),
    TEXT("1v1 Tournament Duel. Control mega, armor & weapon spawns."),
    TEXT("Round-based team arena. Full arsenal, 200 HP, zero self-damage."),
    TEXT("UT99 CTF with Translocator, Dual Enforcers & Guided Redeemer."),
    TEXT("UT99 Domination. Capture and hold Control Points A, B & C.")};
static_assert(UE_ARRAY_COUNT(Info)==UE_ARRAY_COUNT(Names));
constexpr const TCHAR* ModeTags[]={
    TEXT("FREE-FOR-ALL  /  BASE"),
    TEXT("TEAM COMBAT  /  BASE"),
    TEXT("TWO FORTS CTF  /  BASE"),
    TEXT("RAILGUN  /  1-HIT FRAG"),
    TEXT("TEAM FREEZE  /  THAW ALLIES"),
    TEXT("RAILGUN FREEZE TAG"),
    TEXT("TACTICAL BUY  /  CS STYLE"),
    TEXT("HIGH-GROUND  /  DOUBLE JUMP"),
    TEXT("CLASS CTF  /  FORTRESS STYLE"),
    TEXT("12 DUAL-FIRE  /  UT STYLE"),
    TEXT("RAILGUN FREEZE  /  CTF"),
    TEXT("1V1 TOURNAMENT  /  Q3A"),
    TEXT("ALL WEAPONS  /  ROUNDS"),
    TEXT("UT99 CTF  /  TRANSLOCATOR"),
    TEXT("3 CONTROL POINTS  /  UT99")};
static_assert(UE_ARRAY_COUNT(ModeTags)==UE_ARRAY_COUNT(Names));
constexpr const TCHAR* ModTags[]={
    TEXT("RAILGUN  /  1-HIT FRAG"),
    TEXT("TEAM FREEZE  /  THAW ALLIES"),
    TEXT("RAILGUN FREEZE TAG"),
    TEXT("TACTICAL BUY  /  CS STYLE"),
    TEXT("HIGH-GROUND  /  DOUBLE JUMP"),
    TEXT("CLASS CTF  /  FORTRESS STYLE"),
    TEXT("12 DUAL-FIRE  /  UT STYLE"),
    TEXT("RAILGUN FREEZE  /  CTF"),
    TEXT("1V1 TOURNAMENT  /  Q3A"),
    TEXT("ALL WEAPONS  /  ROUNDS"),
    TEXT("UT99 CTF  /  TRANSLOCATOR"),
    TEXT("3 CONTROL POINTS  /  UT99")};
static_assert(UE_ARRAY_COUNT(ModTags)==BundledCount);

struct FNavRegion { float X,Y,W,H; int32 Kind; int32 Arg; };
static bool CanManageMods(const AArenaRunner* H);
static FString InactiveId(const AArenaRunner* H);
static int MapForMode(int M,int Previous);
static int32 UnifiedModeCount(const AArenaRunner* H)
{
    const int32 BaseAndBundled=UE_ARRAY_COUNT(Names);
    const int32 Installed=(H && H->ModBrowser)?H->ModBrowser->Installed.Num():0;
    return BaseAndBundled+Installed;
}
static int32 ActiveUnifiedModeIndex(const AArenaRunner* H,const UArenaInstance* G)
{
    if(!H) return 0;
    if(G && !G->LobbyProfile.IsEmpty() && H->ChoiceMode<FirstMod && H->ModBrowser){
        const int32 Found=H->ModBrowser->Installed.IndexOfByKey(G->LobbyProfile);
        if(Found!=INDEX_NONE) return UE_ARRAY_COUNT(Names)+Found;
    }
    return FMath::Clamp(H->ChoiceMode,0,int32(UE_ARRAY_COUNT(Names))-1);
}
static int32 ComputePlayModeWindowStart(const AArenaRunner* H,const UArenaInstance* G,int32 Total,int32 VisibleMax)
{
    if(!G) return 0;
    auto* MutableG=const_cast<UArenaInstance*>(G);
    const int32 MaxStart=FMath::Max(0,Total-VisibleMax);
    MutableG->PlayModeScroll=FMath::Clamp(MutableG->PlayModeScroll,0,MaxStart);
    const int32 Active=ActiveUnifiedModeIndex(H,G);
    if(Active!=MutableG->LastTrackedActiveMode){
        MutableG->LastTrackedActiveMode=Active;
        if(Active<MutableG->PlayModeScroll) MutableG->PlayModeScroll=Active;
        else if(Active>=MutableG->PlayModeScroll+VisibleMax) MutableG->PlayModeScroll=FMath::Clamp(Active-VisibleMax+1,0,MaxStart);
    }
    return MutableG->PlayModeScroll;
}
// Kind: 0=TopTab(Arg=Page or -1 for Lab), 1=UnloadMod, 2=ModCardSelect(Arg=ModIndex), 3=ModCardPlay(Arg=ModIndex),
//       4=PlayModeSelect(Arg=UnifiedIdx), 5=PlayModeLaunch(Arg=UnifiedIdx), 6=PlayModeScroll(Arg=-1/+1),
//       7=QuickBotDifficulty, 8=QuickSoloBots(Arg=-1/+1), 9=OpenGraphicsPage
static bool ShowTopNav(const AArenaRunner* H,const AArenaState* S)
{
    if(!H || !S || !S->bLobbyOpen || H->bMenu || H->bFrontTravel || H->GetNetMode()!=NM_Standalone) return false;
    if(H->FrontPage==4 || H->FrontPage==8 || H->FrontPage==9) return false;
    if(H->FrontPage==6 && H->ModBrowser && (H->ModBrowser->Busy || !H->ModBrowser->PendingId.IsEmpty())) return false;
    return true;
}
static bool HasActiveMod(const AArenaRunner* H,const UArenaInstance* G)
{
    return H && (H->ChoiceMode>=FirstMod || (G && !G->LobbyProfile.IsEmpty()));
}
static FString ActiveModBadge(const AArenaRunner* H,const UArenaInstance* G)
{
    if(!H) return TEXT("MODE  /  DEATHMATCH");
    if(G && !G->LobbyProfile.IsEmpty() && H->ChoiceMode<FirstMod) return TEXT("MOD  /  ")+G->LobbyProfile.ToUpper();
    if(H->ChoiceMode>=FirstMod && H->ChoiceMode<UE_ARRAY_COUNT(Names)) return TEXT("MOD  /  ")+FString(Names[H->ChoiceMode]).ToUpper();
    return TEXT("MODE  /  ")+FString(Names[FMath::Clamp(H->ChoiceMode,0,FirstMod-1)]).ToUpper();
}
static TArray<FNavRegion> NavRegions(const AArenaRunner* H,const AArenaState* S)
{
    TArray<FNavRegion> Regions;
    if(!H || !S) return Regions;
    const auto* G=H->GetGameInstance<UArenaInstance>();
    if(ShowTopNav(H,S)){
        // Top navigation bar in the header band (Y=36..72, X=364..1388)
        const int32 TabPages[]={0,6,5,-1,1};
        const float TabX[]={364.f,460.f,608.f,752.f,878.f};
        const float TabW[]={88.f,140.f,136.f,118.f,104.f};
        for(int32 I=0;I<5;++I) Regions.Add({TabX[I],38.f,TabW[I],34.f,0,TabPages[I]});
        if(HasActiveMod(H,G)) Regions.Add({1278.f,38.f,110.f,34.f,1,0});
    }
    // Unified clickable Game Modes & Loaded Mods list on FrontPage==0
    if(H->FrontPage==0 && S->bLobbyOpen && H->GetNetMode()==NM_Standalone && !H->bMenu && !H->bFrontTravel){
        const int32 Total=UnifiedModeCount(H);
        const int32 VisibleMax=FMath::Min(Total,15);
        const int32 StartIdx=ComputePlayModeWindowStart(H,G,Total,VisibleMax);
        if(Total>VisibleMax){
            Regions.Add({1314.f,205.f,34.f,22.f,6,-1});
            Regions.Add({1354.f,205.f,34.f,22.f,6,1});
        }
        const float ListTop=228.f, ListPitch=VisibleMax>11?23.f:30.f;
        for(int32 Row=0;Row<VisibleMax;++Row){
            const int32 Idx=StartIdx+Row;
            const float Y=ListTop+Row*ListPitch;
            Regions.Add({784.f,Y,508.f,ListPitch-2.f,4,Idx});
            Regions.Add({1296.f,Y,92.f,ListPitch-2.f,5,Idx});
        }
        // Quick Bot Difficulty & Solo Bots controls below Multiplayer & Tools
        Regions.Add({784.f,672.f,298.f,30.f,7,1});
        Regions.Add({1200.f,672.f,94.f,30.f,8,-1});
        Regions.Add({1294.f,672.f,94.f,30.f,8,1});
    }
    // Right-side Display & Graphics launch card on Settings (FrontPage==1)
    if(H->FrontPage==1 && (S->bLobbyOpen || H->bMenu) && !H->bFrontTravel){
        Regions.Add({784.f,592.f,566.f,92.f,9,0});
    }
    // Waiting room host Copy Invite Address card (FrontPage==4)
    if(H->FrontPage==4 && H->GetNetMode()==NM_ListenServer && !H->bFrontTravel){
        Regions.Add({784.f,112.f,566.f,56.f,10,0});
    }
    // Discovered LAN room join cards on Multiplayer / Join (FrontPage==5)
    if(H->FrontPage==5 && S->bLobbyOpen && !H->bFrontTravel && H->GetWorld()){
        ArenaLanDiscovery::PollRooms(H->GetWorld()->GetTimeSeconds(),DiscoveredLanRooms);
        const int32 ShowLan=FMath::Min(DiscoveredLanRooms.Num(),3);
        for(int32 I=0;I<ShowLan;++I){
            Regions.Add({784.f,578.f+I*34.f,566.f,30.f,11,I});
        }
    }
    // Right-side clickable Mod Catalog on FrontPage==6 when browsing normal mods
    if(H->FrontPage==6 && H->ModBrowser && CanManageMods(H) &&
       !H->ModBrowser->Busy && H->ModBrowser->PendingId.IsEmpty() && !H->ModBrowser->BrowsingFiles &&
       InactiveId(H).IsEmpty()){
        const int32 Total=BundledCount+H->ModBrowser->Installed.Num();
        const int32 VisibleMax=FMath::Min(Total,12);
        const int32 StartIdx=FMath::Clamp(H->ModIndex-VisibleMax+1,0,FMath::Max(0,Total-VisibleMax));
        const float CardTop=316.f, CardPitch=VisibleMax>10?30.f:36.f;
        for(int32 Row=0;Row<VisibleMax;++Row){
            const int32 Idx=StartIdx+Row;
            const float Y=CardTop+Row*CardPitch;
            Regions.Add({784.f,Y,468.f,CardPitch-3.f,2,Idx});
            Regions.Add({1256.f,Y,94.f,CardPitch-3.f,3,Idx});
        }
    }
    return Regions;
}
static bool HandleNavClick(AArenaRunner* H,const AArenaState* S,float U,float V)
{
    for(const auto& R:NavRegions(H,S)){
        if(U<R.X || U>=R.X+R.W || V<R.Y || V>=R.Y+R.H) continue;
        H->bTypingFrontText=false;
        if(R.Kind==0){
            if(R.Arg==-1){
                H->RememberLobbySettings(); H->bFrontTravel=true;
                UGameplayStatics::OpenLevel(H,TEXT("/Engine/Maps/Entry"),true,TEXT("game=/Script/ModArena.GoreLab?Front=Match"));
            }else if(R.Arg==6){
                H->OpenFrontPage(6);
            }else{
                if(H->FrontPage==6 && H->ModBrowser) H->ModBrowser.Reset();
                H->OpenFrontPage(R.Arg);
            }
            return true;
        }
        if(R.Kind==1){
            H->ChoiceMode=0; H->ChoiceRules=0; H->ChoiceBits=0; H->GoalChoice=0;
            H->ChoiceMap=MapForMode(0,H->ChoiceMap);
            H->ChoiceCommunity.Reset();
            if(auto* G=H->GetGameInstance<UArenaInstance>()) G->LobbyProfile.Reset();
            if(H->FrontPage==6 && H->ModBrowser) H->ModBrowser.Reset();
            H->OpenFrontPage(0);
            H->FrontNotice=TEXT("Restored Base Game (Deathmatch).");
            H->RememberLobbySettings();
            return true;
        }
        if(R.Kind==2){
            H->ModIndex=R.Arg;
            if(H->ModBrowser) H->ModBrowser->Message.Reset();
            H->FrontRow=0;
            return true;
        }
        if(R.Kind==3){
            H->ModIndex=R.Arg;
            H->FrontRow=0;
            H->FrontAction(0,0);
            return true;
        }
        if(R.Kind==4 || R.Kind==5){
            auto* G=H->GetGameInstance<UArenaInstance>();
            if(!G) return true;
            H->FrontNotice.Reset();
            const int32 AllModes=UE_ARRAY_COUNT(Names);
            if(R.Arg>=0 && R.Arg<AllModes){
                if(H->ChoiceMode!=R.Arg || !G->LobbyProfile.IsEmpty()){
                    H->ChoiceMode=R.Arg;
                    H->ChoiceRules=0; H->ChoiceBits=0; H->GoalChoice=0;
                    H->ChoiceMap=MapForMode(R.Arg,H->ChoiceMap);
                    G->LobbyProfile.Reset();
                    H->ChoiceCommunity.Reset();
                }
                H->FrontRow=0;
                H->RememberLobbySettings();
                if(R.Kind==5) H->LaunchMatch(false);
            }else if(H->ModBrowser){
                const int32 CommunityIdx=R.Arg-AllModes;
                if(H->ModBrowser->Installed.IsValidIndex(CommunityIdx)){
                    const FString Id=H->ModBrowser->Installed[CommunityIdx];
                    if(FModBrowser::NetworkPin(Id).IsEmpty()){
                        H->FrontNotice=TEXT("Mod changed on disk. Open Mod Manager to review it.");
                        return true;
                    }
                    if(H->ChoiceMode>=FirstMod){
                        H->ChoiceMode=0;
                        H->ChoiceMap=MapForMode(0,H->ChoiceMap);
                    }
                    H->ChoiceRules=0; H->ChoiceBits=0; H->GoalChoice=0;
                    G->LobbyProfile=H->ChoiceCommunity=Id;
                    H->FrontRow=0;
                    H->RememberLobbySettings();
                    if(R.Kind==5) H->LaunchMatch(false);
                }
            }
            return true;
        }
        if(R.Kind==6){
            if(auto* G=H->GetGameInstance<UArenaInstance>()){
                const int32 MaxStart=FMath::Max(0,UnifiedModeCount(H)-11);
                G->PlayModeScroll=FMath::Clamp(G->PlayModeScroll+R.Arg,0,MaxStart);
            }
            return true;
        }
        if(R.Kind==7){
            H->SelectMenu(13,1);
            H->RememberLobbySettings();
            return true;
        }
        if(R.Kind==8){
            if(auto* G=H->GetGameInstance<UArenaInstance>(); G && H->ChoiceMode==0){
                G->SoloRivals=(G->SoloRivals+5+(R.Arg<0?-1:1))%5;
                H->RememberLobbySettings();
            }
            return true;
        }
        if(R.Kind==9){
            H->OpenFrontPage(11);
            return true;
        }
        if(R.Kind==10){
            const FString Invite=ArenaLanDiscovery::LocalInviteAddress(H->LocalPort);
            FPlatformApplicationMisc::ClipboardCopy(*Invite);
            H->FrontNotice=FString::Printf(TEXT("Copied LAN invite address to clipboard: %s"),*Invite);
            return true;
        }
        if(R.Kind==11 && DiscoveredLanRooms.IsValidIndex(R.Arg)){
            const FString Endpoint=DiscoveredLanRooms[R.Arg].Address;
            H->RememberLobbySettings();
            H->FrontNotice=TEXT("Joining LAN room ")+Endpoint+TEXT("...");
            if(auto* PC=Cast<APlayerController>(H->GetController())) PC->ClientTravel(Endpoint,TRAVEL_Absolute);
            return true;
        }
    }
    return false;
}
static bool HandleTypingInput(AArenaRunner* H,APlayerController* PC)
{
    if(!H || !PC || !H->bTypingFrontText) return false;
    auto Key=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    const bool Shift=PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
    const bool Ctrl=PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
    if(Key(EKeys::Escape)){
        H->CancelFrontTextDraft();
        return true;
    }
    if(Ctrl && Key(EKeys::V)){
        FString Clip; FPlatformApplicationMisc::ClipboardPaste(Clip);
        Clip.TrimStartAndEndInline();
        H->FrontTextDraft=Clip.Left(120);
        return true;
    }
    if(Key(EKeys::BackSpace)){
        if(!H->FrontTextDraft.IsEmpty()) H->FrontTextDraft.LeftChopInline(1);
        return true;
    }
    if(Key(EKeys::Enter)){
        H->CommitFrontTextDraft(H->FrontTextDraft);
        return true;
    }
    auto Append=[&](TCHAR C){ if(H->FrontTextDraft.Len()<120) H->FrontTextDraft.AppendChar(C); };
    const FKey Letters[]={EKeys::A,EKeys::B,EKeys::C,EKeys::D,EKeys::E,EKeys::F,EKeys::G,EKeys::H,EKeys::I,EKeys::J,
        EKeys::K,EKeys::L,EKeys::M,EKeys::N,EKeys::O,EKeys::P,EKeys::Q,EKeys::R,EKeys::S,EKeys::T,
        EKeys::U,EKeys::V,EKeys::W,EKeys::X,EKeys::Y,EKeys::Z};
    for(int32 I=0;I<26;++I) if(Key(Letters[I])){ Append(TCHAR((Shift?'A':'a')+I)); return true; }
    const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    const FKey NumPad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
    for(int32 I=0;I<10;++I) if(Key(Digits[I]) || Key(NumPad[I])){ Append(TCHAR('0'+I)); return true; }
    if(Key(EKeys::Period) || Key(EKeys::Decimal)){ Append('.'); return true; }
    if(Key(EKeys::Semicolon)){ Append(Shift?':':';'); return true; }
    if(Key(EKeys::Hyphen) || Key(EKeys::Subtract)){ Append(Shift?'_':'-'); return true; }
    if(Key(EKeys::LeftBracket)){ Append('['); return true; }
    if(Key(EKeys::RightBracket)){ Append(']'); return true; }
    return true;
}

static bool CanManageMods(const AArenaRunner* H)
{
    const auto* S=H->GetWorld()?H->GetWorld()->GetGameState<AArenaState>():nullptr;
    return S && S->bFromLobby && S->bLobbyOpen && H->GetNetMode()==NM_Standalone && !H->bMenu && !H->bFrontTravel;
}

// Inactive entries are a separate tail of the carousel. Never return their
// IDs to the selector, host, removal or rollback paths.
static FString InactiveId(const AArenaRunner* H)
{
    const auto& B=H->ModBrowser;
    if(!B) return {};
    const int I=H->ModIndex-BundledCount-B->Installed.Num();
    return B->Inactive.IsValidIndex(I)?B->Inactive[I]:FString();
}

static int ReviewPages(const FModBrowser& B)
{
    return B.PageCount();
}

FString Community(const AArenaRunner* H)
{
    const int I=H->ModIndex-BundledCount;
    const auto& B=H->ModBrowser;
    return B && B->Installed.IsValidIndex(I) && !B->Inactive.Contains(B->Installed[I])?B->Installed[I]:FString();
}
// Preview and launch must agree. Browsing never edits the active setup.
static int MapForMode(int M,int Previous)
{
    if(M==13) return (Previous==8 || Previous==10 || Previous==3 || Previous==4)?Previous:10; // Unreal CTF -> FacingWorlds
    if(M==8) return (Previous==3 || Previous==4 || (Previous>=12 && Previous<=15))?Previous:3;
    if(M==2 || M==10) return (Previous==3 || Previous==4 || Previous==8 || Previous==10 || (Previous>=12 && Previous<=14))?Previous:3;
    if(M==9 || M==14) return (Previous==9 || Previous==11 || Previous==0 || Previous==1 || Previous==2 || Previous==5 || Previous==6 || Previous==7)?Previous:9;
    return (Previous==3 || Previous==4 || Previous==8 || Previous==10 || Previous>=12)?0:FMath::Clamp(Previous,0,int32(UE_ARRAY_COUNT(Layouts))-1);
}
static FString MapLabel(int Index)
{
    if(Index==3) return TEXT("Two Forts / Sunlock");
    if(Index==4) return TEXT("Twin Forts / Cableworks");
    return Layouts[FMath::Clamp(Index,0,int32(UE_ARRAY_COUNT(Layouts))-1)];
}
static int PreviewMode(const AArenaRunner* H,const UArenaInstance* G)
{
    if(H->ModIndex<BundledCount) return FirstMod+H->ModIndex;
    // Reopening the active community recipe keeps its configured team mode.
    return G && !G->LobbyProfile.IsEmpty() && G->LobbyProfile==Community(H) && H->ChoiceMode<FirstMod?H->ChoiceMode:0;
}
TArray<FOption> Rows(const AArenaRunner* H)
{
    TArray<FOption> Out;
    const auto* G=H->GetGameInstance<UArenaInstance>();
    const int M=H->ChoiceMode;
    const auto& B=H->ModBrowser;
    auto Add=[&](int Id,FString Name,FString Value=FString(),bool Adjust=false){
        const int I=Out.Num();
        // Leave space below the longest Settings list for status and navigation.
        const float Pitch=H->FrontPage==1?29.f:H->FrontPage==4?48.f:H->FrontPage==7?52.f:H->FrontPage==6?48.f:59.f;
        const float Top=H->FrontPage==1?168.f:181.f;
        Out.Add({Id,Name,Value,88.f,Top+I*Pitch,620.f,Pitch-6,Adjust});
    };
    switch(H->FrontPage){
    case 0:{
        const int Rivals=M==0 && G?G->SoloRivals:4;
        const bool HasCustomProfile=G && !G->LobbyProfile.IsEmpty() && M<FirstMod;
        const FString StartLabel=HasCustomProfile?FString(TEXT("PLAY  "))+G->LobbyProfile.ToUpper():
            M>0?FString(TEXT("PLAY  "))+FString(Names[M]).ToUpper():
            Rivals==0?FString(TEXT("START SOLO")):Rivals==1?FString(TEXT("START DUEL")):
            FString::Printf(TEXT("START WITH %d BOTS"),Rivals);
        Add(Start,StartLabel,TEXT("ENTER"));
        Add(Mode,HasCustomProfile?TEXT("Base mode"):TEXT("Game mode"),Names[M],true);
        if(M!=6 && M!=7) Add(Arena,TEXT("Arena"),MapLabel(H->ChoiceMap),true);
        if(M<3) Add(Profile,TEXT("Rules"),G && !G->LobbyProfile.IsEmpty()?G->LobbyProfile:H->ChoiceRules?FString(TEXT("Low Gravity (Orbit)")):FString(TEXT("Standard (Foundry)")),true);
        if(M==4 || M==5) Add(Score,TEXT("Team points to win"),FString::FromInt(H->GoalChoice+3),true);
        else if(M!=6){
            Add(Score,M==2 || M==8 || M==10 || M==13?TEXT("Capture limit"):M==7 || M==14?TEXT("Point limit"):M==12?TEXT("Round limit"):TEXT("Frag limit"),Goals[H->GoalChoice],true);
            Add(Clock,TEXT("Time limit"),Times[H->TimeChoice],true);
        }
        if(M==6){
            static const TCHAR* SaltPresets[]={TEXT("Saltworks (Hold)"),TEXT("Saltworks (Defusal)"),
                TEXT("Dust II (Defusal)"),TEXT("Inferno (Defusal)"),TEXT("Nuke (Defusal)"),TEXT("Office (Hostage)")};
            Add(SaltSeries,TEXT("Series"),H->bSaltSeries?TEXT("First to 3 + OT"):TEXT("First to 2"),true);
            Add(SaltDefusal,TEXT("Map / Objective"),SaltPresets[FMath::Clamp(H->SaltMapChoice,0,5)],true);
        }
        if(M==8) Add(RelayCrew,TEXT("Solo teams"),H->bRelayCrew?TEXT("6 vs 6   /   All roles"):TEXT("2 vs 2"),true);
        Add(Switches,M==0?TEXT("Switches and solo bots"):TEXT("Gameplay switches"),TEXT("G"));
        Add(Mods,TEXT("Manage mods"),TEXT("M"));
        if(H->GetNetMode()==NM_Standalone){
            Out.Last().W=306.f;
            const float ModsY=Out.Last().Y;
            Out.Add({BrowseAssets,TEXT("Asset browser"),TEXT("F8"),402.f,ModsY,306.f,53.f,false});
        }
        const int Left=Out.Num();
        if(H->SupportsLocalSession()) Add(Host,TEXT("Host room"),TEXT("H"));
        if(H->SupportsLocalSession() || PrivateClient()) Add(Join,TEXT("Join server"),TEXT("J"));
        Add(Free,M>=FirstMod && M!=9?TEXT("Base practice"):TEXT("Free practice"));
        Add(Lab,TEXT("Impact lab"),TEXT("F2"));
        Add(Settings,TEXT("Settings"));
        Add(Quit,TEXT("Quit game"));
        const int RightCount=Out.Num()-Left;
        const int Cols=RightCount<=4?2:3;
        const float Gap=8.f;
        const float BtnW=(604.f-(Cols-1)*Gap)/float(Cols);
        for(int I=Left;I<Out.Num();++I){
            const int K=I-Left;
            Out[I].X=784.f+(K%Cols)*(BtnW+Gap); Out[I].Y=584.f+(K/Cols)*44.f; Out[I].W=BtnW; Out[I].H=38.f;
        }
        break;}
    case 1:{
        const TCHAR* Presets[]={TEXT("Minimal"),TEXT("Default"),TEXT("Maximum"),TEXT("Reduced")};
        const TCHAR* GoreLabels[]={TEXT("Off"),TEXT("Reduced"),TEXT("Default"),TEXT("Excessive")};
        if(!H->bMenu) Add(Identity,TEXT("Player profile"),ArenaIdentity::Name());
        if(H->GetNetMode()==NM_Standalone){
            const auto* Mode=H->GetWorld()->GetAuthGameMode<AArenaMode>();
            const auto* S=H->GetWorld()->GetGameState<AArenaState>();
            if(Mode && S && (S->bLobbyOpen?(M<2 || M==9):(!S->FreeRun && (S->Playlist=="DM" || S->Playlist=="TDM")))){
                const FString Level=Mode->PracticeDifficultyLabel();
                if(Level=="Normal" || Level=="Hard") Add(Setting+13,TEXT("Bot difficulty"),Level,true);
            }
        }
        Add(Setting+6,TEXT("Camera"),H->bFieldCamera?TEXT("Field"):TEXT("Classic"),true);
        Add(Setting+7,TEXT("HUD"),H->bContrast?TEXT("High contrast"):TEXT("Standard"),true);
        Add(Setting+8,TEXT("Flashes & impact detail"),Presets[FMath::Clamp(H->EffectsPreset,0,3)],true);
        Add(Setting+18,TEXT("Gore"),GoreLabels[FMath::Clamp(H->GorePreset,0,3)],true);
        Add(Setting+9,TEXT("Volume"),FString::Printf(TEXT("%d%%"),FMath::RoundToInt(H->Volume*100)),true);
        Add(Setting+10,TEXT("Graphics"),H->bCompetitive?TEXT("Competitive"):TEXT("Quality"),true);
        if(G) Add(Setting+14,TEXT("Render scale"),G->ScaleLabel(),true);
        Add(GraphicsPage,TEXT("Display & Graphics"),TEXT("Resolution / RT / PT"));
        const TCHAR* CrosshairStyles[]={TEXT("Classic Cross"),TEXT("Dot"),TEXT("Circle + Dot"),TEXT("T-Cross"),TEXT("Chevron")};
        const TCHAR* CrosshairColors[]={TEXT("Cyan"),TEXT("White"),TEXT("Green"),TEXT("Yellow"),TEXT("Magenta")};
        Add(Setting+17,TEXT("Reticle"),H->bContrastReticle?TEXT("High contrast"):TEXT("Standard"),true);
        Add(Setting+19,TEXT("Crosshair style"),CrosshairStyles[FMath::Clamp(H->ReticleStyle,0,4)],true);
        Add(Setting+20,TEXT("Crosshair color"),CrosshairColors[FMath::Clamp(H->ReticleColor,0,4)],true);
        Add(Setting+21,TEXT("CGaz strafe HUD"),H->bShowCGaz?TEXT("On"):TEXT("Off"),true);
        Add(Setting+16,TEXT("Equipment motion"),H->bStableView?TEXT("Stable"):TEXT("Dynamic"),true);
        Add(Controls,TEXT("Controls"),TEXT("Keyboard + mouse"));
        Add(Back,TEXT("Back"),TEXT("ESC")); break;}
    case 2: case 9:{
        const TCHAR* Labels[]={TEXT("Low gravity"),TEXT("Double jump"),TEXT("Rocket jump"),TEXT("Bullet penetration"),TEXT("Offhand grapple")};
        for(int I=0;I<5;++I) if(I!=1 || M!=7) Add(Bit+I,Labels[I],H->LobbySwitches()&(1<<I)?TEXT("On"):TEXT("Off"),true);
        if(H->FrontPage==2 && H->GetNetMode()==NM_Standalone && M==0 && G)
            Add(SoloBots,TEXT("Solo opponents"),G->SoloRivals==0?FString(TEXT("0   /   No bots")):
                G->SoloRivals==1?FString(TEXT("1   /   Duel")):FString::FromInt(G->SoloRivals),true);
        if(H->FrontPage==9 && M<3) Add(RoomProfile,TEXT("Rules profile"),!H->ChoiceCommunity.IsEmpty()?H->ChoiceCommunity:H->ChoiceRules?FString(TEXT("Orbit")):FString(TEXT("Foundry")),true);
        Add(Back,TEXT("Back"),TEXT("ESC")); break;}
    case 3:
        Add(Back,TEXT("RESUME"),TEXT("ESC")); Add(Settings,TEXT("Settings"));
        if(H->GetNetMode()==NM_ListenServer) Add(EndMatch,TEXT("Return party to room"));
        // Keep leave and quit at stable positions if a vote ends while the menu is open.
        if(H->GetNetMode()==NM_ListenServer){ Add(Leave,TEXT("Close room")); Add(Quit,TEXT("Quit game")); }
        if(const auto* S=H->GetWorld()->GetGameState<AArenaState>();S && S->PlayerArray.ContainsByPredicate([](const auto& Entry){
            const auto* Card=Cast<AArenaPlayer>(Entry.Get());
            return Card && Card->bRoomHost;
        })){
            const auto& Vote=S->ReturnVote;
            const bool Confirmed=H->Scorecard() && Vote.Yes.Contains(H->Scorecard()->GetPlayerId());
            if(H->GetNetMode()==NM_Client){
                if(Vote.Active()) Add(VoteYes,Confirmed?TEXT("Voted to return"):TEXT("Vote to return"),TEXT("Y"));
                else Add(VoteYes,TEXT("Request return vote"),TEXT("15 seconds"));
            }else if(Vote.Active()) Add(VoteYes,Confirmed?TEXT("Voted to return"):TEXT("Vote to return"),TEXT("Y"));
            if(H->GetNetMode()==NM_Client){ Add(Leave,TEXT("Leave for lobby")); Add(Quit,TEXT("Quit game")); }
            if(Vote.Active()) Add(VoteNo,Confirmed?TEXT("Cancel vote"):TEXT("Keep playing"),TEXT("N"));
        }else if(H->GetNetMode()!=NM_ListenServer){ Add(Leave,TEXT("Leave for lobby")); Add(Quit,TEXT("Quit game")); }
        break;
    case 8:
        Add(Back,TEXT("KEEP PLAYING"),TEXT("ESC"));
        if(H->GetNetMode()==NM_ListenServer) Add(Reopen,TEXT("End match for everyone"));
        break;
    case 4:
        Add(Ready,H->GetNetMode()==NM_ListenServer?TEXT("START MATCH"):H->Scorecard() && H->Scorecard()->bLobbyReady?TEXT("CANCEL READY"):TEXT("READY UP"),TEXT("ENTER"));
        if(H->GetNetMode()==NM_ListenServer){
            if(M<3) Add(RoomMode,TEXT("Next mode"),Names[M],true);
            if(M!=6 && M!=7) Add(RoomMap,TEXT("Next arena"),MapLabel(H->ChoiceMap),true);
            if(M!=6 && M!=7) Add(ApplyRoom,TEXT("Apply and reopen room"),H->PendingRoomChanges()?TEXT("NEW VOTE"):TEXT("UNCHANGED"));
            if(M==4 || M==5) Add(Score,TEXT("Team points to win"),FString::FromInt(H->GoalChoice+3),true);
            else if(M!=6 && M!=7){
                Add(Score,M==2 || M==8?TEXT("Capture limit"):M==7?TEXT("Point limit"):TEXT("Frag limit"),Goals[H->GoalChoice],true);
                Add(Clock,TEXT("Time limit"),Times[H->TimeChoice],true);
            }
            const auto* S=H->GetWorld()->GetGameState<AArenaState>();
            if(((M>=0 && M<=3) || M==9) && S && !S->bHumansOnly)
                Add(RoomBots,TEXT("Bot slots"),H->ChoiceBots?FString::FromInt(H->ChoiceBots):FString(TEXT("Humans only")),true);
            if(M<3 || M==9) Add(Switches,TEXT("Gameplay switches"),TEXT("G"));
            if(H->PendingRoomChanges()) Add(CancelRoom,TEXT("Discard edits"));
        }
        Add(Leave,H->GetNetMode()==NM_ListenServer?TEXT("Close room"):TEXT("Leave room"),TEXT("ESC")); break;
    case 5:
        Add(Container,TEXT("JOIN DOCKER SERVER"),TEXT("127.0.0.1:7777"));
        if(H->SupportsLocalSession()){
            Add(Connect,TEXT("Join local room"),FString::FromInt(H->LocalPort));
            Add(Port,TEXT("Local UDP port"),FString::FromInt(H->LocalPort),true);
        }
        Add(TypeAddress,H->bTypingFrontText?TEXT("Typing address (ENTER ok)"):TEXT("Type server address"),
            H->bTypingFrontText?(H->FrontTextDraft+TEXT("_")):(PendingLANRef(H).IsEmpty()?FString(TEXT("IP or hostname")):PendingLANRef(H)));
        Add(Paste,TEXT("Paste server address"),TEXT("CTRL + V"));
        if(!PendingLANRef(H).IsEmpty()) Add(Address,PendingExternalRef(H)?TEXT("Join external server"):TEXT("Join server address"),PendingLANRef(H));
        Add(Back,TEXT("Back"),TEXT("ESC")); break;
    case 10:{
        const auto Actions=FArenaBindings::Actions();
        check(Actions.Num()==BindingCount);
        for(int I=0;I<Actions.Num();++I){
            const FKey Action=Actions[I];
            const FString Value=Action==H->AwaitBinding?TEXT("Press a key..."):H->BindDraft.Hint(Action);
            Out.Add({BindAction+I,FArenaBindings::Label(Action),Value,88.f+640*(I/BindingRows),
                181.f+41*(I%BindingRows),620.f,36.f,false});
        }
        Out.Add({SaveBindings,TEXT("Apply"),TEXT("Save changes"),88,650,406,47,false});
        Out.Add({ResetBindings,TEXT("Defaults"),TEXT("Reset draft"),515,650,406,47,false});
        Out.Add({Back,TEXT("Discard"),TEXT("ESC"),942,650,406,47,false});
        break;}
    case 11:{
        constexpr int32 ColRows=FArenaGraphicsSettings::LeftColumnCount;
        for(int32 I=0;I<FArenaGraphicsSettings::OptionCount;++I){
            const int32 Col=I/ColRows;
            const int32 Row=I%ColRows;
            Out.Add({GraphicsOpt+I,FArenaGraphicsSettings::OptionName(I),H->GraphicsDraft.OptionValue(I),
                88.f+640.f*Col,196.f+40.f*Row,620.f,34.f,true});
        }
        const bool Dirty=H->GraphicsDraft!=H->Graphics;
        Out.Add({ApplyGraphicsPage,TEXT("APPLY"),Dirty?TEXT("Save & apply"):TEXT("Up to date"),88,652,300,45,false});
        Out.Add({AutoGraphics,TEXT("Auto-detect"),TEXT("Hardware"),404,652,300,45,false});
        Out.Add({ResetGraphics,TEXT("Defaults"),TEXT("High preset"),720,652,300,45,false});
        Out.Add({Back,TEXT("Back"),TEXT("ESC"),1036,652,312,45,false});
        break;}
    case 7:{
        const TCHAR* Teams[]={TEXT("Auto balance"),TEXT("Red"),TEXT("Blue")};
        const auto& D=H->ProfileDraft;
        Add(Look,TEXT("Rook outfit"),ArenaIdentity::KitName(D.Outfit),true);
        Add(TurnKit,TEXT("Rotate"),FString::Printf(TEXT("%03d degrees"),D.Angle),true);
        Add(KitView,TEXT("Camera"),D.CloseUp?TEXT("Portrait"):TEXT("Full length"),true);
        Add(KitTeam,TEXT("Preview kit"),D.PreviewSide<0?TEXT("Neutral"):Teams[D.PreviewSide+1],true);
        Add(Preference,TEXT("Preferred team"),Teams[D.TeamPreference+1],true);
        Add(Alias,TEXT("Paste name"),D.Display);
        Add(ApplyKit,TEXT("Apply profile"),TEXT("SAVE"));
        Add(DefaultKit,TEXT("Restore defaults"));
        Add(Back,TEXT("Cancel"),TEXT("ESC")); break;}
    case 6:{
        if(!B || !CanManageMods(H)){
            Add(Back,TEXT("Back"),TEXT("ESC")); break;
        }
        if(B->Busy){
            Add(Back,TEXT("Cancel download"),TEXT("ESC"));
            break;
        }
        if(!B->PendingId.IsEmpty()){
            if(!B->ReviewReady){
                Add(ReviewPage,B->Recovering?TEXT("Review recovery"):TEXT("Review changes"),TEXT("ENTER"));
                Add(Back,TEXT("Cancel"),TEXT("ESC"));
                break;
            }
            const int Count=ReviewPages(*B);
            Add(ReviewPage,TEXT("Review details"),FString::Printf(TEXT("%d / %d"),B->Page+1,Count),true);
            if(B->Recovering){
                if(B->Page==Count-1 && !B->Details.IsEmpty() && B->Reviewable.Contains(B->PendingId))
                    Add(Install,TEXT("Approve recovery"),TEXT("SAVE"));
            }else if(B->CanConfirm()) Add(Install,B->RollingBack?TEXT("Restore version"):B->Updating?TEXT("Upgrade"):TEXT("Install"),B->PendingId);
            Add(Back,TEXT("Cancel"),TEXT("ESC"));
            break;
        }
        if(B->BrowsingFiles){
            if(const auto* File=B->SelectedFile()){
                Add(PickFile,TEXT("Recipe file"),FString::Printf(TEXT("%d / %d"),B->FileIndex+1,B->RecipeFiles.Num()),true);
                Add(ReadFile,TEXT("Review file"),File->Id);
            }
            Add(OpenFiles,TEXT("Rescan folders"));
            Add(Back,TEXT("Back to Mods"),TEXT("ESC"));
            break;
        }
        const FString Inactive=InactiveId(H);
        const FString Current=Community(H);
        if(!Inactive.IsEmpty()){
            Add(Pick,TEXT("Browse inactive"),FString::Printf(TEXT("%d / %d"),
                H->ModIndex-BundledCount-B->Installed.Num()+1,B->Inactive.Num()),true);
            if(B->Reviewable.Contains(Inactive)) Add(RecoverMod,TEXT("Review recovery"),TEXT("ENTER"));
        }else if(H->ModIndex<BundledCount || !Current.IsEmpty()){
            Add(PlayPick,TEXT("PLAY NOW"),H->ModIndex<BundledCount?FString(Names[FirstMod+H->ModIndex]):Current,true);
            Add(Enable,TEXT("Customize match"),TEXT("SETUP"));
            if(PreviewMode(H,G)==8){
                Add(PlaySunlock,TEXT("Play Two Forts"),TEXT("SUNLOCK"));
                Add(PlayCableworks,TEXT("Play Twin Forts"),TEXT("CABLEWORKS"));
            }
        }else{
            Add(Pick,TEXT("Browse"),TEXT("Unavailable"),true);
        }
        Add(Disable,TEXT("Restore base game"));
        Add(Import,TEXT("Paste link or JSON"),TEXT("CTRL + V"));
        if(!Current.IsEmpty()){
            Add(Remove,TEXT("Remove local profile"),Current);
            if(B->Previous.Contains(Current)) Add(RestoreMod,TEXT("Review rollback"),TEXT("v")+B->Previous[Current]);
        }
        if(Inactive.IsEmpty() && B->Inactive.Num()) Add(ShowInactive,TEXT("Inactive profiles"),FString::FromInt(B->Inactive.Num()));
        if(B->GitHubSources.Contains(Current)) Add(CheckGitHub,TEXT("Check for updates"),TEXT("GITHUB"));
        Add(OpenFiles,TEXT("Examples and local files"));
        Add(Back,TEXT("Back"),TEXT("ESC")); break;}
    }
    return Out;
}

static int32 HitRow(const TArray<FOption>& Options,float U,float V,int32& Dir)
{
    for(int32 I=0;I<Options.Num();++I){
        const auto& R=Options[I];
        if(U>=R.X && U<R.X+R.W && V>=R.Y && V<R.Y+R.H){
            if(R.Id==PlayPick) Dir=U<R.X+BrowseWidth?-1:U>=R.X+R.W-BrowseWidth?1:0;
            else if(R.Adjust){
                const bool Compact=R.W<240.f;
                const bool Small=R.W<300.f;
                const float Pad=Compact?12.f:19.f;
                const float ValW=Compact?R.W*.20f:R.W*(Small?.16f:.44f);
                const float ValRight=R.X+R.W-Pad;
                const float ValLeft=ValRight-ValW;
                const float ValMid=(ValLeft+ValRight)*.5f;
                Dir=U<ValMid?-1:1;
            }else Dir=1;
            return I;
        }
    }
    return INDEX_NONE;
}
}

#if WITH_EDITOR
namespace ArenaHUDProof
{
// Opt-in overlay on the lobby journey. Only a disposable profile can be
// modified, and the second launch must load the saved setting on its own.
void Observe(AArenaRunner& H,const AArenaState& State,bool Tab,int32 Width,int32 Height)
{
    using namespace ArenaFront;
    if(!State.bFromLobby || H.bFrontTravel || H.GetNetMode()!=NM_Standalone ||
       !FParse::Param(FCommandLine::Get(),TEXT("LobbyProof"))) return;
    static const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/HUDContrast"));
    static const FString Output=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    static const bool Isolated=FPaths::IsUnderDirectory(Output,Root) &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::GeneratedConfigDir()),Output);
    if(!Isolated || FScreenshotRequest::IsScreenshotRequested()) return;
    static TSet<FString> Seen;
    auto Shot=[&](const FString& Phase){
        if(Seen.Contains(Phase)) return;
        Seen.Add(Phase);
        UE_LOG(LogTemp,Display,TEXT("HUD_RENDER phase=%s high=%d size=%dx%d"),*Phase,H.bContrast,Width,Height);
        FScreenshotRequest::RequestScreenshot(Output/(Phase+TEXT(".png")),false,false);
    };
    if(State.bLobbyOpen){
        if(!H.bFrontFocus) return;
        if(FParse::Param(FCommandLine::Get(),TEXT("HUDContrastSet")) && !Seen.Contains(TEXT("Lobby"))){
            if(!Seen.Contains(TEXT("Standard"))){Shot(TEXT("Standard"));return;}
            if(!Seen.Contains(TEXT("Settings"))){
                H.OpenFrontPage(1);
                H.FrontRow=Rows(&H).IndexOfByPredicate([](const FOption& R){return R.Id==Setting+7;});
                H.FrontAction(H.FrontRow,1);
                Shot(TEXT("Settings"));
                return;
            }
            H.OpenFrontPage(0);
        }
        if(H.FrontPage==0) Shot(Seen.Contains(TEXT("Results"))?TEXT("Returned"):TEXT("Lobby"));
        if(H.FrontPage==6) Shot(TEXT("Mods"));
    }else if(State.Winner>=0) Shot(TEXT("Results"));
    else if(Tab) Shot(TEXT("Standings"));
    else if(State.Warmup>0) Shot(Seen.Contains(TEXT("Results"))?TEXT("Rematch"):TEXT("Countdown"));
    else if(State.Elapsed>.1f && H.Health>0) Shot(TEXT("Live"));
}
}

namespace ArenaProfileProof
{
bool Click(AArenaRunner& Player,float U,float V)
{
    int32 Direction=1;
    const int32 Row=ArenaFront::HitRow(ArenaFront::Rows(&Player),U,V,Direction);
    if(Row==INDEX_NONE) return false;
    Player.FrontRow=Row;
    Player.FrontAction(Row,Direction);
    return true;
}
}
#endif

void AArenaRunner::OpenFrontPage(int Page)
{
    if(Page==6 && !ArenaFront::CanManageMods(this)) return;
    FrontPage=Page; FrontRow=0; FrontNotice.Reset();
    bTypingFrontText=false;
    AwaitBinding=FKey();
    if(Page==10) BindDraft=Bindings;
    if(Page==11){
        Graphics.SyncFromGameUserSettings();
        if(PlayerFov>=85.f && PlayerFov<=120.f && Graphics.FovDeg==0) Graphics.FovDeg=FMath::RoundToInt(PlayerFov);
        GraphicsDraft=Graphics;
    }
    if(Page==7) ProfileDraft.Load();
    auto EnsureBrowser=[this](){
        if(!ModBrowser){
            if(auto* GI=GetGameInstance()){
                if(auto* Settings=GI->GetSubsystem<UArenaSettingsSubsystem>()){
                    ModBrowser=Settings->EnsureModBrowser();
                }
            }
            if(!ModBrowser) ModBrowser=MakeShared<FModBrowser>();
        }
    };
    if(Page==0 && ArenaFront::CanManageMods(this)){
        EnsureBrowser();
        if(ModBrowser && !ModBrowser->Busy && ModBrowser->PendingId.IsEmpty())
            ModBrowser->Refresh();
    }
    if(Page==9 && GetNetMode()==NM_ListenServer){
        EnsureBrowser();
        ModBrowser->Refresh();
    }
    if(Page==6){
        EnsureBrowser();
        ModBrowser->Refresh();
        ModIndex=ChoiceMode>=ArenaFront::FirstMod?ChoiceMode-ArenaFront::FirstMod:0;
        if(auto* G=GetGameInstance<UArenaInstance>();G && !G->LobbyProfile.IsEmpty()){
            const int I=ModBrowser->Installed.IndexOfByKey(G->LobbyProfile);
            const int Inactive=ModBrowser->Inactive.IndexOfByKey(G->LobbyProfile);
            if(Inactive!=INDEX_NONE){
                ModIndex=ArenaFront::BundledCount+ModBrowser->Installed.Num()+Inactive;
                G->LobbyProfile.Reset();
                ChoiceCommunity.Reset();
            }else if(I!=INDEX_NONE) ModIndex=ArenaFront::BundledCount+I;
        }
    }
}

void AArenaRunner::CommitFrontTextDraft(const FString& InText)
{
    FrontTextDraft=InText.TrimStartAndEnd().Left(160);
    bTypingFrontText=false;
    if(FrontPage==5){
        FString& Lan=ArenaFront::PendingLANRef(this);
        bool& Ext=ArenaFront::PendingExternalRef(this);
        if(!ArenaFront::ParseAddress(FrontTextDraft,Lan,&Ext))
            FrontNotice=TEXT("Invalid address. Try 192.168.1.20:7777, arena.example.com:7777 or [::1]:7777.");
        else{
            FrontNotice=Ext?
                FString::Printf(TEXT("External server ready: %s. Join only trusted hosts."),*Lan):
                FString::Printf(TEXT("Server address ready: %s."),*Lan);
        }
    }else if(FrontPage==6 && ModBrowser && !FrontTextDraft.IsEmpty()){
        ModBrowser->Fetch(FrontTextDraft);
        FrontNotice=TEXT("Checking community ruleset URL...");
    }
}

void AArenaRunner::CancelFrontTextDraft()
{
    bTypingFrontText=false;
    FrontNotice=TEXT("Typing cancelled.");
}

void AArenaRunner::SetFrontFocus(bool Show)
{
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC) return;
    bFrontFocus=Show;
    StopJumping(); JumpQueue=0;
    if(auto* ArenaPC=Cast<AArenaPlayerController>(PC)){
        ArenaPC->ApplyUiInputMode(Show);
    }else{
        PC->bShowMouseCursor=Show;
        if(Show) PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        else PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
    }
    if(Show){
        float X,Y;
        if(PC->GetMousePosition(X,Y)) MenuMouse=FVector2D(X,Y);
    }
}

void AArenaRunner::FrontAction(int Row,int Direction)
{
    using namespace ArenaFront;
    const auto Options=Rows(this);
    if(!Options.IsValidIndex(Row) || bFrontTravel) return;
    // PlayPick combines a normal button (direction zero) with two browse arrows.
    const int A=Options[Row].Id==PlayPick && Direction!=0?Pick:Options[Row].Id;
    if(RoomCheck.IsValid() && A!=Leave) return;
    auto* G=GetGameInstance<UArenaInstance>();
    if(!G) return;
    FrontNotice.Reset();
    // A selected profile can change on disk while setup is still open.
    // Check again before the launch shortcuts, without disturbing live rooms.
    if((A==Start || A==Host || A==Free) && CanManageMods(this) && !G->LobbyProfile.IsEmpty() &&
       FModBrowser::NetworkPin(G->LobbyProfile).IsEmpty()){
        G->LobbyProfile.Reset();
        ChoiceCommunity.Reset();
        FrontNotice=TEXT("Rules no longer available. Open Mods to review them or start again with base rules.");
        return;
    }
    auto SetMode=[&](int M,bool KeepProfile=false){
        ChoiceMode=M; ChoiceRules=ChoiceBits=GoalChoice=0;
        ChoiceMap=MapForMode(M,ChoiceMap);
        if(!KeepProfile){ G->LobbyProfile.Reset(); ChoiceCommunity.Reset(); }
    };
    switch(A){
    case Start: LaunchMatch(false); break;
    case Mode:
        if(!G->LobbyProfile.IsEmpty()) SetMode((ChoiceMode+Direction+FirstMod)%FirstMod,true);
        else SetMode((ChoiceMode+Direction+int32(UE_ARRAY_COUNT(Names)))%int32(UE_ARRAY_COUNT(Names)),false);
        break;
    case RoomMode:
        if(GetNetMode()==NM_ListenServer && ChoiceMode<3){
            ChoiceMode=(ChoiceMode+Direction+3)%3;
            if(ChoiceMode==2 && ChoiceMap<3) ChoiceMap=3;
            else if(ChoiceMode!=2 && ChoiceMap>=3) ChoiceMap=0;
        }
        break;
    case CancelRoom: RestoreLobbySettings(); FrontRow=0; break;
    case RoomProfile:{
        if(GetNetMode()!=NM_ListenServer || !ModBrowser || ChoiceMode>=3) break;
        const auto& NamesList=ModBrowser->Installed;
        const int Count=NamesList.Num()+2;
        const int Current=ChoiceCommunity.IsEmpty()?ChoiceRules:NamesList.IndexOfByKey(ChoiceCommunity)+2;
        const int Next=(Current+Direction+Count)%Count;
        ChoiceRules=Next==1?1:0;
        ChoiceCommunity=Next>=2?NamesList[Next-2]:FString();
        break;
    }
    case SaltSeries: bSaltSeries=!bSaltSeries; break;
    case SaltDefusal:
        SaltMapChoice=(SaltMapChoice+Direction+6)%6;
        bSaltDefusal=(SaltMapChoice>=1 && SaltMapChoice<=4);
        break;
    case RelayCrew: bRelayCrew=!bRelayCrew; break;
    case SoloBots: G->SoloRivals=(G->SoloRivals+5+Direction)%5; break;
    case RoomBots: ChoiceBots=(ChoiceBots+5+Direction)%5; break;
    case EndMatch: OpenFrontPage(8); break;
    case VoteYes: case VoteNo:{
        const auto* S=GetWorld()->GetGameState<AArenaState>();
        if(!S || S->Warmup>0){ FrontNotice=TEXT("Wait for the match to start."); break; }
        const auto& Vote=S->ReturnVote;
        if(!Vote.Active() && S->GetServerWorldTimeSeconds()<Vote.Deadline){
            FrontNotice=TEXT("Wait a few seconds before requesting another vote."); break;
        }
        if(Vote.Active() || (A==VoteYes && GetNetMode()==NM_Client))
            ServerReturnVote(Vote.Serial,!Vote.Active(),A==VoteYes);
        break;
    }
    case Reopen: ReopenHostedRoom(); break;
    case ApplyRoom:
        if(PendingRoomChanges()) ApplyRoomChanges();
        else FrontNotice=TEXT("The current settings are already active.");
        break;
    case Arena: case RoomMap:
        if(ChoiceMode==8){
            static constexpr int32 FortMaps[]={3,4,12,13,14,15};
            int32 Idx=0;
            for(int32 K=0;K<6;++K) if(FortMaps[K]==ChoiceMap){ Idx=K; break; }
            ChoiceMap=FortMaps[(Idx+6+(Direction<0?-1:1))%6];
        }else if(ChoiceMode==2 || ChoiceMode==10 || ChoiceMode==13){
            static constexpr int32 CtfMaps[]={3,4,8,10};
            int32 Idx=0;
            for(int32 K=0;K<4;++K) if(CtfMaps[K]==ChoiceMap){ Idx=K; break; }
            ChoiceMap=CtfMaps[(Idx+4+(Direction<0?-1:1))%4];
        }else{
            static constexpr int32 StandardMaps[]={0,1,2,5,6,7,9,11};
            int32 Idx=0;
            for(int32 K=0;K<8;++K) if(StandardMaps[K]==ChoiceMap){ Idx=K; break; }
            ChoiceMap=StandardMaps[(Idx+8+(Direction<0?-1:1))%8];
        }
        break;
    case Profile: ChoiceRules=G->LobbyProfile.IsEmpty()?1-ChoiceRules:0; G->LobbyProfile.Reset(); break;
    case Score:{
        const int Count=(ChoiceMode==4 || ChoiceMode==5)?28:UE_ARRAY_COUNT(Goals);
        GoalChoice=(GoalChoice+Direction+Count)%Count;
        break;
    }
    case Clock: TimeChoice=(TimeChoice+Direction+6)%6; break;
    case Switches: OpenFrontPage(FrontPage==4?9:2); break;
    case Mods: OpenFrontPage(6); break;
    case BrowseAssets:{
        auto* OwnerPC=Cast<AArenaPlayerController>(GetController());
        if(!OwnerPC || !OwnerPC->OpenAssetBrowser())
            FrontNotice=TEXT("Asset browser requires the local Play menu and a rendered viewport.");
        return;}
    case Host: LaunchMatch(true); break;
    case Join: OpenFrontPage(5); break;
    case Free: LaunchMatch(false,true); break;
    case Lab:
        RememberLobbySettings(); bFrontTravel=true;
        UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,TEXT("game=/Script/ModArena.GoreLab?Front=Match"));break;
    case Identity: OpenFrontPage(7); break;
    case Alias:{
        FString Proposed;
        FPlatformApplicationMisc::ClipboardPaste(Proposed);
        FrontNotice=ProfileDraft.SetDisplay(Proposed.TrimStartAndEnd())?TEXT("Apply profile to save your name."):TEXT("Use 1 to 20 letters, numbers, spaces, underscores or dashes.");
        break;}
    case Preference: ProfileDraft.TeamPreference=(ProfileDraft.TeamPreference+4+Direction%3)%3-1; break;
    case Look: ProfileDraft.Outfit=(ProfileDraft.Outfit+ArenaIdentity::KitCount+Direction%ArenaIdentity::KitCount)%ArenaIdentity::KitCount; break;
    case KitTeam: ProfileDraft.PreviewSide=(ProfileDraft.PreviewSide+4+Direction%3)%3-1; break;
    case KitView: ProfileDraft.CloseUp=!ProfileDraft.CloseUp; break;
    case TurnKit: ProfileDraft.Angle=(ProfileDraft.Angle+360+15*(Direction%24))%360; break;
    case ApplyKit:
        if(ProfileDraft.Apply()){
            OpenFrontPage(1);
            FrontNotice=TEXT("Profile saved for your next match.");
        }else FrontNotice=TEXT("Check the profile name and outfit.");
        break;
    case DefaultKit:
        ProfileDraft=ArenaIdentity::FProfile();
        FrontNotice=TEXT("Default profile selected. Apply to save or cancel to keep your profile.");
        break;
    case Settings: OpenFrontPage(1); break;
    case Controls: OpenFrontPage(10); break;
    case GraphicsPage: OpenFrontPage(11); break;
    case AutoGraphics:
        GraphicsDraft.AutoDetect();
        FrontNotice=TEXT("Auto-detected hardware defaults. Choose APPLY to activate.");
        break;
    case ResetGraphics:
        GraphicsDraft.ResetDefaults();
        FrontNotice=TEXT("Defaults restored in this draft. Choose APPLY to activate.");
        break;
    case ApplyGraphicsPage:
        Graphics=GraphicsDraft;
        if(Graphics.FovDeg>=85 && Graphics.FovDeg<=120){
            PlayerFov=float(Graphics.FovDeg);
            if(Eyes) Eyes->SetFieldOfView(PlayerFov);
        }else{
            PlayerFov=0.f;
        }
        if(auto* GI=GetGameInstance()){
            if(auto* Settings=GI->GetSubsystem<UArenaSettingsSubsystem>()){
                Settings->SaveGraphics(Graphics,GetWorld());
            }else{ Graphics.SaveToDisk(); Graphics.ApplyToEngine(GetWorld(),true); }
        }else{ Graphics.SaveToDisk(); Graphics.ApplyToEngine(GetWorld(),true); }
        SaveSettings();
        FrontNotice=Graphics.PathTracing>0
            ? TEXT("Display & Graphics applied (Path Tracing active — high GPU load).")
            : TEXT("Display & Graphics settings applied and saved.");
        break;
    case ResetBindings:
        BindDraft=FArenaBindings();
        FrontNotice=TEXT("Defaults restored in this draft. Choose Apply to keep them.");
        break;
    case Quit: SelectMenu(15); break;
    case SaveBindings:
        Bindings=BindDraft;
        if(auto* GI=GetGameInstance()){
            if(auto* Settings=GI->GetSubsystem<UArenaSettingsSubsystem>()){
                Settings->SaveBindings(Bindings);
            }else Bindings.Save();
        }else Bindings.Save();
        if(auto* ArenaPC=Cast<AArenaPlayerController>(GetController())) ArenaPC->SyncEnhancedBindings(Bindings);
        [[fallthrough]];
    case Back:
        if(FrontPage==10){
            OpenFrontPage(1);
            FrontRow=Rows(this).IndexOfByPredicate([](const FOption& O){return O.Id==Controls;});
            if(A==SaveBindings) FrontNotice=TEXT("Controls saved on this PC.");
            break;
        }
        if(FrontPage==11){
            OpenFrontPage(1);
            FrontRow=Rows(this).IndexOfByPredicate([](const FOption& O){return O.Id==GraphicsPage;});
            break;
        }
        if(FrontPage==6 && ModBrowser){
            if(!ModBrowser->PendingId.IsEmpty()){ModBrowser->Cancel();FrontRow=0;break;}
            if(ModBrowser->Busy){ModBrowser->Cancel();FrontRow=0;break;}
            if(ModBrowser->BrowsingFiles){
                ModBrowser->Cancel(); ModBrowser->BrowsingFiles=false; FrontRow=0; break;
            }
            ModBrowser.Reset();
        }
        if(FrontPage==9) OpenFrontPage(4);
        else if(FrontPage==3 || FrontPage==8){ bMenu=false; SetFrontFocus(false); }
        else OpenFrontPage(FrontPage==7?1:bMenu?3:0);
        break;
    case Leave: ReturnToLobby(); break;
    case Ready:
        if(PendingRoomChanges()) FrontNotice=TEXT("Apply or discard your changes before starting.");
        else ServerLobbyAction();
        break;
    case Port: LocalAction(1,Direction); break;
    case TypeAddress:
        bTypingFrontText=!bTypingFrontText;
        if(bTypingFrontText){
            FrontTextDraft=PendingLANRef(this);
            FrontNotice=TEXT("Type IPv4, IPv6, Tailscale or hostname (e.g. 192.168.1.20:7777), then press ENTER.");
        }
        break;
    case Paste:{
        FString Content; FPlatformApplicationMisc::ClipboardPaste(Content);
        FString& Lan=PendingLANRef(this);
        bool& Ext=PendingExternalRef(this);
        if(!ParseAddress(Content,Lan,&Ext))
            FrontNotice=TEXT("Copy a host IP or DNS name and optional port, e.g. 192.168.1.20:7777 or arena.example.com:7777.");
        else{
            FrontNotice=Ext?
                FString::Printf(TEXT("External server ready: %s. Join only trusted hosts."),*Lan):
                FString::Printf(TEXT("Server address ready: %s."),*Lan);
            FrontRow=Row+1;
        }
        break;}
    case Container: case Address:{
        const FString Endpoint=A==Container?FString(TEXT("127.0.0.1:7777")):PendingLANRef(this);
        if(Endpoint.IsEmpty()) break;
        RememberLobbySettings();
        FrontNotice=TEXT("Connecting to ")+Endpoint+TEXT("...");
        if(auto* PC=Cast<APlayerController>(GetController())) PC->ClientTravel(Endpoint,TRAVEL_Absolute);
        break;}
    case Connect:
        RememberLobbySettings(); LocalAction(3,1); FrontNotice=TEXT("Connecting to local server..."); break;
    case Pick:{
        const int Count=BundledCount+ModBrowser->Installed.Num()+ModBrowser->Inactive.Num();
        ModIndex=(ModIndex+Direction+Count)%Count;
        ModBrowser->Message.Reset();
        break;}
    case OpenFiles: ModBrowser->BrowseFiles();FrontRow=0;break;
    case PickFile:{
        auto& B=*ModBrowser;
        if(B.RecipeFiles.Num()) B.FileIndex=(B.FileIndex+Direction+B.RecipeFiles.Num())%B.RecipeFiles.Num();
        B.Message.Reset();
        B.InspectFile();
        break;}
    case ReadFile: ModBrowser->ReviewFile(); FrontRow=0;break;
    case CheckGitHub: ModBrowser->CheckUpdate(Community(this)); FrontRow=0;break;
    case ShowInactive:
        ModIndex=BundledCount+ModBrowser->Installed.Num();
        ModBrowser->Message.Reset();
        FrontRow=0; break;
    case RecoverMod:{
        const FString Id=InactiveId(this);
        if(!Id.IsEmpty() && ModBrowser->Reviewable.Contains(Id)) ModBrowser->ReviewInactive(Id);
        FrontRow=0; break;}
    case PlaySunlock: case PlayCableworks: case PlayPick: case Enable:{
        const FString Id=Community(this);
        if(ModIndex>=BundledCount && (Id.IsEmpty() || FModBrowser::NetworkPin(Id).IsEmpty())){
            OpenFrontPage(6);
            const int I=ModBrowser->Inactive.IndexOfByKey(Id);
            if(I!=INDEX_NONE) ModIndex=BundledCount+ModBrowser->Installed.Num()+I;
            ModBrowser->Message=TEXT("The profile changed. Check its current status.");
            break;
        }
        const int SelectedMode=PreviewMode(this,G);
        if(SelectedMode!=ChoiceMode || Id!=G->LobbyProfile) SetMode(SelectedMode);
        G->LobbyProfile=ChoiceCommunity=Id;
        OpenFrontPage(0);
        if(A==PlaySunlock || A==PlayCableworks) ChoiceMap=A==PlaySunlock?3:4;
        if(A!=Enable) LaunchMatch(false);
        break;}
    case Disable: SetMode(0); OpenFrontPage(0); break;
    case Import:{
        FString Link; FPlatformApplicationMisc::ClipboardPaste(Link);
        ModBrowser->Fetch(Link.TrimStartAndEnd()); break;}
    case ReviewPage:{
        if(!ModBrowser->ReviewReady){ModBrowser->ReviewReady=true;FrontRow=0;break;}
        const int Count=ReviewPages(*ModBrowser);
        const int Next=ModBrowser->Page+Direction;
        ModBrowser->Page=(ModBrowser->Recovering || ModBrowser->ReadAllPages)?FMath::Clamp(Next,0,Count-1):(Next+Count)%Count; break;}
    case RestoreMod:
        ModBrowser->ReviewPrevious(Community(this)); FrontRow=0; break;
    case Install:{
        const FString Id=ModBrowser->PendingId;
        ModBrowser->Install();
        const int Selected=ModBrowser->Installed.IndexOfByKey(Id);
        const int Inactive=ModBrowser->Inactive.IndexOfByKey(Id);
        if(!ModBrowser->PendingId.IsEmpty()) FrontNotice=ModBrowser->Message;
        else if(Inactive!=INDEX_NONE) ModIndex=BundledCount+ModBrowser->Installed.Num()+Inactive;
        else ModIndex=Selected==INDEX_NONE?0:BundledCount+Selected;
        FrontRow=0; break;}
    case Remove:{
        const FString Id=Community(this);
        ModBrowser->Remove(Id);
        if(Id==G->LobbyProfile && !ModBrowser->Installed.Contains(Id)) G->LobbyProfile.Reset();
        ModIndex=FrontRow=0; break;}
    default:
        if(A>=GraphicsOpt && A<GraphicsOpt+FArenaGraphicsSettings::OptionCount){
            GraphicsDraft.CycleOption(A-GraphicsOpt,Direction);
            const int32 OptIdx=A-GraphicsOpt;
            if(OptIdx==10 && !FArenaGraphicsSettings::SupportsHardwareRayTracing())
                FrontNotice=TEXT("Hardware Ray Tracing requires a DX12 ray-tracing capable GPU.");
            else if(OptIdx==11 && !FArenaGraphicsSettings::SupportsPathTracing())
                FrontNotice=TEXT("Path Tracing requires DX12 Hardware Ray Tracing support.");
        }
        else if(A>=BindAction && A<BindAction+BindingCount) AwaitBinding=FArenaBindings::Actions()[A-BindAction];
        else if(A>=Setting) SelectMenu(A-Setting,Direction);
        else if(A==Bit+3 && ChoiceMode==6 && SaltMapChoice==2) bCisternPenetration=!bCisternPenetration;
        else if(A>=Bit && A<Bit+5) ChoiceBits^=1<<(A-Bit);
        break;
    }
    if(GetNetMode()==NM_Standalone && !bMenu && bFrontFocus) RememberLobbySettings();
}

bool AArenaRunner::FrontInput(APlayerController* PC,AArenaState* S)
{
    using namespace ArenaFront;
    if(const auto* OwnerPC=Cast<AArenaPlayerController>(PC); OwnerPC && OwnerPC->IsAssetBrowserOpen()) return true;
    if(ConversionInput(PC,S)) return true;
    if(bFrontTravel) return true;
    if(S->Winner>=0 && !S->bLobbyOpen){
        bMenu=false; return ResultsInput(PC,S);
    }
    // Let the chat editor consume Escape and letters before match shortcuts.
    if(bTypingChat && !S->bLobbyOpen && !bMenu) return false;
    auto Key=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    const bool Esc=Key(EKeys::Escape) || Key(EKeys::F10);
    if(FrontPage==10 && AwaitBinding.IsValid() && bFrontFocus && (S->bLobbyOpen || bMenu)){
        if(Esc){AwaitBinding=FKey(); FrontNotice.Reset(); return true;}
        static const TArray<FKey> Candidates=FArenaBindings::Choices();
        for(const FKey& K:Candidates) if(Key(K)){
            if(BindDraft.Assign(AwaitBinding,K,FrontNotice)) AwaitBinding=FKey();
            return true;
        }
        if(Key(EKeys::AnyKey)) FrontNotice=TEXT("Reserved key. Try a letter, number or mouse button.");
        return true;
    }
    if(bTypingFrontText && bFrontFocus && (S->bLobbyOpen || bMenu)){
        if(Cast<AArenaPlayerController>(PC) && !GUsingNullRHI && FSlateApplication::IsInitialized())
            return true;
        return HandleTypingInput(this,PC);
    }
    if(S->ReturnVote.Active() && (Key(EKeys::Y) || Key(EKeys::N))){
        ServerReturnVote(S->ReturnVote.Serial,false,!Key(EKeys::N));
        return true;
    }
    if(!S->bLobbyOpen && !bMenu){
        if(bFrontFocus || bResultsFocus){bResultsFocus=false; SetFrontFocus(false);}
        if(Esc){
            if(DismissConversionOverlay(PC)) return true;
            bMenu=true; OpenFrontPage(3); SetFrontFocus(true); return true;
        }
        if(S->Warmup>0) return true;
        // Live Relay uses R to reload. Match the gameplay shortcut in
        // ArenaRunner and leave the separate results-screen action intact.
        if(Key(EKeys::R) && S->Playlist!="SALTRUN" && !IsA<ARelayRunner>() &&
           GetNetMode()==NM_Standalone && !S->FreeRun){
            Rematch();
            return true;
        }
        return false;
    }
    if(!bFrontFocus){
        OpenFrontPage(GetNetMode()==NM_Standalone?0:4);
        RestoreLobbySettings(); SetFrontFocus(true);
        return true;
    }
    const auto Options=Rows(this);
    const int N=Options.Num();
    if(!N) return true;
    auto Trigger=[&](int Id){ FrontAction(Options.IndexOfByPredicate([=](const FOption& O){return O.Id==Id;}),1); };
    if(Esc){Trigger(FrontPage==4?Leave:Back); return true;}
    if(FrontPage==4 && Key(EKeys::G)){Trigger(Switches);return true;}
    if(FrontPage==0){
        if(Key(EKeys::M)){Trigger(Mods);return true;}
        if(Key(EKeys::G)){Trigger(Switches);return true;}
        if(Key(EKeys::H)){Trigger(Host);return true;}
        if(Key(EKeys::J)){Trigger(Join);return true;}
        if(Key(EKeys::F2)){Trigger(Lab);return true;}
        if(Key(EKeys::F8)){Trigger(BrowseAssets);return true;}
    }
    if(FrontPage==1 && Key(EKeys::V)){ OpenFrontPage(11); return true; }
    if((FrontPage==6 || FrontPage==5 || FrontPage==7) && (PC->IsInputKeyDown(EKeys::LeftControl)||PC->IsInputKeyDown(EKeys::RightControl)) && Key(EKeys::V)){
        Trigger(FrontPage==5?Paste:FrontPage==7?Alias:Import); return true;
    }
    FrontRow=FMath::Clamp(FrontRow,0,N-1);
    int W,H; float X,Y;
    PC->GetViewportSize(W,H);
    const float Scale=FMath::Min(W/1440.f,H/810.f);
    bool Click=false; int Dir=1;
    if(Scale>0 && PC->GetMousePosition(X,Y)){
        const FVector2D Here(X,Y);
        const bool PressL=Key(EKeys::LeftMouseButton);
        const bool PressR=Key(EKeys::RightMouseButton);
        const bool Press=PressL || PressR;
        if(Press || Here!=MenuMouse){
            const float U=(X-W*.5f)/Scale+720, V=(Y-H*.5f)/Scale+405;
            if(PressL && HandleNavClick(this,S,U,V)) return true;
            const int32 Hit=HitRow(Options,U,V,Dir);
            if(Hit!=INDEX_NONE){
                FrontRow=Hit;
                if(PressL) Click=true;
                else if(PressR && Options[Hit].Adjust){ Dir=-1; Click=true; }
            }
        }
        MenuMouse=Here;
    }
    if(Click){ FrontAction(FrontRow,Dir); return true; }
    const bool MoveDown=Key(EKeys::Down) || Key(EKeys::S) || Key(EKeys::Gamepad_DPad_Down) || Key(EKeys::MouseScrollDown);
    const bool MoveUp=Key(EKeys::Up) || Key(EKeys::W) || Key(EKeys::Gamepad_DPad_Up) || Key(EKeys::MouseScrollUp);
    const bool MoveLeft=Key(EKeys::Left) || Key(EKeys::A) || Key(EKeys::Gamepad_DPad_Left);
    const bool MoveRight=Key(EKeys::Right) || Key(EKeys::D) || Key(EKeys::Gamepad_DPad_Right);
    FrontRow=(FrontRow+N+int(MoveDown)-int(MoveUp))%N;
    if(FrontPage==10 && (MoveLeft || MoveRight)){
        if(FrontRow<BindingCount) FrontRow=FrontRow%BindingRows+(MoveRight?BindingRows:0);
        else FrontRow=BindingCount+(FrontRow-BindingCount+(MoveRight?1:2))%3;
        return true;
    }
    if(FrontPage==11 && Key(EKeys::Tab)){
        constexpr int32 Half=FArenaGraphicsSettings::LeftColumnCount;
        constexpr int32 TotalOpts=FArenaGraphicsSettings::OptionCount;
        if(FrontRow<TotalOpts) FrontRow=(FrontRow%Half)+(FrontRow<Half?Half:0);
        else FrontRow=TotalOpts+((FrontRow-TotalOpts+1)%4);
        return true;
    }
    if(FrontPage==11 && FrontRow>=FArenaGraphicsSettings::OptionCount && (MoveLeft || MoveRight)){
        constexpr int32 TotalOpts=FArenaGraphicsSettings::OptionCount;
        FrontRow=TotalOpts+(FrontRow-TotalOpts+(MoveRight?1:3))%4;
        return true;
    }
    if(Key(EKeys::Enter) || Key(EKeys::SpaceBar)) FrontAction(FrontRow,Options[FrontRow].Id==PlayPick?0:1);
    else if((Options[FrontRow].Adjust || Options[FrontRow].Id==PlayPick) && (MoveLeft || MoveRight))
        FrontAction(FrontRow,MoveLeft?-1:1);
    else if(MoveLeft || MoveRight){
        const int32 Step=MoveRight?1:-1;
        const auto& Cur=Options[FrontRow];
        const float CurMidX=Cur.X+Cur.W*.5f, CurMidY=Cur.Y+Cur.H*.5f;
        int32 Best=INDEX_NONE; float BestScore=FLT_MAX;
        for(int32 I=0;I<N;++I){
            if(I==FrontRow) continue;
            const auto& Cand=Options[I];
            const float CandMidX=Cand.X+Cand.W*.5f, CandMidY=Cand.Y+Cand.H*.5f;
            const float DX=(CandMidX-CurMidX)*Step;
            const float DY=FMath::Abs(CandMidY-CurMidY);
            if(DX<=2.f || DY>FMath::Max(Cur.H,Cand.H)*1.25f) continue;
            const float Score=DY*4.f+DX;
            if(Score<BestScore){ BestScore=Score; Best=I; }
        }
        if(Best==INDEX_NONE){
            // Wrap horizontally across items in the same visual row band.
            float ExtremeX=CurMidX;
            for(int32 I=0;I<N;++I){
                if(I==FrontRow) continue;
                const auto& Cand=Options[I];
                const float CandMidX=Cand.X+Cand.W*.5f, CandMidY=Cand.Y+Cand.H*.5f;
                if(FMath::Abs(CandMidY-CurMidY)>FMath::Max(Cur.H,Cand.H)*1.25f) continue;
                if(MoveRight?CandMidX<ExtremeX:CandMidX>ExtremeX){ ExtremeX=CandMidX; Best=I; }
            }
        }
        if(Best!=INDEX_NONE) FrontRow=Best;
    }
    return true;
}

void AArenaHUD::DrawLobby(AArenaRunner* H,const AArenaState* S)
{
    using namespace ArenaFront;
    const float K=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float OX=(Canvas->SizeX-K*1440)*.5f, OY=(Canvas->SizeY-K*810)*.5f;
    const bool High=H->bContrast;
    const FLinearColor Ink=High?FLinearColor::Black:FLinearColor(.005f,.011f,.017f);
    const FLinearColor Mint=High?FLinearColor::Yellow:FLinearColor(.18f,.95f,.72f);
    const FLinearColor White=High?FLinearColor::White:FLinearColor(.94f,.97f,.99f);
    const FLinearColor Muted=High?FLinearColor(.81f,.89f,1):FLinearColor(.51f,.64f,.69f);
    const FLinearColor Gold(1,.63f,.23f),Tile(.021f,.042f,.056f,.96f);
    auto Box=[&](float X,float Y,float W,float Height,FLinearColor Color){
        if(High) Color.A=1;
        DrawRect(Color,OX+X*K,OY+Y*K,W*K,Height*K);
    };
    auto Text=[&](FString T,float X,float Y,float Height,float Width,FLinearColor Color,bool Right=false){
        if(T.IsEmpty()) return;
        auto* Font=FArenaUIStyle::CanvasFont(); float W=0,V=0;
        GetTextSize(T,W,V,Font,1);
        const float Size=FMath::Min(Height/FMath::Max(1.f,V),Width/FMath::Max(1.f,W));
        DrawText(T,Color,OX+(X-(Right?W*Size:0))*K,OY+(Y-V*Size*.5f)*K,Font,K*Size);
    };
    DrawRect(FLinearColor(.001f,.005f,.009f,.68f),0,0,Canvas->SizeX,Canvas->SizeY);
    const bool WidePage=H->FrontPage==10 || H->FrontPage==11;
    Box(48,32,WidePage?1340:700,739,FLinearColor(.004f,.009f,.017f,.94f));
    if(ShowTopNav(H,S)){
        Box(48,32,1340,46,FLinearColor(.007f,.015f,.024f,.98f));
        Box(48,76,1340,2,FLinearColor(.09f,.18f,.25f,.85f));
    }
    if(High && !WidePage) Box(748,677,610,85,Ink);
    for(int I=0;I<3;++I) Box(88+13*I,57-4*I,8,15+4*I,Mint);
    Text(TEXT("MODARENA"),143,55,25,210,White);
    if(ShowTopNav(H,S)){
        const TCHAR* TabNames[]={TEXT("PLAY"),TEXT("MOD MANAGER"),TEXT("MULTIPLAYER"),TEXT("IMPACT LAB"),TEXT("SETTINGS")};
        const int32 TabPages[]={0,6,5,-1,1};
        const float TabX[]={364.f,460.f,608.f,752.f,878.f};
        const float TabW[]={88.f,140.f,136.f,118.f,104.f};
        auto CenterText=[&](const FString& Label,float LeftX,float Width,float MidY,float Height,FLinearColor Color){
            auto* Font=FArenaUIStyle::CanvasFont(); float TW=0,TV=0;
            GetTextSize(Label,TW,TV,Font,1);
            const float Size=FMath::Min(Height/FMath::Max(1.f,TV),(Width-14.f)/FMath::Max(1.f,TW));
            DrawText(Label,Color,OX+(LeftX+(Width-TW*Size)*.5f)*K,OY+(MidY-TV*Size*.5f)*K,Font,K*Size);
        };
        for(int32 I=0;I<5;++I){
            const bool Current=(TabPages[I]==H->FrontPage) || (TabPages[I]==0 && H->FrontPage==2) || (TabPages[I]==1 && (H->FrontPage==7 || H->FrontPage==10 || H->FrontPage==11));
            Box(TabX[I],38.f,TabW[I],34.f,Current?Mint:FLinearColor(.018f,.035f,.049f,.95f));
            CenterText(TabNames[I],TabX[I],TabW[I],55.f,15.f,Current?Ink:White);
        }
        const auto* GI=H->GetGameInstance<UArenaInstance>();
        const bool ModOn=HasActiveMod(H,GI);
        const FString Badge=ActiveModBadge(H,GI);
        Box(992.f,38.f,ModOn?282.f:396.f,34.f,ModOn?FLinearColor(.16f,.09f,.02f,.95f):FLinearColor(.014f,.03f,.042f,.95f));
        Text(Badge,1004.f,55.f,15.f,ModOn?258.f:372.f,ModOn?Gold:Mint);
        if(ModOn){
            Box(1278.f,38.f,110.f,34.f,FLinearColor(.42f,.10f,.07f,.98f));
            CenterText(TEXT("RESET BASE"),1278.f,110.f,55.f,14.f,White);
        }
    }else{
        if(bShowHUD) Text(ArenaBuildLabel::Full(),704,55,23,314,Mint,true);
    }
    const TCHAR* Titles[]={TEXT("Play"),TEXT("Settings"),TEXT("Gameplay switches"),TEXT("Match menu"),
        TEXT("Waiting room"),TEXT("Multiplayer / Join"),TEXT("Manage mods"),TEXT("Player profile"),TEXT("Reopen the room?"),TEXT("Next match switches"),TEXT("Controls"),TEXT("Display & Graphics")};
    const bool ShowVersion=bShowHUD && ShowTopNav(H,S);
    Text(H->bFrontTravel?TEXT("Loading..."):Titles[H->FrontPage],86,129,50,ShowVersion?352:608,White);
    if(ShowVersion) Text(ArenaBuildLabel::Full(),700,129,24,246,Mint,true);
    if(H->bFrontTravel) return;
    const auto Options=Rows(H);
    for(int I=0;I<Options.Num();++I){
        const FOption& R=Options[I];
        const bool Selected=I==H->FrontRow;
        const float Mid=R.Y+.5f*R.H;
        if(R.Id==PlayPick){
            const float X=R.X+BrowseWidth,W=R.W-2*BrowseWidth;
            Box(R.X,R.Y,BrowseWidth-3,R.H,Tile);
            Box(R.X+R.W-BrowseWidth+3,R.Y,BrowseWidth-3,R.H,Tile);
            Text(TEXT("<"),R.X+19,Mid,29,32,Mint);
            Text(TEXT(">"),R.X+R.W-19,Mid,29,32,Mint,true);
            Box(X,R.Y,W,R.H,Selected?Mint:Tile);
            Text(R.Name,X+16,Mid,23,143,Selected?Ink:Mint);
            Text(R.Value,X+171,Mid,22,W-272,Selected?Ink:White);
            Text(TEXT("ENTER"),X+W-16,Mid,16,73,Selected?Ink:Muted,true);
            continue;
        }
        Box(R.X,R.Y,R.W,R.H,Selected?Mint:Tile);
        if(!Selected && I==0) Box(R.X,R.Y,4,R.H,Mint);
        const bool Compact=R.W<240;
        const bool Small=R.W<300;
        const float Pad=Compact?12.f:19.f;
        const float NameH=Compact?17.f:Small?21.f:23.f;
        const float ValH=Compact?14.f:Small?16.f:20.f;
        const float NameW=Compact?(R.Value.IsEmpty()?R.W*.86f:R.W*.68f):R.W*(Small?.73f:.48f);
        const float ValW=Compact?R.W*.20f:R.W*(Small?.16f:.44f);
        Text(R.Name,R.X+Pad,Mid,NameH,NameW,Selected?Ink:White);
        if(R.Adjust){
            const float ValRight=R.X+R.W-Pad;
            const float ValLeft=ValRight-ValW;
            const float ArrowW=FMath::Min(24.f,ValW*.18f);
            Text(TEXT("<"),ValLeft,Mid,ValH,ArrowW,Selected?Ink:Mint);
            Text(TEXT(">"),ValRight,Mid,ValH,ArrowW,Selected?Ink:Mint,true);
            const float InnerW=FMath::Max(16.f,ValW-2.f*ArrowW-8.f);
            auto* Font=FArenaUIStyle::CanvasFont(); float VW=0,VH=0;
            GetTextSize(R.Value,VW,VH,Font,1);
            const float VSize=FMath::Min(ValH/FMath::Max(1.f,VH),InnerW/FMath::Max(1.f,VW));
            DrawText(R.Value,Selected?Ink:Muted,OX+(ValLeft+ArrowW+4.f+(InnerW-VW*VSize)*.5f)*K,OY+(Mid-VH*VSize*.5f)*K,Font,K*VSize);
        }else{
            Text(R.Value,R.X+R.W-Pad,Mid,ValH,ValW,Selected?Ink:Muted,true);
        }
    }
    if(H->FrontPage==10){
        const bool Waiting=H->AwaitBinding.IsValid();
        Text(Waiting?TEXT("ESC    CANCEL INPUT"):TEXT("KEYBOARD   /   MOUSE"),1348,73,17,480,Waiting?Gold:Mint,true);
        Text(Waiting?TEXT("Press a key or mouse button"):TEXT("Select an action to change its binding"),1348,129,24,608,White,true);
        Text(H->FrontNotice.IsEmpty()?TEXT("Shared keys swap actions. Changes take effect when you apply."):H->FrontNotice,
            88,734,19,862,H->FrontNotice.IsEmpty()?Muted:Gold);
        Text(Waiting?TEXT("ESC    Cancel"):TEXT("Arrows    Navigate      Enter    Select"),1348,734,18,371,Mint,true);
        return;
    }
    if(H->FrontPage==11){
        // Sub-column headers and live GPU + RT/PT hardware readiness badge
        const bool bPT=H->GraphicsDraft.PathTracing>0;
        const bool bRT=H->GraphicsDraft.RayTracing>0;
        const bool Dirty=H->GraphicsDraft!=H->Graphics;
        Text(FArenaGraphicsSettings::HardwareStatusSummary(),1348,118,16,640,FArenaGraphicsSettings::SupportsHardwareRayTracing()?Mint:Gold,true);
        Text(Dirty?TEXT("UNSAVED CHANGES   /   CLICK APPLY"):TEXT("ALL GRAPHICS SETTINGS ACTIVE"),1348,144,15,440,Dirty?Gold:Muted,true);
        Text(TEXT("DISPLAY  &  CAMERA"),88,176,16,300,Mint);
        Text(TEXT("RAY TRACING, PATH TRACING  &  QUALITY"),728,176,16,460,bPT?Gold:bRT?Mint:White);
        // Live contextual description bar for the highlighted setting
        FString Desc=TEXT("Adjust resolution, fullscreen mode, Lumen scalability, Hardware Ray Tracing, and Path Tracing.");
        if(Options.IsValidIndex(H->FrontRow) && Options[H->FrontRow].Id>=GraphicsOpt &&
           Options[H->FrontRow].Id<GraphicsOpt+FArenaGraphicsSettings::OptionCount){
            Desc=FArenaGraphicsSettings::OptionDescription(Options[H->FrontRow].Id-GraphicsOpt);
        }
        Box(88,602,1260,36,Tile);
        Box(88,602,4,36,bPT?Gold:Mint);
        Text(Desc,104,620,16,1228,White);
        Text(H->FrontNotice.IsEmpty()
            ?(bPT?FString(TEXT("Path Tracing overrides Lumen lighting — best on high-end RT GPUs.")):FString(TEXT("LEFT / RIGHT  Adjust      TAB  Switch column      ENTER  Apply")))
            :H->FrontNotice,
            88,732,17,890,H->FrontNotice.IsEmpty()?(bPT?Gold:Muted):Gold);
        Text(TEXT("ESC    Back to Settings"),1348,732,17,320,Mint,true);
        return;
    }
    if(H->FrontPage==7){
        const auto& D=H->ProfileDraft;
        const auto Hue=D.PreviewSide==0?FLinearColor(1,.37f,.23f):D.PreviewSide==1?FLinearColor(.31f,.74f,1):Mint;
        Box(784,32,566,739,FLinearColor(.006f,.012f,.021f,.96f));
        Box(784,32,566,4,Hue);
        const FString Heading=FString(ArenaIdentity::KitName(D.Outfit)).ToUpper();
        Text(Heading,814,76,31,277,White);
        Text(D.PreviewSide==0?TEXT("RED   /   A"):D.PreviewSide==1?TEXT("BLUE   /   B"):TEXT("NEUTRAL"),
            1318,76,17,180,Hue,true);
        if(auto* Picture=ArenaPortrait::Get(this,D.Outfit,D.PreviewSide,D.Angle,D.CloseUp))
            DrawTexture(Picture,OX+875*K,OY+110*K,384*K,576*K,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        else Text(TEXT("Preview unavailable"),906,387,23,355,Muted);
        for(int I=0;I<ArenaIdentity::KitCount;++I)
            Box(951+I*60,699,52,4,I==D.Outfit?Hue:Tile);
        Text(D.CloseUp?TEXT("PORTRAIT"):TEXT("FULL LENGTH"),814,736,15,170,Muted);
        Text(FString::Printf(TEXT("ROOK    /    %02d OF %02d"),D.Outfit+1,ArenaIdentity::KitCount),1318,736,15,233,White,true);
        Text(H->FrontNotice.IsEmpty()?FString(TEXT("CTRL + V   Paste name       The host balances teams.")):H->FrontNotice,
            88,678,17,620,H->FrontNotice.IsEmpty()?Muted:Gold);
        Box(88,710,620,1,Muted);
        Text(TEXT("UP / DOWN   Navigate        LEFT / RIGHT   Adjust        ENTER   Select"),88,738,16,615,White);
        return;
    }
    if(H->FrontPage==6 && H->ModBrowser && CanManageMods(H)){
        const auto& B=*H->ModBrowser;
        const FString Inactive=InactiveId(H);
        // Keep full status text in the unused lower half of the action panel.
        // Fixed review lines have their own paged panel on the right.
        auto Status=[&](FString T){
            for(int I=0;I<5 && !T.IsEmpty();++I){
                int N=FMath::Min(T.Len(),FMath::Max(48,FMath::DivideAndRoundUp(T.Len(),5-I)));
                if(N<T.Len() && T[N-1]>=0xd800 && T[N-1]<=0xdbff) --N;
                Text(T.Left(N),88,535+I*30,19,620,Gold);
                T.RightChopInline(N);
            }
        };
        if(!B.PendingId.IsEmpty()){
            Box(784,32,566,739,FLinearColor(.004f,.011f,.017f,.97f));
            Box(784,32,566,4,Mint);
            Text(B.Recovering?TEXT("RECOVERY  /  RULES"):B.RollingBack?TEXT("RESTORE  /  RULES"):
                B.Updating?TEXT("UPGRADE  /  RULES"):TEXT("INSTALL  /  RULES"),810,77,17,510,Mint);
            Text(B.PendingId,810,126,39,513,White);
            for(int I=0;I<16;++I){
                const int Index=16*B.Page+I;
                if(!B.Details.IsValidIndex(Index)) continue;
                const auto* Icon=B.ArtReview.Find(Index);
                const float Line=182+I*32;
                Text(B.Details[Index],810,Line,19,Icon?468:514,White);
                if(Icon){
                    for(int Y=0;Y<8;++Y) for(int X=0;X<8;++X){
                        if(Icon->Pixel(X,Y)) Box(1296+X*3,Line-12+Y*3,3,3,High?Mint:Icon->Tint);
                    }
                }
            }
            if(B.Recovering){
                Text(TEXT("The current files stay in place until you approve."),88,390,20,620,White);
                Text(TEXT("Review every page before confirming the repair."),88,426,19,620,Muted);
                Text(TEXT("Select the repaired profile separately to play."),88,462,19,620,Muted);
            }
            Status(H->FrontNotice);
            Text(B.ArtReview.IsEmpty()?TEXT("Rules and built-in items. No executable code."):
                TEXT("HUD icons and stock actions. No executable code."),810,724,18,514,Mint);
            Text(B.ReviewReady?TEXT("LEFT / RIGHT   Review pages       ESC   Cancel"):TEXT("ENTER   Review changes       ESC   Cancel"),
                88,734,17,619,Muted);
            return;
        }
        if(B.BrowsingFiles && !B.Busy){
            Box(784,116,566,580,FLinearColor(.004f,.011f,.017f,.97f));
            Box(784,116,566,4,Mint);
            const auto* File=B.SelectedFile();
            Text(!File?TEXT("LOCAL RECIPES"):File->Example?TEXT("INCLUDED EXAMPLE"):TEXT("LOCAL INBOX"),810,161,18,510,Mint);
            Text(File?File->Id:FString(TEXT("No files found")),810,223,41,510,White);
            if(File){
                Text(B.FileByline,810,270,22,510,White);
                Text(B.FileFeature,810,316,20,510,B.FileByline.IsEmpty()?Gold:Muted);
                const FString Version=B.Versions.FindRef(File->Id);
                Text(Version.IsEmpty()?TEXT("NOT INSTALLED"):TEXT("INSTALLED   /   ")+Version,1323,161,16,239,Muted,true);
                for(int I=0;I<B.FileIcons.Num();++I){
                    const auto& Icon=B.FileIcons[I];
                    const float X0=810+I*57;
                    Box(X0,362,48,48,Tile);
                    for(int V=0;V<8;++V) for(int U=0;U<8;++U) if(Icon.Pixel(U,V))
                        Box(X0+8+U*4,370+V*4,4,4,High?Mint:Icon.Tint);
                }
                Text(File->Name,810,450,18,510,Muted);
            }
            Box(810,488,510,1,Muted);
            Text(TEXT("Save ID.json under Saved/ModInbox."),810,533,21,510,White);
            Text(TEXT("Use the profile ID as the file name."),810,566,20,510,Muted);
            Text(TEXT("Rescan for new files. UTF-8, up to 64 KiB."),810,599,20,510,Muted);
            Text(TEXT("No file is installed until you confirm."),810,642,19,510,Mint);
            Status(B.Message);
            Text(TEXT("LEFT / RIGHT   Browse       ENTER   Select       ESC   Back"),88,734,17,619,Muted);
            return;
        }
        if(!Inactive.IsEmpty() && !B.Busy){
            const bool Repair=B.Reviewable.Contains(Inactive);
            const FString Reason=B.InactiveReasons.FindRef(Inactive);
            const FLinearColor Alert=High?Mint:Gold;
            Box(784,181,566,425,FLinearColor(.004f,.011f,.017f,.97f));
            Box(784,181,566,4,Alert);
            Text(TEXT("INACTIVE  /  RULES"),810,218,17,514,Alert);
            Text(Inactive,810,269,39,514,White);
            Text(Reason.IsEmpty()?FString(TEXT("The saved profile could not be verified.")):Reason,810,323,21,514,Alert);
            Box(810,361,514,1,Muted);
            Text(Repair?TEXT("Review available"):TEXT("Review unavailable"),810,404,25,514,White);
            Text(Repair?TEXT("Check the saved receipt and proposed rules."):TEXT("Check the local files or restore a trusted copy."),810,451,19,514,Muted);
            Text(TEXT("This profile cannot be played or removed here."),810,487,19,514,Muted);
            Text(TEXT("Your base game remains available."),810,560,19,514,Mint);
            Status(B.Message);
            Text(TEXT("UP / DOWN    Navigate         LEFT / RIGHT    Browse         ENTER    Select"),88,738,18,822,Muted);
            Text(TEXT("ESC    BACK"),1347,738,18,300,Mint,true);
            return;
        }
    }
    const bool Active=!S->bLobbyOpen || H->FrontPage==4;
    const bool Circuit=Active && S->GameModeClass && S->GameModeClass->GetName()=="CircuitMode";
    const bool Fortress=Active && S->GameModeClass && S->GameModeClass->GetName()=="RelayMode";
    const auto* Session=H->GetGameInstance<UArenaInstance>();
    const bool Preview=H->FrontPage==6 && !Options.IsEmpty() && Options[0].Id==PlayPick;
    const int ModeIndex=Preview?PreviewMode(H,Session):Circuit?9:Fortress?8:
        Active && S->Playlist=="SALTRUN"?6:H->ChoiceMode;
    const bool HasRecipe=Session && !Session->LobbyProfile.IsEmpty() && H->ChoiceMode<FirstMod;
    const bool SameSelection=Preview && ModeIndex==H->ChoiceMode &&
        (HasRecipe?Session->LobbyProfile==Community(H):ModeIndex>=FirstMod);
    const int Hover=Preview && Options.IsValidIndex(H->FrontRow)?Options[H->FrontRow].Id:INDEX_NONE;
    const int MapIndex=Hover==PlaySunlock?3:Hover==PlayCableworks?4:
        Preview && !SameSelection?MapForMode(ModeIndex,H->ChoiceMap):H->ChoiceMap;
    if(!(H->FrontPage==0 && S->bLobbyOpen && H->GetNetMode()==NM_Standalone)){
        Box(784,181,566,H->FrontPage==6 && Preview?130.f:241.f,FLinearColor(.004f,.011f,.017f,.90f));
        Box(784,181,566,4,Mint);
    }
    const bool Custom=Preview && H->ModIndex>=BundledCount;
    const FString ModeLabel=Custom?Community(H):Active && !Preview && ModeIndex<FirstMod?S->Playlist:FString(Names[ModeIndex]);
    FString Detail=Custom?FString(TEXT("Select this profile to use it in the base game.")):FString(Info[ModeIndex]);
    if(Preview && ModeIndex==8) Detail=MapIndex==4?TEXT("Twin Forts   /   Capture on the upper deck."):TEXT("Two Forts   /   Capture at your flag stand.");
    if(!Custom && ModeIndex==6 && H->bSaltSeries) Detail=TEXT("First to 3. At 2-2, play to 4.");
    if(!Custom && ModeIndex==6 && H->bSaltDefusal) Detail+=TEXT("   /   Bomb Defusal.");
    if(Custom && H->ModBrowser) Detail=TEXT("Version ")+H->ModBrowser->Versions.FindRef(Community(H))+TEXT("   /   ")+Names[ModeIndex];
    if(H->FrontPage==0 && HasRecipe) Detail=TEXT("Rules   /   ")+Session->LobbyProfile;
    if(H->FrontPage==4){
        const FString Unit=S->Playlist=="CTF"?TEXT("captures"):S->Rules.Title=="SURGE"?TEXT("points"):TEXT("frags");
        const FString Time=S->TimeLimit?FString::Printf(TEXT("%d:%02d"),S->TimeLimit/60,S->TimeLimit%60):TEXT("Untimed");
        Detail=S->FreezeGame()?FString::Printf(TEXT("First to %d team points. Thaw in 3s. No clock."),S->Rules.Goal):
            S->Playlist=="SALTRUN"?(S->Rules.Goal>=3?TEXT("First to 3. At 2-2, play to 4."):TEXT("First to 2 rounds. Buy for 20s, then play for 80s.")):
            FString::Printf(TEXT("%s    /    %d %s    /    %s"),*S->Rules.Title,S->Rules.Goal,*Unit,*Time);
    }
    const FString Location=Active?S->Layout:ModeIndex==6?FString(TEXT("Saltworks")):ModeIndex==7?FString(TEXT("Conduit")):
        ModeIndex==8 && MapIndex<3?FString(TEXT("Sunlock")):FString(Layouts[FMath::Clamp(MapIndex,0,int32(UE_ARRAY_COUNT(Layouts))-1)]);
    if(H->FrontPage==4){
        if(H->GetNetMode()==NM_ListenServer){
            const FString Invite=ArenaLanDiscovery::LocalInviteAddress(H->LocalPort);
            Box(784,112,566,56,Tile);
            Box(784,112,4,56,Mint);
            Text(TEXT("LAN INVITE  /  CLICK TO COPY"),806,129,14,310,Mint);
            Text(Invite,806,152,20,380,White);
            Box(1214,122,120,34,Mint);
            Text(TEXT("COPY IP"),1242,139,15,92,Ink);
        }
        TArray<ArenaRoomLayout::FSeat,TInlineAllocator<8>> Seats;
        for(const auto& P:S->PlayerArray){
            const auto* C=Cast<AArenaPlayer>(P.Get());
            if(!C || C->IsOnlyASpectator() || C->IsInactive()) continue;
            Seats.Add({C->GetPlayerName().Left(24),S->TeamGame()?C->Team:-1,C->bRoomHost,C->bLobbyReady,C==H->Scorecard()});
        }
        const bool AllowBots=!S->TeamGame() || S->Playlist=="CTF" || S->Playlist=="TDM";
        ArenaRoomLayout::Draw(*Canvas,{White,Mint,Muted,Tile},Seats,AllowBots?S->BotSlots:-1,S->Rules.Switches,
            ModeLabel,Detail,Location.ToUpper(),Box,Text);
    }else if(H->FrontPage==1){
        Text(TEXT("RETICLE PREVIEW"),810,218,17,280,Mint);
        Text(H->bContrastReticle?TEXT("High contrast"):TEXT("Standard"),1324,218,20,225,White,true);
        for(int I=0;I<2;++I){
            const float Center=935+I*264;
            Box(Center-125,246,250,122,I?FLinearColor(.91f,.91f,.89f):FLinearColor(.012f,.018f,.024f));
            ArenaReticle::Draw(*this,OX+Center*K,OY+307*K,K*2,High,H->bContrastReticle,0,false,0,H->ReticleStyle,H->ReticleColor);
        }
        Text(TEXT("Dark background"),810,391,18,251,Muted);
        Text(TEXT("Light background"),1074,391,18,251,Muted);
        // Display & Graphics summary & quick-open card below hints (Y=592..684)
        Box(784,592,566,92,Tile);
        Box(784,592,566,3,Mint);
        Text(TEXT("DISPLAY  &  GRAPHICS"),806,614,16,280,Mint);
        Text(TEXT("OPEN   (V)"),1330,614,15,150,Mint,true);
        Text(FString::Printf(TEXT("%dx%d  /  %s  /  %s"),
            H->Graphics.ResX,H->Graphics.ResY,*FArenaGraphicsSettings::WindowModeLabel(H->Graphics.WindowMode),
            *FArenaGraphicsSettings::QualityLabel(H->Graphics.OverallQuality)),
            806,642,18,522,White);
        Text(FString::Printf(TEXT("Ray Tracing: %s    /    Path Tracing: %s"),
            *FArenaGraphicsSettings::RayTracingLabel(H->Graphics.RayTracing),
            *FArenaGraphicsSettings::PathTracingLabel(H->Graphics.PathTracing)),
            806,668,15,522,Muted);
    }else if(H->FrontPage==0 && S->bLobbyOpen && H->GetNetMode()==NM_Standalone){
        // Unified Play right column: compact mode banner + clickable Game Modes & Loaded Mods list + quick actions below.
        const bool IsMod=ModeIndex>=FirstMod || HasRecipe;
        Box(784.f,98.f,604.f,98.f,FLinearColor(.004f,.011f,.017f,.94f));
        Box(784.f,98.f,604.f,4.f,IsMod?Gold:Mint);
        Text(HasRecipe?TEXT("COMMUNITY MOD"):ModeIndex>=FirstMod?TEXT("LOADED MOD"):TEXT("BASE MODE"),
            806.f,118.f,15.f,240.f,IsMod?Gold:Mint);
        Text(Location.ToUpper(),1368.f,118.f,15.f,220.f,Mint,true);
        const FString BannerTitle=HasRecipe?(Session->LobbyProfile+TEXT("  /  ")+FString(Names[ModeIndex])):ModeLabel;
        Text(BannerTitle,804.f,149.f,32.f,560.f,White);
        Text(Detail,806.f,179.f,17.f,560.f,Muted);

        const int32 Total=UnifiedModeCount(H);
        const int32 VisibleMax=FMath::Min(Total,15);
        const int32 StartIdx=ComputePlayModeWindowStart(H,Session,Total,VisibleMax);
        const int32 ActiveIdx=ActiveUnifiedModeIndex(H,Session);
        Text(TEXT("GAME MODES  &  LOADED MODS"),786.f,216.f,15.f,320.f,White);
        if(Total>VisibleMax){
            Text(FString::Printf(TEXT("%d-%d OF %d"),StartIdx+1,StartIdx+VisibleMax,Total),1304.f,216.f,14.f,160.f,Muted,true);
            Box(1314.f,205.f,34.f,22.f,Tile);
            Text(TEXT("<"),1325.f,216.f,15.f,16.f,StartIdx>0?Mint:Muted);
            Box(1354.f,205.f,34.f,22.f,Tile);
            Text(TEXT(">"),1366.f,216.f,15.f,16.f,StartIdx+VisibleMax<Total?Mint:Muted);
        }else{
            Text(FString::Printf(TEXT("%d AVAILABLE"),Total),1386.f,216.f,14.f,180.f,Muted,true);
        }
        const int32 AllModes=UE_ARRAY_COUNT(Names);
        const float ListTop=228.f, ListPitch=VisibleMax>11?23.f:30.f, RowH=ListPitch-2.f;
        for(int32 Row=0;Row<VisibleMax;++Row){
            const int32 Idx=StartIdx+Row;
            const float RY=ListTop+Row*ListPitch;
            const bool IsSelected=(Idx==ActiveIdx);
            const bool IsBuiltIn=(Idx<AllModes);
            const bool IsModItem=(Idx>=FirstMod);
            const FString ItemName=IsBuiltIn?FString(Names[Idx]):H->ModBrowser->Installed[Idx-AllModes];
            const FString Tag=IsBuiltIn?FString(ModeTags[Idx]):FString(TEXT("COMMUNITY MOD"));
            const FLinearColor Accent=IsModItem?Gold:Mint;
            const FLinearColor SelectedBg=IsModItem?FLinearColor(.19f,.12f,.03f,.98f):FLinearColor(.05f,.21f,.18f,.98f);
            Box(784.f,RY,508.f,RowH,IsSelected?SelectedBg:Tile);
            if(IsSelected) Box(784.f,RY,4.f,RowH,Accent);
            Text(ItemName,798.f,RY+RowH*.5f,VisibleMax>11?14.5f:17.f,210.f,IsSelected?Accent:White);
            Text(Tag,1274.f,RY+RowH*.5f,11.5f,242.f,IsSelected?White:Muted,true);
            Box(1296.f,RY,92.f,RowH,IsSelected?Accent:FLinearColor(.026f,.062f,.084f,.96f));
            {
                auto* Font=FArenaUIStyle::CanvasFont(); float PW=0,PV=0;
                GetTextSize(TEXT("PLAY"),PW,PV,Font,1);
                const float PSize=FMath::Min((VisibleMax>11?12.f:13.5f)/FMath::Max(1.f,PV),74.f/FMath::Max(1.f,PW));
                DrawText(TEXT("PLAY"),IsSelected?Ink:White,OX+(1296.f+(92.f-PW*PSize)*.5f)*K,OY+(RY+RowH*.5f-PV*PSize*.5f)*K,Font,K*PSize);
            }
        }
        Text(TEXT("MULTIPLAYER  &  TOOLS"),786.f,571.f,14.f,260.f,Muted);
        // Quick Bot Difficulty & Solo Opponents chips below the 6 tool buttons (Y=672..702)
        const auto* HostMode=GetWorld()?GetWorld()->GetAuthGameMode<AArenaMode>():nullptr;
        const bool bHardBots=(HostMode && HostMode->PracticeDifficultyLabel()==TEXT("Hard")) || (Session && Session->HardPractice);
        const FString BotLevel=bHardBots?FString(TEXT("HARD")):FString(TEXT("NORMAL"));
        Box(784.f,672.f,298.f,30.f,Tile);
        Box(784.f,672.f,3.f,30.f,bHardBots?Gold:Mint);
        Text(TEXT("BOT DIFFICULTY"),798.f,687.f,13.5f,148.f,Muted);
        Text(FString::Printf(TEXT("<  %s  >"),*BotLevel),1070.f,687.f,14.5f,120.f,bHardBots?Gold:Mint,true);

        Box(1090.f,672.f,298.f,30.f,Tile);
        Box(1090.f,672.f,3.f,30.f,H->ChoiceMode==0?Mint:Muted);
        Text(TEXT("BOTS"),1104.f,687.f,13.5f,84.f,Muted);
        if(H->ChoiceMode==0 && Session){
            const FString BotsNum=Session->SoloRivals==0?FString(TEXT("0  OFF")):Session->SoloRivals==1?FString(TEXT("1  DUEL")):FString::Printf(TEXT("%d  BOTS"),Session->SoloRivals);
            Text(TEXT("<"),1206.f,687.f,15.f,18.f,Mint);
            Text(TEXT(">"),1376.f,687.f,15.f,18.f,Mint,true);
            auto* Font=FArenaUIStyle::CanvasFont(); float BW=0,BH=0;
            GetTextSize(BotsNum,BW,BH,Font,1);
            const float BSize=FMath::Min(14.5f/FMath::Max(1.f,BH),132.f/FMath::Max(1.f,BW));
            DrawText(BotsNum,White,OX+(1224.f+(134.f-BW*BSize)*.5f)*K,OY+(687.f-BH*BSize*.5f)*K,Font,K*BSize);
        }else{
            Text(TEXT("MODE AUTO"),1376.f,687.f,14.5f,176.f,Muted,true);
        }
    }else{
        const float CardHeight=H->FrontPage==6 && Preview?130.f:241.f;
        Box(784,181,566,CardHeight,FLinearColor(.004f,.011f,.017f,.94f));
        Box(784,181,566,4,ModeIndex>=FirstMod || HasRecipe?Gold:Mint);
        if(H->FrontPage==6 && Preview){
            Text(Custom?TEXT("COMMUNITY PROFILE"):TEXT("BUNDLED CONVERSION"),810,204,15,280,Mint);
            Text(SameSelection?TEXT("ACTIVE IN LOBBY"):TEXT("ALSO AVAILABLE IN PLAY"),1323,204,14,220,SameSelection?Gold:Muted,true);
            Text(ModeLabel,808,242,34,340,White);
            Text(Location.ToUpper(),1323,242,18,170,Mint,true);
            Text(Detail,810,283,18,514,Muted);
        }else{
            Text(Active?TEXT("CURRENT MATCH"):ModeIndex>=FirstMod || HasRecipe?TEXT("MOD ACTIVE"):TEXT("BASE GAME"),810,218,17,320,ModeIndex>=FirstMod || HasRecipe?Gold:Mint);
            Text(ModeLabel,808,269,43,516,White);
            Text(Detail,810,317,21,514,Muted);
            Text(Location.ToUpper(),810,378,23,298,White);
            Text(H->FrontPage==9?TEXT("PENDING"):Active?TEXT("LIVE"):
                ModeIndex==0 && Session && !Session->SoloRivals?TEXT("SOLO"):TEXT("SOLO + BOTS"),1323,378,16,195,Mint,true);
        }
    }
    auto Line=[&](FString T,int N,FLinearColor Color){
        Box(784,436+N*38,566,36,Tile); Text(T,805,454+N*38,19,521,Color);
    };
    if(H->FrontPage==9){
        Line(TEXT("Back returns to the waiting room."),0,White);
        Line(TEXT("Apply checks that everyone has matching rules."),1,Muted);
    }else if(H->FrontPage==8){
        Line(TEXT("Everyone returns to the waiting room."),0,White);
        Line(TEXT("Current scores will be cleared."),1,Gold);
        Line(TEXT("Guests will need to ready up again."),2,Muted);
    }else if(H->FrontPage==6){
        if(H->ModBrowser && Preview){
            const int32 Total=BundledCount+H->ModBrowser->Installed.Num();
            const int32 VisibleMax=FMath::Min(Total,12);
            const int32 StartIdx=FMath::Clamp(H->ModIndex-VisibleMax+1,0,FMath::Max(0,Total-VisibleMax));
            const float CardTop=316.f, CardPitch=VisibleMax>10?30.f:36.f, CardH=CardPitch-3.f;
            for(int32 Row=0;Row<VisibleMax;++Row){
                const int32 Idx=StartIdx+Row;
                const float CY=CardTop+Row*CardPitch;
                const bool IsSelected=Idx==H->ModIndex;
                const bool IsBundled=Idx<BundledCount;
                const FString ItemName=IsBundled?FString(Names[FirstMod+Idx]):H->ModBrowser->Installed[Idx-BundledCount];
                const FString Tag=IsBundled?FString(ModTags[Idx]):FString(TEXT("COMMUNITY MOD"));
                const bool IsLoaded=IsBundled?(H->ChoiceMode==FirstMod+Idx):(HasRecipe && Session->LobbyProfile==ItemName);
                Box(784.f,CY,468.f,CardH,IsSelected?FLinearColor(.07f,.26f,.22f,.98f):Tile);
                if(IsSelected) Box(784.f,CY,4.f,CardH,Mint);
                else if(IsLoaded) Box(784.f,CY,4.f,CardH,Gold);
                Text(ItemName,798.f,CY+CardH*.5f,VisibleMax>10?15.5f:18.f,180.f,IsSelected?Mint:White);
                Text(IsLoaded?TEXT("LOADED"):Tag,1236.f,CY+CardH*.5f,12.5f,236.f,IsLoaded?Gold:Muted,true);
                Box(1256.f,CY,94.f,CardH,IsSelected?Mint:FLinearColor(.03f,.08f,.11f,.96f));
                Text(TEXT("PLAY"),1282.f,CY+CardH*.5f,14.f,56.f,IsSelected?Ink:White);
            }
            if(!H->ModBrowser->Message.IsEmpty()){
                Text(H->ModBrowser->Message.Left(64),786.f,690.f,17.f,560.f,Gold);
            }
        }else{
            const FString Current=HasRecipe?Session->LobbyProfile:
                H->ChoiceMode>=FirstMod?FString(Names[H->ChoiceMode]):FString(TEXT("Base game"));
            Line(TEXT("Active in setup   /   ")+Current,0,Mint);
            Line(TEXT("Review the profile before installing it."),1,White);
            Line(TEXT("Add mods from local files, public GitHub links or JSON."),2,Muted);
            if(H->ModBrowser){
                FString T=H->ModBrowser->Message;
                for(int I=0;I<3 && !T.IsEmpty();++I){Line(T.Left(53),3+I,Gold); T.RightChopInline(FMath::Min(53,T.Len()));}
            }
        }
    }else if(H->FrontPage==5){
        Line(TEXT("Docker    /    Two players, ready up together."),0,White);
        Line(TEXT("Type an IP/hostname directly, or press Ctrl+V to paste."),1,Muted);
        Line(PendingExternalRef(H)?TEXT("External host staged. Verify the operator before joining."):TEXT("Confirm the address and UDP port before joining."),2,PendingExternalRef(H)?Gold:Muted);
        if(GetWorld()) ArenaLanDiscovery::PollRooms(GetWorld()->GetTimeSeconds(),DiscoveredLanRooms);
        Text(H->SupportsLocalSession()?TEXT("LOCAL SESSION"):TEXT("LAN AUTO-DISCOVERY  (UDP 17869)"),786,560,15,340,Mint);
        if(DiscoveredLanRooms.IsEmpty()){
            Box(784,578,566,34,Tile);
            Text(H->SupportsLocalSession()?TEXT("LAN discovery is off. Use Join local room on this PC."):
                TEXT("Scanning local network for hosted ModArena rooms..."),805,595,16,520,Muted);
        }else{
            const int32 ShowLan=FMath::Min(DiscoveredLanRooms.Num(),3);
            for(int32 I=0;I<ShowLan;++I){
                const auto& Rm=DiscoveredLanRooms[I];
                const float RY=578.f+I*34.f;
                Box(784.f,RY,472.f,30.f,Tile);
                Box(784.f,RY,4.f,30.f,Mint);
                Text(FString::Printf(TEXT("%s  /  %s  (%s)"),*Rm.HostName,*Rm.Map,*Rm.Mode),800.f,RY+15.f,15.5f,340.f,White);
                Text(FString::Printf(TEXT("%d/%d"),Rm.Players,Rm.MaxPlayers),1244.f,RY+15.f,14.5f,72.f,Muted,true);
                Box(1260.f,RY,90.f,30.f,Mint);
                Text(TEXT("JOIN"),1286.f,RY+15.f,15.f,60.f,Ink);
            }
        }
    }else if(H->FrontPage==3 || H->FrontPage==1){
        Line(FString::Printf(TEXT("%s   Move     %s   Jump     %s   Standings"),*H->MovementHint(),
            *H->Bindings.Hint(EKeys::SpaceBar),*H->Bindings.Hint(EKeys::Tab)),0,White);
        if(H->FrontPage==1 && Options.IsValidIndex(H->FrontRow) && Options[H->FrontRow].Id==Setting+8){
            Line(TEXT("Adjust muzzle flashes and impact spark detail."),1,Mint);
            Line(TEXT("Use the Gore setting below to control limb cuts and gibs."),2,White);
        }else if(H->FrontPage==1 && Options.IsValidIndex(H->FrontRow) && Options[H->FrontRow].Id==Setting+18){
            Line(TEXT("Off hides limb cuts, blood decals and gibs locally."),1,Mint);
            Line(TEXT("Hitboxes, damage and scoring stay identical across peers."),2,White);
        }else if(H->FrontPage==1 && Options.IsValidIndex(H->FrontRow) && Options[H->FrontRow].Id==Setting+17){
            Line(TEXT("The black outline keeps the yellow marks visible."),1,Mint);
            Line(TEXT("Preview at 2x size. Aim stays centered."),2,Muted);
        }else if(H->FrontPage==1 && Options.IsValidIndex(H->FrontRow) && Options[H->FrontRow].Id==Setting+16){
            Line(TEXT("Stable keeps equipment still while you move."),1,Mint);
            Line(TEXT("Aim, movement and impact effects stay the same."),2,Muted);
        }else{
            if(H->bMenu) Line(FString::Printf(TEXT("%s  FIRE      %s  %s"),
                *H->Bindings.Hint(EKeys::LeftMouseButton),*H->Bindings.Hint(EKeys::RightMouseButton),
                ArenaAim::Hint(ArenaAim::Mode(S))),1,Mint);
            else Line(TEXT("F7   Clean view        F8   View settings"),1,Muted);
            Line(TEXT("[  ]   Field of view        -  +   Look sensitivity"),2,Muted);
        }
        if(H->FrontPage==1 && !H->bMenu)
            Line(TEXT("HUD contrast adds solid panels and yellow highlights."),3,Mint);
        if(H->bMenu){
            Line(TEXT("The match continues while this menu is open."),3,Gold);
            const auto& Vote=S->ReturnVote;
            if(H->Scorecard()){
                const FString Status=Vote.Caption(S->GetServerWorldTimeSeconds(),H->Scorecard()->GetPlayerId());
                if(!Status.IsEmpty()) Line(Status,4,Mint);
            }
            if(Vote.Active()) Line(TEXT("Everyone must agree. Returning clears scores."),5,Muted);
        }
    }
    const FString Msg=!H->FrontNotice.IsEmpty()?H->FrontNotice:
        H->FrontPage==4 && H->PendingRoomChanges()?FString(TEXT("Apply changes to bring everyone to a fresh waiting room. All guests must ready up again.")):S->Notice;
    if(!Msg.IsEmpty()) Text(Msg.Left(110),88,H->FrontPage==1?695:685,20,1220,Gold);
    Box(88,710,1300,1,Muted);
    Text(Preview && H->FrontRow==0?TEXT("LEFT / RIGHT    Browse mods         ENTER    Play now         DOWN    Customize"):
        TEXT("UP / DOWN    Navigate         LEFT / RIGHT    Adjust         ENTER    Select"),88,738,18,822,Muted);
    Text(H->FrontPage==0?TEXT("M    MANAGE MODS"):TEXT("ESC    BACK"),1386,738,18,300,Mint,true);
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInactiveProfiles,"ModArena.Lobby.InactiveProfiles",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaInactiveProfiles::RunTest(const FString&)
{
    using namespace ArenaFront;
    AArenaRunner* Player=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts()){
        if(Context.WorldType!=EWorldType::Game || !Context.World()) continue;
        auto* PC=Context.World()->GetFirstPlayerController();
        if(auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;P && CanManageMods(P)) Player=P;
    }
    if(!TestNotNull(TEXT("standalone setup"),Player)) return false;
    // Do not open the Mods page, read the clipboard or call the store. A
    // temporary in-memory browser drives the actual row and hit-test logic.
    TGuardValue<TSharedPtr<FModBrowser>> Browser(Player->ModBrowser,MakeShared<FModBrowser>());
    TGuardValue<int32> Page(Player->FrontPage,6),Index(Player->ModIndex,0),Cursor(Player->FrontRow,0);
    TGuardValue<FString> Notice(Player->FrontNotice,FString());
    TGuardValue<bool> Focus(Player->bFrontFocus,false);
    auto& B=*Player->ModBrowser;
    const FString Stale=FString::ChrN(40,TEXT('S'));
    B.Installed.Add(TEXT("InstalledProfile"));
    B.Previous.Add(B.Installed[0],TEXT("1.0.0"));
    B.Inactive={Stale,TEXT("Broken")};
    B.InactiveReasons.Add(Stale,FString::ChrN(48,TEXT('W')));
    B.InactiveReasons.Add(TEXT("Broken"),TEXT("Missing recipe."));
    B.Reviewable.Add(Stale);
    auto RowFor=[Player](int32 Action){
        return Rows(Player).IndexOfByPredicate([Action](const FOption& Row){return Row.Id==Action;});
    };
    auto Layout=[&](){
        const auto Options=Rows(Player);
        float Bottom=158;
        for(int32 I=0;I<Options.Num();++I){
            const auto& R=Options[I];
            int32 Left=0,Right=0;
            TestTrue(TEXT("row inside content area"),R.X>=48 && R.X+R.W<=748 && R.Y>Bottom && R.Y+R.H<=670);
            TestTrue(TEXT("both pointer targets"),HitRow(Options,R.X+6,R.Y+8,Left)==I &&
                HitRow(Options,R.X+R.W-6,R.Y+8,Right)==I && Left==(R.Adjust?-1:1) && Right==1);
            Bottom=R.Y+R.H;
        }
    };
    auto Protected=[&](){
        TestTrue(TEXT("no play, remove or rollback on inactive entry"),
            Community(Player).IsEmpty() && RowFor(PlayPick)<0 && RowFor(Enable)<0 && RowFor(Remove)<0 && RowFor(RestoreMod)<0);
        Layout();
    };
    auto PlayButton=[&](){
        const auto Options=Rows(Player);
        if(!TestTrue(TEXT("play and customize are separate"),RowFor(PlayPick)==0 && RowFor(Enable)==1)) return;
        const auto& R=Options[0];
        int32 Dir=1;
        TestTrue(TEXT("pointer centers activate, arrows only browse"),
            HitRow(Options,R.X+R.W*.5f,R.Y+15,Dir)==0 && Dir==0 &&
            HitRow(Options,R.X+BrowseWidth-1,R.Y+15,Dir)==0 && Dir==-1 &&
            HitRow(Options,R.X+R.W-BrowseWidth,R.Y+15,Dir)==0 && Dir==1);
    };
    PlayButton();
    Player->FrontAction(0,-1); // Keyboard wrap to the last, malformed entry.
    Protected();
    TestTrue(TEXT("malformed entry cannot be recovered"),InactiveId(Player)==TEXT("Broken") &&
        RowFor(RecoverMod)<0 && RowFor(Install)<0 && RowFor(Disable)>=0);
    ArenaProfileProof::Click(*Player,105,200); // Left half of Browse.
    Protected();
    TestTrue(TEXT("stale receipt can be reviewed"),InactiveId(Player)==Stale && RowFor(RecoverMod)==1);
    ArenaProfileProof::Click(*Player,105,200);
    TestTrue(TEXT("ordinary actions still available"),Community(Player)==B.Installed[0] &&
        RowFor(Enable)==1 && RowFor(Import)==3 && RowFor(Remove)==4 && RowFor(RestoreMod)==5);
    PlayButton();
    Layout();
    const int32 Shortcut=RowFor(ShowInactive);
    if(!TestTrue(TEXT("visible inactive shortcut"),Shortcut>=0)) return false;
    B.GitHubSources.Add(B.Installed[0],TEXT("https://github.com/example/recipe"));
    TestTrue(TEXT("GitHub check is separate from file browsing"),RowFor(CheckGitHub)>0 && RowFor(OpenFiles)>0);
    Layout();
    const auto Open=Rows(Player)[RowFor(OpenFiles)];
    ArenaProfileProof::Click(*Player,Open.X+60,Open.Y+10);
    if(!TestTrue(TEXT("file picker opens with examples"),B.BrowsingFiles && B.FileIcons.Num()==3 &&
        B.FileFeature.Contains(TEXT("timing")) && RowFor(PickFile)==0 &&
        RowFor(ReadFile)==1 && RowFor(Install)<0 && RowFor(Import)<0)) return false;
    Layout();
    ArenaProfileProof::Click(*Player,680,200);
    TestTrue(TEXT("next recipe by pointer"),B.FileIndex==1 && B.FileIcons.IsEmpty() && B.FileFeature.Contains(TEXT("standard artwork")));
    ArenaProfileProof::Click(*Player,100,200);
    Player->FrontAction(RowFor(ReadFile),1);
    if(!TestTrue(TEXT("file requires manual review"),!B.CanConfirm() && !B.PendingId.IsEmpty() && RowFor(ReviewPage)==0)) return false;
    Player->FrontAction(0,1);
    Player->FrontAction(0,-1);
    TestTrue(TEXT("cannot skip to the final page"),B.Page==0 && B.PageCount()>1 && RowFor(Install)<0);
    for(int Folio=1;Folio<B.PageCount();++Folio) Player->FrontAction(0,1);
    TestTrue(TEXT("review complete"),RowFor(Install)==1);
    Player->FrontAction(RowFor(Back),1);
    TestTrue(TEXT("file review cancel returns to list"),B.BrowsingFiles && B.PendingId.IsEmpty() && RowFor(ReadFile)==1);
    Player->FrontAction(RowFor(Back),1);
    if(!TestTrue(TEXT("browser selection restored"),!B.BrowsingFiles && RowFor(ShowInactive)==Shortcut)) return false;
    ArenaProfileProof::Click(*Player,210,Rows(Player)[Shortcut].Y+12);
    if(!TestTrue(TEXT("shortcut focuses first inactive profile"),InactiveId(Player)==Stale && Player->FrontRow==0)) return false;
    B.PendingId=Stale;
    B.Recovering=true;
    B.ReviewReady=false;
    B.Details.Init(TEXT("Test line"),33);
    TestTrue(TEXT("explicit review required"),RowFor(ReviewPage)==0 && RowFor(PlayPick)<0 && RowFor(Install)<0 && RowFor(Import)<0);
    if(RowFor(ReviewPage)!=0) return false;
    Player->FrontAction(0,1);
    Player->FrontAction(0,-1);
    TestTrue(TEXT("cannot wrap to approval"),B.ReviewReady && B.Page==0 && RowFor(Install)<0);
    ArenaProfileProof::Click(*Player,680,200);
    TestTrue(TEXT("middle page cannot approve"),B.Page==1 && RowFor(Install)<0);
    Player->FrontAction(0,1);
    TestTrue(TEXT("approval follows last page"),B.Page==2 && RowFor(Install)==1 && RowFor(Back)==2);
    Layout();
    if(RowFor(Back)!=2) return false;
    ArenaProfileProof::Click(*Player,210,Rows(Player)[2].Y+12);
    TestTrue(TEXT("cancel leaves stale entry and clears draft"),!B.Recovering && B.PendingId.IsEmpty() &&
        InactiveId(Player)==Stale && Player->FrontRow==0);
    B.PendingId=TEXT("OrdinaryInstall");
    B.Details.Init(TEXT("Test line"),33);
    TestTrue(TEXT("ordinary install remains accessible"),RowFor(Install)==1 && RowFor(ReviewPage)==0);
    TGuardValue<bool> InMatch(Player->bMenu,true);
    TestTrue(TEXT("no management in match menu"),Rows(Player).Num()==1 && RowFor(Back)==0);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaJoinAddressTest,"ModArena.Lobby.JoinAddress",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaJoinAddressTest::RunTest(const FString&)
{
    using namespace ArenaFront;
    FString Out;
    bool External=false;
    TestTrue(TEXT("loopback default port"),ParseAddress(TEXT("127.0.0.1"),Out,&External) && Out==TEXT("127.0.0.1:7777") && !External);
    TestTrue(TEXT("RFC1918 private LAN"),ParseAddress(TEXT("192.168.1.20:7780"),Out,&External) && Out==TEXT("192.168.1.20:7780") && !External);
    TestTrue(TEXT("Tailscale CGNAT"),ParseAddress(TEXT("100.88.12.4:7777"),Out,&External) && Out==TEXT("100.88.12.4:7777") && !External);
    TestTrue(TEXT("public IPv4"),ParseAddress(TEXT("203.0.113.42:8800"),Out,&External) && Out==TEXT("203.0.113.42:8800") && External);
    TestTrue(TEXT("DNS hostname default port"),ParseAddress(TEXT("Arena.Example.COM"),Out,&External) && Out==TEXT("arena.example.com:7777") && External);
    TestTrue(TEXT("Tailscale MagicDNS"),ParseAddress(TEXT("box-1.tailnet.ts.net:7779"),Out,&External) && Out==TEXT("box-1.tailnet.ts.net:7779") && !External);
    TestTrue(TEXT("bracketed IPv6 loopback"),ParseAddress(TEXT("[::1]:7777"),Out,&External) && Out==TEXT("[::1]:7777") && !External);
    TestTrue(TEXT("bracketed IPv6 public"),ParseAddress(TEXT("[2001:DB8::1]"),Out,&External) && Out==TEXT("[2001:db8::1]:7777") && External);
    TestFalse(TEXT("reject low port"),ParseAddress(TEXT("192.168.1.20:80"),Out,&External));
    TestFalse(TEXT("reject malformed IPv4 octet"),ParseAddress(TEXT("192.168.1.999:7777"),Out,&External));
    TestFalse(TEXT("reject multicast IPv4"),ParseAddress(TEXT("224.0.0.1:7777"),Out,&External));
    TestFalse(TEXT("reject URL scheme"),ParseAddress(TEXT("http://arena.example.com:7777"),Out,&External));
    TestFalse(TEXT("reject query injection"),ParseAddress(TEXT("arena.example.com:7777?Mode=DM"),Out,&External));
    TestFalse(TEXT("reject unbracketed IPv6"),ParseAddress(TEXT("2001:db8::1:7777"),Out,&External));
    TestFalse(TEXT("reject double :: IPv6"),ParseAddress(TEXT("[2001::db8::1]:7777"),Out,&External));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDamageArcsTest,"ModArena.HUD.DamageArcs",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaDamageArcsTest::RunTest(const FString&)
{
    const FVector Center(0.,0.,100.);
    // Facing +X (Yaw 0): front = 0, right (+Y) = +90, left (-Y) = -90, behind (-X) = +-180.
    TestTrue(TEXT("front attacker"),FMath::IsNearlyZero(ArenaReticle::DamageArcYawDelta(Center,0.f,FVector(500.,0.,100.)),.1f));
    TestTrue(TEXT("right attacker"),FMath::IsNearlyEqual(ArenaReticle::DamageArcYawDelta(Center,0.f,FVector(0.,500.,100.)),90.f,.1f));
    TestTrue(TEXT("left attacker"),FMath::IsNearlyEqual(ArenaReticle::DamageArcYawDelta(Center,0.f,FVector(0.,-500.,100.)),-90.f,.1f));
    TestTrue(TEXT("rear attacker"),FMath::IsNearlyEqual(FMath::Abs(ArenaReticle::DamageArcYawDelta(Center,0.f,FVector(-500.,0.,100.))),180.f,.1f));
    // Facing +Y (Yaw 90): +Y is front (0), -X is right (+90), +X is left (-90).
    TestTrue(TEXT("rotated front"),FMath::IsNearlyZero(ArenaReticle::DamageArcYawDelta(Center,90.f,FVector(0.,500.,100.)),.1f));
    TestTrue(TEXT("rotated right"),FMath::IsNearlyEqual(ArenaReticle::DamageArcYawDelta(Center,90.f,FVector(-500.,0.,100.)),90.f,.1f));
    TestTrue(TEXT("rotated left"),FMath::IsNearlyEqual(ArenaReticle::DamageArcYawDelta(Center,90.f,FVector(500.,0.,100.)),-90.f,.1f));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaTopNavAndGoreTest,"ModArena.Lobby.TopNavAndGore",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaTopNavAndGoreTest::RunTest(const FString&)
{
    using namespace ArenaFront;
    AArenaRunner* Player=nullptr;
    const AArenaState* State=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts()){
        if(Context.WorldType!=EWorldType::Game || !Context.World()) continue;
        auto* PC=Context.World()->GetFirstPlayerController();
        if(auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;P && CanManageMods(P)){
            Player=P;
            State=Context.World()->GetGameState<AArenaState>();
        }
    }
    if(!TestNotNull(TEXT("standalone setup"),Player) || !TestNotNull(TEXT("arena state"),State)) return false;
    TGuardValue<int32> Page(Player->FrontPage,0),Row(Player->FrontRow,0),Mode(Player->ChoiceMode,0),
        Mod(Player->ModIndex,0),Gore(Player->GorePreset,2);
    TGuardValue<TSharedPtr<FModBrowser>> Browser(Player->ModBrowser,MakeShared<FModBrowser>());
    TGuardValue<FString> Notice(Player->FrontNotice,FString());
    // The asset browser shares the final left-hand row with Manage mods.
    const auto Setup=Rows(Player);
    const int32 AssetsRow=Setup.IndexOfByPredicate([](const FOption& O){return O.Id==BrowseAssets;});
    if(TestTrue(TEXT("Asset browser next to Manage mods"),AssetsRow>0 && Setup[AssetsRow-1].Id==Mods)){
        int32 Dir=0;
        for(int32 I=AssetsRow-1;I<=AssetsRow;++I){
            const auto& Option=Setup[I];
            TestEqual(TEXT("Independent lobby click target"),HitRow(Setup,Option.X+Option.W*.5f,Option.Y+Option.H*.5f,Dir),I);
        }
    }
    // 1. Settings page exposes Gore preset right below Flashes and preserves last 3 rows for ControlsProof.
    Player->FrontPage=1;
    const auto SetRows=Rows(Player);
    const int32 GoreRow=SetRows.IndexOfByPredicate([](const FOption& O){return O.Id==Setting+18;});
    const int32 StableRow=SetRows.IndexOfByPredicate([](const FOption& O){return O.Id==Setting+16;});
    TestTrue(TEXT("Gore preset row present and above Equipment motion"),GoreRow>=0 && StableRow==SetRows.Num()-3);
    Player->SelectMenu(18,-1); // 2 -> 1 (Reduced)
    TestEqual(TEXT("Gore cycles down to Reduced"),Player->GorePreset,1);
    Player->SelectMenu(18,-1); // 1 -> 0 (Off)
    TestEqual(TEXT("Gore cycles down to Off"),Player->GorePreset,0);
    Player->SelectMenu(18,-1); // 0 -> 3 (Excessive)
    TestEqual(TEXT("Gore wraps to Excessive"),Player->GorePreset,3);
    // 2. Unified Game Modes on Play screen: Game mode cycles all 10 modes, clickable mode list selects bundled & community mods directly.
    Player->FrontPage=0;
    Player->ChoiceMode=0;
    TestTrue(TEXT("Top nav visible on Play"),ShowTopNav(Player,State));
    const auto PlayRows=Rows(Player);
    TestTrue(TEXT("Game mode row is always adjustable"),PlayRows.Num()>1 && PlayRows[1].Id==EAction::Mode && PlayRows[1].Adjust);
    // Cycle across base modes into bundled conversions directly on Play and wrap backward/forward cleanly.
    const int32 LastMode=int32(UE_ARRAY_COUNT(Names))-1;
    Player->FrontAction(1,-1);
    TestEqual(TEXT("Game mode wraps backward from Deathmatch to last mode"),Player->ChoiceMode,LastMode);
    Player->FrontAction(1,1);
    TestEqual(TEXT("Game mode wraps forward from last mode to Deathmatch"),Player->ChoiceMode,0);
    for(int32 Step=0;Step<6;++Step) Player->FrontAction(1,1);
    TestEqual(TEXT("Game mode reaches Modern Strike directly from Play"),Player->ChoiceMode,6);
    TestTrue(TEXT("Game mode stays adjustable when Modern Strike is active"),Rows(Player)[1].Adjust);
    // Click InstaFreeze (index 5) directly in the Play screen unified mode list.
    const auto PlayRegions=NavRegions(Player,State);
    const int32 UnifiedSelects=PlayRegions.FilterByPredicate([](const FNavRegion& R){return R.Kind==4;}).Num();
    TestTrue(TEXT("Play screen lists all 10 built-in + bundled modes"),UnifiedSelects>=int32(UE_ARRAY_COUNT(Names)));
    const auto* InstaCard=PlayRegions.FindByPredicate([](const FNavRegion& R){return R.Kind==4 && R.Arg==5;});
    if(TestNotNull(TEXT("InstaFreeze row present on Play screen"),InstaCard)){
        TestTrue(TEXT("Clicking InstaFreeze on Play selects mode 5 without leaving Play"),
            HandleNavClick(Player,State,InstaCard->X+20.f,InstaCard->Y+10.f) && Player->ChoiceMode==5 && Player->FrontPage==0);
    }
    // 3. Top navigation tabs switch pages cleanly and clickable Mod Catalog lists all 7 bundled mods.
    TestTrue(TEXT("Click Mod Manager tab opens page 6"),HandleNavClick(Player,State,500.f,50.f) && Player->FrontPage==6);
    const auto ModRegions=NavRegions(Player,State);
    const int32 CardSelects=ModRegions.FilterByPredicate([](const FNavRegion& R){return R.Kind==2;}).Num();
    TestTrue(TEXT("Clickable mod catalog exposes all 7 bundled conversions"),CardSelects>=BundledCount);
    // Select Unreal Shooter (index 6) via catalog click.
    const auto* UTCard=ModRegions.FindByPredicate([](const FNavRegion& R){return R.Kind==2 && R.Arg==6;});
    if(TestNotNull(TEXT("Unreal Shooter card present"),UTCard)){
        TestTrue(TEXT("Clicking UT card selects index 6"),HandleNavClick(Player,State,UTCard->X+20.f,UTCard->Y+10.f) && Player->ModIndex==6);
    }
    // Simulate active mod and click top-bar RESET BASE button.
    Player->ChoiceMode=9;
    TestTrue(TEXT("Top bar RESET BASE restores base game"),HandleNavClick(Player,State,1300.f,50.f) && Player->ChoiceMode==0 && Player->FrontPage==0);
    return !HasAnyErrors();
}
#endif
