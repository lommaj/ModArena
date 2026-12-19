#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AArenaRunner;
class SEditableTextBox;

/**
 * Interactive Slate overlay mounted on UGameViewportClient during live gameplay.
 * Provides DPI-scaled top navigation chrome, real SEditableTextBox entry for
 * Join server addresses and Mod URLs, smooth hover/focus states, and Standard/
 * High-Contrast typography using Roboto & DroidSansMono.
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

    TSharedRef<SWidget> BuildNavTab(const FText& Label, int32 TargetPage);
    FReply OnTabClicked(int32 TargetPage);
    void OnTextChanged(const FText& NewText);
    void OnTextCommitted(const FText& NewText, ETextCommit::Type CommitType);
    FReply OnCommitClicked();
    FReply OnCancelClicked();
};
