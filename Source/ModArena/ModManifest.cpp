#include "ModManifest.h"
#include "ArenaModBrowser.h"

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace ModArenaProfiles
{
static bool SafeId(const FString& Id)
{
    if (Id.IsEmpty() || Id.Len()>40) return false;
    for (TCHAR C : Id)
    {
        if (!((C>='a' && C<='z') || (C>='A' && C<='Z') || (C>='0' && C<='9') || C=='_' || C=='-')) return false;
    }
    return true;
}

static bool ExactVersion(const FString& Version)
{
    TArray<FString> Parts;
    Version.ParseIntoArray(Parts,TEXT("."),false);
    if (Parts.Num()!=3) return false;
    for (const FString& Part : Parts)
    {
        if (Part.IsEmpty() || Part.Len()>6 || (Part.Len()>1 && Part[0]=='0')) return false;
        for (TCHAR C : Part) if (C<'0' || C>'9') return false;
    }
    return true;
}

static bool ReadSmallFile(const FString& Path,FString& Text)
{
    int64 Bytes=IFileManager::Get().FileSize(*Path);
    return Bytes>0 && Bytes<=65536 && FFileHelper::LoadFileToString(Text,*Path) && Text.Len()<=65536;
}

static bool Field(const FJsonObject& Obj,const TCHAR* Name,FString& Value)
{
    return Obj.HasTypedField<EJson::String>(Name) && Obj.TryGetStringField(Name,Value)
        && !Value.TrimStartAndEnd().IsEmpty() && Value.Len()<=512;
}

// Own all search state per call. Only a complete, validated result may reach
// FConfigFile. Never pass the source INI or manifest directives to the engine.
struct FResolver
{
    FString Root;
    TArray<FString> Files;
    TSet<FString> Pending;
    TMap<FString,FString> Loaded;
    TMap<FString,FString> Rules;
    TArray<FString> Order;
    FString Error;

    explicit FResolver(const FString& Folder) : Root(Folder)
    {
        IFileManager::Get().FindFiles(Files,*(Root/TEXT("*")),true,false);
        Files.Sort();
    }
    bool Fail(const FString& Reason)
    {
        Error=Reason;
        return false;
    }
    bool Lookup(const FString& Name,FString& Path)
    {
        for (const FString& File : Files)
        {
            if (!Name.Equals(File,ESearchCase::IgnoreCase)) continue;
            if (!Path.IsEmpty()) return Fail(TEXT("Ambiguous case variants of ")+Name);
            Path=Root/File;
        }
        return true;
    }
    bool Merge(const FString& Id)
    {
        FString Path, Text;
        if (!Lookup(Id+TEXT(".ini"),Path)) return false;
        if (!ReadSmallFile(Path,Text)) return Fail(TEXT("Missing, empty or oversized rules file for ")+Id);
        static const TArray<FString> Names={TEXT("Speed"),TEXT("Gravity"),TEXT("JumpSpeed"),TEXT("AirAccel"),
            TEXT("GroundAccel"),TEXT("Friction"),TEXT("Fov"),TEXT("Spray"),TEXT("Goal"),TEXT("BotDelay")};
        TSet<FString> Keys;
        TArray<FString> Lines;
        Text.ParseIntoArrayLines(Lines);
        bool Arena=false;
        for (FString Line : Lines)
        {
            Line.TrimStartAndEndInline();
            if (Line.IsEmpty() || Line.StartsWith(TEXT(";")) || Line.StartsWith(TEXT("#"))) continue;
            if (!Arena && Line.Equals(TEXT("[Arena]"),ESearchCase::IgnoreCase)) { Arena=true; continue; }
            FString Key,Value;
            if (!Arena || !Line.Split(TEXT("="),&Key,&Value)) return Fail(TEXT("Expected [Arena] numeric settings in ")+Id);
            Key.TrimStartAndEndInline();
            Value.TrimStartAndEndInline();
            int32 Index=Names.IndexOfByPredicate([&](const FString& Name){ return Name.Equals(Key,ESearchCase::IgnoreCase); });
            if (Index==INDEX_NONE || Keys.Contains(Names[Index])) return Fail(TEXT("Unknown or duplicate rule in ")+Id+TEXT(": ")+Key.Left(40));
            int32 Digits=0, Dots=0;
            for (TCHAR C : Value)
            {
                if (C>='0' && C<='9') ++Digits;
                else if (C=='.') ++Dots;
                else return Fail(TEXT("Invalid numeric value for ")+Id+TEXT(".")+Key);
            }
            if (!Digits || Dots>1 || Value.Len()>24 || !FMath::IsFinite(FCString::Atof(*Value)))
                return Fail(TEXT("Invalid numeric value for ")+Id+TEXT(".")+Key);
            Keys.Add(Names[Index]);
            Rules.Add(Names[Index],Value);
        }
        if (!Keys.Num()) return Fail(TEXT("No rules in ")+Id);
        return true;
    }
    bool Visit(const FString& Id,const FString& Required)
    {
        if (!SafeId(Id)) return Fail(TEXT("Profile IDs allow 1-40 ASCII letters, digits, underscores and hyphens"));
        const FString Key=Id.ToLower();
        if (Pending.Contains(Key)) return Fail(TEXT("Dependency cycle at ")+Id);
        if (const FString* Seen=Loaded.Find(Key))
            return Required==*Seen || Fail(TEXT("Conflicting version for ")+Id+TEXT(", required ")+Required+TEXT(", found ")+*Seen);
        if (Pending.Num()>=16 || Pending.Num()+Loaded.Num()>=64) return Fail(TEXT("Profile dependency budget exceeded"));
        Pending.Add(Key);
        FString Path,Version;
        if (!Lookup(Id+TEXT(".mod.json"),Path)) return false;
        if (Path.IsEmpty())
        {
            if (!Required.IsEmpty()) return Fail(TEXT("Missing dependency ")+Id+TEXT("@")+Required);
            Version=TEXT("legacy");
        }
        else
        {
            FString Text,Name,Kind,Author,Rights,Entry;
            if (!ReadSmallFile(Path,Text)) return Fail(TEXT("Unreadable or oversized manifest for ")+Id);
            TSharedPtr<FJsonObject> Doc;
            if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Doc) || !Doc.IsValid())
                return Fail(TEXT("Malformed manifest for ")+Id);
            double Api=0;
            if (!Doc->HasTypedField<EJson::Number>(TEXT("api")) || !Doc->TryGetNumberField(TEXT("api"),Api) || Api!=1.0)
                return Fail(TEXT("Unsupported API for ")+Id+TEXT(", expected 1"));
            const TArray<TSharedPtr<FJsonValue>>* Deps=nullptr;
            if (!Field(*Doc,TEXT("id"),Name) || !Name.Equals(Id,ESearchCase::IgnoreCase)
                || !Field(*Doc,TEXT("version"),Version) || !ExactVersion(Version)
                || !Field(*Doc,TEXT("kind"),Kind) || !Field(*Doc,TEXT("author"),Author)
                || !Field(*Doc,TEXT("rights"),Rights) || !Field(*Doc,TEXT("entry"),Entry)
                || !Doc->TryGetArrayField(TEXT("dependencies"),Deps) || !Deps || Deps->Num()>16
                || Doc->Values.Num()!=8) return Fail(TEXT("Invalid manifest fields for ")+Id);
            if (!Kind.Equals(TEXT("rules"),ESearchCase::CaseSensitive))
                return Fail(TEXT("Unsupported kind for ")+Id+TEXT(". Content and native plugins require separate trusted installation"));
            if (!Entry.Equals(Name+TEXT(".ini"),ESearchCase::CaseSensitive)) return Fail(TEXT("Invalid rules entry for ")+Id);
            if (!Required.IsEmpty() && Required!=Version)
                return Fail(TEXT("Version mismatch for ")+Id+TEXT(", required ")+Required+TEXT(", found ")+Version);
            TSet<FString> Unique;
            for (const TSharedPtr<FJsonValue>& Item : *Deps)
            {
                const TSharedPtr<FJsonObject>* Dep=nullptr;
                FString Child,Pin;
                if (!Item.IsValid() || !Item->TryGetObject(Dep) || !Dep || !Dep->IsValid() || (*Dep)->Values.Num()!=2
                    || !Field(**Dep,TEXT("id"),Child) || !SafeId(Child)
                    || !Field(**Dep,TEXT("version"),Pin) || !ExactVersion(Pin)
                    || Unique.Contains(Child.ToLower())) return Fail(TEXT("Invalid or duplicate dependency in ")+Id);
                Unique.Add(Child.ToLower());
                if (!Visit(Child,Pin)) return false;
            }
        }
        if (!Merge(Id)) return false;
        Loaded.Add(Key,Version);
        Pending.Remove(Key);
        Order.Add(Key+TEXT("@")+Version);
        return true;
    }
    FString CanonicalIni() const
    {
        TArray<FString> Keys;
        Rules.GetKeys(Keys);
        Keys.Sort();
        FString Result=TEXT("[Arena]\n");
        for (const FString& Key : Keys) Result+=Key+TEXT("=")+Rules.FindChecked(Key)+TEXT("\n");
        return Result;
    }
};

static void SelfTest(const FString& Root)
{
    struct FCase { const TCHAR* Id; const TCHAR* Reason; };
    const FCase Cases[]={
        {TEXT("Missing"),TEXT("Missing dependency")}, {TEXT("Future"),TEXT("Unsupported API")},
        {TEXT("LoopA"),TEXT("Dependency cycle")}, {TEXT("BadPin"),TEXT("Version mismatch")},
        {TEXT("NoIni"),TEXT("rules file")}, {TEXT("Escape"),TEXT("Invalid rules entry")},
        {TEXT("Native"),TEXT("Unsupported kind")}, {TEXT("Content"),TEXT("Unsupported kind")},
        {TEXT("../Foundry"),TEXT("Profile IDs")}, {TEXT("BadValue"),TEXT("Invalid numeric")},
        {TEXT("Duplicate"),TEXT("duplicate dependency")}
    };
    int32 Failed=0;
    for (const FCase& Case : Cases)
    {
        FResolver Check(Root);
        if (Check.Visit(Case.Id,FString()) || !Check.Error.Contains(Case.Reason))
        {
            ++Failed;
            UE_LOG(LogTemp,Error,TEXT("MOD self-test unexpected result for %s: %s"),Case.Id,*Check.Error);
        }
    }
    FResolver Chain(Root);
    if (!Chain.Visit(TEXT("DIAMOND"),FString()) || Chain.CanonicalIni()!=TEXT("[Arena]\nGoal=21\nGravity=2.05\nSpeed=1000\n")
        || FString::Join(Chain.Order,TEXT(","))!=TEXT("base@1.0.0,left@1.0.0,right@1.0.0,diamond@1.0.0"))
    {
        ++Failed;
        UE_LOG(LogTemp,Error,TEXT("MOD self-test diamond failed %s"),*Chain.Error);
    }
    FResolver Legacy(Root);
    if (!Legacy.Visit(TEXT("legacy"),FString()) || Legacy.CanonicalIni()!=TEXT("[Arena]\nGoal=5\n"))
    {
        ++Failed;
        UE_LOG(LogTemp,Error,TEXT("MOD self-test legacy failed %s"),*Legacy.Error);
    }
    UE_LOG(LogTemp,Display,TEXT("MOD self-test cases=13 failed=%d"),Failed);
}
}

bool FModManifest::Resolve(const FString& Profile,FString& OutIni,FString& OutSummary,FString& OutError,FString* OutCommunityPin,FArenaCommunityPlan* OutPlan)
{
    if(OutPlan) OutPlan->Packages.Reset();
    if(OutCommunityPin) OutCommunityPin->Reset();
    OutIni.Reset();
    OutSummary.Reset();
    OutError.Reset();
    if(Profile.StartsWith(TEXT("Community_"))) return FModBrowser::Resolve(Profile.Mid(10),OutIni,OutSummary,OutError,OutCommunityPin,OutPlan);
    const FString Root=FPaths::ProjectDir()/TEXT("Mods");
    if (FParse::Param(FCommandLine::Get(),TEXT("ModSelfTest"))) ModArenaProfiles::SelfTest(Root/TEXT("Examples"));
    ModArenaProfiles::FResolver Resolver(Root);
    if (!Resolver.Visit(Profile,FString()))
    {
        OutError=Resolver.Error;
        return false;
    }
    OutIni=Resolver.CanonicalIni();
    OutSummary=FString::Join(Resolver.Order,TEXT(" -> "))+TEXT(" rules=")+FMD5::HashAnsiString(*OutIni);
    return true;
}
