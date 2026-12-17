// Included by the community test after installing a two-level stock selection.
{
    const FString Name=TEXT("Lite"),PinFile=BasePath+TEXT(".pin");
    auto& Manager=IFileManager::Get();
    auto Put=[](const FString& File,const FString& Value){
        return FFileHelper::SaveStringToFile(Value,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    };
    auto Read=[](const FString& File){
        FString Value;
        LoadBounded(File,Value,MaxBytes+1400);
        return Value;
    };
    auto Dormant=[&](){
        Browser->Refresh();
        return Browser->Inactive.Contains(Name) && !Browser->Installed.Contains(Name) &&
            FModBrowser::NetworkPin(Name).IsEmpty();
    };
    const FString Initial=Read(PinFile);
    const FString SourceParent=Read(ParentPath+TEXT(".pin"));
    Stock.Hash=Stock.Digest();
    const FString Outdated=Stock.Encode();
    TestTrue(TEXT("corrupt stamp stays unavailable"),Put(PinFile,TEXT("x")+Initial) &&
        Dormant() && !Browser->Reviewable.Contains(Name));
    Browser->ReviewInactive(Name);
    TestTrue(TEXT("corrupt review not offered"),Browser->PendingId.IsEmpty());
    TestTrue(TEXT("edited discovery file cannot enter recovery"),Put(PinFile,Outdated) &&
        Put(BasePath,Derived+TEXT(" ")) && Dormant() && !Browser->Reviewable.Contains(Name));
    TestTrue(TEXT("missing discovery file is visible but inactive"),Manager.Delete(*BasePath) &&
        Dormant() && !Browser->Reviewable.Contains(Name));
    TestTrue(TEXT("catalog drift can be reviewed"),Put(BasePath,Derived) && Dormant() &&
        Browser->Reviewable.Contains(Name));
    Browser->ReviewInactive(Name);
    TestTrue(TEXT("compare intact selection, old receipt and new review"),Browser->Recovering &&
        !Browser->ReviewReady && Browser->Details.Contains(Stock.Hash.Left(32)) &&
        Browser->Details.Contains(TEXT("Slot 9   PLASMA CANNON   /   field")));
    Browser->Install();
    Browser->Cancel();
    TestTrue(TEXT("declining review leaves bytes untouched"),Dormant() &&
        Read(PinFile)==Outdated && Read(BasePath)==Derived);
    Browser->ReviewInactive(Name);
    Browser->ReviewReady=true;
    TestTrue(TEXT("change receipt during review"),Put(PinFile,Initial));
    Browser->Install();
    TestTrue(TEXT("stale consent rejected"),Browser->Message.Contains(TEXT("reviewed plan changed")) &&
        FModBrowser::NetworkPin(Name)==OldPin);
    TestTrue(TEXT("uncommitted staging file ignored"),Put(PinFile,Outdated) &&
        Put(BasePath+TEXT(".stage"),TEXT("partial")) && Dormant());
    Browser->ReviewInactive(Name);
    Browser->ReviewReady=true;
    Browser->Install();
    TestTrue(TEXT("approved catalog restores original selection with current peer identity"),
        FModBrowser::NetworkPin(Name)==OldPin && OldPin!=PeerPin(Stock) &&
        Read(ParentPath+TEXT(".pin"))==SourceParent && Read(BasePath+TEXT(".stage"))==TEXT("partial"));
    Manager.Delete(*(BasePath+TEXT(".stage")));
    // Replace a parent with a different valid same-version definition outside
    // the installer to simulate a restored dependency on another machine.
    FRevision OtherRoot;
    const FString UpdatedRoot=Parent.Replace(TEXT("\"Test\""),TEXT("\"Other\""));
    TestTrue(TEXT("prepare changed dependency"),OtherRoot.Init(UpdatedRoot,Source,0,Error) &&
        Put(ParentPath,UpdatedRoot) && Put(ParentPath+TEXT(".pin"),OtherRoot.Encode()) &&
        Dormant() && Browser->Reviewable.Contains(Name));
    Browser->ReviewInactive(Name);
    Browser->ReviewReady=true;
    Browser->Install();
    const FString Different=FModBrowser::NetworkPin(Name);
    TestTrue(TEXT("explicitly approved new parent changes peer identity"),Different.Len()==64 && Different!=OldPin);
    TestTrue(TEXT("restore initial parent"),Put(ParentPath,Parent) &&
        Put(ParentPath+TEXT(".pin"),SourceParent) && Dormant());
    Browser->ReviewInactive(Name);
    Browser->ReviewReady=true;
    Browser->Install();
    TestTrue(TEXT("repair over alternating upgrade slots remains usable"),FModBrowser::NetworkPin(Name)==OldPin);
    TArray<FString> Copies;
    Manager.FindFiles(Copies,*(TestFolder/TEXT("Recovery-*")),false,true);
    bool SavedOriginal=false;
    for(const FString& Copy:Copies){
        const FString Dir=TestFolder/Copy;
        SavedOriginal|=Read(Dir/FPaths::GetCleanFilename(PinFile))==Outdated &&
            Read(Dir/FPaths::GetCleanFilename(BasePath))==Derived;
        for(const TCHAR* Ext:{TEXT(""),TEXT(".pin"),TEXT(".a"),TEXT(".b")})
            Manager.Delete(*(Dir/(FPaths::GetCleanFilename(BasePath)+Ext)),false,false,true);
        Manager.DeleteDirectory(*Dir,false,false);
    }
    TestTrue(TEXT("three distinct local recovery snapshots"),Copies.Num()==3 && SavedOriginal);
}
