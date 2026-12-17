#include "ArenaModBrowser.h"
#include "ArenaCatalog.h"
#include "ArenaSlotArt.h"
#include "ArenaResources.h"
#include "ArenaIntervals.h"
#include "ModManifest.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Hash/Blake3.h"
#include "HAL/CriticalSection.h"
#include "Misc/ScopeExit.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace CommunityProfiles
{
constexpr int32 MaxBytes=65536;
constexpr TCHAR Suffix[]=TEXT(".profile.json");

#if WITH_DEV_AUTOMATION_TESTS
static FString TestFolder;
#endif

static FString Folder()
{
#if WITH_DEV_AUTOMATION_TESTS
    if(!TestFolder.IsEmpty()) return TestFolder;
#endif
    return FPaths::ProjectSavedDir()/TEXT("CommunityMods");
}

static bool Segment(const FString& Part,bool Dots)
{
    if(Part.IsEmpty() || Part.Len()>128 || Part.StartsWith(TEXT(".")) || Part.EndsWith(TEXT(".")) ||
        Part.Contains(TEXT(".."))) return false;
    for(TCHAR C:Part){
        if((C>='A' && C<='Z') || (C>='a' && C<='z') || (C>='0' && C<='9') ||
            C=='-' || C=='_' || (Dots && C=='.')) continue;
        return false;
    }
    return true;
}

static bool SafeId(const FString& Id)
{
    if(Id.Len()>40 || !Segment(Id,false) || Id.StartsWith(TEXT("Community_"))) return false;
    const FString Upper=Id.ToUpper();
    if(Upper=="CON" || Upper=="PRN" || Upper=="AUX" || Upper=="NUL" ||
       Upper=="FOUNDRY" || Upper=="ORBIT" || Upper=="SURGE" || Upper=="SALTRUN") return false;
    if(Upper.Len()==4 && (Upper.StartsWith(TEXT("COM")) || Upper.StartsWith(TEXT("LPT"))) &&
        FChar::IsDigit(Upper[3])) return false;
    return true;
}

// Build a fresh HTTPS URL from allowlisted path components. Never forward
// credentials, host, query parameters or fragments from a pasted URL.
static bool RawUrl(FString Input,FString& Raw)
{
    Raw.Reset();
    Input.TrimStartAndEndInline();
    if(Input.Len()>1024 || !Input.RemoveFromStart(TEXT("https://github.com/"),ESearchCase::IgnoreCase)) return false;
    Input.RemoveFromEnd(TEXT("/"));
    TArray<FString> Parts;
    Input.ParseIntoArray(Parts,TEXT("/"),false);
    if(Parts.Num()<2 || Parts.Num()>20 || Parts[0].Len()>39 || !Segment(Parts[0],false)) return false;
    if(Parts.Num()==2) Parts[1].RemoveFromEnd(TEXT(".git"));
    for(int32 I=1;I<Parts.Num();++I) if(!Segment(Parts[I],true)) return false;
    if(Parts.Num()==2){
        Parts.Append({TEXT("HEAD"),TEXT("modarena.json")});
    }else{
        if(Parts.Num()<5 || Parts[2]!="blob" || !Parts.Last().EndsWith(TEXT(".json"))) return false;
        Parts.RemoveAt(2);
    }
    Raw=TEXT("https://raw.githubusercontent.com/")+FString::Join(Parts,TEXT("/"));
    return true;
}

static bool Version(const FString& Text)
{
    TArray<FString> Parts;
    Text.ParseIntoArray(Parts,TEXT("."),false);
    if(Parts.Num()!=3) return false;
    for(const auto& Part:Parts){
        if(Part.IsEmpty() || Part.Len()>6 || (Part.Len()>1 && Part[0]=='0')) return false;
        for(TCHAR C:Part) if(C<'0' || C>'9') return false;
    }
    return true;
}

static bool TextField(const FJsonObject& Obj,const TCHAR* Name,FString& Value)
{
    if(!Obj.HasTypedField<EJson::String>(Name) || !Obj.TryGetStringField(Name,Value) ||
       Value.TrimStartAndEnd().IsEmpty() || Value.Len()>512) return false;
    for(TCHAR C:Value){
        if(C<32 || C==127 || (C>=0x2028 && C<=0x202e) || (C>=0x2066 && C<=0x2069)) return false;
    }
    return true;
}

// A JSON object normally collapses duplicate keys. Reject those before
// deserialization and retain decimal spellings for the canonical rules hash.
static bool ReadTokens(const FString& Text,TMap<FString,FString>& Literals)
{
    TArray<TSet<FString>> Keys;
    auto Reader=TJsonReaderFactory<>::Create(Text);
    EJsonNotation Token;
    while(Reader->ReadNext(Token)){
        if(Token==EJsonNotation::Error) return false;
        if(Token==EJsonNotation::ObjectEnd || Token==EJsonNotation::ArrayEnd){
            if(Keys.IsEmpty()) return false;
            Keys.Pop();
            continue;
        }
        const FString& Name=Reader->GetIdentifier();
        if(!Keys.IsEmpty() && !Name.IsEmpty()){
            for(const TCHAR* Field:{TEXT("resources"),TEXT("charges"),TEXT("seconds"),TEXT("intervals"),TEXT("primaryMs"),TEXT("alternateMs")})
                if(Name.Equals(Field,ESearchCase::IgnoreCase) && !Name.Equals(Field,ESearchCase::CaseSensitive)) return false;
            if(Keys.Last().Contains(Name)) return false;
            Keys.Last().Add(Name);
        }
        if(Token==EJsonNotation::ObjectStart || Token==EJsonNotation::ArrayStart){
            if(Keys.Num()>=4) return false;
            Keys.AddDefaulted();
        }else if(Token==EJsonNotation::Number){
            const FString Literal=Reader->GetValueAsNumberString();
            if(Literal.IsEmpty() || Literal.Len()>24) return false;
            for(TCHAR C:Literal) if((C<'0' || C>'9') && C!='.') return false;
            // The same field recurs in each resource row. Check every token
            // before a later row replaces its spelling in Literals.
            if((Name=="charges" || Name=="seconds") &&
                (Literal.Len()>2 || Literal.Contains(TEXT(".")) || (Literal.Len()>1 && Literal[0]=='0'))) return false;
            if((Name=="primaryMs" || Name=="alternateMs") &&
                (Literal.Len()>4 || Literal.Contains(TEXT(".")) || Literal[0]=='0')) return false;
            Literals.Add(Name,Literal);
        }
    }
    return Keys.IsEmpty() && Reader->GetErrorMessage().IsEmpty();
}

struct FRecipe;
static bool Inherit(const FString& Name,const FString& Required,const TArray<FString>& Trail,
    FRecipe& Child,FString& Base,FString& Error);

// Snapshot the same verified dependencies that supplied the effective rules.
// Only the review screen needs these local details. Never send them to peers.
struct FBaseReview
{
    FString Identity,Origin,Author,Rights,Receipt,Peer;
    bool Managed=false;
};

struct FRecipe
{
    FString Id,Pin,Author,Rights,Ini,Summary;
    FString Parent,ParentPin;
    FString CatalogSelection,CatalogDigest,CatalogArt,CatalogResources,CatalogIntervals;
    uint16 CatalogMask=0;
    TArray<FBaseReview> Chain;

    bool ReadCatalog(const FJsonObject& Doc,FString& Error,int32 Api)
    {
        Error=Api==5?TEXT("API 5 needs artwork, resources and action intervals."):
            Api==4?TEXT("API 4 requires actions, HUD art and resources."):
            Api==3?TEXT("API 3 needs arena@1 actions and HUD art."):TEXT("API 2 requires an arena@1 catalog with actions.");
        const TSharedPtr<FJsonObject>* Catalog=nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Actions=nullptr;
        FString CatalogVersion;
        if(!Doc.TryGetObjectField(TEXT("catalog"),Catalog) || !Catalog || !Catalog->IsValid() ||
           (*Catalog)->Values.Num()!=Api || !TextField(**Catalog,TEXT("version"),CatalogVersion) ||
           !CatalogVersion.Equals(TEXT("arena@1"),ESearchCase::CaseSensitive) ||
           !(*Catalog)->TryGetArrayField(TEXT("actions"),Actions) || !Actions) return false;

        Error=TEXT("Select 2 to 8 different stock actions in order, starting with pulse.");
        if(Actions->Num()<2 || Actions->Num()>=ArenaCatalog::Size) return false;
        int32 Next=0;
        CatalogSelection=CatalogVersion;
        for(const auto& Item:*Actions){
            if(!Item.IsValid() || Item->Type!=EJson::String) return false;
            const FString IdValue=Item->AsString();
            while(Next<ArenaCatalog::Size && !IdValue.Equals(ArenaCatalog::Base[Next].Action,ESearchCase::CaseSensitive)) ++Next;
            if(Next==ArenaCatalog::Size || (!CatalogMask && Next!=0)) return false;
            CatalogMask|=uint16(1u<<Next);
            CatalogSelection+=TEXT("|")+IdValue;
            ++Next;
        }
        if(Api>=3){
            Error=TEXT("Provide one name, RGB accent and bitmap per action.");
            const TArray<TSharedPtr<FJsonValue>>* Art=nullptr;
            if(!(*Catalog)->TryGetArrayField(TEXT("art"),Art) || !Art || Art->Num()!=Actions->Num()) return false;
            for(const auto& Value:*Art){
                const TSharedPtr<FJsonObject>* Row=nullptr;
                FString Name,RGB,Icon;
                if(!Value || !Value->TryGetObject(Row) || !Row || !Row->IsValid() || (*Row)->Values.Num()!=3 ||
                   !TextField(**Row,TEXT("name"),Name) || !TextField(**Row,TEXT("rgb"),RGB) ||
                   !TextField(**Row,TEXT("icon"),Icon) || Name.Len()>10 || RGB.Len()!=6 || Icon.Len()!=16 ||
                   Name.Contains(TEXT(":")) || Name.Contains(TEXT("|"))) return false;
                if(!CatalogArt.IsEmpty()) CatalogArt+=TEXT("|");
                CatalogArt+=Name+TEXT(":")+RGB+TEXT(":")+Icon;
            }
            Error=TEXT("Use distinct HUD names and icons with bright RGB accents.");
            if(!ArenaSlotArt::Valid(CatalogArt,CatalogMask)) return false;
        }
        if(Api>=4){
            Error=TEXT("Provide one resource row per selected action.");
            const TArray<TSharedPtr<FJsonValue>>* Resources=nullptr;
            if(!(*Catalog)->TryGetArrayField(TEXT("resources"),Resources) || !Resources ||
               Resources->Num()!=Actions->Num()) return false;
            Error=TEXT("Use integers for charges and seconds.");
            for(const auto& Value:*Resources){
                const TSharedPtr<FJsonObject>* Row=nullptr;
                int32 Charges=0,Seconds=0;
                if(!Value || !Value->TryGetObject(Row) || !Row || !Row->IsValid() || (*Row)->Values.Num()!=2 ||
                   !(*Row)->HasTypedField<EJson::Number>(TEXT("charges")) || !(*Row)->HasTypedField<EJson::Number>(TEXT("seconds")) ||
                   !(*Row)->TryGetNumberField(TEXT("charges"),Charges) || !(*Row)->TryGetNumberField(TEXT("seconds"),Seconds))
                    return false;
                if(!CatalogResources.IsEmpty()) CatalogResources+=TEXT("|");
                CatalogResources+=FString::Printf(TEXT("%d:%d"),Charges,Seconds);
            }
            Error=TEXT("Check starter, charge and respawn limits.");
            if(!ArenaResources::Valid(CatalogResources,CatalogMask)) return false;
        }
        if(Api==5){
            Error=TEXT("Supply primaryMs and alternateMs for every action (80 to 3000 ms).");
            const TArray<TSharedPtr<FJsonValue>>* Intervals=nullptr;
            if(!(*Catalog)->TryGetArrayField(TEXT("intervals"),Intervals) || !Intervals ||
               Intervals->Num()!=Actions->Num()) return false;
            for(const auto& Value:*Intervals){
                const TSharedPtr<FJsonObject>* Row=nullptr;
                int32 Primary=0,Alternate=0;
                if(!Value || !Value->TryGetObject(Row) || !Row || !Row->IsValid() || (*Row)->Values.Num()!=2 ||
                   !(*Row)->HasTypedField<EJson::Number>(TEXT("primaryMs")) ||
                   !(*Row)->HasTypedField<EJson::Number>(TEXT("alternateMs")) ||
                   !(*Row)->TryGetNumberField(TEXT("primaryMs"),Primary) ||
                   !(*Row)->TryGetNumberField(TEXT("alternateMs"),Alternate)) return false;
                if(!CatalogIntervals.IsEmpty()) CatalogIntervals+=TEXT("|");
                CatalogIntervals+=FString::Printf(TEXT("%d:%d"),Primary,Alternate);
            }
            TArray<int32> Verified;
            if(!ArenaIntervals::Parse(CatalogIntervals,CatalogMask,Verified)) return false;
        }
        CatalogDigest=ArenaCatalog::Digest(TEXT("arena")).ToLower();
        if(CatalogDigest.Len()!=64){Error=TEXT("The stock arena catalog is unavailable.");return false;}
        return true;
    }

    bool Parse(const FString& Text,FString& Error,TArray<FString> Trail={})
    {
        *this=FRecipe{};
        Error=TEXT("Expected an API 1 to 5 recipe with unique fields.");
        if(Text.IsEmpty() || Text.Len()>MaxBytes || FTCHARToUTF8(*Text,Text.Len()).Length()>MaxBytes) return false;
        for(TCHAR C:Text) if(!C) return false;
        TMap<FString,FString> Literals;
        if(!ReadTokens(Text,Literals)) return false;
        TSharedPtr<FJsonObject> Doc;
        if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Doc) || !Doc ||
           !Doc->HasTypedField<EJson::Number>(TEXT("api"))) return false;
        const double Api=Doc->GetNumberField(TEXT("api"));
        if(Api==2. || Api==3. || Api==4. || Api==5.){
            if(!Trail.IsEmpty()){Error=TEXT("Catalog recipes must be the last profile in the chain.");return false;}
            if(Api>=4. && Literals.FindRef(TEXT("api"))!=FString::FromInt(int32(Api))) return false;
            if(Doc->Values.Num()!=8 || !ReadCatalog(*Doc,Error,int32(Api))) return false;
        }else if(Api!=1. || Doc->Values.Num()!=7) return false;
        Error=TEXT("Check the profile ID, exact version, author and rights. Built-in IDs are reserved.");
        if(!TextField(*Doc,TEXT("id"),Id) || !SafeId(Id) || !TextField(*Doc,TEXT("version"),Pin) ||
           !Version(Pin) || !TextField(*Doc,TEXT("author"),Author) || !TextField(*Doc,TEXT("rights"),Rights)) return false;

        Error=TEXT("A rules chain permits four community profiles and no cycles.");
        if(Trail.Num()>=4 || Trail.Contains(Id.ToLower())) return false;
        Trail.Add(Id.ToLower());
        Error=TEXT("Use at most one base profile with its exact version.");
        const TArray<TSharedPtr<FJsonValue>>* Dependencies=nullptr;
        if(!Doc->TryGetArrayField(TEXT("dependencies"),Dependencies) || !Dependencies || Dependencies->Num()>1) return false;
        TMap<FString,FString> Rules;
        if(!Dependencies->IsEmpty()){
            const TSharedPtr<FJsonObject>* Dep=nullptr;
            FString Name,Required;
            if(!(*Dependencies)[0]->TryGetObject(Dep) || !Dep || !Dep->IsValid() || (*Dep)->Values.Num()!=2 ||
               !TextField(**Dep,TEXT("id"),Name) || !TextField(**Dep,TEXT("version"),Required) ||
               !Version(Required)) return false;
            FString Base;
            if(!Inherit(Name,Required,Trail,*this,Base,Error)) return false;
            if(CatalogMask) for(const FBaseReview& Item:Chain){
                if(!Item.Peer.IsEmpty() && !Item.Managed){
                    Error=TEXT("Install ")+Item.Identity+TEXT(" through Mods before reviewing a catalog.");
                    return false;
                }
            }
            TArray<FString> Lines;
            Base.ParseIntoArrayLines(Lines);
            for(const auto& Line:Lines){
                FString Key,Value;
                if(Line.Split(TEXT("="),&Key,&Value)) Rules.Add(Key,Value);
            }
        }

        Error=TEXT("Only the ten numeric Arena rules are supported.");
        const TSharedPtr<FJsonObject>* Settings=nullptr;
        if(!Doc->TryGetObjectField(TEXT("rules"),Settings) || !Settings || !Settings->IsValid() ||
           (*Settings)->Values.IsEmpty()) return false;
        struct FLimit { const TCHAR* Key; double Min,Max; };
        static const FLimit Limits[]={
            {TEXT("Speed"),350,1600},{TEXT("Gravity"),.5,4},{TEXT("JumpSpeed"),300,1100},
            {TEXT("AirAccel"),.2,6},{TEXT("GroundAccel"),3,25},{TEXT("Friction"),1,12},
            {TEXT("Fov"),80,125},{TEXT("Spray"),.1,3},{TEXT("Goal"),1,99},{TEXT("BotDelay"),.7,8}
        };
        for(const auto& Item:(*Settings)->Values){
            const FString Name(Item.Key.ToView());
            const FLimit* Limit=nullptr;
            for(const auto& Candidate:Limits) if(Name.Equals(Candidate.Key,ESearchCase::CaseSensitive)){Limit=&Candidate;break;}
            if(!Limit || Item.Value->Type!=EJson::Number || !Literals.Contains(Name)) return false;
            const double Value=Item.Value->AsNumber();
            if(!FMath::IsFinite(Value) || Value<Limit->Min || Value>Limit->Max ||
                (Name=="Goal" && Value!=FMath::FloorToDouble(Value))){
                Error=TEXT("Invalid range or precision for ")+Name+TEXT(".");
                return false;
            }
            Rules.Add(Name,Literals.FindChecked(Name));
        }
        TArray<FString> Names;
        Rules.GetKeys(Names);
        Names.Sort();
        Ini=TEXT("[Arena]\n");
        for(const FString& Key:Names) Ini+=Key+TEXT("=")+Rules.FindChecked(Key)+TEXT("\n");
        if(CatalogMask) Ini+=FString::Printf(TEXT("CatalogMask=%d\n"),int32(CatalogMask));
        if(!CatalogArt.IsEmpty()) Ini+=TEXT("CatalogArt=")+CatalogArt+TEXT("\n");
        if(!CatalogResources.IsEmpty()) Ini+=TEXT("CatalogResources=")+CatalogResources+TEXT("\n");
        if(!CatalogIntervals.IsEmpty()) Ini+=TEXT("CatalogIntervals=")+CatalogIntervals+TEXT("\n");
        Summary+=TEXT("community_")+Id.ToLower()+TEXT("@")+Pin+TEXT(" rules=")+FMD5::HashAnsiString(*Ini);
        Error.Reset();
        return true;
    }
};

struct FBody
{
    TArray<uint8> Bytes;
    bool Overflow=false;
    void Append(const void* Data,int64& Count)
    {
        if(Overflow || Count<0 || Count>MaxBytes-Bytes.Num()){
            Overflow=true;
            Count=0;
            return;
        }
        if(Count) Bytes.Append(static_cast<const uint8*>(Data),int32(Count));
    }
    bool Decode(FString& Out) const
    {
        if(Overflow || Bytes.IsEmpty() || Bytes.Contains(0)) return false;
        int32 Start=Bytes.Num()>=3 && Bytes[0]==0xef && Bytes[1]==0xbb && Bytes[2]==0xbf?3:0;
        if(Start==Bytes.Num()) return false;
        FUTF8ToTCHAR Decoded(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()+Start),Bytes.Num()-Start);
        Out=FString(Decoded.Length(),Decoded.Get());
        const FTCHARToUTF8 Check(*Out);
        return Check.Length()==Bytes.Num()-Start && FMemory::Memcmp(Check.Get(),Bytes.GetData()+Start,Check.Length())==0;
    }
};

static bool PathFor(const FString& Id,FString& Path)
{
    if(!SafeId(Id) || IFileManager::Get().IsSymlink(*Folder())) return false;
    Path=Folder()/(Id+Suffix);
    return !IFileManager::Get().IsSymlink(*Path);
}

#include "ArenaRecipeStore.inl"

// A replicated FName can have a different spelling on the two machines.
// Use the actual filename for receipt checks, including on case-sensitive hosts.
static bool InstalledId(const FString& Id,FString& Actual,FString& Error)
{
    Error=TEXT("Missing or unsafe community profile.");
    if(!SafeId(Id) || IFileManager::Get().IsSymlink(*Folder())) return false;
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files,*(Folder()/(FString(TEXT("*"))+Suffix)),true,false);
    const FString Wanted=Id+Suffix;
    for(const FString& File:Files){
        if(!File.Equals(Wanted,ESearchCase::IgnoreCase)) continue;
        if(!Actual.IsEmpty()){
            Error=TEXT("Ambiguous case variants of community profile ")+Id;
            return false;
        }
        Actual=File.Left(Id.Len());
    }
    return !Actual.IsEmpty();
}

static FString PeerPin(const FRevision& Revision)
{
    // Unlike the receipt, this binds the reviewed recipe (including exact
    // metadata and dependencies) and its sorted effective rules, regardless
    // of download location, installation history or checkout line endings.
    FString Recipe=Revision.Text.Replace(TEXT("\r\n"),TEXT("\n"));
    Recipe.ReplaceInline(TEXT("\r"),TEXT("\n"));
    Recipe.TrimEndInline();
    FString Prefix=Revision.Rules.ParentPin.IsEmpty()?FString(TEXT("ModArena.community.v1\n")):
        TEXT("ModArena.community.chain.v1\n")+Revision.Rules.ParentPin+TEXT("\n");
    if(Revision.Rules.CatalogMask){
        const TCHAR* Domain=!Revision.Rules.CatalogIntervals.IsEmpty()?TEXT("ModArena.catalog.v5\n"):
            !Revision.Rules.CatalogResources.IsEmpty()?TEXT("ModArena.catalog.v4\n"):
            Revision.Rules.CatalogArt.IsEmpty()?TEXT("ModArena.catalog.v2\n"):TEXT("ModArena.catalog.v3\n");
        Prefix=Domain+Revision.Rules.CatalogSelection+TEXT("\n")+
            Revision.Rules.CatalogDigest+TEXT("\n")+Prefix;
    }
    return FRevision::Fingerprint(Prefix+Revision.Rules.Ini+TEXT("\n")+Recipe).ToLower();
}

static bool Inherit(const FString& Name,const FString& Required,const TArray<FString>& Trail,
    FRecipe& Child,FString& Base,FString& Error)
{
    if(Name.Equals(TEXT("Foundry"),ESearchCase::IgnoreCase)){
        FString Info,Reason;
        Error=TEXT("Only bundled Foundry 1.0.0 is supported.");
        if(Required!="1.0.0" || !FModManifest::Resolve(TEXT("Foundry"),Base,Info,Reason) ||
            !Info.StartsWith(TEXT("foundry@1.0.0 rules="))) return false;
        Child.Parent=TEXT("Foundry");
        Child.Chain.Add(FBaseReview{TEXT("Foundry@1.0.0"),TEXT("bundled"),{},{},{},{},false});
        Child.Summary=TEXT("foundry@1.0.0 -> ");
        return true;
    }
    if(!SafeId(Name)) return false;
    Error=TEXT("A rules chain permits four community profiles and no cycles.");
    if(Trail.Num()>=4 || Trail.Contains(Name.ToLower())) return false;
    FHistory Parent;
    FString Actual,Reason;
    Error=TEXT("Requires ")+Name+TEXT("@")+Required+TEXT(". Install that version in Mods first.");
    if(!InstalledId(Name,Actual,Reason) || !Parent.Open(Actual,Reason,Trail) || !Parent.Exists ||
       Parent.Current.Rules.Pin!=Required) return false;
    const auto& Rules=Parent.Current.Rules;
    Child.Parent=Rules.Id;
    Child.ParentPin=PeerPin(Parent.Current);
    Child.Chain=Rules.Chain;
    Child.Chain.Add(FBaseReview{Rules.Id+TEXT("@")+Required,Parent.Current.Origin,Rules.Author,
        Rules.Rights,Parent.Current.Hash,Child.ParentPin,Parent.Managed});
    Child.Summary=Rules.Summary.Left(Rules.Summary.Find(TEXT(" rules=")))+TEXT(" -> ");
    Base=Rules.Ini;
    return true;
}

// Peer pins deliberately ignore origin and line endings. Before accepting a
// local review, bind every ancestor's exact bytes and source as well. This
// leaves both the on-disk receipt format and network compatibility unchanged.
static FString ReviewPin(const FRevision& Revision)
{
    if(Revision.Rules.ParentPin.IsEmpty()) return Revision.Hash;
    FString Payload=TEXT("ModArena.review.v1\n")+Revision.Hash;
    for(const FBaseReview& Item:Revision.Rules.Chain){
        if(!Item.Receipt.IsEmpty()) Payload+=TEXT("\n")+Item.Receipt;
    }
    return FRevision::Fingerprint(Payload);
}

// Only compare numeric settings emitted by FRecipe. A missing setting falls
// back to the game default, so removed overrides matter as much as new ones.
static TArray<FString> RuleChanges(const FString& Before,const FString& After)
{
    TMap<FString,FString> Old,New;
    TArray<FString> Names,Changes;
    auto Collect=[&](const FString& Ini,TMap<FString,FString>& Rules){
        TArray<FString> Lines;
        Ini.ParseIntoArrayLines(Lines);
        for(const FString& Line:Lines){
            FString Key,Value;
            if(Line.Split(TEXT("="),&Key,&Value) && Key!=TEXT("CatalogArt") && Key!=TEXT("CatalogResources") && Key!=TEXT("CatalogIntervals")){
                Rules.Add(Key,Value);
                Names.AddUnique(Key);
            }
        }
    };
    Collect(Before,Old);
    Collect(After,New);
    Names.Sort();
    for(const FString& Key:Names){
        const FString A=Old.Contains(Key)?Old.FindChecked(Key):FString(TEXT("default"));
        const FString B=New.Contains(Key)?New.FindChecked(Key):FString(TEXT("default"));
        if(A!=B) Changes.Add(Key+TEXT("   ")+A+TEXT(" -> ")+B);
    }
    return Changes;
}

// Run inside the same writer lock as publication and removal. A new child
// might have been installed while a parent upgrade was under review.
static bool InUse(const FString& Id,FString& Reason)
{
    TArray<FString> Names;
    IFileManager::Get().FindFiles(Names,*(Folder()/(FString(TEXT("*"))+Suffix)),true,false);
    for(const auto& Name:Names){
        const FString Other=Name.LeftChop(UE_ARRAY_COUNT(Suffix)-1);
        if(Other.Equals(Id,ESearchCase::IgnoreCase)) continue;
        FHistory H;
        FString Error;
        if(H.Open(Other,Error) && H.Exists && H.Current.Rules.Parent.Equals(Id,ESearchCase::IgnoreCase)){
            Reason=Other+TEXT(" requires ")+Id+TEXT(". Update or remove ")+Other+TEXT(" first.");
            return true;
        }
    }
    return false;
}
}

FString FArenaCommunityPlan::ParentPins() const
{
    FString Result;
    for(int32 I=0;I+1<Packages.Num();++I){
        if(I) Result+=TEXT("-");
        Result+=Packages[I].Peer;
    }
    return Result;
}

FString FArenaCommunityPlan::Mismatch(const FString& OfferedParents) const
{
    // Only the complete leaf fingerprint authorizes a join. Shorter offers
    // and previous revisions of the client can only affect the suggestion.
    TArray<FString> Offered;
    if(OfferedParents.Len()<=194) OfferedParents.ParseIntoArray(Offered,TEXT("-"),false);
    for(int32 I=0;I<Packages.Num();++I){
        if(I+1==Packages.Num() || !Offered.IsValidIndex(I) ||
            !Offered[I].Equals(Packages[I].Peer,ESearchCase::CaseSensitive))
            return TEXT("Open Mods for ")+Packages[I].Identity+TEXT(". Retry.");
    }
    return TEXT("Community rules unavailable on this host.");
}

bool FArenaCommunityPlan::IsMismatch(const FString& Message)
{
    // Never render arbitrary network errors or use them as a local path.
    if(Message.Len()>83) return false;
    FString Value=Message,Name,Version;
    return Value.RemoveFromStart(TEXT("Open Mods for "),ESearchCase::CaseSensitive) &&
        Value.RemoveFromEnd(TEXT(". Retry."),ESearchCase::CaseSensitive) &&
        Value.Split(TEXT("@"),&Name,&Version) &&
        CommunityProfiles::SafeId(Name) && CommunityProfiles::Version(Version);
}

bool FArenaCommunityPlan::HostRequested(const TCHAR* Args)
{
    return FCString::Stristr(Args,TEXT("-ArenaHostReceipt="))!=nullptr ||
        FParse::Param(Args,TEXT("ArenaHostReceipt"));
}

bool FArenaCommunityPlan::MatchesHost(const TCHAR* Args) const
{
    if(Packages.IsEmpty() || Packages.Num()>4) return false;
    const TCHAR* Marker=TEXT("-ArenaHostReceipt=");
    const TCHAR* First=FCString::Stristr(Args,Marker);
    if(!First || FCString::Stristr(First+FCString::Strlen(Marker),Marker)) return false;
    FString Requested,Approved;
    if(!FParse::Value(Args,Marker,Requested,false)) return false;
    for(const FPackage& Part:Packages){
        if(Part.Receipt.Len()!=64) return false;
        if(!Approved.IsEmpty()) Approved+=TEXT(",");
        Approved+=Part.Receipt;
    }
    return Requested.Equals(Approved,ESearchCase::CaseSensitive);
}

#include "ArenaLocalRecipes.inl"

void FModBrowser::Refresh()
{
    using namespace CommunityProfiles;
    Installed.Reset();
    Inactive.Reset();
    InactiveReasons.Reset();
    Reviewable.Reset();
    GitHubSources.Reset();
    SourceStamps.Reset();
    Versions.Reset();
    Previous.Reset();
    if(IFileManager::Get().IsSymlink(*Folder())) return;
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files,*(Folder()/(FString(TEXT("*"))+Suffix)),true,false);
    Files.Sort();
    for(const auto& File:Files){
        const FString Id=File.LeftChop(UE_ARRAY_COUNT(Suffix)-1);
        FHistory H;
        FString Error;
        if(H.Open(Id,Error) && H.Exists){
            const auto& Choice=H.Current.Rules;
            Installed.Add(Choice.Id);
            Versions.Add(Choice.Id,Choice.Pin);
            FString Raw;
            if(H.Managed && RawUrl(H.Current.Origin,Raw)){
                GitHubSources.Add(Choice.Id,H.Current.Origin);
                SourceStamps.Add(Choice.Id,H.Current.Stamp());
            }
            if(!H.Prior.Hash.IsEmpty()) Previous.Add(Choice.Id,H.Prior.Rules.Pin);
        }else if(SafeId(Id)){
            Inactive.Add(Id);
            if(H.Stale) Reviewable.Add(Id);
            if(!H.Stale && !Error.StartsWith(TEXT("Requires "))) Error=TEXT("Damaged or unsupported. Restore original files.");
            InactiveReasons.Add(Id,Error);
        }
    }
    // An interrupted write can leave receipts without a discovery file.
    // Never promote an orphaned receipt to an installed profile.
    for(const TCHAR* Ext:{TEXT(".pin"),TEXT(".a"),TEXT(".b")}){
        Files.Reset();
        IFileManager::Get().FindFiles(Files,*(Folder()/(FString(TEXT("*"))+Suffix+Ext)),true,false);
        for(const FString& File:Files){
            const FString Id=File.LeftChop(UE_ARRAY_COUNT(Suffix)-1+FCString::Strlen(Ext));
            FString Path;
            if(PathFor(Id,Path) && !IFileManager::Get().FileExists(*Path)){
                Inactive.AddUnique(Id);
                InactiveReasons.Add(Id,TEXT("Missing recipe. Restore the original file."));
            }
        }
    }
    Inactive.Sort();
}

void FModBrowser::Cancel()
{
    ++Serial;
    Busy=false;
    if(auto Old=MoveTemp(Download)) Old->CancelRequest();
    UpdateId.Reset();
    UpdateStamp.Reset();
    PendingFile.Reset();
    ReadAllPages=false;
    Details.Reset();
    ArtReview.Reset();
    PendingId.Reset();
    PendingRecipe.Reset();
    Expected.Reset();
    Plan.Reset();
    Source.Reset();
    Message.Reset();
    Updating=RollingBack=Recovering=false;
    ReviewReady=true;
    Page=0;
}

void FModBrowser::ReviewPrevious(const FString& Id)
{
    if(Busy) return;
    Cancel();
    CommunityProfiles::FHistory H;
    if(H.Open(Id,Message) && !H.Prior.Hash.IsEmpty()) Stage(H.Prior.Text,H.Prior.Origin,true);
    else Message=TEXT("No previous version available.");
}

void FModBrowser::ReviewInactive(const FString& Id)
{
    if(Busy) return;
    Cancel();
    CommunityProfiles::FHistory H;
    if(!Reviewable.Contains(Id) || H.Open(Id,Message) || !H.Stale){
        Message=TEXT("Profile changed. Reopen Mods to check it.");
        return;
    }
    Stage(H.Current.Text,H.Current.Origin,false,true);
}

void FModBrowser::Stage(const FString& Recipe,const FString& Origin,bool Rollback,bool Recover)
{
    using namespace CommunityProfiles;
    Cancel();
    FRevision Review;
    if(!Review.Init(Recipe,Origin,0,Message)) return;
    const FRecipe& Parsed=Review.Rules;
    FHistory H;
    const bool Valid=H.Open(Parsed.Id,Message);
    if(Recover ? !H.MatchesRepair(Recipe,Origin) : !Valid) return;
    if(H.Exists){
        if(!H.Current.Rules.Id.Equals(Parsed.Id,ESearchCase::CaseSensitive)){
            Message=TEXT("Profile name conflicts with the installed spelling."); return;
        }
        if(!Recover && !Rollback && !Newer(Parsed.Pin,H.Current.Rules.Pin)){
            Message=TEXT("Already installed. Only a higher version can replace it."); return;
        }
    }
    if(H.Exists && InUse(Parsed.Id,Message)) return;
    if(Rollback && Review.Hash!=H.Prior.Hash){
        Message=TEXT("Dependency changed. Cannot restore this version.");return;
    }
    Expected=H.Current.Stamp();
    Source=Origin;
    Plan=ReviewPin(Review);
    PendingId=Parsed.Id;
    PendingRecipe=Recipe;
    Updating=H.Exists;
    RollingBack=Rollback;
    Recovering=Recover;
    if(Recover) ReviewReady=false;
    Message=FString::Printf(TEXT("%s  v%s  by %s  |  %s"),*Parsed.Id,*Parsed.Pin,*Parsed.Author,*Parsed.Rights);
    auto Add=[&](FString Line){
        while(Line.Len()>48){
            int32 Count=48;
            if(Line[47]>=0xd800 && Line[47]<=0xdbff) --Count;
            Details.Add(Line.Left(Count));
            Line.RightChopInline(Count);
        }
        Details.Add(Line);
    };
    Add(Updating?TEXT("v")+H.Current.Rules.Pin+TEXT("   >   v")+Parsed.Pin:TEXT("Version ")+Parsed.Pin);
    auto ShowCatalog=[&](const FRecipe& Rules){
        TArray<FString> Rows;
        int32 Row=0;
        ArenaSlotArt::FCatalog Sheet;
        TArray<int32> Intervals;
        const bool Timed=ArenaIntervals::Parse(Rules.CatalogIntervals,Rules.CatalogMask,Intervals);
        ArenaResources::FPolicy Policy;
        const bool Resources=!Rules.CatalogResources.IsEmpty() &&
            ArenaResources::Parse(Rules.CatalogResources,Rules.CatalogMask,Policy);
        if(!Rules.CatalogArt.IsEmpty() && ArenaSlotArt::Parse(Rules.CatalogArt,Rules.CatalogMask,Sheet)){
            Add(Timed?TEXT("API 5   /   Art, resources and intervals"):
                Resources?TEXT("API 4   /   HUD artwork and resources"):TEXT("API 3   /   HUD artwork"));
            Rules.CatalogArt.ParseIntoArray(Rows,TEXT("|"),false);
        }
        for(int32 Slot=0;Slot<ArenaCatalog::Size;++Slot){
            if(!(Rules.CatalogMask & (1u<<Slot))) continue;
            const auto& Item=ArenaCatalog::Base[Slot];
            Add(FString::Printf(TEXT("Slot %d   %s   /   %s"),Slot+1,*Item.Name().ToString(),Item.Action));
            if(Rows.IsValidIndex(Row)){
                TArray<FString> Fields;
                Rows[Row++].ParseIntoArray(Fields,TEXT(":"),false);
                if(Fields.Num()==3){
                    if(const auto* Icon=Sheet.Find(Slot)) ArtReview.Add(Details.Num(),*Icon);
                    Add(Fields[0]+TEXT("   #")+Fields[1]);
                    Add(TEXT("8 x 8   /   ")+Fields[2]);
                }
            }
            if(Timed) Add(FString::Printf(TEXT("Primary %d ms   /   Alternate %d ms"),
                Intervals[2*Slot],Intervals[2*Slot+1]));
            if(Resources){
                const int32 Charges=Policy.Charges[Slot];
                if(!Slot) Add(TEXT("Unlimited   /   Starter"));
                else if(!Charges) Add(FString::Printf(TEXT("Unlimited   /   Respawn %ds"),Policy.Seconds[Slot]));
                else Add(FString::Printf(TEXT("%d %s   /   Respawn %ds"),Charges,
                    Charges==1?TEXT("charge"):TEXT("charges"),Policy.Seconds[Slot]));
            }
        }
    };
    const bool TimingChanged=Updating && H.Current.Rules.CatalogIntervals!=Parsed.CatalogIntervals;
    const bool ResourcesChanged=Updating && H.Current.Rules.CatalogResources!=Parsed.CatalogResources;
    if(Updating && H.Current.Rules.CatalogMask && (TimingChanged || ResourcesChanged || H.Current.Rules.CatalogMask!=Parsed.CatalogMask ||
        !H.Current.Rules.CatalogArt.Equals(Parsed.CatalogArt,ESearchCase::CaseSensitive))){
        Add(TEXT("Previous arena@1 selection"));
        ShowCatalog(H.Current.Rules);
        if(!Parsed.CatalogMask) Add(TEXT("Restores all nine stock slots."));
        if(TimingChanged && Parsed.CatalogIntervals.IsEmpty()) Add(TEXT("Restores stock action intervals."));
        if(ResourcesChanged && Parsed.CatalogResources.IsEmpty()) Add(TEXT("Restores stock charges and respawn times."));
    }
    if(Parsed.CatalogMask){
        Add(TEXT("arena@1   /   DM, TDM and CTF"));
        Add(TEXT("Only these stock slots will be available"));
        ShowCatalog(Parsed);
        Add(!Parsed.CatalogResources.IsEmpty()?TEXT("Players and bots share these pickup rules."):
            Parsed.CatalogArt.IsEmpty()?TEXT("Uses built-in assets. No code or downloads."):
            TEXT("Inline icons only. No code or extra files."));
        if(!Parsed.CatalogResources.IsEmpty()) Add(TEXT("No code or extra files."));
        Add(TEXT("Stock catalog   /   BLAKE3"));
        Add(Parsed.CatalogDigest.Left(32));
        Add(Parsed.CatalogDigest.Mid(32));
    }
    if(Recover){
        Add(TEXT("Same recipe, version, selection and source."));
        Add(TEXT("Old receipt   /   BLAKE3"));
        Add(H.Current.Hash.Left(32));
        Add(H.Current.Hash.Mid(32));
        Add(TEXT("Prior effective settings are unavailable."));
        Add(TEXT("New receipt   /   BLAKE3"));
        Add(Review.Hash.Left(32));
        Add(Review.Hash.Mid(32));
        Add(TEXT("Approval backs up the old files locally."));
    }else if(Updating){
        const FRecipe& InstalledRules=H.Current.Rules;
        if(H.Current.Origin!=Origin) Add(TEXT("Source changed. Previously ")+H.Current.Origin);
        if(InstalledRules.Author!=Parsed.Author) Add(TEXT("Author changed. Previously ")+InstalledRules.Author);
        if(InstalledRules.Rights!=Parsed.Rights) Add(TEXT("Usage rights changed. Review the new terms."));
        if(InstalledRules.Parent!=Parsed.Parent) Add(TEXT("Base profile changed."));
        const auto Changes=RuleChanges(InstalledRules.Ini,Parsed.Ini);
        if(Changes.IsEmpty()) Add(TimingChanged?TEXT("Action intervals changed."):ResourcesChanged?TEXT("Resource settings changed."):TEXT("No numeric settings changed."));
        else{
            Add(TEXT("Setting changes"));
            for(const FString& Change:Changes) Add(Change);
        }
    }
    Add(TEXT("Author   /   ")+Parsed.Author);
    Add(TEXT("From   /   ")+Origin);
    Add(TEXT("Rights   /   ")+Parsed.Rights);
    if(Parsed.Chain.IsEmpty()) Add(TEXT("No dependencies"));
    for(const FBaseReview& Item:Parsed.Chain){
        Add(TEXT("Requires ")+Item.Identity);
        Add(TEXT("From   /   ")+Item.Origin);
        if(!Item.Receipt.IsEmpty()){
            Add(TEXT("Author   /   ")+Item.Author);
            Add(TEXT("Rights   /   ")+Item.Rights);
        }
    }
    if(!Parsed.ParentPin.IsEmpty()){
        Add(TEXT("Parent chain   /   BLAKE3"));
        Add(Parsed.ParentPin.Left(32));
        Add(Parsed.ParentPin.Mid(32));
    }
    Add(TEXT("Local review   /   BLAKE3"));
    Add(Plan.Left(32));
    Add(Plan.Mid(32));
    Add(TEXT("Effective match settings"));
    TArray<FString> Settings;
    Parsed.Ini.ParseIntoArrayLines(Settings);
    for(int32 I=1;I<Settings.Num();++I) if(!Settings[I].StartsWith(TEXT("CatalogArt=")) &&
        !Settings[I].StartsWith(TEXT("CatalogResources=")) &&
        !Settings[I].StartsWith(TEXT("CatalogIntervals="))) Add(Settings[I]);
}

void FModBrowser::Fetch(const FString& Url)
{
    using namespace CommunityProfiles;
    if(Busy) return;
    Cancel();
    // Clipboard text follows the same review and receipt flow as a GitHub response.
    // Local recipes cannot cause a file read or a network fetch.
    if(Url.StartsWith(TEXT("{"))){
        Stage(Url,TEXT("local"));
        ReviewReady=false;
        return;
    }
    StartRequest(Url);
}

bool FModBrowser::PrepareUpdate(const FString& Id,FString& Url)
{
    using namespace CommunityProfiles;
    if(Busy) return false;
    Cancel();
    const FString* Origin=GitHubSources.Find(Id);
    FHistory History;
    FString Raw;
    if(!Origin || !History.Open(Id,Message) || !History.Managed ||
       !History.Current.Rules.Id.Equals(Id,ESearchCase::CaseSensitive) ||
       !Origin->Equals(History.Current.Origin,ESearchCase::CaseSensitive) ||
       !SourceStamps.FindRef(Id).Equals(History.Current.Stamp(),ESearchCase::CaseSensitive) ||
       !RawUrl(*Origin,Raw)){
        Message=TEXT("No matching GitHub installation. Reopen Mods to refresh.");
        return false;
    }
    UpdateId=Id;
    UpdateStamp=History.Current.Stamp();
    Url=*Origin;
    return true;
}

void FModBrowser::CheckUpdate(const FString& Id)
{
    FString Url;
    if(PrepareUpdate(Id,Url)) StartRequest(Url);
}

void FModBrowser::StartRequest(const FString& Url)
{
    using namespace CommunityProfiles;
    FString Raw;
    if(!RawUrl(Url,Raw)){
        Message=TEXT("Paste a public GitHub link or copy the contents of a JSON recipe.");
        return;
    }
#if WITH_EDITOR
    LastResponse=0;
#endif
    auto Request=FHttpModule::Get().CreateRequest();
    Request->SetVerb(TEXT("GET"));
    Request->SetURL(Raw);
    Request->SetHeader(TEXT("Accept"),TEXT("application/json, text/plain"));
    Request->SetTimeout(15.f);
    Request->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
    auto Buffer=MakeShared<FBody,ESPMode::ThreadSafe>();
    if(!Request->SetResponseBodyReceiveStreamDelegateV2(FHttpRequestStreamDelegateV2::CreateLambda(
        [Buffer](void* Data,int64& Count){Buffer->Append(Data,Count);}))){
        Message=TEXT("This platform cannot receive a size-limited download.");
        return;
    }
    TWeakPtr<FModBrowser> Weak=AsShared();
    Request->OnProcessRequestComplete().BindLambda([Weak,Buffer,Raw,Token=Serial,Origin=Url.TrimStartAndEnd()](FHttpRequestPtr,FHttpResponsePtr Response,bool Ok){
        auto Browser=Weak.Pin();
        if(!Browser) return;
        Browser->FinishRequest(Token,MoveTemp(Buffer->Bytes),Buffer->Overflow,Ok && Response &&
            Response->GetEffectiveURL().Equals(Raw,ESearchCase::CaseSensitive),Response?Response->GetResponseCode():0,Origin);
    });
    Download=Request;
    Busy=true;
    Message=UpdateId.IsEmpty()?TEXT("Checking public rules recipe..."):TEXT("Checking GitHub for updates...");
    if(!Request->ProcessRequest()){
        Cancel();
        Message=TEXT("Could not start the GitHub request.");
    }
}

void FModBrowser::FinishRequest(uint64 Token,TArray<uint8>&& Bytes,bool Overflow,bool TransportOk,int32 Status,const FString& Origin)
{
    // Cancellation can complete asynchronously after the next check has begun.
    if(Token!=Serial || !Busy) return;
    Download.Reset();
    Receive(MoveTemp(Bytes),Overflow,TransportOk,Status,Origin);
}

void FModBrowser::Receive(TArray<uint8>&& Bytes,bool Overflow,bool TransportOk,int32 Status,const FString& Origin)
{
    Busy=false;
#if WITH_EDITOR
    LastResponse=Status;
#endif
    if(Overflow || Bytes.Num()>CommunityProfiles::MaxBytes){ Message=TEXT("Recipe exceeds 64 KiB."); return; }
    if(!TransportOk || Status!=200){
        Message=Status==404?TEXT("Recipe not found. Check the public file or add modarena.json at the repository root."):
            TEXT("Cannot read a public recipe. Check the JSON link or repository root modarena.json.");
        return;
    }
    CommunityProfiles::FBody Body;
    Body.Bytes=MoveTemp(Bytes);
    FString Text;
    if(!Body.Decode(Text)){Message=TEXT("Expected a UTF-8 JSON recipe.");return;}
    if(!UpdateId.IsEmpty()){
        using namespace CommunityProfiles;
        FHistory Current;
        FRecipe Incoming;
        if(!Current.Open(UpdateId,Message) || !Current.Managed ||
           !Current.Current.Stamp().Equals(UpdateStamp,ESearchCase::CaseSensitive) ||
           !Current.Current.Origin.Equals(Origin,ESearchCase::CaseSensitive)){
            Message=TEXT("Installation changed during download. Reopen Mods.");
            return;
        }
        if(!Incoming.Parse(Text,Message)) return;
        if(!Incoming.Id.Equals(UpdateId,ESearchCase::CaseSensitive)){
            Message=TEXT("GitHub returned a different profile. No changes made.");
            return;
        }
        if(!Newer(Incoming.Pin,Current.Current.Rules.Pin)){
            Message=Current.Current.Text.Equals(Text,ESearchCase::CaseSensitive)?
                TEXT("Already up to date."):Incoming.Pin==Current.Current.Rules.Pin?
                TEXT("Published file changed without a new version. Keeping your copy."):
                TEXT("GitHub has an older version. Keeping your copy.");
            return;
        }
    }
    const bool Checking=!UpdateId.IsEmpty();
    Stage(Text,Origin);
    ReadAllPages=Checking;
    // A response must never turn a pending click into consent.
    ReviewReady=false;
}

#if WITH_EDITOR
bool FModBrowser::ReplayCatalogUpdate()
{
    using namespace CommunityProfiles;
    if(!FParse::Param(FCommandLine::Get(),TEXT("PackRecovery")) ||
        !FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()).Contains(TEXT("/PackReview/"))) return false;
    FHistory H;
    FString Error;
    if(!H.Open(TEXT("CrestDuel"),Error) || !H.Managed || H.Current.Serial || H.Current.Rules.CatalogMask!=7) return false;
    FRevision Old=H.Current;
    Old.Serial=1;
    Old.Rules.CatalogDigest=FString::ChrN(64,'0');
    Old.Hash=Old.Digest();
    if(!Publish(H,Old)) return false;
    Refresh();
    return Installed.IsEmpty() && Reviewable.Contains(TEXT("CrestDuel")) && NetworkPin(TEXT("CrestDuel")).IsEmpty();
}

void FModBrowser::ReplayDownload(const TArray<uint8>& Bytes)
{
    if(Busy) return;
    Cancel();
    CommunityProfiles::FBody Body;
    int64 Count=Bytes.Num();
    Body.Append(Bytes.GetData(),Count);
    Receive(MoveTemp(Body.Bytes),Body.Overflow,true,200,TEXT("https://github.com/example/rules"));
}
#endif

void FModBrowser::Install()
{
    using namespace CommunityProfiles;
    if(Busy || !CanConfirm()) return;
    FSystemWideCriticalSection Writer(TEXT("ModArenaCommunityWriter"));
    if(!Writer.IsValid()){Message=TEXT("Another install is in progress. Try again.");return;}
    FHistory H;
    FRevision Next;
    FString Error;
    const FString Id=PendingId;
    if(PendingFile.IsSet()){
        FString CurrentText;
        if(!ReadLocalRecipe(PendingFile.GetValue(),CurrentText) ||
           !CurrentText.Equals(PendingRecipe,ESearchCase::CaseSensitive)){
            Cancel();
            Message=TEXT("File changed during review. Rescan and review it again.");
            return;
        }
    }
    const bool Valid=H.Open(Id,Error);
    if((Recovering ? !H.MatchesRepair(PendingRecipe,Source) : !Valid) || H.Current.Stamp()!=Expected ||
        !Next.Init(PendingRecipe,Source,H.Exists?H.Current.Serial+1:0,Error) ||
        ReviewPin(Next)!=Plan || Next.Rules.Id!=Id ||
        (RollingBack && (H.Prior.Text!=PendingRecipe || H.Prior.Origin!=Source))){
        Cancel();
        Message=TEXT("The reviewed plan changed. Review it again.");
        return;
    }
    if(H.Exists && InUse(Id,Error)){
        Cancel();
        Message=Error;
        return;
    }
    bool Ok=(!Recovering || SaveRecovery(H)) && Publish(H,Next);
    if(Ok && Recovering){
        FHistory Verified;
        Ok=Verified.Open(Id,Error) && Verified.Exists && Verified.Current.Stamp()==Next.Stamp();
    }
    Cancel();
    Refresh();
    if(Ok) BrowsingFiles=false;
    Message=Ok?TEXT("Installed ")+Id+TEXT("  v")+Next.Rules.Pin:TEXT("Could not activate the reviewed version.");
}

void FModBrowser::Remove(const FString& Id)
{
    if(Busy) return;
    Cancel();
    CommunityProfiles::FHistory H;
    FSystemWideCriticalSection Writer(TEXT("ModArenaCommunityWriter"));
    if(!Writer.IsValid()){Message=TEXT("Another install is in progress. Try again.");return;}
    if(!H.Open(Id,Message) || !H.Exists){
        Message=TEXT("Cannot remove an unverified profile.");
        return;
    }
    if(CommunityProfiles::InUse(Id,Message)) return;
    auto& Files=IFileManager::Get();
    // The discovery file is the commit point. A locked file must leave
    // all active data intact. Stray receipts cannot reactivate a profile.
    const bool Ok=Files.Delete(*H.Path,true,false,true);
    if(Ok) for(int32 I=2;I>=0;--I) Files.Delete(*H.Slot(I),false,false,true);
    Message=Ok?TEXT("Removed ")+Id:TEXT("Cannot remove this community profile.");
    Refresh();
}

bool FModBrowser::Resolve(const FString& Id,FString& Ini,FString& Summary,FString& Error,FString* OutPin,FArenaCommunityPlan* OutPlan)
{
    using namespace CommunityProfiles;
    if(OutPlan) OutPlan->Packages.Reset();
    Ini.Reset();
    Summary.Reset();
    if(OutPin) OutPin->Reset();
    FString Actual;
    if(!InstalledId(Id,Actual,Error)) return false;
    FRecipe Parsed;
    if(OutPin || OutPlan){
        FHistory History;
        if(!History.Open(Actual,Error) || !History.Exists) return false;
        const auto& Current=History.Current;
        const FString Peer=PeerPin(Current);
        if(OutPin) *OutPin=Peer;
        if(OutPlan){
            for(const auto& Base:Current.Rules.Chain){
                if(Base.Peer.IsEmpty()) continue; // bundled Foundry
                OutPlan->Packages.Add(FArenaCommunityPlan::FPackage{Base.Identity,Base.Peer,
                    Base.Managed?Base.Receipt.ToLower():FString()});
            }
            OutPlan->Packages.Add(FArenaCommunityPlan::FPackage{
                Current.Rules.Id+TEXT("@")+Current.Rules.Pin,Peer,History.Managed?Current.Hash.ToLower():FString()});
        }
        Parsed=MoveTemp(History.Current.Rules);
    }else if(!CommunityProfiles::Read(Actual,Parsed,Error)) return false;
    Ini=MoveTemp(Parsed.Ini);
    Summary=MoveTemp(Parsed.Summary);
    return true;
}

FString FModBrowser::NetworkPin(const FString& Id,FArenaCommunityPlan* OutPlan)
{
    FString Ini,Summary,Error,Pin;
    Resolve(Id,Ini,Summary,Error,&Pin,OutPlan);
    return Pin;
}


#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModBrowserTest,"ModArena.Workshop.CommunityProfiles",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FModBrowserTest::RunTest(const FString& Parameters)
{
    using namespace CommunityProfiles;
    TestFolder=FPaths::ProjectSavedDir()/TEXT("Automation")/FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Path=TestFolder/TEXT("Drift.profile.json");
    ON_SCOPE_EXIT {
        IFileManager::Get().Delete(*Path,false,false,true);
        IFileManager::Get().DeleteDirectory(*TestFolder,false,false);
        TestFolder.Reset();
    };
    FString Url,Fixture,Ini,Summary,Error;
    if(!TestTrue(TEXT("Drift fixture available"),FFileHelper::LoadFileToString(Fixture,
        *(FPaths::ProjectDir()/TEXT("Mods/Fixtures/Drift.profile.json"))))) return false;
    TestTrue(TEXT("repository default branch"),RawUrl(TEXT("https://github.com/example/rules.git/"),Url) &&
        Url=="https://raw.githubusercontent.com/example/rules/HEAD/modarena.json");
    TestTrue(TEXT("nested blob path"),RawUrl(TEXT("https://github.com/example/rules/blob/main/demo/Drift.profile.json"),Url) &&
        Url=="https://raw.githubusercontent.com/example/rules/main/demo/Drift.profile.json");
    for(const TCHAR* Bad:{TEXT("http://github.com/a/b"),TEXT("https://github.com.evil.test/a/b"),
        TEXT("https://github.com@evil.test/a/b"),TEXT("https://github.com/a/b?token=x"),
        TEXT("https://github.com/a/b/blob/main/../x.json"),TEXT("https://github.com/a/b/blob/main/%2e%2e/x.json"),
        TEXT("https://github.com/a/b/blob/main/plugin.dll"),TEXT("https://github.com/a/b/blob/main//x.json")}){
        TestFalse(Bad,RawUrl(Bad,Url));
    }
    FBody Payload;
    uint8 Byte=0;
    int64 Size=MaxBytes+1;
    Payload.Append(&Byte,Size);
    TestTrue(TEXT("oversized stream stopped before copy"),Payload.Overflow && !Size && Payload.Bytes.IsEmpty());

    const FString Minimal=TEXT("{\"api\":1,\"id\":\"Lite\",\"version\":\"1.0.0\",\"author\":\"Test\",")
        TEXT("\"rights\":\"Local\",\"dependencies\":[],\"rules\":{\"Goal\":1}}");
    FRecipe Standalone;
    TestTrue(TEXT("standalone recipe"),Standalone.Parse(Minimal,Error) &&
        Standalone.Ini==TEXT("[Arena]\nGoal=1\n"));
    auto Browser=MakeShared<FModBrowser>();
    auto Reject=[&](const TCHAR* Label,const FString& Data){
        Browser->Stage(Data);
        TestTrue(Label,Browser->PendingId.IsEmpty() && !Browser->Message.IsEmpty());
    };
    Reject(TEXT("unsupported API"),Minimal.Replace(TEXT("\"api\":1"),TEXT("\"api\":3")));
    Reject(TEXT("API 2 needs a catalog"),Minimal.Replace(TEXT("\"api\":1"),TEXT("\"api\":2")));
    Reject(TEXT("duplicate fields"),Minimal.Replace(TEXT("\"Goal\":1"),TEXT("\"Goal\":4,\"Goal\":1")));
    Reject(TEXT("native payload"),Minimal.Replace(TEXT("\"Goal\":1"),TEXT("\"dll\":\"plugin.dll\"")));
    Reject(TEXT("fractional goal"),Minimal.Replace(TEXT("\"Goal\":1"),TEXT("\"Goal\":1.5")));
    Reject(TEXT("numeric strings"),Minimal.Replace(TEXT("\"Goal\":1"),TEXT("\"Goal\":\"1\"")));
    Reject(TEXT("speed bounds"),Fixture.Replace(TEXT("970"),TEXT("1601")));
    Reject(TEXT("decimal notation"),Fixture.Replace(TEXT("970"),TEXT("9.7e2")));
    Reject(TEXT("unapproved dependency"),Fixture.Replace(TEXT("Foundry"),TEXT("Orbit")));
    Reject(TEXT("missing pinned version"),Fixture.Replace(TEXT("1.0.0"),TEXT("1.0.1")));
    for(const TCHAR* Bad:{TEXT(".."),TEXT("../Unsafe"),TEXT("CON"),TEXT("com1"),TEXT("Foundry"),
        TEXT("Orbit"),TEXT("Surge"),TEXT("Community_Nested"),TEXT("unsafe?Front=Match")}){
        Reject(Bad,Fixture.Replace(TEXT("Drift"),Bad));
    }
    Browser->Fetch(Fixture);
    TestTrue(TEXT("pasted recipe stays local"),!Browser->Busy && !Browser->ReviewReady && Browser->Source=="local");
    TestTrue(TEXT("review before writing"),Browser->PendingId=="Drift" && Browser->Message.Contains(TEXT("ModArena")) &&
        Browser->Message.Contains(TEXT("1.0.0")) && !IFileManager::Get().FileExists(*Path));
    Browser->Fetch(TEXT("file:///untrusted"));
    TestTrue(TEXT("invalid fetch clears stale review"),!Browser->Busy && Browser->PendingId.IsEmpty());
    Browser->Stage(Fixture);
    Browser->Install();
    TestTrue(TEXT("one installed recipe"),Browser->Installed.Num()==1 && Browser->Installed[0]=="Drift" &&
        Browser->PendingId.IsEmpty());
    FModBrowser Reloaded;
    Reloaded.Refresh();
    TestTrue(TEXT("survives fresh browser"),Reloaded.Installed.Contains(TEXT("Drift")));
    TestTrue(TEXT("runtime manifest entry"),FModManifest::Resolve(TEXT("Community_Drift"),Ini,Summary,Error));
    TestTrue(TEXT("canonical order and inheritance"),Ini==TEXT("[Arena]\nAirAccel=1.4\nBotDelay=2.2\nFov=106\n")
        TEXT("Friction=6\nGoal=15\nGravity=1.55\nGroundAccel=11\nJumpSpeed=690\nSpeed=970\nSpray=2.25\n") &&
        Summary.Contains(TEXT("foundry@1.0.0 -> community_drift@1.0.0 rules=")));
    FString Pin;
    const FString Inherited=Ini;
    TestTrue(TEXT("same revision supplies inherited rules and pin"),FModBrowser::Resolve(TEXT("DRIFT"),Ini,Summary,Error,&Pin) &&
        Ini==Inherited && Pin==FModBrowser::NetworkPin(TEXT("drift")));
    bool ValidPin=Pin.Len()==64;
    for(TCHAR C:Pin) if(!(C>='0' && C<='9') && !(C>='a' && C<='f')) ValidPin=false;
    TestTrue(TEXT("lowercase BLAKE3 network pin"),ValidPin);
    FRevision Dependency;
    if(TestTrue(TEXT("parse inherited recipe"),Dependency.Init(Fixture,TEXT("local"),0,Error))){
        Dependency.Rules.Ini.ReplaceInline(TEXT("Fov=106"),TEXT("Fov=107"));
        TestTrue(TEXT("different inherited settings change the pin"),PeerPin(Dependency)!=Pin);
    }
    Browser->Stage(Fixture.Replace(TEXT("970"),TEXT("975")));
    Browser->Install();
    Browser->Remove(TEXT("../Drift"));
    TestTrue(TEXT("no overwrite or path escape"),FModBrowser::Resolve(TEXT("Drift"),Ini,Summary,Error) &&
        Ini.Contains(TEXT("Speed=970\n")));
    if(IFileManager::Get().FileExists(*Path)){
        TestTrue(TEXT("simulate local edit"),FFileHelper::SaveStringToFile(Minimal,*Path));
        TestFalse(TEXT("reject changed identity"),FModBrowser::Resolve(TEXT("Drift"),Ini,Summary,Error,&Pin));
        TestTrue(TEXT("no partial result"),Pin.IsEmpty() && Ini.IsEmpty() && Summary.IsEmpty() && !Error.IsEmpty() &&
            FModBrowser::NetworkPin(TEXT("Drift")).IsEmpty());
        TestTrue(TEXT("restore fixture"),FFileHelper::SaveStringToFile(Fixture,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    }
    Reloaded.Remove(TEXT("Drift"));
    TestTrue(TEXT("removal persists"),!IFileManager::Get().FileExists(*Path) && Reloaded.Installed.IsEmpty() &&
        !FModManifest::Resolve(TEXT("Community_Drift"),Ini,Summary,Error));
    const FString V2=Minimal.Replace(TEXT("1.0.0"),TEXT("1.1.0")).Replace(TEXT("\"Goal\":1"),TEXT("\"Goal\":2"));
    const FString V3=Minimal.Replace(TEXT("1.0.0"),TEXT("1.10.0")).Replace(TEXT("\"Goal\":1"),TEXT("\"Goal\":3"));
    const FString Source=TEXT("https://github.com/example/rules");
    const FString BasePath=TestFolder/TEXT("Lite.profile.json");
    Browser->Stage(Minimal,Source);
    TestTrue(TEXT("review includes source and numeric settings"),Browser->Details.Contains(TEXT("From   /   ")+Source) &&
        Browser->Details.Contains(TEXT("Goal=1")) && Browser->Plan.Len()==64);
    Browser->ReviewReady=false;
    Browser->Install();
    TestFalse(TEXT("async result cannot consume another action"),IFileManager::Get().FileExists(*BasePath));
    Browser->ReviewReady=true;
    Browser->Install();
    auto Active=[&](int32 Goal){
        FModBrowser Restart;
        Restart.Refresh();
        return Restart.Installed.Contains(TEXT("Lite")) && FModBrowser::Resolve(TEXT("Lite"),Ini,Summary,Error) &&
            Ini==FString::Printf(TEXT("[Arena]\nGoal=%d\n"),Goal);
    };
    TestTrue(TEXT("simulate interruption after pin"),IFileManager::Get().Delete(*BasePath,true,false,true) && !Active(1));
    Browser->Stage(Minimal,Source);
    Browser->Install();
    TestTrue(TEXT("retry after interrupted first install"),Active(1));
    Browser->Stage(V2,Source);
    TestTrue(TEXT("upgrade shows old and new numeric settings before consent"),Browser->Updating && Active(1) &&
        Browser->Details.Contains(TEXT("Goal   1 -> 2")));
    Browser->Stage(V2.Replace(TEXT("\"Goal\":2"),TEXT("\"Speed\":925")).Replace(TEXT("Test"),TEXT("Another"))
        .Replace(TEXT("Local"),TEXT("Private")),TEXT("local"));
    TestTrue(TEXT("upgrade discloses changed terms, author, source and removed settings"),
        Browser->Details.Contains(TEXT("Goal   1 -> default")) && Browser->Details.Contains(TEXT("Speed   default -> 925")) &&
        FString::Join(Browser->Details,TEXT("")).Contains(TEXT("Source changed. Previously ")+Source) &&
        Browser->Details.Contains(TEXT("Author changed. Previously Test")) &&
        Browser->Details.Contains(TEXT("Usage rights changed. Review the new terms.")));
    Browser->Cancel();
    Browser->Install();
    TestTrue(TEXT("cancel preserves original"),Active(1));
    Browser->Stage(V2,Source);
    Browser->Source=TEXT("https://github.com/another/rules");
    Browser->Install();
    TestTrue(TEXT("changed origin invalidates review"),Active(1) && Browser->PendingId.IsEmpty());
    Browser->Stage(V2,Source);
    Browser->PendingRecipe=V3;
    Browser->Install();
    TestTrue(TEXT("changed bytes invalidate review"),Active(1));
    auto Other=MakeShared<FModBrowser>();
    Other->Stage(V3,Source);
    Browser->Stage(V2,Source);
    Browser->Install();
    TestTrue(TEXT("upgrade and restart"),Active(2) && Browser->Previous.FindRef(TEXT("Lite"))==TEXT("1.0.0"));
    Other->Install();
    TestTrue(TEXT("stale review cannot replace current plan"),Active(2));
    const FString Orphan=TestFolder/TEXT("interrupted.stage");
    TestTrue(TEXT("interrupted staging ignored"),FFileHelper::SaveStringToFile(TEXT("{"),*Orphan) && Active(2));
    IFileManager::Get().Delete(*Orphan);
    Browser->Stage(V3,Source);
    const FString Blocked=BasePath+TEXT(".b");
    TestTrue(TEXT("simulate unavailable destination"),IFileManager::Get().MakeDirectory(*Blocked));
    Browser->Install();
    TestTrue(TEXT("failed activation leaves current version"),Active(2));
    IFileManager::Get().DeleteDirectory(*Blocked);
    Browser->Stage(V3,Source);
    Browser->Install();
    TestTrue(TEXT("semantic version 1.10 follows 1.1"),Active(3));
    // Simulate a prior installation made against a different bundled
    // dependency. Its stored digest must not disable the standalone update.
    const FString OldPath=BasePath+TEXT(".a");
    FRevision Old;
    if(TestTrue(TEXT("read inactive slot"),DecodeRevision(OldPath,TEXT("Lite"),Old))){
        const FString Stored=Old.Encode();
        Old.Hash=FString::ChrN(64,'0');
        TestTrue(TEXT("old dependency unavailable"),FFileHelper::SaveStringToFile(Old.Encode(),*OldPath));
        Browser->ReviewPrevious(TEXT("Lite"));
        TestTrue(TEXT("current playable, stale rollback refused"),Active(3) && Browser->PendingId.IsEmpty());
        TestTrue(TEXT("restore alternate"),FFileHelper::SaveStringToFile(Stored,*OldPath));
    }
    Browser->ReviewPrevious(TEXT("Lite"));
    TestTrue(TEXT("rollback reverses the displayed changes before consent"),Browser->RollingBack && Active(3) &&
        Browser->Details.Contains(TEXT("Goal   3 -> 2")));
    Browser->Install();
    TestTrue(TEXT("rollback survives restart"),Active(2) && Browser->Versions.FindRef(TEXT("Lite"))=="1.1.0");
    Browser->ReviewPrevious(TEXT("Lite"));
    Browser->Install();
    TestTrue(TEXT("rollback is reversible"),Active(3));
    TestTrue(TEXT("valid numeric edit violates original pin"),FFileHelper::SaveStringToFile(V2,*BasePath) && !Active(3));
    TestTrue(TEXT("restore original"),FFileHelper::SaveStringToFile(Minimal,*BasePath) && Active(3));
    Browser->Remove(TEXT("Lite"));
    TestTrue(TEXT("all revisions removed"),!Active(3) && !IFileManager::Get().FileExists(*(BasePath+TEXT(".pin"))) &&
        !IFileManager::Get().FileExists(*(BasePath+TEXT(".a"))) && !IFileManager::Get().FileExists(*(BasePath+TEXT(".b"))));
    TestTrue(TEXT("absent profile has no network pin"),FModBrowser::NetworkPin(TEXT("Lite")).IsEmpty());
    const FString LF=Minimal.Replace(TEXT(",\"rules\""),TEXT(",\n\"rules\""));
    const FString CRLF=LF.Replace(TEXT("\n"),TEXT("\r\n"))+TEXT("\r\n");
    TestTrue(TEXT("local CRLF copy"),FFileHelper::SaveStringToFile(CRLF,*BasePath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    const FString LocalPin=FModBrowser::NetworkPin(TEXT("Lite"));
    Browser->Remove(TEXT("Lite"));
    Browser->Stage(LF,Source);
    Browser->Install();
    TestTrue(TEXT("local CRLF and downloaded LF match"),LocalPin.Len()==64 && Active(1) &&
        IFileManager::Get().FileExists(*(BasePath+TEXT(".pin"))) &&
        LocalPin==FModBrowser::NetworkPin(TEXT("Lite")));
    Browser->Stage(LF.Replace(TEXT("1.0.0"),TEXT("1.0.1")),Source);
    TestTrue(TEXT("version-only changes say settings stayed the same"),
        Browser->Details.Contains(TEXT("No numeric settings changed.")));
    Browser->Install();
    const FString UpdatedPin=FModBrowser::NetworkPin(TEXT("Lite"));
    TestTrue(TEXT("new version changes pin even with identical settings"),Active(1) && UpdatedPin.Len()==64 && UpdatedPin!=LocalPin);
    Browser->ReviewPrevious(TEXT("Lite"));
    Browser->Install();
    TestTrue(TEXT("rollback restores pin regardless of generation"),Active(1) && FModBrowser::NetworkPin(TEXT("Lite"))==LocalPin);
    Browser->Remove(TEXT("Lite"));
    for(const FString& Changed:{LF.Replace(TEXT("Test"),TEXT("Other")),LF.Replace(TEXT("Local"),TEXT("Share"))}){
        Browser->Stage(Changed,Source);
        Browser->Install();
        const FString ChangedPin=FModBrowser::NetworkPin(TEXT("Lite"));
        TestTrue(TEXT("author and rights are pinned"),Active(1) && ChangedPin.Len()==64 && ChangedPin!=LocalPin);
        Browser->Remove(TEXT("Lite"));
    }
#include "ArenaLocalRecipeProof.inl"
#include "ArenaDependencyProof.inl"
#include "ArenaGlyphProof.inl"
#include "ArenaResourceProof.inl"
#include "ArenaIntervalProof.inl"
    {
        FString Example;
        if(!TestTrue(TEXT("CrestDuel fixture available"),FFileHelper::LoadFileToString(Example,
            *(FPaths::ProjectDir()/TEXT("Mods/Fixtures/CrestDuel.profile.json"))))) return false;
        FRecipe Parsed;
        TestTrue(TEXT("bundled parent and numeric overrides plus a single catalog line"),
            Parsed.Parse(Example,Error) && Parsed.CatalogSelection==TEXT("arena@1|pulse|fan|burst") &&
            Parsed.Ini==Inherited.Replace(TEXT("Speed=970"),TEXT("Speed=950"))
                .Replace(TEXT("Gravity=1.55"),TEXT("Gravity=2.05")).Replace(TEXT("Goal=15"),TEXT("Goal=10"))+
                TEXT("CatalogMask=7\n"));
        auto WithActions=[&](const FString& Actions){
            return Minimal.Replace(TEXT("\"api\":1"),TEXT("\"api\":2")).LeftChop(1)+
                TEXT(",\"catalog\":{\"version\":\"arena@1\",\"actions\":[")+Actions+TEXT("]}}");
        };
        const FString Sparse=WithActions(TEXT("\"pulse\",\"field\""));
        for(const TCHAR* BadList:{TEXT(""),TEXT("\"pulse\""),TEXT("\"fan\",\"burst\""),TEXT("\"PULSE\",\"fan\""),
            TEXT("\"pulse\",1"),TEXT("\"pulse\",\"unknown\""),TEXT("\"pulse\",\"fan\",\"fan\""),
            TEXT("\"pulse\",\"burst\",\"fan\""),TEXT("\"pulse\",\"fan\",\"burst\",\"orbit\",\"bounce\",")
            TEXT("\"splash\",\"channel\",\"focus\",\"field\"")}){
            Reject(TEXT("reject invalid selection before review"),WithActions(BadList));
        }
        Reject(TEXT("API 1 forbids catalog"),Sparse.Replace(TEXT("\"api\":2"),TEXT("\"api\":1")));
        Reject(TEXT("unknown stock version"),Sparse.Replace(TEXT("arena@1"),TEXT("arena@2")));
        Reject(TEXT("no custom collector paths"),Sparse.Replace(TEXT("\"actions\":"),TEXT("\"path\":\"local\",\"actions\":")));
        Reject(TEXT("duplicate catalog field"),Sparse.Replace(TEXT("\"actions\":"),TEXT("\"actions\":[],\"actions\":")));
        Reject(TEXT("no raw mask in rules"),Sparse.Replace(TEXT("\"Goal\":"),TEXT("\"CatalogMask\":")));

        const FString Parent=Minimal.Replace(TEXT("Lite"),TEXT("PlainRoot"));
        const FString ParentPath=TestFolder/TEXT("PlainRoot.profile.json");
        const FString Derived=Sparse.Replace(TEXT("\"dependencies\":[]"),
            TEXT("\"dependencies\":[{\"id\":\"PlainRoot\",\"version\":\"1.0.0\"}]"));
        TestTrue(TEXT("manual API 2 copy refused"),FFileHelper::SaveStringToFile(Sparse,*BasePath) &&
            FModBrowser::NetworkPin(TEXT("Lite")).IsEmpty());
        IFileManager::Get().Delete(*BasePath);
        TestTrue(TEXT("legacy API 1 local import still works"),FFileHelper::SaveStringToFile(Parent,*ParentPath) &&
            FModBrowser::NetworkPin(TEXT("PlainRoot")).Len()==64);
        Reject(TEXT("unreviewed parent refused for API 2"),Derived);
        Browser->Remove(TEXT("PlainRoot"));
        Browser->Stage(Parent,Source);
        Browser->Install();
        Browser->Stage(Derived,Source);
        TestTrue(TEXT("actual stock names and slots in review"),Browser->PendingId==TEXT("Lite") &&
            Browser->Details.Contains(TEXT("Slot 1   CARBINE   /   pulse")) &&
            Browser->Details.Contains(TEXT("Slot 9   PLASMA CANNON   /   field")));
        Browser->Install();
        FArenaCommunityPlan CatalogPlan;
        const FString OldPin=FModBrowser::NetworkPin(TEXT("Lite"),&CatalogPlan);
        TestTrue(TEXT("API 1 parent and managed sparse selection preserve slot numbers"),
            CatalogPlan.Packages.Num()==2 && OldPin.Len()==64 &&
            FModBrowser::Resolve(TEXT("Lite"),Ini,Summary,Error) && Ini==TEXT("[Arena]\nGoal=1\nCatalogMask=257\n"));
        const FString AsParent=Minimal.Replace(TEXT("Lite"),TEXT("AnotherLeaf")).Replace(TEXT("\"dependencies\":[]"),
            TEXT("\"dependencies\":[{\"id\":\"Lite\",\"version\":\"1.0.0\"}]"));
        Reject(TEXT("no API 2 parent for API 1"),AsParent);
        Reject(TEXT("no API 2 parent for API 2"),Derived.Replace(TEXT("Lite"),TEXT("AnotherLeaf"))
            .Replace(TEXT("PlainRoot"),TEXT("Lite")));
        FRevision Stock;
        TestTrue(TEXT("resolved catalog identity"),Stock.Init(Derived,Source,0,Error) &&
            Stock.Rules.CatalogDigest==ArenaCatalog::Digest(TEXT("arena")).ToLower() && PeerPin(Stock)==OldPin);
        Stock.Rules.CatalogDigest=FString::ChrN(64,'0');
        TestTrue(TEXT("stock identity affects peer pin and local receipt"),PeerPin(Stock)!=OldPin && Stock.Digest()!=Stock.Hash);
#include "ArenaRecoveryProof.inl"
        const FString Changed=Derived.Replace(TEXT("\"version\":\"1.0.0\",\"author\""),TEXT("\"version\":\"1.1.0\",\"author\""))
            .Replace(TEXT("\"field\""),TEXT("\"fan\""));
        Browser->Stage(Changed,Source);
        TestTrue(TEXT("selection upgrade preview leaves active plan intact"),Browser->Updating &&
            Browser->Details.Contains(TEXT("Previous arena@1 selection")) &&
            Browser->Details.Contains(TEXT("Slot 2   SHOTGUN   /   fan")) && FModBrowser::NetworkPin(TEXT("Lite"))==OldPin);
        Browser->Cancel();
        Browser->Install();
        TestEqual(TEXT("declined upgrade keeps catalog"),FModBrowser::NetworkPin(TEXT("Lite")),OldPin);
        Browser->Stage(Changed,Source);
        Browser->Install();
        const FString NewPin=FModBrowser::NetworkPin(TEXT("Lite"));
        TestTrue(TEXT("upgrade changes mask and negotiated pin"),NewPin.Len()==64 && NewPin!=OldPin &&
            FModBrowser::Resolve(TEXT("Lite"),Ini,Summary,Error) && Ini==TEXT("[Arena]\nGoal=1\nCatalogMask=3\n"));
        Browser->ReviewPrevious(TEXT("Lite"));
        Browser->Install();
        TestEqual(TEXT("catalog rollback restores negotiated pin"),FModBrowser::NetworkPin(TEXT("Lite")),OldPin);
        Browser->Stage(Minimal.Replace(TEXT("1.0.0"),TEXT("2.0.0")),Source);
        TestTrue(TEXT("numeric upgrade discloses stock restoration"),Browser->Details.Contains(TEXT("Restores all nine stock slots.")));
        Browser->Install();
        TestTrue(TEXT("numeric recipe restores unfiltered gameplay"),Active(1));
        Browser->Remove(TEXT("Lite"));
        Browser->Remove(TEXT("PlainRoot"));
    }
    TestTrue(TEXT("bundled profile intact"),FModManifest::Resolve(TEXT("Foundry"),Ini,Summary,Error) &&
        Ini.Contains(TEXT("Speed=820\n")));
    return true;
}
#endif
