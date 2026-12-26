#include "RelayMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
struct FMagazineSpec {int32 Size, Spare; float Seconds;};
constexpr FMagazineSpec PrimaryMagSpecs[]={
    {36,144,1.10f},{6,30,1.75f},{32,128,1.18f},{4,24,1.95f},{6,30,1.55f},
    {100,300,2.55f},{80,240,1.85f},{12,48,1.15f},{16,64,1.25f}
};
static_assert(UE_ARRAY_COUNT(PrimaryMagSpecs)==Relay::Count);
FMagazineSpec Spec(uint8 Role,bool Second)
{
    if(!Second) return PrimaryMagSpecs[Role<Relay::Count?Role:0];
    if(Role==Relay::Pyro) return {4,16,2.f};
    if(Role==Relay::Mender || Role>=Relay::Spy || Role==Relay::Kite) return {0,0,0.f};
    return {8,32,1.5f};
}
float ClockFor(const ARelayRunner& Pawn)
{
    const auto* S=Pawn.GetWorld()?Pawn.GetWorld()->GetGameState<AArenaState>():nullptr;
    return S?float(S->GetServerWorldTimeSeconds()):0.f;
}
bool LiveKit(const ARelayRunner& P){
    const auto* S=P.GetWorld()->GetGameState<AArenaState>();
    return S && P.Health>0 && !P.Frozen && !S->bLobbyOpen && S->Winner<0 && S->Warmup<=0;
}
}
int32 ARelayRunner::ClipSize() const {return Spec(RelayRole,RelayWeaponSlot!=0).Size;}

void ARelayRunner::ResetKit()
{
    RailSupportAt=-1.f;
    NextMaskAt=0;
    Infector.Reset();
    Health=MaxHP();
    RelayArmor=MaxArmor();
    const auto Main=Spec(RelayRole,false), Side=Spec(RelayRole,true);
    Magazine=Main.Size;
    Reserve=Main.Spare;
    Backup=Side.Size;
    BackupReserve=Side.Spare;
    ReloadEnd=0;
    SpinStart=ScopeStart=-1;
    SpinRelease=0;
    RotaryStep=0;
    ForceNetUpdate();
}

bool ARelayRunner::RefillKit(bool Home)
{
    if(!HasAuthority() || Health<=0) return false;
    const auto Main=Spec(RelayRole,false), Side=Spec(RelayRole,true);
    const int32 OldReserve=Reserve, OldBackup=BackupReserve, OldArmor=RelayArmor, OldGren=GrenadeStock;
    Reserve=FMath::Min(Main.Spare,Reserve+Main.Size);
    BackupReserve=FMath::Min(Side.Spare,BackupReserve+Side.Size);
    RelayArmor=FMath::Min(MaxArmor(),RelayArmor+(Home?15:8));
    if(Home) GrenadeStock=FMath::Min<int32>(4,GrenadeStock+1);
    const bool bReload=(ClipSize() && Loaded()==0);
    if(bReload) ServerReloadKit();
    const bool Changed=Reserve!=OldReserve || BackupReserve!=OldBackup || RelayArmor!=OldArmor || GrenadeStock!=OldGren;
    if(!bReload && Changed) ForceNetUpdate();
    return Changed;
}
int32 ARelayRunner::AbsorbArmor(int32 Damage)
{
    if(Damage<=0 || RelayArmor<=0) return Damage;
    const int32 Block=FMath::Min(RelayArmor,Damage/2);
    RelayArmor-=Block;
    return Damage-Block;
}
void ARelayRunner::ServerReloadKit_Implementation()
{
    if(!LiveKit(*this) || ReloadEnd>0 || Loaded()>=ClipSize() || Spare()<=0 || bFeigning) return;
    ReloadEnd=ClockFor(*this)+Spec(RelayRole,RelayWeaponSlot!=0).Seconds;
    SpinStart=ScopeStart=-1;
    RotaryStep=0;
    bKitePending=false;
    ServerKiteCharge.Set(false,0);
    ForceNetUpdate();
}

float ARelayRunner::LoadProgress() const
{
    if(!ReloadEnd || !ClipSize()) return 0;
    return FMath::Clamp(1.f-(ReloadEnd-ClockFor(*this))/Spec(RelayRole,RelayWeaponSlot!=0).Seconds,0.f,1.f);
}

void ARelayRunner::ServerHandling_Implementation(bool Spin,bool Scope)
{
    const bool Can=LiveKit(*this) && !ReloadEnd && !RelayWeaponSlot;
    if(Spin && Can && RelayRole==Relay::Weaver){
        if(SpinStart<0) SpinStart=ClockFor(*this);
    }else {SpinStart=-1; RotaryStep=0;}
    if(Scope && Can && RelayRole==Relay::Kite){
        if(ScopeStart<0) ScopeStart=ClockFor(*this);
    }else ScopeStart=-1;
    ForceNetUpdate();
}
void ARelayRunner::SampleHandling(bool Spin,bool Scope)
{
    bHandlingInput=true;
    Spin=Spin && !ReloadEnd && !RelayWeaponSlot && RelayRole==Relay::Weaver;
    Scope=Scope && !ReloadEnd && RelayRole==Relay::Kite;
    if(Spin==bLocalSpin && Scope==bLocalScope) return;
    bLocalSpin=Spin;
    bLocalScope=Scope;
    ServerHandling(Spin,Scope);
}
float ARelayRunner::SpinFraction() const
{
    return SpinStart<0?0.f:FMath::Clamp((ClockFor(*this)-SpinStart)/Relay::SpinSeconds,0.f,1.f);
}
float ARelayRunner::FocusFraction() const
{
    return ScopeStart<0?0.f:FMath::Clamp((ClockFor(*this)-ScopeStart)/1.45f,0.f,1.f);
}
float ARelayRunner::CarryScale() const
{
    if(SpinStart>=0 && RelayRole==Relay::Weaver) return .62f;
    return ScopeStart>=0 && RelayRole==Relay::Kite?.48f:1.f;
}
int32 ARelayRunner::RifleDamage(bool Head) const
{
    return (Head?Relay::KiteHeadDamage:62)+FMath::RoundToInt(FocusFraction()*(Head?95.f:48.f));
}

bool ARelayRunner::CanPredictShot(bool Alternate)
{
    if(ReloadEnd>0) return false;
    if(ClipSize() && !Loaded()) return false;
    return RelayRole!=Relay::Weaver || RelayWeaponSlot || Alternate || SpinFraction()>=1.f;
}
bool ARelayRunner::SpendRound(bool Alternate)
{
    if(!HasAuthority() || ReloadEnd || bFeigning) return false;
    if(!ClipSize()) return true;
    int32& Ammo=RelayWeaponSlot?Backup:Magazine;
    if(Ammo<=0){
        if(Spare()>0) ServerReloadKit();
        else if(Scorecard() && Scorecard()->IsABot() && HasSecondaryWeapon() && (!RelayWeaponSlot || Magazine>0))
            ServerSelectWeaponSlot(1-RelayWeaponSlot);
        return false;
    }
    if(RelayRole==Relay::Weaver && !RelayWeaponSlot && !Alternate){
        if(Scorecard() && Scorecard()->IsABot()){
            SpinRelease=ClockFor(*this)+.9;
            if(SpinStart<0) ServerHandling(true,false);
        }
        if(SpinFraction()<1.f) return false;
    }
    --Ammo;

    ForceNetUpdate();
    return true;
}

void ARelayRunner::UpdateKit(float Dt)
{
    if(!bHandlingInput && (bLocalSpin || bLocalScope)) SampleHandling(false,false);
    if(!HasAuthority()) return;
    if(!LiveKit(*this)){
        ReloadEnd=0;
        SpinStart=ScopeStart=-1;
        return;
    }
    const float Now=ClockFor(*this);
    if(SpinStart>=0 && Scorecard() && Scorecard()->IsABot() && Now>=SpinRelease) ServerHandling(false,false);
    if(ReloadEnd>0 && Now>=ReloadEnd){
        int32& Ammo=RelayWeaponSlot?Backup:Magazine;
        int32& Stock=RelayWeaponSlot?BackupReserve:Reserve;
        const int32 Added=FMath::Clamp(ClipSize()-Ammo,0,Stock);
        Ammo+=Added;
        Stock-=Added;
        ReloadEnd=0;
        ForceNetUpdate();
    }
    if(!Loaded() && Spare()>0 && !ReloadEnd && !bFeigning) ServerReloadKit();
}
