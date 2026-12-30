#include "Fortress.h"
#include "ArenaMode.h"
#include "Skyline.h"
#include "AI/ArenaNavSystem.h"
#include "Mods/ArenaCustomMap.h"
#include "ArenaLimits.h"
#include "ArenaTeamBots.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
#include "ArenaInstance.h"
#include "NiagaraSystem.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
#include "RHI.h"
#include "RenderUtils.h"
#include "GoreLab.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "ArenaLighting.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AArenaMode::AArenaMode()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    DefaultPawnClass=nullptr;
    PlayerControllerClass=AArenaPlayerController::StaticClass();
    GameStateClass=AArenaState::StaticClass();
    HUDClass=AArenaHUD::StaticClass();
    PlayerStateClass=AArenaPlayer::StaticClass();
    RigClass=AImpactRig::StaticClass();
    RunnerClass=AArenaRunner::StaticClass();
    Strafe=ConstructorHelpers::FObjectFinder<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Right")).Object;
}

AArenaState::AArenaState()
{
    Snapshot.Owner=this;
    OrbPositions.Owner=this;
    CreateDefaultSubobject<UArenaGearPool>(TEXT("GearPool"));
    SetNetUpdateFrequency(30.f);
    LoadEnvironment();
    Block=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/Foundry/SM_Panel")).Object;
    Alloy=ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Foundry/M_Alloy")).Object;
    Sphere=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere")).Object;
}

UMaterialInstanceDynamic* AArenaState::SharedMaterial(UMaterialInterface* Base,FLinearColor Tint,float Glow,float Rough,float Wetness)
{
    if(!Base) return nullptr;
    uint64 Key=PointerHash(Base);
    auto Mix=[&](uint32 V){ Key=HashCombineFast(Key,V); };
    Mix(uint32(FMath::RoundToInt(Tint.R*1000.f)));
    Mix(uint32(FMath::RoundToInt(Tint.G*1000.f)));
    Mix(uint32(FMath::RoundToInt(Tint.B*1000.f)));
    Mix(uint32(FMath::RoundToInt(Glow*100.f)));
    Mix(uint32(FMath::RoundToInt(Rough*100.f)));
    Mix(uint32(FMath::RoundToInt(Wetness*100.f)));
    if(auto* Existing=MapMaterials.Find(Key); Existing && IsValid(Existing->Get())) return Existing->Get();
    auto* Mat=UMaterialInstanceDynamic::Create(Base,this);
    Mat->SetVectorParameterValue(TEXT("Tint"),Tint);
    if(Glow>=0.f && Base==Alloy) Mat->SetScalarParameterValue(TEXT("Glow"),Glow);
    if(Rough>=0.f && Base==Alloy) Mat->SetScalarParameterValue(TEXT("Rough"),Rough);
    if(Wetness>=0.f) Mat->SetScalarParameterValue(TEXT("Wetness"),Wetness);
    MapMaterials.Add(Key,Mat);
    return Mat;
}

void AArenaState::BatchStatic(FVector At,FVector Size,FLinearColor Tint,float Glow,FRotator Rot,UStaticMesh* CustomMesh,int32 SurfaceKind)
{
    UStaticMesh* MeshAsset=CustomMesh?CustomMesh:Block.Get();
    if(!MeshAsset) return;
    UMaterialInterface* Base=(SurfaceKind>=0 && Surfaces.IsValidIndex(SurfaceKind) && Surfaces[SurfaceKind])?Surfaces[SurfaceKind].Get():Alloy.Get();
    const float Rough=(Base==Alloy)?(Size.Z<30?.32f:.57f):-1.f;
    const float Wet=(SurfaceKind==4)?1.f:-1.f;
    auto* Mat=SharedMaterial(Base,Tint,Base==Alloy?Glow:-1.f,Rough,Wet);
    const uint64 BatchKey=HashCombineFast(PointerHash(MeshAsset),PointerHash(Mat));
    UInstancedStaticMeshComponent* Batch=nullptr;
    if(auto* Found=MapBatches.Find(BatchKey); Found && IsValid(Found->Get())){
        Batch=Found->Get();
    }else{
        Batch=NewObject<UInstancedStaticMeshComponent>(this);
        Batch->SetMobility(EComponentMobility::Static);
        Batch->SetStaticMesh(MeshAsset);
        if(Mat) Batch->SetMaterial(0,Mat);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetGenerateOverlapEvents(false);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCastShadow(false);
        Batch->RegisterComponent();
        MapBatches.Add(BatchKey,Batch);
    }
    Batch->AddInstance(FTransform(Rot,At,Size/100.),true);
}

UStaticMeshComponent* AArenaState::Panel(FVector At,FVector Size,FLinearColor Tint,float Glow,bool Solid)
{
    FName Key=Solid?FName(*FString::Printf(TEXT("Panel_%d"),SolidPanelID++)):NAME_None;
    auto* C=NewObject<UStaticMeshComponent>(this,Key);
    // Keep individual returned panels Movable so callers can call SetWorldRotation (ramps, pipes, trim).
    // Batched static decoration uses BatchStatic() with EComponentMobility::Static and upfront FTransform.
    C->SetMobility(EComponentMobility::Movable);
    C->SetStaticMesh(Block);
    C->SetWorldLocation(At);
    C->SetWorldScale3D(Size/100.);
    C->SetCollisionProfileName(Solid?TEXT("BlockAllDynamic"):TEXT("NoCollision"));
    C->SetCastShadow(Solid);
    if(Solid) C->SetNetAddressable();
    UMaterialInstanceDynamic* Mat=bBuildingMap?
        SharedMaterial(Alloy,Tint,Glow,Size.Z<30?.32f:.57f):
        UMaterialInstanceDynamic::Create(Alloy,this);
    if(!bBuildingMap){
        Mat->SetVectorParameterValue(TEXT("Tint"),Tint);
        Mat->SetScalarParameterValue(TEXT("Glow"),Glow);
        Mat->SetScalarParameterValue(TEXT("Rough"),Size.Z<30?.32f:.57f);
    }
    C->SetMaterial(0,Mat);
    C->RegisterComponent();
    return C;
}

void AArenaMode::BeginPlay()
{
    Super::BeginPlay();
    SetActorHiddenInGame(false);
    Match=GetGameState<AArenaState>();
    FString Profile=UGameplayStatics::ParseOption(OptionsString,TEXT("Profile"));
    if(Profile.IsEmpty() && !FParse::Value(FCommandLine::Get(),TEXT("ArenaMod="),Profile)) Profile=TEXT("Foundry");
    bCommunityRequested=Profile.StartsWith(TEXT("Community_"));
    const bool Loaded=Match->Rules.Load(Profile,&ActiveCommunityPin,&ActiveCommunityPlan);
    const TCHAR* Cmd=FCommandLine::Get();
    if(GetNetMode()==NM_DedicatedServer && FArenaCommunityPlan::HostRequested(Cmd)){
        if(!Loaded || !bCommunityRequested || !ActiveCommunityPlan.MatchesHost(Cmd)){
            ActiveCommunityPin.Reset();
            bCommunityRequested=true;
            UE_LOG(LogTemp,Error,TEXT("HOST_PROFILE refused. Select a reviewed community version and restart."));
            FPlatformMisc::RequestExitWithStatus(false,3);
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("HOST_PROFILE verified packages=%d"),ActiveCommunityPlan.Packages.Num());
    }
    if(!Loaded){
        Match->Notice=TEXT("Profile unavailable. Using Foundry rules.");
        Match->Rules.Load(TEXT("Foundry"));
    }
    FString Layout=UGameplayStatics::ParseOption(OptionsString,TEXT("Arena"));
    // Sunlock and Cableworks are retired. An old shortcut, server setting or rotation gets 2Fort.
    if(Layout==TEXT("Sunlock") || Layout==TEXT("Cableworks")){
        UE_LOG(LogTemp,Display,TEXT("ARENA %s is retired. Using 2Fort."),*Layout);
        Layout=TEXT("2Fort");
    }
    const bool bClassicArena=Layout==TEXT("LongestYard") || Layout==TEXT("CampingGrounds") || Layout==TEXT("SpaceCTF") ||
        Layout==TEXT("Deck16") || Layout==TEXT("FacingWorlds") || Layout==TEXT("Morpheus");
    const bool bSaltMap=GetClass()->GetName()=="SaltRunMode" &&
        (Layout=="Saltworks" || Layout==TEXT("DustII") || Layout==TEXT("Inferno") || Layout==TEXT("Nuke") || Layout==TEXT("Office"));
    if(Layout==TEXT("PumpHouse") || Layout==TEXT("Spillway") || FFortressMap::IsFortressLayout(Layout) || Layout==TEXT("Orbital") ||
       bClassicArena || Layout.StartsWith(TEXT("Custom_")) || bSaltMap) Match->Layout=Layout;
    else if(!Layout.IsEmpty() && Layout!=TEXT("Foundry") && !(Layout=="Conduit" && Match->Rules.Title=="SURGE")){
        UE_LOG(LogTemp,Warning,TEXT("Unknown arena %s. Using Foundry."),*Layout);
        Match->Notice=TEXT("Unknown arena. Loading Foundry.");
        Match->Layout=TEXT("Foundry");
    }
    CourseTest=FParse::Param(FCommandLine::Get(),TEXT("CourseTest"));
    PhotoTest=FParse::Param(FCommandLine::Get(),TEXT("Survey"));
    Match->FreeRun=CourseTest || PhotoTest || UGameplayStatics::ParseOption(OptionsString,TEXT("Practice"))==TEXT("1");
    Automated=FParse::Param(FCommandLine::Get(),TEXT("ArenaTest"));
    bSwitchTest=FParse::Param(FCommandLine::Get(),TEXT("SwitchTest"));
    bDMReview=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("ReviewDeathmatch"));
#if WITH_EDITOR
    bCueReview=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CueReview"));
#endif
    bFxTest=FParse::Param(FCommandLine::Get(),TEXT("FxPresetTest"));
    bBotMatch=FParse::Param(FCommandLine::Get(),TEXT("BotMatch"));
    bMenuTest=FParse::Param(FCommandLine::Get(),TEXT("MenuTest"));
    if(GetNetMode()==NM_DedicatedServer){
        int32 ArenaPort=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("port="),ArenaPort) && ArenaPort>0 && ArenaPort<65536){
            StopMarker=FPaths::ProjectSavedDir()/FString::Printf(TEXT("StopHost-%d.flag"),ArenaPort);
        }
        FParse::Value(FCommandLine::Get(),TEXT("ArenaRoundSeconds="),HostLimit);
    }
    bBotTest=FParse::Param(FCommandLine::Get(),TEXT("BotTest"));
    const FString Difficulty=UGameplayStatics::ParseOption(OptionsString,TEXT("Difficulty"));
    bHard=Difficulty=="Hard";
    if(GetNetMode()==NM_Standalone){
        if(auto* Instance=GetGameInstance<UArenaInstance>()){
            Instance->CheckedCommunity.Reset();
            if(!Difficulty.IsEmpty()) Instance->HardPractice=bHard;
            else bHard=Instance->HardPractice;
        }
    }
    FParse::Value(FCommandLine::Get(),TEXT("BotSeed="),Seed);
    Decisions.Initialize(Seed);
    bStress=FParse::Param(FCommandLine::Get(),TEXT("SessionStress"));
    bNetProof=FParse::Param(FCommandLine::Get(),TEXT("NetProof"));
    Match->Warmup=Match->FreeRun || Automated || bNetProof || bBotTest?0:2.f;
    Match->SetActorHiddenInGame(false);
    Match->Rules.Switches=DefaultSwitches();
    FString Bits=UGameplayStatics::ParseOption(OptionsString,TEXT("Switches"));
    if(Bits.IsEmpty()) FParse::Value(FCommandLine::Get(),TEXT("ArenaSwitches="),Bits);
    if(!Bits.IsEmpty()){
        int32 Mask=0;
        if(Bits.Len()<=2 && LexTryParseString(Mask,*Bits) && Mask>=0 && Mask<=31 && Bits==FString::FromInt(Mask))
            Match->Rules.Switches=Mask;
        else Match->Notice=TEXT("Invalid gameplay switches. Defaults restored.");
    }
    const FString Front=UGameplayStatics::ParseOption(OptionsString,TEXT("Front"));
    Match->bHumansOnly=(GetNetMode()==NM_DedicatedServer || GetNetMode()==NM_ListenServer) &&
        FParse::Param(FCommandLine::Get(),TEXT("HumansOnly"));
    if((GetNetMode()==NM_ListenServer || GetNetMode()==NM_DedicatedServer) && Front=="Room")
        Match->BotSlots=FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("BotSlots"),GetNetMode()==NM_ListenServer?4:0),0,4);
    if(Match->bHumansOnly) Match->BotSlots=0;
    const bool Setup=Front=="Setup" && GetNetMode()==NM_Standalone;
    Match->bLobbyOpen=Setup || (Front=="Room" && (GetNetMode()==NM_ListenServer || GetNetMode()==NM_DedicatedServer));
    Match->bFromLobby=Match->bLobbyOpen || Front=="Match" || GetClass()->GetName()=="CircuitMode";
    if(Setup) Match->FreeRun=true;
    ConfigureMatch();
    if(ArenaTeams::SoloDeathmatch(*this)){
        bool Invalid=false;
        Match->BotSlots=ArenaLimits::Read(OptionsString,TEXT("BotSlots"),ArenaTeams::MaxBots,ArenaTeams::MaxBots,Invalid);
        if(Invalid) Match->Notice=TEXT("Invalid rival count. Using four bots.");
    }
    Match->bRunnerDeathmatch=ArenaTeams::HostedDeathmatch(*this);
    if(Match->bRunnerDeathmatch || ArenaTeams::Hosted(*this)){
        bool Invalid=false;
        const int32 DefaultSlots=Match->bRunnerDeathmatch?ArenaTeams::MaxBots:0;
        Match->BotSlots=ArenaLimits::Read(OptionsString,TEXT("BotSlots"),DefaultSlots,ArenaTeams::MaxBots,Invalid);
        if(FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots"))) Match->BotSlots=0;
        if(Invalid){
            Match->BotSlots=0;
            Match->Notice=TEXT("Invalid bot count. No bots reserved.");
        }
        // GameSession rechecks capacity at Login, even if two clients passed
        // PreLogin before either of their controllers had been created.
        int32 HumanLimit=ArenaTeams::HumanSlots(Match->BotSlots);
        int32 ExplicitLimit=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("ArenaMaxPlayers="),ExplicitLimit) && ExplicitLimit>0)
            HumanLimit=FMath::Min(HumanLimit,ExplicitLimit);
        if(GameSession){
            if(GameSession->MaxPlayers>0) HumanLimit=FMath::Min(HumanLimit,GameSession->MaxPlayers);
            GameSession->MaxPlayers=HumanLimit;
        }
        UE_LOG(LogTemp,Display,TEXT("ROOM %s capacity humans=%d bots=%d"),
            Match->bRunnerDeathmatch?TEXT("DM"):TEXT("team"),HumanLimit,Match->BotSlots);
    }
    if(Match->bFromLobby){
        if(auto* Instance=GetGameInstance<UArenaInstance>()) Instance->bDesktopLobby=true;
        if(!Match->FreeRun && (!Match->FreezeGame() || Match->CaptureGame()) && Match->Playlist!="SALTRUN"){
            bool Invalid=false;
            const int32 Goal=ArenaLimits::Read(OptionsString,TEXT("Target"),0,30,Invalid);
            if(Goal>0) Match->Rules.Goal=Goal;
            Match->TimeLimit=ArenaLimits::Read(OptionsString,TEXT("TimeLimit"),600,86400,Invalid);
            if(Invalid) Match->Notice=TEXT("Invalid limit. Playlist defaults applied to invalid fields.");
        }else Match->TimeLimit=0;
        Match->Warmup=Match->FreeRun?0:3;
        if(GetNetMode()==NM_ListenServer && Match->bLobbyOpen) ReadHostedSettings();
        UE_LOG(LogTemp,Display,TEXT("FRONT stage=%s mode=%s arena=%s goal=%d bits=%d"),*Front,*Match->Playlist,*Match->Layout,Match->Rules.Goal,Match->Rules.Switches);
    }
    BuildRoom();
    Match->OnFlags();
    Match->InstallPane();
    UE_LOG(LogTemp,Display,TEXT("LOCATION %s practice=%d"),*Match->Layout,Match->FreeRun);
    if(!Setup) BeginStats();
    if(GetNetMode()==NM_DedicatedServer && FParse::Param(FCommandLine::Get(),TEXT("ArenaDirectory"))){
        ListingPort=7777;
        FParse::Value(FCommandLine::Get(),TEXT("port="),ListingPort);
        FParse::Value(FCommandLine::Get(),TEXT("ArenaMaxPlayers="),ListingLimit);
        if(ListingPort<1024 || ListingPort>65535) ListingPort=0;
    }
    if(!Match->bLobbyOpen && (!Match->bFromLobby || Match->FreeRun)) StartLifecycle();
    Match->Ready=true;
    Match->ForceNetUpdate();
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It) AddRunner(It->Get());
#if WITH_EDITOR
    const bool bNaniteEnabled=Match->Block->IsNaniteEnabled();
#else
    const bool bNaniteEnabled=UseNanite(GMaxRHIShaderPlatform);
#endif
    UE_LOG(LogTemp,Display,TEXT("ARENA %s opponents=%d speed=%.0f nanite enabled=%d valid=%d"),
        *Match->Rules.Title,Bots.Num(),Match->Rules.Speed,bNaniteEnabled,Match->Block->HasValidNaniteData());
}

UStaticMeshComponent* AArenaMode::Panel(FVector At,FVector Size,FLinearColor Tint,float Glow,bool Solid)
{
    return Match->Panel(At,Size,Tint,Glow,Solid);
}

void AArenaMode::BuildRoom_Implementation()
{
    Match->BuildGeometry();
    Spawn=Match->Spawn;
    Pads=Match->Pads;
    FArenaNavSystem::DestroyNavLinks(JumpPadNavLinks);
    JumpPadNavLinks=FArenaNavSystem::SpawnJumpPadLinks(GetWorld(),Pads);
    HealthItem=Match->HealthItem;
    if(Match->bRunnerDeathmatch){
        HostedStarts=MoveTemp(Match->Opponents);
        return;
    }
    // The FFA runner roster uses these authored starts on the first live tick.
    if(!ArenaTeams::SoloDeathmatch(*this))
        for(const FVector& P:Match->Opponents) AddOpponent(P);
}

void AArenaState::AddOpponent(FVector Start)
{
    if(!bHumansOnly && !FreeRun && !TeamGame() && Opponents.Num()<BotSlots) Opponents.Add(Start);
}

bool AArenaState::BuildCustomMap(const FString& MapId)
{
    if(MapId.IsEmpty()) return false;
    const FString CandidateA=FPaths::ProjectDir()/TEXT("Mods/Examples")/(MapId+TEXT(".custommap.json"));
    const FString CandidateB=FPaths::ProjectSavedDir()/TEXT("Mods/Maps")/(MapId+TEXT(".custommap.json"));
    const FString Path=FPaths::FileExists(CandidateB)?CandidateB:CandidateA;
    FArenaCustomMap Custom;
    FString Err;
    if(!FArenaCustomMap::LoadFromFile(Path,Custom,Err)){
        UE_LOG(LogModArenaMods,Warning,TEXT("Custom map '%s' rejected: %s"),*MapId,*Err);
        return false;
    }
    Custom.BuildIntoState(*this);
    return true;
}

void AArenaState::BuildGeometry()
{
    TGuardValue<bool> Building(bBuildingMap,true);
    CustomMapGravityScale=1.f;
    auto WarmMatchAssets=[&](){
        if(GetNetMode()==NM_DedicatedServer || GUsingNullRHI || IsRunningCommandlet()) return;
        // Pre-load active catalog meshes, rigs, locomotion clips, VFX, and gibs once on map load
        // to eliminate synchronous LoadObject hitches on first shot, weapon switch, or elimination.
        const FString Pack=ArenaCatalog::Profile(this);
        for(const auto& Row:ArenaCatalog::Rows(Pack)){
            if(Row.Collector && FPackageName::DoesPackageExist(Row.Collector)){
                LoadObject<UStaticMesh>(nullptr,Row.Collector);
            }
        }
        static const TCHAR* const SharedMeshes[]={
            TEXT("/Game/Effects/Gore/SM_GibFlesh.SM_GibFlesh"),
            TEXT("/Game/Effects/Gore/SM_GibBone.SM_GibBone"),
            TEXT("/Game/Effects/Gore/SM_GibArmor.SM_GibArmor")
        };
        for(const TCHAR* P:SharedMeshes) if(FPackageName::DoesPackageExist(P)) LoadObject<UStaticMesh>(nullptr,P);
        static const TCHAR* const SharedRigs[]={
            TEXT("/Game/Rigs/Grip/SK_Glove_R"),
            TEXT("/Game/Rigs/Rook/SK_Rook"),
            TEXT("/Game/Rigs/Rook/SK_RookSleeves")
        };
        for(const TCHAR* P:SharedRigs) if(FPackageName::DoesPackageExist(P)) LoadObject<USkeletalMesh>(nullptr,P);
        if(FPackageName::DoesPackageExist(TEXT("/Game/Rigs/Rook/T_Rook_Alt")))
            LoadObject<UTexture2D>(nullptr,TEXT("/Game/Rigs/Rook/T_Rook_Alt"));
        static const TCHAR* const SharedFinishes[]={
            TEXT("/Game/Pickups/Aegis/M_MA_Carbon"),
            TEXT("/Game/Pickups/Aegis/M_MA_Enamel"),
            TEXT("/Game/Pickups/Aegis/M_MA_Titanium"),
            TEXT("/Game/Pickups/Aegis/M_MA_Obsidian")
        };
        for(const TCHAR* P:SharedFinishes) if(FPackageName::DoesPackageExist(P)) LoadObject<UMaterialInterface>(nullptr,P);
        static const TCHAR* const SharedVFX[]={
            TEXT("/Game/Effects/VFX/NS_WeaponMuzzle.NS_WeaponMuzzle"),
            TEXT("/Game/Effects/VFX/NS_WeaponImpact.NS_WeaponImpact"),
            TEXT("/Game/Effects/VFX/NS_WeaponBlast.NS_WeaponBlast"),
            TEXT("/Game/Effects/VFX/NS_WeaponTracer.NS_WeaponTracer")
        };
        for(const TCHAR* P:SharedVFX) if(FPackageName::DoesPackageExist(P)) LoadObject<UNiagaraSystem>(nullptr,P);
        static const TCHAR* const SharedClips[]={
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd_Right"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Right"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd_Right"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd_Left"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Left"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd_Left"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop"),
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Land")
        };
        for(const TCHAR* P:SharedClips) if(FPackageName::DoesPackageExist(P)) LoadObject<UAnimSequence>(nullptr,P);
    };
    auto LogBatches=[&](){
        Skyline::Dress(*this);
        int32 Total=0;
        for(const auto& Pair:MapBatches) if(IsValid(Pair.Value.Get())) Total+=Pair.Value->GetInstanceCount();
        UE_LOG(LogTemp,Display,TEXT("MAP_BATCH %s instances=%d batches=%d shared_mids=%d"),*Layout,Total,MapBatches.Num(),MapMaterials.Num());
        WarmMatchAssets();
    };
    if(Layout.StartsWith(TEXT("Custom_")) && BuildCustomMap(Layout.Mid(7))){ LogBatches(); return; }
    if(Layout=="Saltworks"){ BuildSaltworks(); LogBatches(); return; }
    if(Layout==TEXT("DustII")){ BuildDustII(); LogBatches(); return; }
    if(Layout==TEXT("Inferno")){ BuildInferno(); LogBatches(); return; }
    if(Layout==TEXT("Nuke")){ BuildNuke(); LogBatches(); return; }
    if(Layout==TEXT("Office")){ BuildOffice(); LogBatches(); return; }
    if(FFortressMap::IsFortressLayout(Layout) && BuildFortress()){ LogBatches(); return; }
    if(Layout==TEXT("PumpHouse")){ BuildPumpHouse(); LogBatches(); return; }
    if(Layout==TEXT("Spillway")){ BuildSpillway(); LogBatches(); return; }
    if(Layout==TEXT("Orbital")){ BuildOrbital(); LogBatches(); return; }
    if(Layout==TEXT("LongestYard")){ BuildLongestYard(); LogBatches(); return; }
    if(Layout==TEXT("CampingGrounds")){ BuildCampingGrounds(); LogBatches(); return; }
    if(Layout==TEXT("SpaceCTF")){ BuildSpaceCTF(); LogBatches(); return; }
    if(Layout==TEXT("Deck16")){ BuildDeck16(); LogBatches(); return; }
    if(Layout==TEXT("FacingWorlds")){ BuildFacingWorlds(); LogBatches(); return; }
    if(Layout==TEXT("Morpheus")){ BuildMorpheus(); LogBatches(); return; }
    const FLinearColor Iron(.075f,.092f,.12f), Steel(.24f,.28f,.32f), Dark(.022f,.032f,.047f);
    const FLinearColor Cold(.12f,.76f,1), Hot(1,.155f,.027f), White(.84f,.94f,1);
    auto Lamp=[&](FVector Pos,FLinearColor Color,float Power,float Radius){
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetMobility(EComponentMobility::Movable);
        L->SetWorldLocation(Pos); L->SetLightColor(Color); L->SetIntensity(Power);
        L->SetAttenuationRadius(Radius); L->SetSourceRadius(42);
        L->SetCastShadows(false); L->RegisterComponent();
    };
    // Continuous collision under the individually beveled floor plates.
    Panel({0,0,-16},{3400,2600,32},Dark);
    for(int x=-5;x<=5;x++) for(int y=-4;y<=4;y++){
        BatchStatic({x*300.,y*280.,-3.7f},{298,278,8},(x+y)%2?FLinearColor(.15f,.19f,.23f):FLinearColor(.19f,.22f,.25f));
    }
    Panel({0,0,910},{3500,2800,70},Dark);
    for(int s:{-1,1}){
        const auto Accent=s>0?Hot:Cold;
        Panel({s*1640.,0,425},{80,2650,900},Iron);
        Panel({0,s*1240.,425},{3300,80,900},Dark);
        for(int j=-3;j<=3;j++){
            double y=j*345.;
            Panel({s*1580.,y,360},{50,332,700},j%2?Steel:Iron);
            Panel({s*1545.,y-152,410},{40,22,805},Dark);
            BatchStatic({s*1523.,y-152,426},{5,7,555},Accent,7);
            for(int k=0;k<5;k++) BatchStatic({s*1550.,y,500+k*26.},{26,225,12},Dark);
        }
        for(int j=-3;j<=3;j++){
            double x=j*450.;
            Panel({x,s*1180.,430},{429,75,850},Iron);
            Panel({x,s*1130.,460},{373,36,260},Dark);
            BatchStatic({x,s*1108.,585},{354,8,13},White,6);
            // Recessed sidewall louvers and protective trim share existing
            // instance batches and leave the playable collision untouched.
            for(int Slat=0;Slat<5;++Slat)
                BatchStatic({x,s*1102.,369.+Slat*42.},{345,18,9},Iron,0,FRotator(0,0,s*18.));
            for(double Edge:{-1.,1.})
                BatchStatic({x+Edge*175.,s*1100.,460},{9,23,244},Steel);
            Panel({x+210,s*1110.,410},{56,150,820},Steel);
            BatchStatic({x+210,s*1029.,380},{16,14,510},Accent,4);
            BatchStatic({x,s*780.,830},{65,950,75},Iron,0,FRotator(0,0,s*13.));
        }
        // Raised side routes. Pads launch inward and up onto the catwalk.
        Panel({0,s*988.,255},{1790,400,50},Steel);
        BatchStatic({0,s*783.,257},{1780,12,13},Accent,5);
        for(int dir:{-1,1}){
            double x=dir*632.;
            Panel({x,s*870.,135},{90,165,265},Dark);
            Panel({x,s*555.,131},{180,195,262},Iron);
            Panel({x,s*555.,240},{191,206,19},Steel);
            BatchStatic({x,s*555.,206},{183,198,7},Accent,4);
            for(int j=0;j<4;j++) BatchStatic({x-63+j*42,s*454.,106},{14,8,146},Steel);
        }
        Pads.Add({0,s*635.,0});
        Skyline::LaunchPad(*this,Pads.Last(),{0,s*1200.,0},115.f,Accent);
        Lamp({0,s*635.,46},FLinearColor(.14f,.90f,1.f),2400.f,320.f);
        for(int j=-2;j<=2;j++){
            BatchStatic({j*600.,s*370.,812},{553,98,50},Iron);
            // Four downlights replace the two shadowed omnidirectional
            // fixtures. Each aisle gets a key and a softer opposing fill.
            const bool Key=FMath::Abs(j)==1;
            const bool Warm=s*j>0;
            const FLinearColor Hue=Key && Warm?FLinearColor(1.f,.91f,.79f):White;
            for(double Edge:{-1.,1.})
                BatchStatic({j*600.,s*370.+Edge*18.,784},{505,25,7},Hue,8);
            if(!Key){
                Lamp({j*600.,s*370.,674},FLinearColor(.73f,.84f,1),j?19500:20600,1150);
                continue;
            }
            auto* Beam=NewObject<USpotLightComponent>(this);
            Beam->SetMobility(EComponentMobility::Movable);
            Beam->SetWorldLocationAndRotation({j*600.,s*370.,674},FVector(0,-s*.14,-1).Rotation());
            Beam->SetLightColor(Hue);
            Beam->SetIntensity(Warm?43500.f:32900.f);
            Beam->SetSourceRadius(Warm?22.f:38.f);
            Beam->SetAttenuationRadius(1280.f);
            Beam->SetInnerConeAngle(34.f);
            Beam->SetOuterConeAngle(61.f);
            Beam->SetCastShadows(true);
            ArenaLighting::GroundContacts(*Beam);
            Beam->RegisterComponent();
        }
        Lamp({s*1310.,0,340},Accent,11400,890);
        Lamp({0,s*925.,392},Accent,8200,720);
        for(int d:{-1,1}){
            BatchStatic({d*860.,s*338.,1},{1250,5,1},Accent,1.7f);
            Panel({d*1490.,s*480.,48},{62,495,95},Iron);
        }
    }
    // Inlaid track and a suspended crown over the center pickup.
    for(int i=0;i<32;i++){
        double A=i*2*PI/32;
        FVector D(FMath::Cos(A),FMath::Sin(A),0);
        auto Place=[&](double Radius,double Height,FVector Scale,FLinearColor Color,float Glow){
            BatchStatic(D*Radius+FVector(0,0,Height),Scale,Color,Glow,FRotator(0,A*180/PI,0));
        };
        Place(320,1,{7,60,1},i%4?Steel:White,1.5f);
        Place(320,698,{79,65,110},Iron,0);
        Place(320,639,{50,60,9},i%4?Cold:White,6);
        Place(278,708,{8,53,12},Hot,4);
    }
    BuildHealthItem();
    AddOpponent({-270,0,0});
    AddOpponent({340,-330,0});
    AddOpponent({590,280,0});
    AddOpponent({1140,0,0});
    LogBatches();
}
