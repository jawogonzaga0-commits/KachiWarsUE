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
	return FMath::Max(0.05f, (float)G.GetLocalSize().Y / 1080.f);
}

FVector2f SKWHudWidget::ToRef(const FGeometry& G, const FVector2D& ScreenPos)
{
	return FVector2f(G.AbsoluteToLocal(ScreenPos)) / RefScale(G);
}

int32 SKWHudWidget::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	AKWHUD* H = Hud.Get();
	if (!H || !H->IsHudVisible())
	{
		return LayerId;
	}
	const float S = RefScale(AllottedGeometry);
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
