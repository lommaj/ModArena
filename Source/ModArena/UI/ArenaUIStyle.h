#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

class UFont;

enum class EArenaFontRole : uint8
{
    Title,
    Heading,
    Body,
    Mono
};

struct MODARENA_API FArenaUIPalette
{
    FLinearColor Backdrop;
    FLinearColor Surface;
    FLinearColor SurfaceHover;
    FLinearColor SurfaceSelected;
    FLinearColor Border;
    FLinearColor Accent;
    FLinearColor AccentSoft;
    FLinearColor TextPrimary;
    FLinearColor TextMuted;
    FLinearColor Warning;
    FLinearColor Danger;
    FLinearColor TeamRed;
    FLinearColor TeamBlue;

    static const FArenaUIPalette& Get(bool bHighContrast);
    static float RelativeLuminance(const FLinearColor& C);
    static float ContrastRatio(const FLinearColor& A, const FLinearColor& B);
};

class MODARENA_API FArenaUIStyle
{
public:
    static FString FontFilePath(EArenaFontRole Role);
    static FSlateFontInfo Font(EArenaFontRole Role, float Size);
    static FSlateFontInfo TitleFont(float Size = 24.f) { return Font(EArenaFontRole::Title, Size); }
    static FSlateFontInfo HeadingFont(float Size = 16.f) { return Font(EArenaFontRole::Heading, Size); }
    static FSlateFontInfo BodyFont(float Size = 13.f) { return Font(EArenaFontRole::Body, Size); }
    static FSlateFontInfo MonoFont(float Size = 13.f) { return Font(EArenaFontRole::Mono, Size); }

    // Unified UFont accessor for HUD Canvas elements (Roboto with safe engine fallback).
    static UFont* CanvasFont();

    // Responsive DPI scale supporting 4:3 (1024x768), 16:9 (1920x1080), 21:9 (2560x1080), and 4K (3840x2160).
    static float ComputeDpiScale(const FVector2D& ViewportSize);
};
