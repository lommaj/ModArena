// FModBrowserTest provides a disposable installation directory and a mock origin.
{
    FString Tempo;
    if(!TestTrue(TEXT("TempoDuel source"),FFileHelper::LoadFileToString(Tempo,
        *(FPaths::ProjectDir()/TEXT("Mods/Fixtures/TempoDuel.profile.json"))))) return false;
    const FString TempoId=TEXT("TempoDuel");
    FRevision FirstTempo;
    if(!TestTrue(TEXT("API 4 canonical selected-slot resources"),FirstTempo.Init(Tempo,Source,0,Error) &&
        FirstTempo.Rules.CatalogMask==7 && FirstTempo.Rules.CatalogResources==TEXT("0:0|4:5|16:8") &&
        FirstTempo.Rules.Ini.EndsWith(TEXT("CatalogMask=7\nCatalogArt=")+FirstTempo.Rules.CatalogArt+
            TEXT("\nCatalogResources=0:0|4:5|16:8\n")))) return false;
    auto BadResource=[&](const TCHAR* Key,const TCHAR* Replacement){
        const FString Invalid=Tempo.Replace(Key,Replacement,ESearchCase::CaseSensitive);
        TestFalse(TEXT("resource mutation found"),Tempo.Equals(Invalid,ESearchCase::CaseSensitive));
        Reject(Key,Invalid);
    };
    BadResource(TEXT("\"api\": 4"),TEXT("\"api\": 3"));
    BadResource(TEXT("\"art\":"),TEXT("\"optional\":"));
    BadResource(TEXT("\"resources\":"),TEXT("\"Resources\":"));
    BadResource(TEXT("\"resources\": ["),TEXT("\"resources\": [{\"charges\":0,\"seconds\":0},"));
    BadResource(TEXT("\"charges\": 4"),TEXT("\"charges\":4,\"bonus\":1"));
    BadResource(TEXT("\"charges\": 4"),TEXT("\"charges\":4,\"charges\":5"));
    BadResource(TEXT("\"charges\": 4"),TEXT("\"Charges\":4"));
    BadResource(TEXT("\"charges\": 0"),TEXT("\"charges\":1"));
    BadResource(TEXT("\"seconds\": 0"),TEXT("\"seconds\":2"));
    for(const TCHAR* N:{TEXT("0"),TEXT("-1"),TEXT("4.0"),TEXT("4e0"),TEXT("100"),TEXT("\"4\""),TEXT("true"),TEXT("null")})
        BadResource(TEXT("\"charges\": 4"),*(FString(TEXT("\"charges\":"))+N));
    BadResource(TEXT("\"seconds\": 5"),TEXT("\"seconds\":1"));
    BadResource(TEXT("\"seconds\": 5"),TEXT("\"seconds\":61"));
    const FString Sparse=Tempo.Replace(TEXT("\"fan\""),TEXT("\"orbit\"")).Replace(TEXT("\"burst\""),TEXT("\"field\""));
    Reject(TEXT("orbit has no charges"),Sparse);
    Browser->Stage(Sparse.Replace(TEXT("\"charges\": 4"),TEXT("\"charges\": 0")),Source);
    TestTrue(TEXT("sparse orbit and field timing follows action order"),Browser->PendingId==TempoId &&
        Browser->Details.Contains(TEXT("Unlimited   /   Respawn 5s")) &&
        Browser->Details.Contains(TEXT("16 charges   /   Respawn 8s")));
    Browser->Stage(Tempo,Source);
    TestTrue(TEXT("charges and respawns shown before install"),Browser->ArtReview.Num()==3 &&
        Browser->Details.Contains(TEXT("Unlimited   /   Starter")) &&
        Browser->Details.Contains(TEXT("4 charges   /   Respawn 5s")) &&
        Browser->Details.Contains(TEXT("16 charges   /   Respawn 8s")) && FModBrowser::NetworkPin(TempoId).IsEmpty());
    Browser->Install();
    const FString More=Tempo.Replace(TEXT("\"charges\": 4"),TEXT("\"charges\": 5"));
    for(const FString& Variant:{More,Tempo.Replace(TEXT("\"seconds\": 5"),TEXT("\"seconds\": 6"))}){
        FRevision Alternate;
        TestTrue(TEXT("same version resource edit changes peer and receipt"),Alternate.Init(Variant,Source,0,Error) &&
            Alternate.Hash!=FirstTempo.Hash && PeerPin(Alternate)!=PeerPin(FirstTempo));
        Reject(TEXT("cannot replace same version"),Variant);
    }
    FString NewTempo=More;
    const int32 VersionAt=NewTempo.Find(TEXT("1.0.0"));
    if(VersionAt==INDEX_NONE) return false;
    NewTempo[VersionAt+2]='1';
    FRevision SecondTempo;
    if(!TestTrue(TEXT("valid newer version"),SecondTempo.Init(NewTempo,Source,1,Error))) return false;
    auto CheckTempo=[&](const FRevision& ExpectedTempo,int32 Generation){
        FHistory History;
        TestTrue(TEXT("active revision, inventory, receipt and peer agree"),History.Open(TempoId,Error) &&
            History.Current.Serial==Generation && History.Current.Hash==ExpectedTempo.Hash &&
            FModBrowser::Resolve(TempoId,Ini,Summary,Error) && Ini==ExpectedTempo.Rules.Ini &&
            FModBrowser::NetworkPin(TempoId)==PeerPin(ExpectedTempo));
    };
    Browser->Stage(NewTempo,Source);
    TestTrue(TEXT("resource-only update compares both catalogs"),Browser->Updating && Browser->ArtReview.Num()==6 &&
        Browser->Details.Contains(TEXT("Previous arena@1 selection")) &&
        Browser->Details.Contains(TEXT("4 charges   /   Respawn 5s")) &&
        Browser->Details.Contains(TEXT("5 charges   /   Respawn 5s")));
    Browser->Cancel();
    Browser->Install();
    CheckTempo(FirstTempo,0);
    Browser->Stage(NewTempo,Source);
    Browser->Install();
    CheckTempo(SecondTempo,1);
    // No restart or cleanup between rollback, replay and another rollback.
    for(int32 Generation=2;Generation<=4;++Generation){
        Browser->ReviewPrevious(TempoId);
        TestTrue(TEXT("previous resource policy reviewed"),Browser->RollingBack && Browser->ArtReview.Num()==6);
        Browser->Install();
        CheckTempo(Generation%2 ? SecondTempo : FirstTempo,Generation);
    }
    Browser->Remove(TempoId);
    TestTrue(TEXT("removing reviewed resources clears pin"),FModBrowser::NetworkPin(TempoId).IsEmpty());
}
