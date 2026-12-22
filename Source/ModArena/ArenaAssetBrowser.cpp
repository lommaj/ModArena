#include "ArenaAssetBrowser.h"
#include "ArenaAssetPreview.h"
#include "UI/ArenaUIStyle.h"
#include "Core/ArenaRunner.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace ArenaAssetBrowser
{
using FItem = TSharedPtr<FArenaAssetEntry>;
using FOption = TSharedPtr<FString>;
using FCombo = SComboBox<FOption>;

static const FSlateBrush* White()
{
    return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
}

static TSharedRef<STextBlock> Label(const FString& Value, const FSlateFontInfo& Font, FLinearColor Color)
{
    return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font).ColorAndOpacity(Color)
        .OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}

static FString DisplayType(const FString& Type)
{
    if (Type == TEXT("WAV")) return Type;
    return FName::NameToDisplayString(Type, false);
}

static FString OpeningPath(const TArray<FItem>& Assets)
{
    // The alphabetically first entry is often an animation blueprint with no viewport.
    const FItem* Fallback = nullptr;
    for (const auto& Asset : Assets)
    {
        if (Asset->Path == TEXT("/Game/Rigs/Roster/SK_Q3_Ranger.SK_Q3_Ranger")) return Asset->Path;
        if (!Fallback && (Asset->Type == TEXT("StaticMesh") || Asset->Type == TEXT("SkeletalMesh")))
            Fallback = &Asset;
    }
    return Fallback ? (*Fallback)->Path : FString();
}

// Draw the selected resource directly. A scene capture may store zero in alpha,
// and texture assets often use that channel for data unrelated to transparency.
class SAssetStage final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SAssetStage) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, TSharedPtr<FArenaAssetPreview> InPreview)
    {
        Source = InPreview;
        SetClipping(EWidgetClipping::ClipToBounds);
    }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(200, 150); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const FVector2f Size(Geometry.GetLocalSize());
        const auto Preview = Source.Pin();
        if (!Preview || Size.X <= 0 || Size.Y <= 0) return Layer;
        if (const FSlateBrush* Brush = Preview->Brush())
        {
            const FVector2f Native(Brush->GetImageSize());
            if (Native.X > 0 && Native.Y > 0)
            {
                const FVector2f Fit = Native * FMath::Min(Size.X / Native.X, Size.Y / Native.Y);
                FSlateDrawElement::MakeBox(Elements, Layer,
                    Geometry.ToPaintGeometry(Fit, FSlateLayoutTransform((Size - Fit) * .5f)),
                    Brush, ESlateDrawEffect::IgnoreTextureAlpha);
            }
        }
        else if (Preview->CanPlay())
        {
            const float Step = Size.X * .84f / FMath::Max(1, Peaks.Num());
            const float Alpha = Preview->Playing() ? 1.f : .65f;
            for (int32 Bar = 0; Bar < Peaks.Num(); ++Bar)
            {
                const float Height = 2.f + Size.Y * .65f * Peaks[Bar];
                FSlateDrawElement::MakeBox(Elements, Layer,
                    Geometry.ToPaintGeometry(FVector2f(Step * .73f, Height),
                        FSlateLayoutTransform(FVector2f(Size.X * .08f + Bar * Step, (Size.Y - Height) * .5f))),
                    White(), ESlateDrawEffect::None, FLinearColor(.16f, .91f, .74f, Alpha));
            }
        }
        return Layer;
    }

    // Sample the actual clip once when selection changes, never during paint.
    void SetWaveform(TConstArrayView<int16> Samples)
    {
        Peaks.Reset();
        if (Samples.IsEmpty()) return;
        const int32 Count = FMath::Min(144, Samples.Num());
        Peaks.SetNumZeroed(Count);
        for (int32 I = 0; I < Samples.Num(); ++I)
        {
            float& Peak = Peaks[int32(int64(I) * Count / Samples.Num())];
            Peak = FMath::Max(Peak, FMath::Abs(float(Samples[I])) / 32768.f);
        }
    }

private:
    TArray<float> Peaks;
    TWeakPtr<FArenaAssetPreview> Source;
};

enum class EControl : uint8 { Close, Clear, Previous, Next, Copy, Spin, Out, In, Reset, Play };

class SBrowser final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SBrowser) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, UWorld* World, TArray<FArenaAssetEntry>& Entries,
        FSimpleDelegate InClose, const FString& InitialPath)
    {
        Close = MoveTemp(InClose);
        Preview = MakeShared<FArenaAssetPreview>(World);
        auto* PC = World ? World->GetFirstPlayerController() : nullptr;
        auto* Runner = PC ? Cast<AArenaRunner>(PC->GetPawn()) : nullptr;
        Colors = FArenaUIPalette::Get(Runner && Runner->bContrast);
        InitStyles();

        TSet<FString> Types, Folders;
        All.Reserve(Entries.Num());
        for (auto& Asset : Entries)
        {
            Types.Add(Asset.Type);
            FString ParentFolder = Asset.Folder;
            while (!ParentFolder.IsEmpty() && !Folders.Contains(ParentFolder))
            {
                Folders.Add(ParentFolder);
                int32 Slash;
                if (!ParentFolder.FindLastChar('/', Slash)) break;
                ParentFolder.LeftInline(Slash);
            }
            All.Add(MakeShared<FArenaAssetEntry>(MoveTemp(Asset)));
        }
        auto Populate = [](const TSet<FString>& Values, TArray<FOption>& Options)
        {
            Options.Add(MakeShared<FString>());
            TArray<FString> Sorted = Values.Array();
            Sorted.Sort();
            for (FString& Value : Sorted) Options.Add(MakeShared<FString>(MoveTemp(Value)));
        };
        Populate(Types, TypeOptions);
        Populate(Folders, FolderOptions);

        ChildSlot
        [
            SNew(SDPIScaler).DPIScale_Lambda([this] { return Scale; })
            [
                SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Background).Padding(FMargin(24, 16, 24, 24))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)[Header()]
                    + SVerticalBox::Slot().FillHeight(1)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(.34f).Padding(0, 0, 16, 0)[Inventory()]
                        + SHorizontalBox::Slot().FillWidth(.66f)[Inspector()]
                    ]
                ]
            ]
        ];
        Refilter(InitialPath.IsEmpty() ? OpeningPath(All) : InitialPath);
    }

    virtual bool SupportsKeyboardFocus() const override { return true; }

    virtual void Tick(const FGeometry& Geometry, double Now, float Delta) override
    {
        SCompoundWidget::Tick(Geometry, Now, Delta);
        // Scale in Slate units to respect both the viewport DPI and split editor windows.
        const FVector2D Size(Geometry.GetLocalSize());
        if (Size.X > 1 && Size.Y > 1)
            Scale = FMath::Clamp(float(FMath::Min(Size.X / 1400., Size.Y / 810.)), .25f, 4.f);
        if (!Current) return;
        if (IsSpinning()) Preview->Orbit(Delta * 26.f, 0);
        Preview->Tick(Delta);
        Stage->Invalidate(EInvalidateWidgetReason::Paint);
    }

    virtual FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override
    {
        const FKey Key = Event.GetKey();
        if (Key == EKeys::Escape || Key == EKeys::F8) return Act(EControl::Close);
        if (Key == EKeys::F && Event.IsControlDown())
            return FReply::Handled().SetUserFocus(Search.ToSharedRef(), EFocusCause::SetDirectly);
        if (TypeBox->IsOpen() || FolderBox->IsOpen()) return FReply::Unhandled();
        if (Key == EKeys::Down || Key == EKeys::Up)
            return Act(Key == EKeys::Down ? EControl::Next : EControl::Previous);
        if (!Search->HasKeyboardFocus() && !Search->HasFocusedDescendants())
        {
            if (Key == EKeys::Left || Key == EKeys::Right)
                return Act(Key == EKeys::Right ? EControl::Next : EControl::Previous);
        }
        return FReply::Unhandled();
    }

    virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
    {
        if (Event.GetEffectingButton() == EKeys::LeftMouseButton && Stage->IsHovered() && Preview->CanOrbit())
        {
            bSpin = false;
            return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this));
        }
        return FReply::Handled().SetUserFocus(SharedThis(this));
    }

    virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event) override
    {
        return HasMouseCapture() && Event.GetEffectingButton() == EKeys::LeftMouseButton ?
            FReply::Handled().ReleaseMouseCapture() : FReply::Handled();
    }

    virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
    {
        if (!HasMouseCapture()) return FReply::Unhandled();
        const FVector2D Delta = Event.GetCursorDelta() * (.36 / Scale);
        Preview->Orbit(float(Delta.X), float(-Delta.Y));
        return FReply::Handled();
    }

    virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& Event) override
    {
        if (Stage->IsHovered() && Preview->Brush()) Preview->Zoom(FMath::Pow(1.15f, Event.GetWheelDelta()));
        return FReply::Handled();
    }

    bool SelectPath(const FString& Path, bool bAutoSpin);
    FString SelectedPath() const { return Current ? Preview->LoadedPath() : FString(); }
    bool IsSpinning() const { return bSpin && Current && Preview->CanOrbit(); }

private:
    void InitStyles();
    TSharedRef<SWidget> Header();
    TSharedRef<SWidget> Inventory();
    TSharedRef<SWidget> Inspector();
    TSharedRef<SWidget> Filter(bool bType);
    TSharedRef<ITableRow> Row(FItem Asset, const TSharedRef<STableViewBase>& Owner);
    TSharedRef<SWidget> Button(EControl Control, FString Title, FString Hint);
    FReply Act(EControl Control);
    void Refilter(const FString& Preferred = FString());
    void Choose(FItem Item, ESelectInfo::Type);
    void SetItem(const FItem& Item);

    TSharedPtr<FArenaAssetPreview> Preview;
    FSimpleDelegate Close;
    FArenaUIPalette Colors;
    const FLinearColor Background{.008f, .014f, .024f, 1.f};
    FSlateBrush Panel;
    FButtonStyle ButtonStyle, PrimaryStyle;
    FEditableTextBoxStyle SearchStyle;
    FTableRowStyle RowStyle;
    TSharedPtr<SAssetStage> Stage;
    TArray<FItem> All, Results;
    TArray<FOption> TypeOptions, FolderOptions;
    TSharedPtr<FCombo> TypeBox, FolderBox;
    TSharedPtr<SEditableTextBox> Search;
    TSharedPtr<SListView<FItem>> List;
    FItem Current;
    FString Query, Type, Folder;
    int32 Position = INDEX_NONE;
    bool bSpin = false, bResetting = false;
    float Scale = 1.f;
    double CopiedUntil = 0.;
};

void SBrowser::InitStyles()
{
    const FLinearColor Base(.018f, .028f, .044f);
    Panel = FSlateRoundedBoxBrush(Base, 7.f, Colors.Border, 1.f);
    const FSlateRoundedBoxBrush Normal(Colors.Surface, 4.f, Colors.Border, 1.f);
    const FSlateRoundedBoxBrush Hover(Colors.SurfaceHover, 4.f, Colors.Accent, 1.f);
    const FSlateRoundedBoxBrush Selected(Colors.SurfaceSelected, 4.f, Colors.Accent, 1.f);
    ButtonStyle.SetNormal(Normal).SetHovered(Hover).SetPressed(Selected)
        .SetNormalPadding(0).SetPressedPadding(FMargin(0, 1, 0, -1));
    PrimaryStyle = ButtonStyle;
    PrimaryStyle.SetNormal(Selected);
    SearchStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
    SearchStyle.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Background, 4.f, Colors.Border, 1.f))
        .SetBackgroundImageHovered(Hover)
        .SetBackgroundImageFocused(FSlateRoundedBoxBrush(Background, 4.f, Colors.Accent, 1.f))
        .SetForegroundColor(Colors.TextPrimary).SetFocusedForegroundColor(Colors.TextPrimary)
        .SetBackgroundColor(FLinearColor::White).SetPadding(FMargin(12, 9));
    const FSlateRoundedBoxBrush Plain(Base, 2.f);
    RowStyle = FCoreStyle::Get().GetWidgetStyle<FTableRowStyle>("TableView.Row");
    RowStyle.SetEvenRowBackgroundBrush(Plain).SetOddRowBackgroundBrush(Plain)
        .SetEvenRowBackgroundHoveredBrush(Hover).SetOddRowBackgroundHoveredBrush(Hover)
        .SetActiveBrush(Selected).SetActiveHoveredBrush(Selected)
        .SetInactiveBrush(Selected).SetInactiveHoveredBrush(Selected)
        .SetTextColor(Colors.TextPrimary).SetSelectedTextColor(Colors.TextPrimary);
}

TSharedRef<SWidget> SBrowser::Button(EControl Control, FString Title, FString Hint)
{
    using C = EControl;
    const bool Primary = Control == C::Play || Control == C::Close;
    return SNew(SButton)
        .ButtonStyle(Primary ? &PrimaryStyle : &ButtonStyle)
        .HAlign(HAlign_Center).VAlign(VAlign_Center)
        .ContentPadding(FMargin(14, 8))
        .ToolTipText(FText::FromString(Hint))
        .OnClicked(this, &SBrowser::Act, Control)
        .IsEnabled_Lambda([this, Control]
        {
            if (Control == C::Close) return true;
            if (Control == C::Clear) return !Query.IsEmpty() || !Type.IsEmpty() || !Folder.IsEmpty();
            if (!Current) return false;
            if (Control == C::Previous || Control == C::Next) return Results.Num() > 1;
            return true;
        })
        .Visibility_Lambda([this, Control]
        {
            if (Control == C::Spin && (!Current || !Preview->CanOrbit())) return EVisibility::Collapsed;
            if (Control == C::Play && (!Current || !Preview->CanPlay())) return EVisibility::Collapsed;
            if ((Control == C::In || Control == C::Out || Control == C::Reset) && (!Current || !Preview->Brush()))
                return EVisibility::Collapsed;
            return EVisibility::Visible;
        })
        [
            SNew(STextBlock).Font(FArenaUIStyle::HeadingFont(13))
            .ColorAndOpacity_Lambda([this, Control, Primary]() -> FSlateColor
            {
                return Primary || (Control == C::Spin && IsSpinning()) ? Colors.Accent : Colors.TextPrimary;
            })
            .Text_Lambda([this, Control, Title]
            {
                if (Control == C::Copy && FPlatformTime::Seconds() < CopiedUntil) return FText::FromString(TEXT("Copied"));
                if (Control == C::Spin && IsSpinning()) return FText::FromString(TEXT("Stop spin"));
                if (Control == C::Play && Preview->Playing())
                    return FText::FromString(Preview->CanOrbit() ? TEXT("Pause") : TEXT("Stop"));
                return FText::FromString(Title);
            })
        ];
}

TSharedRef<SWidget> SBrowser::Header()
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [Label(TEXT("MODARENA"), FArenaUIStyle::TitleFont(22), Colors.Accent)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0)
        [Label(TEXT("/"), FArenaUIStyle::TitleFont(22), Colors.Border)]
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [Label(TEXT("Asset browser"), FArenaUIStyle::HeadingFont(21), Colors.TextPrimary)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
        [Label(TEXT("Ctrl + F   Search      /      Up & down   Browse"), FArenaUIStyle::BodyFont(11), Colors.TextMuted)]
        + SHorizontalBox::Slot().AutoWidth()
        [Button(EControl::Close, TEXT("Close    Esc"), TEXT("Return to the lobby (Esc or F8)"))];
}

TSharedRef<SWidget> SBrowser::Filter(bool bType)
{
    TArray<FOption>& Options = bType ? TypeOptions : FolderOptions;
    auto& Combo = bType ? TypeBox : FolderBox;
    const auto Caption = [bType](const FString& Value) -> FString
    {
        if (Value.IsEmpty()) return bType ? TEXT("All types") : TEXT("All folders");
        return bType ? DisplayType(Value) : Value;
    };
    return SAssignNew(Combo, FCombo)
        .OptionsSource(&Options).InitiallySelectedItem(Options[0]).MaxListHeight(340)
        .ButtonStyle(&ButtonStyle).ItemStyle(&RowStyle).ForegroundColor(Colors.TextMuted)
        .ContentPadding(FMargin(10, 8))
        .OnGenerateWidget_Lambda([Caption, Color = Colors.TextPrimary](FOption Option) -> TSharedRef<SWidget>
        {
            return SNew(SBox).Padding(FMargin(10, 7)).MaxDesiredWidth(460).ToolTipText(FText::FromString(*Option))
                [Label(Caption(*Option), FArenaUIStyle::BodyFont(12), Color)];
        })
        .OnSelectionChanged_Lambda([this, bType](FOption Option, ESelectInfo::Type)
        {
            if (!Option) return;
            (bType ? Type : Folder) = *Option;
            if (!bResetting) Refilter();
        })
        [
            SNew(STextBlock).Font(FArenaUIStyle::BodyFont(12)).ColorAndOpacity(Colors.TextPrimary)
            .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
            .Text_Lambda([this, bType, Caption]{ return FText::FromString(Caption(bType ? Type : Folder)); })
        ];
}

TSharedRef<ITableRow> SBrowser::Row(FItem Asset, const TSharedRef<STableViewBase>& Owner)
{
    return SNew(STableRow<FItem>, Owner).Style(&RowStyle).Padding(0).ToolTipText(FText::FromString(Asset->Path))
    [
        SNew(SBox).HeightOverride(59).Padding(FMargin(12, 6))
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)
            [Label(Asset->Name, FArenaUIStyle::HeadingFont(14), Colors.TextPrimary)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
                [Label(DisplayType(Asset->Type), FArenaUIStyle::BodyFont(10), Colors.Accent)]
                + SHorizontalBox::Slot().FillWidth(1)
                [Label(Asset->Folder, FArenaUIStyle::BodyFont(10), Colors.TextMuted)]
            ]
        ]
    ];
}

TSharedRef<SWidget> SBrowser::Inventory()
{
    return SNew(SBorder).BorderImage(&Panel).Padding(14)
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(Search, SEditableTextBox).Style(&SearchStyle).Font(FArenaUIStyle::BodyFont(13))
            .HintText(FText::FromString(TEXT("Search by name or path"))).SelectAllTextWhenFocused(true)
            .OnTextChanged_Lambda([this](const FText& Text)
            {
                Query = Text.ToString();
                if (!bResetting) Refilter();
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 10)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(.46f).Padding(0, 0, 8, 0)[Filter(true)]
            + SHorizontalBox::Slot().FillWidth(.54f)[Filter(false)]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [
                SNew(STextBlock).Font(FArenaUIStyle::MonoFont(11)).ColorAndOpacity(Colors.TextMuted)
                .Text_Lambda([this]{ return FText::FromString(FString::Printf(TEXT("%d of %d assets"), Results.Num(), All.Num())); })
            ]
            + SHorizontalBox::Slot().AutoWidth()[Button(EControl::Clear, TEXT("Clear filters"), TEXT("Show the entire library"))]
        ]
        + SVerticalBox::Slot().FillHeight(1)
        [
            SAssignNew(List, SListView<FItem>)
            .ListItemsSource(&Results).SelectionMode(ESelectionMode::Single)
            .OnGenerateRow(this, &SBrowser::Row).OnSelectionChanged(this, &SBrowser::Choose)
        ]
    ];
}


TSharedRef<SWidget> SBrowser::Inspector()
{
    return SNew(SBorder).BorderImage(&Panel).Padding(18)
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 12, 0)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Font(FArenaUIStyle::HeadingFont(12)).ColorAndOpacity(Colors.Accent)
                    .Text_Lambda([this]{ return Current ? FText::FromString(DisplayType(Current->Type).ToUpper()) : FText::GetEmpty(); })
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Font(FArenaUIStyle::TitleFont(20)).ColorAndOpacity(Colors.TextPrimary)
                    .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .Text_Lambda([this]{ return FText::FromString(Current ? Current->Name : FString(TEXT("No assets found"))); })
                    .ToolTipText_Lambda([this]{ return Current ? FText::FromString(Current->Name) : FText::GetEmpty(); })
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [Button(EControl::Previous, TEXT("<  Previous"), TEXT("Previous asset"))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0)
            [
                SNew(STextBlock).Font(FArenaUIStyle::MonoFont(11)).ColorAndOpacity(Colors.TextMuted)
                .Text_Lambda([this]{ return FText::FromString(FString::Printf(TEXT("%d / %d"), Position + 1, Results.Num())); })
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [Button(EControl::Next, TEXT("Next  >"), TEXT("Next asset"))]
        ]
        + SVerticalBox::Slot().FillHeight(1)
        [
            SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Background).Padding(0)
            [
                SNew(SOverlay)
                + SOverlay::Slot()
                [
                    SAssignNew(Stage, SAssetStage, Preview)
                    .Visibility_Lambda([this]{ return Current ? EVisibility::Visible : EVisibility::Collapsed; })
                    .Cursor_Lambda([this]() -> TOptional<EMouseCursor::Type>
                    {
                        if (!Preview->CanOrbit()) return EMouseCursor::Default;
                        return HasMouseCapture() ? EMouseCursor::GrabHandClosed : EMouseCursor::GrabHand;
                    })
                ]
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(30)
                [
                    SNew(STextBlock).Font(FArenaUIStyle::HeadingFont(16)).ColorAndOpacity(Colors.TextMuted)
                    .AutoWrapText(true).Justification(ETextJustify::Center)
                    .Visibility_Lambda([this]
                    {
                        return Current && (Preview->Brush() || Preview->CanPlay()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
                    })
                    .Text_Lambda([this]
                    {
                        if (Current) return FText::FromString(Preview->Status());
                        return FText::FromString(All.IsEmpty() ? TEXT("This installation has no indexed assets.") :
                            TEXT("Try another name or clear the filters."));
                    })
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 14)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [Button(EControl::Play, TEXT("Play"), TEXT("Play or stop the selected asset"))]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [Button(EControl::Spin, TEXT("Spin"), TEXT("Rotate the model automatically"))]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
            [Button(EControl::Out, TEXT("-"), TEXT("Zoom out"))]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [Button(EControl::In, TEXT("+"), TEXT("Zoom in"))]
            + SHorizontalBox::Slot().AutoWidth()
            [Button(EControl::Reset, TEXT("Reset view"), TEXT("Restore original framing and stop rotation"))]
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Right)
            [
                SNew(STextBlock).Font(FArenaUIStyle::BodyFont(11)).ColorAndOpacity(Colors.TextMuted)
                .Text_Lambda([this]
                {
                    if (!Current || !Preview->Brush()) return FText::GetEmpty();
                    return FText::FromString(Preview->CanOrbit() ? TEXT("Drag to orbit     /     Scroll to zoom") : TEXT("Scroll to zoom"));
                })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 14, 0)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
                [
                    SNew(STextBlock).Font(FArenaUIStyle::BodyFont(12)).ColorAndOpacity(Colors.TextPrimary)
                    .AutoWrapText(true)
                    .Text_Lambda([this]
                    {
                        return Current && (Preview->Brush() || Preview->CanPlay()) ?
                            FText::FromString(Preview->Status()) : FText::GetEmpty();
                    })
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Font(FArenaUIStyle::MonoFont(11)).ColorAndOpacity(Colors.TextMuted)
                    .AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Text_Lambda([this]{ return Current ? FText::FromString(Current->Path) : FText::GetEmpty(); })
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [Button(EControl::Copy, TEXT("Copy path"), TEXT("Copy the full asset path to the clipboard"))]
        ]
    ];
}

static int32 FilterAssets(const TArray<FItem>& All, const FString& Query, const FString& Type,
    const FString& Folder, const FString& Wanted, TArray<FItem>& Results)
{
    const FString Prefix = Folder + TEXT("/");
    TArray<FString> Terms;
    Query.Replace(TEXT("\\"), TEXT("/")).ParseIntoArrayWS(Terms);
    Results.Reset();
    int32 Index = 0;
    for (const auto& Item : All)
    {
        if (!Type.IsEmpty() && Item->Type != Type) continue;
        if (!Folder.IsEmpty() && Item->Folder != Folder && !Item->Folder.StartsWith(Prefix)) continue;
        if (Terms.ContainsByPredicate([&Item](const FString& Term)
            { return !Item->Name.Contains(Term) && !Item->Path.Contains(Term); })) continue;
        if (Item->Path.Equals(Wanted, ESearchCase::IgnoreCase)) Index = Results.Num();
        Results.Add(Item);
    }
    return Results.IsEmpty() ? INDEX_NONE : Index;
}

void SBrowser::Refilter(const FString& Preferred)
{
    const FString Wanted = Preferred.IsEmpty() && Current ? Current->Path : Preferred;
    const int32 Index = FilterAssets(All, Query, Type, Folder, Wanted, Results);
    List->RequestListRefresh();
    SetItem(Index == INDEX_NONE ? FItem() : Results[Index]);
}

void SBrowser::Choose(FItem Item, ESelectInfo::Type)
{
    if (Item == Current) return;
    if (!Item && !Results.IsEmpty()) return;
    Current = Item;
    Position = Results.IndexOfByKey(Item);
    CopiedUntil = 0.;
    if (Current) Preview->Select(*Current);
    else if (Preview->Playing()) Preview->TogglePlay();
    Stage->SetWaveform(Preview->AudioSamples());
}

void SBrowser::SetItem(const FItem& Item)
{
    if (!Item) List->ClearSelection();
    else
    {
        List->SetSelection(Item);
        List->RequestScrollIntoView(Item);
    }
    Choose(Item, ESelectInfo::Direct);
    Position = Results.IndexOfByKey(Item);
}

FReply SBrowser::Act(EControl Control)
{
    using C = EControl;
    switch (Control)
    {
    case C::Close:
        Close.ExecuteIfBound();
        break;
    case C::Clear:
        bResetting = true;
        Search->SetText(FText::GetEmpty());
        TypeBox->SetSelectedItem(TypeOptions[0]);
        FolderBox->SetSelectedItem(FolderOptions[0]);
        Query.Empty();
        Type.Empty();
        Folder.Empty();
        bResetting = false;
        Refilter();
        break;
    case C::Next:
    case C::Previous:
        if (!Results.IsEmpty())
            SetItem(Results[(Position + (Control == C::Next ? 1 : -1) + Results.Num()) % Results.Num()]);
        break;
    case C::Copy:
        if (Current)
        {
            FPlatformApplicationMisc::ClipboardCopy(*Current->Path);
            CopiedUntil = FPlatformTime::Seconds() + 1.5;
        }
        break;
    case C::Spin: bSpin = !bSpin; break;
    case C::In: Preview->Zoom(1.2f); break;
    case C::Out: Preview->Zoom(1.f / 1.2f); break;
    case C::Play: Preview->TogglePlay(); break;
    case C::Reset:
        bSpin = false;
        Preview->Reset();
        break;
    }
    return FReply::Handled();
}

TSharedRef<SWidget> Create(UWorld* World, TArray<FArenaAssetEntry> Entries, FSimpleDelegate OnClose, const FString& InitialPath)
{
    return SNew(SBrowser, World, Entries, OnClose, InitialPath);
}

#if !UE_BUILD_SHIPPING
bool SBrowser::SelectPath(const FString& Path, bool bAutoSpin)
{
    if (const auto* Match = Results.FindByPredicate([&Path](const FItem& Item)
        { return Item->Path.Equals(Path, ESearchCase::IgnoreCase); }))
    {
        SetItem(*Match);
        bSpin = bAutoSpin && Preview->CanOrbit();
        return true;
    }
    return false;
}

bool SelectForReview(const TSharedRef<SWidget>& Browser, const FString& Path, bool bSpin)
{
    return StaticCastSharedRef<SBrowser>(Browser)->SelectPath(Path, bSpin);
}

FString SelectedPath(const TSharedRef<SWidget>& Browser)
{
    return StaticCastSharedRef<SBrowser>(Browser)->SelectedPath();
}

bool IsSpinning(const TSharedRef<SWidget>& Browser)
{
    return StaticCastSharedRef<SBrowser>(Browser)->IsSpinning();
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBrowserFilters, "ModArena.Assets.BrowserFilters",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBrowserFilters::RunTest(const FString&)
{
    TArray<FItem> Items, Filtered;
    Items.Add(MakeShared<FArenaAssetEntry>(FArenaAssetEntry{
        TEXT("ABP_A"), TEXT("/Game/RigsOld/ABP_A.ABP_A"), TEXT("AnimBlueprint"), TEXT("RigsOld")}));
    Items.Add(MakeShared<FArenaAssetEntry>(FArenaAssetEntry{
        TEXT("SM_Wave"), TEXT("/Game/Pickups/Salt/SM_Wave.SM_Wave"), TEXT("StaticMesh"), TEXT("Pickups/Salt")}));
    TestEqual(TEXT("Default fallback is a mesh"), OpeningPath(Items), Items[1]->Path);
    Items.Add(MakeShared<FArenaAssetEntry>(FArenaAssetEntry{
        TEXT("SK_Q3_Ranger"), TEXT("/Game/Rigs/Roster/SK_Q3_Ranger.SK_Q3_Ranger"), TEXT("SkeletalMesh"), TEXT("Rigs/Roster")}));
    const FString Default = OpeningPath(Items);
    TestEqual(TEXT("Default preview is Ranger"), Default, Items[2]->Path);
    TestEqual(TEXT("Default selected in full list"), FilterAssets(Items, {}, {}, {}, Default, Filtered), 2);
    TestEqual(TEXT("Parent folder includes nested entries"), FilterAssets(Items, {}, {}, TEXT("Rigs"), Default, Filtered), 0);
    TestEqual(TEXT("Sibling prefixes excluded"), Filtered.Num(), 1);
    TestEqual(TEXT("Combined name, path, folder and type"), FilterAssets(Items, TEXT("SM_wave pickups\\salt"),
        TEXT("StaticMesh"), TEXT("Pickups/Salt"), Default, Filtered), 0);
    TestTrue(TEXT("Result is Wave"), Filtered.Num() == 1 && Filtered[0] == Items[1]);
    TestEqual(TEXT("Mismatched type"), FilterAssets(Items, TEXT("Ranger"), TEXT("StaticMesh"), {}, Default, Filtered), INDEX_NONE);
    TestTrue(TEXT("No stale results"), Filtered.IsEmpty());
    return true;
}
#endif
}
