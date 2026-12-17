// Kachi Wars — batched immediate-mode drawing for the HUD (Slate draw elements).
// All solid geometry (rects, chamfered panels, discs, rings, cooldown sweeps) is accumulated into ONE vertex/index buffer per
// Slate layer and submitted as a single custom-verts element per layer at Flush(); text goes through FSlateDrawElement::MakeText.
// Coordinates are in the HUD reference space (1920 x 1080 at 16:9; the geometry carries the DPI/resolution scale), so the HUD
// is resolution independent and every glyph is rasterised at the final pixel size (crisp at 900p and 1440p).
#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Geometry.h"
#include "Rendering/RenderingCommon.h"
#include "Styling/SlateBrush.h"

class FSlateWindowElementList;

namespace KWUI
{
	// PC Worth brand palette (spec §10 brand.js) + HUD colours.
	extern const FLinearColor Navy, NavyDeep, Red, DeepRed, Slate, Steel, Blue, Cyan, White, Silver, Light, Gold, Emerald,
		HpGreen, HpLow, ManaBlue, XpGold, Violet, Orange, Ink, Glass, GlassDark;
	FLinearColor Hex(const TCHAR* InHex, float Alpha = 1.f);
	FLinearColor WithA(const FLinearColor& C, float A);
	FLinearColor Lerp(const FLinearColor& A, const FLinearColor& B, float T);

	/** Roboto (engine font) faces: Regular, Medium, Bold, BoldCondensed, Black, Light, Italic. Size is in Slate points. */
	FSlateFontInfo Font(const TCHAR* Face, float Size, float Outline = 0.f, const FLinearColor& OutlineColor = FLinearColor(0, 0, 0, 0.85f));

	enum class EAlign : uint8 { Left, Center, Right };
}

/** Persistent vertex storage (kept by the widget so frames do not reallocate). */
struct FKWDrawBuffers
{
	struct FBucket
	{
		TArray<FSlateVertex> Verts;
		TArray<SlateIndex> Idx;
	};
	TArray<FBucket> Buckets;
};

/** One frame of HUD drawing. Create in OnPaint, draw, then Flush(). */
class FKWDraw
{
public:
	FKWDraw(FSlateWindowElementList& InOut, FKWDrawBuffers& InBuffers, const FGeometry& InRefGeometry, int32 InBaseLayer, float InPixelsPerUnit);
	~FKWDraw();

	FSlateWindowElementList& Out;
	FGeometry Geo;            // reference-space geometry
	int32 BaseLayer = 0;
	float PxPerUnit = 1.f;    // physical pixels per reference unit (for 1-px feathering)
	FVector2f Size;           // reference-space size (≈1920 x 1080)
	/** Logical layer: shapes go to Slate layer BaseLayer + 2L, text/images to BaseLayer + 2L + 1 (always above shapes of L). */
	int32 L = 0;
	int32 MaxSlateLayer() const;

	// ---- solid geometry (batched) ----
	void Rect(float X, float Y, float W, float H, const FLinearColor& C);
	void RectGradV(float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bottom);
	void RectGradH(float X, float Y, float W, float H, const FLinearColor& Left, const FLinearColor& Right);
	/** Convex polygon (fan), anti-aliased with a 1-px feather. */
	void Poly(const FVector2f* Pts, int32 Num, const FLinearColor& C, bool bFeather = true);
	void PolyGrad(const FVector2f* Pts, const FLinearColor* Cols, int32 Num, bool bFeather = true);
	/** Rectangle with 45° cut corners (chamfer per corner: TL, TR, BR, BL). */
	void Chamfer(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, const FLinearColor& Fill);
	void ChamferGradV(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, const FLinearColor& Top, const FLinearColor& Bottom);
	/** Outline of a chamfered rect as a feathered stroke (Thickness in reference units). */
	void ChamferStroke(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, const FLinearColor& C, float Thickness = 1.5f);
	static int32 ChamferPoints(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, FVector2f* Out8);
	/** Closed or open polyline as quads (feathered). */
	void Stroke(const FVector2f* Pts, int32 Num, bool bClosed, const FLinearColor& C, float Thickness);
	void Line(FVector2f A, FVector2f B, const FLinearColor& C, float Thickness);
	void Disc(FVector2f Center, float R, const FLinearColor& C, int32 Segments = 0);
	void Ring(FVector2f Center, float R0, float R1, const FLinearColor& C, float A0 = 0.f, float A1 = 2.f * PI, int32 Segments = 0);
	/** Clockwise sweep from 12 o'clock covering Fraction (0..1) of a full turn (cooldown overlay), clipped to a rect if bRect. */
	void SweepRect(float X, float Y, float W, float H, float Fraction, const FLinearColor& C);
	void Diamond(FVector2f Center, float R, const FLinearColor& C);
	/** Segmented horizontal bar: background, fill (0..1) with gradient, optional tick every TickEvery of Max. */
	void Bar(float X, float Y, float W, float H, float Fill, const FLinearColor& FillA, const FLinearColor& FillB,
		const FLinearColor& Back, float Chamf = 0.f);

	// ---- textured ----
	/** Textured convex polygon (UVs per point) — portraits in chamfered / round frames. */
	void TexPoly(const FSlateBrush& Brush, const FVector2f* Pts, const FVector2f* Uvs, int32 Num, const FLinearColor& Tint);
	void TexChamfer(const FSlateBrush& Brush, float X, float Y, float W, float H, float Ch, FBox2f Uv, const FLinearColor& Tint);
	void TexCircle(const FSlateBrush& Brush, FVector2f Center, float R, FBox2f Uv, const FLinearColor& Tint);
	void Image(const FSlateBrush& Brush, float X, float Y, float W, float H, const FLinearColor& Tint = FLinearColor::White);

	// ---- text ----
	FVector2f Measure(const FString& S, const FSlateFontInfo& F) const;
	/** Draws text with its top-left / top-centre / top-right at (X, Y). Returns the measured size. */
	FVector2f Text(const FString& S, float X, float Y, const FSlateFontInfo& F, const FLinearColor& C, KWUI::EAlign Align = KWUI::EAlign::Left);
	/** Text vertically centred on CenterY. */
	FVector2f TextV(const FString& S, float X, float CenterY, const FSlateFontInfo& F, const FLinearColor& C, KWUI::EAlign Align = KWUI::EAlign::Left);
	/** The same font, made smaller when the text is wider than MaxW. */
	FSlateFontInfo FitFont(const FString& S, FSlateFontInfo F, float MaxW) const;
	/** Text with a soft drop shadow (drawn twice). */
	FVector2f TextShadow(const FString& S, float X, float Y, const FSlateFontInfo& F, const FLinearColor& C, KWUI::EAlign Align = KWUI::EAlign::Left, float Offset = 2.f);
	/** Scaled text (for pop animations) centred at (Cx, Cy). */
	void TextScaled(const FString& S, float Cx, float Cy, float Scale, const FSlateFontInfo& F, const FLinearColor& C);

	/** Submit the batched geometry. Called by the destructor too. */
	void Flush();

private:
	using FBucket = FKWDrawBuffers::FBucket;
	FBucket& Bucket();
	void AddVert(FBucket& B, FVector2f P, const FColor& C);
	void FeatherRing(FBucket& B, const FVector2f* Pts, int32 Num, int32 FirstInner, const FColor& C, const FVector2f* Normals);
	FKWDrawBuffers& Buffers;
	FSlateRenderTransform RT;
	bool bFlushed = false;
	int32 MaxLayerUsed = 0;
};
