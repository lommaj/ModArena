    // Isolated visual fixture. Only the incoming hits and approach are staged.
    // After impact the same wound event, active controls and Chaos run as in play.
    TWeakObjectPtr<ACameraActor> Lens;
    FVector EyeBase, Mark, ImpactHips;
    double PeakHeight=0.,FloorHeight=0.,Lateral=0.,ReleaseAt=0.;
    int32 DrivenFrames=0;
    double NearestHand=0.,HandAtStart=0.;
    bool FollowUpVerified=false;
    void StudyFall(AArenaState& State,APlayerController& PC,AArenaRunner& Hero,AArenaRunner& Target)
    {
        UWorld* World=Hero.GetWorld();
        if(Step==Start){
            Hero.bCleanView=true;
            Hero.GorePreset=0;
            Hero.SetActorTickEnabled(false);
            Hero.SetActorLocation(FVector(-1280,480,94));
            Target.SetActorTickEnabled(false);
            Target.GetCharacterMovement()->DisableMovement();
            Target.GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Target.GetMesh()->bEnableUpdateRateOptimizations=false;
            Lens=World->SpawnActor<ACameraActor>();
            if(!Lens.IsValid()) return Stop(TEXT("study camera"));
            auto* Cam=Lens->GetCameraComponent();
            Cam->bConstrainAspectRatio=false;
            Cam->SetFieldOfView(54);
            Cam->PostProcessSettings.bOverride_MotionBlurAmount=true;
            Cam->PostProcessSettings.MotionBlurAmount=0.f;
            FHitResult Floor;
            if(!World->LineTraceSingleByChannel(Floor,FVector(-735,0,170),FVector(-735,0,-180),
                ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(StudyFloor),false,&Target))) return Stop(TEXT("study floor"));
            FloorHeight=Floor.ImpactPoint.Z;
            Mark=Floor.ImpactPoint+FVector(0,0,90);
            EyeBase=Mark+FVector(-394,-62,29);
        }
        PC.SetViewTarget(Lens.Get());
        if(Step>=StudyFrames){
            if(Step==StudyFrames+2){
                Evidence+=TEXT("PASS frames=450 ordinary=5\n");
                if(!FFileHelper::SaveStringToFile(Evidence,*(Folder/TEXT("verified.txt")))) return Stop(TEXT("evidence"));
                Stop();
            }
            return;
        }
        const int32 Case=FMath::Max(0,Step/180);
        const int32 Age=Step-Case*180-51;
        const bool Run=Case==1, Interrupted=Case==2, Air=Case==3, Wall=Case==4;
        const FRotator Facing(0,Run?90.:Wall?40.:Case==0?127.:160.,0);
        if(Step==Start || (Step>0 && Step%180==0)){
            if(Body.IsValid()) Body->Destroy();
            Body.Reset();
            Target.FallRig=nullptr;
            Target.FallExpires=0.;
            Target.Health=100;
            Target.ResetWounds();
            Target.SetOutCollision(false);
            Target.UpdateFall(&State);
            Target.GetMesh()->SetHiddenInGame(false,true);
            Target.SetActorLocationAndRotation(Mark,Facing,false,nullptr,ETeleportType::TeleportPhysics);
            DrivenFrames=0;
            ReleaseAt=Lateral=0.;
            if(Case==0) FollowUpVerified=false;
            if(Wall){
                auto* Barrier=World->SpawnActor<AStaticMeshActor>(Mark+FVector(0,67,-2),FRotator::ZeroRotator);
                if(!Barrier) return Stop(TEXT("study barrier"));
                auto* Box=Barrier->GetStaticMeshComponent();
                Box->SetMobility(EComponentMobility::Movable);
                Box->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
                Box->SetWorldScale3D(FVector(2.6,.22,1.76));
                Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Box->SetCollisionObjectType(ECC_WorldStatic);
                Box->SetCollisionResponseToAllChannels(ECR_Block);
            }
        }
        const FVector Speed=Run?FVector(0,820,0):Air?FVector(0,205,-130):FVector::ZeroVector;
        if(Age<=0){
            const double T=FMath::Max(Age,Air?-33:-20)/60.;
            const double Rise=Air?FMath::Max(0.,83.-130.*T-490.*T*T):0.;
            Target.SetActorLocation(Mark+Speed.GetSafeNormal2D()*Speed.Size2D()*T+FVector(0,0,Rise));
            ArenaBotMotion::Update(Target.GetMesh(),Speed,Facing.Vector(),0,Air && Rise>0.,ArenaCatalog::EForm::Pulse);
            if(Interrupted && Age==-26){
                auto* Anim=Cast<UArenaLocomotionAnimInstance>(Target.GetMesh()->GetAnimInstance());
                if(!Anim) return Stop(TEXT("study animation"));
                Anim->ReactToHit("calf_l",Target.GetMesh()->GetBoneLocation("calf_l"),FVector::RightVector,.98f,true,true,0.f);
            }
        }
        if(Age==0){
            FHitResult Hit;
            Hit.BoneName=Run?"thigh_l":Interrupted?"upperarm_l":Wall?"spine_03":"upperarm_r";
            Hit.ImpactPoint=Target.GetMesh()->GetBoneLocation(Hit.BoneName)+FVector(4,3,6);
            Hit.TraceStart=Hit.ImpactPoint-FVector(Wall?30:60,Run?-22:110,8);
            Target.Health=0;
            Target.Respawn=600.f;
            if(Air) Target.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            Target.GetCharacterMovement()->Velocity=Speed;
            Target.RegisterWound(Hit,Run?52:34,false,false,float(State.GetServerWorldTimeSeconds()));
            if(Air) Target.GetCharacterMovement()->DisableMovement();
            Target.GetCharacterMovement()->Velocity=FVector::ZeroVector;
            Target.SetOutCollision(true);
            Target.FallExpires=State.GetServerWorldTimeSeconds()+6.;
            Target.FallDirection=Target.Wounds.Direction;
            Target.UpdateFall(&State);
            Body=Target.FallRig;
            if(!Body.IsValid() || !Body->bIntactFall || !Body->FallControl || Body->BraceDrives<3 ||
                Target.Wounds.Fatal.Bone!=Hit.BoneName || !Target.Wounds.Fatal.Velocity.Equals(Speed,1.) ||
                (Air && (!Target.Wounds.Fatal.Airborne || Body->BraceDrives!=3)))
                return Stop(TEXT("missing lethal sample or physical drives"));
            ImpactHips=Target.GetMesh()->GetBoneLocation("pelvis");
            auto* RootBody=Body->Body->GetBodyInstance("pelvis");
            if(!RootBody || !RootBody->GetUnrealWorldTransform().GetLocation().Equals(ImpactHips,1.) ||
               !Body->Body->GetBoneLocation("pelvis").Equals(ImpactHips,1.))
                return Stop(TEXT("pelvis discontinuity between animation and Chaos"));
            PeakHeight=StartHeight=LowestHeight=ImpactHips.Z;
        }
        if(Age>=0){
            auto* Rig=Body.Get();
            if(!Rig || !Rig->Body || !Rig->Body->IsSimulatingPhysics("pelvis")) return Stop(TEXT("study body"));
            const FVector Hips=Rig->Body->GetBoneLocation("pelvis");
            if(Wall && Rig->FallControl){
                const double Gap=Mark.Y+56.-FMath::Max(Rig->Body->GetBoneLocation("hand_l").Y,
                    Rig->Body->GetBoneLocation("hand_r").Y);
                if(!Age) NearestHand=HandAtStart=Gap;
                NearestHand=FMath::Min(NearestHand,Gap);
            }
            if(Hips.ContainsNaN()) return Stop(TEXT("study non-finite"));
            if(Case==0 && Age==6){
                if(!Rig->FallControl || Rig->BraceDrives<3) return Stop(TEXT("followup lost control before 100 ms"));
                const int32 DrivesBefore=Rig->BraceDrives;
                const int32 HitsBefore=Rig->RemainsHits;
                const FVector FollowPoint=Rig->Body->GetBoneLocation("spine_03");
                FVector FollowDir(Target.Wounds.Direction.X,Target.Wounds.Direction.Y,0.);
                if(!FollowDir.Normalize()) FollowDir=FVector::ForwardVector;
                Rig->HitRemains(TEXT("spine_03"),FollowPoint,FollowDir,.5f,INDEX_NONE);
                const FString Follow=FString::Printf(TEXT("followup ageMs=%.1f drivesBefore=%d drivesAfter=%d hits=%d"),
                    1000.*(World->GetTimeSeconds()-Rig->FallStartedAt),DrivesBefore,Rig->BraceDrives,Rig->RemainsHits);
                UE_LOG(LogTemp,Display,TEXT("FALLSTUDY %s"),*Follow);
                Evidence+=Follow+TEXT("\n");
                if(!Rig->FallControl || Rig->BraceDrives!=DrivesBefore || Rig->RemainsHits!=HitsBefore+1)
                    return Stop(TEXT("100 ms intact Pulse follow-up dropped bracing drives"));
                FollowUpVerified=true;
            }
            PeakHeight=FMath::Max(PeakHeight,Hips.Z);
            LowestHeight=FMath::Min(LowestHeight,Hips.Z);
            Lateral=FMath::Max(Lateral,Hips.Y-ImpactHips.Y);
            if(Rig->FallControl) ++DrivenFrames;
            else if(!ReleaseAt) ReleaseAt=Age/60.;
            if(Age==128){
                const FString Row=FString::Printf(TEXT("case=%d active=%d release=%.2f start=%.1f low=%.1f peak=%.1f travel=%.1f drives=%d surface=%d limb=%.1f angular=%.1f lever=%.1f"),
                    Case,DrivenFrames,ReleaseAt,StartHeight-FloorHeight,LowestHeight-FloorHeight,PeakHeight-FloorHeight,
                    Lateral,Rig->BraceDrives,int32(Rig->bReachSurface),Rig->InitialLimbSpeed,Rig->InitialAngularSpeed,Rig->ContactLever);
                UE_LOG(LogTemp,Display,TEXT("FALLSTUDY %s"),*Row);
                Evidence+=Row+TEXT("\n");
                if(Wall){
                    const FString Reach=FString::Printf(TEXT("wall startGap=%.1f closestWrist=%.1f"),HandAtStart,NearestHand);
                    Evidence+=Reach+TEXT("\n");
                    UE_LOG(LogTemp,Display,TEXT("FALLSTUDY %s"),*Reach);
                }
                if(DrivenFrames<5 || ReleaseAt<=0. || ReleaseAt>1. || Rig->FallControl || Rig->BraceDrives!=0 || Rig->ContactLever<.1 ||
                   PeakHeight>StartHeight+12. || LowestHeight<FloorHeight-12. || LowestHeight>FloorHeight+47. ||
                   (Case==0 && !FollowUpVerified) ||
                   (Run && (Lateral<140. || Rig->InitialLimbSpeed<40. || Rig->InitialAngularSpeed<1.)) ||
                   (Air && (StartHeight<FloorHeight+140. || Lateral<50.)) ||
                   (Interrupted && StartHeight>FloorHeight+80.) || (Wall && (!Rig->bReachSurface || Lateral>60. || NearestHand>15.)))
                    return Stop(TEXT("fall continuity, floor contact or control release"));
            }
        }
        const FVector Focus=Age>=0?Body->Body->GetBoneLocation("pelvis"):Target.GetActorLocation();
        const double Track=Run?Focus.Y-Mark.Y:0.;
        const FVector Eye=EyeBase+FVector(Air?-108:Run?-95:0,Track,Air?50:Run?24:0);
        const FVector Aim=Mark+FVector(0,Track+(Wall?15:0),Air?36:-14);
        Lens->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
    }
