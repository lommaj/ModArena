#include "UI/ArenaUIStyle.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectGlobals.h"

const FArenaUIPalette& FArenaUIPalette::Get(bool bHighContrast)
{
    static const FArenaUIPalette Standard = {
        FLinearColor(0.025f, 0.035f, 0.050f, 0.72f), // Backdrop
        FLinearColor(0.045f, 0.062f, 0.088f, 0.92f), // Surface
        FLinearColor(0.080f, 0.115f, 0.155f, 0.96f), // SurfaceHover
        FLinearColor(0.065f, 0.195f, 0.185f, 0.96f), // SurfaceSelected
        FLinearColor(0.180f, 0.250f, 0.330f, 0.85f), // Border
        FLinearColor(0.160f, 0.910f, 0.740f, 1.00f), // Accent (Mint)
        FLinearColor(0.160f, 0.910f, 0.740f, 0.22f), // AccentSoft
        FLinearColor(0.950f, 0.970f, 0.990f, 1.00f), // TextPrimary
        FLinearColor(0.620f, 0.710f, 0.800f, 1.00f), // TextMuted
        FLinearColor(0.980f, 0.740f, 0.220f, 1.00f), // Warning (Amber)
        FLinearColor(0.960f, 0.300f, 0.270f, 1.00f), // Danger (Coral)
        FLinearColor(0.950f, 0.320f, 0.280f, 1.00f), // TeamRed
        FLinearColor(0.240f, 0.680f, 0.980f, 1.00f), // TeamBlue
    };

    static const FArenaUIPalette HighContrast = {
        FLinearColor(0.000f, 0.000f, 0.000f, 0.92f), // Backdrop
        FLinearColor(0.015f, 0.015f, 0.020f, 0.98f), // Surface
        FLinearColor(0.100f, 0.100f, 0.130f, 1.00f), // SurfaceHover
        FLinearColor(0.000f, 0.280f, 0.220f, 1.00f), // SurfaceSelected
        FLinearColor(1.000f, 1.000f, 1.000f, 1.00f), // Border
        FLinearColor(0.320f, 1.000f, 0.820f, 1.00f), // Accent
        FLinearColor(0.320f, 1.000f, 0.820f, 0.35f), // AccentSoft
        FLinearColor(1.000f, 1.000f, 1.000f, 1.00f), // TextPrimary
        FLinearColor(0.860f, 0.900f, 0.950f, 1.00f), // TextMuted
        FLinearColor(1.000f, 0.860f, 0.180f, 1.00f), // Warning
        FLinearColor(1.000f, 0.380f, 0.340f, 1.00f), // Danger
        FLinearColor(1.000f, 0.360f, 0.320f, 1.00f), // TeamRed
        FLinearColor(0.340f, 0.780f, 1.000f, 1.00f), // TeamBlue
    };

    return bHighContrast ? HighContrast : Standard;
}

float FArenaUIPalette::RelativeLuminance(const FLinearColor& C)
{
    // FLinearColor is already linear-light RGB in Unreal Engine.
    return 0.2126f * FMath::Clamp(C.R, 0.f, 1.f)
         + 0.7152f * FMath::Clamp(C.G, 0.f, 1.f)
         + 0.0722f * FMath::Clamp(C.B, 0.f, 1.f);
}

float FArenaUIPalette::ContrastRatio(const FLinearColor& A, const FLinearColor& B)
{
    const float LA = RelativeLuminance(A);
    const float LB = RelativeLuminance(B);
    const float Lighter = FMath::Max(LA, LB);
    const float Darker = FMath::Min(LA, LB);
    return (Lighter + 0.05f) / (Darker + 0.05f);
}

FString FArenaUIStyle::FontFilePath(EArenaFontRole Role)
{
    const FString Dir = FPaths::EngineContentDir() / TEXT("Slate/Fonts");
    switch (Role)
    {
    case EArenaFontRole::Title:   return Dir / TEXT("Roboto-Black.ttf");
    case EArenaFontRole::Heading: return Dir / TEXT("Roboto-BoldCondensed.ttf");
    case EArenaFontRole::Mono:    return Dir / TEXT("DroidSansMono.ttf");
    case EArenaFontRole::Body:
    default:                      return Dir / TEXT("Roboto-Medium.ttf");
    }
}

FSlateFontInfo FArenaUIStyle::Font(EArenaFontRole Role, float Size)
{
    const FString Path = FontFilePath(Role);
    const float ClampedSize = FMath::Clamp(Size, 8.f, 96.f);
    if (FPaths::FileExists(Path))
    {
        static TSharedPtr<const FCompositeFont> CachedFonts[4];
        const int32 Slot = FMath::Clamp(static_cast<int32>(Role), 0, 3);
        if (!CachedFonts[Slot].IsValid())
        {
            CachedFonts[Slot] = MakeShared<FStandaloneCompositeFont>(
                NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        }
        return FSlateFontInfo(CachedFonts[Slot], ClampedSize);
    }
    const FName FallbackName = (Role == EArenaFontRole::Title || Role == EArenaFontRole::Heading)
        ? FName(TEXT("Bold"))
        : (Role == EArenaFontRole::Mono ? FName(TEXT("Mono")) : FName(TEXT("Regular")));
    return FCoreStyle::GetDefaultFontStyle(FallbackName, FMath::RoundToInt(ClampedSize));
}

UFont* FArenaUIStyle::CanvasFont()
{
    static TWeakObjectPtr<UFont> CachedRoboto;
    if (!CachedRoboto.IsValid() && !IsGarbageCollecting())
    {
        CachedRoboto = FindObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
        if (!CachedRoboto.IsValid())
        {
            CachedRoboto = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
        }
    }
    if (CachedRoboto.IsValid())
    {
        return CachedRoboto.Get();
    }
    return GEngine ? GEngine->GetMediumFont() : nullptr;
}

float FArenaUIStyle::ComputeDpiScale(const FVector2D& ViewportSize)
{
    if (ViewportSize.X <= 1.f || ViewportSize.Y <= 1.f)
    {
        return 1.f;
    }
    // Base reference 1440x810 matching ModArena's aspect-safe layout while scaling cleanly to 4:3, 16:9, 21:9, and 4K.
    const float ScaleX = static_cast<float>(ViewportSize.X) / 1440.f;
    const float ScaleY = static_cast<float>(ViewportSize.Y) / 810.f;
    return FMath::Clamp(FMath::Min(ScaleX, ScaleY), 0.70f, 2.75f);
}
