#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayWardProof,"ModArena.Gear.RelayWard",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FRelayWardProof::RunTest(const FString&)
{
    using namespace RelayWard;
    for(const bool Shield:{true,false}){
        FStrokes Main,Detail;
        Pattern(Shield,Main,Detail);
        for(const FStrokes* Layer:{&Main,&Detail}){
            const int32 Strokes=Shield?(Layer==&Main?48:16):12;
            if(!TestTrue(TEXT("closed stroke topology"),Layer->Points.Num()==Strokes*24 &&
                Layer->Normals.Num()==Layer->Points.Num() && Layer->Faces.Num()==Strokes*36)) return false;
            for(int32 I=0;I<Layer->Faces.Num();I+=3){
                const int32 A=Layer->Faces[I],B=Layer->Faces[I+1],C=Layer->Faces[I+2];
                if(!Layer->Points.IsValidIndex(A) || !Layer->Points.IsValidIndex(B) || !Layer->Points.IsValidIndex(C)){
                    AddError(TEXT("invalid status facet"));return false;
                }
                const FVector Origin=Layer->Points[A];
                const FVector Cross=(Layer->Points[B]-Origin)^(Layer->Points[C]-Origin);
                if(Origin.ContainsNaN() || Origin.Size2D()*1.07>=34 || FMath::Abs(Origin.Z)>10 ||
                   !Layer->Normals[A].IsNormalized() || (Cross|Layer->Normals[A])>=-.001){
                    AddError(TEXT("out-of-bounds or degenerate status geometry"));return false;
                }
            }
        }
    }
    // Exercise real components and materials on an unpossessed remote rig in
    // a private world. Supply only the status snapshot normally replicated.
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("private game world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* State=World->SpawnActor<ARelayState>();
    auto* Runner=World->SpawnActor<ARelayRunner>();
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!TestTrue(TEXT("Relay status fixture"),State && State->Alloy && Runner && Card)) return false;
    Runner->SetPlayerState(Card);
    Card->Team=0;
    State->Ready=State->bFromLobby=true;
    State->Playlist=TEXT("CTF");
    State->bLobbyOpen=false;
    State->Winner=-1;
    State->Warmup=0;
    State->Elapsed=1;
    Runner->Health=100;
    auto Tick=[&](bool Shield,bool Haste,float Step=.05f,bool Quiet=false,bool Viewed=false){
        Present(*Runner,State,Step,Viewed,Quiet);
        return Verify(*Runner,Shield,Haste);
    };
    TestTrue(TEXT("no support, no components"),Tick(false,false));
    Runner->Barrier=25;
    Runner->BarrierUntil=6.f;
    if(!TestTrue(TEXT("active barrier"),Tick(true,false))) return false;
    auto Plates=Runner->WardView->Plates.Mesh;
    Runner->HasteUntil=4.f;
    if(!TestTrue(TEXT("coexisting support"),Tick(true,true))) return false;
    auto Feathers=Runner->WardView->Feathers.Mesh;
    Runner->Barrier=15;
    if(!TestTrue(TEXT("partial absorption retains both meshes"),Tick(true,true) &&
        Runner->WardView->Impact==1 && Plates==Runner->WardView->Plates.Mesh &&
        Feathers==Runner->WardView->Feathers.Mesh)) return false;
    const double Expanded=Plates->GetRelativeScale3D().X;
    TestTrue(TEXT("ripple fades without another server change"),Tick(true,true,.23f) &&
        Runner->WardView->Impact==0 && Expanded>Plates->GetRelativeScale3D().X);
    Runner->Barrier=12;
    Runner->BarrierUntil=7.f;
    TestTrue(TEXT("new deadline does not count as absorption"),Tick(true,true) && !Runner->WardView->Impact);
    const auto QuietPose=[&](){return Feathers->GetRelativeTransform();};
    if(!TestTrue(TEXT("reduced layers"),Tick(true,true,.05f,true) &&
        !Plates->IsMeshSectionVisible(1) && !Feathers->IsMeshSectionVisible(1))) return false;
    const FTransform Foot=QuietPose(),Belt=Plates->GetRelativeTransform();
    Runner->Barrier=10;
    TestTrue(TEXT("quiet motion is static even on contact"),Tick(true,true,.25f,true) && !Runner->WardView->Impact &&
        Foot.Equals(QuietPose()) && Belt.Equals(Plates->GetRelativeTransform()));
    TestTrue(TEXT("return to motion"),Tick(true,true,.1f) && Feathers->IsMeshSectionVisible(1) &&
        !Foot.Equals(QuietPose()));
    State->Elapsed=4;
    TestTrue(TEXT("haste expires separately"),Tick(true,false) && !Feathers.IsValid());
    State->Elapsed=7;
    TestTrue(TEXT("barrier expiry removes presentation"),Tick(false,false) && !Plates.IsValid());
    Runner->BarrierUntil=10;
    Runner->HasteUntil=11;
    TestTrue(TEXT("first person hides both"),Tick(false,false,.016f,false,true));
    TestTrue(TEXT("later third person restores both"),Tick(true,true) && Runner->WardView->Impact==0);
    Runner->Barrier=0;
    TestTrue(TEXT("depletion removes shield immediately"),Tick(false,true));
    Runner->Health=0;
    TestTrue(TEXT("death clears pulse"),Tick(false,false));
    Runner->Health=100;
    Runner->HasteUntil=0;
    TestTrue(TEXT("respawn clear"),Tick(false,false));
    Runner->HasteUntil=12;
    TestTrue(TEXT("second activation"),Tick(false,true));
    State->Winner=1;
    TestTrue(TEXT("results retire active geometry"),Tick(false,false));
    TestTrue(TEXT("presentation leaves authority intact"),Runner->HasteUntil==12 && Runner->Health==100 &&
        Runner->Barrier==0 && Runner->BarrierUntil==10 && !Card->Frags && !Card->Deaths);
    Runner->SetPlayerState(nullptr);
    return !HasAnyErrors();
}
