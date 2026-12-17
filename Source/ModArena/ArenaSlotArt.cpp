#include "ArenaSlotArt.h"
#include "ArenaMode.h"
#include "UObject/ObjectKey.h"

namespace ArenaSlotArt
{
namespace Private
{
constexpr int32 MaxBytes=8*(10+1+6+1+16)+7; // ASCII characters in the largest recipe.

// Parse fixed-width hex fields directly. No trimming, case folding, optional
// prefixes, implicit terminators or skipped empty fields in replicated data.
static bool Decode(const FString& Data,int32 Mask,FCatalog& Out)
{
    if(!(Mask&1) || (Mask&~FArenaRules::FullCatalog) || Data.Len()>MaxBytes) return false;
    const int32 Count=FMath::CountBits64(uint64(Mask));
    if(Count<2 || Count>8) return false;
    int32 At=0;
    auto Take=[&](TCHAR Ch){
        if(At>=Data.Len() || Data[At]!=Ch) return false;
        ++At;
        return true;
    };
    auto Hex=[&](int32 Digits,uint64& Value){
        if(At+Digits>Data.Len()) return false;
        Value=0;
        for(int32 I=0;I<Digits;++I){
            const TCHAR C=Data[At++];
            if(C>='0' && C<='9') Value=Value*16+(C-'0');
            else if(C>='A' && C<='F') Value=Value*16+(C-'A'+10);
            else return false;
        }
        return true;
    };
    for(int32 Slot=0;Slot<UE_ARRAY_COUNT(Out.Slots);++Slot){
        if(!(Mask&(1<<Slot))) continue;
        if(Slot && !Take('|')) return false;
        const int32 Start=At;
        if(At>=Data.Len() || Data[At]<'A' || Data[At]>'Z') return false;
        ++At;
        while(At<Data.Len() && Data[At]>='a' && Data[At]<='z') ++At;
        const int32 Length=At-Start;
        if(Length<3 || Length>10 || !Take(':')) return false;
        auto& Row=Out.Slots[Slot];
        Row.Name=Data.Mid(Start,Length);
        uint64 RGB=0;
        if(!Hex(6,RGB) || !Take(':') || !Hex(16,Row.Icon)) return false;
        const int32 R=int32(RGB>>16),G=int32((RGB>>8)&255),B=int32(RGB&255);
        if(FMath::Max3(R,G,B)<160 || R+G+B<340) return false;
        Row.Tint=FLinearColor::FromSRGBColor(FColor(uint8(R),uint8(G),uint8(B)));
        const int32 Bits=FMath::CountBits64(Row.Icon);
        if(Bits<8 || Bits>48) return false;
        for(int32 I=0;I<Slot;++I){
            const auto& Prior=Out.Slots[I];
            if(Prior.Icon==Row.Icon || Prior.Name.Equals(Row.Name,ESearchCase::IgnoreCase)) return false;
        }
    }
    return At==Data.Len();
}

struct FCache
{
    FString Source;
    int32 Mask=0;
    FCatalog Art;

    const FCatalog& Get(const FString& Data,int32 NewMask)
    {
        // A case-only change or an embedded null must invalidate a valid row.
        // Avoid retaining arbitrarily large invalid strings.
        if(Data.IsEmpty() || Data.Len()>MaxBytes){
            if(!Source.IsEmpty()){ Source.Reset(); Art=FCatalog{}; }
            return Art;
        }
        if(NewMask!=Mask || Data.Len()!=Source.Len() ||
           FMemory::Memcmp(*Data,*Source,Data.Len()*sizeof(TCHAR))!=0){
            Source=Data;
            Mask=NewMask;
            Parse(Data,Mask,Art);
        }
        return Art;
    }
};
}

bool Valid(const FString& Data,int32 Mask)
{
    FCatalog Check;
    return Private::Decode(Data,Mask,Check);
}

bool Parse(const FString& Data,int32 Mask,FCatalog& Out)
{
    FCatalog Next;
    if(!Private::Decode(Data,Mask,Next)){ Out=FCatalog{}; return false; }
    Out=MoveTemp(Next);
    return true;
}

const FCatalog& Resolve(const AArenaState& State)
{
    check(IsInGameThread());
    // Separate PIE worlds can alternate draws. A weak key never extends a
    // world's lifetime or lets a new state at the same address reuse its art.
    static TMap<FObjectKey,Private::FCache> Active;
    const FObjectKey Key(&State);
    auto* Cache=Active.Find(Key);
    if(!Cache){
        for(auto It=Active.CreateIterator();It;++It) if(!It.Key().ResolveObjectPtr()) It.RemoveCurrent();
        Cache=&Active.Add(Key);
    }
    return Cache->Get(State.Rules.CatalogArt,State.Rules.CatalogMask);
}

FIntRect CellRect(int32 Width,int32 Height,int32 X,int32 Y)
{
    const float Scale=FMath::Min(Width/1440.f,Height/810.f);
    const int32 Size=FMath::Max(1,FMath::RoundToInt(3*Scale));
    const int32 Left=FMath::RoundToInt(Width-278*Scale)+(X-4)*Size;
    const int32 Top=FMath::RoundToInt(Height-44*Scale)+(Y-4)*Size;
    return FIntRect(Left,Top,Left+Size,Top+Size);
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSlotArtTest,"ModArena.Gear.SlotArt",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaSlotArtTest::RunTest(const FString&)
{
    const FString First=TEXT("Beacon:59D9DA:183C7E1818183C00");
    const FString Second=TEXT("Swell:89ACFF:000E1F393163FE7C");
    const FString Third=TEXT("Flare:FFB862:18245A3C3C5A2418");
    const FString Data=First+TEXT("|")+Second+TEXT("|")+Third;
    constexpr int32 Sparse=1|8|256;
    ArenaSlotArt::FCatalog Table;
    if(!TestTrue(TEXT("sparse ordered presentation"),ArenaSlotArt::Valid(Data,Sparse) &&
        ArenaSlotArt::Parse(Data,Sparse,Table))) return false;
    const auto* Beacon=Table.Find(0);
    const auto* Swell=Table.Find(3);
    const auto* Flare=Table.Find(8);
    if(!TestTrue(TEXT("physical slots, not dense offsets"),Beacon && Swell && Flare && !Table.Find(1) &&
        !Table.Find(2) && !Table.Find(-1) && !Table.Find(9))) return false;
    TestTrue(TEXT("exact names"),Beacon->Name==TEXT("Beacon") && Swell->Name==TEXT("Swell") && Flare->Name==TEXT("Flare"));
    TestTrue(TEXT("sRGB tint"),Beacon->Tint.ToFColorSRGB()==FColor(0x59,0xd9,0xda));
    TestTrue(TEXT("MSB top left"),Swell->Icon==0x000E1F393163FE7Cull && Swell->Pixel(0,6) && !Swell->Pixel(7,6)
        && !Swell->Pixel(0,1) && Swell->Pixel(6,1) && !Swell->Pixel(-1,1) && !Swell->Pixel(0,8));

    const FString MinRow=TEXT("Arc:A05A5A:810000000000007E"); // 340 total, max 160, 8 bits.
    const FString MaxRow=TEXT("Abcdefghij:FFFFFF:00FFFFFFFFFFFF00");
    TestTrue(TEXT("inclusive limits"),ArenaSlotArt::Valid(MinRow+TEXT("|")+MaxRow,3));
    FString Largest;
    for(int32 I=0;I<8;++I){
        if(I) Largest+=TEXT("|");
        Largest.AppendChar(TCHAR('A'+I));
        Largest+=FString::Printf(TEXT("bcdefghij:FFFFFF:000000000000FF0%d"),I);
    }
    TestTrue(TEXT("eight full length rows"),ArenaSlotArt::Valid(Largest,255));
    for(int32 BadMask:{-1,0,1,2,6,7,511,513,515})
        TestFalse(TEXT("invalid mask or row count"),ArenaSlotArt::Valid(First+TEXT("|")+Second,BadMask));
    const TCHAR* BadRows[]={
        TEXT(""),TEXT("Ab:A05A5A:810000000000007E"),TEXT("Abcdefghijk:A05A5A:810000000000007E"),
        TEXT("arc:A05A5A:810000000000007E"),TEXT("ARc:A05A5A:810000000000007E"),TEXT("Ar1:A05A5A:810000000000007E"),
        TEXT("Ar\u00e9:A05A5A:810000000000007E"),TEXT("Arc:9F9F9F:810000000000007E"),TEXT("Arc:A05A59:810000000000007E"),
        TEXT("Arc:a05A5A:810000000000007E"),TEXT("Arc:0ABCDE0:810000000000007E"),TEXT("Arc:FFFFF:810000000000007E"),
        TEXT("Arc:FFFFFF:810000000000007e"),TEXT("Arc:FFFFFF:810000000000007"),TEXT("Arc:FFFFFF:810000000000007E0"),
        TEXT("Arc:FFFFFF:810000000000007C"),TEXT("Arc:FFFFFF:80FFFFFFFFFFFF00"),TEXT("Arc:FFFFFF:810000000000007G"),
        TEXT("Beacon:FFFFFF:810000000000007E"),TEXT("Arc:FFFFFF:183C7E1818183C00")
    };
    for(const TCHAR* Row:BadRows) TestFalse(FString(TEXT("invalid row "))+Row,ArenaSlotArt::Valid(First+TEXT("|")+Row,3));
    FString Embedded=Data;
    Embedded[6]=0;
    for(const FString& Bad:TArray<FString>{FString(),Embedded,TEXT("|")+Data,Data+TEXT("|"),Data+TEXT(" "),
        First+TEXT("||")+Second+TEXT("|")+Third,First+TEXT("|")+Second+TEXT("|bad")}){
        TestFalse(TEXT("strict delimiters and length"),ArenaSlotArt::Parse(Bad,Sparse,Table));
        TestFalse(TEXT("never retain partial or stale rows"),Table.Find(0) || Table.Find(3) || Table.Find(8));
    }
    ArenaSlotArt::Private::FCache Cache;
    TestTrue(TEXT("initial replicated mask"),Cache.Get(Data,Sparse).Find(8)!=nullptr);
    TestTrue(TEXT("same art, changed mask"),Cache.Get(Data,7).Find(2) && !Cache.Get(Data,7).Find(8));
    FString Lower=Data;
    Lower[9]='d';
    TestFalse(TEXT("case-only edit invalidates cached art"),Cache.Get(Lower,7).Find(0)!=nullptr);
    TestTrue(TEXT("valid after repair"),Cache.Get(Data,7).Find(0)!=nullptr);
    TestFalse(TEXT("empty after return to base"),Cache.Get(FString(),7).Find(0)!=nullptr);
    for(FIntPoint Size:{FIntPoint(960,540),FIntPoint(1024,768),FIntPoint(1280,720),FIntPoint(1440,810),
        FIntPoint(1920,1080),FIntPoint(2560,1080),FIntPoint(3840,2160)}){
        const float S=FMath::Min(Size.X/1440.f,Size.Y/810.f);
        const auto Start=ArenaSlotArt::CellRect(Size.X,Size.Y,0,0);
        const auto End=ArenaSlotArt::CellRect(Size.X,Size.Y,7,7);
        TestTrue(TEXT("integer grid clears keys, status, name and count"),Start.Width()>=2 &&
            Start.Min.X>Size.X-304*S && Start.Min.Y>Size.Y-64*S &&
            End.Max.X<Size.X-258*S && End.Max.Y<Size.Y-24*S &&
            End.Max.X-Start.Min.X==8*Start.Width() && End.Max.Y-Start.Min.Y==8*Start.Height());
    }
    return !HasAnyErrors();
}
#endif
