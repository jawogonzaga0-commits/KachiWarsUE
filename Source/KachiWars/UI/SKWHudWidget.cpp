#include "UI/SKWHudWidget.h"

#include "UI/KWHUD.h"

void SKWHudWidget::Construct(const FArguments& InArgs, AKWHUD* InHud)
{
	Hud = InHud;
	SetCanTick(false);
	ForceVolatile(true);
}

float SKWHudWidget::RefScale(const FGeometry& G)
{
	const FVector2D Sz = G.GetLocalSize();
	// Fit inside BOTH the 1920-wide and 1080-tall HUD design frame:
	// - 16:9 and ultrawide (>= 16:9): identical to Sz.Y / 1080 (RefSize.Y == 1080, RefSize.X >= 1920).
	// - 16:10 MacBooks (1440x900, 1512x982, 1728x1117) and narrower browser windows (< 16:9):
	//   guarantees RefSize.X >= 1920 so bottom console, inventory, hero dock, scoreboard, and hero select never clip or overlap.
	return FMath::Max(0.05f, FMath::Min((float)Sz.X / 1920.f, (float)Sz.Y / 1080.f));
}

float SKWHudWidget::HudScale(const FGeometry& G) const
{
	const AKWHUD* H = Hud.Get();
	return RefScale(G) * (H ? H->GetHudScaleFactor() : 1.f);
}

FVector2f SKWHudWidget::ToRef(const FGeometry& G, const FVector2D& ScreenPos) const
{
	return FVector2f(G.AbsoluteToLocal(ScreenPos)) / HudScale(G);
}

int32 SKWHudWidget::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	AKWHUD* H = Hud.Get();
	if (!H || !H->IsHudVisible())
	{
		return LayerId;
	}
	const float S = HudScale(AllottedGeometry);
	const FVector2f Local = FVector2f(AllottedGeometry.GetLocalSize());
	const FGeometry RefGeo = AllottedGeometry.MakeChild(Local / S, FSlateLayoutTransform(S));
	const float PxPerUnit = RefGeo.GetAccumulatedLayoutTransform().GetScale();
	FKWDraw D(OutDrawElements, Buffers, RefGeo, LayerId + 1, PxPerUnit);
	H->PaintHud(D);
	D.Flush();
	return D.MaxSlateLayer();
}

FReply SKWHudWidget::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	AKWHUD* H = Hud.Get();
	if (!H)
	{
		return FReply::Unhandled();
	}
	bool bCapture = false;
	if (H->HandleMouseDown(ToRef(MyGeometry, MouseEvent.GetScreenSpacePosition()), MouseEvent.GetEffectingButton(), bCapture))
	{
		if (bCapture)
		{
			bCaptured = true;
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}
		if (H->WantsKeyboardFocus())
		{
			return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SKWHudWidget::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bCaptured)
	{
		bCaptured = false;
		if (AKWHUD* H = Hud.Get())
		{
			H->HandleMouseUp();
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply SKWHudWidget::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	AKWHUD* H = Hud.Get();
	if (H)
	{
		H->HandleMouseMove(ToRef(MyGeometry, MouseEvent.GetScreenSpacePosition()));
	}
	return bCaptured ? FReply::Handled() : FReply::Unhandled();
}

FReply SKWHudWidget::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	AKWHUD* H = Hud.Get();
	if (H && H->HandleMouseWheel(ToRef(MyGeometry, MouseEvent.GetScreenSpacePosition()), MouseEvent.GetWheelDelta()))
	{
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SKWHudWidget::OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent)
{
	AKWHUD* H = Hud.Get();
	if (H && H->HandleKeyChar(InCharacterEvent.GetCharacter()))
	{
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SKWHudWidget::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	AKWHUD* H = Hud.Get();
	if (H && H->HandleKeyDown(InKeyEvent.GetKey()))
	{
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
