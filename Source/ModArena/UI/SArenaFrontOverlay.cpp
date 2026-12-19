#include "UI/SArenaFrontOverlay.h"
#include "UI/ArenaUIStyle.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaRunner.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SArenaFrontOverlay::Construct(const FArguments& InArgs)
{
    Runner = InArgs._Runner;

    ChildSlot
    [
        SNew(SDPIScaler)
        .DPIScale(this, &SArenaFrontOverlay::GetCurrentDpiScale)
        [
            SNew(SOverlay)
            .Visibility(this, &SArenaFrontOverlay::GetOverlayVisibility)

            // Top quick-navigation ribbon (Slate buttons with Roboto typography & hover states)
            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Top)
            .Padding(FMargin(0.f, 10.f, 0.f, 0.f))
            [
                SNew(SBorder)
                .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor_Lambda([this]() { return FArenaUIPalette::Get(IsHighContrast()).Surface; })
                .Padding(FMargin(10.f, 5.f))
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .VAlign(VAlign_Center)
                    .Padding(FMargin(4.f, 0.f, 14.f, 0.f))
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("MODARENA")))
                        .Font(FArenaUIStyle::TitleFont(15.f))
                        .ColorAndOpacity_Lambda([this]() { return FArenaUIPalette::Get(IsHighContrast()).Accent; })
                    ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("PLAY")), 0) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("MODS")), 6) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("HOST")), 4) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("JOIN")), 5) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("SETTINGS")), 1) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("CONTROLS")), 10) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ BuildNavTab(FText::FromString(TEXT("PROFILE")), 7) ]
                ]
            ]

            // Real Slate SEditableTextBox modal for Join Server addresses & Mod GitHub URLs
            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SBorder)
                .Visibility(this, &SArenaFrontOverlay::GetTextModalVisibility)
                .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor_Lambda([this]() { return FArenaUIPalette::Get(IsHighContrast()).Border; })
                .Padding(FMargin(2.f))
                [
                    SNew(SBorder)
                    .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .BorderBackgroundColor_Lambda([this]() { return FArenaUIPalette::Get(IsHighContrast()).Surface; })
                    .Padding(FMargin(20.f, 16.f))
                    [
                        SNew(SBox)
                        .MinDesiredWidth(520.f)
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .Padding(0.f, 0.f, 0.f, 6.f)
                            [
                                SNew(STextBlock)
                                .Text(this, &SArenaFrontOverlay::GetModalTitle)
                                .Font(FArenaUIStyle::HeadingFont(18.f))
                                .ColorAndOpacity_Lambda([this]() { return FArenaUIPalette::Get(IsHighContrast()).Accent; })
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .Padding(0.f, 0.f, 0.f, 10.f)
                            [
                                SNew(STextBlock)
                                .Text(this, &SArenaFrontOverlay::GetModalHint)
                                .Font(FArenaUIStyle::BodyFont(12.f))
                                .ColorAndOpacity_Lambda([this]() { return FArenaUIPalette::Get(IsHighContrast()).TextMuted; })
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .Padding(0.f, 0.f, 0.f, 12.f)
                            [
                                SAssignNew(TextInputBox, SEditableTextBox)
                                .Font(FArenaUIStyle::MonoFont(14.f))
                                .HintText(FText::FromString(TEXT("192.168.1.20:7777  or  https://github.com/...")))
                                .OnTextChanged(this, &SArenaFrontOverlay::OnTextChanged)
                                .OnTextCommitted(this, &SArenaFrontOverlay::OnTextCommitted)
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1.f)
                                + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
                                [
                                    SNew(SButton)
                                    .OnClicked(this, &SArenaFrontOverlay::OnCancelClicked)
                                    [
                                        SNew(STextBlock)
                                        .Text(FText::FromString(TEXT("CANCEL (ESC)")))
                                        .Font(FArenaUIStyle::HeadingFont(13.f))
                                    ]
                                ]
                                + SHorizontalBox::Slot().AutoWidth()
                                [
                                    SNew(SButton)
                                    .OnClicked(this, &SArenaFrontOverlay::OnCommitClicked)
                                    [
                                        SNew(STextBlock)
                                        .Text(FText::FromString(TEXT("APPLY (ENTER)")))
                                        .Font(FArenaUIStyle::HeadingFont(13.f))
                                    ]
                                ]
                            ]
                        ]
                    ]
                ]
            ]
        ]
    ];
}

void SArenaFrontOverlay::SetRunner(AArenaRunner* InRunner)
{
    Runner = InRunner;
}

void SArenaFrontOverlay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    const bool bTypingNow = Runner.IsValid() && Runner->bTypingFrontText && IsOverlayActive();
    if (bTypingNow && !bWasTypingModalOpen && TextInputBox.IsValid())
    {
        TextInputBox->SetText(FText::FromString(Runner->FrontTextDraft));
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication::Get().SetKeyboardFocus(TextInputBox, EFocusCause::SetDirectly);
        }
    }
    bWasTypingModalOpen = bTypingNow;
}

bool SArenaFrontOverlay::IsOverlayActive() const
{
    if (!Runner.IsValid()) return false;
    const UWorld* World = Runner->GetWorld();
    const AArenaState* State = World ? World->GetGameState<AArenaState>() : nullptr;
    if (!State) return false;
    return (State->bLobbyOpen || Runner->bMenu) && !Runner->bFrontTravel;
}

bool SArenaFrontOverlay::IsHighContrast() const
{
    return Runner.IsValid() && Runner->bContrast;
}

EVisibility SArenaFrontOverlay::GetOverlayVisibility() const
{
    return IsOverlayActive() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SArenaFrontOverlay::GetTextModalVisibility() const
{
    return (IsOverlayActive() && Runner.IsValid() && Runner->bTypingFrontText)
        ? EVisibility::Visible
        : EVisibility::Collapsed;
}

float SArenaFrontOverlay::GetCurrentDpiScale() const
{
    if (GEngine && GEngine->GameViewport)
    {
        FVector2D Size = FVector2D::ZeroVector;
        GEngine->GameViewport->GetViewportSize(Size);
        if (Size.X > 1.f && Size.Y > 1.f)
        {
            return FArenaUIStyle::ComputeDpiScale(Size);
        }
    }
    return 1.f;
}

FText SArenaFrontOverlay::GetModalTitle() const
{
    if (Runner.IsValid() && Runner->FrontPage == 6)
    {
        return FText::FromString(TEXT("ENTER COMMUNITY MOD URL"));
    }
    return FText::FromString(TEXT("ENTER SERVER ADDRESS"));
}

FText SArenaFrontOverlay::GetModalHint() const
{
    if (Runner.IsValid() && Runner->FrontPage == 6)
    {
        return FText::FromString(TEXT("Paste a GitHub repository URL or release manifest link. Press Enter to verify."));
    }
    return FText::FromString(TEXT("Supports IPv4:Port, hostname:Port, or [IPv6]:Port. Press Enter to apply or Esc to cancel."));
}

TSharedRef<SWidget> SArenaFrontOverlay::BuildNavTab(const FText& Label, int32 TargetPage)
{
    return SNew(SButton)
        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
        .ContentPadding(FMargin(10.f, 4.f))
        .OnClicked(this, &SArenaFrontOverlay::OnTabClicked, TargetPage)
        [
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor_Lambda([this, TargetPage]()
            {
                const auto& Pal = FArenaUIPalette::Get(IsHighContrast());
                const bool bActive = Runner.IsValid() && Runner->FrontPage == TargetPage;
                return bActive ? Pal.SurfaceSelected : Pal.SurfaceHover;
            })
            .Padding(FMargin(8.f, 3.f))
            [
                SNew(STextBlock)
                .Text(Label)
                .Font(FArenaUIStyle::HeadingFont(13.f))
                .ColorAndOpacity_Lambda([this, TargetPage]()
                {
                    const auto& Pal = FArenaUIPalette::Get(IsHighContrast());
                    const bool bActive = Runner.IsValid() && Runner->FrontPage == TargetPage;
                    return bActive ? Pal.Accent : Pal.TextPrimary;
                })
            ]
        ];
}

FReply SArenaFrontOverlay::OnTabClicked(int32 TargetPage)
{
    if (Runner.IsValid())
    {
        Runner->OpenFrontPage(TargetPage);
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

void SArenaFrontOverlay::OnTextChanged(const FText& NewText)
{
    if (Runner.IsValid() && Runner->bTypingFrontText)
    {
        Runner->FrontTextDraft = NewText.ToString().Left(160);
    }
}

void SArenaFrontOverlay::OnTextCommitted(const FText& NewText, ETextCommit::Type CommitType)
{
    if (!Runner.IsValid()) return;
    if (CommitType == ETextCommit::OnEnter)
    {
        Runner->CommitFrontTextDraft(NewText.ToString());
    }
    else if (CommitType == ETextCommit::OnCleared)
    {
        Runner->CancelFrontTextDraft();
    }
}

FReply SArenaFrontOverlay::OnCommitClicked()
{
    if (Runner.IsValid() && TextInputBox.IsValid())
    {
        Runner->CommitFrontTextDraft(TextInputBox->GetText().ToString());
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

FReply SArenaFrontOverlay::OnCancelClicked()
{
    if (Runner.IsValid())
    {
        Runner->CancelFrontTextDraft();
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaSlateUITest,
    "ModArena.Arch.SlateUI",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaSlateUITest::RunTest(const FString&)
{
    // 1. Deliberate open-source font family files exist and construct valid FSlateFontInfo.
    const EArenaFontRole Roles[] = {
        EArenaFontRole::Title, EArenaFontRole::Heading, EArenaFontRole::Body, EArenaFontRole::Mono
    };
    for (EArenaFontRole Role : Roles)
    {
        const FString Path = FArenaUIStyle::FontFilePath(Role);
        TestTrue(FString::Printf(TEXT("Font file exists: %s"), *Path), FPaths::FileExists(Path));
        const FSlateFontInfo Info = FArenaUIStyle::Font(Role, 16.f);
        TestTrue(TEXT("Font info has valid size"), Info.Size >= 12.f);
    }
    TestNotNull(TEXT("Unified CanvasFont resolves"), FArenaUIStyle::CanvasFont());

    // 2. Responsive DPI scaling across 4:3, 16:9, 21:9, and 4K viewports.
    const float S43   = FArenaUIStyle::ComputeDpiScale(FVector2D(1024.f, 768.f));
    const float S169  = FArenaUIStyle::ComputeDpiScale(FVector2D(1920.f, 1080.f));
    const float S219  = FArenaUIStyle::ComputeDpiScale(FVector2D(2560.f, 1080.f));
    const float S4K   = FArenaUIStyle::ComputeDpiScale(FVector2D(3840.f, 2160.f));
    TestTrue(TEXT("4:3 DPI scale clamped >= 0.70"), S43 >= 0.70f && S43 <= 1.0f);
    TestTrue(TEXT("16:9 1080p DPI scale ~1.33"), FMath::IsNearlyEqual(S169, 1.333f, 0.02f));
    TestTrue(TEXT("21:9 ultrawide preserves vertical scale"), FMath::IsNearlyEqual(S219, S169, 0.01f));
    TestTrue(TEXT("4K scales up cleanly"), S4K > S169 && S4K <= 2.75f);

    // 3. Standard and High-Contrast palettes achieve strong WCAG AAA contrast ratios (>= 7:1).
    const auto& Std = FArenaUIPalette::Get(false);
    const auto& HC  = FArenaUIPalette::Get(true);
    TestTrue(TEXT("Standard primary text contrast >= 7:1"),
        FArenaUIPalette::ContrastRatio(Std.TextPrimary, Std.Surface) >= 7.0f);
    TestTrue(TEXT("High-Contrast primary text contrast >= 14:1"),
        FArenaUIPalette::ContrastRatio(HC.TextPrimary, HC.Surface) >= 14.0f);
    TestTrue(TEXT("High-Contrast accent contrast >= 10:1"),
        FArenaUIPalette::ContrastRatio(HC.Accent, HC.Surface) >= 10.0f);

    // 4. Real SArenaFrontOverlay Slate widget constructs cleanly with SEditableTextBox and SDPIScaler.
    if (FSlateApplication::IsInitialized())
    {
        TSharedRef<SArenaFrontOverlay> Widget = SNew(SArenaFrontOverlay);
        TestTrue(TEXT("SArenaFrontOverlay constructed"), Widget->GetChildren() != nullptr);
    }
    return true;
}
#endif
