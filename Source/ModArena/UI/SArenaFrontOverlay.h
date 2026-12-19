#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AArenaRunner;
class SEditableTextBox;

/**
 * Interactive Slate modal overlay mounted on UGameViewportClient during live gameplay.
 * Provides DPI-scaled real SEditableTextBox entry for Join server addresses and Mod URLs
 * without duplicating the front-end navigation chrome rendered by AArenaHUD.
 */
class MODARENA_API SArenaFrontOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SArenaFrontOverlay) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AArenaRunner>, Runner)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    void SetRunner(AArenaRunner* InRunner);

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    TWeakObjectPtr<AArenaRunner> Runner;
    TSharedPtr<SEditableTextBox> TextInputBox;
    bool bWasTypingModalOpen = false;

    bool IsOverlayActive() const;
    bool IsHighContrast() const;
    EVisibility GetOverlayVisibility() const;
    EVisibility GetTextModalVisibility() const;
    float GetCurrentDpiScale() const;
    FText GetModalTitle() const;
    FText GetModalHint() const;

    void OnTextChanged(const FText& NewText);
    void OnTextCommitted(const FText& NewText, ETextCommit::Type CommitType);
    FReply OnCommitClicked();
    FReply OnCancelClicked();
};
