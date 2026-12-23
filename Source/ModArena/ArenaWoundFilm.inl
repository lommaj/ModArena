// Included inside ArenaWoundsProof. The continuous take uses ordinary CTF health,
// grace, respawn, hit traces and the player's combat camera.
static void Film(AArenaMode& Mode)
{
    auto& State=*Mode.Match;
    if(State.Warmup>0) return;
    static TWeakObjectPtr<AArenaRunner> Rival;
    static FString Folder;
    static TWeakObjectPtr<AImpactRig> First;
    static int Tick=-100,Frame=0;
    auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("WOUND_FILM failed %s tick=%d"),Why,Tick);
        FPlatformMisc::RequestExit(false);
    };
    auto* PC=Mode.GetWorld()->GetFirstPlayerController();
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Hero || !Hero->Scorecard() || Mode.GetNetMode()!=NM_Standalone || State.Playlist!="CTF" ||
       State.Layout!="Foundry" || State.bLobbyOpen || !State.bFromLobby ||
       !FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots"))) return Fail(TEXT("scene"));
    if(Tick==-100){
        FString Take;
        if(!FParse::Value(FCommandLine::Get(),TEXT("WoundTake="),Take) || !Take.IsNumeric() || Take.Len()>32)
            return Fail(TEXT("take"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/WoundFilm")/Take);
        Rival=AddRunner(Mode,1,1-Hero->Scorecard()->Team);
        Hero->EffectsPreset=1;
        Hero->PlayerFov=81;
    }
    auto* Target=Rival.Get();
    if(!Target || !Target->Scorecard()) return Fail(TEXT("rival"));
    if(Tick==-100 || Tick==223){
        for(AArenaRunner* P:{Hero,Target}){
            P->GetCharacterMovement()->StopMovementImmediately();
            P->GetCharacterMovement()->DisableMovement();
            const FRotator Face(0,P==Hero?0.:180.,0);
            P->GetController()->SetControlRotation(Face);
            P->SetActorLocationAndRotation({P==Hero?-1000.:-734.,P==Target && Tick==223?85.:0.,90.},Face,false,nullptr,ETeleportType::TeleportPhysics);
        }
    }
    const double Offset=Tick<=22?-20.:0.;
    if(Tick<=118 || Tick==223)
        PC->SetControlRotation((Target->GetActorLocation()+Target->GetActorRightVector()*Offset+
            FVector(0,0,16)-Hero->Eyes->GetComponentLocation()).Rotation());
    if((Tick>118 && Tick<223) || Tick>285)
        PC->SetControlRotation((FVector(-712,36,35)-Hero->Eyes->GetComponentLocation()).Rotation());
    if(Tick==22 || Tick==70 || Tick==118 || Tick==285){
        if(Target->ProtectedNow() || !Aim(Mode,Hero,Target,Offset,Tick==285)) return Fail(TEXT("contact"));
    }
    if(Tick==32 && (Target->Health!=64 || !Target->VisibleWounds ||
        !Target->WoundRig.IsValid() || Target->WoundRig->Flying.IsEmpty())) return Fail(TEXT("live"));
    if(Tick==270 && (Target->Health!=100 || Target->VisibleWounds || Target->FallRig)) return Fail(TEXT("reset"));
    if(Tick==126 || Tick==293){
        auto* Rig=Target->FallRig.Get();
        if(Tick==126) First=Rig;
        if(!Rig || Rig->bIntactFall!=(Tick==126) || Rig->Flying.Num()!=(Tick==126?2:33) ||
           Rig->SoftPieces.Num()!=(Tick==126?0:24) ||
           Hero->Scorecard()->Frags!=(Tick==126?1:2) || State.TeamScores!=FIntPoint::ZeroValue)
            return Fail(TEXT("burst"));
    }
    if(Tick==464 && (!First.IsValid() || First->IsActorTickEnabled() || First->Flying.IsEmpty() ||
        !First->bIntactFall || !First->Body->IsVisible() || !First->SoftMeshes.IsEmpty() || State.Remains.Num()!=2))
        return Fail(TEXT("two settled and recent piles"));
    if(Tick>=0 && Tick<480 && Tick%2==0){
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frame++),false,false);
    }
    if(Tick==482){
        if(Frame!=240 || !FFileHelper::SaveStringToFile(TEXT("CTF PERSISTENT GIBS"),*(Folder/TEXT("verified.txt"))))
            return Fail(TEXT("capture"));
        FPlatformMisc::RequestExit(false);
    }
    ++Tick;
}
