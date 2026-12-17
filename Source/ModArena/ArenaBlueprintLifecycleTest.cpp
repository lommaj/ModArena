#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaMode.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/World.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBlueprintLifecycleTest,"ModArena.Lifecycle.Blueprint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArenaBlueprintLifecycleTest::RunTest(const FString& Parameters)
{
    // Standalone, disposable event graph. No content files or edits to the open level.
    UClass* Base=AArenaMode::StaticClass();
    UPackage* Outer=GetTransientPackage();
    const FName AssetName=MakeUniqueObjectName(Outer,UBlueprint::StaticClass(),TEXT("BP_TestRace"));
    UBlueprint* BP=FKismetEditorUtilities::CreateBlueprint(Base,Outer,AssetName,BPTYPE_Normal);
    if(!TestNotNull(TEXT("ArenaMode Blueprint"),BP)) return false;
    UEdGraph* Graph=FBlueprintEditorUtils::FindEventGraph(BP);
    if(!TestNotNull(TEXT("Event Graph"),Graph)) return false;
    const FName Snapshot=TEXT("LastEntry");
    FEdGraphPinType Type;
    Type.PinCategory=UEdGraphSchema_K2::PC_Struct;
    Type.PinSubCategoryObject=FArenaFlowState::StaticStruct();
    if(!TestTrue(TEXT("Snapshot variable"),FBlueprintEditorUtils::AddMemberVariable(BP,Snapshot,Type))) return false;

    auto AddEvent=[&](FName Name){
        FGraphNodeCreator<UK2Node_Event> Builder(*Graph);
        auto* Node=Builder.CreateNode(false);
        Node->EventReference.SetExternalMember(Name,Base);
        Node->bOverrideFunction=true;
        Builder.Finalize();
        return Node;
    };
    auto* Roster=AddEvent(GET_FUNCTION_NAME_CHECKED(AArenaMode,OnRosterChanged));
    auto* Entered=AddEvent(GET_FUNCTION_NAME_CHECKED(AArenaMode,OnPhaseEntered));
    FGraphNodeCreator<UK2Node_CallFunction> CallBuilder(*Graph);
    auto* Signal=CallBuilder.CreateNode(false);
    Signal->SetFromFunction(Base->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(AArenaMode,SignalPhase)));
    CallBuilder.Finalize();
    FGraphNodeCreator<UK2Node_VariableSet> SetBuilder(*Graph);
    auto* Remember=SetBuilder.CreateNode(false);
    Remember->VariableReference.SetSelfMember(Snapshot);
    SetBuilder.Finalize();
    auto Connect=[&](UEdGraphNode* From,FName Out,UEdGraphNode* To,FName In){
        UEdGraphPin* A=From->FindPin(Out,EGPD_Output);
        UEdGraphPin* B=To->FindPin(In,EGPD_Input);
        return A && B && Graph->GetSchema()->TryCreateConnection(A,B);
    };
    auto* EventPin=Signal->FindPin(TEXT("Event"),EGPD_Input);
    if(!TestNotNull(TEXT("Signal Phase event name"),EventPin)) return false;
    Graph->GetSchema()->TrySetDefaultValue(*EventPin,TEXT("Ready"));
    if(!TestTrue(TEXT("Roster to Signal Phase"),Connect(Roster,UEdGraphSchema_K2::PN_Then,Signal,UEdGraphSchema_K2::PN_Execute)) ||
       !TestTrue(TEXT("Phase entry to Set"),Connect(Entered,UEdGraphSchema_K2::PN_Then,Remember,UEdGraphSchema_K2::PN_Execute)) ||
       !TestTrue(TEXT("Pass snapshot"),Connect(Entered,TEXT("State"),Remember,Snapshot))) return false;

    FKismetEditorUtilities::CompileBlueprint(BP);
    if(!TestTrue(TEXT("Graph compiled"),BP->GeneratedClass && BP->Status!=BS_Error)) return false;
    auto* Defaults=BP->GeneratedClass->GetDefaultObject<AArenaMode>();
    Defaults->Lifecycle={
        {"Grid",0,{{"Ready","Sprint"}}},
        {"Sprint",12,{{"Timeout","Podium"}}},
        {"Podium",0,{}}
    };
    // Compile again to exercise Blueprint class-default reinstancing.
    FKismetEditorUtilities::CompileBlueprint(BP);
    if(!TestTrue(TEXT("Defaults compiled"),BP->GeneratedClass && BP->Status!=BS_Error)) return false;
    auto* Recorded=FindFProperty<FStructProperty>(BP->GeneratedClass,Snapshot);
    if(!TestTrue(TEXT("Entry snapshot type"),Recorded && Recorded->Struct==FArenaFlowState::StaticStruct())) return false;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Isolated test world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    // Actor events dispatch only after the world initializes actors for play.
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>(BP->GeneratedClass);
    if(!TestNotNull(TEXT("Blueprint instance"),Mode) || !TestEqual(TEXT("Inherited phases"),Mode->Lifecycle.Num(),3)) return false;
    Mode->Match=World->SpawnActor<AArenaState>();
    if(!TestNotNull(TEXT("State"),Mode->Match.Get())) return false;
    auto Check=[&](int32 Serial,FName Phase,FName Cause){
        const auto& Entry=*Recorded->ContainerPtrToValuePtr<FArenaFlowState>(Mode);
        const auto& Flow=Mode->Match->Flow;
        return TestTrue(*FString::Printf(TEXT("Blueprint received %s"),*Phase.ToString()),
            Entry.Serial==Serial && Entry.Phase==Phase && Entry.Cause==Cause &&
            Flow.Serial==Serial && Flow.Phase==Phase && Flow.Deadline==Entry.Deadline);
    };
    Mode->StartLifecycle();
    if(!Check(1,"Grid","Start")) return false;
    Mode->NotifyRosterChange(true);
    if(!Check(2,"Sprint","Ready") || !TestEqual(TEXT("Server clock"),Mode->Match->PhaseSecondsLeft(),12)) return false;
    const double Deadline=Mode->Match->Flow.Deadline;
    Mode->AdvanceLifecycle(Deadline-.01);
    if(!Check(2,"Sprint","Ready")) return false;
    Mode->AdvanceLifecycle(Deadline);
    if(!Check(3,"Podium","Timeout")) return false;
    Mode->NotifyRosterChange(false);
    return Check(3,"Podium","Timeout") && TestEqual(TEXT("Timer cleared"),Mode->Match->PhaseSecondsLeft(),0);
}
#endif
