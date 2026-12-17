// The community test runs inside its own GUID directory. Use the actual
// reader, version store and async completion gate without an external upload.
{
    auto Gallery=MakeShared<FModBrowser>();
    auto& Store=IFileManager::Get();
    const FString Inbox=LocalFolder(false);
    const FString LocalPath=Inbox/TEXT("Lite.json");
    const FString Excluded=Inbox/TEXT("Lite.cmd");
    Store.MakeDirectory(*Inbox,true);
    ON_SCOPE_EXIT {
        Store.Delete(*LocalPath,false,false,true);
        Store.Delete(*Excluded,false,false,true);
        Store.DeleteDirectory(*Inbox,false,false);
    };
    auto WriteLocal=[&](const FString& Contents){
        return FFileHelper::SaveStringToFile(Contents,*LocalPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    };
    auto SelectLocal=[&](){
        Gallery->BrowseFiles();
        Gallery->FileIndex=Gallery->RecipeFiles.IndexOfByPredicate([](const FLocalRecipeFile& File){
            return !File.Example && File.Id==TEXT("Lite");
        });
        Gallery->ReviewFile();
    };
    TestTrue(TEXT("stage inert extension"),FFileHelper::SaveStringToFile(Minimal,*Excluded));
    Gallery->BrowseFiles();
    TestTrue(TEXT("exactly four distributed examples and no scripts"),Gallery->RecipeFiles.Num()==4);
    for(int32 Slot=0;Slot<Gallery->RecipeFiles.Num();++Slot){
        Gallery->FileIndex=Slot;
        Gallery->ReviewFile();
        TestTrue(TEXT("examples require review"),Gallery->SelectedFile()->Example &&
            Gallery->PendingId==Gallery->SelectedFile()->Id && Gallery->ReadAllPages && !Gallery->CanConfirm());
        Gallery->ReviewReady=true;
        Gallery->Page=Gallery->PageCount()-1;
        const FString LocalId=Gallery->PendingId;
        Gallery->Install();
        FModBrowser NewSession;
        NewSession.Refresh();
        TestTrue(TEXT("local example survives restart without GitHub"),NewSession.Installed.Contains(LocalId) &&
            NewSession.GitHubSources.IsEmpty() && !FModBrowser::NetworkPin(LocalId).IsEmpty());
        NewSession.Remove(LocalId);
        TestTrue(TEXT("only the installed files removed"),FModBrowser::NetworkPin(LocalId).IsEmpty());
        Gallery->BrowseFiles();
    }
    for(const FString& Rejected:{FString(TEXT("{")),FString::ChrN(MaxBytes+1,'x'),Minimal.Replace(TEXT("Lite"),TEXT("Switched"))}){
        TestTrue(TEXT("bad local fixture"),WriteLocal(Rejected));
        SelectLocal();
        TestTrue(TEXT("invalid local import rejected"),!Gallery->PendingFile.IsSet() && Gallery->PendingId.IsEmpty() &&
            !Gallery->Message.IsEmpty() && !Store.FileExists(*BasePath));
    }
    TestTrue(TEXT("write local input"),WriteLocal(Minimal));
    SelectLocal();
    TestTrue(TEXT("initial local review"),Gallery->PendingId==TEXT("Lite") && !Gallery->ReviewReady);
    Gallery->Cancel();
    Gallery->Install();
    TestFalse(TEXT("cancel writes nothing"),Store.FileExists(*BasePath));
    SelectLocal();
    Gallery->ReviewReady=true;
    Gallery->Page=Gallery->PageCount()-1;
    // A case-only change must be detected even though common FString equality ignores case.
    TestTrue(TEXT("replace candidate"),WriteLocal(Minimal.Replace(TEXT("Test"),TEXT("test"))));
    Gallery->Install();
    TestTrue(TEXT("changed file requires fresh review"),Gallery->Message.Contains(TEXT("File changed")) && !Store.FileExists(*BasePath));
    SelectLocal();
    Gallery->ReviewReady=true;
    Gallery->Page=Gallery->PageCount()-1;
    Gallery->Install();
    TestTrue(TEXT("local install pinned without modifying inbox"),Store.Delete(*LocalPath,true,false,true) && Active(1));
    FString OriginUrl;
    TestFalse(TEXT("local installation cannot start an update"),Gallery->PrepareUpdate(TEXT("Lite"),OriginUrl));
    Gallery->Remove(TEXT("Lite"));

    Gallery->Stage(Minimal,Source);
    Gallery->Install();
    Gallery->Refresh();
    TestTrue(TEXT("saved URL with no startup downloads"),Gallery->GitHubSources.FindRef(TEXT("Lite"))==Source && !Gallery->Busy);
    auto StartUpdate=[&](){
        if(!Gallery->PrepareUpdate(TEXT("Lite"),OriginUrl)) return uint64(0);
        Gallery->Busy=true;
        return Gallery->Serial;
    };
    auto Reply=[&](uint64 Token,const FString& Contents,int32 Status=200){
        const FTCHARToUTF8 Encoded(*Contents);
        TArray<uint8> Body;
        Body.Append(reinterpret_cast<const uint8*>(Encoded.Get()),Encoded.Length());
        Gallery->FinishRequest(Token,MoveTemp(Body),false,true,Status,OriginUrl);
    };
    const uint64 Canceled=StartUpdate();
    Gallery->Cancel();
    const uint64 Fresh=StartUpdate();
    Reply(Canceled,V2);
    TestTrue(TEXT("late reply cannot take over new check"),Fresh!=0 && Canceled!=0 && Gallery->Busy &&
        Gallery->PendingId.IsEmpty() && Active(1));
    Reply(Fresh,V2,404);
    TestTrue(TEXT("missing recipe retains current version"),!Gallery->Busy && Gallery->Message.Contains(TEXT("not found")) && Active(1));
    for(const FString& NoUpdate:{Minimal,V2.Replace(TEXT("Lite"),TEXT("Another")),Minimal.Replace(TEXT("1.0.0"),TEXT("0.9.0")),
            Minimal.Replace(TEXT("Test"),TEXT("test"))}){
        Reply(StartUpdate(),NoUpdate);
        TestTrue(TEXT("no proposal for unchanged, switched or older input"),Gallery->PendingId.IsEmpty() &&
            !Gallery->Message.IsEmpty() && Active(1));
    }
    Reply(StartUpdate(),V2);
    TestTrue(TEXT("explicit update proposal before approval"),Gallery->Updating && !Gallery->CanConfirm() &&
        Gallery->PendingId==TEXT("Lite") && Gallery->ReadAllPages && Active(1));
    Gallery->Install();
    TestTrue(TEXT("confirmation gate"),Active(1));
    Gallery->ReviewReady=true;
    Gallery->Page=Gallery->PageCount()-1;
    Gallery->Install();
    TestTrue(TEXT("update persists"),Active(2) && Gallery->GitHubSources.Contains(TEXT("Lite")));
    const uint64 Concurrent=StartUpdate();
    FModBrowser Parallel;
    Parallel.ReviewPrevious(TEXT("Lite"));
    Parallel.Install();
    Reply(Concurrent,V3);
    TestTrue(TEXT("rollback wins against a stale network response"),Gallery->Message.Contains(TEXT("Installation changed")) &&
        Gallery->PendingId.IsEmpty() && Active(1));
    TestFalse(TEXT("old menu snapshot cannot refresh a changed install"),Gallery->PrepareUpdate(TEXT("Lite"),OriginUrl));
    Gallery->Refresh();
    Gallery->Remove(TEXT("Lite"));
}
