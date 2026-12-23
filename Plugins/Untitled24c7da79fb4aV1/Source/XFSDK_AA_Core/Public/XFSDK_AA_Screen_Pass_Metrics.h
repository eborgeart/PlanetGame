// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct XFSDK_AA_Screen_Pass_Metrics_View_Metrics
{
	FIntRect OriginalViewRect = FIntRect();
	FIntRect ViewRect = FIntRect();
	FIntPoint TextureExtent = FIntPoint(0, 0);
	FIntPoint ViewOffset = FIntPoint(0, 0);
	FIntPoint ViewSize = FIntPoint(0, 0);

	FVector4f TextureMetrics = FVector4f(0, 0, 0, 0);
	FVector4f ViewRectMinAndSize = FVector4f(0, 0, 0, 0);
	FVector4f ViewRectMinMax = FVector4f(0, 0, 0, 0);
	FVector4f ViewportUVClamp = FVector4f(0, 0, 0, 0);

	bool IsValid() const
	{
		return TextureExtent.X > 0 && TextureExtent.Y > 0 && ViewRect.Width() > 0 && ViewRect.Height() > 0;
	}
};

FORCEINLINE bool XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Extent(const FIntPoint& Extent)
{
	return Extent.X > 0 && Extent.Y > 0;
}

FORCEINLINE bool XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Rect(const FIntRect& Rect)
{
	return Rect.Width() > 0 && Rect.Height() > 0;
}

FORCEINLINE FIntRect XFSDK_AA_Screen_Pass_Metrics_Make_Texture_Rect(const FIntPoint& TextureExtent)
{
	return FIntRect(0, 0, TextureExtent.X, TextureExtent.Y);
}

FORCEINLINE FIntRect XFSDK_AA_Screen_Pass_Metrics_Clamp_View_Rect_To_Texture(const FIntRect& ViewRect, const FIntPoint& TextureExtent)
{
	const FIntRect TextureRect = XFSDK_AA_Screen_Pass_Metrics_Make_Texture_Rect(TextureExtent);

	return FIntRect(
	    FMath::Max(ViewRect.Min.X, TextureRect.Min.X),
	    FMath::Max(ViewRect.Min.Y, TextureRect.Min.Y),
	    FMath::Min(ViewRect.Max.X, TextureRect.Max.X),
	    FMath::Min(ViewRect.Max.Y, TextureRect.Max.Y));
}

FORCEINLINE FVector4f XFSDK_AA_Screen_Pass_Metrics_Make_Texture_Metrics(const FIntPoint& TextureExtent)
{
	check(XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Extent(TextureExtent));

	const float Width = static_cast<float>(TextureExtent.X);
	const float Height = static_cast<float>(TextureExtent.Y);

	return FVector4f(1.0f / Width, 1.0f / Height, Width, Height);
}

FORCEINLINE FVector4f XFSDK_AA_Screen_Pass_Metrics_Make_View_Rect_Min_And_Size(const FIntRect& ViewRect)
{
	check(XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Rect(ViewRect));

	return FVector4f(
	    static_cast<float>(ViewRect.Min.X),
	    static_cast<float>(ViewRect.Min.Y),
	    static_cast<float>(ViewRect.Width()),
	    static_cast<float>(ViewRect.Height()));
}

FORCEINLINE FVector4f XFSDK_AA_Screen_Pass_Metrics_Make_View_Rect_Min_Max(const FIntRect& ViewRect)
{
	check(XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Rect(ViewRect));

	return FVector4f(
	    static_cast<float>(ViewRect.Min.X),
	    static_cast<float>(ViewRect.Min.Y),
	    static_cast<float>(ViewRect.Max.X),
	    static_cast<float>(ViewRect.Max.Y));
}

FORCEINLINE FVector4f XFSDK_AA_Screen_Pass_Metrics_Make_Viewport_UV_Clamp(const FIntRect& ViewRect, const FIntPoint& TextureExtent)
{
	check(XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Rect(ViewRect));
	check(XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Extent(TextureExtent));

	const float Width = static_cast<float>(TextureExtent.X);
	const float Height = static_cast<float>(TextureExtent.Y);

	return FVector4f(
	    (static_cast<float>(ViewRect.Min.X) + 0.5f) / Width,
	    (static_cast<float>(ViewRect.Min.Y) + 0.5f) / Height,
	    (static_cast<float>(ViewRect.Max.X) - 0.5f) / Width,
	    (static_cast<float>(ViewRect.Max.Y) - 0.5f) / Height);
}

FORCEINLINE bool XFSDK_AA_Screen_Pass_Metrics_Try_Make_View_Metrics(const FIntRect& InViewRect, const FIntPoint& TextureExtent, XFSDK_AA_Screen_Pass_Metrics_View_Metrics& OutMetrics)
{
	OutMetrics = XFSDK_AA_Screen_Pass_Metrics_View_Metrics();

	if (!XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Extent(TextureExtent))
		return false;

	const FIntRect ClampedViewRect = XFSDK_AA_Screen_Pass_Metrics_Clamp_View_Rect_To_Texture(InViewRect, TextureExtent);

	if (!XFSDK_AA_Screen_Pass_Metrics_Is_Positive_Rect(ClampedViewRect))
		return false;

	OutMetrics.OriginalViewRect = InViewRect;
	OutMetrics.ViewRect = ClampedViewRect;
	OutMetrics.TextureExtent = TextureExtent;
	OutMetrics.ViewOffset = ClampedViewRect.Min;
	OutMetrics.ViewSize = ClampedViewRect.Size();
	OutMetrics.TextureMetrics = XFSDK_AA_Screen_Pass_Metrics_Make_Texture_Metrics(TextureExtent);
	OutMetrics.ViewRectMinAndSize = XFSDK_AA_Screen_Pass_Metrics_Make_View_Rect_Min_And_Size(ClampedViewRect);
	OutMetrics.ViewRectMinMax = XFSDK_AA_Screen_Pass_Metrics_Make_View_Rect_Min_Max(ClampedViewRect);
	OutMetrics.ViewportUVClamp = XFSDK_AA_Screen_Pass_Metrics_Make_Viewport_UV_Clamp(ClampedViewRect, TextureExtent);

	return true;
}

FORCEINLINE XFSDK_AA_Screen_Pass_Metrics_View_Metrics XFSDK_AA_Screen_Pass_Metrics_Make_View_Metrics_Checked(const FIntRect& InViewRect, const FIntPoint& TextureExtent)
{
	XFSDK_AA_Screen_Pass_Metrics_View_Metrics Metrics;

	const bool bValid = XFSDK_AA_Screen_Pass_Metrics_Try_Make_View_Metrics(InViewRect, TextureExtent, Metrics);

	check(bValid);

	return Metrics;
}
