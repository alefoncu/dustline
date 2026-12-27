#include "DustlinePadNav.h"
#include "DustlineUI.h"
#include "DustlineSoundGen.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SLeafWidget.h"

using namespace DUI;

namespace
{
	struct FNavItem
	{
		TSharedPtr<SWidget> Widget;
		TArray<TSharedRef<SWidget>> Parents;   // del más lejano al más cercano
		const SWidget* Group = nullptr;        // fila a la que pertenece: izquierda/derecha se mueven dentro
		bool bScrolled = false;
	};

	bool IsType(const SWidget& W, const TCHAR* Name) { return W.GetType().ToString().EndsWith(Name); }
	bool IsRow(const SWidget& W) { return IsType(W, TEXT("SHorizontalBox")) || IsType(W, TEXT("SWrapBox")); }

	void Collect(const TSharedRef<SWidget>& W, TArray<TSharedRef<SWidget>>& Parents, TArray<FNavItem>& Out)
	{
		if (!W->GetVisibility().IsVisible()) return;
		if (IsType(*W, TEXT("SButton")) || IsType(*W, TEXT("SToggle")) || IsType(*W, TEXT("SSlider2")))
		{
			FNavItem It; It.Widget = W; It.Parents = Parents;
			for (const TSharedRef<SWidget>& P : Parents) It.bScrolled |= IsType(*P, TEXT("SScrollBox"));
			Out.Add(It);
			return;
		}
		FChildren* Children = W->GetChildren();
		Parents.Add(W);
		for (int32 i = 0; Children && i < Children->Num(); ++i) Collect(Children->GetChildAt(i), Parents, Out);
		Parents.Pop();
	}

	TArray<FNavItem> Items(const TSharedRef<SWidget>& Root)
	{
		TArray<FNavItem> Out; TArray<TSharedRef<SWidget>> Parents;
		Collect(Root, Parents, Out);
		TMap<const SWidget*, int32> Count;
		for (const FNavItem& It : Out) for (const TSharedRef<SWidget>& P : It.Parents) if (IsRow(*P)) Count.FindOrAdd(&P.Get())++;
		for (FNavItem& It : Out)
		{
			It.Group = It.Widget.Get();
			for (int32 i = It.Parents.Num() - 1; i >= 0; --i)
				if (IsRow(*It.Parents[i]) && Count.FindRef(&It.Parents[i].Get()) > 1) { It.Group = &It.Parents[i].Get(); break; }
		}
		return Out;
	}

	/** Marco amarillo alrededor de lo que pulsará A. */
	class SPadRing : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPadRing) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		TWeakPtr<SWidget> Target;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.0, 1.0); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const TSharedPtr<SWidget> T = Target.Pin(); if (!T.IsValid()) return Layer;
			const FGeometry& Tg = T->GetPaintSpaceGeometry();
			const FVector2D A = FVector2D(G.AbsoluteToLocal(Tg.LocalToAbsolute(FVector2D::ZeroVector))) - FVector2D(5.0, 5.0);
			const FVector2D B = FVector2D(G.AbsoluteToLocal(Tg.LocalToAbsolute(FVector2D(Tg.GetLocalSize())))) + FVector2D(5.0, 5.0);
			const TArray<FVector2D> L = { A, FVector2D(B.X, A.Y), B, FVector2D(A.X, B.Y), A };
			FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), L, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.8f), true, 7.f);
			FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), L, ESlateDrawEffect::None, Accent(), true, 3.f);
			return Layer + 2;
		}
	};
}

void FDustlinePadNav::SetFocus(const TSharedPtr<SWidget>& W)
{
	const TSharedPtr<SWidget> Old = Focus.Pin();
	if (Old != W)
	{
		// entrar y salir como si fuera el ratón: así las piezas y los colores enseñan su vista previa
		if (Old.IsValid()) Old->OnMouseLeave(FPointerEvent());
		if (W.IsValid()) W->OnMouseEnter(W->GetCachedGeometry(), FPointerEvent());
		Focus = W;
	}
	if (Ring.IsValid()) StaticCastSharedPtr<SPadRing>(Ring)->Target = W;
}

void FDustlinePadNav::Clear()
{
	SetFocus(nullptr);
	if (Ring.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Ring.ToSharedRef());
	Ring.Reset(); bActive = false; bWasScrolled = true; Index = -1; Held = 0.f;
}

void FDustlinePadNav::Tick(APlayerController* PC, const TSharedPtr<SWidget>& Root, bool bInput, float Dt)
{
	if (!PC || !Root.IsValid() || !GEngine || !GEngine->GameViewport) { if (Ring.IsValid()) Clear(); return; }
	if (!Ring.IsValid()) { Ring = SNew(SPadRing).Visibility(EVisibility::HitTestInvisible); GEngine->GameViewport->AddViewportWidgetContent(Ring.ToSharedRef(), 40); }

	// el botón que se pulsó con el ratón se queda con el foco y se tragaría la A del mando
	if (FSlateApplication::Get().GetPressedMouseButtons().Num() == 0) FSlateApplication::Get().SetAllUserFocusToGameViewport();

	// al mover el ratón se retira el marco
	float Mx = 0.f, My = 0.f;
	if (PC->GetMousePosition(Mx, My))
	{
		const FVector2D Now(Mx, My);
		if (bActive && FVector2D::Distance(Now, Mouse) > 4.0) { bActive = false; SetFocus(nullptr); }
		Mouse = Now;
	}
	if (!bInput) return;

	auto Tap = [PC](const FKey& A, const FKey& B) { return PC->WasInputKeyJustPressed(A) || PC->WasInputKeyJustPressed(B); };
	auto Down = [PC](const FKey& A, const FKey& B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); };
	const int32 Dy = Tap(EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down) ? 1 : (Tap(EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up) ? -1 : 0);
	int32 Dx = Tap(EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right) ? 1 : (Tap(EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left) ? -1 : 0);
	const bool bPress = PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);

	// mantener izquierda o derecha repite (deslizadores)
	const int32 HeldX = Down(EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right) ? 1 : (Down(EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left) ? -1 : 0);
	Held = HeldX != 0 ? Held + Dt : 0.f;
	if (Dx == 0 && Held > 0.45f) { Dx = HeldX; Held -= 0.09f; }

	if (!bActive && !Dx && !Dy && !bPress) return;

	const TArray<FNavItem> List = Items(Root.ToSharedRef());
	if (List.Num() == 0) { SetFocus(nullptr); return; }

	const TSharedPtr<SWidget> Cur = Focus.Pin();
	int32 At = List.IndexOfByPredicate([&Cur](const FNavItem& It) { return It.Widget == Cur; });
	const bool bFresh = !bActive;
	if (At == INDEX_NONE)
	{
		// lo que estaba marcado ya no existe (cambió la pestaña o la categoría): primera pieza de la lista, o el mismo puesto
		if (bWasScrolled && !(List.IsValidIndex(Index) && List[Index].bScrolled)) At = List.IndexOfByPredicate([](const FNavItem& It) { return It.bScrolled; });
		if (At == INDEX_NONE) At = FMath::Clamp(Index, 0, List.Num() - 1);
	}
	bActive = true;

	bool bMoved = false;
	if (!bFresh)   // la primera pulsación solo enseña el marco
	{
		if (Dy != 0)
		{
			int32 J = At;
			while (List.IsValidIndex(J) && List[J].Group == List[At].Group) J += Dy;
			if (List.IsValidIndex(J))
			{
				while (J > 0 && List[J - 1].Group == List[J].Group) --J;
				At = J; bMoved = true;
			}
		}
		else if (Dx != 0)
		{
			const TSharedPtr<SWidget>& W = List[At].Widget;
			if (IsType(*W, TEXT("SSlider2"))) StaticCastSharedPtr<SSlider2>(W)->Nudge(Dx);
			else if (List.IsValidIndex(At + Dx) && List[At + Dx].Group == List[At].Group) { At += Dx; bMoved = true; }
		}
	}

	const FNavItem& It = List[At];
	Index = At; bWasScrolled = It.bScrolled;
	const bool bNew = It.Widget != Cur;
	SetFocus(It.Widget);
	if (bMoved) DustlineUiSfx(EDustlineUi::Hover);
	if (bNew || bMoved)
		for (const TSharedRef<SWidget>& P : It.Parents)
			if (IsType(*P, TEXT("SScrollBox"))) StaticCastSharedRef<SScrollBox>(P)->ScrollDescendantIntoView(It.Widget, true, EDescendantScrollDestination::IntoView, 12.f);

	if (bPress && !bFresh)
	{
		const TSharedPtr<SWidget> W = It.Widget;   // la pulsación puede rehacer la pantalla
		if (IsType(*W, TEXT("SButton"))) StaticCastSharedPtr<SButton>(W)->SimulateClick();
		else if (IsType(*W, TEXT("SToggle"))) StaticCastSharedPtr<SToggle>(W)->Press();
	}
}
