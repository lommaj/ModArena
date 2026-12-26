#pragma once

#include "CoreMinimal.h"
#include "ArenaCommunityPlan.h"
#include "ArenaResources.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "ArenaRules.generated.h"

// Numeric identities keep a server event unambiguous when players share a name.
USTRUCT(BlueprintType)
struct MODARENA_API FArenaAnnouncement : public FFastArraySerializerItem
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Serial=0;
    UPROPERTY(BlueprintReadOnly) FName Kind;
    UPROPERTY(BlueprintReadOnly) int32 PlayerId=-1;
    UPROPERTY(BlueprintReadOnly) int32 Detail=-1;
    UPROPERTY(BlueprintReadOnly) float At=0;
    UPROPERTY(BlueprintReadOnly) FString Weapon;
    int32 Priority() const;
    float Opacity(float Now) const;
};

USTRUCT(BlueprintType)
struct MODARENA_API FArenaAnnouncementList : public FFastArraySerializer
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) TArray<FArenaAnnouncement> Items;
    int32 Num() const { return Items.Num(); }
    bool IsEmpty() const { return Items.IsEmpty(); }
    bool IsValidIndex(int32 Index) const { return Items.IsValidIndex(Index); }
    FArenaAnnouncement& operator[](int32 Index) { return Items[Index]; }
    const FArenaAnnouncement& operator[](int32 Index) const { return Items[Index]; }
    void Reset() { if(!Items.IsEmpty()){ Items.Reset(); MarkArrayDirty(); } }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FArenaAnnouncement, FArenaAnnouncementList>(Items, DeltaParms, *this);
    }
};
template<> struct TStructOpsTypeTraits<FArenaAnnouncementList> : public TStructOpsTypeTraitsBase2<FArenaAnnouncementList>
{
    enum { WithNetDeltaSerializer = true };
};

USTRUCT()
struct FArenaOrbView : public FFastArraySerializerItem
{
    GENERATED_BODY()
    UPROPERTY() uint32 Id=0;
    UPROPERTY() FVector_NetQuantize10 Origin=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 Velocity=FVector::ZeroVector;
    UPROPERTY() float Gravity=0.f;
    UPROPERTY() float LaunchTime=0.f;
    UPROPERTY() FVector_NetQuantize10 Location=FVector::ZeroVector;
    UPROPERTY() uint8 Kind=0;
    UPROPERTY() bool Field=false;
    // Only Circuit beacons name the player or snapshot bot whose cradle is empty.
    UPROPERTY() int32 BeaconOwner=INDEX_NONE;
    // Resolve the firing player's rendered barrel independently on each peer.
    UPROPERTY() int32 LaunchPlayer=INDEX_NONE;
    UPROPERTY() FVector_NetQuantizeNormal BeaconNormal=FVector::UpVector;
    UPROPERTY() uint8 StyleFlags=0; // bit0=Alt, bit1=Shard, bit2=Relay

    FVector PredictAt(double Now) const
    {
        if(Field) return FVector(Origin);
        const double Age=FMath::Clamp(Now-double(LaunchTime),0.0,12.0);
        return FVector(Origin)+FVector(Velocity)*Age+FVector(0.0,0.0,0.5*double(Gravity)*Age*Age);
    }
};

USTRUCT()
struct FArenaOrbList : public FFastArraySerializer
{
    GENERATED_BODY()
    UPROPERTY() TArray<FArenaOrbView> Items;
    UPROPERTY(NotReplicated) TWeakObjectPtr<class AArenaState> Owner;

    int32 Num() const { return Items.Num(); }
    bool IsEmpty() const { return Items.IsEmpty(); }
    bool IsValidIndex(int32 Index) const { return Items.IsValidIndex(Index); }
    FArenaOrbView& operator[](int32 Index) { return Items[Index]; }
    const FArenaOrbView& operator[](int32 Index) const { return Items[Index]; }
    void Reset() { if(!Items.IsEmpty()){ Items.Reset(); MarkArrayDirty(); } }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FArenaOrbView, FArenaOrbList>(Items, DeltaParms, *this);
    }
    void PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& Parameters);
};
template<> struct TStructOpsTypeTraits<FArenaOrbList> : public TStructOpsTypeTraitsBase2<FArenaOrbList>
{
    enum { WithNetDeltaSerializer = true };
};

// The server chooses the struck region, transmitted impulse and support state.
// The recent contacts let clients reconstruct interrupted recovery even when
// automatic fire produces more than one hit between replication updates.
USTRUCT()
struct FArenaRecoilSample
{
    GENERATED_BODY()
    UPROPERTY() float At=0.f;
    UPROPERTY() FVector_NetQuantizeNormal LocalDirection=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize LocalOffset=FVector::ZeroVector;
    UPROPERTY() uint8 Region=0;
    UPROPERTY() uint8 Strength=0;
    UPROPERTY() uint8 Support=0; // airborne, swinging, planted or loaded in stride
    UPROPERTY() uint8 Style=0; // Fixed at impact. Stance + 3 * upper-body response.
    UPROPERTY() uint8 Proximal=0; // 1 for upperarm/clavicle/thigh, 0 for lowerarm/hand/calf/foot/ball.
};

// Local to authority. Only the chosen style travels with each contact.
struct FArenaResponseCycle
{
    struct FDeck
    {
        uint8 Last=3, Step=1, Remaining=0;
        void Draw(uint8 Initial,bool Reverse,uint32 Seed);
    };
    FDeck Lower, Upper;
    float LockedUntil=-1.f;
    uint8 Choose(const FArenaRecoilSample& Hit,uint32 ActorSlot,uint16 Life);
};

// The server updates these markers only on injury or a lifecycle transition.
// Animation samples the recovery locally from synchronized server time.
USTRUCT()
struct FArenaInjury
{
    GENERATED_BODY()
    UPROPERTY() float LegAt=0.f;
    UPROPERTY() float ArmAt=0.f;
    UPROPERTY() float DistressAt=0.f;
    UPROPERTY() uint8 LegSeverity=0;
    UPROPERTY() uint8 ArmSeverity=0;
    UPROPERTY() uint8 DistressSeverity=0;
    UPROPERTY() uint8 LegSide=0; // 0 left, 1 right
    UPROPERTY() uint8 ArmSide=0;
    void Record(uint8 Region,int32 Damage,int32 Health,float Now,bool Heavy,uint8 Missing);
};

// Selected by the authoritative firing or projectile action, never inferred
// from a damage number, a weapon currently held, or the heavy-fire flag.
enum class EArenaFatalSource : uint8 { Ordinary, Explosion, Rail, Precision, CloseVolley };
constexpr bool ArenaShatters(EArenaFatalSource Source,int32 RemainingHealth,bool Frozen,bool Chest=false)
{
    return RemainingHealth<=0 && !Frozen && Source!=EArenaFatalSource::Ordinary &&
        (Source!=EArenaFatalSource::CloseVolley || Chest);
}

// Only on death. Map a bone-relative contact into the pose shown by each viewer.
USTRUCT()
struct FArenaFatalContact
{
    GENERATED_BODY()
    UPROPERTY() FName Bone;
    UPROPERTY() FVector_NetQuantize10 Offset=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 Velocity=FVector::ZeroVector;
    UPROPERTY() uint8 Severity=0;
    UPROPERTY() uint8 Weakened=0;
    UPROPERTY() bool Airborne=false;
};

// No joint transforms, particles or physics bodies replicate.
USTRUCT()
struct FArenaWounds
{
    GENERATED_BODY()
    UPROPERTY() uint16 Life=0;
    UPROPERTY() uint16 Serial=0;
    UPROPERTY() uint8 Missing=0;
    UPROPERTY() uint8 Region=0;
    UPROPERTY() uint8 Proximal=0; // 1 for proximal limb segment (upperarm/clavicle/thigh), 0 for distal.
    UPROPERTY() uint8 Energy=0;
    UPROPERTY() bool bShatter=false;
    UPROPERTY() float At=0.f;
    UPROPERTY() FVector_NetQuantizeNormal Direction=FVector::ZeroVector;
    UPROPERTY() TArray<FArenaRecoilSample> Recent;
    UPROPERTY() FArenaInjury Injury;
    UPROPERTY() FArenaFatalContact Fatal;
    FArenaResponseCycle ResponseCycle;
    // Server-only. Pellets resolved before the next movement step may add
    // living knockback, but none of that velocity has moved the pawn yet.
    FVector BeforeHits=FVector::ZeroVector;
    void RememberMotion(float Now,FVector Velocity)
    {
        if(!Serial || At!=Now) BeforeHits=Velocity;
    }
    void Contact(const class AArenaRunner* Pawn,const FHitResult& Hit,int32 Amount,bool Heavy,bool Burst,
        float Now,int32& Progress,bool Alive, class USkeletalMeshComponent* Guide=nullptr,int32 GuideHealth=100,
        FVector GuideVelocity=FVector::ZeroVector);
    void PresentGuide(class AImpactRig* Rig,bool Down,float Now,float Spray,uint32 Seed) const;
};

USTRUCT()
struct FArenaBotView : public FFastArraySerializerItem
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Location;
    UPROPERTY() float Yaw=0;
    UPROPERTY() uint8 AimPitch=0; // Compressed axis. The root remains upright.
    UPROPERTY() bool Down=false;
    UPROPERTY() int32 Life=0;
    UPROPERTY() uint8 Equipped=0;
    UPROPERTY() bool bProtected=false;
    UPROPERTY() FArenaWounds Wounds;
};

USTRUCT()
struct FArenaBotList : public FFastArraySerializer
{
    GENERATED_BODY()
    UPROPERTY() TArray<FArenaBotView> Items;
    UPROPERTY(NotReplicated) TWeakObjectPtr<class AArenaState> Owner;

    int32 Num() const { return Items.Num(); }
    bool IsEmpty() const { return Items.IsEmpty(); }
    bool IsValidIndex(int32 Index) const { return Items.IsValidIndex(Index); }
    FArenaBotView& operator[](int32 Index) { return Items[Index]; }
    const FArenaBotView& operator[](int32 Index) const { return Items[Index]; }
    void Reset() { if(!Items.IsEmpty()){ Items.Reset(); MarkArrayDirty(); } }
    void SetNum(int32 Count) { if(Items.Num()!=Count){ Items.SetNum(Count); MarkArrayDirty(); } }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FArenaBotView, FArenaBotList>(Items, DeltaParms, *this);
    }
    void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);
    void PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize);
    void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize);
};
template<> struct TStructOpsTypeTraits<FArenaBotList> : public TStructOpsTypeTraitsBase2<FArenaBotList>
{
    enum { WithNetDeltaSerializer = true };
};

USTRUCT()
struct FArenaFlag
{
    GENERATED_BODY()
    UPROPERTY() int32 Carrier=-1;
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() float ReturnAt=0;
    UPROPERTY() FVector Capture=FVector::ZeroVector;
    bool Home() const {return Carrier<0 && ReturnAt==0;}
};

USTRUCT()
struct FArenaControlPoint
{
    GENERATED_BODY()
    UPROPERTY() FName Label=NAME_None;
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() int32 OwnerTeam=-1;
    UPROPERTY() int32 CapturingTeam=-1;
    UPROPERTY() float CaptureProgress=0.f;
    UPROPERTY() float Radius=160.f;
    UPROPERTY() uint8 Stage=0;
};

struct FArenaPadLaunch
{
    FVector Position=FVector::ZeroVector;
    FVector Target=FVector::ZeroVector;
    float FlightSeconds=1.f;
    float Radius=100.f;

    // Preserve the authored arc across gravity mutators. Target and Position are floor points.
    float Duration(float GravityZ) const
    {
        return FlightSeconds*FMath::Sqrt((980.f*2.05f)/FMath::Max(1.f,-GravityZ));
    }
    FVector Velocity(FVector Feet,float GravityZ) const
    {
        const double Time=Duration(GravityZ);
        return (Target-Feet)/Time-FVector(0,0,.5*GravityZ*Time);
    }
    bool Touches(FVector Feet) const
    {
        return FMath::Abs(Feet.Z-Position.Z)<24. && FVector::Dist2D(Feet,Position)<=Radius;
    }
};

struct FArenaTeleporter
{
    FVector Entry=FVector::ZeroVector;
    FVector Exit=FVector::ZeroVector;
    float ExitYaw=0.f;
    float Radius=95.f;
};

struct FArenaHazardZone
{
    FBox Bounds=FBox(ForceInit);
    FName Kind=TEXT("Void");
    int32 DamagePerTick=25;
    float TickInterval=0.5f;
    bool bInstantKill=true;
    bool bReturnFlags=true;
};

USTRUCT(BlueprintType)
struct MODARENA_API FArenaRules
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Switches=0;
    UPROPERTY(BlueprintReadOnly) FString Digest;
    enum ESwitch : int32 { LowGravity=1, DoubleJump=2, RocketJump=4, Penetration=8, OffhandGrapple=16 };
    float EffectiveGravity() const {return (Switches&LowGravity)?Gravity*.55f:Gravity;}
    UPROPERTY(BlueprintReadOnly) FString Title=TEXT("FOUNDRY");
    UPROPERTY(BlueprintReadOnly) float Speed=820;
    UPROPERTY(BlueprintReadOnly) float Gravity=2.05f;
    UPROPERTY(BlueprintReadOnly) float JumpSpeed=690;
    UPROPERTY(BlueprintReadOnly) float AirAccel=1.4f;
    UPROPERTY(BlueprintReadOnly) float GroundAccel=11;
    UPROPERTY(BlueprintReadOnly) float Friction=6;
    UPROPERTY(BlueprintReadOnly) float Fov=106;
    UPROPERTY(BlueprintReadOnly) float Spray=2;
    UPROPERTY(BlueprintReadOnly) int32 Goal=12;
    UPROPERTY(BlueprintReadOnly) float BotDelay=2.2f;
    // Replicated with Rules on travel. A recipe filters the stock slots, never reindexes them.
    static constexpr int32 FullCatalog=(1<<9)-1;
    UPROPERTY(BlueprintReadOnly) int32 CatalogMask=FullCatalog;
    UPROPERTY(BlueprintReadOnly) FString CatalogArt;
    // Local prediction and authority read the same approved action intervals.
    UPROPERTY(BlueprintReadOnly) TArray<int32> IntervalsMS;
    // Server-local input to pickup grants and refill scheduling. Never replicated.
    ArenaResources::FPolicy Resources;
    bool AllowsSlot(int32 Slot) const {return Slot>=0 && Slot<9 && (CatalogMask&(1<<Slot))!=0;}
    bool Load(const FString& Profile,FString* OutCommunityPin=nullptr,FArenaCommunityPlan* OutPlan=nullptr);
};

USTRUCT()
struct FArenaReturnVote
{
    GENERATED_BODY()
    UPROPERTY() int32 Serial=0;
    UPROPERTY() TArray<int32> Yes;
    UPROPERTY() int32 Required=0;
    UPROPERTY() double Deadline=0;
    UPROPERTY() FString Message;
    bool Active() const { return Required>0; }
    int32 Seconds(double Now) const { return FMath::Clamp(FMath::CeilToInt(Deadline-Now),0,15); }
    FString Caption(double Now,int32 PlayerId) const;
};
