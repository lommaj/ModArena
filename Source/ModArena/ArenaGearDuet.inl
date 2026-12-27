// Included inside ArenaGearExhaustion. Reuse its private inventory guard,
// server/owner/observer discovery and invalid-selection acknowledgements.
struct FDuetTake
{
    int32 Phase=0;
    float Age=0,Deadline=0;
    bool Started=false,Issued=false;
    FKey Held;
    uint32 ShooterAck=0,ViewerAck=0,Life=0,WatchLife=0,Sequence=0;

    // Count the actual gun and slide at each socket. The shooter also has
    // one mirrored camera assembly and articulated grip per equipped hand.
    static bool Hands(AArenaRunner* P,bool Owner,bool Pair,int32 Shot)
    {
        int32 Visible[2]={},Moved=0;
        TInlineComponentArray<UStaticMeshComponent*> Parts(P);
        for(auto* Stock:Parts){
            if(!Stock->IsRegistered() || !Stock->IsVisible() || !Stock->ComponentHasTag(TEXT("ArenaCollector"))) continue;
            auto* Body=Cast<UProceduralMeshComponent>(Stock->GetAttachParent());
            if(!Body || !Body->IsVisible() || Stock->bHiddenInGame || Stock->IsCollisionEnabled() ||
               !Stock->GetStaticMesh() || Stock->GetStaticMesh()->GetFName()!=TEXT("SM_Duet158")) return false;
            const bool Camera=Body->GetAttachParent()==P->Eyes;
            const bool Left=Camera?Body->GetRelativeLocation().Y<0.:Body->GetAttachSocketName()==TEXT("hand_l");
            const int32 Bit=Left?2:1;
            if((Visible[int32(Camera)]&Bit) || bool(Stock->bOnlyOwnerSee)!=Camera || bool(Stock->bOwnerNoSee)==Camera) return false;
            if(Camera){
                if(!Owner || Left!=(Body->GetRelativeScale3D().Y<0.)) return false;
            }else if(Body->GetAttachParent()!=P->GetMesh() || (!Left && Body->GetAttachSocketName()!=TEXT("hand_r"))) return false;
            Visible[int32(Camera)]|=Bit;
            int32 Slides=0,Gloves=0;
            for(USceneComponent* Child:Body->GetAttachChildren()){
                if(!Child || !Child->IsRegistered() || !Child->IsVisible()) continue;
                if(Camera && Child->ComponentHasTag(TEXT("ArenaGrip"))){
                    auto* Hand=Cast<UPoseableMeshComponent>(Child);
                    if(!ArenaView::MatchesCharacterGrip(Hand,Left) || Hand->GetComponentScale().Y<=0.) return false;
                    ++Gloves;
                }
                if(!Child->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
                auto* Slide=Cast<UStaticMeshComponent>(Child);
                if(!Slide || Slide->IsCollisionEnabled() || !Slide->GetStaticMesh() ||
                   Slide->GetStaticMesh()->GetFName()!=TEXT("SM_Duet158_Action") ||
                   bool(Slide->bOnlyOwnerSee)!=Camera || bool(Slide->bOwnerNoSee)==Camera) return false;
                ++Slides;
                if(Camera==Owner && Slide->GetRelativeLocation().X<-.005) Moved|=Bit;
            }
            if(Slides!=1 || (Camera && Gloves!=1)) return false;
        }
        return Visible[0]==(Pair?3:1) && Visible[1]==(Owner?Visible[0]:0) && Moved==Shot;
    }

    static bool Pickup(AArenaState& S,bool Show)
    {
        int32 Stocks=0,Slides=0;
        TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
        for(auto* Part:Parts){
            if(!Part->IsRegistered() || !Part->IsVisible() || !Part->GetStaticMesh()) continue;
            const FName Name=Part->GetStaticMesh()->GetFName();
            if(Name!=TEXT("SM_Duet158") && Name!=TEXT("SM_Duet158_Action")) continue;
            if(!Show || Part->IsCollisionEnabled() ||
               FVector::Dist(Part->GetComponentLocation(),FVector(S.DroppedEnforcers[0]))>36.) return false;
            if(Name==TEXT("SM_Duet158")) ++Stocks;
            else ++Slides;
        }
        return Stocks==int32(Show) && Slides==Stocks;
    }

    bool Tick(AArenaState& S,float Dt,AArenaMode* Mode,APlayerController* PC,bool Owner,
              AArenaRunner* A,AArenaRunner* B,UArenaGear* GA,UArenaGear* GB,const FView& V,const FView& W,
              TFunctionRef<void(UArenaGear*)> Ack)
    {
        static const TCHAR* Phases[]={TEXT("solo"),TEXT("single"),TEXT("rapid"),TEXT("drop"),TEXT("collect"),
            TEXT("right"),TEXT("left"),TEXT("altRight"),TEXT("altLeft"),TEXT("away"),TEXT("back"),TEXT("death"),TEXT("reset")};
        const TCHAR* Role=Mode?TEXT("server"):Owner?TEXT("owner"):TEXT("observer");
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("GEAR failed duet role=%s phase=%s reason=%s issued=%d slot=%d pair=%d shots=%u drops=%d"),
                Role,Phases[Phase],Why,int32(Issued),GA->ConfirmedSlot(),int32(GA->IsDualWielding()),GA->ShotSequence(),S.DroppedEnforcers.Num());
            return true;
        };
        if(!ArenaCatalog::IsCircuit(&S) || (Age+=Dt)>12.f) return Fail(TEXT("configuration or timeout"));
        const bool Fire=Phase==1 || Phase==2 || (Phase>=5 && Phase<=8);
        const bool Heavy=Phase==2 || Phase==7 || Phase==8;
        const int32 Side=Fire?(Phase==6 || Phase==8?2:1):0;
        const bool Key=Phase==9 || Phase==10;
        const bool Dual=Phase>=4 && Phase<=10;
        const bool Drop=Phase==3 || Phase>=11;
        const int32 Slot=Phase==9?CircuitPlay::ImpactHammer:CircuitPlay::Duet;
        const float Period=Fire?(Heavy?.125f:.240f)*(Dual?.55f:1.f):0.f;
        const FString Prompt=FString::Printf(TEXT("duet-%d"),Phase);
        if(Mode && !Started){
            if(S.GetWorld()->GetTimeSeconds()<A->LastAccepted+.35f) return false;
            if(!Phase){
                A->SetActorLocation(FVector(-1970,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                B->SetActorLocation(FVector(-1970,-1390,92),false,nullptr,ETeleportType::TeleportPhysics);
            }
            if(Phase==3 || Phase==11){
                // Fatal contact creates the real drop. Never seed the public
                // list, set a dual flag, or directly grant the bonus.
                auto* Victim=Phase==3?B:A;
                Victim->SetActorLocation(FVector(-1550,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                Mode->HurtPlayer(Victim,100,nullptr);
                if(Victim->Health>0 || S.DroppedEnforcers.Num()!=1) return Fail(TEXT("missing death drop"));
            }
            if(Phase==4){
                if(B->Health<=0) return false;
                if(W.Bag.Life!=WatchLife+2 || S.DroppedEnforcers.Num()!=1) return Fail(TEXT("observer respawn"));
                B->SetActorLocation(FVector(-1970,-1390,92),false,nullptr,ETeleportType::TeleportPhysics);
                A->SetActorLocation(FVector(S.DroppedEnforcers[0])+FVector(0,0,70),false,nullptr,ETeleportType::TeleportPhysics);
            }
            if(Phase==12 && A->Health<=0) return false;
            Deadline=A->LastAccepted;
            ShooterAck=V.Bag.Ack+(Key?2:1);
            ViewerAck=W.Bag.Ack+1;
            S.Notice=Prompt;
            S.ForceNetUpdate();
            Started=true;
        }
        if(S.Notice!=Prompt) return false;
        if(!Phase){
            Life=V.Bag.Life;
            WatchLife=W.Bag.Life;
            Sequence=GA->ShotSequence();
        }
        if(Owner){
            auto Input=[&](bool Down){
                PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Held,
                    Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
            };
            if(Held.IsValid()){ Input(false); Held=FKey(); }
            if((Key || Fire) && !Issued){
                if(PC->GetViewTarget()!=A || A->bMenu || A->bFrontFocus || A->NextPulse>0.f) return false;
                PC->SetControlRotation(FRotator(8.,0.,0.));
                Held=A->Bindings.Key(Key?(Slot?EKeys::Zero:EKeys::One):(Heavy?EKeys::RightMouseButton:EKeys::LeftMouseButton));
                Input(true);
                Issued=true;
                return false;
            }
        }
        if((A->Health<=0)!=(Phase==11) || (B->Health<=0)!=(Phase==3) ||
           GA->ConfirmedSlot()!=Slot || GB->ConfirmedSlot() || GA->IsDualWielding()!=Dual || GB->IsDualWielding() ||
           S.DroppedEnforcers.Num()!=int32(Drop)) return false;
        if(Mode || Owner){
            if(V.Bag.Life!=Life+uint32(Phase==11?1:Phase==12?2:0) || V.Bag.Selected!=Slot ||
               V.Bag.bDualDuet!=Dual || V.Bag.Charge[0]!=(Dual?20:0)) return false;
            if(Phase>=11 && (V.Bag.Previous || V.Bag.Armor || V.Bag.Owned!=(1u|(1u<<9)|(1u<<11)))) return false;
        }
        if(Mode || !Owner){
            if(W.Bag.Life!=WatchLife+uint32(Phase==3?1:Phase>=4?2:0) || W.Bag.bDualDuet || W.Bag.Charge[0]) return false;
        }
        if(Mode){
            if(V.Bag.Ack<ShooterAck || W.Bag.Ack<ViewerAck) return false;
            if(V.Bag.Ack!=ShooterAck || W.Bag.Ack!=ViewerAck || (A->LastAccepted>Deadline)!=Fire)
                return Fail(TEXT("input or authority"));
            if(Fire && !FMath::IsNearlyEqual(UArenaGear::Delay(A,Heavy),Period,.0001f)) return Fail(TEXT("cadence"));
        }else{
            if(!Pickup(S,Drop)) return false;
            if(!Owner && GA->ShotSequence()!=Sequence+uint32(Fire)) return false;
            if(Fire && !Owner && (GA->LastDuetLeft()!=(Side==2) ||
               !FMath::IsNearlyEqual(GA->RemoteShotPeriod(),Period*(Dual?2.f:1.f),.0001f))) return Fail(TEXT("remote impulse"));
            if(Fire && Owner && !FMath::IsNearlyEqual(A->LocalPulsePeriod,Period,.0001f)) return false;
            if(Phase==11 || Slot){
                if(GA->HeldDuetLeft() || !ArenaGearProbe::CheckHand(A,V.Hand,Phase==11?INDEX_NONE:Slot,ArenaCatalog::Circuit)) return false;
            }else if(!Hands(A,Owner,Dual,Side)) return false;
            if(!Owner) Sequence=GA->ShotSequence();
            Ack(Owner?GA:GB);
        }
        UE_LOG(LogTemp,Display,TEXT("DUET %s n=%d phase=%s owner=%d observer=%d slot=%d dual=%d drop=%d side=%d us=%d"),
            Role,Phase,Phases[Phase],A->Scorecard()->GetPlayerId(),B->Scorecard()->GetPlayerId(),
            Slot,int32(Dual),int32(Drop),Side,FMath::RoundToInt(Period*1000000.f));
        Started=Issued=false;
        Age=0.f;
        return ++Phase==UE_ARRAY_COUNT(Phases);
    }
};
