// Run inside the isolated browser test, using the actual distributable fixture.
{
    FString ArtText;
    if(!TestTrue(TEXT("GlyphDuel source"),FFileHelper::LoadFileToString(ArtText,
        *(FPaths::ProjectDir()/TEXT("Mods/Fixtures/GlyphDuel.profile.json"))))) return false;
    const FString ExpectedArt=TEXT("Beacon:59D9DA:183C7E1818183C00|Swell:89ACFF:000E1F393163FE7C|Flare:FFB862:18245A3C3C5A2418");
    FRecipe Art;
    TestTrue(TEXT("API 3 data is ordered by selected slots"),Art.Parse(ArtText,Error) && Art.CatalogMask==7 &&
        Art.CatalogArt.Equals(ExpectedArt,ESearchCase::CaseSensitive) &&
        Art.Ini.EndsWith(TEXT("CatalogMask=7\nCatalogArt=")+ExpectedArt+TEXT("\n")));
    auto BadArt=[&](const TCHAR* Key,const TCHAR* Value){
        const FString Bad=ArtText.Replace(Key,Value,ESearchCase::CaseSensitive);
        TestFalse(TEXT("mutation found"),ArtText.Equals(Bad,ESearchCase::CaseSensitive));
        Reject(Key,Bad);
        TestTrue(TEXT("invalid artwork left no staged images"),Browser->ArtReview.IsEmpty());
    };
    BadArt(TEXT("\"api\": 3"),TEXT("\"api\": 2"));
    BadArt(TEXT("\"art\":"),TEXT("\"code\":"));
    BadArt(TEXT("\"name\":"),TEXT("\"name\":\"Test\",\"name\":"));
    BadArt(TEXT("\"rgb\":"),TEXT("\"path\":\"x\",\"rgb\":"));
    BadArt(TEXT("Beacon"),TEXT("Be|con"));
    BadArt(TEXT("Beacon"),TEXT("Be:con"));
    BadArt(TEXT("Beacon"),TEXT("Bea\\u0000con"));
    BadArt(TEXT("Beacon"),TEXT("Swell"));
    BadArt(TEXT("59D9DA"),TEXT("111111"));
    BadArt(TEXT("59D9DA"),TEXT("59d9da"));
    BadArt(TEXT("183C7E1818183C00"),TEXT("000E1F393163FE7C"));
    BadArt(TEXT("183C7E1818183C00"),TEXT("183C7E1818183C0G"));
    BadArt(TEXT("\"burst\""),TEXT("\"burst\",\"orbit\""));
    BadArt(TEXT("\"rights\""),TEXT("\"license\""));
    const FString OriginUrl=TEXT("https://github.com/example/glyphs");
    const FString IdArt=TEXT("GlyphDuel");
    Browser->Stage(ArtText,OriginUrl);
    TestTrue(TEXT("artwork preview before install"),Browser->PendingId==IdArt && Browser->ArtReview.Num()==3 &&
        Browser->Details.Contains(TEXT("Beacon   #59D9DA")) && FModBrowser::NetworkPin(IdArt).IsEmpty());
    for(const auto& Entry:Browser->ArtReview){
        TestTrue(TEXT("review image belongs to the adjacent name"),
            Browser->Details.IsValidIndex(Entry.Key) && Browser->Details[Entry.Key].StartsWith(Entry.Value.Name+TEXT("   #")));
    }
    Browser->Cancel();
    Browser->Install();
    TestTrue(TEXT("declining art clears preview and install"),Browser->ArtReview.IsEmpty() && FModBrowser::NetworkPin(IdArt).IsEmpty());
    Browser->Stage(ArtText,OriginUrl);
    Browser->Install();
    const FString Original=FModBrowser::NetworkPin(IdArt);
    const FString Pixel=ArtText.Replace(TEXT("183C7E1818183C00"),TEXT("183C7E1818183C01"));
    FRevision ChangedArt;
    TestTrue(TEXT("one changed pixel changes peer identity at same version"),Original.Len()==64 &&
        ChangedArt.Init(Pixel,OriginUrl,0,Error) && PeerPin(ChangedArt)!=Original);
    FString Upgrade=Pixel;
    const int32 VersionAt=Upgrade.Find(TEXT("1.0.0"));
    if(VersionAt==INDEX_NONE) return false;
    Upgrade[VersionAt+2]='1';
    Browser->Stage(Upgrade,OriginUrl);
    TestTrue(TEXT("one-pixel change previews old and new icons"),Browser->Updating && Browser->ArtReview.Num()==6 &&
        Browser->Details.Contains(TEXT("Previous arena@1 selection")) && FModBrowser::NetworkPin(IdArt)==Original);
    Browser->Cancel();
    TestEqual(TEXT("declined pixel retained prior art"),FModBrowser::NetworkPin(IdArt),Original);
    Browser->Stage(Upgrade,OriginUrl);
    Browser->Install();
    const FString Updated=FModBrowser::NetworkPin(IdArt);
    TestTrue(TEXT("reviewed pixel changes effective content"),Updated.Len()==64 && Updated!=Original &&
        FModBrowser::Resolve(IdArt,Ini,Summary,Error) && Ini.Contains(TEXT("183C7E1818183C01")));
    Browser->ReviewPrevious(IdArt);
    Browser->Install();
    TestEqual(TEXT("rollback restores reviewed art"),FModBrowser::NetworkPin(IdArt),Original);
    Browser->Remove(IdArt);
    TestTrue(TEXT("uninstall releases art"),FModBrowser::NetworkPin(IdArt).IsEmpty());
}
