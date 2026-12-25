// Aspecto común de los menús de Slate (provisional hasta el hito 15).
#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"

namespace ForgeUi
{
inline const FLinearColor PanelColor(0.02f, 0.035f, 0.045f, 0.86f);
inline const FLinearColor CardColor(0.09f, 0.1f, 0.1f, 0.92f);
inline const FLinearColor CardDim(0.06f, 0.065f, 0.07f, 0.8f);
inline const FLinearColor Gold(0.93f, 0.78f, 0.42f);
inline const FLinearColor TextMain(0.92f, 0.9f, 0.85f);
inline const FLinearColor TextDim(0.55f, 0.55f, 0.55f);

inline const FSlateBrush* White()
{
	static FSlateColorBrush Brush(FLinearColor::White);
	return &Brush;
}

inline FSlateFontInfo Font(int32 Size, bool bBold = false)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

inline FText Txt(const FString& S)
{
	return FText::FromString(S);
}
} // namespace ForgeUi
