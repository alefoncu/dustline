#include "DustlineMenu.h"
#include "DustlineCar.h"
#include "DustlineUI.h"
#include "DustlineSettings.h"
#include "DustlineSoundGen.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "DustlineWorld.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Engine/Texture2D.h"
#include "Camera/PlayerCameraManager.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

using namespace DUI;

static APlayerController* PCOf(ADustlineCar* C) { return C && C->GetWorld() ? C->GetWorld()->GetFirstPlayerController() : nullptr; }
static const TCHAR* kVersion = TEXT("0.3");

// ------------------------------------------------------------------ brújula y mapa
namespace
{
	/** Rumbo de la cámara en grados de brújula (0 = norte = arriba del mapa, 90 = este). */
	float Heading(ADustlineCar* C)
	{
		APlayerController* PC = PCOf(C);
		const float Yaw = (PC && PC->PlayerCameraManager) ? PC->PlayerCameraManager->GetCameraRotation().Yaw : (C ? C->GetActorRotation().Yaw : 0.f);
		return FMath::Fmod(Yaw + 90.f + 720.f, 360.f);   // en el mundo +X es el este y +Y el sur (como en el mapa)
	}
	/** Brújula en cinta (como en los juegos de mundo abierto): el rumbo corre bajo la marca fija y el objetivo es un rombo ámbar. */
	class SCompassTape : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCompassTape) {}
			SLATE_ATTRIBUTE(float, Heading)
			SLATE_ATTRIBUTE(float, Goal)   // rumbo del objetivo (negativo: sin objetivo)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Head = A._Heading; Goal = A._Goal; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(820, 80); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			const float Target = Head.Get(0.f);
			Shown += FMath::FindDeltaAngleDegrees(Shown, Target) * (1.f - FMath::Exp(-12.f * FApp::GetDeltaTime()));
			Shown = FMath::Fmod(Shown + 360.f, 360.f);
			const FVector2D Sz = G.GetLocalSize(); const float W = (float)Sz.X, H = (float)Sz.Y, Cx = W * 0.5f, Span = 64.f, Ppd = Cx / Span;
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const FSlateBrush* Wb = FCoreStyle::Get().GetBrush("WhiteBrush");
			const TSharedRef<FSlateFontMeasure> FM = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const FSlateFontInfo F = Font(24.f, 2);
			static const TCHAR* Names[8] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SO"), TEXT("O"), TEXT("NO") };
			const int32 D0 = FMath::FloorToInt((Shown - Span) / 5.f) * 5, D1 = FMath::CeilToInt((Shown + Span) / 5.f) * 5;
			FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2D(W, 2), FSlateLayoutTransform(FVector2D(0, H - 3))), Wb, ESlateDrawEffect::None, FLinearColor(1, 1, 1, 0.20f) * Tint);
			for (int32 d = D0; d <= D1; d += 5)
			{
				const float Off = (float)d - Shown, Fade = 1.f - FMath::Square(FMath::Abs(Off) / Span);
				if (Fade <= 0.f) continue;
				const int32 B = ((d % 360) + 360) % 360; const float X = Cx + Off * Ppd;
				const bool bCard = B % 45 == 0, bMaj = B % 15 == 0; const float Hh = bCard ? 26.f : (bMaj ? 18.f : 9.f);
				FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2D(bCard ? 3 : 2, Hh), FSlateLayoutTransform(FVector2D(X - 1.f, H - 4.f - Hh))), Wb, ESlateDrawEffect::None, FLinearColor(1, 1, 1, (bCard ? 0.95f : (bMaj ? 0.6f : 0.32f)) * Fade) * Tint);
				if (bCard || (bMaj && B % 30 == 0))
				{
					const FString Lb = bCard ? FString(Names[B / 45]) : FString::FromInt(B); const FVector2D TS = FM->Measure(Lb, F);
					const FLinearColor Cc = B == 0 ? FLinearColor(1.f, 0.30f, 0.26f, 1.f) : FLinearColor(1, 1, 1, bCard ? 1.f : 0.55f);
					FSlateDrawElement::MakeText(Out, Layer + 2, G.ToPaintGeometry(TS, FSlateLayoutTransform(FVector2D(X - TS.X * 0.5f, H - 4.f - 28.f - TS.Y))), Lb, F, ESlateDrawEffect::None, FLinearColor(Cc.R, Cc.G, Cc.B, Cc.A * Fade) * Tint);
				}
			}
			const float GoalB = Goal.Get(-1.f);
			if (GoalB >= 0.f)
			{
				const float Dl = FMath::FindDeltaAngleDegrees(Shown, GoalB), Cl = FMath::Clamp(Dl, -Span + 5.f, Span - 5.f), X = Cx + Cl * Ppd, Y = H - 22.f, R = FMath::Abs(Dl) > Span - 5.f ? 7.f : 10.f;
				TArray<FVector2D> Dm = { FVector2D(X, Y - R), FVector2D(X + R, Y), FVector2D(X, Y + R), FVector2D(X - R, Y), FVector2D(X, Y - R) };
				FSlateDrawElement::MakeLines(Out, Layer + 3, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.75f) * Tint, true, 8.f);
				FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, Accent2() * Tint, true, 4.f);
			}
			TArray<FVector2D> Tri = { FVector2D(Cx - 9, 1), FVector2D(Cx + 9, 1), FVector2D(Cx, 15), FVector2D(Cx - 9, 1) };
			FSlateDrawElement::MakeLines(Out, Layer + 5, G.ToPaintGeometry(), Tri, ESlateDrawEffect::None, Accent() * Tint, true, 4.f);
			return Layer + 6;
		}
	private:
		TAttribute<float> Head, Goal; mutable float Shown = 0.f;
	};

	/** Cuentarrevoluciones de segmentos: blanco, ámbar y rojo en la zona de corte; parpadea al llegar al limitador. */
	class SRevBar : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRevBar) {}
			SLATE_ATTRIBUTE(float, Value)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Value = A._Value; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480, 30); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			const float T = FMath::Clamp(Value.Get(0.f), 0.f, 1.f);
			Shown += (T - Shown) * (1.f - FMath::Exp(-16.f * FApp::GetDeltaTime()));
			const FVector2D Sz = G.GetLocalSize(); const int32 N = 28; const float Gap = 4.f, W = ((float)Sz.X - Gap * (N - 1)) / N;
			const FSlateBrush* B = Box(FLinearColor::White, 1.5f); const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const bool bFlash = Shown > 0.95f && (int32)(FPlatformTime::Seconds() * 14.0) % 2 == 0;
			for (int32 i = 0; i < N; ++i)
			{
				const float t = (float)(i + 1) / N, Hh = (float)Sz.Y * (0.5f + 0.5f * t); const bool bRed = t > 0.82f, bLit = t <= Shown + 0.5f / N;
				FLinearColor C = bRed ? FLinearColor(1.f, 0.24f, 0.20f) : (t > 0.6f ? FMath::Lerp(Accent2(), Accent(), (t - 0.6f) / 0.22f) : FLinearColor(1.f, 1.f, 1.f));
				if (!bLit) C = bRed ? FLinearColor(1.f, 0.24f, 0.20f, 0.20f) : FLinearColor(1.f, 1.f, 1.f, 0.14f);
				else if (bFlash) C = FLinearColor(1.f, 0.9f, 0.85f);
				FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2D(W, Hh), FSlateLayoutTransform(FVector2D((W + Gap) * i, Sz.Y - Hh))), B, ESlateDrawEffect::None, C * Tint);
			}
			return Layer + 1;
		}
	private:
		TAttribute<float> Value; mutable float Shown = 0.f;
	};

	/** Líneas de velocidad en los bordes de la pantalla: aparecen con la velocidad y se aceleran con ella. */
	class SSpeedFx : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SSpeedFx) {}
			SLATE_ATTRIBUTE(float, Speed)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Speed = A._Speed; SetVisibility(EVisibility::HitTestInvisible); }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(10, 10); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			const float Target = FMath::SmoothStep(45.f, 140.f, Speed.Get(0.f));
			Shown += (Target - Shown) * (1.f - FMath::Exp(-3.f * FApp::GetDeltaTime()));
			if (Shown < 0.02f) return Layer;
			const FVector2D Sz = G.GetLocalSize(), Cn = Sz * 0.5f; const float MaxR = (float)Sz.Size() * 0.5f, Tm = (float)FPlatformTime::Seconds();
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			for (int32 i = 0; i < 38; ++i)
			{
				auto Hash = [i](float K) { return FMath::Frac(FMath::Sin((float)i * 12.9898f + K * 78.233f) * 43758.5453f); };
				const float Ang = Hash(1.f) * 2.f * PI, Ph = FMath::Frac(Tm * (0.45f + 0.9f * Shown) * (0.6f + 0.8f * Hash(2.f)) + Hash(3.f));
				const float R0 = MaxR * (0.50f + 0.42f * Ph), Len = MaxR * (0.04f + 0.20f * Shown) * (0.4f + Hash(4.f));
				const FVector2D Dir(FMath::Cos(Ang), FMath::Sin(Ang));
				TArray<FVector2D> L = { Cn + Dir * R0, Cn + Dir * (R0 + Len) };
				FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), L, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Shown * 0.20f * FMath::Sin(PI * Ph)) * Tint, true, 1.5f + 2.5f * Hash(5.f));
			}
			return Layer + 1;
		}
	private:
		TAttribute<float> Speed; mutable float Shown = 0.f;
	};

	/** Inclinómetro: horizonte artificial del coche (escora y cabeceo) para saber cuánto falta para volcar. */
	class SInclino : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SInclino) {}
			SLATE_ATTRIBUTE(float, Roll) SLATE_ATTRIBUTE(float, Pitch)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Roll = A._Roll; Pitch = A._Pitch; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(176, 176); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			const float K = 1.f - FMath::Exp(-10.f * FApp::GetDeltaTime());
			SR += (Roll.Get(0.f) - SR) * K; SP += (Pitch.Get(0.f) - SP) * K;
			const FVector2D Sz = G.GetLocalSize(), Cn = Sz * 0.5f; const float R = (float)FMath::Min(Sz.X, Sz.Y) * 0.5f - 4.f;
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const float Ar = FMath::Abs(SR);
			const FLinearColor HC = Ar > 26.f ? Red() : (Ar > 16.f ? Accent2() : FLinearColor(1.f, 1.f, 1.f, 0.95f));
			{ TArray<FVector2D> P; for (int32 i = 0; i <= 72; ++i) { const float A = 2.f * PI * i / 72.f; P.Add(Cn + FVector2D(R * FMath::Cos(A), R * FMath::Sin(A))); }
			  FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), P, ESlateDrawEffect::None, FLinearColor(1, 1, 1, 0.20f) * Tint, true, 3.f); }
			const float A = FMath::DegreesToRadians(-SR);
			const FVector2D U(FMath::Cos(A), FMath::Sin(A)), Nn(-FMath::Sin(A), FMath::Cos(A));
			for (int32 k = 0; k < 4; ++k)   // el horizonte y tres líneas de "suelo" que se desvanecen
			{
				const float D = FMath::Clamp(SP * R / 40.f, -R * 0.62f, R * 0.62f) + k * 15.f; if (D >= R * 0.92f) break;
				const float Hc = FMath::Sqrt(FMath::Max(R * R - D * D, 1.f)) * 0.93f; const FVector2D P0 = Cn + Nn * D;
				TArray<FVector2D> L = { P0 - U * Hc, P0 + U * Hc };
				FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), L, ESlateDrawEffect::None, (k == 0 ? HC : FLinearColor(HC.R, HC.G, HC.B, 0.30f / k)) * Tint, true, k == 0 ? 4.f : 2.f);
			}
			TArray<FVector2D> W1 = { Cn + FVector2D(-34, 0), Cn + FVector2D(-12, 0), Cn + FVector2D(-12, 9) }, W2 = { Cn + FVector2D(34, 0), Cn + FVector2D(12, 0), Cn + FVector2D(12, 9) };
			FSlateDrawElement::MakeLines(Out, Layer + 2, G.ToPaintGeometry(), W1, ESlateDrawEffect::None, Accent() * Tint, true, 5.f);
			FSlateDrawElement::MakeLines(Out, Layer + 2, G.ToPaintGeometry(), W2, ESlateDrawEffect::None, Accent() * Tint, true, 5.f);
			const TSharedRef<FSlateFontMeasure> FM = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const FSlateFontInfo F = Font(26.f, 1); const FString Tx = FString::Printf(TEXT("%d°"), FMath::RoundToInt(Ar)); const FVector2D TS = FM->Measure(Tx, F);
			FSlateDrawElement::MakeText(Out, Layer + 3, G.ToPaintGeometry(TS, FSlateLayoutTransform(Cn + FVector2D(-TS.X * 0.5f, R * 0.40f))), Tx, F, ESlateDrawEffect::None, FLinearColor(1, 1, 1, 0.9f) * Tint);
			return Layer + 4;
		}
	private:
		TAttribute<float> Roll, Pitch; mutable float SR = 0.f, SP = 0.f;
	};
	/** Motor en pocas palabras: "4.0 V8 Turbo", "2.0 L4", "6.5 V12 Biturbo". */
	FString EngineLabel(const FDustlineSetup& S)
	{
		if (S.bElectric) return FString::Printf(TEXT("Eléctrico %.0f kW"), S.EngineCC * 0.065f * 0.7457f);
		const int32 Cyl = ADustlineCar::EngineCylinders(S.EngineCC);
		const FString Layout = Cyl <= 3 ? FString::Printf(TEXT("%d cil."), Cyl) : (Cyl <= 5 ? FString::Printf(TEXT("L%d"), Cyl) : FString::Printf(TEXT("V%d"), Cyl));
		const TCHAR* Tb = S.Turbo > 1.6f ? TEXT(" Biturbo") : (S.Turbo > 0.05f ? TEXT(" Turbo") : TEXT(""));
		return FString::Printf(TEXT("%.1f %s%s"), S.EngineCC / 1000.f, *Layout, Tb);
	}
	/** Marcas del mapa: puntos de interés y el coche, sobre la imagen del mapa. */
	class SMapMarks : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMapMarks) {}
			SLATE_ARGUMENT(ADustlineCar*, Car)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Car = A._Car; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(820, 820); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			ADustlineCar* C = Car.Get(); if (!C) return Layer;
			const float Half = DustlineWorld::MapHalfCm(); const FVector2D Sz = G.GetLocalSize();
			auto ToMap = [&](const FVector& P) { return FVector2D((P.X + Half) / (2.f * Half) * Sz.X, (P.Y + Half) / (2.f * Half) * Sz.Y); };
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FSlateFontInfo F = Font(15.f, 1);
			const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const FVector2D Cm0 = ToMap(C->GetActorLocation());
			const TArray<DustlineWorld::FPoi>& Pl = DustlineWorld::Pois();
			if (Pl.IsValidIndex(C->ObjIdx) && !Pl[C->ObjIdx].bFound)   // línea hasta el objetivo
			{
				TArray<FVector2D> Ln = { Cm0, ToMap(Pl[C->ObjIdx].P) };
				FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), Ln, ESlateDrawEffect::None, FLinearColor(1.f, 0.78f, 0.25f, 0.55f), true, 2.f);
			}
			for (int32 Pi = 0; Pi < Pl.Num(); ++Pi)
			{
				const DustlineWorld::FPoi& P = Pl[Pi];
				const FVector2D M = ToMap(P.P);
				if (Pi == C->ObjIdx)   // anillo del objetivo
				{
					const float Rr = 13.f + 2.f * FMath::Sin(FPlatformTime::Seconds() * 4.0);
					TArray<FVector2D> Ring; for (int32 k = 0; k <= 32; ++k) { const float A = 2.f * PI * k / 32.f; Ring.Add(M + FVector2D(Rr * FMath::Cos(A), Rr * FMath::Sin(A))); }
					FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), Ring, ESlateDrawEffect::None, FLinearColor(1.f, 0.78f, 0.25f), true, 3.f);
				}
				const FLinearColor Cc = P.bFound ? FLinearColor(1.f, 0.78f, 0.25f) : FLinearColor(1.f, 1.f, 1.f, 0.9f);
				FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2D(14, 14), FSlateLayoutTransform(M - FVector2D(7, 7))), White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.6f));
				FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2D(10, 10), FSlateLayoutTransform(M - FVector2D(5, 5))), White, ESlateDrawEffect::None, Cc);
				const FString Label = P.bFound ? P.Name : FString::Printf(TEXT("%s ?"), DustlineWorld::PoiKindName(P.Kind));
				const FVector2D TextSize = FontMeasure->Measure(Label, F);
				constexpr double LabelGap = 11.0, Inset = 5.0;
				const double Right = M.X + LabelGap;
				const double X = Right + TextSize.X <= Sz.X - Inset ? Right : M.X - LabelGap - TextSize.X;
				const FVector2D TextPos(
					FMath::Clamp(X, Inset, FMath::Max(Inset, Sz.X - TextSize.X - Inset)),
					FMath::Clamp(M.Y - TextSize.Y * 0.5, Inset, FMath::Max(Inset, Sz.Y - TextSize.Y - Inset)));
				FSlateDrawElement::MakeText(Out, Layer + 2, G.ToPaintGeometry(TextSize, FSlateLayoutTransform(TextPos + FVector2D(1, 1))), Label, F, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.8f));
				FSlateDrawElement::MakeText(Out, Layer + 3, G.ToPaintGeometry(TextSize, FSlateLayoutTransform(TextPos)), Label, F, ESlateDrawEffect::None, Cc);
			}
			const FVector2D Cm = ToMap(C->GetActorLocation());
			const float R = FMath::DegreesToRadians(C->GetActorRotation().Yaw);
			auto Rot = [&](float fwd, float side) { return Cm + FVector2D(fwd * FMath::Cos(R) - side * FMath::Sin(R), fwd * FMath::Sin(R) + side * FMath::Cos(R)); };
			TArray<FVector2D> L = { Rot(14, 0), Rot(-9, 8), Rot(-4, 0), Rot(-9, -8), Rot(14, 0) };
			FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), L, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.7f), true, 6.f);
			FSlateDrawElement::MakeLines(Out, Layer + 5, G.ToPaintGeometry(), L, ESlateDrawEffect::None, FLinearColor(0.25f, 0.6f, 1.f), true, 3.f);
			return Layer + 6;
		}
	private:
		TWeakObjectPtr<ADustlineCar> Car;
	};
}

void FDustlineMenu::SetUIMode(bool bUI)
{
	APlayerController* PC = PCOf(Car.Get()); if (!PC) return;
	if (bUI) { PC->SetShowMouseCursor(true); FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); PC->SetInputMode(M); }
	else { PC->SetShowMouseCursor(false); PC->SetInputMode(FInputModeGameOnly()); }
}

void FDustlineMenu::Clear()
{
	if (GEngine && GEngine->GameViewport && Current.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(Current.ToSharedRef());
	Current.Reset();
}

void FDustlineMenu::Present(EScreen S, TSharedRef<SWidget> W)
{
	Clear();
	if (S != EScreen::Settings) PageBox.Reset();
	Screen = S; Current = W;
	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->AddViewportWidgetContent(W, 20);
	SetUIMode(true);
}

void FDustlineMenu::Start(bool bShowMain)
{
	FDustlineSettings::Get().ApplyGlobal();
	if (!HudWidget.IsValid() && GEngine && GEngine->GameViewport) { HudWidget = BuildHud(); GEngine->GameViewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 5); }
	if (!FadeW.IsValid() && GEngine && GEngine->GameViewport)
	{
		FadeA = MakeShared<float>(1.f); TSharedPtr<float> A = FadeA;
		FadeW = SNew(SBorder).BorderImage(Box(FLinearColor::Black, 0.f)).Visibility_Lambda([A]() { return *A > 0.01f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.BorderBackgroundColor_Lambda([A]() { *A = FMath::Max(0.f, *A - FApp::GetDeltaTime() * 1.5f); return FLinearColor(1.f, 1.f, 1.f, FMath::SmoothStep(0.f, 1.f, *A)); });
		GEngine->GameViewport->AddViewportWidgetContent(FadeW.ToSharedRef(), 100);
	}
	RestartHintTimer();
	if (bShowMain) ShowMain();
}
void FDustlineMenu::Flash() { if (FadeA.IsValid()) *FadeA = 1.f; }

void FDustlineMenu::Shutdown()
{
	Clear();
	if (GEngine && GEngine->GameViewport && HudWidget.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
	if (GEngine && GEngine->GameViewport && FadeW.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(FadeW.ToSharedRef());
	FadeW.Reset(); HudWidget.Reset(); Screen = EScreen::None;
}

void FDustlineMenu::RestartHintTimer() { DriveStart = FPlatformTime::Seconds(); }

void FDustlineMenu::ShowMain()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	Flash(); C->bPaused = false; C->EnterShowcase();
	Present(EScreen::Main, BuildMain());
}
void FDustlineMenu::ShowPause()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	C->bPaused = true;
	Present(EScreen::Pause, BuildPause());
}
void FDustlineMenu::ShowSettings()
{
	if (Screen == EScreen::Main || Screen == EScreen::Pause) Prev = Screen;
	Present(EScreen::Settings, BuildSettings());
}
void FDustlineMenu::StartDriving()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	Clear(); Screen = EScreen::None; SetUIMode(false);
	Flash(); C->bPaused = false; C->ExitShowcase(); RestartHintTimer();
}
void FDustlineMenu::Resume()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	Clear(); Screen = EScreen::None; SetUIMode(false);
	C->bPaused = false; RestartHintTimer();
}
void FDustlineMenu::OpenGarageFrom(EScreen Back)
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	Clear(); Screen = EScreen::None;
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	C->OpenGarage([Weak, Back]() { if (TSharedPtr<FDustlineMenu> M = Weak.Pin()) { if (Back == EScreen::Pause) M->ShowPause(); else M->ShowMain(); } });
}
void FDustlineMenu::OnEscape()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	if (C->bGarage) { C->CloseGarage(); return; }
	switch (Screen)
	{
	case EScreen::Settings: if (Prev == EScreen::Pause) ShowPause(); else ShowMain(); break;
	case EScreen::Pause: Resume(); break;
	case EScreen::None: ShowPause(); break;
	default: break;
	}
}
void FDustlineMenu::SetPage(int32 P)
{
	Page = P;
	if (PageBox.IsValid()) PageBox->SetContent(SNew(SAppear).Rise(10.f)[ BuildPage(P) ]);
}

// ------------------------------------------------------------------ pantalla principal
void FDustlineMenu::StepCar(int32 D)
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	const int32 N = ADustlineCar::NumModels(); C->SelectModel((C->Setup.Model + D + N) % N); C->SaveSetupToDisk();
	DustlineUiSfx(EDustlineUi::Tick);
}

TSharedRef<SWidget> FDustlineMenu::BuildMain()
{
	ADustlineCar* C = Car.Get();
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	auto In = [](TSharedRef<SWidget> W, float Delay) -> TSharedRef<SWidget> { return SNew(SAppear).Delay(Delay).SlideX(-110.f).Rise(0.f)[ W ]; };

	TSharedRef<SVerticalBox> Stack = SNew(SVerticalBox);
	Stack->AddSlot().AutoHeight().HAlign(HAlign_Left)[ In(Tag(TEXT("OFF-ROAD  ·  MUNDO ABIERTO"), Accent(), FLinearColor::Black, 21.f), 0.00f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[ In(SNew(SSkew)[ Text(TEXT("DUSTLINE"), 188.f, Label(), 1) ], 0.05f) ];
	Stack->AddSlot().AutoHeight().Padding(8, 0, 0, 0)[ In(Text(TEXT("CONDUCE. MODIFICA. DOMINA EL TERRENO."), 25.f, Label2(), 2), 0.10f) ];
	Stack->AddSlot().AutoHeight()[ Spacer(44.f) ];
	Stack->AddSlot().AutoHeight()[ In(MenuItem(TEXT("01"), TEXT("Conducir"), [Weak]() { if (auto M = Weak.Pin()) M->StartDriving(); }, true), 0.14f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ In(MenuItem(TEXT("02"), TEXT("Taller"), [Weak]() { if (auto M = Weak.Pin()) M->OpenGarageFrom(EScreen::Main); }, false), 0.19f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ In(MenuItem(TEXT("03"), TEXT("Ajustes"), [Weak]() { if (auto M = Weak.Pin()) M->ShowSettings(); }, false), 0.24f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ In(MenuItem(TEXT("04"), TEXT("Salir"), [Weak]() { if (auto M = Weak.Pin()) if (APlayerController* PC = PCOf(M->Car.Get())) PC->ConsoleCommand(TEXT("quit")); }, false), 0.29f) ];

	// ficha del vehículo (derecha): nombre grande, motor y tres barras de segmentos
	auto Stats = [C]() { return C ? C->GarageStats() : ADustlineCar::FGarageStats(); };
	TSharedRef<SHorizontalBox> Dots = SNew(SHorizontalBox);
	for (int32 i = 0; i < ADustlineCar::NumModels(); ++i)
		Dots->AddSlot().AutoWidth().Padding(4, 0).VAlign(VAlign_Center)
		[ SNew(SSkew)[ SNew(SBox).WidthOverride(14.f).HeightOverride(24.f)[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 2.f)).BorderBackgroundColor_Lambda([C, i]() { return C && C->Setup.Model == i ? FSlateColor(Accent()) : FSlateColor(FLinearColor(1, 1, 1, 0.22f)); }) ] ] ];
	TSharedRef<SWidget> Card = Glass(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ Tag(TEXT("VEHÍCULO"), Accent(), FLinearColor::Black, 17.f) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(20.f, 2)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? FString::Printf(TEXT("%d / %d"), C->Setup.Model + 1, ADustlineCar::NumModels()) : FString()); }) ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[ SNew(SSkew)[ SNew(STextBlock).Font(Font(96.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { return FText::FromString(C ? Up(ADustlineCar::ModelName(C->Setup.Model)) : FString()); }) ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 0)[ SNew(STextBlock).Font(Font(23.f, 2)).ColorAndOpacity(Accent2()).Text_Lambda([C]() { return FText::FromString(C ? Up(EngineLabel(C->Setup)) : FString()); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 22, 0, 0)[ StatBar(TEXT("Potencia"), [Stats]() { return Stats().PeakHP / 480.f; }, [Stats]() { return FString::Printf(TEXT("%.0f CV"), Stats().PeakHP); }, 450.f) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ StatBar(TEXT("Velocidad máx."), [Stats]() { return Stats().VMaxKmh / 230.f; }, [Stats]() { return FString::Printf(TEXT("%.0f km/h"), Stats().VMaxKmh); }, 450.f) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ StatBar(TEXT("Ligereza"), [Stats]() { return 1.f - (Stats().Mass - 700.f) / 2800.f; }, [Stats]() { return FString::Printf(TEXT("%.0f kg"), Stats().Mass); }, 450.f) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0).HAlign(HAlign_Center)
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("<"), [Weak]() { if (auto M = Weak.Pin()) M->StepCar(-1); }, EBtn::Round, 0.f, 30.f) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(20, 0)[ Dots ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT(">"), [Weak]() { if (auto M = Weak.Pin()) M->StepCar(1); }, EBtn::Round, 0.f, 30.f) ] ],
		30.f, FMargin(32, 26, 32, 28));

	auto HintKey = [](const TCHAR* K, const TCHAR* L) -> TSharedRef<SWidget>
	{ return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyCap(K, 16.f) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 28, 0)[ Text(Up(FString(L)), 17.f, Label2(), 2) ]; };

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.90f)).To(Col(0, 0, 0, 0.0f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Right)[ SNew(SBox).WidthOverride(760.f)[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.0f)).To(Col(0, 0, 0, 0.62f)) ] ]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(300.f)[ SNew(SGradient).Horizontal(false).From(Col(0, 0, 0, 0.f)).To(Col(0, 0, 0, 0.7f)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).Padding(96, 0, 0, 0)[ SNew(SAppear).Rise(0.f).SlideX(-60.f)[ SNew(SSkew)[ SNew(SBox).WidthOverride(7.f)[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ] ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(150, 0, 0, 20)[ Stack ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0, 90, 80, 0)[ SNew(SAppear).Delay(0.25f).SlideX(110.f).Rise(0.f)[ Card ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(150, 0, 0, 46)
		[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("Intro"), TEXT("Conducir")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("←  →"), TEXT("Vehículo")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("Esc"), TEXT("Ajustes y pausa")) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 80, 46)[ Text(FString::Printf(TEXT("VERSIÓN %s  ·  UNREAL ENGINE 5.8"), kVersion), 17.f, Label3(), 2) ];
}

// ------------------------------------------------------------------ pausa
TSharedRef<SWidget> FDustlineMenu::BuildPause()
{
	ADustlineCar* C = Car.Get();
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	auto In = [](TSharedRef<SWidget> W, float Delay) -> TSharedRef<SWidget> { return SNew(SAppear).Delay(Delay).SlideX(-110.f).Rise(0.f)[ W ]; };
	auto Info = [](TFunction<FString()> F) -> TSharedRef<SWidget>
	{ return SNew(SSkew)[ SNew(SBorder).BorderImage(Box(Col(255, 255, 255, 0.10f), 2.f)).Padding(FMargin(16, 5, 16, 6))[ SNew(STextBlock).Font(Font(21.f, 2)).ColorAndOpacity(Label()).Text_Lambda([F]() { return FText::FromString(F()); }) ] ]; };

	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Left)[ In(Tag(TEXT("PARTIDA EN CURSO"), Accent(), FLinearColor::Black, 21.f), 0.f) ];
	V->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[ In(SNew(SSkew)[ Text(TEXT("PAUSA"), 168.f, Label(), 1) ], 0.04f) ];
	V->AddSlot().AutoHeight().Padding(6, 0, 0, 0)
	[ In(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)[ Info([C]() { return C ? Up(ADustlineCar::ModelName(C->Setup.Model)) : FString(); }) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)[ Info([C]() { return C ? Up(C->WeatherLabel) : FString(); }) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)[ Info([C]() { return C ? FString::Printf(TEXT("%.0f °C"), C->TempC) : FString(); }) ]
		+ SHorizontalBox::Slot().AutoWidth()[ Info([C]() { return C ? Up(C->SurfaceName) : FString(); }) ], 0.09f) ];
	V->AddSlot().AutoHeight()[ Spacer(40.f) ];
	V->AddSlot().AutoHeight()[ In(MenuItem(TEXT("01"), TEXT("Reanudar"), [Weak]() { if (auto M = Weak.Pin()) M->Resume(); }, true), 0.13f) ];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ In(MenuItem(TEXT("02"), TEXT("Taller"), [Weak]() { if (auto M = Weak.Pin()) M->OpenGarageFrom(EScreen::Pause); }, false), 0.18f) ];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ In(MenuItem(TEXT("03"), TEXT("Ajustes"), [Weak]() { if (auto M = Weak.Pin()) M->ShowSettings(); }, false), 0.23f) ];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ In(MenuItem(TEXT("04"), TEXT("Menú principal"), [Weak]() { if (auto M = Weak.Pin()) M->ShowMain(); }, false), 0.28f) ];

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.38f), 0.f)) ]
		+ SOverlay::Slot()[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.86f)).To(Col(0, 0, 0, 0.0f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Left).Padding(96, 0, 0, 0)[ SNew(SAppear).Rise(0.f).SlideX(-60.f)[ SNew(SSkew)[ SNew(SBox).WidthOverride(7.f)[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ] ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(150, 0, 0, 20)[ V ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(150, 0, 0, 46)
		[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyCap(TEXT("Esc"), 16.f) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[ Text(TEXT("REANUDAR"), 17.f, Label2(), 2) ] ];
}

// ------------------------------------------------------------------ ajustes
TSharedRef<SWidget> FDustlineMenu::BuildPage(int32 P)
{
	ADustlineCar* C = Car.Get();
	FDustlineSettings& S = FDustlineSettings::Get();
	UWorld* W = C ? C->GetWorld() : nullptr;
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	auto Add = [&V](TSharedRef<SWidget> X) { V->AddSlot().AutoHeight()[ X ]; };
	const FString Pct = TEXT("%");

	if (P == 0) // Gráficos
	{
		Add(Section(TEXT("Pantalla")));
		Add(Group({
			Row(TEXT("Modo de ventana"), Segmented({ TEXT("Ventana"), TEXT("Pantalla completa") }, []() { return DustlineGfx::IsFullscreen() ? 1 : 0; }, [W](int32 I) { DustlineGfx::SetFullscreen(W, I == 1); })),
			Row(TEXT("Sincronización vertical"), SNew(SToggle).IsOn_Lambda([]() { return DustlineGfx::GetVSync(); }).OnToggled(FOnBooleanValueChanged::CreateLambda([W](bool B) { DustlineGfx::SetVSync(W, B); })), TEXT("Evita cortes en la imagen a cambio de algo de latencia")),
			Row(TEXT("Límite de fotogramas"), Segmented({ TEXT("30"), TEXT("60"), TEXT("Sin límite") }, []() { const int32 L = DustlineGfx::GetFpsLimit(); return L == 30 ? 0 : (L == 60 ? 1 : 2); }, [W](int32 I) { DustlineGfx::SetFpsLimit(W, I == 0 ? 30 : (I == 1 ? 60 : 0)); })) }));
		Add(Section(TEXT("Calidad")));
		Add(Group({
			Row(TEXT("Calidad general"), Segmented({ TEXT("Baja"), TEXT("Media"), TEXT("Alta"), TEXT("Máxima") }, []() { return DustlineGfx::GetQuality(); }, [W](int32 I) { DustlineGfx::SetQuality(W, I); }), TEXT("Sombras, vegetación, texturas y distancia de dibujado")),
			Row(TEXT("Antialiasing"), Segmented({ TEXT("Rápido"), TEXT("Fino") }, [&S]() { return S.Aa; }, [&S](int32 I) { S.Aa = I; S.ApplyGlobal(); S.Save(); }), TEXT("«Fino» (TSR) suaviza mejor los bordes pero cuesta unos 15 fps en un Mac pequeño")),
			SliderRow(TEXT("Escala de render"), 50.f, 100.f, [&S]() { return S.RenderScale; }, [&S](float V2) { S.RenderScale = V2; S.ApplyGlobal(); }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f) }));
		Add(SNew(SBox).Padding(FMargin(20, 12, 20, 0))[ Text(TEXT("Bajar la escala de render es lo que más fotogramas por segundo gana en un Mac con poca memoria."), 15.f, Label2(), 0, true) ]);
	}
	else if (P == 1) // Juego
	{
		Add(Section(TEXT("Conducción")));
		Add(Group({
			Row(TEXT("Cámara"), Segmented({ TEXT("Cercana"), TEXT("Media"), TEXT("Lejana"), TEXT("Conductor") }, [C]() { return C ? C->CamMode : 0; }, [C](int32 I) { if (C) C->CamMode = I; }), TEXT("También con la tecla C")),
			SliderRow(TEXT("Campo de visión"), 60.f, 110.f, [&S]() { return S.Fov; }, [&S](float V2) { S.Fov = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f°"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 1.f),
			Row(TEXT("Unidades de velocidad"), Segmented({ TEXT("km/h"), TEXT("mph") }, [&S]() { return S.Units; }, [&S](int32 I) { S.Units = I; S.Save(); })) }));
		Add(Section(TEXT("Asistencias")));
		Add(Group({
			Row(TEXT("Manejo arcade"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bArcade; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bArcade = B; S.Save(); })), TEXT("Agarre generoso, dirección directa, más empuje en cuesta y barro, sin calados por golpe y con ayuda para no hacer trompos ni volcar en curva. Apagado: simulación completa.")),
			Row(TEXT("Cambio"), Segmented({ TEXT("Automático"), TEXT("Manual") }, [&S]() { return S.bManual ? 1 : 0; }, [&S](int32 I) { S.bManual = I == 1; S.Save(); }), TEXT("En manual: E sube, Q baja. En punto muerto y casi parado, Q pone marcha atrás. W acelera también en R.")),
			Row(TEXT("ABS"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bAbs; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bAbs = B; S.Save(); })), TEXT("Sin ABS las ruedas se bloquean al frenar fuerte y el coche desliza")),
			Row(TEXT("Control de tracción y estabilidad"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bTc; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bTc = B; S.Save(); })), TEXT("Recorta el gas si patinan las ruedas y frena una rueda si el coche se cruza (ESC en los modelos que lo traen). Sin él, a fondo en barro o nieve el coche se entierra")) }));
		Add(SNew(SBox).Padding(FMargin(20, 12, 20, 0))[ Text(TEXT("El clima no se elige: cambia solo y depende de la zona del mapa. Frentes de lluvia y nieve cruzan con el viento, la montaña es más fría y el suelo se moja, se embarra, se hiela o se cubre de nieve poco a poco."), 15.f, Label2(), 0, true) ]);
		Add(Section(TEXT("Sonido")));
		Add(Group({ SliderRow(TEXT("Volumen"), 0.f, 100.f, [&S]() { return S.Volume; }, [&S](float V2) { S.Volume = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f) }));
		Add(Section(TEXT("Interfaz")));
		Add(Group({
			Row(TEXT("Mostrar velocímetro"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bHUD; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bHUD = B; S.Save(); }))),
			Row(TEXT("Mostrar atajos de teclado"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bHints; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bHints = B; S.Save(); }))) }));
	}
	else if (P == 2) // Controles
	{
		auto Keys = [](std::initializer_list<const TCHAR*> L) -> TSharedRef<SWidget> { TSharedRef<SHorizontalBox> H = SNew(SHorizontalBox); for (const TCHAR* K : L) H->AddSlot().AutoWidth().Padding(4, 0, 0, 0)[ KeyCap(K) ]; return H; };
		Add(Section(TEXT("Conducción")));
		Add(Group({ Row(TEXT("Acelerar / frenar y marcha atrás"), Keys({ TEXT("W"), TEXT("S") })), Row(TEXT("Girar"), Keys({ TEXT("A"), TEXT("D") })), Row(TEXT("Freno de mano"), Keys({ TEXT("Espacio") })),
			Row(TEXT("Turbo"), Keys({ TEXT("Shift") })), Row(TEXT("Enderezar (mantener: campamento)"), Keys({ TEXT("R") })) }));
		Add(Section(TEXT("Juego")));
		Add(Group({ Row(TEXT("Cambiar de cámara"), Keys({ TEXT("C") })), Row(TEXT("Bloquear diferenciales"), Keys({ TEXT("B") })), Row(TEXT("Reductora (parado o muy despacio)"), Keys({ TEXT("L") })), Row(TEXT("Cambio manual: subir / bajar"), Keys({ TEXT("E"), TEXT("Q") })), Row(TEXT("Presión de neumáticos (normal / reducida / baja)"), Keys({ TEXT("T") })), Row(TEXT("Cabrestante: enganchar o soltar"), Keys({ TEXT("F") })),
			Row(TEXT("Cabrestante: recoger / soltar cable"), Keys({ TEXT("V"), TEXT("X") })), Row(TEXT("Taller"), Keys({ TEXT("G") })), Row(TEXT("Mapa"), Keys({ TEXT("M") })), Row(TEXT("Elegir objetivo (con el mapa abierto)"), Keys({ TEXT("\u2190"), TEXT("\u2192") })), Row(TEXT("Pausa y menú"), Keys({ TEXT("Esc") })) }));
			Add(Section(TEXT("Mando")));
			Add(Group({ Row(TEXT("Acelerar / frenar y marcha atrás"), Keys({ TEXT("RT"), TEXT("LT") }), TEXT("Gatillos analógicos: se dosifica el gas")), Row(TEXT("Girar"), Keys({ TEXT("Stick izq.") })),
				Row(TEXT("Freno de mano / turbo"), Keys({ TEXT("A"), TEXT("X") })), Row(TEXT("Cámara / bloqueos"), Keys({ TEXT("Y"), TEXT("B") })),
				Row(TEXT("Mapa / reductora / taller"), Keys({ TEXT("Cruceta \u2191"), TEXT("\u2193"), TEXT("\u2192") })), Row(TEXT("Cambio manual"), Keys({ TEXT("LB"), TEXT("RB") })),
				Row(TEXT("Presión de neumáticos"), Keys({ TEXT("Cruceta ←") })), Row(TEXT("Cabrestante: enganchar / recoger"), Keys({ TEXT("Stick izq. (pulsar)"), TEXT("Stick der. (pulsar)") })),
				Row(TEXT("Enderezar / pausa"), Keys({ TEXT("View"), TEXT("Menu") })) }));
	}
	else // Acerca de
	{
		Add(SNew(SBox).Padding(FMargin(0, 24, 0, 8)).HAlign(HAlign_Center)[ Text(TEXT("Dustline"), 64.f, Label(), 1) ]);
		Add(SNew(SBox).HAlign(HAlign_Center)[ Text(FString::Printf(TEXT("Versión %s  ·  Unreal Engine 5.8"), kVersion), 18.f, Label2()) ]);
		Add(Section(TEXT("Créditos")));
		Add(Group({
			Row(TEXT("Carrocerías"), Text(TEXT("Modelado propio"), 18.f, Label2())),
			Row(TEXT("Sonidos de choque"), Text(TEXT("Kenney · CC0"), 18.f, Label2())),
			Row(TEXT("Texturas del terreno"), Text(TEXT("ambientCG · CC0"), 18.f, Label2())),
			Row(TEXT("Vegetación y rocas"), Text(TEXT("Poly Haven · CC0"), 18.f, Label2())),
			Row(TEXT("Código"), Text(TEXT("MIT · github.com/alefoncu/dustline"), 18.f, Label2())) }));
		Add(Section(TEXT("Datos")));
		Add(Group({ Row(TEXT("Restablecer ajustes"), Button(TEXT("Restablecer"), [this]() { FDustlineSettings D; FDustlineSettings::Get() = D; D.Save(); D.ApplyGlobal(); SetPage(Page); }, EBtn::Danger, 0.f, 18.f), TEXT("Vuelve a los valores de fábrica (no borra tus coches del garaje)")) }));
	}
	return SNew(SBox).Padding(FMargin(0, 0, 0, 30))[ V ];
}

TSharedRef<SWidget> FDustlineMenu::BuildSettings()
{
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	const TArray<FString> Names = { TEXT("Gráficos"), TEXT("Juego"), TEXT("Controles"), TEXT("Acerca de") };

	SAssignNew(PageBox, SBox)[ BuildPage(Page) ];

	TSharedRef<SWidget> Header = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SSkew)[ Text(TEXT("AJUSTES"), 104.f, Label(), 1) ] ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 0, 0)
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ KeyCap(TEXT("Esc"), 16.f) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("Listo"), [Weak]() { if (auto M = Weak.Pin()) M->OnEscape(); }, EBtn::Primary, 0.f, 22.f) ] ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(6, 10, 0, 18)[ Segmented(Names, [Weak]() { auto M = Weak.Pin(); return M.IsValid() ? M->Page : 0; }, [Weak](int32 I) { if (auto M = Weak.Pin()) M->SetPage(I); }, 25.f) ];

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.74f), 0.f)) ]
		+ SOverlay::Slot()[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.5f)).To(Col(0, 0, 0, 0.0f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Fill).Padding(0, 44, 0, 36)
		[ SNew(SAppear).Rise(18.f)
			[ SNew(SBox).WidthOverride(1320.f)
				[ SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ Header ]
					+ SVerticalBox::Slot().FillHeight(1.f)[ SNew(SScrollBox).ScrollBarVisibility(EVisibility::Collapsed) + SScrollBox::Slot()[ PageBox.ToSharedRef() ] ] ] ] ];
}

// ------------------------------------------------------------------ HUD
TSharedRef<SWidget> FDustlineMenu::BuildHud()
{
	ADustlineCar* C = Car.Get();
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	FDustlineSettings* S = &FDustlineSettings::Get();
	auto Driving = [C, Weak]() { auto M = Weak.Pin(); return C && M.IsValid() && M->Screen == EScreen::None && !C->bGarage && !C->bShowcase; };
	auto Speed = [C, S]() { const float V = C ? C->SpeedKmh : 0.f; return S->Units == 1 ? V * 0.621371f : V; };
	auto RpmFrac = [C]() { return C && C->Sp.Redline > 0.f ? FMath::Clamp(C->Rpm / C->Sp.Redline, 0.f, 1.f) : 0.f; };

	// ---- velocidad, marcha y revoluciones (abajo a la derecha) ----
	TSharedRef<SWidget> GearBox = SNew(SBox).WidthOverride(112.f).HeightOverride(112.f)
		[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 4.f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.BorderBackgroundColor_Lambda([RpmFrac]() { return RpmFrac() > 0.95f && (int32)(FPlatformTime::Seconds() * 14.0) % 2 == 0 ? FSlateColor(Red()) : FSlateColor(Accent()); })
			[ SNew(STextBlock).Font(Font(92.f, 1)).ColorAndOpacity(FLinearColor::Black).Text_Lambda([C]()
				{ if (!C) return FText(); return FText::FromString(C->Gear < 0 ? FString(TEXT("R")) : (C->Gear == 0 ? FString(TEXT("N")) : (C->Sp.bElectric ? FString(TEXT("D")) : FString::FromInt(C->Gear)))); }) ] ];
	TSharedRef<SWidget> SpeedBlock = SNew(SSkew)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ GearBox ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(22, 0, 0, 0)
				[ SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(SBox).WidthOverride(340.f).HAlign(HAlign_Right)[ SNew(STextBlock).Font(Font(188.f, 1)).ColorAndOpacity(Label()).Text_Lambda([Speed]() { return FText::FromString(FString::FromInt(FMath::RoundToInt(Speed()))); }) ] ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, -22, 4, 0)[ SNew(STextBlock).Font(Font(28.f, 2)).ColorAndOpacity(Accent()).Text_Lambda([S]() { return FText::FromString(S->Units == 1 ? TEXT("MPH") : TEXT("KM/H")); }) ] ] ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ SNew(SBox).WidthOverride(474.f).HeightOverride(34.f)[ SNew(SRevBar).Value_Lambda(RpmFrac) ] ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
			[ SNew(SBox).WidthOverride(474.f)
				[ SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(20.f, 2)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? FString::Printf(TEXT("%d RPM"), FMath::RoundToInt(C->Rpm / 10.f) * 10) : FString()); }) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[ SNew(SHorizontalBox).Visibility_Lambda([C]() { return C && !C->Sp.bElectric && C->Setup.Turbo > 0.05f ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[ Text(TEXT("TURBO"), 18.f, Label2(), 2) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(170.f).HeightOverride(10.f)[ SNew(SMeter).Color(Cyan()).Value_Lambda([C]() { return C ? C->TurboSpool : 0.f; }) ] ] ] ] ] ];

	// ---- avisos urgentes (volcado, calado): rótulo rojo en el centro ----
	TSharedRef<SWidget> Alert = SNew(SBox).Visibility_Lambda([C]() { return C && (C->bOverturned || C->bHydrolock || C->bStalled) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SSkew)[ SNew(SBorder).BorderImage(Box(Col(255, 62, 56, 0.94f), 3.f)).Padding(FMargin(34, 8, 34, 12))
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(58.f, 1)).ColorAndOpacity(FLinearColor::White).Text_Lambda([C]()
					{ if (!C) return FText(); return FText::FromString(C->bOverturned ? TEXT("VOLCADO") : (C->bHydrolock ? TEXT("MOTOR HIDROBLOQUEADO") : TEXT("MOTOR AHOGADO"))); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(22.f, 2)).ColorAndOpacity(FLinearColor(1, 1, 1, 0.9f)).Text_Lambda([C]()
					{ if (!C) return FText(); return FText::FromString(C->bOverturned ? TEXT("PULSA R  ·  MANTÉN R: CAMPAMENTO") : (C->bHydrolock ? TEXT("AL TALLER (G)") : TEXT("SUELTA EL GAS Y VUELVE A ARRANCAR"))); }) ] ] ] ];

	// ---- tracción: un punto por rueda que se pone naranja al patinar ----
	auto WheelDot = [C](int32 i) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(18.f).HeightOverride(30.f)
			[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 3.f))
				.BorderBackgroundColor_Lambda([C, i]() { const float S2 = C ? C->SlipVis[i] : 0.f; return FMath::Lerp(FLinearColor(1, 1, 1, 0.28f), FLinearColor(1.f, 0.35f, 0.15f, 1.f), FMath::Clamp(S2 * 1.6f, 0.f, 1.f)); }) ];
	};
	TSharedRef<SWidget> TractionW = SNew(SBox).Visibility_Lambda([C]() { return C && C->StuckKind ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[ SNew(SSkew)[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 7)[ WheelDot(0) ] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 0, 7)[ WheelDot(1) ] ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ WheelDot(2) ] + SHorizontalBox::Slot().AutoWidth()[ WheelDot(3) ] ] ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(22, 0, 6, 0)
			[ SNew(STextBlock).Font(Font(24.f, 2)).ColorAndOpacity(Label()).Text_Lambda([C]()
				{
					if (!C) return FText();
					if (C->StuckKind == 1) return FText::FromString(TEXT("ATASCADO: las ruedas giran en vacío\nSuelta gas, marcha atrás, bloqueo (B) o R"));
					if (C->StuckKind == 2) return FText::FromString(TEXT("BLOQUEADO: algo te frena\nRetrocede y busca otra línea"));
					return FText::FromString(TEXT("PATINANDO"));
				}) ], 26.f, FMargin(22, 14)) ];

	// ---- estado de conducción (abajo a la izquierda): inclinómetro, estado, superficie, pendiente y agarre ----
	auto StateCol = [C]() -> FLinearColor
	{
		if (!C) return FLinearColor::White;
		switch (C->DriveState)
		{
		case ADustlineCar::EDrive::Agarre: return FLinearColor(0.30f, 0.90f, 0.50f);
		case ADustlineCar::EDrive::Limite: return FLinearColor(1.f, 0.78f, 0.22f);
		case ADustlineCar::EDrive::Derrape: case ADustlineCar::EDrive::Patina: case ADustlineCar::EDrive::Bloquea: return FLinearColor(1.f, 0.42f, 0.18f);
		case ADustlineCar::EDrive::Atascado: case ADustlineCar::EDrive::Volcado: return FLinearColor(1.f, 0.27f, 0.23f);
		case ADustlineCar::EDrive::Flota: return FLinearColor(0.40f, 0.78f, 1.f);
		default: return FLinearColor(0.88f, 0.9f, 0.94f);
		}
	};
	auto GripDot = [C](int32 i) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(17.f).HeightOverride(27.f)
			[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 3.f))
				.BorderBackgroundColor_Lambda([C, i]()
				{
					const float U = C ? C->GripUse[i] : 0.f; const bool bAir = !C || !C->Wh[i].Contact;
					if (bAir) return FLinearColor(1, 1, 1, 0.12f);
					const FLinearColor G(0.30f, 0.90f, 0.50f, 0.95f), A(1.f, 0.78f, 0.22f, 1.f), R(1.f, 0.30f, 0.18f, 1.f);
					return U < 0.8f ? FMath::Lerp(FLinearColor(0.30f, 0.90f, 0.50f, 0.55f), G, FMath::Clamp(U / 0.8f, 0.f, 1.f)) : (U < 1.f ? FMath::Lerp(G, A, (U - 0.8f) / 0.2f) : FMath::Lerp(A, R, FMath::Clamp((U - 1.f) / 0.45f, 0.f, 1.f)));
				}) ];
	};
	TSharedRef<SWidget> StateW = Glass(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SInclino).Roll_Lambda([C]() { return C ? C->BodyRollDeg : 0.f; }).Pitch_Lambda([C]() { return C ? C->PitchDeg : 0.f; }) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24, 0, 0, 0)
		[ SNew(SBox).MinDesiredWidth(250.f)
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SSkew)[ SNew(STextBlock).Font(Font(58.f, 1)).ColorAndOpacity_Lambda(StateCol).Text_Lambda([C]() { return FText::FromString(C ? Up(C->StateText) : FString()); }) ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(2, 0, 0, 10)[ SNew(STextBlock).Font(Font(21.f, 2)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? Up(C->SurfaceText) : FString()); }) ]
				+ SVerticalBox::Slot().AutoHeight()
				[ SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[ SNew(SSkew)[ SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)[ GripDot(0) ] + SHorizontalBox::Slot().AutoWidth()[ GripDot(1) ] ]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)[ GripDot(2) ] + SHorizontalBox::Slot().AutoWidth()[ GripDot(3) ] ] ] ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(20, 0, 0, 0)
					[ SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font(32.f, 1)).ColorAndOpacity_Lambda([C]() { const float Sl = C ? C->SlopeDeg : 0.f; return Sl > 3.f ? FSlateColor(Accent2()) : (Sl < -3.f ? FSlateColor(Cyan()) : FSlateColor(Label())); }).Text_Lambda([C]()
							{
								if (!C) return FText();
								const float Sl = C->SlopeDeg;
								if (Sl > 3.f) return FText::FromString(FString::Printf(TEXT("SUBIDA %d°"), FMath::RoundToInt(Sl)));
								if (Sl < -3.f) return FText::FromString(FString::Printf(TEXT("BAJADA %d°"), FMath::RoundToInt(-Sl)));
								return FText::FromString(TEXT("LLANO"));
							}) ]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font(19.f, 2)).ColorAndOpacity(Label2()).Text_Lambda([C]()
							{
								if (!C) return FText();
								if (C->SpeedKmh > 8.f && FMath::Abs(C->SideslipDeg) > 4.f) return FText::FromString(FString::Printf(TEXT("DERIVA %d°"), FMath::RoundToInt(FMath::Abs(C->SideslipDeg))));
								return FText();
							}) ] ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[ SNew(STextBlock).Font(Font(18.f, 2)).ColorAndOpacity(Accent2()).Text_Lambda([C]()
					{
						if (!C) return FText();
						FString T;
						if (C->bAbsActive) T += TEXT("ABS  ");
						if (C->TcCut < 0.9f) T += TEXT("TC  ");
						if (C->bEscActive) T += TEXT("ESC  ");
						if (C->bHdcActive) T += TEXT("DESCENSO  ");
						if (C->bDiffLock) T += TEXT("BLOQUEO  ");
						if (C->bLowRange) T += TEXT("REDUCTORA  ");
						if (C->bWinch) T += FString::Printf(TEXT("CABRESTANTE %.0f kN  "), C->WinchTension / 1000.f);
						if (C->TirePress == 1) T += TEXT("PRESIÓN REDUCIDA  "); else if (C->TirePress == 2) T += TEXT("PRESIÓN BAJA  ");
						if (C->MaxChurn() > 0.45f) T += TEXT("SUELO BATIDO");
						return FText::FromString(T);
					}) ] ] ],
		26.f, FMargin(26, 20, 30, 20));

	// ---- avisos del terreno (pendiente, vuelco, caída...): banda ámbar o roja bajo la brújula ----
	TSharedRef<SWidget> WarnW = SNew(SBox).Visibility_Lambda([C]() { return C && C->WarnLevel > 0 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SSkew)[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 3.f)).BorderBackgroundColor_Lambda([C]() { return C && C->WarnLevel >= 2 ? FSlateColor(FLinearColor(1.f, 0.24f, 0.20f, 0.95f)) : FSlateColor(FLinearColor(1.f, 0.76f, 0.16f, 0.95f)); }).Padding(FMargin(30, 6, 30, 9))
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(40.f, 1)).ColorAndOpacity_Lambda([C]() { return C && C->WarnLevel >= 2 ? FSlateColor(FLinearColor::White) : FSlateColor(FLinearColor::Black); }).Text_Lambda([C]() { return FText::FromString(C ? Up(C->WarnText) : FString()); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(19.f, 2)).ColorAndOpacity_Lambda([C]() { return C && C->WarnLevel >= 2 ? FSlateColor(FLinearColor(1, 1, 1, 0.92f)) : FSlateColor(FLinearColor(0, 0, 0, 0.72f)); }).Text_Lambda([C]() { return FText::FromString(C ? Up(C->WarnSub) : FString()); }) ] ] ] ];

	TSharedRef<SWidget> CompassW = SNew(SCompassTape).Heading_Lambda([C]() { return Heading(C); }).Goal_Lambda([C]() { FString K; float D, B; return C && C->ObjectiveInfo(K, D, B) ? B : -1.f; });

	// ---- arriba a la izquierda: coche y objetivo ----
	TSharedRef<SWidget> CarTag = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ SNew(SSkew)[ SNew(SBorder).BorderImage(Box(Accent(), 2.f)).Padding(FMargin(18, 3, 18, 5))[ SNew(STextBlock).Font(Font(28.f, 1)).ColorAndOpacity(FLinearColor::Black).Text_Lambda([C]() { return FText::FromString(C ? Up(ADustlineCar::ModelName(C->Setup.Model)) : FString()); }) ] ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[ SNew(SSkew)[ SNew(SBorder).BorderImage(Box(Ink(), 2.f)).Padding(FMargin(16, 5, 16, 6))[ SNew(STextBlock).Font(Font(20.f, 2)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? Up(EngineLabel(C->Setup)) : FString()); }) ] ] ];

	TSharedRef<SWidget> ObjectiveW = SNew(SBox).Visibility_Lambda([C]() { FString K; float D, B; return C && C->ObjectiveInfo(K, D, B) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Text(TEXT("OBJETIVO"), 17.f, Accent2(), 2) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font(38.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { FString K; float D, B; if (!C || !C->ObjectiveInfo(K, D, B)) return FText(); return FText::FromString(Up(K)); }) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(34, 0, 0, 0)[ SNew(SSkew)[ SNew(STextBlock).Font(Font(52.f, 1)).ColorAndOpacity(Accent2()).Text_Lambda([C]() { FString K; float D, B; if (!C || !C->ObjectiveInfo(K, D, B)) return FText(); return FText::FromString(Up(DustlineDistText(D))); }) ] ],
			22.f, FMargin(24, 10, 26, 12)) ];

	auto HintKey = [](const TCHAR* K, const TCHAR* L) -> TSharedRef<SWidget>
	{ return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyCap(K, 15.f) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 22, 0)[ Text(Up(FString(L)), 16.f, Label2(), 2) ]; };
	TSharedRef<SWidget> Hints = SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f))
		.Visibility_Lambda([Weak, S]() { auto M = Weak.Pin(); return M.IsValid() && S->bHints && FPlatformTime::Seconds() - M->DriveStart < 11.0 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([Weak, S]() { auto M = Weak.Pin(); if (!M.IsValid() || !S->bHints) return FLinearColor(1, 1, 1, 0); const float T = (float)(FPlatformTime::Seconds() - M->DriveStart); return FLinearColor(1, 1, 1, FMath::Clamp(1.f - (T - 9.f) / 2.f, 0.f, 1.f) * FMath::Clamp(T / 0.6f, 0.f, 1.f)); })
		[ Glass(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("Esc"), TEXT("Pausa")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("G"), TEXT("Taller")) ]
			+ SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("C"), TEXT("Cámara")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("R"), TEXT("Enderezar")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("T"), TEXT("Presión")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("F"), TEXT("Cabrestante")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("M"), TEXT("Mapa")) ], 26.f, FMargin(22, 11, 0, 11)) ];

	// aviso breve (descubrimientos): entra deslizando desde la derecha y se va apagando
	TSharedRef<SWidget> ToastW = SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f))
		.Visibility_Lambda([C]() { return C && C->Clock - C->ToastT < 4.5f ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([C]() { if (!C) return FLinearColor(1, 1, 1, 0); const float T = C->Clock - C->ToastT; return FLinearColor(1, 1, 1, FMath::Clamp(T / 0.2f, 0.f, 1.f) * FMath::Clamp((4.5f - T) / 0.8f, 0.f, 1.f)); })
		.RenderTransform_Lambda([C]() { const float T = C ? C->Clock - C->ToastT : 9.f; const float U = FMath::Clamp(T / 0.35f, 0.f, 1.f); return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f((1.f - U * (2.f - U)) * 220.f, 0.f))); })
		[ SNew(SSkew)[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(9.f)[ SNew(SBorder).BorderImage(Box(Accent2(), 1.f)) ] ]
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBorder).BorderImage(Box(Col(12, 13, 16, 0.88f), 1.f)).Padding(FMargin(26, 9, 32, 12))[ SNew(STextBlock).Font(Font(40.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { return FText::FromString(C ? Up(C->Toast) : FString()); }) ] ] ] ];

	// mapa a pantalla completa (M): relieve, agua y pistas, puntos de interés y el coche
	static FSlateBrush MapBrush;
	if (UTexture2D* Tex = DustlineWorld::MapTexture()) { MapBrush.SetResourceObject(Tex); MapBrush.ImageSize = FVector2D(820, 820); MapBrush.DrawAs = ESlateBrushDrawType::Image; }
	TSharedRef<SWidget> MapW = SNew(SBox).Visibility_Lambda([C]() { return C && C->bMapOpen && DustlineWorld::MapTexture() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.55f), 0.f)) ]
			+ SOverlay::Slot().Padding(16.f)
			[ SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
				.HAlign(HAlign_Center).VAlign(VAlign_Center)
				[ Glass(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 4, 14)
				[ SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(SSkew)[ Text(TEXT("MAPA"), 56.f, Label(), 1) ] ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(TEXT("← → ELEGIR OBJETIVO  ·  M O ESC PARA CERRAR"), 17.f, Label2(), 2) ] ]
				+ SVerticalBox::Slot().AutoHeight()
				[ SNew(SBox).WidthOverride(820.f).HeightOverride(820.f)
					[ SNew(SOverlay)
						+ SOverlay::Slot()[ SNew(SImage).Image(&MapBrush) ]
						+ SOverlay::Slot()[ SNew(SMapMarks).Car(C) ] ] ],
				30.f, FMargin(30, 22, 30, 28)) ] ] ];

	// bordes naranjas cuando el coche derrapa o patina
	TSharedRef<float> SlipA = MakeShared<float>(0.f);
	auto SlipTarget = [C]() { if (!C) return 0.f; switch (C->DriveState) { case ADustlineCar::EDrive::Derrape: return 0.55f; case ADustlineCar::EDrive::Patina: case ADustlineCar::EDrive::Bloquea: return 0.40f; case ADustlineCar::EDrive::Atascado: return 0.30f; default: return 0.f; } };
	auto SlipEdge = [SlipA, SlipTarget](bool bLeft) -> TSharedRef<SWidget>
	{
		return SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f)).Visibility(EVisibility::HitTestInvisible)
			.ColorAndOpacity_Lambda([SlipA, SlipTarget, bLeft]() { if (bLeft) *SlipA += (SlipTarget() - *SlipA) * (1.f - FMath::Exp(-7.f * FApp::GetDeltaTime())); return FLinearColor(1, 1, 1, *SlipA); })
			[ SNew(SGradient).Horizontal(true).From(bLeft ? Col(255, 96, 20, 0.75f) : Col(255, 96, 20, 0.f)).To(bLeft ? Col(255, 96, 20, 0.f) : Col(255, 96, 20, 0.75f)) ];
	};

	return SNew(SBox).Visibility_Lambda([Driving]() { return Driving() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SOverlay)
			+ SOverlay::Slot()
			[ SNew(SOverlay).Visibility_Lambda([C, S]() { return S->bHUD && C && !C->bMapOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			+ SOverlay::Slot()[ SNew(SSpeedFx).Speed_Lambda([C]() { return C ? C->SpeedKmh : 0.f; }) ]
			+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(180.f)[ SlipEdge(true) ] ]
			+ SOverlay::Slot().HAlign(HAlign_Right)[ SNew(SBox).WidthOverride(180.f)[ SlipEdge(false) ] ]
			+ SOverlay::Slot().VAlign(VAlign_Top)[ SNew(SBox).HeightOverride(230.f)[ SNew(SGradient).Horizontal(false).From(Col(0, 0, 0, 0.55f)).To(Col(0, 0, 0, 0.f)) ] ]
			+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(430.f)[ SNew(SGradient).Horizontal(false).From(Col(0, 0, 0, 0.f)).To(Col(0, 0, 0, 0.68f)) ] ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 64, 50)[ SpeedBlock ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(60, 48, 0, 0)[ CarTag ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(60, 112, 0, 0)[ ObjectiveW ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(60, 0, 0, 50)[ StateW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 34, 0, 0)[ CompassW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 130, 0, 0)[ WarnW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0, 0, 0, 160)[ Alert ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 66, 60, 0)[ ToastW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 250)[ TractionW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 40)[ Hints ] ]
			+ SOverlay::Slot()[ MapW ] ];
}
