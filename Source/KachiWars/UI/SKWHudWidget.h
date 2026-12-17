// Kachi Wars — the single full-screen Slate leaf widget that paints the whole HUD (one batched pass per frame).
// Mouse: clicks inside interactive HUD regions (minimap, shop, buttons) are handled; everything else is left unhandled so it
// bubbles to the game viewport (RMB move / LMB select keep working underneath the HUD).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "UI/KWHudDraw.h"

class AKWHUD;

class SKWHudWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SKWHudWidget) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, AKWHUD* InHud);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.f, 1080.f); }
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

	/** Reference-space scale: physical Slate units per HUD unit (fits both 1920 width and 1080 height so 16:10 MacBooks and narrower browser windows never clip horizontally). */
	static float RefScale(const FGeometry& G);
	/** RefScale times the player's HUD size setting. */
	float HudScale(const FGeometry& G) const;
	FVector2f ToRef(const FGeometry& G, const FVector2D& ScreenPos) const;

private:
	TWeakObjectPtr<AKWHUD> Hud;
	mutable FKWDrawBuffers Buffers;
	bool bCaptured = false;
};
