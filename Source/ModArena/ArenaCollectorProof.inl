// Included by ArenaViewModel.cpp so tests exercise the production construction
// paths with copied catalog rows. No process flag can change real asset lookup.
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"

namespace ArenaCollectorProof
{
static bool Safe(const UPrimitiveComponent* P)
{
    return IsValid(P) && P->IsRegistered() && P->IsVisible() &&
        P->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !P->GetGenerateOverlapEvents();
}

static bool Geometry(UProceduralMeshComponent* Part)
{
    if(!Safe(Part) || !Part->GetNumSections()) return false;
    for(int32 I=0;I<Part->GetNumSections();++I){
        const auto* Section=Part->GetProcMeshSection(I);
        if(!Section || Section->bEnableCollision || !Section->bSectionVisible ||
           Section->ProcIndexBuffer.Num()<3 || Section->ProcVertexBuffer.Num()<3 || !Part->GetMaterial(I)) return false;
    }
    return true;
}

static bool Exact(const UStaticMeshComponent* Part,const ArenaCatalog::FRow& Row)
{
    if(!Safe(Part) || !Row.Collector || !Part->GetStaticMesh() ||
       Part->GetStaticMesh()->GetOutermost()->GetName()!=Row.Collector) return false;
    const int32 MatCount=Part->GetNumMaterials();
    if(MatCount<2 || MatCount>12 || Part->GetStaticMesh()->GetNumTexCoords(0)<1) return false;
    for(int32 I=0;I<MatCount;++I) if(!Part->GetMaterial(I)) return false;
    if(MatCount==6 && Part->GetMaterialIndex(TEXT("Carbon"))!=INDEX_NONE){
        for(const TCHAR* Slot:{TEXT("Carbon"),TEXT("Enamel"),TEXT("Titanium"),TEXT("Obsidian")}){
            const int32 Index=Part->GetMaterialIndex(Slot);
            auto* Mat=Index!=INDEX_NONE?Part->GetMaterial(Index):nullptr;
            if(!Mat || Mat->GetOutermost()->GetName()!=FString(TEXT("/Game/Pickups/Aegis/M_MA_"))+Slot)
                return false;
        }
    }
    // The baked hero models combine all fixed markings in a named chassis.
    // Assert the exact authored slot family, including the original material.
    using ArenaCatalog::EForm;
    const bool Baked=Row.Form==EForm::Pulse || Row.Form==EForm::BFG10K || Row.Form==EForm::Bloom || Row.Form==EForm::Knot ||
        Row.Form==EForm::Prism || Row.Form==EForm::Wrench || Row.Form==EForm::Beam || Row.Form==EForm::Sleeve ||
        Row.Form==EForm::Arc || Row.Form==EForm::Eclipse || Row.Form==EForm::Flux ||
        Row.Form==EForm::Comet || Row.Form==EForm::Vortex || Row.Form==EForm::Translocator ||
        Row.Form==EForm::ImpactHammer || Row.Form==EForm::Vault || Row.Form==EForm::Chorus ||
        Row.Form==EForm::Wisp || Row.Form==EForm::Duet || Row.Form==EForm::Minigun ||
        Row.Form==EForm::Chime || Row.Form==EForm::Veil || Row.Form==EForm::Skip || Row.Form==EForm::Fold ||
        Row.Form==EForm::Reach || Row.Form==EForm::M4A1S || Row.Form==EForm::Deagle ||
        Row.Form==EForm::Mender || Row.Form==EForm::RailPistol || Row.Form==EForm::Warden ||
        Row.Form==EForm::Anchor || Row.Form==EForm::Courier || Row.Form==EForm::Kite || Row.Form==EForm::Flamethrower || Row.Form==EForm::Weaver ||
        Row.Form==EForm::Tranquilizer || Row.Form==EForm::Incendiary || Row.Form==EForm::Surge || Row.Form==EForm::Frost;
    const FName Fixed=Baked?FName(*(TEXT("Chassis_")+Part->GetStaticMesh()->GetName().RightChop(3))):FName(TEXT("Signal"));
    const int32 Slot=Part->GetMaterialIndex(Fixed);
    if(Baked && MatCount!=((Row.Form==EForm::Chorus || Row.Form==EForm::Flamethrower)?3:2)) return false;
    if(Row.Form==EForm::Flamethrower){
        const int32 Gust=Part->GetMaterialIndex(TEXT("IonBlast"));
        if(Gust==INDEX_NONE || !Part->GetMaterial(Gust)) return false;
    }
    if(Row.Form==EForm::Chorus){
        const int32 Lower=Part->GetMaterialIndex(TEXT("IonLower"));
        if(Lower==INDEX_NONE || !Part->GetMaterial(Lower)) return false;
    }
    if(Slot==INDEX_NONE || Part->GetMaterial(Slot)!=Part->GetStaticMesh()->GetMaterial(Slot)) return false;
    const int32 Ion=Part->GetMaterialIndex(TEXT("Ion"));
    return Ion!=INDEX_NONE && Part->GetMaterial(Ion) && !Part->ComponentHasTag(TEXT("ArenaCollectorFallback"));
}

static bool WorldPart(UProceduralMeshComponent* Root,USkeletalMeshComponent* Rig,const ArenaCatalog::FRow& Row,bool Missing)
{
    const bool Held=Rig!=nullptr;
    if(!(Missing?Geometry(Root):Safe(Root)) || Root->ComponentHasTag(TEXT("ArenaCollectorFallback"))!=Missing ||
       Root->bOnlyOwnerSee || bool(Root->bOwnerNoSee)!=Held ||
       !Root->GetRelativeScale3D().Equals(FVector(Held?(Missing?1.65:1.25):(Missing?6.4:2.15)),.001)) return false;
    if(Held && (Root->GetAttachParent()!=Rig || Root->GetAttachSocketName()!=TEXT("hand_r") ||
       !Root->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Row.Action))))) return false;
    int32 CollectorChildren=0,Actions=0;
    for(USceneComponent* Child:Root->GetAttachChildren()){
        if(!Child || Child->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        if(Child->ComponentHasTag(TEXT("ArenaMechanism"))){
            auto* Action=Cast<UStaticMeshComponent>(Child);
            if(!Safe(Action) || !Action->GetStaticMesh() || Action->bOnlyOwnerSee || bool(Action->bOwnerNoSee)!=Held) return false;
            ++Actions;
        }else ++CollectorChildren;
    }
    if(Actions!=(Missing?0:ArenaActionCount(Row.Collector))) return false;
    if(CollectorChildren!=(Missing?0:1)) return false;
    if(Missing) return true;
    auto* Shell=Cast<UStaticMeshComponent>(Root->GetChildComponent(0));
    return Exact(Shell,Row) && Shell->ComponentHasTag(TEXT("ArenaCollector")) &&
        !Shell->bOnlyOwnerSee && bool(Shell->bOwnerNoSee)==Held;
}

static bool Camera(const FArenaViewModel& Model,AArenaRunner* Hero,const ArenaCatalog::FRow& Row,bool Missing)
{
    auto* Body=Model.Body.Get();
    auto* Shell=Model.Collector.Get();
    const bool Sleeve=!Missing && Row.Form==ArenaCatalog::EForm::Sleeve;
    const bool bNoFlash = Sleeve || Row.Form==ArenaCatalog::EForm::Flux || Row.Form==ArenaCatalog::EForm::Flamethrower ||
        Row.Form==ArenaCatalog::EForm::Veil || Row.Form==ArenaCatalog::EForm::Knot ||
        Row.Form==ArenaCatalog::EForm::Wrench || ArenaView::IsInjector(Row.Collector) ||
        Row.Form==ArenaCatalog::EForm::Translocator || Row.Form==ArenaCatalog::EForm::ImpactHammer;
    if(!Safe(Body) || !Safe(Shell) || Body->GetAttachParent()!=Hero->Eyes || Shell->GetAttachParent()!=Body ||
        !Body->bOnlyOwnerSee || !Shell->bOnlyOwnerSee || Body->ComponentHasTag(TEXT("ArenaCollectorFallback"))!=Missing ||
        !(Missing?Geometry(Model.Ring.Get()):Safe(Model.Ring.Get())) || (!bNoFlash && !Geometry(Model.Core.Get())) || Model.Form!=Row.Form) return false;
    auto* Glove=Model.Grip.Get();
    const auto* Arm=Model.LanceArm.Get();
    if(Sleeve!=IsValid(Arm)) return false;
    if(Sleeve && (!Safe(Arm) || Arm->bHiddenInGame || !Arm->bOnlyOwnerSee || Arm->bOwnerNoSee ||
       !ArenaView::MatchesCharacter(Arm) ||
       Arm->GetAttachParent()!=Body || !Arm->GetRelativeTransform().Equals(FTransform::Identity) ||
       !Safe(Model.Core.Get()) || Model.Core->GetNumSections()!=0)) return false;
    if(!IsValid(Glove) || !Glove->IsRegistered() || Glove->IsVisible()==(Missing || Sleeve) ||
       Glove->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Glove->GetGenerateOverlapEvents() ||
       !Glove->bOnlyOwnerSee || bool(Glove->bHiddenInGame)!=(Missing || Sleeve) ||
       Glove->GetAttachParent()!=Body || !Glove->GetRelativeTransform().Equals(FTransform::Identity) ||
       !Glove->GetSkinnedAsset() ||
       (Row.Form==ArenaCatalog::EForm::Sleeve ?
            Glove->GetSkinnedAsset()->GetName()!=TEXT("SK_Glove_R") || Glove->GetNumMaterials()!=7 :
            !ArenaView::MatchesCharacterGrip(Glove,false)) ||
       Glove->GetBoneIndex(TEXT("index_03"))==INDEX_NONE ||
       !Model.ClosedIndex.GetLocation().Equals(FVector(5.,4.87,-12.54),.05)) return false;
    if(!Missing && (!Safe(Model.Mechanism.Part.Get()) || !Model.Mechanism.Part->bOnlyOwnerSee ||
       Model.Mechanism.Part->GetAttachParent()!=Body || Model.Mechanism.Part->GetStaticMesh()->GetName()!=
       Shell->GetStaticMesh()->GetName()+TEXT("_Action"))) return false;
    if(Missing) return !Model.Mechanism.Part.IsValid() && !Shell->GetStaticMesh() && !Model.Trim.IsValid() && Geometry(Body);
    return Model.Trim.IsValid() && !Body->GetNumSections() && Exact(Shell,Row);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCollectorProof,"ModArena.Gear.CollectorRecovery",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaCollectorProof::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("CollectorProof"))){
        AddInfo(TEXT("Standalone fixture only. Run Tools/TestCollectorRecovery.ps1"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& C:GEngine->GetWorldContexts())
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetNetMode()==NM_Standalone) World=C.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* State=World?World->GetGameState<AArenaState>():nullptr;
    if(!Hero || !Hero->Eyes || !Hero->GetMesh() || !State || !State->FreeRun || !State->Ready || !State->Alloy || !State->Sphere){
        AddError(TEXT("Missing local practice world, rig or marker assets"));
        return false;
    }
    const int32 HeroBefore=Hero->GetComponents().Num(),StateBefore=State->GetComponents().Num();
    const FVector Location(120,170,24);
    FArenaViewModel Sample;
    auto Check=[&](const ArenaCatalog::FRow& Row,bool Pickup,bool Drop,bool Missing){
        using namespace ArenaCollectorProof;
        // Reuse the same camera components. A failed lookup after a successful
        // equip must remove stale geometry even when the form has not changed.
        Sample.Build(Hero,State->Alloy,Row);
        const int32 HeroMounted=Hero->GetComponents().Num();
        const bool ViewOK=Camera(Sample,Hero,Row,Missing);
        auto* Held=MakeHeldCore(State,Hero->GetMesh(),Row);
        const bool HandOK=WorldPart(Held,Hero->GetMesh(),Row,Missing);
        DestroyArenaCore(Held);
        bool GroundOK=true;
        if(Pickup){
            auto* Part=MakePickupCore(State,Row);
            GroundOK=WorldPart(Part,nullptr,Row,Missing);
            DestroyArenaCore(Part);
        }
        if(Drop){
            auto* Part=ArenaView::CreateDrop(State,Row,Location);
            GroundOK=GroundOK && Safe(Part) && Part->ComponentHasTag(TEXT("SaltDrop")) &&
                !Part->bOnlyOwnerSee && !Part->bOwnerNoSee && Part->GetComponentLocation().Equals(Location,.001) &&
                (Missing?(Part->ComponentHasTag(TEXT("ArenaCollectorFallback")) &&
                    Part->GetStaticMesh()==State->Sphere && Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)) &&
                    Part->GetComponentScale().Equals(FVector(.28,.28,.38),.001)):
                    (Exact(Part,Row) && Part->GetComponentScale().Equals(FVector(1.75),.001)));
            ArenaView::FMechanism::Remove(Part);
            if(Part) Part->DestroyComponent();
        }
        const bool Clean=Hero->GetComponents().Num()==HeroMounted && State->GetComponents().Num()==StateBefore;
        if(!ViewOK || !HandOK || !GroundOK || !Clean)
            AddError(FString::Printf(TEXT("%s missing=%d camera=%d hand=%d ground=%d clean=%d"),
                Row.Action,int32(Missing),int32(ViewOK),int32(HandOK),int32(GroundOK),int32(Clean)));
    };

    int32 Count=0,Pickups=0,Drops=0;
    for(const TCHAR* Name:{TEXT("arena"),TEXT("circuit"),TEXT("beam"),TEXT("freeze"),TEXT("instafreeze"),
                           TEXT("surge"),TEXT("relay"),TEXT("salt")}){
        const FString Pack(Name);
        const auto Rows=ArenaCatalog::Rows(Pack);
        for(int32 I=0;I<Rows.Num();++I){
            const bool Pickup=I>0 && (Pack=="arena" || Pack=="circuit");
            const bool Drop=I>0 && Pack=="salt";
            Check(Rows[I],Pickup,Drop,false);
            ++Count; Pickups+=int32(Pickup); Drops+=int32(Drop);
            UE_LOG(LogTemp,Display,TEXT("COLLECTOR_CHECK row pack=%s action=%s mesh=%s"),Name,Rows[I].Action,Rows[I].Collector);
        }
    }
    for(const auto& Row:ArenaCatalog::RelaySidearms()){
        Check(Row,false,false,false);
        ++Count;
        UE_LOG(LogTemp,Display,TEXT("COLLECTOR_CHECK row pack=relay_sidearm action=%s mesh=%s"),Row.Action,Row.Collector);
    }
    TestEqual(TEXT("full roster"),Count,49);
    TestEqual(TEXT("field pickups"),Pickups,20);
    TestEqual(TEXT("transferable kits"),Drops,10);
    const auto& Wave=ArenaCatalog::Rows(TEXT("salt"))[1];
    Check(Wave,false,true,false);
    for(const TCHAR* Path:{TEXT("/Game/Pickups/ProofMissing/SM_Absent"),TEXT("/Engine/BasicShapes/Sphere")}){
        auto Copy=Wave;
        Copy.Collector=Path;
        // Repeat each failure to verify warning suppression. Use the same
        // borrowed row for the pickup factory, independent of map rules.
        AddExpectedMessagePlain(FString::Printf(TEXT("COLLECTOR procedural fallback for %s context="),Path),
            ELogVerbosity::Warning,EAutomationExpectedMessageFlags::Contains,4);
        Check(Copy,true,true,true);
        Check(Copy,true,true,true);
        Check(Wave,false,true,false);
        Check(ArenaCatalog::Base[1],true,false,false);
    }
    if(auto* Glove=Sample.Grip.Get()){
        auto Tip=[&](float Flash,bool Stable,bool Reduced){
            Sample.UpdateGrip(Flash,Stable,Reduced);
            return Glove->GetBoneTransformByName(TEXT("index_03"),EBoneSpaces::ComponentSpace).GetLocation();
        };
        const auto Closed=Tip(.085f,false,false);
        const auto Relaxed=Tip(0,false,false);
        const auto Reduced=Tip(0,false,true);
        TestTrue(TEXT("index motion follows action"),Closed.X>4. && !Closed.ContainsNaN() &&
            Relaxed.X>Closed.X+.1 && Reduced.X>Closed.X && Reduced.X<Relaxed.X);
        TestTrue(TEXT("stable grip and repeatable motion"),Tip(0,true,false).Equals(Closed,.001) &&
            Tip(0,false,false).Equals(Relaxed,.001) && Tip(.085f,false,false).Equals(Closed,.001));
        Glove->DestroyComponent();
    }
    ArenaView::FMechanism::Remove(Sample.Body.Get());
    if(Sample.Collector.IsValid()) Sample.Collector->DestroyComponent();
    if(Sample.Core.IsValid()) Sample.Core->DestroyComponent();
    if(Sample.Ring.IsValid()) Sample.Ring->DestroyComponent();
    if(Sample.Body.IsValid()) Sample.Body->DestroyComponent();
    TestEqual(TEXT("no view or hand leaks"),Hero->GetComponents().Num(),HeroBefore);
    TestEqual(TEXT("no world model leaks"),State->GetComponents().Num(),StateBefore);
    if(!HasAnyErrors()) UE_LOG(LogTemp,Display,TEXT("COLLECTOR_CHECK passed views=49 hands=49 pickups=20 drops=10 faults=2 recovery=2"));
    return !HasAnyErrors();
}
