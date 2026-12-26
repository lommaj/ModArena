#include "RelayMenu.h"
#include "../Fortress.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

bool ARelayRunner::MiddleOpensRoles() const
{
    static const TArray<FKey> Actions=FArenaBindings::Actions();
    for(FKey Default:Actions) if(Bindings.Key(Default)==EKeys::MiddleMouseButton) return false;
    return true;
}

bool ARelayRunner::WaitingForRole() const
{
    if(RoleRequest==INDEX_NONE || GetWorld()->GetTimeSeconds()>=RolePendingUntil) return false;
    if(DeniedRole==RelayRole && DeniedUntil>GetWorld()->GetTimeSeconds()) return false;
    return RoleRequest==RelayMenu::Support?SupportReady():RoleRequest!=RelayRole;
}

void ARelayRunner::RoleAction(int32 Action)
{
    if(WaitingForRole()) return;
    if(Action==RelayMenu::Support){
        if(!SupportReady()) return;
    }else if(Action<0 || Action>=Relay::Count || Action==RelayRole) return;
    RoleRequest=Action;
    RolePendingUntil=GetWorld()->GetTimeSeconds()+2.f;
    DeniedUntil=0;
    if(Action==RelayMenu::Support) ServerSupport();
    else SelectRole(uint8(Action));
}

bool ARelayRunner::ConversionInput(APlayerController* PC,AArenaState* State)
{
    if(RoleRequest!=INDEX_NONE && !WaitingForRole()) RoleRequest=INDEX_NONE;
    const auto Press=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    const bool Held=PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::RightMouseButton);
    if(!Held) bRoleRelease=false;
    const auto Close=[&](){
        bRoleMenu=false;
        RoleHover=INDEX_NONE;
        bRoleRelease=Held;
        SetFrontFocus(false);
    };
    const bool Allowed=State && State->Ready && !State->bLobbyOpen && !State->FreeRun &&
        State->Warmup<=0 && State->Winner<0 && !State->ReturnVote.Active() && State->Notice.IsEmpty() &&
        !bMenu && !bTypingChat && !bFrontTravel && !bResultsFocus && !bListingMissing && SettingsTimer<=0 &&
        Health>0 && !Frozen && Scorecard() && (Scorecard()->Team==0 || Scorecard()->Team==1) &&
        FFortressMap::IsFortressLayout(State->Layout);
    const FKey Board=Bindings.Key(EKeys::Tab);
    const bool Standings=PC->IsInputKeyDown(Board) &&
        !(bRoleMenu && (Board==EKeys::LeftMouseButton || Board==EKeys::RightMouseButton));
    if(!Allowed || Standings){
        if(bRoleMenu) Close();
        // Higher priority screens still get their keys. ConsumePlayInput guards
        // gameplay even when the board or a vote stays up during a held click.
        return false;
    }
    if(bRoleRelease) return false;
    const bool Cancel=Press(EKeys::Escape) || Press(EKeys::F10);
    const bool Toggle=Press(EKeys::C) || (Press(EKeys::MiddleMouseButton) && MiddleOpensRoles());
    if(!bRoleMenu){
        if(!Toggle || Cancel || bFrontFocus) return false;
        bRoleMenu=true;
        RoleHover=INDEX_NONE;
        RoleSelected=RelayRole;
        SetFrontFocus(true);
        return true;
    }
    if(Cancel || Toggle || Press(EKeys::RightMouseButton)){
        Close();
        return true;
    }
    int32 Width=0,Height=0;
    float X=0,Y=0;
    PC->GetViewportSize(Width,Height);
    bool Pointer=PC->GetMousePosition(X,Y);
#if WITH_EDITOR
    if(ProofPointer.IsSet()){
        X=ProofPointer.GetValue().X;
        Y=ProofPointer.GetValue().Y;
        Width=ProofViewport.X;
        Height=ProofViewport.Y;
        Pointer=true;
    }
#endif
    RoleHover=Pointer?RelayMenu::Hit(Width,Height,X,Y):INDEX_NONE;
    if(RoleHover!=INDEX_NONE) RoleSelected=RoleHover;
    const bool NavUp=Press(EKeys::Up) || Press(EKeys::W) || Press(EKeys::Gamepad_DPad_Up);
    const bool NavDown=Press(EKeys::Down) || Press(EKeys::S) || Press(EKeys::Gamepad_DPad_Down);
    const bool NavLeft=Press(EKeys::Left) || Press(EKeys::A) || Press(EKeys::Gamepad_DPad_Left);
    const bool NavRight=Press(EKeys::Right) || Press(EKeys::D) || Press(EKeys::Gamepad_DPad_Right);
    const bool bConfirm=Press(EKeys::Enter) || Press(EKeys::SpaceBar) || Press(EKeys::Gamepad_FaceButton_Bottom);
    const int32 Total=RelayMenu::Close+1;
    if(NavUp || NavLeft){
        RoleSelected=(RoleSelected+Total-1)%Total;
    }else if(NavDown || NavRight){
        RoleSelected=(RoleSelected+1)%Total;
    }
    if(bConfirm){
        if(RoleSelected==RelayMenu::Close) Close();
        else RoleAction(RoleSelected);
    }else if(Press(EKeys::LeftMouseButton)){
        if(RoleHover==RelayMenu::Close) Close();
        else RoleAction(RoleHover);
    }else if(Press(Bindings.Key(EKeys::E))) RoleAction(RelayMenu::Support);
    else for(int32 I=0;I<Relay::Count;++I){
        if(Press(Bindings.Key(RelayMenu::Key(I)))){RoleAction(I);break;}
    }
    return true;
}
