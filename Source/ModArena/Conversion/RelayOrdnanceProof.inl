// Included only inside RelayFilm::FTake (WITH_EDITOR, standalone, fixed 60 Hz).
// Exercise the real Well grate, fuses, actor ticks and key bindings. Optional 30 fps owner take.
struct FOrdnanceCheck
{
    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UStaticMeshComponent> Mesh;
    TWeakObjectPtr<UPrimitiveComponent> Grate;
    int32 Stock=0,Health=0,OwnerHealth=0;
    bool Descending=false,Bounced=false;
    FVector HeldPoint=FVector::ZeroVector;
    FQuat HeldOrientation=FQuat::Identity;
    double HeldScale=0.,HandoffCm=-1.;
} Ordnance;

void CheckOrdnance(ARelayMode& Mode,APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Target)
{
    if(Step<0){ ++Step; return; }
    constexpr int32 Period=360,Press=36,Release=156;
    constexpr uint8 Jobs[]={Relay::Anchor,Relay::Kite,Relay::Spy,Relay::Anchor,Relay::Warden,Relay::Warden,Relay::Warden};
    const int32 Case=Step/Period,Beat=Step%Period;
    if(Case>=int32(UE_ARRAY_COUNT(Jobs))){
        if(!Beat) UE_LOG(LogTemp,Display,TEXT("RELAYORD passed map=Well releases=3 expiry=1 disarms=2 breaches=1"));
        ++Step;
        FPlatformMisc::RequestExit(false);
        return;
    }
    const bool Pack=Case>=4,Expiry=Case==3,Disarm=Case==4 || Case==5;
    const uint8 Enemy=Disarm?Relay::Courier:Relay::Weaver;
    const int32 Fuse=Case==4?20:Case==5?50:Pack?5:4;
    auto& C=Ordnance;
    bool HeldVisible=false;
    auto Place=[](ARelayRunner& P,double X,double Y){
        P.GetCharacterMovement()->StopMovementImmediately();
        P.SetActorLocation(FVector(X,Y,92),false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Input=[&](FKey Key,bool Down){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(!Beat){
        if(!Case) UE_LOG(LogTemp,Display,TEXT("RELAYORD build=%s map=Well"),*ArenaBuildLabel::Full());
        C=FOrdnanceCheck{};
        Target.Scorecard()->Team=1;
        Mode.ResetRunner(&Hero);
        Mode.ResetRunner(&Target);
        Hero.SelectRole(Jobs[Case]);
        Target.SelectRole(Enemy);
        Hero.Grace=Target.Grace=0;
        Hero.bReduced=Hero.bStableView=Hero.bCleanView=false;
        Hero.EffectsPreset=1;
        PC.SetViewTarget(&Hero);
        PC.GetHUD()->bShowHUD=true;
        // Dry flat yard inside the red north gate. Keep the blast target clear of the flight path.
        if(Pack){
            Place(Hero,-2850,-1370);
            Place(Target,-3440,-1470);
            TInlineComponentArray<UPrimitiveComponent*> Parts(Mode.Match.Get());
            for(auto* Part:Parts)
                if(Part->ComponentHasTag(TEXT("FortressGrate")) && Part->ComponentHasTag(TEXT("red_grate_n"))) C.Grate=Part;
            if(!C.Grate.IsValid() || !C.Grate->IsVisible() || !C.Grate->IsCollisionEnabled())
                return Stop(TEXT("missing intact Well grate"));
        }else{
            Place(Hero,-3550,-1510);
            Place(Target,Expiry?-3400:-3250,-1630);
        }
        C.Stock=Hero.GrenadeStock;
        C.Health=Target.Health;
        C.OwnerHealth=Hero.Health;
    }
    // Raise the owner's eyes as the released grenade bounces down the lane.
    const double Pan=FMath::SmoothStep(0.,1.,(Beat-Release-6.)/44.);
    PC.SetControlRotation(FRotator(Pack?0.:-70.+46.*Pan,0.,0.));
    if(Beat<18){ ++Step; return; }
    if(Hero.RelayRole!=Jobs[Case] || Target.RelayRole!=Enemy || Hero.Health<=0 || Hero.bRoleMenu ||
       Hero.bMenu || Hero.Scorecard()->Team!=0 || Target.Scorecard()->Team!=1 || Target.ProtectedNow() ||
       PC.GetViewTarget()!=&Hero || Mode.Match->bLobbyOpen || Mode.Match->Warmup>0)
        return Stop(TEXT("ordnance inactive participants"));
    const auto Amber=[](UStaticMeshComponent* Mesh){
        for(const FName Slot:{FName(TEXT("Ion")),FName(TEXT("Signal"))}){
            const int32 Index=Mesh->GetMaterialIndex(Slot);
            auto* MID=Index<0?nullptr:Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index));
            if(!MID || !MID->K2_GetVectorParameterValue(TEXT("Signal")).Equals(FLinearColor(1.f,.64f,.1f)*2.5f,.01f))
                return false;
        }
        return true;
    };
    if(Pack){
        if(Beat==20 || Beat==23) Input(EKeys::V,Beat==20); // 5 -> 20 -> 50 -> 5
        if(Beat==Press || Beat==Press+3) Input(EKeys::X,Beat==Press);
    }else{
        // Confirm auto-detonation while G is still down. Allow the controller
        // to process key-up before checking that the local latch cleared.
        if(Expiry && Beat==Press+246 && (!Hero.bLocalPriming || Hero.PrimeStartedAt>=0 ||
           Hero.GrenadeStock!=C.Stock-1 || Target.Health>=C.Health || Hero.Health>=C.OwnerHealth))
            return Stop(TEXT("frag did not expire in hand before key-up"));
        if(Beat==Press || Beat==(Expiry?Press+246:Release)) Input(EKeys::G,Beat==Press);
        UStaticMeshComponent* Prop=nullptr;
        int32 Hands=0;
        for(auto* Part:TInlineComponentArray<UPrimitiveComponent*>(&Hero)){
            if(!Part->IsVisible() || Part->bHiddenInGame) continue;
            if(Part->ComponentHasTag(TEXT("ArenaPrimeHand"))) ++Hands;
            if(!Part->ComponentHasTag(TEXT("ArenaPrimeProp"))) continue;
            if(Prop) return Stop(TEXT("duplicate frag prop"));
            Prop=Cast<UStaticMeshComponent>(Part);
        }
        const int32 Hide=Expiry?Press+240:Release;
        HeldVisible=Prop!=nullptr;
        if(Beat>=Press+6 && Beat<Hide-1){
            if(!Hero.bLocalPriming || Hero.PrimeStartedAt<0 || !C.Stock || Hero.GrenadeStock!=C.Stock)
                return Stop(TEXT("frag prime or premature spend"));
            if(Hands!=1 || !Prop || !Prop->IsRegistered() || !Prop->bOnlyOwnerSee || Prop->bOwnerNoSee ||
               Prop->IsCollisionEnabled() || !Prop->IsAttachedTo(Hero.Eyes) || !Prop->GetStaticMesh() ||
               Prop->GetStaticMesh()->GetOutermost()->GetName()!=TEXT("/Game/Pickups/Relay/Crew/SM_Crew_Frag") ||
               Prop->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson || !PC.PlayerCameraManager)
                return Stop(TEXT("wrong owner frag prop or grip"));
            if(!Amber(Prop)) return Stop(TEXT("frag amber signal"));
            if(!Case && Beat==Press+60 && FParse::Param(FCommandLine::Get(),TEXT("RelayGripProof"))){
                auto* Glove=Cast<UPoseableMeshComponent>(Prop->GetAttachParent());
                if(!Glove || !ExportRelayGrip(*Glove,*Prop,Folder/TEXT("FragGrip.json")))
                    return Stop(TEXT("frag grip geometry export"));
            }
        }else if((Beat<Press || Beat>=Hide+5) && (Prop || Hands)) return Stop(TEXT("leftover frag prop"));
        if(Beat==Release && !Expiry){
            if(!Prop || !PC.PlayerCameraManager) return Stop(TEXT("no release pose"));
            const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
            C.HeldPoint=View.TransformWorldToFirstPerson(Prop->GetComponentLocation(),false);
            C.HeldOrientation=Prop->GetComponentQuat();
            C.HeldScale=Prop->GetComponentScale().X*View.FirstPersonScale*View.CalculateFirstPersonFOVCorrectionFactor();
        }
    }
    auto* World=Mode.GetWorld();
    ARelayGrenade* Frag=nullptr;
    ARelayDetpack* Charge=nullptr;
    for(TActorIterator<ARelayGrenade> It(World);It;++It){
        if(Pack || Expiry || Frag || Beat<Release) return Stop(TEXT("unexpected grenade"));
        Frag=*It;
    }
    for(TActorIterator<ARelayDetpack> It(World);It;++It){
        if(!Pack || Charge || Beat<Press) return Stop(TEXT("unexpected detpack"));
        Charge=*It;
    }
    if(Frag && C.HandoffCm<0.){
        auto* Shell=Frag->FindComponentByClass<UStaticMeshComponent>();
        if(Shell && Shell->IsRegistered() && Shell->IsVisible() && !Shell->bHiddenInGame){
            C.HandoffCm=FVector::Distance(Shell->GetComponentLocation(),C.HeldPoint);
            if(HeldVisible) return Stop(TEXT("held and released shells overlap"));
            UE_LOG(LogTemp,Display,TEXT("RELAYORD handoff role=%d cm=%.3f held=%.3f shell=%.3f"),
                int32(Hero.RelayRole),C.HandoffCm,C.HeldScale,Shell->GetComponentScale().X);
            if(!Amber(Shell) || Shell->GetComponentQuat().AngularDistance(C.HeldOrientation)>FMath::DegreesToRadians(1.))
                return Stop(TEXT("frag changed orientation or amber finish on release"));
            if(Beat>Release+5 || !(C.HandoffCm<=2.) || C.HeldScale<=.05 ||
               FMath::Abs(Shell->GetComponentScale().X-C.HeldScale)>.02)
                return Stop(TEXT("frag first shell missed hand"));
        }
    }
    const int32 EndBeat=Disarm?100:Press+60*Fuse;
    auto* Active=Pack?static_cast<AActor*>(Charge):static_cast<AActor*>(Frag);
    if(!Expiry && Beat>=(Pack?Press:Release)+5 && Beat<EndBeat-2){
        if(!Active || (C.Actor.IsValid() && C.Actor.Get()!=Active)) return Stop(TEXT("ordnance disappeared or changed"));
        C.Actor=Active;
        const float Left=Pack?Charge->FuseRemaining:Frag->FuseRemaining;
        if(FMath::Abs(Left-(Fuse-(Beat-Press)/60.f))>.08f) return Stop(TEXT("wrong ordnance fuse"));
        auto* Mesh=Active->FindComponentByClass<UStaticMeshComponent>();
        const TCHAR* Expected=Pack?TEXT("/Game/Pickups/Relay/Crew/SM_Crew_Detpack"):TEXT("/Game/Pickups/Relay/Crew/SM_Crew_Frag");
        if(!Mesh || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->bHiddenInGame || Active->IsHidden() ||
           !Mesh->GetStaticMesh() || Mesh->GetStaticMesh()->GetOutermost()->GetName()!=Expected)
            return Stop(TEXT("missing ordnance model or fallback"));
        C.Mesh=Mesh;
        if(Charge){
            if(!Charge->bArmed || Charge->Planter.Get()!=&Hero || Charge->OwnerPlayerId!=Hero.Scorecard()->GetPlayerId() ||
               Charge->Team!=0 || !Charge->GetActorLocation().Equals(FVector(-2786,-1370,2),3.) ||
               !Charge->FindComponentByClass<UPointLightComponent>()) return Stop(TEXT("detpack ground, owner or armed light"));
        }else{
            if(Beat>=Release+15 && (!Mesh->GetComponentLocation().Equals(Frag->GetActorLocation(),.01) ||
               !Mesh->GetComponentScale().Equals(FVector::OneVector,.001)))
                return Stop(TEXT("frag model did not rejoin authoritative flight"));
            if(Frag->Kind!=ERelayGrenadeKind::Frag || Frag->Thrower.Get()!=&Hero || Frag->bSubmunition ||
               Hero.bLocalPriming || Hero.PrimeStartedAt>=0.f || Hero.GrenadeStock!=C.Stock-1)
                return Stop(TEXT("wrong frag release"));
            if(Frag->Velocity.Z<-100.) C.Descending=true;
            if(C.Descending && Frag->Velocity.Z>100. && Frag->GetActorLocation().Z<50.) C.Bounced=true;
        }
    }
    if(Pack && Beat==100){
        Place(Hero,-3500,-1470);
        Place(Target,Disarm?-2786:-3070,-1370);
    }
    if(Beat<EndBeat-2 && Target.Health!=C.Health) return Stop(TEXT("early ordnance damage"));
    if(Beat>=EndBeat+6 && (Active || C.Actor.IsValid() || (C.Mesh.IsValid() && C.Mesh->IsRegistered())))
        return Stop(TEXT("ordnance remained after outcome"));
    if(Beat==EndBeat+12){
        const int32 Loss=C.Health-Target.Health;
        if(Disarm?Loss!=0:Loss<=0) return Stop(TEXT("wrong ordnance target damage"));
        if(Pack){
            if(!C.Grate.IsValid() || C.Grate->IsCollisionEnabled()!=Disarm || C.Grate->IsVisible()!=Disarm ||
               C.Grate->ComponentHasTag(TEXT("FortressGrateBreached"))==Disarm) return Stop(TEXT("Well grate outcome"));
        }else if(Hero.PrimeStartedAt>=0 || Hero.bLocalPriming || Hero.GrenadeStock!=C.Stock-1 ||
                 (Expiry?Hero.Health>=C.OwnerHealth:(!C.Bounced || C.HandoffCm<0.))) return Stop(TEXT("frag expiry, stock or bounce"));
        UE_LOG(LogTemp,Display,TEXT("RELAYORD case=%d role=%d fuse=%d bounce=%d expired=%d disarm=%d breach=%d loss=%d cleaned=1"),
            Case,int32(Hero.RelayRole),Fuse,int32(C.Bounced),int32(Expiry),int32(Disarm),int32(Pack && !Disarm),Loss);
    }
    if(!Case && Beat>=24 && Beat<324 && Beat%2==0 && FParse::Param(FCommandLine::Get(),TEXT("RelayOrdnanceCapture"))){
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("missed frag capture"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),(Beat-24)/2),false,false);
    }
    ++Step;
}
