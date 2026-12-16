#include "ArenaIdentity.h"
#include "ArenaMode.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

namespace ArenaIdentity
{
namespace
{
constexpr const TCHAR* Section=TEXT("ModArena.Identity");

// Use the same small alphabet for the preference, network option and
// scoreboard. No options, paths, control characters or formatting codes.
bool ValidName(const FString& Value)
{
    if(Value.IsEmpty() || Value.Len()>MaxName || Value!=Value.TrimStartAndEnd()) return false;
    bool HasLetterOrNumber=false;
    for(TCHAR C:Value){
        if((C>='A' && C<='Z') || (C>='a' && C<='z') || (C>='0' && C<='9')) HasLetterOrNumber=true;
        else if(C!=' ' && C!='_' && C!='-') return false;
    }
    return HasLetterOrNumber;
}

FString EncodeName(const FString& Display)
{
    return Display.Replace(TEXT(" "),TEXT("+"));
}

FString DecodeName(const FString& Value)
{
    if(Value.Len()>MaxName) return {};
    const FString Display=Value.Replace(TEXT("+"),TEXT(" "));
    return ValidName(Display)?Display:FString();
}

int32 ReadNumber(const TCHAR* Key,int32 Min,int32 Max)
{
    int32 Value=Min;
    if(GConfig && GConfig->GetInt(Section,Key,Value,GGameUserSettingsIni) && Value>=Min && Value<=Max) return Value;
    return Min;
}

void SetNumber(const TCHAR* Key,int32 Value)
{
    if(!GConfig) return;
    GConfig->SetInt(Section,Key,Value,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

int32 ParseChoice(const FString& Value,int32 Max,int32 Fallback)
{
    if(Value.Len()==1 && Value[0]>='0' && Value[0]<='0'+Max) return Value[0]-'0';
    return Fallback;
}

int32 Balanced(int32 Difference,int32 Preference)
{
    if(Difference!=0) return Difference>0?1:0;
    return Preference==1?1:0;
}

FString UniqueName(const FString& Requested,const TSet<FString>& Existing)
{
    const FString Base=ValidName(Requested)?Requested:FString(TEXT("Player"));
    FString Label=Base;
    for(int32 N=2;Existing.Contains(Label);++N){
        const FString Suffix=FString::Printf(TEXT(" #%d"),N);
        Label=Base.Left(MaxName-Suffix.Len()).TrimEnd()+Suffix;
    }
    return Label;
}
}

FString Name()
{
    FString Display;
    if(GConfig && GConfig->GetString(Section,TEXT("Display"),Display,GGameUserSettingsIni) && ValidName(Display))
        return Display;
    return TEXT("Player");
}

bool SaveName(const FString& Requested)
{
    if(!GConfig || !ValidName(Requested)) return false;
    GConfig->SetString(Section,TEXT("Display"),*Requested,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    return true;
}

int32 Team(){return ReadNumber(TEXT("Team"),-1,1);}
int32 Style(){return ReadNumber(TEXT("Style"),0,3);}
void CycleTeam(int32 Direction){SetNumber(TEXT("Team"),(Team()+4+Direction%3)%3-1);}
void CycleStyle(int32 Direction){SetNumber(TEXT("Style"),(Style()+4+Direction%4)%4);}

FString LoginOptions()
{
    return FString::Printf(TEXT("?ArenaAlias=%s?ArenaTeam=%d?ArenaStyle=%d"),*EncodeName(Name()),Team(),Style());
}

int32 PickTeam(const TArray<TObjectPtr<AArenaRunner>>& Members,const AArenaRunner* Joining)
{
    int32 RedMinusBlue=0;
    for(const auto& P:Members){
        if(!IsValid(P.Get()) || P.Get()==Joining) continue;
        const auto* Card=P->Scorecard();
        if(Card && !Card->IsOnlyASpectator()) RedMinusBlue+=(Card->Team==0)-(Card->Team==1);
    }
    return Balanced(RedMinusBlue,Joining && Joining->Scorecard()?Joining->Scorecard()->PreferredTeam:-1);
}
}

FString AArenaMode::InitNewPlayer(APlayerController* NewPlayerController,const FUniqueNetIdRepl& UniqueId,
    const FString& Options,const FString& Portal)
{
    auto* Card=NewPlayerController?NewPlayerController->GetPlayerState<AArenaPlayer>():nullptr;
    if(!Card) return TEXT("Missing player state");
    const bool Local=GetNetMode()!=NM_DedicatedServer && NewPlayerController->IsLocalController();
    const FString Request=Local?ArenaIdentity::LoginOptions():Options;
    const FString Alias=ArenaIdentity::DecodeName(UGameplayStatics::ParseOption(Request,TEXT("ArenaAlias")));
    TSet<FString> Existing;
    if(GameState){
        for(const auto& Other:GameState->PlayerArray){
            if(Other && Other.Get()!=Card) Existing.Add(Other->GetPlayerName());
        }
    }
    const FString Display=ArenaIdentity::UniqueName(Alias,Existing);
    Card->PreferredTeam=ArenaIdentity::ParseChoice(UGameplayStatics::ParseOption(Request,TEXT("ArenaTeam")),1,-1);
    Card->RookStyle=ArenaIdentity::ParseChoice(UGameplayStatics::ParseOption(Request,TEXT("ArenaStyle")),3,0);
    // InitNewPlayer reads the first Name option. Supply the validated name
    // before registration, without displaying the client's default OS name.
    const FString Result=Super::InitNewPlayer(NewPlayerController,UniqueId,TEXT("?Name=")+Display+Options,Portal);
    if(Result.IsEmpty()) Card->ForceNetUpdate();
    return Result;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaIdentityTest,"ModArena.Lobby.Identity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaIdentityTest::RunTest(const FString& Parameters)
{
    using namespace ArenaIdentity;
    TestTrue(TEXT("valid name"),ValidName(TEXT("Tidal North-9")));
    TestFalse(TEXT("empty"),ValidName(TEXT("")));
    TestFalse(TEXT("whitespace"),ValidName(TEXT("   ")));
    TestFalse(TEXT("control characters"),ValidName(TEXT("Red\tBlue")));
    TestFalse(TEXT("oversize"),ValidName(TEXT("abcdefghijklmnopqrstu")));
    TestFalse(TEXT("option injection"),ValidName(TEXT("Rook?listen")));
    TestTrue(TEXT("encoded controls"),DecodeName(TEXT("Rook%0d")).IsEmpty());
    TestEqual(TEXT("alias round trip"),DecodeName(EncodeName(TEXT("Tidal North"))),FString(TEXT("Tidal North")));
    TestEqual(TEXT("anonymous"),UniqueName(TEXT(""),{}),FString(TEXT("Player")));
    TestEqual(TEXT("duplicate"),UniqueName(TEXT("Racer"),{TEXT("Racer"),TEXT("Racer #2")}),FString(TEXT("Racer #3")));
    TestEqual(TEXT("preserve width"),UniqueName(TEXT("abcdefghijklmnopqrst"),{TEXT("abcdefghijklmnopqrst")}).Len(),MaxName);
    TestEqual(TEXT("automatic"),Balanced(0,-1),0);
    TestEqual(TEXT("prefer blue"),Balanced(0,1),1);
    TestEqual(TEXT("prevent blue stack"),Balanced(-1,1),0);
    TestEqual(TEXT("prevent red stack"),Balanced(1,0),1);
    TestEqual(TEXT("bad numeric"),ParseChoice(TEXT("1x"),1,-1),-1);
    TestEqual(TEXT("bad style"),ParseChoice(TEXT("4"),3,0),0);
    TestEqual(TEXT("valid style"),ParseChoice(TEXT("3"),3,0),3);
    const FString Form=LoginOptions();
    TestEqual(TEXT("login carries local alias"),DecodeName(UGameplayStatics::ParseOption(Form,TEXT("ArenaAlias"))),ArenaIdentity::Name());
    TestEqual(TEXT("login carries local team"),ParseChoice(UGameplayStatics::ParseOption(Form,TEXT("ArenaTeam")),1,-1),Team());
    TestEqual(TEXT("login carries local style"),ParseChoice(UGameplayStatics::ParseOption(Form,TEXT("ArenaStyle")),3,-1),Style());
    return true;
}
#endif
