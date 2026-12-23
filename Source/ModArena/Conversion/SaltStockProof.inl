// Checked on authority in an isolated two-client Saltworks room.
bool ASaltRunMode::VerifyStock(ASaltRunner* Buyer,ASaltRunner* Rival)
{
    auto Fail=[](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("SESSION salt stock failed %s"),Reason);
        return false;
    };
    auto Fresh=[&](){
        return SignalPhase("RosterLost") && SignalPhase("StartGame") &&
            Board()->Flow.Phase=="Buy" && !Buyer->Kit && !Rival->Kit &&
            Buyer->Credits==SaltShop::StartingCash && Rival->Credits==SaltShop::StartingCash;
    };
    if(!Buyer->Scorecard() || Buyer->Scorecard()->Team!=Board()->Attacking ||
       Rival->Scorecard()->Team==Board()->Attacking) return Fail(TEXT("teams"));
    Buyer->ChooseKit(SaltShop::Chime);
    Rival->ChooseKit(SaltShop::Veil);
    Buyer->ServerOrder(1,false,Board()->Flow.Serial-1);
    Buyer->ServerOrder(1,true,Board()->Flow.Serial);
    const double Deadline=Board()->Flow.Deadline;
    Board()->Flow.Deadline=Board()->GetServerWorldTimeSeconds();
    Buyer->ChooseKit(SaltShop::Reach);
    Rival->BuyArmor();
    Board()->Flow.Deadline=Deadline;
    if(Buyer->Kit || Buyer->Credits!=SaltShop::StartingCash || Buyer->Armor || Rival->Kit || Rival->Credits!=SaltShop::StartingCash || Rival->Armor)
        return Fail(TEXT("restricted side, stale order or exact deadline accepted"));

    const auto Items=ArenaCatalog::Rows(TEXT("salt"));
    if(Items.Num()!=9 || !Match->Window) return Fail(TEXT("catalog"));
    for(int32 Id:{SaltShop::Skip,SaltShop::Reach,SaltShop::Fold,SaltShop::Knot}){
        if(Id==SaltShop::Knot){ Buyer->EquipSlot(2); }
        else{
            Buyer->Credits=6000;
            Buyer->ChooseKit(Id);
            Buyer->ChooseKit(Id);
            if(Buyer->Kit!=Id || Buyer->Credits!=6000-SaltShop::DollarCost(Id)) return Fail(TEXT("purchase"));
        }
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Id==SaltShop::Reach){
            // Actual corrugated screen at X 1830..1990. One trigger, one reduced hit.
            const int32 Saved=Match->Rules.Switches;
            Buyer->SetActorLocation(FVector(1630,1220,92));
            Rival->SetActorLocation(FVector(2160,1220,92));
            Buyer->GetController()->SetControlRotation(FRotator(-6,0,0));
            Rival->Grace=0;
            Match->Rules.Switches&=~FArenaRules::Penetration;
            Pulse(Buyer,false);
            if(Rival->Health!=100) return Fail(TEXT("screen switch off"));
            Match->Rules.Switches|=FArenaRules::Penetration;
            Pulse(Buyer,false);
            const int32 Reduced=100-Rival->Health;
            Match->Rules.Switches=Saved;
            if(Reduced!=23) return Fail(TEXT("screen single reduced hit"));
            UE_LOG(LogTemp,Display,TEXT("SESSION salt screen verified disabled=0 enabled=23"));
            Rival->Health=100;
        }
        // A clear lane on one side of the pane. Also check that the short
        // contact role cannot reach an opponent beyond its advertised range.
        const FVector Origin=Match->Window->PaneCenter+FVector(0,-110,-14);
        Buyer->SetActorLocation(Origin);
        Buyer->GetController()->SetControlRotation(FRotator(-12,-90,0));
        Rival->Grace=0;
        if(Id==SaltShop::Knot){
            Rival->SetActorLocation(Origin+FVector(0,-260,0));
            Pulse(Buyer,false);
            if(Rival->Health!=100) return Fail(TEXT("contact range"));
        }
        Rival->SetActorLocation(Origin+FVector(0,-100,0));
        Rival->SetActorRotation(FRotator(0,90,0));
        // Give the shotgun fixture enough health to measure all eight hits
        // without adding an elimination to the subsequent payout scenario.
        const int32 Initial=Id==SaltShop::Fold?200:100;
        Rival->Health=Initial;
        Pulse(Buyer,false);
        const int32 Expected=Initial-Items[Id].Primary*(Id==SaltShop::Fold?SaltShop::FanCount:1);
        if(Rival->Health!=Expected){
            UE_LOG(LogTemp,Error,TEXT("SESSION salt stock kit=%d expected=%d actual=%d"),Id,Expected,Rival->Health);
            return false;
        }
        if(!Fresh()) return Fail(TEXT("fresh room"));
    }
    Buyer->Credits=6000; Rival->Credits=6000;
    Buyer->ChooseKit(SaltShop::Veil);
    Rival->ChooseKit(SaltShop::Chime);
    if(Buyer->Credits!=6000-SaltShop::DollarCost(SaltShop::Veil) || Rival->Credits!=6000-SaltShop::DollarCost(SaltShop::Chime) ||
       Buyer->Kit!=SaltShop::Veil || Rival->Kit!=SaltShop::Chime)
        return Fail(TEXT("utility purchase"));
    AdvanceLifecycle(Board()->Flow.Deadline);
    const FVector Home=Buyer->GetActorLocation();
    const FVector Away=Saltworks::Site(0)+FVector(0,0,88);
    Buyer->SetActorLocation(Away);
    Pulse(Buyer,true);
    if(!Buyer->bUtilitySpent || FVector::Dist(Buyer->GetActorLocation(),Home)>10) return Fail(TEXT("return"));
    Buyer->SetActorLocation(Away);
    Pulse(Buyer,true);
    if(FVector::Dist(Buyer->GetActorLocation(),Away)>10) return Fail(TEXT("second return"));
    Pulse(Rival,true);
    if(Rival->bUtilitySpent) return Fail(TEXT("unused heal spent"));
    HurtPlayer(Rival,40,Buyer);
    Pulse(Rival,true);
    if(!Rival->bUtilitySpent || Rival->Health!=88) return Fail(TEXT("heal amount"));
    Pulse(Rival,true);
    if(Rival->Health!=88) return Fail(TEXT("second heal"));
    if(!Fresh() || Buyer->bUtilitySpent || Rival->bUtilitySpent) return Fail(TEXT("utility reset"));
    UE_LOG(LogTemp,Display,TEXT("SESSION salt stock verified sides=2 expiry=denied contact=bounded fan=8 heal=28 return=1"));
    return true;
}
