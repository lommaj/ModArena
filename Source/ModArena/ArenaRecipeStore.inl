// Included inside CommunityProfiles. Only validated, data-only profiles use this store.
// The original file remains readable by older builds. A clocked pair of upgrade
// records lets the reader recover the last committed version after interruption.
struct FRevision
{
    FRecipe Rules;
    FString Origin,Text,Hash;
    int32 Serial=0;

    static FString Fingerprint(const FString& Body)
    {
        FTCHARToUTF8 Bytes(*Body,Body.Len());
        return LexToString(FBlake3::HashBuffer(Bytes.Get(),Bytes.Length()));
    }

    FString Digest() const
    {
        // The installed identity is independent of a machine's upgrade count.
        // Retain the exact encoding of existing standalone and bundled receipts.
        FString Prefix=Rules.ParentPin.IsEmpty()?FString(TEXT("rules-v1\n")):
            TEXT("rules-chain-v1\n")+Rules.ParentPin+TEXT("\n");
        if(Rules.CatalogMask){
            const TCHAR* Domain=!Rules.CatalogIntervals.IsEmpty()?TEXT("catalog-v5\n"):
                !Rules.CatalogResources.IsEmpty()?TEXT("catalog-v4\n"):
                Rules.CatalogArt.IsEmpty()?TEXT("catalog-v2\n"):TEXT("catalog-v3\n");
            Prefix=Domain+Rules.CatalogSelection+TEXT("\n")+Rules.CatalogDigest+TEXT("\n")+Prefix;
        }
        return Fingerprint(Prefix+Origin+TEXT("\n")+Rules.Ini+TEXT("\n")+Text);
    }

    FString Stamp() const
    {
        return Fingerprint(FString::FromInt(Serial)+TEXT("\n")+Origin+TEXT("\n")+Hash+TEXT("\n")+Text);
    }

    bool Init(const FString& Recipe,const FString& Source,int32 Generation,FString& Error,const TArray<FString>& Trail={})
    {
        if(!Rules.Parse(Recipe,Error,Trail)) return false;
        if(Source!=TEXT("local")){
            FString Raw;
            if(!RawUrl(Source,Raw)){Error=TEXT("Unknown source for this recipe.");return false;}
        }
        Serial=Generation;
        Origin=Source;
        Text=Recipe;
        Hash=Digest();
        return true;
    }

    FString Encode() const
    {
        return Stamp()+TEXT("\n")+FString::FromInt(Serial)+TEXT("\n")+Origin+TEXT("\n")+Hash+TEXT("\n")+Text;
    }
};

static bool LoadBounded(const FString& Path,FString& Out,int32 Limit)
{
    if(IFileManager::Get().IsSymlink(*Path)) return false;
    TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path,FILEREAD_Silent));
    if(!File || File->TotalSize()<1 || File->TotalSize()>Limit) return false;
    FBody Data;
    Data.Bytes.SetNumUninitialized(int32(File->TotalSize()));
    File->Serialize(Data.Bytes.GetData(),Data.Bytes.Num());
    return !File->IsError() && Data.Decode(Out);
}

static bool DecodeRevision(const FString& Path,const FString& Id,FRevision& R)
{
    // Inspect inactive records without requiring their old dependencies.
    // A fresh parse of the active recipe is mandatory before gameplay.
    FString Record,Stamp,Body,Sequence,Rest,Payload;
    if(!LoadBounded(Path,Record,MaxBytes+1400) || !Record.Split(TEXT("\n"),&Stamp,&Body) ||
        !Body.Split(TEXT("\n"),&Sequence,&Rest) || !Rest.Split(TEXT("\n"),&R.Origin,&Payload) ||
        !Payload.Split(TEXT("\n"),&R.Hash,&R.Text) || Sequence.Len()>9 ||
        !LexTryParseString(R.Serial,*Sequence) || R.Serial<0 || FString::FromInt(R.Serial)!=Sequence ||
        R.Hash.Len()!=64 || R.Stamp()!=Stamp) return false;
    for(TCHAR Ch:R.Hash) if(!FChar::IsHexDigit(Ch)) return false;
    TSharedPtr<FJsonObject> Doc;
    TMap<FString,FString> Literals;
    return ReadTokens(R.Text,Literals) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(R.Text),Doc) &&
        Doc && TextField(*Doc,TEXT("id"),R.Rules.Id) && R.Rules.Id.Equals(Id,ESearchCase::IgnoreCase) &&
        TextField(*Doc,TEXT("version"),R.Rules.Pin) && Version(R.Rules.Pin);
}

struct FHistory
{
    FString Path;
    FRevision Current,Prior;
    bool Exists=false,Managed=false,Stale=false;
    // A stale history must remain unavailable to every normal reader.
    bool MatchesRepair(const FString& Body,const FString& Origin) const
    {
        return Stale && Current.Text==Body && Current.Origin==Origin;
    }
    FString Slot(int32 N) const {return Path+(N==0?TEXT(".pin"):N%2?TEXT(".a"):TEXT(".b"));}
    bool Open(const FString& Id,FString& Error,const TArray<FString>& Trail={})
    {
        Error=TEXT("Missing or unsafe community profile.");
        if(!PathFor(Id,Path)) return false;
        auto& Files=IFileManager::Get();
        for(int32 I=0;I<3;++I) if(Files.IsSymlink(*Slot(I))) return false;
        if(!Files.FileExists(*Path)){
            // An interrupted install or removal may leave receipts alone.
            // Ignore them until explicit reinstallation. Never touch a foreign file.
            for(int32 I=0;I<3;++I){
                if(!Files.FileExists(*Slot(I))) continue;
                FRevision R;
                if(!DecodeRevision(Slot(I),Id,R) || Slot(R.Serial)!=Slot(I)) return false;
            }
            return true;
        }
        FString Raw;
        if(!LoadBounded(Path,Raw,MaxBytes)) return false;
        if(Files.FileExists(*Slot(0))){
            Managed=true;
            if(!DecodeRevision(Slot(0),Id,Current) || Current.Serial!=0 || Current.Text!=Raw){
                Error=TEXT("The pinned original changed. Restore the reviewed copy.");
                return false;
            }
        }else if(Files.FileExists(*Slot(1)) || Files.FileExists(*Slot(2)) ||
                 !Current.Init(Raw,TEXT("local"),0,Error,Trail) || !Current.Rules.Id.Equals(Id,ESearchCase::IgnoreCase)){
            Error=TEXT("Invalid local recipe or ID does not match filename.");
            return false;
        }else if(Current.Rules.CatalogMask){
            Error=TEXT("Install catalog recipes through Mods to review the selected slots.");
            return false;
        }
        Exists=true;
        for(int32 I=1;I<=2;++I){
            if(!Files.FileExists(*Slot(I))) continue;
            FRevision R;
            if(!DecodeRevision(Slot(I),Id,R) || R.Serial<1 || Slot(R.Serial)!=Slot(I)){
                Error=TEXT("Invalid upgrade record. Restore the reviewed copy.");
                return false;
            }
            if(R.Serial>Current.Serial){Prior=MoveTemp(Current);Current=MoveTemp(R);}
            else Prior=MoveTemp(R);
        }
        if(Current.Rules.Ini.IsEmpty()){
            FRevision Checked;
            if(!Checked.Init(Current.Text,Current.Origin,Current.Serial,Error,Trail)) return false;
            if(Checked.Hash!=Current.Hash){
                // Only complete managed histories with unchanged source bytes
                // and a valid, parseable selection can enter explicit review.
                Stale=Managed && (Checked.Rules.CatalogMask || !Checked.Rules.ParentPin.IsEmpty()) &&
                    Current.Serial<999999999 && (!Current.Serial || Current.Serial==Prior.Serial+1);
                Error=Stale?(Checked.Rules.CatalogMask?TEXT("Catalog or dependency changed. Review again."):
                    TEXT("Dependency changed. Review again.")):TEXT("Invalid review record. Restore the original.");
                return false;
            }
            Current=MoveTemp(Checked);
        }
        Error.Reset();
        return true;
    }
};

static bool Read(const FString& Id,FRecipe& Parsed,FString& Error)
{
    FHistory H;
    if(!H.Open(Id,Error) || !H.Exists) return false;
    Parsed=MoveTemp(H.Current.Rules);
    return true;
}

static bool Newer(const FString& A,const FString& B)
{
    TArray<FString> Left,Right;
    A.ParseIntoArray(Left,TEXT("."));
    B.ParseIntoArray(Right,TEXT("."));
    for(int32 I=0;I<3;++I){
        int32 Delta=FCString::Atoi(*Left[I])-FCString::Atoi(*Right[I]);
        if(Delta) return Delta>0;
    }
    return false;
}

// Snapshot the complete old history before replacing even an inactive slot.
// The reader never scans subfolders or treats a backup as an installation.
static bool SaveRecovery(const FHistory& H)
{
    auto& Files=IFileManager::Get();
    const FString Dir=Folder()/(TEXT("Recovery-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    if(!H.Stale || Files.IsSymlink(*Dir) || Files.DirectoryExists(*Dir) || !Files.MakeDirectory(*Dir,false)) return false;
    for(int32 I=-1;I<3;++I){
        const FString From=I<0?H.Path:H.Slot(I);
        if(I>0 && !Files.FileExists(*From)) continue;
        const FString To=Dir/FPaths::GetCleanFilename(From);
        FString Before,After;
        if(!LoadBounded(From,Before,MaxBytes+1400) || Files.IsSymlink(*To) ||
            Files.Copy(*To,*From,false,false)!=COPY_OK || !LoadBounded(To,After,MaxBytes+1400) || Before!=After)
            return false;
    }
    return true;
}

static bool Publish(const FHistory& H,const FRevision& Next)
{
    auto& Files=IFileManager::Get();
    if(!Files.MakeDirectory(*Folder(),true)) return false;
    const FString Target=H.Slot(Next.Serial);
    const FString Temp=Folder()/(FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT(".stage"));
    auto Save=[&](const FString& Data){
        return FFileHelper::SaveStringToFile(Data,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
            &Files,FILEWRITE_NoReplaceExisting);
    };
    if(Files.IsSymlink(*Temp) || Files.FileExists(*Temp)) return false;
    ON_SCOPE_EXIT { Files.Delete(*Temp,false,false,true); };
    if(!Save(Next.Encode())) return false;
    FRevision Staged;
    if(!DecodeRevision(Temp,Next.Rules.Id,Staged) || Staged.Stamp()!=Next.Stamp()) return false;
    if(!H.Exists){
        for(int32 I=2;I>=0;--I) if(!Files.Delete(*H.Slot(I),false,false,true)) return false;
    }else if(!Files.FileExists(*H.Slot(0))){
        // Pin a manually copied v1 before its first managed upgrade.
        const FString Original=Temp+TEXT(".pin");
        if(H.Current.Serial!=0 || Files.IsSymlink(*Original) ||
            !FFileHelper::SaveStringToFile(H.Current.Encode(),*Original,
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&Files,FILEWRITE_NoReplaceExisting)) return false;
        if(!Files.Move(*H.Slot(0),*Original,false,false,false,true)){
            Files.Delete(*Original,false,false,true);
            return false;
        }
    }
    // The inactive slot is the only candidate for replacement.
    if(!Files.Move(*Target,*Temp,H.Exists && Next.Serial>2,false,false,true)) return false;
    if(H.Exists) return true;
    FString Check;
    if(Save(Next.Text) && LoadBounded(Temp,Check,MaxBytes) && Check==Next.Text &&
        Files.Move(*H.Path,*Temp,false,false,false,true)) return true;
    Files.Delete(*Target,false,false,true);
    return false;
}
