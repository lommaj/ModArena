// Included only in ArenaGear.cpp so the ordinary grant and timer paths
// can be exercised without publishing extra runtime or test accessors.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaResourceGrammarTest,"ModArena.Gear.ResourceGrammar",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaResourceGrammarTest::RunTest(const FString&)
{
    using namespace ArenaResources;
    FPolicy P;
    TestTrue(TEXT("Three slots"),Parse(TEXT("0:0|4:5|16:8"),7,P) &&
        P.Mask==7 && P.Charges[1]==4 && P.Seconds[1]==5 && P.Charges[2]==16 && P.Seconds[2]==8);
    TestTrue(TEXT("Sparse projection and boundary values"),Parse(TEXT("0:0|1:2|0:7|99:60"),269,P) &&
        P.Mask==269 && !P.Charges[1] && !P.Seconds[1] && P.Charges[2]==1 && P.Seconds[2]==2 &&
        P.Charges[3]==0 && P.Seconds[3]==7 && P.Charges[8]==99 && P.Seconds[8]==60);
    TestTrue(TEXT("Eight rows"),Valid(TEXT("0:0|99:60|99:60|0:60|99:60|99:60|99:60|99:60"),255));
    TestFalse(TEXT("Partial row rejected"),Parse(TEXT("0:0|1:2|16:"),7,P));
    TestTrue(TEXT("No stale or partially committed values"),!P.Mask && !P.Charges[2] && !P.Seconds[8] && !P.Charges[8]);
    for(int32 Mask:{-1,0,1,2,6,511,513,1025}){
        TestFalse(TEXT("Missing starter or invalid mask"),Valid(TEXT("0:0|4:5"),Mask));
    }
    TestFalse(TEXT("All nine not available to community packs"),
        Valid(TEXT("0:0|4:5|4:5|0:2|4:5|4:5|4:5|4:5|4:5"),511));
    TestFalse(TEXT("Orbit cannot expire"),Valid(TEXT("0:0|1:2"),9));
    TestFalse(TEXT("Orbit does need a floor timer"),Valid(TEXT("0:0|0:0"),9));
    for(const TCHAR* Invalid:{
        TEXT(""),TEXT("0:0"),TEXT("0:0|"),TEXT("0:0||1:2"),TEXT("0:0|1:2|"),TEXT("0:0|1:2|2:4"),
        TEXT("0:2|4:5"),TEXT("1:0|4:5"),TEXT("00:0|4:5"),TEXT("0:0|0:5"),TEXT("0:0|4:1"),
        TEXT("0:0|4:61"),TEXT("0:0|100:2"),TEXT("0:0|2147483648:2"),TEXT("0:0|1:02"),
        TEXT("0:0|01:2"),TEXT("0:0|1.0:2"),TEXT("0:0|+1:2"),TEXT("0:0|1:-2"),
        TEXT("0:0|1: 2"),TEXT(" 0:0|1:2"),TEXT("0:0|1:2 "),TEXT("0:0|1:2\n"),TEXT("0:0|1:2x")
    }) TestFalse(TEXT("Malformed or out of range pair"),Valid(Invalid,3));
    FString Hidden(TEXT("0:0|1:2X"));
    Hidden[7]=0;
    TestFalse(TEXT("Embedded terminator"),Valid(Hidden,3));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaResourcePolicyTest,"ModArena.Gear.ResourcePolicy",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaResourcePolicyTest::RunTest(const FString&)
{
    using namespace ArenaGear;
    FArenaRules Rules;
    auto& P=Rules.Resources;
    if(!TestTrue(TEXT("Sparse policy"),ArenaResources::Parse(TEXT("0:0|4:5|16:8|0:11|99:60"),271,P))) return false;
    Rules.CatalogMask=P.Mask;
    FArenaGearState Player,Bot;
    for(FArenaGearState* Bag:{&Player,&Bot}){
        TestFalse(TEXT("No starter grant"),Give(*Bag,0,false,P));
        TestFalse(TEXT("Hidden slot unavailable"),Give(*Bag,7,false,P));
        TestTrue(TEXT("Granted to cap, duplicate rejected"),Give(*Bag,1,false,P) &&
            Bag->Charge[1]==4 && !Give(*Bag,1,false,P) && Choose(*Bag,1));
        TestTrue(TEXT("Refill restores cap without stacking"),Spend(*Bag) &&
            Bag->Charge[1]==3 && Give(*Bag,1,false,P) && Bag->Charge[1]==4);
        for(int32 I=0;I<4;++I) TestTrue(TEXT("One primary per charge"),Spend(*Bag));
        TestTrue(TEXT("Depleted item falls back to starter"),!Spend(*Bag) && Bag->Selected==0 && !Bag->Charge[1]);
        TestTrue(TEXT("Orbit stays unlimited"),Give(*Bag,3,false,P) && Choose(*Bag,3) &&
            Spend(*Bag) && Spend(*Bag) && !Bag->Charge[3] && !Give(*Bag,3,false,P));
        TestTrue(TEXT("Last physical slot"),Give(*Bag,8,false,P) && Bag->Charge[8]==99);
    }
    TestTrue(TEXT("Independent timers"),RefillDelay(1,false,P)==5 && RefillDelay(2,false,P)==8 &&
        RefillDelay(3,false,P)==11 && RefillDelay(8,false,P)==60);
    TestTrue(TEXT("Armor unaffected"),RefillDelay(9,false,P)==12 && Recharge(Player)==25 && !Recharge(Player));
    FArenaGearState Circuit;
    TestTrue(TEXT("Circuit ignores policy"),Give(Circuit,1,true,P) && Circuit.Charge[1]==ArenaCatalog::Circuit[1].MaxCharge &&
        Give(Circuit,7,true,P) && RefillDelay(1,true,P)==12 && RefillDelay(8,true,P)==35);
    TestTrue(TEXT("Foundry reload clears all selection and resources"),Rules.Load(TEXT("Foundry")) &&
        Rules.CatalogMask==FArenaRules::FullCatalog && Rules.CatalogArt.IsEmpty() && !P.Mask && !P.Charges[8] && !P.Seconds[2]);
    FArenaGearState Stock;
    TestTrue(TEXT("Restored stock caps and timers"),Give(Stock,1,false,P) && Stock.Charge[1]==ArenaCatalog::Base[1].MaxCharge &&
        Give(Stock,2,false,P) && Stock.Charge[2]==ArenaCatalog::Base[2].MaxCharge && RefillDelay(1,false,P)==12 && RefillDelay(8,false,P)==35);
    return !HasAnyErrors();
}
