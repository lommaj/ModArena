// Included by FModBrowserTest::RunTest, inside its isolated TestFolder.
{
    auto RequiresRecipe=[](const TCHAR* Name,const TCHAR* Ver=TEXT("1.0.0")){
        return FString::Printf(TEXT("{\"id\":\"%s\",\"version\":\"%s\"}"),Name,Ver);
    };
    auto RecipeWith=[](const TCHAR* Name,const FString& Parents,const TCHAR* Settings,const TCHAR* Ver=TEXT("1.0.0")){
        return FString::Printf(TEXT("{\"api\":1,\"id\":\"%s\",\"version\":\"%s\",\"author\":\"Cliff\",")
            TEXT("\"rights\":\"Test only\",\"dependencies\":[%s],\"rules\":{%s}}"),Name,Ver,*Parents,Settings);
    };
    const auto DepBrowser=MakeShared<FModBrowser>();
    auto PublishRecipe=[&](const FString& Data){
        DepBrowser->Stage(Data);
        DepBrowser->Install();
    };
    auto RefuseRecipe=[&](const TCHAR* Label,const FString& Data){
        DepBrowser->Stage(Data);
        TestTrue(Label,DepBrowser->PendingId.IsEmpty() && !DepBrowser->Message.IsEmpty());
    };
    const FString Foundation=RequiresRecipe(TEXT("Foundry"));
    const FString ParentRef=RequiresRecipe(TEXT("ProofBase"));
    const FString ChildData=RecipeWith(TEXT("ProofWing"),ParentRef,TEXT("\"Goal\":21"));
    RefuseRecipe(TEXT("missing community parent"),ChildData);

    // Upgrade the root once, so a rollback and an upgrade are both possible.
    PublishRecipe(RecipeWith(TEXT("ProofBase"),Foundation,TEXT("\"Speed\":945"),TEXT("0.9.0")));
    PublishRecipe(RecipeWith(TEXT("ProofBase"),Foundation,TEXT("\"Speed\":955")));
    const FString RootPin=FModBrowser::NetworkPin(TEXT("ProofBase"));
    TestTrue(TEXT("community root on Foundry"),RootPin.Len()==64 &&
        DepBrowser->Previous.FindRef(TEXT("ProofBase"))==TEXT("0.9.0"));
    RefuseRecipe(TEXT("upgrade cannot depend on its own installed version"),
        RecipeWith(TEXT("ProofBase"),ParentRef,TEXT("\"Goal\":2"),TEXT("1.1.0")));
    RefuseRecipe(TEXT("requires active exact version, not an inactive receipt"),
        RecipeWith(TEXT("ProofWing"),RequiresRecipe(TEXT("ProofBase"),TEXT("0.9.0")),TEXT("\"Goal\":21")));
    RefuseRecipe(TEXT("two valid parents refused"),RecipeWith(TEXT("ProofWing"),ParentRef+TEXT(",")+Foundation,TEXT("\"Goal\":21")));
    const FString RootUpgrade=RecipeWith(TEXT("ProofBase"),Foundation,TEXT("\"Speed\":965"),TEXT("1.1.0"));
    auto EarlyReview=MakeShared<FModBrowser>();
    EarlyReview->Stage(RootUpgrade);
    TestTrue(TEXT("unreferenced parent can be reviewed for update"),EarlyReview->PendingId==TEXT("ProofBase"));
    DepBrowser->Stage(ChildData);
    const FString ReviewText=FString::Join(DepBrowser->Details,TEXT("\n"));
    TestTrue(TEXT("child review discloses parent pin and effective rules"),DepBrowser->PendingId==TEXT("ProofWing") &&
        ReviewText.Contains(TEXT("ProofBase@1.0.0")) && ReviewText.Contains(TEXT("Speed=955")) &&
        ReviewText.Contains(TEXT("Fov=106")) && ReviewText.Contains(TEXT("Goal=21")));
    DepBrowser->Install();
    PublishRecipe(RecipeWith(TEXT("ProofLink"),RequiresRecipe(TEXT("ProofWing")),TEXT("\"Speed\":985")));
    PublishRecipe(RecipeWith(TEXT("ProofTail"),RequiresRecipe(TEXT("ProofLink")),TEXT("\"Friction\":7")));
    FString TailPin;
    TestTrue(TEXT("four community layers plus Foundry, descendant override wins"),
        FModBrowser::Resolve(TEXT("ProofTail"),Ini,Summary,Error,&TailPin) && TailPin.Len()==64 &&
        Ini.Contains(TEXT("Speed=985\n")) && !Ini.Contains(TEXT("Speed=955\n")) &&
        Ini.Contains(TEXT("Friction=7\n")) && Ini.Contains(TEXT("Goal=21\n")) && Ini.Contains(TEXT("Fov=106\n")));
    {
        FArenaCommunityPlan Resolved;
        if(!TestTrue(TEXT("offer built from the verified four-layer snapshot"),
            FModBrowser::NetworkPin(TEXT("ProofTail"),&Resolved)==TailPin &&
            Resolved.Packages.Num()==4 && Resolved.Packages[0].Peer==RootPin &&
            Resolved.Packages[3].Peer==TailPin && Resolved.ParentPins().Len()==194)) return false;
        TArray<FString> Receipts;
        for(const auto& Part:Resolved.Packages) Receipts.Add(Part.Receipt);
        const FString Flag=TEXT("-ArenaHostReceipt=");
        const FString Requested=Flag+FString::Join(Receipts,TEXT(","));
        const FString FullCmd=TEXT("ModArenaServer -NoSound ")+Requested+TEXT(" -log");
        TestTrue(TEXT("host checks every local receipt in load order"),
            Resolved.HostRequested(*FullCmd) && Resolved.MatchesHost(*FullCmd));
        if(FParse::Param(FCommandLine::Get(),TEXT("ArenaExportProof"))){
            // Persist the product's real installer output for isolated host tests.
            auto& Files=IFileManager::Get();
            const FString Export=FPaths::ProjectSavedDir()/TEXT("ReviewedFixture");
            if(Files.DirectoryExists(*Export) || !Files.MakeDirectory(*Export,true)) return false;
            for(const auto& Part:Resolved.Packages){
                FString Name,Ver;
                if(!Part.Identity.Split(TEXT("@"),&Name,&Ver)) return false;
                for(const TCHAR* Ext:{TEXT(""),TEXT(".pin"),TEXT(".a"),TEXT(".b")}){
                    const FString FileName=Name+Suffix+Ext;
                    const FString From=TestFolder/FileName;
                    if(Files.FileExists(*From) && Files.Copy(*(Export/FileName),*From,false)!=COPY_OK)
                        return false;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("HOST_FIXTURE exported packages=%d"),Resolved.Packages.Num());
        }
        Receipts.Swap(1,2);
        TestFalse(TEXT("reordered plan refused"),Resolved.MatchesHost(*(Flag+FString::Join(Receipts,TEXT(",")))));
        TestFalse(TEXT("truncated plan refused"),Resolved.MatchesHost(*Requested.LeftChop(1)));
        TestFalse(TEXT("duplicate pin argument refused"),Resolved.MatchesHost(*(Requested+TEXT(" ")+Requested)));
        TestFalse(TEXT("empty pin argument refused"),Resolved.MatchesHost(*Flag));
        TestTrue(TEXT("explicitly malformed host argument is not optional"),
            Resolved.HostRequested(*Flag) && Resolved.HostRequested(TEXT("-ArenaHostReceipt")));
        TestTrue(TEXT("missing parent named first"),Resolved.Mismatch(TEXT(""))==TEXT("Open Mods for ProofBase@1.0.0. Retry."));
        TestTrue(TEXT("first changed dependency named"),Resolved.Mismatch(RootPin)==TEXT("Open Mods for ProofWing@1.0.0. Retry."));
        const FString Hint=Resolved.Mismatch(Resolved.ParentPins());
        TestTrue(TEXT("leaf named after parents match"),Hint==TEXT("Open Mods for ProofTail@1.0.0. Retry.") && Resolved.IsMismatch(Hint));
        for(const TCHAR* Unsafe:{TEXT("Open Mods for ../path@1.0.0. Retry."),TEXT("Open Mods for Lite@v1. Retry."),
            TEXT("Open Mods for Lite@1.0.0. Retry. https://example.com"),TEXT("Open Mods for bad id@1.0.0. Retry.")})
            TestFalse(TEXT("untrusted server text blocked"),Resolved.IsMismatch(Unsafe));
        Resolved.Packages[0].Receipt.Reset();
        TestFalse(TEXT("unreviewed dependency cannot be used in Docker"),Resolved.MatchesHost(*Requested));
        TestTrue(TEXT("failed resolution clears the whole plan"),
            FModBrowser::NetworkPin(TEXT("Missing"),&Resolved).IsEmpty() && Resolved.Packages.IsEmpty());
    }
    RefuseRecipe(TEXT("fifth community layer refused"),
        RecipeWith(TEXT("ProofOver"),RequiresRecipe(TEXT("ProofTail")),TEXT("\"Goal\":18")));
    auto ChainIntact=[&](){
        return FModBrowser::NetworkPin(TEXT("ProofBase"))==RootPin && FModBrowser::NetworkPin(TEXT("ProofTail"))==TailPin;
    };
    EarlyReview->Install();
    TestTrue(TEXT("installation rechecks dependents created after review"),ChainIntact());
    PublishRecipe(RootUpgrade);
    TestTrue(TEXT("active children prevent parent replacement"),ChainIntact());
    DepBrowser->ReviewPrevious(TEXT("ProofBase"));
    DepBrowser->Install();
    TestTrue(TEXT("active children prevent parent rollback"),ChainIntact());
    DepBrowser->Remove(TEXT("ProofWing"));
    TestTrue(TEXT("middle of dependency chain cannot be removed"),ChainIntact());
    for(const TCHAR* Name:{TEXT("ProofTail"),TEXT("ProofLink"),TEXT("ProofWing")}) DepBrowser->Remove(Name);
    PublishRecipe(RootUpgrade);
    TestTrue(TEXT("leaf-first removal unlocks parent update"),DepBrowser->Versions.FindRef(TEXT("ProofBase"))==TEXT("1.1.0"));
    DepBrowser->Remove(TEXT("ProofBase"));
    TestTrue(TEXT("unreferenced root removable"),FModBrowser::NetworkPin(TEXT("ProofBase")).IsEmpty());

    // Local profiles can change outside the browser. A metadata-only edit
    // must invalidate a pending review, even though the merged INI is identical.
    auto WriteLocal=[&](const TCHAR* Name,const FString& Data){
        TestTrue(TEXT("write isolated local recipe"),FFileHelper::SaveStringToFile(Data,
            *(TestFolder/(FString(Name)+Suffix)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    };
    const FString LocalBase=RecipeWith(TEXT("HandBase"),FString(),TEXT("\"Speed\":900"));
    const FString EditedBase=LocalBase.Replace(TEXT("Cliff"),TEXT("Vale"));
    const FString LocalChild=RecipeWith(TEXT("HandLeaf"),RequiresRecipe(TEXT("HandBase")),TEXT("\"Goal\":13"));
    WriteLocal(TEXT("HandBase"),LocalBase);
    DepBrowser->Stage(LocalChild);
    const FString FirstPlan=DepBrowser->Plan;
    WriteLocal(TEXT("HandBase"),EditedBase);
    DepBrowser->Install();
    TestTrue(TEXT("stale metadata consent cannot install child"),FirstPlan.Len()==64 &&
        !IFileManager::Get().FileExists(*(TestFolder/TEXT("HandLeaf.profile.json"))));
    DepBrowser->Stage(LocalChild);
    TestTrue(TEXT("re-review binds new parent identity"),DepBrowser->Plan.Len()==64 && DepBrowser->Plan!=FirstPlan);
    DepBrowser->Install();
    const FString ReviewedPin=FModBrowser::NetworkPin(TEXT("HandLeaf"));
    WriteLocal(TEXT("HandBase"),LocalBase);
    TestTrue(TEXT("changed parent invalidates managed child"),ReviewedPin.Len()==64 && FModBrowser::NetworkPin(TEXT("HandLeaf")).IsEmpty());
    WriteLocal(TEXT("HandBase"),EditedBase);
    DepBrowser->Remove(TEXT("HandLeaf"));
    WriteLocal(TEXT("HandBase"),LocalBase);
    PublishRecipe(LocalChild);
    const FString AlternatePin=FModBrowser::NetworkPin(TEXT("HandLeaf"));
    TestTrue(TEXT("network pin includes parent metadata"),AlternatePin.Len()==64 && AlternatePin!=ReviewedPin);
    DepBrowser->Remove(TEXT("HandLeaf"));
    DepBrowser->Remove(TEXT("HandBase"));

    // A dependency can be removed and reinstalled between review and consent.
    // The same recipe from a different origin must still match the same peer,
    // but must not be accepted in place of the source the player saw.
    {
        const FString RootData=RecipeWith(TEXT("OriginBase"),Foundation,TEXT("\"Speed\":935"));
        const FString MiddleData=RecipeWith(TEXT("OriginLink"),RequiresRecipe(TEXT("OriginBase")),TEXT("\"Goal\":17"));
        const FString LeafData=RecipeWith(TEXT("OriginLeaf"),RequiresRecipe(TEXT("OriginLink")),TEXT("\"Goal\":22"));
        const FString FirstSource=TEXT("https://github.com/example/first");
        const FString SecondSource=TEXT("https://github.com/example/other");
        auto SetBases=[&](const FString& RootSource){
            DepBrowser->Stage(RootData,RootSource);
            DepBrowser->Install();
            PublishRecipe(MiddleData);
        };
        SetBases(FirstSource);
        const FString MiddlePin=FModBrowser::NetworkPin(TEXT("OriginLink"));
        auto Reviewer=MakeShared<FModBrowser>();
        Reviewer->Stage(LeafData);
        const FString Before=Reviewer->Plan;
        const auto& Lines=Reviewer->Details;
        const int32 Grandparent=Lines.IndexOfByKey(FString(TEXT("Requires OriginBase@1.0.0")));
        const int32 Middle=Lines.IndexOfByKey(FString(TEXT("Requires OriginLink@1.0.0")));
        TestTrue(TEXT("review discloses ordered origin, author and rights for inherited profiles"),
            Grandparent>=0 && Middle>Grandparent+3 && Lines[Grandparent+1]==TEXT("From   /   ")+FirstSource &&
            Lines[Grandparent+2]==TEXT("Author   /   Cliff") && Lines[Grandparent+3]==TEXT("Rights   /   Test only") &&
            Lines.IsValidIndex(Middle+1) && Lines[Middle+1]==TEXT("From   /   local"));
        DepBrowser->Remove(TEXT("OriginLink"));
        DepBrowser->Remove(TEXT("OriginBase"));
        SetBases(SecondSource);
        TestTrue(TEXT("origin-only change does not affect peers"),MiddlePin.Len()==64 &&
            MiddlePin==FModBrowser::NetworkPin(TEXT("OriginLink")));
        Reviewer->Install();
        TestTrue(TEXT("reinstalled grandparent from another source invalidates pending consent"),
            Reviewer->PendingId.IsEmpty() && Reviewer->Message.Contains(TEXT("reviewed plan changed")) &&
            FModBrowser::NetworkPin(TEXT("OriginLeaf")).IsEmpty());
        Reviewer->Stage(LeafData);
        TestTrue(TEXT("fresh review pins the new source"),Before.Len()==64 && Reviewer->Plan.Len()==64 &&
            Reviewer->Plan!=Before && Reviewer->Details.Contains(TEXT("From   /   ")+SecondSource));
        Reviewer->Install();
        TestTrue(TEXT("fresh consent installs new plan"),FModBrowser::NetworkPin(TEXT("OriginLeaf")).Len()==64);
        for(const TCHAR* Name:{TEXT("OriginLeaf"),TEXT("OriginLink"),TEXT("OriginBase")}) DepBrowser->Remove(Name);
    }

    WriteLocal(TEXT("CycleNorth"),RecipeWith(TEXT("CycleNorth"),RequiresRecipe(TEXT("CycleSouth")),TEXT("\"Goal\":2")));
    WriteLocal(TEXT("CycleSouth"),RecipeWith(TEXT("CycleSouth"),RequiresRecipe(TEXT("CycleNorth")),TEXT("\"Goal\":3")));
    TestTrue(TEXT("circular local profiles return no partial rules or pin"),
        !FModBrowser::Resolve(TEXT("CycleNorth"),Ini,Summary,Error,&TailPin) && Ini.IsEmpty() && Summary.IsEmpty() &&
        TailPin.IsEmpty() && !Error.IsEmpty());
    RefuseRecipe(TEXT("cannot install on cyclic parents"),
        RecipeWith(TEXT("CycleLeaf"),RequiresRecipe(TEXT("CycleSouth")),TEXT("\"Goal\":4")));
    for(const TCHAR* Name:{TEXT("CycleNorth"),TEXT("CycleSouth")})
        IFileManager::Get().Delete(*(TestFolder/(FString(Name)+Suffix)),true,false,true);
}
