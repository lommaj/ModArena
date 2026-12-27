    // Editor-only live Relay fixture. Only the target is staged. Keep the
    // owner at the actual spawn, with its own lighting, kit and controls.
    bool StageService(UWorld& World,ARelayRunner& Pawn,APlayerController& PC)
    {
        auto* Mode=World.GetAuthGameMode<ARelayMode>();
        if(!Mode || !Mode->Fortress || Mode->Players.Num()!=1 || !Pawn.Scorecard()) return false;
        Pawn.SelectRole(RelayJob());
        if(Pawn.RelayRole!=RelayJob() || Pawn.RelayWeaponSlot || !Pawn.SupportReady()) return false;
        const int32 Team=Pawn.Scorecard()->Team;
        auto* Bot=World.SpawnActor<AArenaTeamController>();
        if(!Bot || !Bot->Prepare(10002,ServiceTool()?Team:1-Team,TEXT("Field"))) return false;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Recipient=World.SpawnActor<ARelayRunner>(Mode->RunnerClass,Mode->Spawn,FRotator::ZeroRotator,Params);
        if(!Recipient) return false;
        Bot->Possess(Recipient);
        if(Bot->GetPawn()!=Recipient || !Recipient->Scorecard() || !Recipient->Scorecard()->IsABot()) return false;
        Recipient->Slot=2;
        Mode->Players.Add(Recipient);
        Mode->ResetRunner(Recipient);
        Recipient->SelectRole(Relay::Weaver);
        if(Recipient->RelayRole!=Relay::Weaver) return false;
        Recipient->Grace=Pawn.Grace=0;
        if(Service=="Injector") Recipient->Health=65;
        const FVector Start=Pawn.GetActorLocation();
        FCollisionQueryParams Trace(SCENE_QUERY_STAT(ReelService),false,&Pawn);
        Trace.AddIgnoredActor(Recipient);
        bool Placed=false;
        for(double Yaw:{80.,100.,60.,120.,40.,-80.,-100.,-60.,0.,180.}){
            const FVector Forward=FRotator(0,Start.Y<0.?Yaw:-Yaw,0).Vector();
            const FVector End=Start+Forward*(ServiceTool()?156.:260.);
            FHitResult Floor;
            if(!World.LineTraceSingleByChannel(Floor,End,End-FVector(0,0,150),ECC_Visibility,Trace) ||
               Floor.ImpactNormal.Z<.85 || World.SweepTestByChannel(Start,End,FQuat::Identity,ECC_Visibility,
                    FCollisionShape::MakeCapsule(36.f,68.f),Trace)) continue;
            const FRotator Facing=(-Forward).Rotation();
            Recipient->SetActorLocationAndRotation(End,Facing,false,nullptr,ETeleportType::TeleportPhysics);
            Recipient->GetController()->SetControlRotation(Facing);
            Recipient->GetCharacterMovement()->StopMovementImmediately();
            Placed=true;
            break;
        }
        if(!Placed) return false;
        ServiceTarget=Recipient;
        ServiceHP=Recipient->Health;
        ServiceArmor=Recipient->RelayArmor;
        ServiceReplies=Pawn.ProofToolReplies;
        SubjectLife=Recipient->Wounds.Life;
        ArmedLife=Pawn.Wounds.Life;
        FocusController=&PC;
        FocusOwner=&Pawn;
        Watch=Pawn.GetMesh();
        UE_LOG(LogTemp,Display,TEXT("REEL armed f=0 life=%u granted=0"),ArmedLife);
        return true;
    }

    void FilmService(UWorld& World,ARelayRunner& Pawn,APlayerController& PC,float Dt)
    {
        if(!Frame && !StageService(World,Pawn,PC)) return Stop(TEXT("service stage"));
        auto* Recipient=ServiceTarget.Get();
        if(!Recipient || !Recipient->GetController() || Recipient->Health<=0 || Recipient->Wounds.Life!=SubjectLife ||
           Recipient->Frozen || Recipient->ProtectedNow() || !Recipient->Scorecard() || !Pawn.Scorecard() ||
           (Recipient->Scorecard()->Team==Pawn.Scorecard()->Team)!=ServiceTool() ||
           Pawn.Wounds.Life!=ArmedLife || FocusOwner.Get()!=&Pawn || Pawn.RelayRole!=RelayJob() ||
           (Frame>=15 && (Pawn.RelayWeaponSlot!=uint8(ServiceTool()) || ArenaCatalog::Kit(&Pawn)!=ServiceKit())))
            return Stop(TEXT("service target or class changed"));
        if(Frame<30 || (Frame>=130 && Frame<140) || (!ServiceTool() && (Frame==60 || Frame==144)))
            PC.SetControlRotation((Recipient->GetActorLocation()+FVector(0,0,ServiceTool()?34.:16.)-Pawn.GetPawnViewLocation()).Rotation());
        if(Frame==60 || Frame==144){
            FHitResult Sight;
            const FVector Eye=Pawn.GetPawnViewLocation();
            World.LineTraceSingleByChannel(Sight,Eye,Eye+PC.GetControlRotation().Vector()*600.,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(ReelServiceSight),false,&Pawn));
            UE_LOG(LogTemp,Display,TEXT("REEL serviceAim f=%d eye=%s target=%s direct=%d blocker=%s"),
                Frame,*Eye.ToString(),*Recipient->GetActorLocation().ToString(),int32(Sight.GetActor()==Recipient),*GetNameSafe(Sight.GetActor()));
        }
        if(ServiceTool() && (Frame==2 || Frame==4)) Press(PC,EKeys::Q,Frame==2);
        if(Frame==30) ServiceAmmo=Pawn.Loaded();
        const bool Attack=(Frame>=60 && Frame<64) || (Frame>=144 && Frame<148);
        if(Attack!=Held){Held=Attack;Press(PC,EKeys::LeftMouseButton,Held);}
        if(!ServiceTool() && (Frame==200 || Frame==202)) Press(PC,EKeys::E,Frame==200);
        Frame3rd(World,Pawn,Dt);
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("outstanding screenshot"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("fp/F%05d.png"),Frame),false,false);
        ++Frame;
    }

    bool SampleService(AArenaState& State,AArenaRunner& Hero,APlayerController& PC,
                       const UStaticMeshComponent& Body,const UStaticMeshComponent& Part,const FLinearColor& Signal)
    {
        using T=ArenaVortexGripProof::EGripTrial;
        const bool Wrench=Service=="Wrench",Heal=Service=="Injector",Tool=ServiceTool();
        auto* Pawn=Cast<ARelayRunner>(&Hero);
        auto* Recipient=ServiceTarget.Get();
        const auto* Root=Body.GetAttachParent();
        if(!Pawn || !Recipient || !Root || !PC.PlayerCameraManager || !Body.DoesSocketExist(TEXT("Muzzle")) ||
           !Body.GetRelativeTransform().Equals(FTransform::Identity,.001) || Body.IsCollisionEnabled() || Part.IsCollisionEnabled() ||
           !Body.bOnlyOwnerSee || Body.bOwnerNoSee || Body.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
           !PC.GetHUD() || !PC.GetHUD()->bShowHUD || Hero.bCleanView || Hero.bMenu || Hero.bReduced || Hero.bStableView) return false;
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        const auto Trial=Wrench?T::Wrench:Heal?T::Injector:T::RailPistol;
        if(!ArenaVortexGripProof::MeasurePair(Hero,Body,Part,CaptureFrame,&View,Trial)) return false;
        FString Fixed,Moving;
        if(!ArenaReelTextures::Resident(Body,Service+TEXT("158"),&Fixed) ||
           !ArenaReelTextures::Resident(Part,Service+TEXT("158"),&Moving)) return false;
        const auto Move=Part.GetRelativeLocation();
        const double Motion=Wrench?-Move.Z:-Move.X;
        if(!Part.GetRelativeTransform().Equals(FTransform(Wrench?FVector(0,0,-Motion):FVector(-Motion,0,0)),.001) ||
           Motion<-.001 || Motion>(Wrench?1.701:Heal?3.301:2.401)) return false;
        const int32 F=CaptureFrame;
        const int32 Shot=F>=144?144:60;
        const int32 Age=F-Shot,Bit=F>=144?2:1;
        if(Age>=0 && Age<30 && Motion>.05) ServiceMotion|=Bit;
        const auto Tip=View.TransformWorldToFirstPerson(Body.GetSocketLocation(TEXT("Muzzle")),false);
        auto Project=[&](const FVector& P){
            const FVector V=View.Rotation.UnrotateVector(P-View.Location);
            return FVector2D(V.Y,-V.Z)*(.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV))/FMath::Max(1.,V.X));
        };
        const auto XY=Project(Tip);
        double Span=0.,Gap=0.,Pixels=0.;
        int32 Flashes=0;
        for(USceneComponent* Child:Root->GetAttachChildren()){
            auto* Core=Cast<UProceduralMeshComponent>(Child);
            if(!Core || !Core->GetNumSections() || !Core->IsRegistered() || !Core->IsVisible() ||
               Core->bHiddenInGame || Core->GetRelativeScale3D().IsNearlyZero()) continue;
            const auto* Section=Core->GetProcMeshSection(0);
            if(!Section || !Section->bSectionVisible || Section->ProcIndexBuffer.IsEmpty()) continue;
            ++Flashes;
            const auto Center=View.TransformWorldToFirstPerson(Core->GetComponentLocation(),false);
            Gap=FVector::Distance(Tip,Center);
            Pixels=(XY-Project(Center)).Size();
            FBox2D Bounds(ForceInit);
            for(const auto& V:Section->ProcVertexBuffer)
                Bounds+=Project(View.TransformWorldToFirstPerson(Core->GetComponentTransform().TransformPosition(V.Position),false));
            Span=Bounds.GetSize().GetMax();
        }
        if(!Tool && Age>=0 && Age<6){
            if(Flashes==1 && Span>=2. && Gap<=.4 && Pixels<=4.) ServiceFlashes|=Bit;
            // A pistol pulse is a pair of travelling spheres. On their first
            // registered frame the two centers are independently at the bore.
            const FLinearColor Tint(.16f,.84f,1.f);
            int32 Drawn=0;
            double Worst=0.,WorstPx=0.;
            for(const auto* Mesh:TInlineComponentArray<UStaticMeshComponent*>(&State)){
                if(!Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->bHiddenInGame ||
                   Mesh->IsCollisionEnabled() || Mesh->GetStaticMesh()!=State.Sphere.Get()) continue;
                const FVector Size=Mesh->GetComponentScale()*100.;
                auto* Paint=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                if(!Paint || Size.X<16. || Size.X>32.01 || Size.Y>2.11 || Size.Y<1.1 ||
                   FMath::Abs(Size.Y-Size.Z)>.001) continue;
                const auto Color=Paint->K2_GetVectorParameterValue(TEXT("Tint"));
                if(!Color.Equals(Tint,.001f) && !Color.Equals(FMath::Lerp(Tint,FLinearColor::White,.55f),.001f)) continue;
                if(!(ServiceDraw&Bit)) ServiceOrigin=Tip;
                const FVector At=Mesh->GetComponentLocation();
                const double Travel=FVector::Distance(At,ServiceOrigin);
                const double D=FVector::Distance(At,Tip),Px=(Project(At)-XY).Size();
                UE_LOG(LogTemp,Display,TEXT("REEL serviceRay f=%d engine=%llu shot=%d id=%u gapCm=%.5f gapPx=%.5f travel=%.5f"),
                    F,uint64(GFrameCounter),Shot,Mesh->GetUniqueID(),D,Px,Travel);
                Worst=FMath::Max(Worst,D);
                WorstPx=FMath::Max(WorstPx,Px);
                ++Drawn;
            }
            if(Drawn && !(ServiceDraw&Bit)){
                if(Drawn!=2 || Age>1 || Worst>.4 || WorstPx>4.) return false;
                ServiceDraw|=Bit;
            }
        }
        Relay::EToolOutcome Result=Relay::EToolOutcome::None;
        const float Pulse=Pawn->ToolPulse(Result);
        const float Support=Pawn->RailSupportPulse(State.GetServerWorldTimeSeconds());
        const int32 Replies=Pawn->ProofToolReplies-ServiceReplies;
        if(Tool && Age>=0 && Age<30 && Pulse>.25f && Replies==Accepted &&
           Pawn->ProofToolEcho>0 && Pawn->ProofToolEcho==Pawn->ProofToolSequence() &&
           Result==(Heal?Relay::EToolOutcome::Heal:Relay::EToolOutcome::Barrier) &&
           (Heal?Signal.G>.75f && Signal.R<.05f:Signal.B>.85f)) ServiceLight|=Bit;
        if(!Tool && F>=200 && Support>.25f && Pawn->Barrier==25 && !Pawn->SupportReady()) ServiceShield=true;
        UE_LOG(LogTemp,Display,TEXT("REEL service f=%d engine=%llu item=%s owner=%d life=%u round=%d slot=%d ammo=%d reserve=%d hp=%d shield=%d ready=%d lmb=%d rmb=%d aid=%d maps=%s action=%s motion=%.5f signal=%.5f,%.5f,%.5f tip=%.5f,%.5f,%.5f xy=%.3f,%.3f target=%d health=%d armor=%d barrier=%d replies=%d echo=%d outcome=%d pulse=%.5f support=%.5f socket=%d flashes=%d rays=%d flash=%.3f gapCm=%.5f gapPx=%.5f"),
            F,uint64(GFrameCounter),*Service,Pawn->Scorecard()->GetPlayerId(),ArmedLife,SurfaceRound,ArenaCatalog::Kit(Pawn),
            Pawn->Loaded(),Pawn->Spare(),int32(Pawn->Health),int32(Pawn->Barrier),int32(Pawn->SupportReady()),
            int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),
            int32(PC.IsInputKeyDown(EKeys::E)),*Fixed,*Moving,Motion,Signal.R,Signal.G,Signal.B,Tip.X,Tip.Y,Tip.Z,XY.X,XY.Y,
            Recipient->Scorecard()->GetPlayerId(),int32(Recipient->Health),Recipient->RelayArmor,int32(Recipient->Barrier),
            Replies,Pawn->ProofToolEcho,int32(Result),Pulse,Support,int32(Body.DoesSocketExist(TEXT("Muzzle"))),Flashes,ServiceRays,Span,Gap,Pixels);
        if(Flashes>1 || (Tool && (Flashes || ServiceRays))) return false;
        if(F!=299) return true;
        if(Accepted!=2 || ServiceMotion!=3 || Motion>.01 || Pulse>0 || Support>0) return false;
        if(Tool) return ServiceLight==3 && Replies==2 && Recipient->RelayArmor==ServiceArmor &&
            int32(Recipient->Health)==ServiceHP+(Heal?60:0) && Recipient->Barrier==(Heal?0:25);
        return ServiceShield && ServiceRays==2 && ServiceDraw==3 && ServiceFlashes==3 && !Replies &&
            ServiceAmmo-Pawn->Loaded()==2 && ServiceHP-int32(Recipient->Health)==32 && ServiceArmor-Recipient->RelayArmor==32;
    }
