#include "StreetMarket.h"
#include "Conversion/SaltRun.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"

namespace Market
{
enum class E : uint8 {
    Orange,LimeFruit,Apple,Lemon,OrangeHalf,LimeFruitHalf,AppleHalf,LemonHalf,
    Basket,Produce,Tree,Cactus,Flowers,Jug,Bottle,Tin,Table,Kettle,Cup,RedSeat,TealSeat,Spice,Sumac,Hamper,Roll,
    TreeFoot,TreeBody,TreeLip,CactusFoot,CactusBody,CactusLip,FlowersFoot,FlowersBody,FlowersLip,JugFoot,JugBody,JugLip,TreeRoots,CactusRoots,FlowersRoots,Soil,Count
};
struct FSpec {const TCHAR* Mesh; FVector Half; double Kick;};
static const FSpec Specs[]={
    {TEXT("Orange"),{6,6,6},1},{TEXT("LimeFruit"),{6,6,6},1},
    {TEXT("Apple"),{6,6,6},1},{TEXT("Lemon"),{6,6,6},1},
    {TEXT("OrangeHalf"),{5,5,3},1},{TEXT("LimeFruitHalf"),{5,5,3},1},
    {TEXT("AppleHalf"),{5,5,3},1},{TEXT("LemonHalf"),{5,5,3},1},
    {TEXT("Basket"),{20,20,10},1.15},{TEXT("Produce"),{33,22,15},.84},
    {TEXT("Tree"),{27,27,37},.39},{TEXT("Cactus"),{27,27,35},.47},
    {TEXT("Flowers"),{17,17,22},.76},{TEXT("Jug"),{23,23,29},.64},
    {TEXT("Bottle"),{5,5,15},1.15},{TEXT("Tin"),{10,10,12},1.22},
    {TEXT("Table"),{31,31,26},.62},{TEXT("Kettle"),{15,15,19},.94},
    {TEXT("Cup"),{5,5,6},1.31},{TEXT("RedSeat"),{28,28,20},.67},
    {TEXT("TealSeat"),{28,28,20},.67},
    {TEXT("Spice"),{23,23,31},.68},{TEXT("Sumac"),{23,23,31},.68},
    {TEXT("Hamper"),{23,23,27},1.12},{TEXT("Roll"),{13,13,60},.65},
    {TEXT("TreeFoot"),{},0},
    {TEXT("TreeBody"),{},0},
    {TEXT("TreeLip"),{},0},
    {TEXT("CactusFoot"),{},0},
    {TEXT("CactusBody"),{},0},
    {TEXT("CactusLip"),{},0},
    {TEXT("FlowersFoot"),{},0},
    {TEXT("FlowersBody"),{},0},
    {TEXT("FlowersLip"),{},0},
    {TEXT("JugFoot"),{},0},
    {TEXT("JugBody"),{},0},
    {TEXT("JugLip"),{},0},
    {TEXT("TreeRoots"),{},0},
    {TEXT("CactusRoots"),{},0},
    {TEXT("FlowersRoots"),{},0},
    {TEXT("Soil"),{},0}
};
static_assert(UE_ARRAY_COUNT(Specs)==int(E::Count));
struct FStock { E Kind; double X,Y,Z,Yaw; int Parent; };
static constexpr FStock Layout[]={
#include "MarketLayout.inl"
};
constexpr int MaxFlying=120, MaxSpray=168;
struct FPiece {
    FVector At,Velocity{},Spin{};
    FQuat Rotation;
    E Kind;
    int Slot;
    bool Gone=false,Loose=false;
    double Air=0;
};
struct FDrop {
    FVector At,Velocity,Spin;
    FQuat Rotation;
    E Kind;
    int Slot;
    double Scale,Life,Radius;
    bool Resting=false;
};
static bool IsFruit(E Kind){return Kind<=E::Lemon;}
static bool IsPlant(E Kind){return Kind>=E::Tree && Kind<=E::Flowers;}

// Distance along a finite ray. Local-space slabs let a round clear the
// top of a fruit box and strike just one apple.
static double Entry(const FPiece& P,FVector Start,FVector Dir,double Limit)
{
    const FVector To=P.At-Start;
    const double Along=To.Dot(Dir);
    const FVector D=To-Along*Dir;
    if(Along < -64 || Along>Limit+64 || D.SizeSquared()>64.*64.) return DBL_MAX;
    if(IsFruit(P.Kind)){
        const double H=36.-D.SizeSquared();
        if(H<0 || Along<0) return DBL_MAX;
        const double Near=Along-FMath::Sqrt(H);
        return Near<=Limit ? FMath::Max(0.,Near) : DBL_MAX;
    }
    const FVector O=P.Rotation.UnrotateVector(-To), V=P.Rotation.UnrotateVector(Dir);
    const FVector Extent=Specs[int(P.Kind)].Half;
    double Near=0,Far=Limit;
    for(int Axis=0;Axis<3;++Axis){
        if(FMath::Abs(V[Axis])<1.e-7){
            if(FMath::Abs(O[Axis])>Extent[Axis]) return DBL_MAX;
            continue;
        }
        const double A=(-Extent[Axis]-O[Axis])/V[Axis],B=(Extent[Axis]-O[Axis])/V[Axis];
        Near=FMath::Max(Near,FMath::Min(A,B));
        Far=FMath::Min(Far,FMath::Max(A,B));
        if(Far<Near) return DBL_MAX;
    }
    return Near;
}
}

struct FStreetGoods
{
    TWeakObjectPtr<UInstancedStaticMeshComponent> Batches[int(Market::E::Count)];
    TArray<Market::FPiece> Pieces;
    TArray<int> Flying;
    TArray<Market::FDrop> Spray;
    int Round=0,ActiveDrops=0;
    double Remainder=0;
    bool Dirty[int(Market::E::Count)]{};
    void Place(Market::E Kind,int Slot,const FVector& At,const FQuat& Rotation,double Scale=1.)
    {
        if(auto* Batch=Batches[int(Kind)].Get()){
            Batch->UpdateInstanceTransform(Slot,FTransform(Rotation,At,FVector(Scale)),true,false,true);
            Dirty[int(Kind)]=true;
        }
    }
    void Flush()
    {
        for(int I=0;I<int(Market::E::Count);++I){
            if(Dirty[I] && Batches[I].IsValid()) Batches[I]->MarkRenderStateDirty();
            Dirty[I]=false;
        }
    }
    void Reset(int Number)
    {
        using namespace Market;
        Round=Number;
        Remainder=0;
        Pieces.Reset(UE_ARRAY_COUNT(Layout));
        Flying.Reset();
        Spray.Reset();
        ActiveDrops=0;
        for(auto& B:Batches) if(B.IsValid()) B->ClearInstances();
        for(const auto& Row:Layout){
            const FVector At(Row.X,Row.Y,Row.Z);
            const FQuat Rot(FVector::UpVector,FMath::DegreesToRadians(Row.Yaw));
            const auto Batch=Batches[int(Row.Kind)];
            const int Slot=Batch.IsValid()?Batch->AddInstance(FTransform(Rot,At),true):INDEX_NONE;
            FPiece Piece;
            Piece.Kind=Row.Kind;
            Piece.At=At;
            Piece.Rotation=Rot;
            Piece.Slot=Slot;
            Pieces.Add(Piece);
        }
    }

    void Toss(int Index,FVector Dir,FRandomStream& Stream,bool Spill)
    {
        using namespace Market;
        auto& P=Pieces[Index];
        if(P.Gone || (Spill && P.Loose)) return;
        if(!Flying.Contains(Index)){
            if(Flying.Num()>=MaxFlying){
                auto& Old=Pieces[Flying[0]];
                Old.Gone=true;
                Place(Old.Kind,Old.Slot,Old.At,Old.Rotation,0);
                Flying.RemoveAt(0);
            }
            Flying.Add(Index);
        }
        P.Air=0;
        P.Loose=true;
        const double Kick=Specs[int(P.Kind)].Kick;
        const FVector Scatter=Stream.VRand();
        const FVector Flat=Dir.GetSafeNormal2D();
        P.Velocity=(Flat*(Spill?155.:353.)+Scatter.GetSafeNormal2D()*(Spill?Stream.FRandRange(90,325):105.f)
            +FVector::UpVector*(Stream.FRandRange(401,558)+FMath::Max(0.,Dir.Z)*118))*Kick;
        P.Spin=(Stream.VRand()+FVector::CrossProduct(Flat,FVector::UpVector))*Stream.FRandRange(6,13)*Kick;
    }
    void Emit(Market::FDrop Drop,int Limit)
    {
        auto* Batch=Batches[int(Drop.Kind)].Get();
        if(!Batch) return;
        int Reuse=INDEX_NONE;
        for(int J=0;J<Spray.Num();++J){
            if(Spray[J].Kind!=Drop.Kind) continue;
            if(Reuse<0 || Spray[J].Life<Spray[Reuse].Life) Reuse=J;
            if(Spray[J].Life<=0) break;
        }
        if(Reuse<0 || (Spray[Reuse].Life>0 && Batch->GetInstanceCount()<Limit)){
            Drop.Slot=Batch->AddInstance(FTransform(Drop.Rotation,Drop.At,FVector(Drop.Scale)),true);
            ++ActiveDrops;
            Spray.Add(Drop);
        }else{
            if(Spray[Reuse].Life<=0) ++ActiveDrops;
            Drop.Slot=Spray[Reuse].Slot;
            Spray[Reuse]=Drop;
            Place(Drop.Kind,Drop.Slot,Drop.At,Drop.Rotation,Drop.Scale);
        }
    }

    void Burst(int Index,FVector Dir,FRandomStream& Stream)
    {
        using namespace Market;
        FPiece& P=Pieces[Index];
        P.Gone=true;
        Flying.RemoveSingleSwap(Index);
        Place(P.Kind,P.Slot,P.At,P.Rotation,0);
        const E Kind=E(int(P.Kind)+4);
        for(int K=0;K<22;++K){
            const double Size=K<2?1.08:Stream.FRandRange(.12,.46);
            const FVector Out=Stream.VRand();
            const FVector Speed=Dir*Stream.FRandRange(67,231)+Out*Stream.FRandRange(150,418)+FVector::UpVector*218.;
            Emit({P.At+Out*3,Speed,Stream.VRand()*18.,P.Rotation,Kind,INDEX_NONE,
                Size,K<2?1.8:Stream.FRandRange(.23,.63),K<2?3.:0.},MaxSpray/4);
        }
    }

    void Shatter(int Index,FVector Dir,FRandomStream& Stream)
    {
        using namespace Market;
        auto& P=Pieces[Index];
        P.Gone=true;
        Place(P.Kind,P.Slot,P.At,P.Rotation,0);
        // Three layers of six sectors follow the wheel profile in Kiln.py.
        // The first frame pulls apart at the vessel wall, not at the pivot.
        const int Pot=int(P.Kind)-int(E::Tree);
        const double Height=2*Specs[int(P.Kind)].Half.Z;
        const FVector Up=FVector::UpVector;
        const FVector Push=Dir.GetSafeNormal2D();
        constexpr double Levels[]={-.34,.005,.344};
        constexpr double Radii[]={.269,.386,.326};
        for(int Band=0;Band<3;++Band){
            const E Shard=E(int(E::TreeFoot)+Pot*3+Band);
            for(int K=0;K<6;++K){
                const FQuat Q=P.Rotation*FQuat(Up,K*UE_DOUBLE_PI/3.);
                const FVector Out=Q.GetForwardVector();
                const FVector Start=P.At+Height*(Radii[Band]*Out+Levels[Band]*Up);
                const FVector Speed=Push*Stream.FRandRange(70,185)+Out*Stream.FRandRange(98,308)+
                    Up*(Stream.FRandRange(138,294)+Band*57);
                Emit({Start,Speed,Stream.VRand()*Stream.FRandRange(9,23),Q,Shard,INDEX_NONE,
                    1.,Stream.FRandRange(5,7),Height*.074},18);
            }
        }
        if(!IsPlant(P.Kind)) return;
        const FVector Top=P.At+Up*(Height*.41);
        const FVector Spin=FVector::CrossProduct(Up,Push).GetSafeNormal();
        Emit({Top,Push*91.+Up*168.,Spin*2.6,P.Rotation,E(int(E::TreeRoots)+Pot),INDEX_NONE,
              1.,6.,11.},4);
        for(int I=0;I<16;++I){
            const FVector Out=Stream.VRand();
            Emit({Top+Out*10,Push*75.+Out*222.+Up*168.,Stream.VRand()*17.,P.Rotation,E::Soil,
                INDEX_NONE,Stream.FRandRange(.52,1.44),Stream.FRandRange(.8,2.1),2.},48);
        }
    }
};


UStreetMarket::UStreetMarket()
{
    PrimaryComponentTick.bCanEverTick=true;
}

void UStreetMarket::Populate()
{
    using namespace Market;
    auto* State=Cast<ASaltRunState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || Goods) return;
    Goods=MakeShared<FStreetGoods>();
    auto* Glaze=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Foundry/Skyline/M_SC_OP_Olive.M_SC_OP_Olive"));
    for(int I=0;I<int(E::Count);++I){
        FString Path=FString(TEXT("/Game/Foundry/Skyline/SM_SC_Loose"))+Specs[I].Mesh;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Mesh) continue;
        auto* C=NewObject<UInstancedStaticMeshComponent>(State);
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->SetStaticMesh(Mesh);
        // Glazed clay belongs to the old bazaar: pots and jugs become rusty cans, their plants stay.
        if(Glaze){
            for(int32 Slot=0;Slot<C->GetNumMaterials();++Slot){
                const auto* Now=C->GetMaterial(Slot);
                if(Now && Now->GetFName()==TEXT("M_SC_Faience")) C->SetMaterial(Slot,Glaze);
            }
        }
        C->SetAffectDistanceFieldLighting(false);
        C->SetVisibleInRayTracing(false);
        C->SetCullDistances(0,I<=int(E::LemonHalf)?3100:5900);
        C->RegisterComponent();
        Goods->Batches[I]=C;
    }
    Goods->Reset(State->Round);
}

bool UStreetMarket::Strike(FVector Start,FVector Stop)
{
    using namespace Market;
    if(!Goods || Start.ContainsNaN() || Stop.ContainsNaN()) return false;
    const double Length=(Stop-Start).Size();
    if(Length<1) return false;
    const FVector Dir=(Stop-Start)/Length;
    const int Round=CastChecked<ASaltRunState>(GetOwner())->Round;
    if(Round!=Goods->Round) Goods->Reset(Round);
    int Best=INDEX_NONE;
    double Dist=Length+.01;
    for(int I=0;I<Goods->Pieces.Num();++I){
        const auto& P=Goods->Pieces[I];
        if(P.Gone || P.Slot==INDEX_NONE) continue;
        double T=Entry(P,Start,Dir,Length);
        if(IsPlant(P.Kind)){
            // Foliage catches rounds passing above the pot.
            FPiece Crown=P;
            Crown.At+=P.Rotation.GetUpVector()*(P.Kind==E::Tree?171.:P.Kind==E::Cactus?65.:43.);
            T=FMath::Min(T,Entry(Crown,Start,Dir,Length));
        }
        if(T<Dist){Best=I;Dist=T;}
    }
    // A hit to the cart's solid timber rail jars the closest load. A shot
    // ending short of a wall cannot reach anything on its opposite side.
    if(Best==INDEX_NONE){
        const FVector Long=(Stop-FVector(1053,5319,301)).GetAbs();
        const FVector Terrace=(Stop-FVector(6156,4711.5,680)).GetAbs();
        if(!(Long.X<93 && Long.Y<47 && Long.Z<17) &&
           !(Terrace.X<47 && Terrace.Y<93 && Terrace.Z<17)) return false;
        double Near=FMath::Square(60.);
        for(int I=0;I<Goods->Pieces.Num();++I){
            const auto& B=Goods->Pieces[I];
            if(B.Kind!=E::Basket || B.Gone || B.Loose) continue;
            const double D=FVector::DistSquared(Stop,B.At);
            if(D<Near && Stop.Z<=B.At.Z && Stop.Z>B.At.Z-35){Best=I; Near=D;}
        }
    }
    if(Best==INDEX_NONE) return false;
    FRandomStream Stream(173+Best*181+Round*719);
    auto& Hit=Goods->Pieces[Best];
    if(IsFruit(Hit.Kind)) Goods->Burst(Best,Dir,Stream);
    else if(IsPlant(Hit.Kind) || Hit.Kind==E::Jug) Goods->Shatter(Best,Dir,Stream);
    else{
        Goods->Toss(Best,Dir,Stream,false);
        for(int J=Best+1;J<Goods->Pieces.Num() && Layout[J].Parent==Best;++J){
            Goods->Toss(J,Dir,Stream,true);
        }
    }
    Goods->Flush();
    return true;
}

void UStreetMarket::Simulate(float Seconds)
{
    using namespace Market;
    if(!Goods) return;
    const int Round=CastChecked<ASaltRunState>(GetOwner())->Round;
    if(Round!=Goods->Round) Goods->Reset(Round);
    if(Goods->Flying.IsEmpty() && Goods->ActiveDrops==0) return;
    constexpr double H=1./60.;
    Goods->Remainder+=FMath::Clamp(double(Seconds),0.,.1);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketBounce),false);
    Query.bIgnoreTouches=true;
    const FVector Gravity(0,0,GetWorld()->GetGravityZ());
    // The visual sweeps are read-only. Debris cannot bump pawns, obstruct
    // weapon traces, or send secondary impulses back to the gameplay world.
    auto Move=[&](auto& P,double Radius){
        P.Velocity+=Gravity*H;
        const FVector Next=P.At+P.Velocity*H;
        P.Rotation=(FQuat(P.Spin.GetSafeNormal(),P.Spin.Size()*H)*P.Rotation).GetNormalized();
        FHitResult Contact;
        if(GetWorld()->SweepSingleByChannel(Contact,P.At,Next,FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query)){
            const FVector N=Contact.Normal;
            P.At=Contact.bStartPenetrating?P.At+N*(Contact.PenetrationDepth+.1):Contact.Location+N*.1;
            const double Speed=P.Velocity.Dot(N);
            if(Speed<0){
                P.Velocity=(P.Velocity-N*Speed)*.74-N*Speed*.39;
                P.Spin*=.66;
            }
            return N.Z>.55 && P.Velocity.SizeSquared()<FMath::Square(44.);
        }
        P.At=Next;
        return false;
    };
    while(Goods->Remainder+1.e-8>=H){
        Goods->Remainder-=H;
        for(int K=Goods->Flying.Num()-1;K>=0;--K){
            auto& P=Goods->Pieces[Goods->Flying[K]];
            P.Air+=H;
            const auto& Size=Specs[int(P.Kind)].Half;
            const double R=FMath::Min(Size.Z,Size.X);
            const bool Rest=Move(P,R*.94);
            if(Rest || P.Air>=4.f){
                if(!Rest) P.Gone=true;
                else if(!IsFruit(P.Kind)){
                    // Settle on the nearest broad face rather than a corner.
                    const FVector Axis=P.Rotation.GetUpVector();
                    const FVector Down=Axis.Z<0?-FVector::UpVector:FVector::UpVector;
                    P.Rotation=(FQuat::FindBetweenNormals(Axis,Down)*P.Rotation).GetNormalized();
                    P.At.Z+=Size.Z-R*.94;
                }
                Goods->Flying.RemoveAtSwap(K);
            }
            Goods->Place(P.Kind,P.Slot,P.At,P.Rotation,P.Gone?0.:1.);
        }
        for(auto& D:Goods->Spray){
            if(D.Life<=0) continue;
            D.Life-=H;
            if(D.Life<=0) --Goods->ActiveDrops;
            if(D.Resting && D.Life>.15) continue;
            if(D.Radius>0){
                if(!D.Resting && Move(D,D.Radius)){
                    D.Resting=true;
                    if(D.Kind>=E::TreeFoot && D.Kind<=E::JugLip){
                        // The curved face lies flat on the ground.
                        D.Rotation=(FQuat::FindBetweenNormals(D.Rotation.GetForwardVector(),FVector::UpVector)*D.Rotation).GetNormalized();
                    }
                }
            }else{
                D.Velocity+=Gravity*H;
                D.At+=D.Velocity*H;
            }
            Goods->Place(D.Kind,D.Slot,D.At,D.Rotation,D.Scale*FMath::Clamp(D.Life*7.,0.,1.));
        }
    }
    Goods->Flush();
}

void UStreetMarket::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    Simulate(Dt);
}


#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ArenaGear.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreetMarketProof,"ModArena.Maps.Market",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FStreetMarketProof::RunTest(const FString&)
{
    using namespace Market;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ASaltRunState>();
    State->Layout=TEXT("DustII");
    State->Playlist=TEXT("SALTRUN");
    State->BuildGeometry();
    auto* MarketFX=State->FindComponentByClass<UStreetMarket>();
    if(!TestNotNull(TEXT("Street goods attached"),MarketFX) || !MarketFX->Goods) return false;
    auto& G=*MarketFX->Goods;
    for(auto& B:G.Batches){
        if(!TestTrue(TEXT("Model loaded"),B.IsValid())) return false;
        TestTrue(TEXT("Props never block pawns or traces"),B->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        for(int Slot=0;Slot<B->GetNumMaterials();++Slot){
            const auto* Mat=B->GetMaterial(Slot);
            TestTrue(B->GetStaticMesh()->GetName()+TEXT(" supports instancing"),
                Mat && Mat->GetMaterial() && Mat->GetMaterial()->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
        }
    }
    // Aim at goods taken from the generated layout, so moving a stand cannot
    // leave these shots pointing at an empty street.
    struct FAim { FVector From=FVector::ZeroVector,To=FVector::ZeroVector; };
    const auto Aim=[&G](TFunctionRef<bool(E)> Wanted){
        for(int I=0;I<G.Pieces.Num();++I){
            const auto& P=G.Pieces[I];
            if(P.Gone || P.Loose || !Wanted(P.Kind)) continue;
            for(int K=0;K<8;++K){
                const FVector Dir=FRotator(0,K*45.,0).Vector(), From=P.At-Dir*150;
                bool First=true;
                const double Own=Entry(P,From,Dir,150);
                for(int J=0;J<G.Pieces.Num() && First;++J){
                    const auto& O=G.Pieces[J];
                    if(J==I || O.Gone) continue;
                    double T=Entry(O,From,Dir,150);
                    if(IsPlant(O.Kind)){
                        FPiece Crown=O;
                        Crown.At+=O.Rotation.GetUpVector()*(O.Kind==E::Tree?171.:O.Kind==E::Cactus?65.:43.);
                        T=FMath::Min(T,Entry(Crown,From,Dir,150));
                    }
                    First=T>Own;
                }
                if(First && Own<150) return FAim{From,P.At};
            }
        }
        return FAim{};
    };
    const FVector Fruit(6135,4647,722), Eye=Fruit+FVector(-235,0,48);
    TestFalse(TEXT("A blocked ray ends before the fruit"),MarketFX->Strike(Eye,Eye+FVector(100,0,-21)));
    TestFalse(TEXT("Entry chips are ignored"),MarketFX->Strike(Fruit,Fruit));
    auto* Gun=NewObject<UArenaGearPool>(State);
    // The world origin lies inside a building on this map.
    FActorSpawnParameters Anywhere;
    Anywhere.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Shooter=World->SpawnActor<ASaltRunner>(FVector::ZeroVector,FRotator::ZeroRotator,Anywhere);
    if(!TestNotNull(TEXT("Shooter ready"),Shooter)) return false;
    Gun->PresentPulse(Shooter,Eye,Fruit,FVector::UpVector,false);
    TestEqual(TEXT("A firearm pulse splits one fruit"),G.Spray.Num(),22);
    TestEqual(TEXT("A clean hit leaves the basket intact"),G.Flying.Num(),0);
    const FVector Basket(6135,4647,695);
    TestTrue(TEXT("Direct basket strike"),MarketFX->Strike(Basket-FVector(140,0,0),Basket));
    TestEqual(TEXT("Basket and twelve remaining fruit released"),G.Flying.Num(),13);
    if(G.Flying.IsEmpty()) return false;
    const int Id=G.Flying[0];
    const FQuat Rest=G.Pieces[Id].Rotation;
    for(int K=0;K<14;K++) MarketFX->Simulate(1.f/60);
    TestTrue(TEXT("Basket lifts and tumbles"),G.Pieces[Id].At.Z>Basket.Z+45 && !Rest.Equals(G.Pieces[Id].Rotation,.03));
    const FAim Table=Aim([](E K){return K==E::Table;});
    TestTrue(TEXT("Table strike"),MarketFX->Strike(Table.From,Table.To));
    TestEqual(TEXT("Kettle and six cups spill with table"),G.Flying.Num(),21);
    const FAim Box=Aim([](E K){return K==E::Produce;});
    TestTrue(TEXT("Produce box hit"),MarketFX->Strike(Box.From,Box.To));
    TestEqual(TEXT("Box spills all nineteen pieces"),G.Flying.Num(),41);
    for(int I=0;I<G.Pieces.Num();++I){
        if(!IsFruit(G.Pieces[I].Kind) || G.Pieces[I].Gone) continue;
        const FVector Target=G.Pieces[I].At;
        MarketFX->Strike(Target-FVector(0,0,8),Target);
    }
    TestTrue(TEXT("Repeated hits respect spray limit"),G.Spray.Num()<=MaxSpray);
    for(int K=0;K<260;++K) MarketFX->Simulate(1.f/60);
    TestEqual(TEXT("Debris comes to rest"),G.Flying.Num(),0);
    TestEqual(TEXT("No spray left ticking"),G.ActiveDrops,0);
    ++State->Round;
    MarketFX->Simulate(1.f/60);
    TestTrue(TEXT("New round restocks and clears fragments"),G.Spray.IsEmpty() && G.Pieces[Id].At.Equals(Basket,.01));
    TestTrue(TEXT("Restocked fruit can burst again"),MarketFX->Strike(Eye,Fruit) && G.Spray.Num()==22);
    ++State->Round;
    MarketFX->Simulate(1.f/60);
    const FAim Vessel=Aim([](E K){return K==E::Jug;});
    const FVector Jug=Vessel.To,From=Vessel.From;
    Gun->PresentPulse(Shooter,From,Jug,FVector::UpVector,false);
    TestEqual(TEXT("A jug splits into eighteen ceramic shards"),G.ActiveDrops,18);
    TestTrue(TEXT("No intact pot in flight"),G.Flying.IsEmpty());
    TestFalse(TEXT("A broken vessel cannot break twice"),MarketFX->Strike(From,Jug));
    for(const auto Type:{E::JugFoot,E::JugBody,E::JugLip})
        TestEqual(TEXT("Six fragments per profile"),G.Batches[int(Type)]->GetInstanceCount(),6);
    const FAim Planter=Aim([](E K){return K==E::Cactus;});
    TestTrue(TEXT("Planter breaks"),MarketFX->Strike(Planter.From,Planter.To));
    TestEqual(TEXT("Planter releases ceramic, root ball and soil"),G.ActiveDrops,18+18+1+16);
    if(G.Spray.IsEmpty()) return false;
    const FDrop First=G.Spray[0];
    for(int I=0;I<9;++I) MarketFX->Simulate(1.f/60);
    TestTrue(TEXT("Curved shards rotate and separate"),!G.Spray[0].Rotation.Equals(First.Rotation,.05)
        && FVector::Distance(G.Spray[0].At,First.At)>10);
    for(int I=0;I<440;++I) MarketFX->Simulate(1.f/60);
    TestEqual(TEXT("Shards expire"),G.ActiveDrops,0);
    ++State->Round;
    TestTrue(TEXT("Jug restored for next round"),MarketFX->Strike(From,Jug) && G.ActiveDrops==18);
    return !HasAnyErrors();
}
#endif

