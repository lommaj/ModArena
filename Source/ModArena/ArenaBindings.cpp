#include "ArenaBindings.h"
#include "Misc/ConfigCacheIni.h"

namespace ArenaBindingData
{
    constexpr const TCHAR* Section=TEXT("ModArena.Bindings");
    constexpr const TCHAR* Setting=TEXT("Layout");

    struct FEntry
    {
        FKey Input;
        const TCHAR* Hint;
        const TCHAR* Action=nullptr;
        bool Held=false;
    };

    // Allowlist only. The remaining letters, modifiers, keypad and navigation
    // keys can trigger game, menu, lab or engine commands.
    static const TArray<FEntry>& Entries()
    {
        static const TArray<FEntry> List={
            {EKeys::W,TEXT("W"),TEXT("Forward"),true},
            {EKeys::S,TEXT("S"),TEXT("Back"),true},
            {EKeys::A,TEXT("A"),TEXT("Strafe left"),true},
            {EKeys::D,TEXT("D"),TEXT("Strafe right"),true},
            {EKeys::SpaceBar,TEXT("Space"),TEXT("Jump"),true},
            {EKeys::LeftMouseButton,TEXT("LMB"),TEXT("Primary"),true},
            {EKeys::RightMouseButton,TEXT("RMB"),TEXT("Zoom / aim / alt"),true},
            {EKeys::E,TEXT("E"),TEXT("Use / support")},
            {EKeys::G,TEXT("G"),TEXT("Drop")},
            {EKeys::Tab,TEXT("Tab"),TEXT("Scoreboard"),true},
            {EKeys::One,TEXT("1"),TEXT("Slot 1")},
            {EKeys::Two,TEXT("2"),TEXT("Slot 2")},
            {EKeys::Three,TEXT("3"),TEXT("Slot 3")},
            {EKeys::Four,TEXT("4"),TEXT("Slot 4")},
            {EKeys::Five,TEXT("5"),TEXT("Slot 5")},
            {EKeys::Six,TEXT("6"),TEXT("Slot 6")},
            {EKeys::Seven,TEXT("7"),TEXT("Slot 7")},
            {EKeys::Eight,TEXT("8"),TEXT("Slot 8")},
            {EKeys::Nine,TEXT("9"),TEXT("Slot 9")},
            {EKeys::Zero,TEXT("0"),TEXT("Shop 0")},
            {EKeys::MouseScrollUp,TEXT("Wheel Up"),TEXT("Next slot")},
            {EKeys::MouseScrollDown,TEXT("Wheel Down"),TEXT("Previous slot")},
            {EKeys::MiddleMouseButton,TEXT("MMB")},
            {EKeys::ThumbMouseButton,TEXT("M4")},
            {EKeys::ThumbMouseButton2,TEXT("M5")},
            {EKeys::F,TEXT("F")},{EKeys::X,TEXT("X")},{EKeys::U,TEXT("U")},
            {EKeys::O,TEXT("O")},{EKeys::P,TEXT("P")}
        };
        return List;
    }

    static const FEntry* Find(FKey Key)
    {
        return Entries().FindByPredicate([Key](const FEntry& Entry){return Entry.Input==Key;});
    }

    static bool Supports(const FEntry& Entry,FKey Key)
    {
        return !Entry.Held || (Key!=EKeys::MouseScrollUp && Key!=EKeys::MouseScrollDown);
    }
}

TArray<FKey> FArenaBindings::Actions()
{
    TArray<FKey> Result;
    for(const auto& Entry:ArenaBindingData::Entries())
        if(Entry.Action) Result.Add(Entry.Input);
    return Result;
}

TArray<FKey> FArenaBindings::Choices()
{
    TArray<FKey> Result;
    for(const auto& Entry:ArenaBindingData::Entries()) Result.Add(Entry.Input);
    return Result;
}

FString FArenaBindings::Display(FKey Key)
{
    if(const auto* Entry=ArenaBindingData::Find(Key)) return Entry->Hint;
    return Key.ToString();
}

FString FArenaBindings::Label(FKey Default)
{
    const auto* Entry=ArenaBindingData::Find(Default);
    return Entry && Entry->Action ? FString(Entry->Action) : Display(Default);
}

FKey FArenaBindings::Key(FKey Default) const
{
    if(const FKey* Mapped=Overrides.Find(Default)) return *Mapped;
    return Default;
}

FString FArenaBindings::Hint(FKey Default) const
{
    return Display(Key(Default));
}

bool FArenaBindings::Assign(FKey Default,FKey NewKey,FString& Notice)
{
    const auto* Action=ArenaBindingData::Find(Default);
    if(!Action || !Action->Action){Notice=TEXT("Unknown action."); return false;}
    if(!ArenaBindingData::Find(NewKey)){Notice=TEXT("Reserved or unsupported key."); return false;}

    const FKey OldKey=Key(Default);
    if(NewKey==OldKey){Notice=TEXT("Already assigned."); return true;}
    const auto* Other=ArenaBindingData::Entries().FindByPredicate([this,NewKey](const auto& Entry){
        return Entry.Action && Key(Entry.Input)==NewKey;
    });
    const auto* Blocked=!ArenaBindingData::Supports(*Action,NewKey) ? Action :
        (Other && !ArenaBindingData::Supports(*Other,OldKey) ? Other : nullptr);
    if(Blocked){
        Notice=FString::Printf(TEXT("%s needs a key you can hold."),Blocked->Action);
        return false;
    }

    auto Bind=[this](FKey Id,FKey Input){
        if(Id==Input) Overrides.Remove(Id);
        else Overrides.Add(Id,Input);
    };
    Bind(Default,NewKey);
    if(Other){
        Bind(Other->Input,OldKey);
        Notice=FString::Printf(TEXT("Swapped %s and %s."),Action->Action,Other->Action);
    }else Notice=FString::Printf(TEXT("%s bound to %s."),Action->Action,*Display(NewKey));
    return true;
}

// One complete layout keeps both sides of a swap together. Use engine key
// names, never localized hints or FNames constructed from unchecked input.
FString FArenaBindings::Encode() const
{
    FString Layout=TEXT("v1");
    for(FKey Id:Actions()) Layout+=TEXT("|")+Id.ToString()+TEXT(":")+Key(Id).ToString();
    return Layout;
}

void FArenaBindings::Decode(const FString& Layout)
{
    Overrides.Reset();
    if(Layout.IsEmpty() || Layout.Len()>1024) return;
    TArray<FString> Fields;
    Layout.ParseIntoArray(Fields,TEXT("|"),false);
    const TArray<FKey> Order=Actions();
    if(Fields.Num()!=Order.Num()+1 || Fields[0]!=TEXT("v1")) return;

    TMap<FKey,FKey> Pending;
    TSet<FKey> Used;
    for(int32 Index=0;Index<Order.Num();++Index){
        FString Id,Value;
        const FKey Default=Order[Index];
        if(!Fields[Index+1].Split(TEXT(":"),&Id,&Value) || Id!=Default.ToString()) return;
        const auto* Choice=ArenaBindingData::Entries().FindByPredicate([&Value](const auto& Entry){
            return Entry.Input.ToString()==Value;
        });
        if(!Choice || Used.Contains(Choice->Input) ||
            !ArenaBindingData::Supports(*ArenaBindingData::Find(Default),Choice->Input)) return;
        Used.Add(Choice->Input);
        if(Default!=Choice->Input) Pending.Add(Default,Choice->Input);
    }
    Overrides=MoveTemp(Pending);
}

void FArenaBindings::Load()
{
    FString Layout;
    if(GConfig) GConfig->GetString(ArenaBindingData::Section,ArenaBindingData::Setting,Layout,GGameUserSettingsIni);
    Decode(Layout);
}

void FArenaBindings::Save() const
{
    if(!GConfig) return;
    GConfig->SetString(ArenaBindingData::Section,ArenaBindingData::Setting,*Encode(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBindingsTest,"ModArena.Lobby.Bindings",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaBindingsTest::RunTest(const FString& Parameters)
{
    FArenaBindings Map;
    const TArray<FKey> Order=Map.Actions(),Choices=Map.Choices();
    TestEqual(TEXT("Gameplay action count"),Order.Num(),22);
    TSet<FKey> Unique;
    for(const FKey& Input:Choices){
        TestTrue(TEXT("Unique, named input"),!Unique.Contains(Input) && !Map.Display(Input).IsEmpty());
        Unique.Add(Input);
    }
    for(const FKey& Id:Order){
        TestTrue(TEXT("Reset action is playable"),Unique.Contains(Id) && Map.Key(Id)==Id && !Map.Label(Id).IsEmpty());
    }
    FString Notice;
    for(FKey Reserved:{EKeys::Escape,EKeys::Enter,EKeys::BackSpace,EKeys::R,EKeys::L,EKeys::I,EKeys::B,
                      EKeys::Q,EKeys::Y,EKeys::N,EKeys::LeftBracket,EKeys::RightBracket,EKeys::Hyphen,
                      EKeys::Equals,EKeys::F1,EKeys::F10,EKeys::Tilde,EKeys::MouseX,FKey()}){
        TestTrue(TEXT("Protected key rejected"),!Map.Assign(EKeys::W,Reserved,Notice) && !Notice.IsEmpty());
    }
    TestFalse(TEXT("Non-action rejected"),Map.Assign(EKeys::Escape,EKeys::X,Notice));
    TestTrue(TEXT("Movement swap"),Map.Assign(EKeys::W,EKeys::S,Notice) &&
        Map.Key(EKeys::W)==EKeys::S && Map.Key(EKeys::S)==EKeys::W);
    TestTrue(TEXT("Pointer to jump"),Map.Assign(EKeys::SpaceBar,EKeys::ThumbMouseButton,Notice) &&
        Map.Hint(EKeys::SpaceBar)==TEXT("M4"));
    TestTrue(TEXT("Freed key available"),Map.Assign(EKeys::Tab,EKeys::SpaceBar,Notice));
    TestTrue(TEXT("Pointer to slot"),Map.Assign(EKeys::One,EKeys::MouseScrollUp,Notice) &&
        Map.Hint(EKeys::MouseScrollUp)==TEXT("1") && Map.Hint(EKeys::One)==TEXT("Wheel Up"));
    TestTrue(TEXT("Assign same input"),Map.Assign(EKeys::One,EKeys::MouseScrollUp,Notice));
    const FString Saved=Map.Encode();
    for(FKey Held:{EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::Tab,EKeys::SpaceBar,EKeys::LeftMouseButton,EKeys::RightMouseButton}){
        TestFalse(TEXT("Held actions reject wheel"),Map.Assign(Held,EKeys::MouseScrollDown,Notice));
        TestFalse(TEXT("Indirect wheel swap rejected"),Map.Assign(EKeys::One,Map.Key(Held),Notice));
    }
    TestEqual(TEXT("No partial swaps"),Map.Encode(),Saved);

    // Exercise the engine's INI writer and reader without replacing player preferences.
    FConfigFile Out,In;
    Out.SetString(ArenaBindingData::Section,ArenaBindingData::Setting,*Saved);
    FString Ini,Read;
    Out.WriteToString(Ini);
    In.ProcessInputFileContents(Ini,TEXT("ArenaBindingsTest.ini"));
    TestTrue(TEXT("Layout found"),In.GetString(ArenaBindingData::Section,ArenaBindingData::Setting,Read));
    FArenaBindings Reloaded;
    Reloaded.Decode(Read);
    TestEqual(TEXT("INI round trip"),Reloaded.Encode(),Saved);

    const FString Defaults=FArenaBindings().Encode();
    auto Reject=[&](const FString& Layout){
        FArenaBindings Copy=Map;
        Copy.Decode(Layout);
        TestEqual(TEXT("Invalid layout resets all actions"),Copy.Encode(),Defaults);
    };
    Reject(FString());
    Reject(Saved.LeftChop(1));
    Reject(Saved+TEXT("|extra"));
    Reject(Saved.Replace(TEXT("v1|"),TEXT("v2|")));
    Reject(Saved.Replace(TEXT("|W:S|"),TEXT("|W:W|")));
    Reject(Saved.Replace(TEXT("|W:S|"),TEXT("|W:Escape|")));
    Reject(Saved.Replace(TEXT("|W:S|"),TEXT("|S:S|")));
    Reject(Saved.Replace(TEXT("|W:S|"),TEXT("|W:MouseScrollUp|")).Replace(TEXT("|One:MouseScrollUp|"),TEXT("|One:S|")));
    return true;
}
#endif
