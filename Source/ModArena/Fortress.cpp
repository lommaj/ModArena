#include "Fortress.h"
#include "Maps/BlockPlan.h"
#include "CanalPlay.h"
#include "ArenaLighting.h"
#include "FortressArt.h"
#include "ArenaMode.h"
#include "Skyline.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/FileManager.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GoreLab.h"
#include "TimerManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace Fortress
{
using FObject = TSharedPtr<FJsonObject>;
using FList = TArray<TSharedPtr<FJsonValue>>;

static bool Vec(const FList* V, FVector& Out)
{
    if(!V || V->Num()!=3) return false;
    for(int32 I=0;I<3;++I){
        const auto& N=(*V)[I];
        if(!N || N->Type!=EJson::Number || !N->TryGetNumber(Out[I]) ||
            !FMath::IsFinite(Out[I]) || FMath::Abs(Out[I])>50000) return false;
    }
    return true;
}

static bool Point(const FObject& Obj,const TCHAR* Name,FVector& Out)
{
    const FList* Values=nullptr;
    return Obj->TryGetArrayField(Name,Values) && Vec(Values,Out);
}

static bool Number(const FObject& Obj,const TCHAR* Name,float Min,float Max,float& Out)
{
    double V=0;
    if(!Obj->HasTypedField<EJson::Number>(Name) || !Obj->TryGetNumberField(Name,V) ||
       !FMath::IsFinite(V) || V<Min || V>Max) return false;
    Out=float(V);
    return true;
}

static bool Same(const FObject& Obj,const TCHAR* Name,const FString& Expected)
{
    FString S;
    return Obj->TryGetStringField(Name,S) && S.Equals(Expected,ESearchCase::CaseSensitive);
}

template<class Visitor>
static bool Each(const FObject& Obj,const TCHAR* Name,int32 Min,int32 Max,Visitor Visit)
{
    const FList* Rows=nullptr;
    if(!Obj->TryGetArrayField(Name,Rows) || !Rows || Rows->Num()<Min || Rows->Num()>Max) return false;
    for(const auto& Row:*Rows){
        const FObject* Item=nullptr;
        if(!Row || !Row->TryGetObject(Item) || !Item || !Item->IsValid() || !Visit(*Item)) return false;
    }
    return true;
}

static bool Integer(const FObject& Obj,const TCHAR* Name,int32 Min,int32 Max,int32& Out)
{
    double V=0;
    if(!Obj->HasTypedField<EJson::Number>(Name) || !Obj->TryGetNumberField(Name,V) ||
       !FMath::IsFinite(V) || V<Min || V>Max || !FMath::IsNearlyEqual(V,FMath::RoundToDouble(V))) return false;
    Out=int32(FMath::RoundToDouble(V));
    return true;
}

static bool ValidId(const FObject& Obj,TSet<FString>& Seen,FName& Out)
{
    FString S;
    if(!Obj->HasTypedField<EJson::String>(TEXT("id")) || !Obj->TryGetStringField(TEXT("id"),S) ||
       S.IsEmpty() || S.Len()>64 || !S.TrimStartAndEnd().Equals(S,ESearchCase::CaseSensitive)) return false;
    const FString Key=S.ToLower();
    if(Seen.Contains(Key)) return false;
    Seen.Add(Key);
    Out=FName(*S);
    return true;
}

static bool ReadColor(const FObject& Obj,const TCHAR* Name,FLinearColor& Out)
{
    if(!Obj->HasField(Name)) return true;
    const FList* Values=nullptr;
    if(!Obj->HasTypedField<EJson::Array>(Name) || !Obj->TryGetArrayField(Name,Values) ||
       !Values || (Values->Num()!=3 && Values->Num()!=4)) return false;
    float C[4]={0.f,0.f,0.f,1.f};
    for(int32 I=0;I<Values->Num();++I){
        const auto& N=(*Values)[I];
        double V=0;
        if(!N || N->Type!=EJson::Number || !N->TryGetNumber(V) || !FMath::IsFinite(V) || V<0. || V>1.) return false;
        C[I]=float(V);
    }
    Out=FLinearColor(C[0],C[1],C[2],C[3]);
    return true;
}

template<class Visitor>
static bool EachOptional(const FObject& Obj,const TCHAR* Name,int32 Max,Visitor Visit)
{
    if(!Obj->HasField(Name)) return true;
    if(!Obj->HasTypedField<EJson::Array>(Name)) return false;
    return Each(Obj,Name,0,Max,Visit);
}

static bool Read(const FString& Layout,FFortressMap& Map)
{
    const bool High=Layout==TEXT("Cableworks");
    const bool Canal=Layout==TEXT("2Fort");
    const bool Planned=BlockPlan::Find(Layout)!=nullptr;     // the shape comes from Maps/BlockPlan.cpp, the file only holds the match rules
    const bool Gallery=High || Canal || Planned;
    const FString File=FPaths::ProjectDir()/TEXT("Mods/Fortress")/(Layout+TEXT(".map.json"));
    const int64 Bytes=IFileManager::Get().FileSize(*File);
    FString Text;
    if(Bytes<1 || Bytes>262144 || !FFileHelper::LoadFileToString(Text,*File)) return false;
    const auto Reader=TJsonReaderFactory<>::Create(Text);
    FObject Root;
    int32 Version=0;
    if(!FJsonSerializer::Deserialize(Reader,Root) || !Root ||
        !Integer(Root,TEXT("version"),1,2,Version) || !Same(Root,TEXT("id"),Layout) ||
        !Same(Root,TEXT("units"),TEXT("cm")) ||
        (!Same(Root,TEXT("mode"),TEXT("CTF")) && !Same(Root,TEXT("mode"),TEXT("AD"))) ||
        !Point(Root,TEXT("bounds"),Map.Bounds)) return false;
    Map.Version=Version;
    Map.bAttackDefend=Same(Root,TEXT("mode"),TEXT("AD"));
    if(Root->HasField(TEXT("attackerTeam"))){
        if(!Integer(Root,TEXT("attackerTeam"),0,1,Map.AttackerTeam)) return false;
    }
    const FVector B=Map.Bounds;
    if(B.X<1500 || B.X>10000 || B.Y<1000 || B.Y>10000 || B.Z<800 || B.Z>4000) return false;
    auto Inside=[&](FVector P){
        return FMath::Abs(P.X)<=B.X-34 && FMath::Abs(P.Y)<=B.Y-34 && P.Z>=0 && P.Z<=B.Z-176;
    };
    auto ReadPath=[&](const FObject& Row,const TCHAR* Key,FFortressMap::FPath& Path,int32 Min,int32 Max){
        const FList* Values=nullptr;
        if(!Row->TryGetArrayField(Key,Values) || !Values || Values->Num()<Min || Values->Num()>Max) return false;
        for(const auto& Value:*Values){
            const FList* XYZ=nullptr;
            FVector P;
            if(!Value || !Value->TryGetArray(XYZ) || !Vec(XYZ,P) || !Inside(P)) return false;
            Path.Add(P);
        }
        return true;
    };
    auto Paths=[&](const FObject& Row,const TCHAR* Key,TArray<FFortressMap::FPath>& Target,int32 Min,int32 Max){
        return Each(Row,Key,Min,Max,[&](const FObject& Line){
            return ReadPath(Line,TEXT("points"),Target.AddDefaulted_GetRef(),2,64);
        });
    };
    int32 Side=0;
    if(!Each(Root,TEXT("teams"),2,2,[&](const FObject& Team){
        const int32 I=Side++;
        if(!Same(Team,TEXT("id"),I?TEXT("blue"):TEXT("red")) ||
           !Point(Team,TEXT("flag"),Map.Flags[I]) || !Inside(Map.Flags[I]) ||
           !Point(Team,TEXT("capture"),Map.Captures[I]) || !Inside(Map.Captures[I]) ||
           !Number(Team,TEXT("captureRadius"),68,200,Map.CaptureRadii[I]) ||
           !Number(Team,TEXT("spawnYaw"),-180,180,Map.Yaw[I]) ||
           !ReadPath(Team,TEXT("spawns"),Map.Spawns[I],4,4) ||
           !Paths(Team,TEXT("spawnExits"),Map.Exits[I],4,4) ||
           !Paths(Team,TEXT("returns"),Map.Returns[I],Planned?0:Gallery?2:0,Gallery?2:0)) return false;
        for(int32 J=0;J<4;++J){
            if(!Map.Exits[I][J][0].Equals(Map.Spawns[I][J]) || !Map.Exits[I][J].Last().Equals(Map.Flags[I])) return false;
            Map.Spawns[I][J].Z+=92;
        }
        for(const auto& Path:Map.Returns[I])
            if(!Path[0].Equals(Map.Flags[I]) || !Path.Last().Equals(Map.Captures[I])) return false;
        return Planned || Gallery ? Planned || Map.Captures[I].Z>Map.Flags[I].Z : Map.Captures[I].Equals(Map.Flags[I]);
    })) return false;
    if(!Paths(Root,TEXT("routes"),Map.Routes,High?4:3,8) || !Paths(Root,TEXT("links"),Map.Links,1,24)) return false;
    for(const auto& Path:Map.Routes)
        if(!Path[0].Equals(Map.Flags[0]) || !Path.Last().Equals(Map.Flags[1])) return false;
    auto Block=[&](const FObject& Row){
        auto& Box=Map.Blocks.AddDefaulted_GetRef();
        if(!Point(Row,TEXT("center"),Box.Center) || !Point(Row,TEXT("size"),Box.Size) || Box.Size.GetMin()<=0) return false;
        if(Same(Row,TEXT("material"),TEXT("concrete"))) Box.Kind=0;
        else if(Same(Row,TEXT("material"),TEXT("rust"))) Box.Kind=1;
        else if(Same(Row,TEXT("material"),TEXT("corrugated"))) Box.Kind=5;
        else return false;
        const FVector Extent=Box.Center.GetAbs()+Box.Size*.5;
        return Extent.X<=B.X && Extent.Y<=B.Y && Extent.Z<=B.Z;
    };
    const FObject* Ground=nullptr;
    if(!Planned && (!Root->TryGetObjectField(TEXT("ground"),Ground) || !Ground || !Ground->IsValid() || !Block(*Ground) ||
       !Map.Blocks[0].Center.Equals(FVector(0,0,-45)) || !Map.Blocks[0].Size.Equals(FVector(2*B.X,2*B.Y,90)) ||
       !Each(Root,TEXT("decks"),1,32,Block) || !Each(Root,TEXT("cover"),1,160,Block))) return false;
    if(!Planned && !Each(Root,TEXT("ramps"),2,24,[&](const FObject& Row){
        auto& R=Map.Ramps.AddDefaulted_GetRef();
        return Point(Row,TEXT("start"),R.Start) && Point(Row,TEXT("end"),R.End) &&
               Inside(R.Start) && Inside(R.End) && Number(Row,TEXT("width"),100,900,R.Width) &&
               (Canal || R.Start.Z==0) && R.Start.Y==R.End.Y && R.End.Z>R.Start.Z && R.End.Z-R.Start.Z<=.75*FMath::Abs(R.End.X-R.Start.X);
    })) return false;
    if(!Planned && !Each(Root,TEXT("pads"),High?4:0,High?4:0,[&](const FObject& Row){
        auto& Lift=Map.Pads.AddDefaulted_GetRef();
        return Point(Row,TEXT("start"),Lift.Start) && Point(Row,TEXT("end"),Lift.End) &&
               Inside(Lift.Start) && Inside(Lift.End) && Lift.End.Z>Lift.Start.Z &&
               Number(Row,TEXT("radius"),34,120,Lift.Radius) &&
               Number(Row,TEXT("flightSeconds"),.5f,2,Lift.FlightSeconds) &&
               Same(Row,TEXT("action"),TEXT("interact"));
    })) return false;
    const FList* CPs=nullptr;
    if(Root->TryGetArrayField(TEXT("controlPoints"),CPs) && CPs){
        for(const auto& Row:*CPs){
            const FObject* Item=nullptr;
            if(!Row || !Row->TryGetObject(Item) || !Item || !Item->IsValid()) return false;
            FFortressMap::FControlPoint CP;
            FString LabelStr;
            if(!(*Item)->TryGetStringField(TEXT("label"),LabelStr) || LabelStr.IsEmpty() ||
               !Point(*Item,TEXT("position"),CP.Position) || !Inside(CP.Position)) return false;
            Number(*Item,TEXT("radius"),120,420,CP.Radius);
            CP.Label=FName(*LabelStr);
            Map.ControlPoints.Add(CP);
        }
    }
    // Schema v2 optional arrays. Absent fields remain empty for full v1 compatibility.
    TSet<FString> WaterIds;
    if(!EachOptional(Root,TEXT("waterVolumes"),16,[&](const FObject& Row){
        auto& W=Map.WaterVolumes.AddDefaulted_GetRef();
        if(!ValidId(Row,WaterIds,W.Id) ||
           !Point(Row,TEXT("center"),W.Center) || !Point(Row,TEXT("size"),W.Size) ||
           W.Size.GetMin()<=0 ||
           !Number(Row,TEXT("surfaceZ"),-1000.f,float(B.Z),W.SurfaceZ)) return false;
        const FVector Extent=W.Center.GetAbs()+W.Size*.5;
        if(Extent.X>B.X || Extent.Y>B.Y || W.Center.Z-W.Size.Z*.5<-1000. || W.Center.Z+W.Size.Z*.5>B.Z) return false;
        const bool bAnyDrain=Row->HasField(TEXT("drainMinX")) || Row->HasField(TEXT("drainMaxX")) || Row->HasField(TEXT("drainZ"));
        if(bAnyDrain){
            if(!Number(Row,TEXT("drainMinX"),float(-B.X),float(B.X),W.DrainMinX) ||
               !Number(Row,TEXT("drainMaxX"),float(-B.X),float(B.X),W.DrainMaxX) ||
               !Number(Row,TEXT("drainZ"),-1000.f,W.SurfaceZ,W.DrainZ) ||
               W.DrainMinX>=W.DrainMaxX) return false;
            W.bHasDrain=true;
        }
        return ReadColor(Row,TEXT("color"),W.Color);
    })) return false;
    TSet<FString> GrateIds;
    if(!EachOptional(Root,TEXT("destructibleGrates"),32,[&](const FObject& Row){
        auto& G=Map.Grates.AddDefaulted_GetRef();
        if(!ValidId(Row,GrateIds,G.Id) ||
           !Point(Row,TEXT("center"),G.Center) || !Point(Row,TEXT("size"),G.Size) ||
           G.Size.GetMin()<=0) return false;
        const FVector Extent=G.Center.GetAbs()+G.Size*.5;
        if(Extent.X>B.X || Extent.Y>B.Y || Extent.Z>B.Z) return false;
        if(Row->HasField(TEXT("material"))){
            if(Same(Row,TEXT("material"),TEXT("concrete"))) G.Kind=0;
            else if(Same(Row,TEXT("material"),TEXT("rust"))) G.Kind=1;
            else if(Same(Row,TEXT("material"),TEXT("corrugated"))) G.Kind=5;
            else return false;
        }
        if(Row->HasField(TEXT("requiresDetpack"))){
            if(!Row->HasTypedField<EJson::Boolean>(TEXT("requiresDetpack")) ||
               !Row->TryGetBoolField(TEXT("requiresDetpack"),G.bRequiresDetpack)) return false;
        }
        if(Row->HasField(TEXT("hp"))){
            if(!Number(Row,TEXT("hp"),1.f,10000.f,G.HP)) return false;
        }
        return true;
    })) return false;
    TSet<FString> ElevatorIds;
    if(!EachOptional(Root,TEXT("elevators"),16,[&](const FObject& Row){
        auto& E=Map.Elevators.AddDefaulted_GetRef();
        if(!ValidId(Row,ElevatorIds,E.Id) ||
           !Point(Row,TEXT("center"),E.Center) || !Point(Row,TEXT("size"),E.Size) ||
           E.Size.GetMin()<=0 ||
           !Number(Row,TEXT("bottomZ"),0.f,float(B.Z),E.BottomZ) ||
           !Number(Row,TEXT("topZ"),0.f,float(B.Z),E.TopZ) ||
           E.TopZ<=E.BottomZ) return false;
        const FVector Extent=E.Center.GetAbs()+E.Size*.5;
        if(Extent.X>B.X || Extent.Y>B.Y || E.TopZ+E.Size.Z*.5>B.Z) return false;
        if(Row->HasField(TEXT("period"))){
            if(!Number(Row,TEXT("period"),1.f,60.f,E.Period)) return false;
        }
        return true;
    })) return false;
    TSet<int32> StageIndices;
    if(!EachOptional(Root,TEXT("stages"),16,[&](const FObject& Row){
        auto& St=Map.Stages.AddDefaulted_GetRef();
        if(!Integer(Row,TEXT("index"),0,15,St.Index) || StageIndices.Contains(St.Index)) return false;
        StageIndices.Add(St.Index);
        FString NameStr;
        if(!Row->HasTypedField<EJson::String>(TEXT("name")) || !Row->TryGetStringField(TEXT("name"),NameStr) ||
           NameStr.IsEmpty() || NameStr.Len()>64) return false;
        St.Name=FName(*NameStr);
        if(Row->HasField(TEXT("attackerTeam"))){
            if(!Integer(Row,TEXT("attackerTeam"),0,1,St.AttackerTeam)) return false;
        }
        if(Row->HasField(TEXT("setupSeconds"))){
            if(!Number(Row,TEXT("setupSeconds"),0.f,300.f,St.SetupSeconds)) return false;
        }
        for(const auto& [Field,Value]:{TPair<const TCHAR*,float*>(TEXT("captureSeconds"),&St.CaptureSeconds),
            TPair<const TCHAR*,float*>(TEXT("attackerRespawnSeconds"),&St.AttackerRespawn),
            TPair<const TCHAR*,float*>(TEXT("defenderRespawnSeconds"),&St.DefenderRespawn)})
            if(Row->HasField(Field) && !Number(Row,Field,0.f,60.f,*Value)) return false;
        if(Row->HasField(TEXT("flagPos"))){
            if(!Point(Row,TEXT("flagPos"),St.FlagPos) || !Inside(St.FlagPos)) return false;
            St.bHasFlagPos=true;
        }
        if(Row->HasField(TEXT("capturePos"))){
            if(!Point(Row,TEXT("capturePos"),St.CapturePos) || !Inside(St.CapturePos)) return false;
            St.bHasCapturePos=true;
        }
        if(Row->HasField(TEXT("captureRadius"))){
            if(!Number(Row,TEXT("captureRadius"),68.f,420.f,St.CaptureRadius)) return false;
        }
        if(Row->HasField(TEXT("spawnsTeam0"))){
            if(!Row->HasTypedField<EJson::Array>(TEXT("spawnsTeam0")) || !ReadPath(Row,TEXT("spawnsTeam0"),St.SpawnsTeam0,1,16)) return false;
        }
        if(Row->HasField(TEXT("spawnsTeam1"))){
            if(!Row->HasTypedField<EJson::Array>(TEXT("spawnsTeam1")) || !ReadPath(Row,TEXT("spawnsTeam1"),St.SpawnsTeam1,1,16)) return false;
        }
        if(!EachOptional(Row,TEXT("gates"),16,[&](const FObject& GateRow){
            auto& Gate=St.Gates.AddDefaulted_GetRef();
            if(!Point(GateRow,TEXT("center"),Gate.Center) || !Point(GateRow,TEXT("size"),Gate.Size) ||
               Gate.Size.GetMin()<=0) return false;
            const FVector Extent=Gate.Center.GetAbs()+Gate.Size*.5;
            return Extent.X<=B.X && Extent.Y<=B.Y && Extent.Z<=B.Z;
        })) return false;
        return true;
    })) return false;
    return !Map.bAttackDefend || !Map.ControlPoints.IsEmpty();
}

static int32 Probe(AArenaState* Arena,const FFortressMap& Map)
{
    UWorld* World=Arena->GetWorld();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(FortressCheck),false);
    // A client does not own its peers' controllers. A replicated runner can
    // already be standing on a flag when OnRoomReady creates the room.
    // Keep all arena components, including movable collision slabs, in scope.
    for(TActorIterator<AActor> It(World);It;++It){
        AActor* Actor=*It;
        if(Actor==Arena) continue;
        if(Actor->IsA<APawn>() || Actor->IsA<AImpactRig>() ||
           Actor->HasAnyFlags(RF_Transient) || Cast<APawn>(Actor->GetOwner())){
            Params.AddIgnoredActor(Actor);
        }
    }
    int32 Checks=0,Failed=0;
    auto Test=[&](bool Pass,const TCHAR* Kind,FVector At){
        ++Checks;
        if(Pass) return;
        ++Failed;
        UE_LOG(LogTemp,Error,TEXT("FORTRESS %s %s near %s"),*Arena->Layout,Kind,*At.ToString());
    };
    const auto Body=FCollisionShape::MakeCapsule(34,88);
    auto ProbePaths=[&](const TArray<FFortressMap::FPath>& Paths){
        for(const auto& Path:Paths) for(int32 I=1;I<Path.Num();++I){
            // Extra 12 cm at the center accounts for the capsule on a 35 degree slope.
            const FVector A=Path[I-1]+FVector(0,0,104),B=Path[I]+FVector(0,0,104);
            FHitResult Hit;
            const bool Free=!World->SweepSingleByChannel(Hit,A,B,FQuat::Identity,ECC_Pawn,Body,Params);
            Test(Free,TEXT("obstruction"),Free?B:Hit.Location);
            const int32 N=FMath::CeilToInt((B-A).Size()/80.);
            for(int32 J=0;J<=N;++J){
                const FVector P=FMath::Lerp(A,B,double(J)/N);
                const bool Floor=World->LineTraceSingleByChannel(Hit,P,P-FVector(0,0,110),ECC_Pawn,Params);
                Test(Floor && Hit.Distance>=100 && Hit.ImpactNormal.Z>.75,TEXT("floor"),P);
            }
        }
    };
    ProbePaths(Map.Routes);
    ProbePaths(Map.Links);
    for(int32 I=0;I<2;++I){
        ProbePaths(Map.Exits[I]);
        ProbePaths(Map.Returns[I]);
        for(const FVector& P:Map.Spawns[I]){
            Test(World->LineTraceTestByChannel({0,0,Arena->Layout==TEXT("2Fort")?516.:156.},P+FVector(0,0,64),ECC_Pawn,Params),TEXT("exposed"),P);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FORTRESS check %s total=%d failed=%d"),*Arena->Layout,Checks,Failed);
    return Failed;
}

static void Daylight(AArenaState* Arena,bool High)
{
    auto* Sky=NewObject<USkyAtmosphereComponent>(Arena);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetSkyLuminanceFactor({1.42f,1.5f,1.56f});
    Sky->RegisterComponent();
    auto* Sun=NewObject<UDirectionalLightComponent>(Arena);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(High?FRotator(-32,-47,0):FRotator(-42,61,0));
    Sun->SetAtmosphereSunLight(true);
    Sun->SetDynamicShadowDistanceMovableLight(20500);
    Sun->SetLightSourceAngle(1.35f);
    Sun->SetLightColor(High?FLinearColor(.91f,.95f,1.f):FLinearColor(1.f,.87f,.71f));
    Sun->SetIntensity(High?5.65f:6.4f);
    ArenaLighting::GroundContacts(*Sun);
    Sun->RegisterComponent();
    auto* Fill=NewObject<USkyLightComponent>(Arena);
    Fill->SetMobility(EComponentMobility::Movable);
    const bool bDesertBounce=!High && Arena->Layout!=TEXT("2Fort");
    Fill->SetIntensity(bDesertBounce?2.6f:Arena->Layout==TEXT("2Fort")?1.5f:2.4f);
    if(bDesertBounce){
        Fill->bLowerHemisphereIsBlack=false;
        Fill->SetLowerHemisphereColor(FLinearColor(0.36f,0.28f,0.20f));
    }
    Fill->SetRealTimeCapture(true);
    Fill->RegisterComponent();
    if(bDesertBounce){
        Fill->RecaptureSky();
        auto* Bounce=NewObject<UDirectionalLightComponent>(Arena);
        Bounce->SetMobility(EComponentMobility::Movable);
        Bounce->SetWorldRotation(FRotator(-28.f,High?133.f:-119.f,0.f));
        Bounce->SetCastShadows(false);
        Bounce->SetAtmosphereSunLight(false);
        Bounce->SetLightColor(FLinearColor(.88f,.90f,.96f));
        Bounce->SetIntensity(2.6f);
        Bounce->RegisterComponent();
        auto* SandBounce=NewObject<UDirectionalLightComponent>(Arena);
        SandBounce->SetMobility(EComponentMobility::Movable);
        SandBounce->SetWorldRotation(FRotator(-35.f,High?-137.f:151.f,0.f));
        SandBounce->SetCastShadows(false);
        SandBounce->SetAtmosphereSunLight(false);
        SandBounce->SetLightColor(FLinearColor(.98f,.88f,.74f));
        SandBounce->SetIntensity(1.1f);
        SandBounce->RegisterComponent();
    }
    auto* Haze=NewObject<UExponentialHeightFogComponent>(Arena);
    Haze->SetMobility(EComponentMobility::Movable);
    Haze->SetFogDensity(High?.025f:.017f);
    Haze->SetStartDistance(1600);
    Haze->SetFogMaxOpacity(.54f);
    Haze->RegisterComponent();
}

static void Markers(AArenaState* Arena,const FFortressMap& Map)
{
    const FLinearColor Steel(.044f,.063f,.075f),White(.94f,.94f,.85f),Gold(1,.47f,.04f);
    auto Detail=[&](FVector P,FVector S,FLinearColor C,float Glow=0){
        return Arena->Panel(P,S,C,Glow,false);
    };
    auto Ring=[&](FVector Center,double R,FLinearColor C){
        for(int32 K=0;K<16;++K){
            const double A=2.*PI*K/16.;
            const FVector D(FMath::Cos(A),FMath::Sin(A),0);
            Detail(Center+D*R+FVector(0,0,2),{10,R*.36,2},C,2)->SetWorldRotation(D.Rotation());
        }
    };
    auto Label=[&](FVector P,double Angle,const TCHAR* Words,double Height){
        auto* T=NewObject<UTextRenderComponent>(Arena);
        T->SetWorldLocationAndRotation(P,FRotator(0,Angle,0));
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetVerticalAlignment(EVRTA_TextCenter);
        T->SetWorldSize(float(Height));
        T->SetText(FText::FromString(Words));
        T->SetCastShadow(false);
        T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        T->RegisterComponent();
    };
    auto Lamp=[&](FVector P,FLinearColor C,float Power){
        auto* L=NewObject<UPointLightComponent>(Arena);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(P);
        L->SetLightColor(C);
        L->SetIntensity(Power);
        L->SetSourceRadius(32);
        L->SetAttenuationRadius(720);
        L->SetCastShadows(false);
        L->RegisterComponent();
    };
    const FVector B=Map.Bounds;
    const bool High=!Map.Pads.IsEmpty();
    for(int32 I=0;I<2;++I){
        const double S=I?1.:-1.;
        const FLinearColor Team=I?FLinearColor(.028f,.37f,.94f):FLinearColor(.94f,.065f,.025f);
        const FVector Home=Map.Flags[I];
        const FVector Back(S*(B.X-12),0,0);
        const FVector Face(-S,0,0);
        // Distinct team colors and letters keep the ends readable in grayscale.
        Detail(Back+FVector(0,0,516),{24,1170,244},Team,.24f);
        Detail(Back+Face*18+FVector(0,0,515),{18,1118,199},Steel);
        Label(Back+Face*33+FVector(0,0,515),Map.Yaw[I],I?TEXT("B   /   BLUE"):TEXT("A   /   RED"),143);
        for(double H:{374.,657.}) Detail(Back+FVector(0,0,H),{32,1300,11},Team,2.4f);
        for(double Side:{-1.,1.}){
            for(double H:{94.,338.})
                Detail({S*B.X*.5,Side*(B.Y-6),H},{B.X-10,10,10},Team,.65f);
            for(int32 J=0;J<4;++J){
                const FVector Pillar(S*(.125+.25*J)*B.X,Side*(B.Y+12),360);
                Detail(Pillar,{60,64,720},Steel);
                Detail(Pillar+FVector(0,-Side*34,112),{16,8,202},Team,1.25f);
            }
            const FVector Beacon=Back+FVector(0,Side*702,394);
            Detail(Beacon,{34,43,489},Steel);
            Detail(Beacon+Face*22,{16,17,449},White,3);
        }
        Ring(Map.Captures[I],Map.CaptureRadii[I],Team);
        if(High) Ring(Home,80,White);
        Detail(Home+FVector(0,0,.65),{105,105,1.2},Team,.6f);
        Lamp(Home+FVector(0,0,287),FLinearColor(1,.78f,.54f),2400);
        // Four-corner landing markers on the upper gallery.
        if(High) for(double D:{-1.,1.}) for(double E:{-1.,1.})
            Detail(Map.Captures[I]+FVector(D*153,E*153,2),{34,34,2},White,1.4f);
    }
    for(const auto& Pad:Map.Pads){
        Skyline::LaunchPad(*Arena,Pad.Start,Pad.End,Pad.Radius,Gold);
    }
    for(const auto& R:Map.Ramps){
        const FVector Span=R.End-R.Start;
        const FRotator Tilt=Span.Rotation();
        for(double Y:{-1.,1.})
            Detail((R.Start+R.End)*.5+FVector(0,Y*(R.Width*.5-9),1.5),{Span.Size(),12,1.5},Gold,.32f)->SetWorldRotation(Tilt);
    }
    if(Arena->Layout!=TEXT("Well") && Arena->Layout!=TEXT("Badlands") && Arena->Layout!=TEXT("Dustbowl")){
        const double Height=High?380.:Arena->Layout==TEXT("2Fort")?302.:312.;
        for(double X:{-490.,490.}){
            Detail({X,0,Height-6},{32,235,12},Steel);
            Detail({X,0,Height-13},{17,214,4},White,4);
            Lamp({X,0,Height-29},White,1850);
        }
    }
    // Keep all scenery beyond the enclosing collision walls.
    FRandomStream Site(High?7817:419);
    for(double S:{-1.,1.}) for(int32 J=-4;J<=4;++J){
        const double X=J*B.X*.27;
        const double H=Site.FRandRange(750,1840);
        if(!High){
            Arena->Boulder({X,S*(B.Y+1260),H*.22},{2140,1500,H*1.5},
                FRotator(-12,J*12.,7*S),{1.14f,1.09f,.95f});
        }else{
            Arena->Surface({X,S*(B.Y+840),H*.5},{B.X*.25,1150,H},{.45f,.55f,.6f},5,false);
            Arena->Surface({X,S*(B.Y+840),H},{B.X*.25+42,1180,44},White,1,false);
            for(int32 W=-2;W<=2;++W)
                Detail({X+W*121,S*(B.Y+262),H-139},{99,11,103},W==J%3?Gold:Steel,W==J%3?1.4f:0);
        }
    }
}
} // namespace Fortress

bool FFortressMap::IsFortressLayout(const FString& Layout)
{
    // Sunlock cannot be picked or hosted any more. Its data stays readable so
    // this game can still join an older server that is running it.
    return Layout==TEXT("Sunlock") || Layout==TEXT("Cableworks") ||
           Layout==TEXT("2Fort") || Layout==TEXT("Well") ||
           Layout==TEXT("Badlands") || Layout==TEXT("Dustbowl");
}

bool FFortressMap::Load(const FString& Layout,FFortressMap& Out)
{
    if(!IsFortressLayout(Layout)) return false;
    FFortressMap Data;
    if(!Fortress::Read(Layout,Data)){
        UE_LOG(LogTemp,Error,TEXT("FORTRESS rejected %s map data"),*Layout);
        return false;
    }
    Out=MoveTemp(Data);
    return true;
}

bool AArenaState::BuildFortress()
{
    FFortressMap Data;
    if(!FFortressMap::Load(Layout,Data)) return false;
    if(Layout==TEXT("2Fort")) HealthItemPos=FVector(0,DominationGame()?186:0,360);
    Spawn=Data.Spawns[0][0];
    const FVector B=Data.Bounds;
    const bool High=!Data.Pads.IsEmpty();
    const FLinearColor Stone(1.28f,1.28f,1.24f),Iron(.59f,.66f,.69f);
    for(const auto& Box:Data.Blocks){
        const FLinearColor Paint=Box.Kind==5?(Box.Center.X>0?FLinearColor(.2f,.51f,.81f):FLinearColor(.92f,.25f,.13f)):Stone;
        Surface(Box.Center,Box.Size,Paint,Box.Kind);
    }
    for(const auto& Grate:Data.Grates){
        const FLinearColor Paint=Grate.Kind==5?(Grate.Center.X>0?FLinearColor(.2f,.51f,.81f):FLinearColor(.92f,.25f,.13f)):
            Grate.Kind==1?Iron:Stone;
        if(auto* Comp=Surface(Grate.Center,Grate.Size,Paint,Grate.Kind,true)){
            Comp->ComponentTags.Add(TEXT("FortressGrate"));
            Comp->ComponentTags.Add(Grate.Id);
        }
    }
    UFortressMotion* Motion=nullptr;
    auto EnsureMotion=[&]()->UFortressMotion*{
        if(!Motion){
            Motion=NewObject<UFortressMotion>(this);
            Motion->RegisterComponent();
        }
        return Motion;
    };
    for(const auto& Elev:Data.Elevators){
        if(auto* Comp=Surface(Elev.Center,Elev.Size,Iron,1,true)){
            Comp->ComponentTags.Add(TEXT("FortressElevator"));
            Comp->ComponentTags.Add(Elev.Id);
            EnsureMotion()->AddElevator(Elev,Comp);
        }
    }
    if(!Data.Stages.IsEmpty()){
        auto* StageMotion=EnsureMotion();
        StageMotion->ConfigureStages(Data.Stages);
        const FLinearColor GatePaint(.76f,.56f,.24f);
        for(const auto& St:Data.Stages){
            const FName StageTag(*FString::Printf(TEXT("FortressStageGate_%d"),St.Index));
            for(const auto& Gate:St.Gates){
#if WITH_EDITOR
                static const bool bOpen=FParse::Param(FCommandLine::Get(),TEXT("OpenGates"));     // shape tests walk through
                if(bOpen) break;
#endif
                if(auto* Comp=Surface(Gate.Center,Gate.Size,GatePaint,1,true)){
                    Comp->ComponentTags.Add(TEXT("FortressStageGate"));
                    Comp->ComponentTags.Add(StageTag);
                    StageMotion->AddStageGate(St.Index,Gate,Comp);
                }
            }
        }
        StageMotion->ActivateStage(0);
    }
    if(!Data.WaterVolumes.IsEmpty()) Canal::SetActiveVolumes(Data.WaterVolumes);
    else Canal::ClearActiveVolumes();
    for(const auto& R:Data.Ramps){
        // Specify the walkable face exactly. Sink its thickness along the local
        // normal and fill the wedge so runners cannot duck behind the slope.
        const FVector Span=R.End-R.Start;
        const FRotator Tilt=Span.Rotation();
        const FVector Normal=Tilt.RotateVector(FVector::UpVector);
        auto* Slope=Surface((R.Start+R.End)*.5-Normal*21,{Span.Size(),R.Width,42},Stone,0);
        Slope->SetWorldRotation(Tilt);
        // Footsteps read the floor's material name. The pool steps are under water,
        // so wading there splashes. The solid's own name stays as peers expect it.
        if(Layout==TEXT("2Fort") && GetNetMode()!=NM_DedicatedServer && Surfaces.IsValidIndex(0) && Surfaces[0] &&
           R.Start.Z<=0 && Canal::Surface((R.Start+R.End)*.5)>0){
            const FName Wet=MakeUniqueObjectName(this,UMaterialInstanceDynamic::StaticClass(),TEXT("WetPoolSteps"));
            if(auto* Paint=UMaterialInstanceDynamic::Create(Surfaces[0],this,Wet)){
                if(auto* Was=Slope->GetMaterial(0)) Paint->K2_CopyMaterialInstanceParameters(Was,true);
                Slope->SetMaterial(0,Paint);
            }
        }
        // The upper approaches cross the sewer and cannot be filled to the bed.
        if(R.Start.Z>0) continue;
        constexpr int32 N=16;
        for(int32 J=1;J<N;++J){
            const double Height=R.End.Z*J/N-18;
            if(Height<2) continue;
            const FVector P=R.Start+Span*((J+.5)/N);
            Surface({P.X,P.Y,Height*.5},{FMath::Abs(Span.X)/N,R.Width-.5,Height},Iron,0);
        }
    }
    if(const auto* Plan=BlockPlan::Find(Layout)){
        BlockPlan::Build(*this,*Plan);
        const FLinearColor Team[2]={{.94f,.065f,.025f},{.028f,.37f,.94f}};
        if(GetNetMode()!=NM_DedicatedServer){
            for(int32 I=0;I<2;++I) for(const FVector& At:{Data.Flags[I],Data.Captures[I]})
                for(int32 K=0;K<16;++K){
                    const FVector D(FMath::Cos(PI*K/8.),FMath::Sin(PI*K/8.),0);
                    if(auto* Mark=Panel(At+D*Data.CaptureRadii[I]+FVector(0,0,2),{10,50,2},Team[I],2,false)) Mark->SetWorldRotation(D.Rotation());
                }
            for(const auto& CP:Data.ControlPoints) for(int32 K=0;K<24;++K){
                const FVector D(FMath::Cos(PI*K/12.),FMath::Sin(PI*K/12.),0);
                if(auto* Mark=Panel(CP.Position+D*CP.Radius+FVector(0,0,2),{14,56,2},FLinearColor(1,.62f,.08f),2,false)) Mark->SetWorldRotation(D.Rotation());
            }
            Fortress::Daylight(this,High);
        }
        BuildHealthItem();
        return true;
    }
    for(double Side:{-1.,1.}){
        Surface({Side*(B.X+50),0,395},{100,2*B.Y,790},Stone,0);
        Surface({0,Side*(B.Y+50),295},{2*B.X+200,100,590},Stone,0);
        // Continue collision above the wall without hiding the skyline.
        auto* End=Panel({Side*(B.X+50),0,(B.Z+790)*.5},{100,2*B.Y,B.Z-790},Iron);
        auto* Edge=Panel({0,Side*(B.Y+50),(B.Z+590)*.5},{2*B.X+200,100,B.Z-590},Iron);
        for(auto* Part:{End,Edge}){
            Part->SetHiddenInGame(true);
            Part->SetCastShadow(false);
        }
    }
    auto* Limit=Panel({0,0,B.Z+30},{2*B.X+200,2*B.Y+200,60},Iron);
    Limit->SetHiddenInGame(true);
    Limit->SetCastShadow(false);
    if(GetNetMode()!=NM_DedicatedServer){
        Fortress::Daylight(this,High);
        if((Layout==TEXT("2Fort") || !Data.WaterVolumes.IsEmpty()) && !GUsingNullRHI){
            auto* Canal=NewObject<UCanalEffects>(this);
            Canal->RegisterComponent();
        }
        if(Layout!=TEXT("2Fort") || !Skyline::CladArena(*this)){
            Fortress::Markers(this,Data);
            if(Layout!=TEXT("2Fort")) FortressArt::Dress(*this,Data);
        }
    }
    BuildHealthItem();
    UE_LOG(LogTemp,Display,TEXT("FORTRESS geometry %s routes=%d ramps=%d lifts=%d starts=8"),
        *Layout,Data.Routes.Num(),Data.Ramps.Num(),Data.Pads.Num());
    if(Layout==TEXT("2Fort") && FParse::Param(FCommandLine::Get(),TEXT("CanalCheck"))){
        if(Fortress::Probe(this,Data)>0) Tags.Add(TEXT("CanalPathFailed"));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FortressCheck"))){
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
            [this,Data=MoveTemp(Data)](){ Fortress::Probe(this,Data); }));
    }
    return true;
}

UFortressMotion::UFortressMotion()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=true;
}

void UFortressMotion::AddElevator(const FFortressElevator& Spec, UStaticMeshComponent* Comp)
{
    if(!Comp) return;
    FElevatorEntry Entry;
    Entry.Id=Spec.Id;
    Entry.Mesh=Comp;
    Entry.BaseXY=FVector(Spec.Center.X,Spec.Center.Y,0.);
    Entry.BottomZ=Spec.BottomZ;
    Entry.TopZ=Spec.TopZ;
    Entry.HalfHeight=Spec.Size.Z*0.5f;
    Entry.Period=FMath::Max(1.f,Spec.Period);
    const float StartZ=Entry.BottomZ+Entry.HalfHeight;
    Comp->SetWorldLocation(FVector(Entry.BaseXY.X,Entry.BaseXY.Y,StartZ),false,nullptr,ETeleportType::None);
    Elevators.Add(MoveTemp(Entry));
}

void UFortressMotion::AddStageGate(int32 StageIndex, const FFortressGate& Spec, UStaticMeshComponent* Comp)
{
    if(!Comp) return;
    FStageGateEntry Entry;
    Entry.StageIndex=StageIndex;
    Entry.Mesh=Comp;
    Entry.ClosedCenter=Spec.Center;
    Entry.LiftHeight=Spec.Size.Z+12.f;
    Entry.OpenAlpha=0.f;
    StageGates.Add(MoveTemp(Entry));
}

void UFortressMotion::ConfigureStages(const TArray<FFortressStage>& Stages)
{
    bHasStages=!Stages.IsEmpty();
    StageSetupDurations.Reset();
    for(const auto& St:Stages){
        StageSetupDurations.Add(St.Index,FMath::Max(0.f,St.SetupSeconds));
    }
}

void UFortressMotion::ActivateStage(int32 StageIndex)
{
    ActiveStage=StageIndex;
    if(const float* Dur=StageSetupDurations.Find(StageIndex)) SetupRemaining=FMath::Max(0.f,*Dur);
    else SetupRemaining=30.f;
    for(auto& G:StageGates){
        const bool bAlreadyOpen=G.StageIndex<ActiveStage;
        G.OpenAlpha=bAlreadyOpen?1.f:0.f;
        if(auto* Comp=G.Mesh.Get()){
            const FVector Pos=G.ClosedCenter+FVector(0.f,0.f,G.LiftHeight*G.OpenAlpha);
            Comp->SetWorldLocation(Pos,false,nullptr,ETeleportType::None);
            Comp->SetCollisionEnabled(bAlreadyOpen?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
        }
    }
}

void UFortressMotion::SetSetupRemaining(float Seconds)
{
    SetupRemaining=FMath::Max(0.f,Seconds);
}

float UFortressMotion::GetGateOpenAlpha(int32 StageIndex) const
{
    for(const auto& G:StageGates){
        if(G.StageIndex==StageIndex) return G.OpenAlpha;
    }
    return 0.f;
}

void UFortressMotion::StepMotion(float Dt)
{
    if(Dt<=0.f) return;
    ElapsedTime+=Dt;
    for(const auto& E:Elevators){
        auto* Comp=E.Mesh.Get();
        if(!Comp) continue;
        const float Phase=ElapsedTime/E.Period;
        const float Alpha=0.5f*(1.f-FMath::Cos(UE_TWO_PI*Phase));
        const float MinZ=E.BottomZ+E.HalfHeight;
        const float MaxZ=FMath::Max(MinZ,E.TopZ-E.HalfHeight);
        const float Z=FMath::Lerp(MinZ,MaxZ,Alpha);
        Comp->SetWorldLocation(FVector(E.BaseXY.X,E.BaseXY.Y,Z),false,nullptr,ETeleportType::None);
    }
    if(bHasStages){
        if(SetupRemaining>0.f) SetupRemaining=FMath::Max(0.f,SetupRemaining-Dt);
        for(auto& G:StageGates){
            const float Target=(G.StageIndex<ActiveStage || (G.StageIndex==ActiveStage && SetupRemaining<=0.f))?1.f:0.f;
            G.OpenAlpha=FMath::FInterpConstantTo(G.OpenAlpha,Target,Dt,1.f/1.5f);
            if(auto* Comp=G.Mesh.Get()){
                const FVector Pos=G.ClosedCenter+FVector(0.f,0.f,G.LiftHeight*G.OpenAlpha);
                Comp->SetWorldLocation(Pos,false,nullptr,ETeleportType::None);
                const bool bClear=G.OpenAlpha>=0.99f;
                Comp->SetCollisionEnabled(bClear?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
            }
        }
    }
}

void UFortressMotion::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,TickType,Fn);
    StepMotion(Dt);
}
