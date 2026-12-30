#include "ArenaMode.h"
#include "AI/ArenaNavSystem.h"
#include "Misc/EngineVersion.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Tasks/Pipe.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

struct FArenaStatsWriter
{
    UE::Tasks::FPipe Pipe{TEXT("Arena stats")};
    FString Session=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FString Path=FPaths::ProjectSavedDir()/TEXT("Stats")/(Session+TEXT(".jsonl"));
    std::atomic<int32> Pending{0};
    std::atomic<int32> Dropped{0};
    int32 Sequence=0;
    // One counter per participant per session. Older v1 streams used zero.
    TMap<int32,int32> Life;
    ~FArenaStatsWriter(){
        Pipe.WaitUntilEmpty();
        UE_LOG(LogTemp,Display,TEXT("STATS finished events=%d dropped=%d"),Sequence,Dropped.load());
    }
};

void AArenaMode::BeginStats()
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("ArenaStats"))) return;
    StatsWriter=MakeShared<FArenaStatsWriter>();
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(StatsWriter->Path),true);
    UE_LOG(LogTemp,Display,TEXT("STATS session=%s"),*StatsWriter->Session);
    Record(TEXT("round.open"));
    Record(TEXT("mod.active"),nullptr,Match->Rules.Goal);
    Record(TEXT("rules.switches"),nullptr,Match->Rules.Switches);
    // The room layout can create guides before the writer opens.
    if(Match->bFromLobby && (Match->Playlist=="DM" || Match->Playlist=="INSTAGIB"))
        for(int32 I=0;I<Stats.Num();++I) if(Stats[I].Life>0)
            Record(TEXT("participant.spawn"),nullptr,0,AArenaState::BotId(I));
}

void AArenaMode::Record(const TCHAR* Event,AArenaRunner* Player,int32 Value,int32 ActorId)
{
#if WITH_EDITOR
    if(FCString::Strncmp(Event,TEXT("objective."),10)==0 || FCString::Strncmp(Event,TEXT("round."),6)==0 || FCString::Strncmp(Event,TEXT("participant.fall"),16)==0 || FCString::Strncmp(Event,TEXT("score.deaths"),12)==0)
        UE_LOG(LogTemp,Display,TEXT("MATCHLOG %s value=%d t=%.0f scores=%d-%d winner=%d"),Event,Value,Match?Match->Elapsed:0.f,Match?Match->TeamScores.X:0,Match?Match->TeamScores.Y:0,Match?Match->Winner:-1);
#endif
    // Match notices are available even when local telemetry is disabled.
    if(Match && (FCString::Strncmp(Event,TEXT("objective."),10)==0 || FCString::Strcmp(Event,TEXT("round.overtime"))==0)){
        const auto* Source=Player?Player->Scorecard():nullptr;
        const int32 SourceId=Source?Source->GetPlayerId():ActorId;
        Match->Announce(FName(Event),SourceId,Value);
        if(TeamBots) ObserveBotObjective(Event,SourceId,Value);
    }
    auto* Out=StatsWriter.Get();
    if(!Out || !Match) return;
    const auto* Card=Player?Player->Scorecard():nullptr;
    const int32 Actor=Card?Card->GetPlayerId():ActorId;
    if(Actor>=0){
        if(FCString::Strcmp(Event,TEXT("participant.resume"))==0){
            const int32 LastLife=Out->Life.FindRef(Value);
            Out->Life.Add(Actor,LastLife);
        }else if(FCString::Strcmp(Event,TEXT("participant.spawn"))==0)
            Value=++Out->Life.FindOrAdd(Actor);
        else if(FCString::Strcmp(Event,TEXT("participant.fall"))==0)
            Value=Out->Life.FindRef(Actor);
    }
    const int32 Seq=++Out->Sequence;
    if(Out->Pending.load()>=512){++Out->Dropped; return;}
    const auto Row=MakeShared<FJsonObject>();
    Row->SetNumberField(TEXT("version"),1);
    Row->SetStringField(TEXT("session"),Out->Session);
    Row->SetNumberField(TEXT("seq"),Seq);
    Row->SetNumberField(TEXT("ms"),FMath::RoundToInt(Match->Elapsed*1000.f));
    Row->SetStringField(TEXT("event"),Event);
    Row->SetNumberField(TEXT("actor"),Actor);
    Row->SetNumberField(TEXT("value"),Value);
    Row->SetStringField(TEXT("map"),Match->Layout);
    Row->SetStringField(TEXT("profile"),Match->Rules.Title);
    ++Out->Pending;
    Out->Pipe.Launch(TEXT("Arena stats write"),[Out,Row](){
        FString Line;
        const auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
        if(!FJsonSerializer::Serialize(Row,Writer) ||
            !FFileHelper::SaveStringToFile(Line+TEXT("\n"),*Out->Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
                &IFileManager::Get(),FILEWRITE_Append|FILEWRITE_AllowRead)) ++Out->Dropped;
        --Out->Pending;
    });
}

void AArenaMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(ListingPort) Heartbeat(0,true);
    Record(TEXT("round.close"));
    FArenaNavSystem::DestroyNavLinks(JumpPadNavLinks);
    StatsWriter.Reset();
    Super::EndPlay(Reason);
}

void AArenaMode::Heartbeat(float Dt,bool bClose)
{
    if(!ListingPort || (!bClose && (ListingTime-=Dt)>0)) return;
    ListingTime=2;
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Directory");
    IFileManager::Get().MakeDirectory(*Dir,true);
    const FString Path=Dir/(FString::FromInt(ListingPort)+TEXT(".json"));
    const auto Row=MakeShared<FJsonObject>();
    Row->SetNumberField(TEXT("version"),1);
    // A local admission rehearsal simulates an interrupted heartbeat while gameplay continues.
    if(!bClose && FParse::Param(FCommandLine::Get(),TEXT("LocalListingGap")) && !Players.IsEmpty()){
        static double FirstJoin=-1;
        if(FirstJoin<0) FirstJoin=FPlatformTime::Seconds();
        const double Age=FPlatformTime::Seconds()-FirstJoin;
        bClose=Age>=3 && Age<8;
    }
    Row->SetBoolField(TEXT("listed"),!bClose);
    Row->SetNumberField(TEXT("port"),ListingPort);
    if(!bClose){
        FIntPoint Scores=Match->TeamScores;
        if(!Match->TeamGame()){
            for(auto& P:Players){
                if(!P->Scorecard()) continue;
                const int32 Points=P->Scorecard()->Frags;
                if(Points>Scores.X){Scores.Y=Scores.X; Scores.X=Points;}
                else if(Points>Scores.Y) Scores.Y=Points;
            }
        }
        Row->SetStringField(TEXT("map"),Match->Layout);
        Row->SetStringField(TEXT("playlist"),Match->Playlist);
        Row->SetStringField(TEXT("profile"),Match->Rules.Title);
        Row->SetStringField(TEXT("rulesHash"),Match->Rules.Digest);
        Row->SetStringField(TEXT("build"),FEngineVersion::Current().ToString(EVersionComponent::Changelist));
        Row->SetNumberField(TEXT("switches"),Match->Rules.Switches);
        Row->SetNumberField(TEXT("players"),Players.Num());
        Row->SetNumberField(TEXT("capacity"),ListingLimit);
        Row->SetNumberField(TEXT("scoreA"),Scores.X);
        Row->SetNumberField(TEXT("scoreB"),Scores.Y);
        Row->SetNumberField(TEXT("goal"),Match->Rules.Goal);
    }
    FString Line;
    const auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
    if(!FJsonSerializer::Serialize(Row,Writer) ||
        !FFileHelper::SaveStringToFile(Line,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
        UE_LOG(LogTemp,Warning,TEXT("DIRECTORY failed to write port %d"),ListingPort);
}
