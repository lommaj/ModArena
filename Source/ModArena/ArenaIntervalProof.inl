// Uses the isolated store in the CommunityProfiles suite.
{
    FString Data;
    if(!TestTrue(TEXT("CadenceDuel fixture"),FFileHelper::LoadFileToString(Data,
        *(FPaths::ProjectDir()/TEXT("Mods/Fixtures/CadenceDuel.profile.json"))))) return false;
    const FString Id5=TEXT("CadenceDuel");
    FRevision Start5;
    if(!TestTrue(TEXT("API 5 row order"),Start5.Init(Data,Source,0,Error) &&
        Start5.Rules.Ini.EndsWith(TEXT("CatalogIntervals=700:920|850:1200|125:240\n")))) return false;
    auto Mutate=[&](const TCHAR* Old,const TCHAR* Replacement){
        const FString Invalid=Data.Replace(Old,Replacement,ESearchCase::CaseSensitive);
        TestFalse(TEXT("fixture mutation found"),Invalid.Equals(Data,ESearchCase::CaseSensitive));
        Reject(Old,Invalid);
    };
    Mutate(TEXT("\"api\": 5"),TEXT("\"api\": 4"));
    Mutate(TEXT("\"api\": 5"),TEXT("\"api\": 5.0"));
    Mutate(TEXT("\"intervals\":"),TEXT("\"Intervals\":"));
    Mutate(TEXT("\"alternateMs\": 240"),TEXT("\"alternateMs\":240,\"extra\":8"));
    Mutate(TEXT("\"primaryMs\": 700"),TEXT("\"primaryMs\":300,\"primaryMs\":300"));
    Mutate(TEXT("\"intervals\": ["),TEXT("\"intervals\":[{\"primaryMs\":80,\"alternateMs\":81},"));
    for(const TCHAR* Value:{TEXT("0"),TEXT("-1"),TEXT("79"),TEXT("3001"),TEXT("300.0"),TEXT("3e2"),
        TEXT("true"),TEXT("null"),TEXT("\"300\""),TEXT("0300")}){
        Mutate(TEXT("\"primaryMs\": 700"),*(FString(TEXT("\"primaryMs\":"))+Value));
        Mutate(TEXT("\"alternateMs\": 240"),*(FString(TEXT("\"alternateMs\":"))+Value));
    }
    TArray<int32> V;
    TestTrue(TEXT("Sparse slots and endpoints"),ArenaIntervals::Parse(TEXT("80:3000|105:220"),257,V)
        && V.Num()==18 && V[0]==80 && V[1]==3000 && V[16]==105 && V[17]==220 &&
        ArenaIntervals::Period(V,4,false,.5f)==.5f);
    for(const TCHAR* Invalid:{TEXT("80:3000"),TEXT("80:3000|105:220|"),TEXT("80:3000|0105:220"),TEXT("80:3000|105:220x")})
        TestTrue(TEXT("Invalid table cleared"),!ArenaIntervals::Parse(Invalid,257,V) && V.IsEmpty());
    Browser->Stage(Data,Source);
    TestTrue(TEXT("Exact input delays reviewed"),Browser->Details.Contains(TEXT("Primary 700 ms   /   Alternate 920 ms")) &&
        Browser->Details.Contains(TEXT("Primary 850 ms   /   Alternate 1200 ms")) && FModBrowser::NetworkPin(Id5).IsEmpty());
    Browser->Install();
    FString Change=Data.Replace(TEXT("\"primaryMs\": 850"),TEXT("\"primaryMs\": 851"));
    FRevision Other5;
    TestTrue(TEXT("One millisecond changes approval and login"),Other5.Init(Change,Source,0,Error) &&
        Other5.Hash!=Start5.Hash && PeerPin(Other5)!=PeerPin(Start5) && FModBrowser::NetworkPin(Id5)==PeerPin(Start5));
    Reject(TEXT("No same-version replacement"),Change);
    Change[Change.Find(TEXT("1.0.0"))+2]='1';
    Browser->Stage(Change,Source);
    TestTrue(TEXT("Old and new intervals reviewed"),Browser->Updating &&
        Browser->Details.Contains(TEXT("Primary 850 ms   /   Alternate 1200 ms")) &&
        Browser->Details.Contains(TEXT("Primary 851 ms   /   Alternate 1200 ms")));
    Browser->Cancel();
    TestTrue(TEXT("Cancelled update"),FModBrowser::NetworkPin(Id5)==PeerPin(Start5));
    Browser->Stage(Change,Source);
    Browser->Install();
    TestTrue(TEXT("Approved update"),FModBrowser::NetworkPin(Id5)!=PeerPin(Start5) && !FModBrowser::NetworkPin(Id5).IsEmpty());
    Browser->ReviewPrevious(Id5);
    Browser->Install();
    TestTrue(TEXT("Rollback restores timing"),FModBrowser::NetworkPin(Id5)==PeerPin(Start5));
    Browser->Remove(Id5);
    TestTrue(TEXT("Removed timing recipe"),FModBrowser::NetworkPin(Id5).IsEmpty());
}
