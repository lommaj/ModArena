#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

#if WITH_EDITOR
namespace ArenaReactionReel { void ObserveFreeze(AArenaRunner* Victim,AArenaRunner* Source); }
#endif

// Called only after a completed rescue or a full-team freeze. Keep the
// original world position for clients even when the round immediately resets.
void AArenaMode::BreakIce(AArenaRunner* Victim)
{
    const FVector Push=Victim->FreezePush.IsNearlyZero()?FVector::ForwardVector:Victim->FreezePush;
    const int32 IceSeed=(uint32(Victim->Scorecard()->GetPlayerId())*7919u+uint32(++Victim->IceSequence)*3571u)&0x7fffffff;
    Victim->BreakEffect(Victim->GetActorLocation()+FVector(0,0,11),Push,IceSeed);
}

void AArenaMode::FreezeRunner(AArenaRunner* Victim,AArenaRunner* Source)
{
    if(Victim->Frozen) return;
    Victim->FreezePush=Source?(Victim->GetActorLocation()-Source->GetActorLocation()).GetSafeNormal2D():FVector::ForwardVector;
    Victim->IceBroken=false;
    Victim->Frozen=true;
    Victim->ThawSeconds=0;
    Victim->Thaw=0;
    Victim->GetCharacterMovement()->DisableMovement();
    Victim->RefreshFrost();
    Victim->ForceNetUpdate();
    if(Match->CaptureGame() && Victim->Scorecard()) ReleaseFlags(Victim->Scorecard()->GetPlayerId(),false);
    Record(TEXT("objective.freeze"),Victim,Victim->Scorecard()->Team);
#if WITH_EDITOR
    ArenaReactionReel::ObserveFreeze(Victim,Source);
#endif
    // ResolveCore already confirms each accepted contact. Freezing changes
    // the victim's state without playing a second hit sound on the shooter.
}

void AArenaMode::UpdateFrozen(float Dt)
{
    if(!HasAuthority() || !Match || !Match->FreezeGame() || Match->Winner>=0 ||
        Match->Warmup>0 || Match->bLobbyOpen) return;
    auto Playing=[](const AArenaRunner* P){
        auto* Card=IsValid(P)?P->Scorecard():nullptr;
        return Card && !Card->IsOnlyASpectator() && FMath::IsWithinInclusive(Card->Team,0,1);
    };
    int32 Present[2]={},Active[2]={};
    TArray<AArenaRunner*> Restored;
    for(const auto& P:Players){
        if(!Playing(P)) continue;
        const int32 T=P->Scorecard()->Team;
        ++Present[T];
        P->Shield=FMath::Max(0.f,P->Shield-Dt);
        if(!P->Frozen){++Active[T];continue;}
        bool Near=false;
        for(const auto& Ally:Players){
            if(!Playing(Ally) || Ally->Frozen || Ally->Scorecard()->Team!=T ||
               FVector::DistSquared(P->GetActorLocation(),Ally->GetActorLocation())>180.*180.) continue;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(Thaw),false,P.Get());
            Query.AddIgnoredActor(Ally.Get());
            if(!GetWorld()->LineTraceTestByChannel(P->GetActorLocation(),Ally->GetActorLocation(),ECC_Visibility,Query)){
                Near=true; break;
            }
        }
        P->ThawSeconds=Near?P->ThawSeconds+Dt:(Match->CaptureGame()?P->ThawSeconds+Dt*.25f:0);
        P->Thaw=uint8(FMath::Clamp(P->ThawSeconds*(100.f/3.f),0.f,100.f));
        if(P->ThawSeconds>=3.f) Restored.Add(P);
    }
    for(auto* P:Restored){
        BreakIce(P);
        Record(TEXT("objective.thaw"),P,P->Scorecard()->Team);
        P->Thaw=0;
        P->ThawSeconds=0;
        P->StopJumping();
        P->PadDelay=P->JumpQueue=0;
        ResetRunner(P);
        P->Frozen=false;
        P->Shield=1;
        P->UpdateProtectionCue();
        P->RefreshFrost();
        P->ForceNetUpdate();
        ++Active[P->Scorecard()->Team];
    }
    if(!Present[0] || !Present[1] || (Active[0] && Active[1])) return;
    if(Match->CaptureGame()){
        // In InstaFreeze CTF, freezing a full team breaks them free immediately so CTF play keeps flowing without round wipes.
        for(auto& P:Players) if(Playing(P) && P->Frozen && Active[P->Scorecard()->Team]==0){
            BreakIce(P);
            P->Thaw=0; P->ThawSeconds=0;
            P->StopJumping(); P->PadDelay=P->JumpQueue=0;
            ResetRunner(P); P->Frozen=false; P->Shield=1.5f;
            P->UpdateProtectionCue(); P->RefreshFrost(); P->ForceNetUpdate();
        }
        return;
    }
    // Resolve after all thaws, once per round, independent of roster order.
    const int Side=Active[0]?0:Active[1]?1:INDEX_NONE;
    // Send the actual location before a reset can teleport this pawn.
    // A closeout in a duel also gets a full burst without another shot.
    for(const auto& P:Players)
        if(Playing(P) && P->Frozen) BreakIce(P);
    if(Side!=INDEX_NONE){
        for(const auto& P:Players){
            if(!Playing(P) || P->Frozen || P->Scorecard()->Team!=Side) continue;
            ScoreTeam(P);
            break;
        }
        // Keep final elimination state through results.
        if(Match->Winner>=0){
            for(auto& P:Players) if(Playing(P) && P->Frozen){
                P->IceBroken=true;
                P->RefreshFrost();
                P->ForceNetUpdate();
            }
            return;
        }
    }
    ++Match->RoundNumber;
    Match->Warmup=2.f;
    Match->Announcements.Reset();
    // Place surviving players first so the alternate ice starts cannot
    // overlap their assigned home positions.
    for(bool WasFrozen:{false,true}) for(const auto& P:Players){
        if(!Playing(P) || P->Frozen!=WasFrozen) continue;
        P->IceBroken=false;
        P->Thaw=0;
        P->ThawSeconds=0;
        P->StopJumping();
        P->PadDelay=P->JumpQueue=0;
        P->LastAccepted=-1;
        ResetRunner(P);
        P->Frozen=false;
        P->UpdateProtectionCue();
        P->RefreshFrost();
        P->ForceNetUpdate();
    }
    if(Match->PaneBroken){
        PaneReset=0;
        Match->PaneBroken=false;
        Match->OnPane();
    }
    PickupTime=0;
    Match->PickupAvailable=true;
    if(HealthItem) HealthItem->SetVisibility(true,true);
    Match->Announce(Side==INDEX_NONE?FName("ice.draw"):FName("ice.point"),INDEX_NONE,Side);
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ICE reset round=%d point=%d score=%d-%d goal=%d"),
        Match->RoundNumber,Side,Match->TeamScores.X,Match->TeamScores.Y,Match->Rules.Goal);
}

void AArenaMode::TestIceRound(AArenaRunner* A,AArenaRunner* B,AArenaRunner* C)
{
    auto Require=[](bool Passed,const TCHAR* Check){
        if(!Passed) UE_LOG(LogTemp,Error,TEXT("SESSION ice failed %s"),Check);
    };
    Require(A->Scorecard()->Team==0 && B->Scorecard()->Team==1 && C->Scorecard()->Team==0,TEXT("teams"));
    A->SetActorLocation({-950,0,92});
    B->SetActorLocation({-450,0,92});
    C->SetActorLocation({-950,120,92});
    B->GetController()->SetControlRotation(FRotator(0,180,0));
    Pulse(B,false);
    Require(A->Frozen==Match->BeamGame(),TEXT("beam variant"));
    if(!A->Frozen) HurtPlayer(A,100,B);
    HurtPlayer(A,100,B);
    UpdateFrozen(1.5f);
    Require(A->Frozen && A->Thaw==50 && !B->Scorecard()->Frags,TEXT("half thaw"));
    const FVector Ice=A->GetActorLocation();
    UpdateFrozen(1.5f);
    Require(A->GetActorLocation().X<0 && FVector::Dist2D(A->GetActorLocation(),Ice)>=500. &&
        FVector::Dist2D(A->GetActorLocation(),C->GetActorLocation())>=110.,TEXT("separate return"));
    HurtPlayer(A,100,B);
    Require(!A->Frozen && A->Health==100,TEXT("protected"));
    UpdateFrozen(1.1f);
    Require(Match->TeamScores==FIntPoint::ZeroValue && Match->Winner<0 && Match->Rules.Goal>=3,TEXT("early point"));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaFreezeRailRulesTest,
    "ModArena.Freeze.RailAndArsenalRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaFreezeRailRulesTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ModArenaFreeze7TestWorld"));
    TestNotNull(TEXT("Transient Freeze world created"), World);
    if (!World) return false;

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    auto MakeRunner = [&](int32 Id, int32 Team, const FVector& Loc) -> AArenaRunner*
    {
        AArenaRunner* R = World->SpawnActor<AArenaRunner>(AArenaRunner::StaticClass(), Loc, FRotator::ZeroRotator, SP);
        AArenaPlayer* PS = World->SpawnActor<AArenaPlayer>(AArenaPlayer::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        PS->SetPlayerId(Id);
        PS->Team = Team;
        R->SetPlayerState(PS);
        R->Health = 100;
        R->Grace = 0.f;
        R->Shield = 0.f;
        return R;
    };

    AArenaMode* Mode = World->SpawnActor<AArenaMode>(AArenaMode::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
    AArenaState* State = World->SpawnActor<AArenaState>(AArenaState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
    Mode->Match = State;
    State->Warmup = 0.f;
    State->Winner = -1;
    State->Rules.Goal = 5;

    // 1. Compare all 3 modes (FREEZE vs INSTAFREEZE vs INSTAGIB) catalog cooldowns and properties.
    State->Playlist = TEXT("FREEZE");
    TestTrue(TEXT("FREEZE is FreezeGame and TeamGame"), State->FreezeGame() && State->TeamGame() && !State->BeamGame());
    const float FreezeRifleDelay = ArenaCatalog::View(State, 0, 0).DelayMS * 0.001f;
    TestTrue(TEXT("Regular Freeze rifle cadence < 0.25s"), FreezeRifleDelay > 0.f && FreezeRifleDelay < 0.25f);

    State->Playlist = TEXT("INSTAFREEZE");
    TestTrue(TEXT("INSTAFREEZE is FreezeGame + BeamGame + TeamGame"), State->FreezeGame() && State->BeamGame() && State->TeamGame());

    State->Playlist = TEXT("INSTAFREEZECTF");
    TestTrue(TEXT("INSTAFREEZECTF is FreezeGame + BeamGame + TeamGame + CaptureGame"),
        State->FreezeGame() && State->BeamGame() && State->TeamGame() && State->CaptureGame());
    TestEqual(TEXT("INSTAFREEZECTF uses instafreeze catalog"), ArenaCatalog::Profile(State), FString(TEXT("instafreeze")));

    State->Playlist = TEXT("INSTAGIB");
    TestTrue(TEXT("INSTAGIB is BeamGame, non-Freeze, non-Team"), State->BeamGame() && !State->FreezeGame() && !State->TeamGame());
    TestEqual(TEXT("Railgun cooldown is 670 ms"), int32(ArenaCatalog::View(State, 0, 0).DelayMS), 670);

    // 2. Two aligned opponents in INSTAGIB -> single rail pierces both, awards exactly 2 frags (1 per eligible target).
    AArenaRunner* Shooter = MakeRunner(1, 0, FVector(0.f, 0.f, 92.f));
    AArenaRunner* Enemy1  = MakeRunner(2, 1, FVector(400.f, 0.f, 92.f));
    AArenaRunner* Enemy2  = MakeRunner(3, 1, FVector(800.f, 0.f, 92.f));
    Mode->Players = { Shooter, Enemy1, Enemy2 };

    TArray<FHitResult> Hits;
    bool BrokeGlass = false;
    Mode->TraceRailBeam(FVector(0.f, 0.f, 92.f), FVector(2000.f, 0.f, 92.f), Shooter, Hits, BrokeGlass);
    TestEqual(TEXT("Rail pierces both aligned opponents"), Hits.Num(), 2);
    for (int32 I = 0; I < Hits.Num(); ++I)
    {
        Mode->ResolveCore(Shooter, true, FVector(0.f, 0.f, 92.f), FVector::ForwardVector, Hits[I], 0, I == 0);
    }
    TestEqual(TEXT("Enemy1 eliminated"), Enemy1->Health, 0);
    TestEqual(TEXT("Enemy2 eliminated"), Enemy2->Health, 0);
    TestEqual(TEXT("Shooter awarded exactly 2 frags (1 per eligible target)"), Shooter->Scorecard()->Frags, 2);

    // 3. Friendly frozen teammate in front + protected opponent behind in INSTAFREEZE.
    State->Playlist = TEXT("INSTAFREEZE");
    Enemy1->Health = 100; Enemy1->Frozen = false; Enemy1->Shield = 1.f; // Protected!
    Enemy2->Health = 100; Enemy2->Frozen = false; Enemy2->Shield = 0.f; // Vulnerable!
    AArenaRunner* FrozenAlly = MakeRunner(4, 0, FVector(200.f, 0.f, 92.f));
    FrozenAlly->Frozen = true;
    FrozenAlly->IceBroken = false;
    Mode->Players.Add(FrozenAlly);

    Mode->TraceRailBeam(FVector(0.f, 0.f, 92.f), FVector(2000.f, 0.f, 92.f), Shooter, Hits, BrokeGlass);
    TestEqual(TEXT("Rail skips friendly frozen teammate and hits both enemies"), Hits.Num(), 2);
    for (int32 I = 0; I < Hits.Num(); ++I)
    {
        Mode->ResolveCore(Shooter, true, FVector(0.f, 0.f, 92.f), FVector::ForwardVector, Hits[I], 0, I == 0);
    }
    TestTrue(TEXT("Friendly frozen ally stays frozen without shatter"), FrozenAlly->Frozen && !FrozenAlly->IceBroken);
    TestFalse(TEXT("Protected Enemy1 stays unfrozen"), Enemy1->Frozen);
    TestTrue(TEXT("Vulnerable Enemy2 behind ally+protected enemy is frozen"), Enemy2->Frozen);

    // 4. Solid cover wall blocks rail completely.
    AActor* Wall = World->SpawnActor<AActor>(AActor::StaticClass(), FVector(600.f, 0.f, 92.f), FRotator::ZeroRotator, SP);
    UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
    Box->InitBoxExtent(FVector(20.f, 200.f, 200.f));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Box->SetWorldLocation(FVector(600.f, 0.f, 92.f));
    Box->RegisterComponent();
    Wall->SetRootComponent(Box);

    Enemy1->SetActorLocation(FVector(1200.f, 0.f, 92.f));
    Enemy2->SetActorLocation(FVector(1400.f, 0.f, 92.f));
    Enemy1->Frozen = false; Enemy1->Shield = 0.f; Enemy1->Health = 100;
    Mode->TraceRailBeam(FVector(0.f, 0.f, 92.f), FVector(2000.f, 0.f, 92.f), Shooter, Hits, BrokeGlass);
    TestEqual(TEXT("Solid wall stops rail (1 wall hit, 0 enemy hits)"), Hits.Num(), 1);
    TestEqual(TEXT("Hit actor is the solid wall"), Hits[0].GetActor(), Wall);

    World->DestroyWorld(false);
    return true;
}
#endif
