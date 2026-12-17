#include "UI/KWHudDraw.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace KWUI
{
	FLinearColor Hex(const TCHAR* InHex, float Alpha)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor::FromHex(InHex));
		C.A = Alpha;
		return C;
	}
	FLinearColor WithA(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }
	FLinearColor Lerp(const FLinearColor& A, const FLinearColor& B, float T) { return A + (B - A) * FMath::Clamp(T, 0.f, 1.f); }

	const FLinearColor Navy = Hex(TEXT("0C304A"));
	const FLinearColor NavyDeep = Hex(TEXT("071A29"));
	const FLinearColor Red = Hex(TEXT("CF151A"));
	const FLinearColor DeepRed = Hex(TEXT("AC171B"));
	const FLinearColor Slate = Hex(TEXT("17222B"));
	const FLinearColor Steel = Hex(TEXT("22618A"));
	const FLinearColor Blue = Hex(TEXT("1D8FE1"));
	const FLinearColor Cyan = Hex(TEXT("00E5FF"));
	const FLinearColor White = FLinearColor::White;
	const FLinearColor Silver = Hex(TEXT("D8E0E6"));
	const FLinearColor Light = Hex(TEXT("F4F7F9"));
	const FLinearColor Gold = Hex(TEXT("FFC845"));
	const FLinearColor Emerald = Hex(TEXT("00FF9D"));
	const FLinearColor HpGreen = Hex(TEXT("28D17C"));
	const FLinearColor HpLow = Hex(TEXT("FF3B4E"));
	const FLinearColor ManaBlue = Hex(TEXT("1D8FE1"));
	const FLinearColor XpGold = Hex(TEXT("FFC83D"));
	const FLinearColor Violet = Hex(TEXT("A855F7"));
	const FLinearColor Orange = Hex(TEXT("F97316"));
	const FLinearColor Ink = Hex(TEXT("04101A"));
	const FLinearColor Glass = Hex(TEXT("0C304A"), 0.86f);
	const FLinearColor GlassDark = Hex(TEXT("071A29"), 0.92f);

	FSlateFontInfo Font(const TCHAR* Face, float Size, float Outline, const FLinearColor& OutlineColor)
	{
		// Readability floor: small HUD labels are lifted most of the way to 12 pt (6 pt draws at 8.5, 8 pt at 9.7), on top of the 1.15x match HUD;
		// big display text is untouched. Layout code measures text, so panels adapt automatically.
		const float Eff = Size < 12.f ? Size + (12.f - Size) * 0.42f : Size;
		FSlateFontInfo F = FCoreStyle::GetDefaultFontStyle(FName(Face), Eff);
		if (Outline > 0.f)
		{
			F.OutlineSettings.OutlineSize = FMath::RoundToInt(Outline);
			F.OutlineSettings.OutlineColor = OutlineColor;
		}
		return F;
	}
}

using namespace KWUI;

FKWDraw::FKWDraw(FSlateWindowElementList& InOut, FKWDrawBuffers& InBuffers, const FGeometry& InRefGeometry, int32 InBaseLayer, float InPixelsPerUnit)
	: Out(InOut)
	, Geo(InRefGeometry)
	, BaseLayer(InBaseLayer)
	, PxPerUnit(FMath::Max(0.1f, InPixelsPerUnit))
	, Buffers(InBuffers)
{
	Size = FVector2f(Geo.GetLocalSize());
	RT = Geo.GetAccumulatedRenderTransform();
	for (FBucket& B : Buffers.Buckets)
	{
		B.Verts.Reset();
		B.Idx.Reset();
	}
}

FKWDraw::~FKWDraw()
{
	Flush();
}

int32 FKWDraw::MaxSlateLayer() const
{
	return BaseLayer + MaxLayerUsed * 2 + 2;
}

FKWDraw::FBucket& FKWDraw::Bucket()
{
	const int32 Index = FMath::Max(0, L);
	MaxLayerUsed = FMath::Max(MaxLayerUsed, Index);
	if (!Buffers.Buckets.IsValidIndex(Index))
	{
		Buffers.Buckets.SetNum(Index + 1);
	}
	return Buffers.Buckets[Index];
}

void FKWDraw::AddVert(FBucket& B, FVector2f P, const FColor& C)
{
	B.Verts.Add(FSlateVertex::Make(RT, P, FVector2f(0.5f, 0.5f), C));
}

void FKWDraw::Flush()
{
	if (bFlushed)
	{
		return;
	}
	bFlushed = true;
	for (int32 I = 0; I < Buffers.Buckets.Num(); ++I)
	{
		FBucket& B = Buffers.Buckets[I];
		if (B.Verts.Num() > 0 && B.Idx.Num() > 0)
		{
			FSlateDrawElement::MakeCustomVerts(Out, BaseLayer + I * 2, FSlateResourceHandle(), B.Verts, B.Idx, nullptr, 0, 0);
		}
	}
}

// ------------------------------------------------------------------------------------------------------------- rects

void FKWDraw::Rect(float X, float Y, float W, float H, const FLinearColor& C)
{
	RectGradV(X, Y, W, H, C, C);
}

void FKWDraw::RectGradV(float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bottom)
{
	if (W <= 0.f || H <= 0.f || (Top.A <= 0.f && Bottom.A <= 0.f))
	{
		return;
	}
	FBucket& B = Bucket();
	const SlateIndex Base = (SlateIndex)B.Verts.Num();
	const FColor CT = Top.ToFColor(true), CB = Bottom.ToFColor(true);
	AddVert(B, FVector2f(X, Y), CT);
	AddVert(B, FVector2f(X + W, Y), CT);
	AddVert(B, FVector2f(X + W, Y + H), CB);
	AddVert(B, FVector2f(X, Y + H), CB);
	B.Idx.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
}

void FKWDraw::RectGradH(float X, float Y, float W, float H, const FLinearColor& Left, const FLinearColor& Right)
{
	if (W <= 0.f || H <= 0.f)
	{
		return;
	}
	FBucket& B = Bucket();
	const SlateIndex Base = (SlateIndex)B.Verts.Num();
	const FColor CL = Left.ToFColor(true), CR = Right.ToFColor(true);
	AddVert(B, FVector2f(X, Y), CL);
	AddVert(B, FVector2f(X + W, Y), CR);
	AddVert(B, FVector2f(X + W, Y + H), CR);
	AddVert(B, FVector2f(X, Y + H), CL);
	B.Idx.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
}

// ---------------------------------------------------------------------------------------------------------- polygons

static float SignedArea(const FVector2f* P, int32 N)
{
	float A = 0.f;
	for (int32 I = 0; I < N; ++I)
	{
		const FVector2f& P0 = P[I];
		const FVector2f& P1 = P[(I + 1) % N];
		A += P0.X * P1.Y - P1.X * P0.Y;
	}
	return A * 0.5f;
}

/** Outward miter normals of a closed convex polygon (scaled so an offset of 1 moves each edge by 1). */
static void MiterNormals(const FVector2f* P, int32 N, FVector2f* OutN)
{
	const float Sign = SignedArea(P, N) >= 0.f ? 1.f : -1.f;
	for (int32 I = 0; I < N; ++I)
	{
		const FVector2f& Prev = P[(I + N - 1) % N];
		const FVector2f& Cur = P[I];
		const FVector2f& Next = P[(I + 1) % N];
		FVector2f E0 = (Cur - Prev).GetSafeNormal();
		FVector2f E1 = (Next - Cur).GetSafeNormal();
		// screen space is y-down: for positive area (clockwise on screen) outward normal is (e.y, -e.x)
		FVector2f N0 = FVector2f(E0.Y, -E0.X) * Sign;
		FVector2f N1 = FVector2f(E1.Y, -E1.X) * Sign;
		FVector2f M = (N0 + N1);
		if (M.SizeSquared() < 1e-6f)
		{
			M = N1;
		}
		M.Normalize();
		const float D = FMath::Max(0.35f, FVector2f::DotProduct(M, N1));
		OutN[I] = M / D;
	}
}

void FKWDraw::FeatherRing(FBucket& B, const FVector2f* Pts, int32 Num, int32 FirstInner, const FColor& C, const FVector2f* Normals)
{
	const float F = 1.f / PxPerUnit;
	const FColor Clear(C.R, C.G, C.B, 0);
	const SlateIndex OuterBase = (SlateIndex)B.Verts.Num();
	for (int32 I = 0; I < Num; ++I)
	{
		AddVert(B, Pts[I] + Normals[I] * F, Clear);
	}
	for (int32 I = 0; I < Num; ++I)
	{
		const SlateIndex A0 = (SlateIndex)(FirstInner + I), A1 = (SlateIndex)(FirstInner + (I + 1) % Num);
		const SlateIndex O0 = OuterBase + I, O1 = OuterBase + (I + 1) % Num;
		B.Idx.Append({ A0, A1, O1, A0, O1, O0 });
	}
}

void FKWDraw::Poly(const FVector2f* Pts, int32 Num, const FLinearColor& C, bool bFeather)
{
	if (Num < 3 || C.A <= 0.f)
	{
		return;
	}
	FBucket& B = Bucket();
	const FColor FC = C.ToFColor(true);
	const SlateIndex Base = (SlateIndex)B.Verts.Num();
	for (int32 I = 0; I < Num; ++I)
	{
		AddVert(B, Pts[I], FC);
	}
	for (int32 I = 1; I + 1 < Num; ++I)
	{
		B.Idx.Append({ Base, Base + I, Base + I + 1 });
	}
	if (bFeather && Num <= 128)
	{
		FVector2f Normals[128];
		MiterNormals(Pts, Num, Normals);
		FeatherRing(B, Pts, Num, Base, FC, Normals);
	}
}

void FKWDraw::PolyGrad(const FVector2f* Pts, const FLinearColor* Cols, int32 Num, bool bFeather)
{
	if (Num < 3)
	{
		return;
	}
	FBucket& B = Bucket();
	const SlateIndex Base = (SlateIndex)B.Verts.Num();
	for (int32 I = 0; I < Num; ++I)
	{
		AddVert(B, Pts[I], Cols[I].ToFColor(true));
	}
	for (int32 I = 1; I + 1 < Num; ++I)
	{
		B.Idx.Append({ Base, Base + I, Base + I + 1 });
	}
	if (bFeather && Num <= 128)
	{
		FVector2f Normals[128];
		MiterNormals(Pts, Num, Normals);
		const float F = 1.f / PxPerUnit;
		const SlateIndex OuterBase = (SlateIndex)B.Verts.Num();
		for (int32 I = 0; I < Num; ++I)
		{
			FColor C = Cols[I].ToFColor(true);
			C.A = 0;
			AddVert(B, Pts[I] + Normals[I] * F, C);
		}
		for (int32 I = 0; I < Num; ++I)
		{
			const SlateIndex A0 = Base + I, A1 = Base + (I + 1) % Num;
			const SlateIndex O0 = OuterBase + I, O1 = OuterBase + (I + 1) % Num;
			B.Idx.Append({ A0, A1, O1, A0, O1, O0 });
		}
	}
}

int32 FKWDraw::ChamferPoints(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, FVector2f* P)
{
	const float M = FMath::Min(W, H) * 0.5f;
	C0 = FMath::Min(C0, M); C1 = FMath::Min(C1, M); C2 = FMath::Min(C2, M); C3 = FMath::Min(C3, M);
	int32 N = 0;
	auto Add = [&](float Px, float Py)
	{
		const FVector2f V(Px, Py);
		if (N == 0 || !(P[N - 1] - V).IsNearlyZero(0.01f))
		{
			P[N++] = V;
		}
	};
	Add(X + C0, Y);
	Add(X + W - C1, Y);
	Add(X + W, Y + C1);
	Add(X + W, Y + H - C2);
	Add(X + W - C2, Y + H);
	Add(X + C3, Y + H);
	Add(X, Y + H - C3);
	Add(X, Y + C0);
	if (N > 1 && (P[N - 1] - P[0]).IsNearlyZero(0.01f))
	{
		--N;
	}
	return N;
}

void FKWDraw::Chamfer(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, const FLinearColor& Fill)
{
	FVector2f P[8];
	const int32 N = ChamferPoints(X, Y, W, H, C0, C1, C2, C3, P);
	Poly(P, N, Fill);
}

void FKWDraw::ChamferGradV(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, const FLinearColor& Top, const FLinearColor& Bottom)
{
	FVector2f P[8];
	FLinearColor Cols[8];
	const int32 N = ChamferPoints(X, Y, W, H, C0, C1, C2, C3, P);
	for (int32 I = 0; I < N; ++I)
	{
		Cols[I] = Lerp(Top, Bottom, (P[I].Y - Y) / FMath::Max(1.f, H));
	}
	PolyGrad(P, Cols, N);
}

void FKWDraw::ChamferStroke(float X, float Y, float W, float H, float C0, float C1, float C2, float C3, const FLinearColor& C, float Thickness)
{
	FVector2f P[8];
	const int32 N = ChamferPoints(X, Y, W, H, C0, C1, C2, C3, P);
	Stroke(P, N, true, C, Thickness);
}

void FKWDraw::Stroke(const FVector2f* Pts, int32 Num, bool bClosed, const FLinearColor& C, float Thickness)
{
	if (Num < 2 || Num > 128 || C.A <= 0.f)
	{
		return;
	}
	FBucket& B = Bucket();
	const FColor FC = C.ToFColor(true);
	const FColor Clear(FC.R, FC.G, FC.B, 0);
	const float F = 1.f / PxPerUnit;
	// thin lines: keep at least ~1 px of solid core
	const float Half = FMath::Max(Thickness * 0.5f, 0.5f / PxPerUnit);
	FVector2f Nrm[128];
	for (int32 I = 0; I < Num; ++I)
	{
		const bool bHasPrev = bClosed || I > 0;
		const bool bHasNext = bClosed || I < Num - 1;
		FVector2f N0 = FVector2f::ZeroVector, N1 = FVector2f::ZeroVector;
		if (bHasPrev)
		{
			const FVector2f E = (Pts[I] - Pts[(I + Num - 1) % Num]).GetSafeNormal();
			N0 = FVector2f(-E.Y, E.X);
		}
		if (bHasNext)
		{
			const FVector2f E = (Pts[(I + 1) % Num] - Pts[I]).GetSafeNormal();
			N1 = FVector2f(-E.Y, E.X);
		}
		if (!bHasPrev) N0 = N1;
		if (!bHasNext) N1 = N0;
		FVector2f M = (N0 + N1).GetSafeNormal();
		if (M.IsNearlyZero()) M = N1;
		const float D = FMath::Max(0.35f, FVector2f::DotProduct(M, N1));
		Nrm[I] = M / D;
	}
	// 4 rails: outer feather, outer, inner, inner feather
	const SlateIndex Base = (SlateIndex)B.Verts.Num();
	for (int32 I = 0; I < Num; ++I)
	{
		AddVert(B, Pts[I] + Nrm[I] * (Half + F), Clear);
		AddVert(B, Pts[I] + Nrm[I] * Half, FC);
		AddVert(B, Pts[I] - Nrm[I] * Half, FC);
		AddVert(B, Pts[I] - Nrm[I] * (Half + F), Clear);
	}
	const int32 Segs = bClosed ? Num : Num - 1;
	for (int32 I = 0; I < Segs; ++I)
	{
		const SlateIndex A = Base + I * 4;
		const SlateIndex Bn = Base + ((I + 1) % Num) * 4;
		for (int32 R = 0; R < 3; ++R)
		{
			B.Idx.Append({ A + R, Bn + R, Bn + R + 1, A + R, Bn + R + 1, A + R + 1 });
		}
	}
}

void FKWDraw::Line(FVector2f A, FVector2f B, const FLinearColor& C, float Thickness)
{
	const FVector2f P[2] = { A, B };
	Stroke(P, 2, false, C, Thickness);
}

static int32 AutoSegments(float R, float PxPerUnit, float ArcFraction)
{
	return FMath::Clamp(FMath::CeilToInt(R * PxPerUnit * 0.9f * ArcFraction), 8, 96);
}

void FKWDraw::Disc(FVector2f Center, float R, const FLinearColor& C, int32 Segments)
{
	if (R <= 0.f || C.A <= 0.f)
	{
		return;
	}
	const int32 N = Segments > 0 ? FMath::Min(Segments, 96) : AutoSegments(R, PxPerUnit, 1.f);
	FVector2f P[96];
	for (int32 I = 0; I < N; ++I)
	{
		const float A = 2.f * PI * I / N;
		P[I] = Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R;
	}
	Poly(P, N, C);
}

void FKWDraw::Ring(FVector2f Center, float R0, float R1, const FLinearColor& C, float A0, float A1, int32 Segments)
{
	if (C.A <= 0.f || R1 <= R0)
	{
		return;
	}
	const float Span = A1 - A0;
	const int32 N = Segments > 0 ? FMath::Min(Segments, 126) : FMath::Min(126, AutoSegments(R1, PxPerUnit, FMath::Abs(Span) / (2.f * PI)));
	const bool bFull = FMath::Abs(Span) >= 2.f * PI - 1e-3f;
	FVector2f P[128];
	const int32 Count = bFull ? N : N + 1;
	for (int32 I = 0; I < Count; ++I)
	{
		const float A = A0 + Span * I / N;
		P[I] = Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * ((R0 + R1) * 0.5f);
	}
	Stroke(P, Count, bFull, C, R1 - R0);
}

void FKWDraw::SweepRect(float X, float Y, float W, float H, float Fraction, const FLinearColor& C)
{
	Fraction = FMath::Clamp(Fraction, 0.f, 1.f);
	if (Fraction <= 0.f)
	{
		return;
	}
	if (Fraction >= 0.999f)
	{
		Rect(X, Y, W, H, C);
		return;
	}
	// Remaining-cooldown region: the part of the rect NOT yet swept clockwise from 12 o'clock.
	// Build the polygon: centre -> point at current angle -> rect corners counter-clockwise back to 12 o'clock.
	const FVector2f Ctr(X + W * 0.5f, Y + H * 0.5f);
	const float Swept = (1.f - Fraction) * 2.f * PI; // angle already elapsed (clockwise from top)
	auto Edge = [&](float Ang) -> FVector2f
	{
		const FVector2f D(FMath::Sin(Ang), -FMath::Cos(Ang));
		const float Tx = FMath::Abs(D.X) > 1e-5f ? (W * 0.5f) / FMath::Abs(D.X) : 1e9f;
		const float Ty = FMath::Abs(D.Y) > 1e-5f ? (H * 0.5f) / FMath::Abs(D.Y) : 1e9f;
		return Ctr + D * FMath::Min(Tx, Ty);
	};
	// Corner angles clockwise from top: TR, BR, BL, TL
	const float CornerA[4] = {
		FMath::Atan2(W * 0.5f, H * 0.5f),
		PI - FMath::Atan2(W * 0.5f, H * 0.5f),
		PI + FMath::Atan2(W * 0.5f, H * 0.5f),
		2.f * PI - FMath::Atan2(W * 0.5f, H * 0.5f) };
	const FVector2f Corners[4] = { FVector2f(X + W, Y), FVector2f(X + W, Y + H), FVector2f(X, Y + H), FVector2f(X, Y) };
	FVector2f P[8];
	int32 N = 0;
	P[N++] = Ctr;
	P[N++] = Edge(Swept);
	for (int32 I = 0; I < 4; ++I)
	{
		if (CornerA[I] > Swept)
		{
			P[N++] = Corners[I];
		}
	}
	P[N++] = FVector2f(Ctr.X, Y);
	// fan from the centre (each wedge convex)
	FBucket& B = Bucket();
	const FColor FC = C.ToFColor(true);
	const SlateIndex Base = (SlateIndex)B.Verts.Num();
	for (int32 I = 0; I < N; ++I)
	{
		AddVert(B, P[I], FC);
	}
	for (int32 I = 1; I + 1 < N; ++I)
	{
		B.Idx.Append({ Base, Base + I, Base + I + 1 });
	}
}

void FKWDraw::Diamond(FVector2f Center, float R, const FLinearColor& C)
{
	const FVector2f P[4] = { Center + FVector2f(0, -R), Center + FVector2f(R, 0), Center + FVector2f(0, R), Center + FVector2f(-R, 0) };
	Poly(P, 4, C);
}

void FKWDraw::Bar(float X, float Y, float W, float H, float Fill, const FLinearColor& FillA, const FLinearColor& FillB, const FLinearColor& Back, float Chamf)
{
	Fill = FMath::Clamp(Fill, 0.f, 1.f);
	if (Chamf > 0.f)
	{
		Chamfer(X, Y, W, H, 0.f, Chamf, 0.f, Chamf, Back);
	}
	else
	{
		Rect(X, Y, W, H, Back);
	}
	if (Fill > 0.f)
	{
		RectGradH(X, Y, W * Fill, H, FillA, FillB);
		// top sheen
		Rect(X, Y, W * Fill, FMath::Max(1.f, H * 0.35f), FLinearColor(1, 1, 1, 0.16f));
	}
}

// ---------------------------------------------------------------------------------------------------------- textured

void FKWDraw::TexPoly(const FSlateBrush& Brush, const FVector2f* Pts, const FVector2f* Uvs, int32 Num, const FLinearColor& Tint)
{
	if (Num < 3 || !FSlateApplication::IsInitialized() || Brush.GetResourceObject() == nullptr)
	{
		return;
	}
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush);
	if (!Handle.IsValid())
	{
		return;
	}
	TArray<FSlateVertex> V;
	TArray<SlateIndex> I;
	V.Reserve(Num);
	I.Reserve((Num - 2) * 3);
	const FColor C = Tint.ToFColor(true);
	for (int32 K = 0; K < Num; ++K)
	{
		V.Add(FSlateVertex::Make(RT, Pts[K], Uvs[K], C));
	}
	for (int32 K = 1; K + 1 < Num; ++K)
	{
		I.Append({ 0u, (SlateIndex)K, (SlateIndex)(K + 1) });
	}
	MaxLayerUsed = FMath::Max(MaxLayerUsed, L);
	FSlateDrawElement::MakeCustomVerts(Out, BaseLayer + L * 2 + 1, Handle, V, I, nullptr, 0, 0);
}

void FKWDraw::TexChamfer(const FSlateBrush& Brush, float X, float Y, float W, float H, float Ch, FBox2f Uv, const FLinearColor& Tint)
{
	FVector2f P[8], U[8];
	const int32 N = ChamferPoints(X, Y, W, H, Ch, Ch, Ch, Ch, P);
	for (int32 K = 0; K < N; ++K)
	{
		const float Tx = (P[K].X - X) / FMath::Max(1.f, W);
		const float Ty = (P[K].Y - Y) / FMath::Max(1.f, H);
		U[K] = FVector2f(FMath::Lerp(Uv.Min.X, Uv.Max.X, Tx), FMath::Lerp(Uv.Min.Y, Uv.Max.Y, Ty));
	}
	TexPoly(Brush, P, U, N, Tint);
}

void FKWDraw::TexCircle(const FSlateBrush& Brush, FVector2f Center, float R, FBox2f Uv, const FLinearColor& Tint)
{
	const int32 N = FMath::Clamp(FMath::CeilToInt(R * PxPerUnit * 0.8f), 16, 64);
	FVector2f P[64], U[64];
	for (int32 K = 0; K < N; ++K)
	{
		const float A = 2.f * PI * K / N;
		const FVector2f D(FMath::Cos(A), FMath::Sin(A));
		P[K] = Center + D * R;
		U[K] = FVector2f(FMath::Lerp(Uv.Min.X, Uv.Max.X, 0.5f + 0.5f * D.X), FMath::Lerp(Uv.Min.Y, Uv.Max.Y, 0.5f + 0.5f * D.Y));
	}
	TexPoly(Brush, P, U, N, Tint);
}

void FKWDraw::Image(const FSlateBrush& Brush, float X, float Y, float W, float H, const FLinearColor& Tint)
{
	MaxLayerUsed = FMath::Max(MaxLayerUsed, L);
	FSlateDrawElement::MakeBox(Out, BaseLayer + L * 2 + 1, Geo.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))), &Brush, ESlateDrawEffect::None, Tint);
}

// -------------------------------------------------------------------------------------------------------------- text

FVector2f FKWDraw::Measure(const FString& S, const FSlateFontInfo& F) const
{
	if (S.IsEmpty() || !FSlateApplication::IsInitialized())
	{
		return FVector2f::ZeroVector;
	}
	const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	// Measure at the size the text is drawn: glyph advances round to whole pixels, so a 1x measure is several percent off.
	return FVector2f(M->Measure(S, F, PxPerUnit)) / PxPerUnit;
}

FSlateFontInfo FKWDraw::FitFont(const FString& S, FSlateFontInfo F, float MaxW) const
{
	// Glyph sizes round to whole pixels, so one proportional step can change nothing: keep going until it fits.
	for (int32 I = 0; I < 8 && F.Size > 5.f; ++I)
	{
		const float W = Measure(S, F).X;
		if (W <= MaxW)
		{
			break;
		}
		F.Size = FMath::Max(5.f, FMath::Min(F.Size - 0.4f, F.Size * MaxW / W));
	}
	return F;
}

FVector2f FKWDraw::Text(const FString& S, float X, float Y, const FSlateFontInfo& F, const FLinearColor& C, EAlign Align)
{
	if (S.IsEmpty() || C.A <= 0.f)
	{
		return FVector2f::ZeroVector;
	}
	const FVector2f Sz = Measure(S, F);
	float Px = X;
	if (Align == EAlign::Center) Px = X - Sz.X * 0.5f;
	else if (Align == EAlign::Right) Px = X - Sz.X;
	MaxLayerUsed = FMath::Max(MaxLayerUsed, L);
	FSlateDrawElement::MakeText(Out, BaseLayer + L * 2 + 1, Geo.ToPaintGeometry(Sz + FVector2f(4.f, 0.f), FSlateLayoutTransform(FVector2f(Px, Y))), S, F, ESlateDrawEffect::None, C);
	return Sz;
}

FVector2f FKWDraw::TextV(const FString& S, float X, float CenterY, const FSlateFontInfo& F, const FLinearColor& C, EAlign Align)
{
	const FVector2f Sz = Measure(S, F);
	return Text(S, X, CenterY - Sz.Y * 0.5f, F, C, Align);
}

FVector2f FKWDraw::TextShadow(const FString& S, float X, float Y, const FSlateFontInfo& F, const FLinearColor& C, EAlign Align, float Offset)
{
	Text(S, X + Offset * 0.5f, Y + Offset, F, FLinearColor(0.f, 0.f, 0.f, 0.65f * C.A), Align);
	return Text(S, X, Y, F, C, Align);
}

void FKWDraw::TextScaled(const FString& S, float Cx, float Cy, float Scale, const FSlateFontInfo& F, const FLinearColor& C)
{
	if (S.IsEmpty() || C.A <= 0.f || Scale <= 0.01f)
	{
		return;
	}
	const FVector2f Sz = Measure(S, F);
	const FVector2f TopLeft(Cx - Sz.X * 0.5f * Scale, Cy - Sz.Y * 0.5f * Scale);
	MaxLayerUsed = FMath::Max(MaxLayerUsed, L);
	FSlateDrawElement::MakeText(Out, BaseLayer + L * 2 + 1, Geo.ToPaintGeometry(Sz + FVector2f(4.f, 0.f), FSlateLayoutTransform(Scale, TopLeft)), S, F, ESlateDrawEffect::None, C);
}
