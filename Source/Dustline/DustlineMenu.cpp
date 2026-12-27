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
#include "Widgets/Layout/SDPIScaler.h"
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
#include "Misc/FileHelper.h"
#include "PipelineStateCache.h"
#include "Misc/Paths.h"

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

	/** Minimapa giratorio: el mapa gira para que el rumbo de la cámara quede arriba; puntos de interés, objetivo (rombo) y norte. */
	class SMiniMap : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMiniMap) {}
			SLATE_ARGUMENT(ADustlineCar*, Car)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Car = A._Car; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(270, 270); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			ADustlineCar* C = Car.Get(); UTexture2D* Tex = DustlineWorld::MapTexture(); if (!C || !Tex) return Layer;
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const FVector2D Sz = G.GetLocalSize(); const FVector2D Cn = Sz * 0.5f;
			const float WinCm = 56000.f, Half = DustlineWorld::MapHalfCm(), Scale = (float)Sz.X / WinCm, Full = 2.f * Half * Scale;
			const FVector L = C->GetActorLocation();
			const float Hd = Heading(C), Rot = -FMath::DegreesToRadians(Hd);   // sentido horario positivo en pantalla
			const FVector2D CarPx((L.X + Half) * Scale, (L.Y + Half) * Scale);
			Brush.SetResourceObject(Tex); Brush.ImageSize = FVector2D(Full, Full); Brush.DrawAs = ESlateBrushDrawType::Image;
			Out.PushClip(FSlateClippingZone(G));
			FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(Sz, FSlateLayoutTransform(FVector2D::ZeroVector)), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0.02f, 0.03f, 0.04f, 0.9f) * Tint);
			FSlateDrawElement::MakeRotatedBox(Out, Layer + 1, G.ToPaintGeometry(FVector2D(Full, Full), FSlateLayoutTransform(Cn - CarPx)), &Brush, ESlateDrawEffect::None, Rot, TOptional<FVector2f>(FVector2f(CarPx)), FSlateDrawElement::RelativeToElement, FLinearColor(1.f, 1.f, 1.f, 0.88f) * Tint);
			const float CS = FMath::Cos(Rot), SN = FMath::Sin(Rot);
			auto ToLocal = [&](const FVector& P) { const FVector2D D((P.X - L.X) * Scale, (P.Y - L.Y) * Scale); return Cn + FVector2D(D.X * CS - D.Y * SN, D.X * SN + D.Y * CS); };
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			const TArray<DustlineWorld::FPoi>& Pl = DustlineWorld::Pois();
			for (int32 i = 0; i < Pl.Num(); ++i)
			{
				const FVector2D M = ToLocal(Pl[i].P); const bool bObj = i == C->ObjIdx && !Pl[i].bFound;
				const bool bIn = M.X > 8 && M.Y > 8 && M.X < Sz.X - 8 && M.Y < Sz.Y - 8;
				if (!bIn && !bObj) continue;
				const FVector2D Pp(FMath::Clamp(M.X, 14.0, Sz.X - 14.0), FMath::Clamp(M.Y, 14.0, Sz.Y - 14.0));
				const FLinearColor Cc = Pl[i].bFound ? FLinearColor(1.f, 0.78f, 0.25f) : (bObj ? Accent2() : FLinearColor(1.f, 1.f, 1.f, 0.9f));
				if (bObj) { const float R = bIn ? 10.f : 8.f; TArray<FVector2D> Dm = { Pp + FVector2D(0, -R), Pp + FVector2D(R, 0), Pp + FVector2D(0, R), Pp + FVector2D(-R, 0), Pp + FVector2D(0, -R) };
					FSlateDrawElement::MakeLines(Out, Layer + 3, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.8f) * Tint, true, 7.f);
					FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, Cc * Tint, true, 3.5f); }
				else { FSlateDrawElement::MakeBox(Out, Layer + 3, G.ToPaintGeometry(FVector2D(11, 11), FSlateLayoutTransform(Pp - FVector2D(5.5, 5.5))), White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.7f) * Tint);
					FSlateDrawElement::MakeBox(Out, Layer + 4, G.ToPaintGeometry(FVector2D(7, 7), FSlateLayoutTransform(Pp - FVector2D(3.5, 3.5))), White, ESlateDrawEffect::None, Cc * Tint); }
			}
			if (C->bWp)
			{
				const FVector2D M = ToLocal(FVector(C->WpPos.X, C->WpPos.Y, 0.f)); const bool bIn = M.X > 8 && M.Y > 8 && M.X < Sz.X - 8 && M.Y < Sz.Y - 8;
				const FVector2D Pp(FMath::Clamp(M.X, 14.0, Sz.X - 14.0), FMath::Clamp(M.Y, 14.0, Sz.Y - 14.0)); const float R = bIn ? 10.f : 8.f;
				TArray<FVector2D> Dm = { Pp + FVector2D(0, -R), Pp + FVector2D(R, 0), Pp + FVector2D(0, R), Pp + FVector2D(-R, 0), Pp + FVector2D(0, -R) };
				FSlateDrawElement::MakeLines(Out, Layer + 3, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.8f) * Tint, true, 7.f);
				FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, Cyan() * Tint, true, 3.5f);
			}
			// el coche: flecha fija en el centro (siempre mira hacia arriba)
			TArray<FVector2D> Ar = { Cn + FVector2D(0, -13), Cn + FVector2D(9, 10), Cn + FVector2D(0, 5), Cn + FVector2D(-9, 10), Cn + FVector2D(0, -13) };
			FSlateDrawElement::MakeLines(Out, Layer + 5, G.ToPaintGeometry(), Ar, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.85f) * Tint, true, 7.f);
			FSlateDrawElement::MakeLines(Out, Layer + 6, G.ToPaintGeometry(), Ar, ESlateDrawEffect::None, FLinearColor(0.25f, 0.6f, 1.f) * Tint, true, 3.5f);
			// la N de norte, pegada al borde en su dirección
			{
				const double NxD = SN, NyD = -CS; const double T = FMath::Max(FMath::Abs(NxD), FMath::Abs(NyD), 0.001); const double K = (Sz.X * 0.5 - 15.0) / T;
				const FVector2D Np = Cn + FVector2D(NxD * K, NyD * K); const FSlateFontInfo F = Font(20.f, 2);
				const TSharedRef<FSlateFontMeasure> FM = FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); const FVector2D TS = FM->Measure(TEXT("N"), F);
				FSlateDrawElement::MakeBox(Out, Layer + 7, G.ToPaintGeometry(FVector2D(26, 26), FSlateLayoutTransform(Np - FVector2D(13, 13))), White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.6f) * Tint);
				FSlateDrawElement::MakeText(Out, Layer + 8, G.ToPaintGeometry(TS, FSlateLayoutTransform(Np - TS * 0.5f)), TEXT("N"), F, ESlateDrawEffect::None, FLinearColor(1.f, 0.30f, 0.26f) * Tint);
			}
			Out.PopClip();
			return Layer + 9;
		}
	private:
		TWeakObjectPtr<ADustlineCar> Car; mutable FSlateBrush Brush;
	};

	/** Silueta del coche vista desde arriba: cada lado se tiñe de ámbar a rojo según el daño que ha recibido. */
	class SDamageCar : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SDamageCar) {}
			SLATE_ARGUMENT(ADustlineCar*, Car)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Car = A._Car; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(96, 132); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			ADustlineCar* C = Car.Get(); if (!C) return Layer;
			const FLinearColor Tint = Style.GetColorAndOpacityTint(); const FVector2D Sz = G.GetLocalSize();
			const FSlateBrush* Bx = Box(FLinearColor::White, 10.f);
			auto Tone = [](float D) { return FMath::Lerp(FLinearColor(1, 1, 1, 0.30f), D < 0.5f ? FLinearColor(1.f, 0.78f, 0.22f) : FLinearColor(1.f, 0.27f, 0.22f), FMath::Clamp(D * 2.5f, 0.f, 1.f)); };
			const float W = (float)Sz.X, H = (float)Sz.Y;
			FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2D(W * 0.58f, H * 0.80f), FSlateLayoutTransform(FVector2D(W * 0.21f, H * 0.10f))), Bx, ESlateDrawEffect::None, FLinearColor(1, 1, 1, 0.10f) * Tint);
			auto Bar = [&](float X, float Y, float Bw, float Bh, float D) { FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2D(Bw, Bh), FSlateLayoutTransform(FVector2D(X, Y))), Bx, ESlateDrawEffect::None, Tone(D) * Tint); };
			Bar(W * 0.24f, 0.f, W * 0.52f, H * 0.12f, C->Damage[0]);                 // delante
			Bar(W * 0.24f, H * 0.88f, W * 0.52f, H * 0.12f, C->Damage[1]);           // detrás
			Bar(0.f, H * 0.18f, W * 0.15f, H * 0.64f, C->Damage[2]);                 // izquierda
			Bar(W * 0.85f, H * 0.18f, W * 0.15f, H * 0.64f, C->Damage[3]);           // derecha
			return Layer + 2;
		}
	private:
		TWeakObjectPtr<ADustlineCar> Car;
	};
	/** Marcas del mapa: puntos de interés y el coche, sobre la imagen del mapa. */
	class SMapMarks : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMapMarks) {}
			SLATE_ARGUMENT(ADustlineCar*, Car)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Car = A._Car; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(820, 820); }
		virtual bool SupportsKeyboardFocus() const override { return false; }
		/** Vista del mapa (zoom y centro), con el centro limitado para no salirse de la imagen. */
		static void View(ADustlineCar* C, float& Z, float& U0, float& V0)
		{
			Z = FMath::Clamp(C->MapZoom, 1.f, 6.f); C->MapZoom = Z;
			C->MapCx = FMath::Clamp(C->MapCx, 0.5f / Z, 1.f - 0.5f / Z); C->MapCy = FMath::Clamp(C->MapCy, 0.5f / Z, 1.f - 0.5f / Z);
			U0 = C->MapCx - 0.5f / Z; V0 = C->MapCy - 0.5f / Z;
		}
		virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override
		{
			ADustlineCar* C = Car.Get(); if (!C) return FReply::Unhandled();
			const FVector2D L = G.AbsoluteToLocal(E.GetScreenSpacePosition()), Sz = G.GetLocalSize(); float Z, U0, V0; View(C, Z, U0, V0);
			const float Uc = U0 + (float)(L.X / Sz.X) / Z, Vc = V0 + (float)(L.Y / Sz.Y) / Z;   // punto del mapa bajo el cursor: se queda donde está
			C->MapZoom = FMath::Clamp(Z * FMath::Pow(1.3f, E.GetWheelDelta()), 1.f, 6.f); const float Z2 = C->MapZoom;
			C->MapCx = Uc - ((float)(L.X / Sz.X) - 0.5f) / Z2; C->MapCy = Vc - ((float)(L.Y / Sz.Y) - 0.5f) / Z2;
			return FReply::Handled();
		}
		virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
		{
			ADustlineCar* C = Car.Get(); if (!C) return FReply::Unhandled();
			if (E.GetEffectingButton() == EKeys::LeftMouseButton) { bDrag = true; DragPx = 0.f; return FReply::Handled().CaptureMouse(SharedThis(this)); }
			return FReply::Unhandled();
		}
		virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override
		{
			if (!bDrag || E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
			bDrag = false;
			if (DragPx < 6.f) Pick(G, E.GetScreenSpacePosition());   // clic sin arrastrar: ir ahí
			return FReply::Handled().ReleaseMouseCapture();
		}
		/** Un solo destino: un punto de interés sin descubrir pasa a ser el objetivo; cualquier otro sitio pone la marca (otro clic la quita). */
		void Pick(const FGeometry& G, const FVector2D& Screen)
		{
			ADustlineCar* C = Car.Get(); if (!C) return;
			const FVector2D L = G.AbsoluteToLocal(Screen), Sz = G.GetLocalSize(); float Z, U0, V0; View(C, Z, U0, V0);
			const float Half = DustlineWorld::MapHalfCm();
			auto ToMap = [&](const FVector2D& P) { return FVector2D(((P.X + Half) / (2.f * Half) - U0) * Z * Sz.X, ((P.Y + Half) / (2.f * Half) - V0) * Z * Sz.Y); };
			if (C->bWp && FVector2D::Distance(ToMap(C->WpPos), L) < 24.0) { C->bWp = false; DustlineUiSfx(EDustlineUi::Tick); return; }
			const TArray<DustlineWorld::FPoi>& Pl = DustlineWorld::Pois();
			for (int32 i = 0; i < Pl.Num(); ++i)
				if (!Pl[i].bFound && FVector2D::Distance(ToMap(FVector2D(Pl[i].P)), L) < 18.0) { C->ObjIdx = i; C->bWp = false; DustlineUiSfx(EDustlineUi::Click); return; }
			C->bWp = true; C->WpPos = FVector2D((U0 + (float)(L.X / Sz.X) / Z) * 2.f * Half - Half, (V0 + (float)(L.Y / Sz.Y) / Z) * 2.f * Half - Half);
			DustlineUiSfx(EDustlineUi::Click);
		}
		virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
		{
			ADustlineCar* C = Car.Get(); if (!C || !bDrag) return FReply::Unhandled();
			const FVector2D Ab = G.GetAbsoluteSize(), D = E.GetCursorDelta(); const float Z = FMath::Max(C->MapZoom, 1.f);
			DragPx += (float)D.Size();
			C->MapCx -= (float)(D.X / Ab.X) / Z; C->MapCy -= (float)(D.Y / Ab.Y) / Z;
			return FReply::Handled();
		}
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			ADustlineCar* C = Car.Get(); if (!C) return Layer;
			const float Half = DustlineWorld::MapHalfCm(); const FVector2D Sz = G.GetLocalSize();
			float Zm, U0, V0; View(C, Zm, U0, V0);
			Out.PushClip(FSlateClippingZone(G));
			auto ToMap = [&](const FVector& P) { return FVector2D(((P.X + Half) / (2.f * Half) - U0) * Zm * Sz.X, ((P.Y + Half) / (2.f * Half) - V0) * Zm * Sz.Y); };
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
			if (C->bWp)   // la marca propia: rombo cian con etiqueta
			{
				const FVector2D M = ToMap(FVector(C->WpPos.X, C->WpPos.Y, 0.f)); const float Rw = 12.f + 2.f * FMath::Sin(FPlatformTime::Seconds() * 4.0);
				TArray<FVector2D> Dm = { M + FVector2D(0, -Rw), M + FVector2D(Rw, 0), M + FVector2D(0, Rw), M + FVector2D(-Rw, 0), M + FVector2D(0, -Rw) };
				FSlateDrawElement::MakeLines(Out, Layer + 6, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.8f), true, 8.f);
				FSlateDrawElement::MakeLines(Out, Layer + 7, G.ToPaintGeometry(), Dm, ESlateDrawEffect::None, Cyan(), true, 4.f);
				FSlateDrawElement::MakeText(Out, Layer + 7, G.ToPaintGeometry(FontMeasure->Measure(TEXT("TU MARCA"), F), FSlateLayoutTransform(M + FVector2D(16, -9))), TEXT("TU MARCA"), F, ESlateDrawEffect::None, Cyan());
			}
			Out.PopClip();
			return Layer + 8;
		}
	private:
		TWeakObjectPtr<ADustlineCar> Car; bool bDrag = false; float DragPx = 0.f;
	};
}


// ------------------------------------------------------------------ kilómetros y exploración
namespace
{
	FString OdoPath() { return FPaths::ProjectSavedDir() / TEXT("Garage") / TEXT("odometer.txt"); }
	float& OdoBase() { static float B = -1.f; if (B < 0.f) { FString T; B = FFileHelper::LoadFileToString(T, *OdoPath()) ? FCString::Atof(*T) : 0.f; } return B; }
	void Explored(int32& Found, int32& Total) { const TArray<DustlineWorld::FPoi>& P = DustlineWorld::Pois(); Total = P.Num(); Found = 0; for (const DustlineWorld::FPoi& Q : P) Found += Q.bFound ? 1 : 0; }
}
void FDustlineMenu::SaveOdo() { if (ADustlineCar* C = Car.Get()) FFileHelper::SaveStringToFile(FString::SanitizeFloat(OdoBase() + C->TripM), *OdoPath()); }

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
	Clear(); MenuFocus() = -1;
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
	if (!LoadW.IsValid() && GEngine && GEngine->GameViewport) { LoadW = BuildLoading(); GEngine->GameViewport->AddViewportWidgetContent(LoadW.ToSharedRef(), 110); }
	RestartHintTimer();
	if (bShowMain) ShowMain();
}
void FDustlineMenu::Flash() { if (FadeA.IsValid()) *FadeA = 1.f; }

void FDustlineMenu::Shutdown()
{
	SaveOdo(); Clear();
	if (GEngine && GEngine->GameViewport && HudWidget.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
	if (GEngine && GEngine->GameViewport && FadeW.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(FadeW.ToSharedRef());
	if (GEngine && GEngine->GameViewport && LoadW.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(LoadW.ToSharedRef());
	LoadW.Reset();
	FadeW.Reset(); HudWidget.Reset(); Screen = EScreen::None;
}

void FDustlineMenu::RestartHintTimer() { DriveStart = FPlatformTime::Seconds(); }

void FDustlineMenu::ShowMain()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	Flash(); C->bPaused = false; C->EnterShowcase(); SaveOdo();
	Present(EScreen::Main, BuildMain());
}
void FDustlineMenu::ShowPause()
{
	ADustlineCar* C = Car.Get(); if (!C) return;
	C->bPaused = true; SaveOdo();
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
	C->OpenGarage([Weak, Back]() { if (TSharedPtr<FDustlineMenu> M = Weak.Pin()) { if (Back == EScreen::Pause) M->Resume(); else M->StartDriving(); } });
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


void FDustlineMenu::Nav(int32 D)
{
	const int32 N = Acts.Num(); if (N <= 0) return;
	int32& F = MenuFocus(); F = F < 0 ? (D > 0 ? 0 : N - 1) : (F + D + N) % N;
	DustlineUiSfx(EDustlineUi::Tick);
}
void FDustlineMenu::Activate()
{
	const int32 N = Acts.Num(); if (N <= 0) return;
	const int32 F = MenuFocus() < 0 ? 0 : FMath::Clamp(MenuFocus(), 0, N - 1);
	DustlineUiSfx(EDustlineUi::Click);
	TFunction<void()> A = Acts[F]; A();
}
void FDustlineMenu::StartRebind(int32 Act) { Rebind = Act; DustlineUiSfx(EDustlineUi::Click); SetPage(Page); }
void FDustlineMenu::FinishRebind(const FKey& K)
{
	const int32 A = Rebind; Rebind = -1;
	if (K != EKeys::Escape) { DustlineKeys::Set(A, K); DustlineUiSfx(EDustlineUi::Click); RebuildHud(); }
	SetPage(Page);
}
void FDustlineMenu::RebuildHud()
{
	if (!(GEngine && GEngine->GameViewport)) return;
	if (HudWidget.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
	HudWidget = BuildHud(); GEngine->GameViewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 5);
}
void FDustlineMenu::StepPage(int32 D) { SetPage((Page + D + 4) % 4); DustlineUiSfx(EDustlineUi::Tick); }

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
	Stack->AddSlot().AutoHeight().HAlign(HAlign_Left)[ In(SNew(SSkew)[ Text(TEXT("DUSTLINE"), 84.f, Label(), 1) ], 0.02f) ];
	Stack->AddSlot().AutoHeight()[ Spacer(30.f) ];
	Acts.Reset();
	auto Item = [&](const TCHAR* Cap, TFunction<void()> Fn, bool bPrim, float Delay, float Width, float Size) -> TSharedRef<SWidget>
	{ const int32 I = Acts.Add(Fn); return In(MenuItem(TEXT(""), Cap, Fn, bPrim, Width, Size, I), Delay); };
	Stack->AddSlot().AutoHeight()[ Item(TEXT("Conducir"), [Weak]() { if (auto M = Weak.Pin()) M->StartDriving(); }, true, 0.08f, 480.f, 66.f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[ Item(TEXT("Taller"), [Weak]() { if (auto M = Weak.Pin()) M->OpenGarageFrom(EScreen::Main); }, false, 0.12f, 480.f, 40.f) ];
	TSharedRef<SHorizontalBox> Low = SNew(SHorizontalBox);
	Low->AddSlot().AutoWidth()[ Item(TEXT("Ajustes"), [Weak]() { if (auto M = Weak.Pin()) M->ShowSettings(); }, false, 0.16f, 234.f, 26.f) ];
	Low->AddSlot().AutoWidth().Padding(12, 0, 0, 0)[ Item(TEXT("Salir"), [Weak]() { if (auto M = Weak.Pin()) if (APlayerController* PC = PCOf(M->Car.Get())) PC->ConsoleCommand(TEXT("quit")); }, false, 0.20f, 234.f, 26.f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 24, 0, 0)[ Low ];

	TSharedRef<SWidget> Picker = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("<"), [Weak]() { if (auto M = Weak.Pin()) M->StepCar(-1); }, EBtn::Round, 0.f, 30.f) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24, 0)
		[ SNew(SBox).MinDesiredWidth(330.f).HAlign(HAlign_Center)[ SNew(SSkew)[ SNew(STextBlock).Font(Font(56.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { return FText::FromString(C ? Up(ADustlineCar::ModelName(C->Setup.Model)) : FString()); }) ] ] ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT(">"), [Weak]() { if (auto M = Weak.Pin()) M->StepCar(1); }, EBtn::Round, 0.f, 30.f) ];

	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(820.f)[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.85f)).To(Col(0, 0, 0, 0.0f)) ] ]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(220.f)[ SNew(SGradient).Horizontal(false).From(Col(0, 0, 0, 0.f)).To(Col(0, 0, 0, 0.6f)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(110, 0, 0, 0)[ Stack ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 110, 56)[ SNew(SAppear).Delay(0.2f)[ Picker ] ];
}


// ------------------------------------------------------------------ pantalla de carga
/** Al arrancar: barra de progreso mientras se compilan los shaders (PSO) del mundo; se retira sola cuando termina o a los 8 s. */
TSharedRef<SWidget> FDustlineMenu::BuildLoading()
{
	struct FLoad { float T = 0.f, Shown = 0.f, Peak = 0.f, Out = 0.f; };
	TSharedRef<FLoad> L = MakeShared<FLoad>();
	static const TCHAR* Tips[] = {
		TEXT("Mantén R durante 1,5 s para volver al campamento."), TEXT("T baja la presión de los neumáticos: más agarre en arena, barro y nieve."),
		TEXT("Clic derecho en el mapa (M) pone tu propia marca."), TEXT("H oculta toda la interfaz para hacer capturas."),
		TEXT("El taller (G) repara la chapa y deja probar piezas con solo pasar el ratón."), TEXT("El cabrestante (F) te saca de los atascos: engancha a un árbol o roca.") };
	const FString Tip = Tips[FMath::RandRange(0, (int32)UE_ARRAY_COUNT(Tips) - 1)];
	auto Step = [L]() -> float
	{
		const float Dt = FMath::Min(FApp::GetDeltaTime(), 0.1f);
		if (L->Out >= 1.f) return 1.f;
		L->T += Dt;
		const float Pend = (float)PipelineStateCache::NumActivePrecacheRequests(); L->Peak = FMath::Max(L->Peak, Pend);
		const float Real = L->Peak > 0.5f ? 1.f - Pend / L->Peak : 1.f, Time = FMath::Clamp(L->T / 2.2f, 0.f, 1.f);
		const bool bDone = L->T > 8.f || (L->T > 2.2f && Pend < 1.f);
		const float Target = bDone ? 1.f : FMath::Min(FMath::Min(Real, Time), 0.97f);
		L->Shown += (Target - L->Shown) * (1.f - FMath::Exp(-5.f * Dt));
		if (bDone && L->Shown > 0.985f) L->Out = FMath::Min(1.f, L->Out + Dt / 0.5f);
		return L->Out;
	};
	return SNew(SBorder).BorderImage(Box(FLinearColor::White, 0.f)).Padding(0)
		.Visibility_Lambda([Step]() { return Step() < 1.f ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderBackgroundColor_Lambda([L]() { return FLinearColor(0.f, 0.f, 0.f, 1.f - FMath::SmoothStep(0.f, 1.f, L->Out)); })
		.ColorAndOpacity_Lambda([L]() { const float A = 1.f - FMath::SmoothStep(0.f, 1.f, L->Out); return FLinearColor(1, 1, 1, A); })
		[ SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(150, 0, 0, 0)
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Tag(TEXT("CARGANDO EL MUNDO"), Accent(), FLinearColor::Black, 21.f) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[ SNew(SSkew)[ Text(TEXT("DUSTLINE"), 150.f, Label(), 1) ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(8, 26, 0, 0)
				[ SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(640.f).HeightOverride(10.f)[ SNew(SMeter).Color(Accent()).Value_Lambda([L]() { return L->Shown; }) ] ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(22, 0, 0, 0)[ SNew(STextBlock).Font(Font(30.f, 1)).ColorAndOpacity(Accent()).Text_Lambda([L]() { return FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(L->Shown * 100.f))); }) ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(8, 22, 0, 0)[ Text(Up(FString(TEXT("Consejo"))), 15.f, Accent2(), 2) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(8, 2, 0, 0)[ Text(Tip, 21.f, Label2(), 0, true) ] ] ];
}

// ------------------------------------------------------------------ pausa
TSharedRef<SWidget> FDustlineMenu::BuildPause()
{
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	auto In = [](TSharedRef<SWidget> W, float Delay) -> TSharedRef<SWidget> { return SNew(SAppear).Delay(Delay).SlideX(-110.f).Rise(0.f)[ W ]; };

	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Left)[ In(SNew(SSkew)[ Text(TEXT("PAUSA"), 110.f, Label(), 1) ], 0.02f) ];
	V->AddSlot().AutoHeight()[ Spacer(26.f) ];
	Acts.Reset();
	auto Item = [&](const TCHAR* Cap, TFunction<void()> Fn, bool bPrim, float Delay, float Top, float Size) -> TSharedRef<SWidget>
	{ const int32 I = Acts.Add(Fn); return SNew(SBox).Padding(FMargin(0, Top, 0, 0))[ In(MenuItem(TEXT(""), Cap, Fn, bPrim, 480.f, Size, I), Delay) ]; };
	V->AddSlot().AutoHeight()[ Item(TEXT("Seguir"), [Weak]() { if (auto M = Weak.Pin()) M->Resume(); }, true, 0.06f, 0, 58.f) ];
	V->AddSlot().AutoHeight()[ Item(TEXT("Taller"), [Weak]() { if (auto M = Weak.Pin()) M->OpenGarageFrom(EScreen::Pause); }, false, 0.09f, 14, 40.f) ];
	V->AddSlot().AutoHeight()[ Item(TEXT("Mapa"), [Weak]() { if (auto M = Weak.Pin()) { M->Resume(); if (ADustlineCar* Cc = M->Car.Get()) if (DustlineWorld::MapTexture()) Cc->bMapOpen = true; } }, false, 0.12f, 12, 40.f) ];
	V->AddSlot().AutoHeight()[ Item(TEXT("Ajustes"), [Weak]() { if (auto M = Weak.Pin()) M->ShowSettings(); }, false, 0.15f, 12, 40.f) ];
	V->AddSlot().AutoHeight()[ Item(TEXT("Salir"), [Weak]() { if (auto M = Weak.Pin()) { M->SaveOdo(); if (APlayerController* PC = PCOf(M->Car.Get())) PC->ConsoleCommand(TEXT("quit")); } }, false, 0.18f, 36, 26.f) ];

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.38f), 0.f)) ]
		+ SOverlay::Slot()[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.86f)).To(Col(0, 0, 0, 0.0f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(110, 0, 0, 0)[ V ];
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
			Row(TEXT("Unidades de velocidad"), Segmented({ TEXT("km/h"), TEXT("mph") }, [&S]() { return S.Units; }, [&S](int32 I) { S.Units = I; S.Save(); })),
			Row(TEXT("Vibración de cámara"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bShake; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bShake = B; S.Save(); })), TEXT("La cámara tiembla en golpes y aterrizajes fuertes. Apágala si te marea")) }));
		Add(Section(TEXT("Asistencias")));
		Add(Group({
			Row(TEXT("Manejo arcade"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bArcade; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bArcade = B; S.Save(); })), TEXT("Agarre generoso, dirección directa, más empuje en cuesta y barro, sin calados por golpe y con ayuda para no hacer trompos ni volcar en curva. Apagado: simulación completa.")),
			Row(TEXT("Cambio"), Segmented({ TEXT("Automático"), TEXT("Manual") }, [&S]() { return S.bManual ? 1 : 0; }, [&S](int32 I) { S.bManual = I == 1; S.Save(); }), TEXT("En manual: E sube, Q baja. En punto muerto y casi parado, Q pone marcha atrás. W acelera también en R.")),
			Row(TEXT("ABS"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bAbs; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bAbs = B; S.Save(); })), TEXT("Sin ABS las ruedas se bloquean al frenar fuerte y el coche desliza")),
			Row(TEXT("Control de tracción y estabilidad"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bTc; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bTc = B; S.Save(); })), TEXT("Recorta el gas si patinan las ruedas y frena una rueda si el coche se cruza (ESC en los modelos que lo traen). Sin él, a fondo en barro o nieve el coche se entierra")) }));
		Add(SNew(SBox).Padding(FMargin(20, 12, 20, 0))[ Text(TEXT("El clima no se elige: cambia solo y depende de la zona del mapa. Frentes de lluvia y nieve cruzan con el viento, la montaña es más fría y el suelo se moja, se embarra, se hiela o se cubre de nieve poco a poco."), 15.f, Label2(), 0, true) ]);
		Add(Section(TEXT("Sonido")));
		Add(Group({
			SliderRow(TEXT("Volumen general"), 0.f, 100.f, [&S]() { return S.Volume; }, [&S](float V2) { S.Volume = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f),
			SliderRow(TEXT("Música (menú y taller)"), 0.f, 100.f, [&S]() { return S.MusicVol; }, [&S](float V2) { S.MusicVol = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f),
			SliderRow(TEXT("Sonidos de interfaz"), 0.f, 100.f, [&S]() { return S.UiVol; }, [&S](float V2) { S.UiVol = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); DustlineUiSfx(EDustlineUi::Tick); }), 5.f) }));
		Add(Section(TEXT("Interfaz")));
		Add(Group({
			Row(TEXT("Mostrar velocímetro"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bHUD; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bHUD = B; S.Save(); })), TEXT("Con la interfaz oculta puedes volver a verla con H (modo foto)")),
			Row(TEXT("Minimapa"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bMinimap; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bMinimap = B; S.Save(); })), TEXT("Mapa giratorio arriba a la derecha con tu objetivo y el clima")),
			Row(TEXT("Indicador de daños"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bDmgHud; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bDmgHud = B; S.Save(); })), TEXT("Silueta del coche que se tiñe donde has chocado")),
			SliderRow(TEXT("Tamaño de la interfaz"), 70.f, 130.f, [&S]() { return S.HudScale; }, [&S](float V2) { S.HudScale = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f),
			SliderRow(TEXT("Opacidad de la interfaz"), 40.f, 100.f, [&S]() { return S.HudOpacity; }, [&S](float V2) { S.HudOpacity = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f),
			Row(TEXT("Líneas de velocidad"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bSpeedFx; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bSpeedFx = B; S.Save(); }))),
			Row(TEXT("Mostrar atajos de teclado"), SNew(SToggle).IsOn_Lambda([&S]() { return S.bHints; }).OnToggled(FOnBooleanValueChanged::CreateLambda([&S](bool B) { S.bHints = B; S.Save(); }))) }));
	}
	else if (P == 2) // Controles
	{
		auto Keys = [](std::initializer_list<const TCHAR*> L) -> TSharedRef<SWidget> { TSharedRef<SHorizontalBox> H = SNew(SHorizontalBox); for (const TCHAR* K : L) H->AddSlot().AutoWidth().Padding(4, 0, 0, 0)[ KeyCap(K) ]; return H; };
		TWeakPtr<FDustlineMenu> Weak = AsShared();
		// tecla reasignable: pulsa y luego la tecla nueva (Esc cancela); si ya la usa otra acción, se intercambian
		auto KeyBtn = [Weak](int32 Act) -> TSharedRef<SWidget>
		{
			return SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0))
				.OnClicked(FOnClicked::CreateLambda([Weak, Act]() { if (auto M = Weak.Pin()) M->StartRebind(Act); return FReply::Handled(); }))
				[ SNew(SBox).MinDesiredWidth(150.f)
					[ SNew(SBorder).BorderImage_Lambda([Weak, Act]() { auto M = Weak.Pin(); const bool bW = M.IsValid() && M->Rebind == Act; return bW ? Box(Accent(), 6.f) : Box(Col(255, 255, 255, 0.12f), 6.f, Col(255, 255, 255, 0.30f), 1.f); })
						.HAlign(HAlign_Center).Padding(FMargin(16, 5))
						[ SNew(STextBlock).Font(Font(19.f, 2)).ColorAndOpacity_Lambda([Weak, Act]() { auto M = Weak.Pin(); return M.IsValid() && M->Rebind == Act ? FSlateColor(FLinearColor::Black) : FSlateColor(Label()); })
							.Text_Lambda([Weak, Act]() { auto M = Weak.Pin(); return M.IsValid() && M->Rebind == Act ? FText::FromString(TEXT("PULSA UNA TECLA…")) : FText::FromString(Up(DustlineKeys::Label(Act))); }) ] ] ];
		};
		auto KRow = [&](int32 Act) { return Row(DustlineKeys::Name(Act), KeyBtn(Act)); };
		Add(SNew(SBox).Padding(FMargin(20, 4, 20, 0))[ Text(TEXT("Pulsa una tecla para cambiarla y luego la tecla nueva. Esc cancela. Los menús también se manejan con las flechas y Intro."), 15.f, Label2(), 0, true) ]);
		Add(Section(TEXT("Conducción (teclado)")));
		Add(Group({ KRow(DustlineKeys::Accel), KRow(DustlineKeys::Brake), KRow(DustlineKeys::Left), KRow(DustlineKeys::Right), KRow(DustlineKeys::Hand), KRow(DustlineKeys::Boost), KRow(DustlineKeys::Reset) }));
		Add(Section(TEXT("Juego (teclado)")));
		Add(Group({ KRow(DustlineKeys::Camera), KRow(DustlineKeys::Diff), KRow(DustlineKeys::Low), KRow(DustlineKeys::ShiftUp), KRow(DustlineKeys::ShiftDown), KRow(DustlineKeys::Tire), KRow(DustlineKeys::Winch), KRow(DustlineKeys::WinchIn), KRow(DustlineKeys::WinchOut),
			KRow(DustlineKeys::Garage), KRow(DustlineKeys::Map), KRow(DustlineKeys::HideHud), Row(TEXT("Pausa y menú"), Keys({ TEXT("Esc") }), TEXT("Esta no se puede cambiar")),
			Row(TEXT("Restablecer teclas"), Button(TEXT("Restablecer"), [Weak]() { DustlineKeys::ResetAll(); if (auto M = Weak.Pin()) { M->Rebind = -1; M->RebuildHud(); M->SetPage(M->Page); } }, EBtn::Danger, 0.f, 18.f)) }));
		Add(Section(TEXT("Mando")));
		Add(Group({
			SliderRow(TEXT("Sensibilidad de la dirección"), 50.f, 150.f, [&S]() { return S.SteerSens; }, [&S](float V2) { S.SteerSens = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 5.f),
			SliderRow(TEXT("Zona muerta del stick"), 0.f, 35.f, [&S]() { return S.PadDead; }, [&S](float V2) { S.PadDead = V2; }, [](float V2) { return FString::Printf(TEXT("%.0f %%"), V2); }, FSimpleDelegate(), FSimpleDelegate::CreateLambda([&S]() { S.Save(); }), 1.f),
			Row(TEXT("Acelerar / frenar y marcha atrás"), Keys({ TEXT("RT"), TEXT("LT") }), TEXT("Gatillos analógicos: se dosifica el gas")), Row(TEXT("Girar"), Keys({ TEXT("Stick izq.") }), TEXT("Sube la zona muerta si el coche se mueve solo con el stick quieto")),
			Row(TEXT("Freno de mano / turbo"), Keys({ TEXT("A"), TEXT("X") })), Row(TEXT("Cámara / bloqueos"), Keys({ TEXT("Y"), TEXT("B") })),
			Row(TEXT("Mapa / reductora / taller"), Keys({ TEXT("Cruceta \u2191"), TEXT("\u2193"), TEXT("\u2192") })), Row(TEXT("Cambio manual"), Keys({ TEXT("LB"), TEXT("RB") })),
			Row(TEXT("Presión de neumáticos"), Keys({ TEXT("Cruceta ←") })), Row(TEXT("Cabrestante: enganchar / recoger"), Keys({ TEXT("Stick izq. (pulsar)"), TEXT("Stick der. (pulsar)") })),
			Row(TEXT("Enderezar / pausa"), Keys({ TEXT("View"), TEXT("Menu") })) }));
		Add(Section(TEXT("Mapa")));
		Add(Group({ Row(TEXT("Zoom"), Keys({ TEXT("Rueda") })), Row(TEXT("Desplazar"), Keys({ TEXT("Arrastrar") })), Row(TEXT("Poner o quitar tu marca"), Keys({ TEXT("Clic derecho") })), Row(TEXT("Elegir objetivo"), Keys({ TEXT("\u2190"), TEXT("\u2192") })) }));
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
	auto Driving = [C, Weak]() { auto M = Weak.Pin(); return C && M.IsValid() && M->Screen == EScreen::None && !C->bGarage && !C->bShowcase && !C->bHideHud; };
	auto Speed = [C, S]() { const float V = C ? C->SpeedKmh : 0.f; return S->Units == 1 ? V * 0.621371f : V; };
	auto RpmFrac = [C]() { return C && C->Sp.Redline > 0.f ? FMath::Clamp(C->Rpm / C->Sp.Redline, 0.f, 1.f) : 0.f; };

	// ---- velocidad y marcha (abajo a la derecha) ----
	TSharedRef<SWidget> GearBox = SNew(SBox).WidthOverride(76.f).HeightOverride(76.f)
		[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 4.f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.BorderBackgroundColor_Lambda([RpmFrac]() { return RpmFrac() > 0.95f && (int32)(FPlatformTime::Seconds() * 14.0) % 2 == 0 ? FSlateColor(Red()) : FSlateColor(Accent()); })
			[ SNew(STextBlock).Font(Font(60.f, 1)).ColorAndOpacity(FLinearColor::Black).Text_Lambda([C]()
				{ if (!C) return FText(); return FText::FromString(C->Gear < 0 ? FString(TEXT("R")) : (C->Gear == 0 ? FString(TEXT("N")) : (C->Sp.bElectric ? FString(TEXT("D")) : FString::FromInt(C->Gear)))); }) ] ];
	// lo que el jugador ha conectado a mano (en manejo fácil va solo y no se enseña)
	auto Modes = [C]() -> FString
	{
		if (!C) return FString();
		FString Out;
		if (!C->bArcade)
		{
			if (C->bDiffLock) Out += TEXT("BLOQUEO   ");
			if (C->bLowRange) Out += TEXT("REDUCTORA   ");
			if (C->TirePress != 0) Out += TEXT("PRESIÓN BAJA   ");
		}
		if (C->bWinch) Out += TEXT("CABRESTANTE");
		return Out;
	};
	TSharedRef<SWidget> SpeedBlock = SNew(SSkew)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(STextBlock).Font(Font(20.f, 2)).ColorAndOpacity(Accent2()).Text_Lambda([Modes]() { return FText::FromString(Modes()); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ GearBox ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(18, 0, 0, 0)
				[ SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(SBox).MinDesiredWidth(250.f).HAlign(HAlign_Right)[ SNew(STextBlock).Font(Font(150.f, 1)).ColorAndOpacity(Label()).Text_Lambda([Speed]() { return FText::FromString(FString::FromInt(FMath::RoundToInt(Speed()))); }) ] ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, -18, 4, 0)[ SNew(STextBlock).Font(Font(24.f, 2)).ColorAndOpacity(Accent()).Text_Lambda([S]() { return FText::FromString(S->Units == 1 ? TEXT("MPH") : TEXT("KM/H")); }) ] ] ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 10, 0, 0)
			[ SNew(SBox).WidthOverride(340.f).HeightOverride(24.f).Visibility_Lambda([C]() { return C && C->bManual ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })[ SNew(SRevBar).Value_Lambda(RpmFrac) ] ] ];

	// ---- un solo aviso arriba al centro, por prioridad: motor o volcado > vuelco o caída > atascado > información > terreno ----
	struct FNotice { FString Title, Sub; int32 Level = -1; };   // -1 nada, 0 información, 1 precaución, 2 peligro
	auto Notice = [C]() -> FNotice
	{
		FNotice N;
		if (!C) return N;
		auto Put = [&N](const FString& T, const FString& Sub, int32 Level) { N.Title = T; N.Sub = Sub; N.Level = Level; };
		const FString KReset = DustlineKeys::Label(DustlineKeys::Reset);
		const bool bHot = C->WarnLevel > 0 && (C->TerrainWarn == ADustlineCar::EWarn::Vuelco || C->TerrainWarn == ADustlineCar::EWarn::Caida);
		if (C->bOverturned) Put(TEXT("Volcado"), KReset + TEXT(" enderezar  ·  mantén: campamento"), 2);
		else if (C->bHydrolock) Put(TEXT("Motor inundado"), DustlineKeys::Label(DustlineKeys::Garage) + TEXT("  ·  taller"), 2);
		else if (C->bStalled) Put(TEXT("Motor calado"), TEXT("Suelta y vuelve a acelerar"), 2);
		else if (bHot) Put(C->TerrainWarn == ADustlineCar::EWarn::Vuelco ? TEXT("Riesgo de vuelco") : TEXT("Caída delante"), C->TerrainWarn == ADustlineCar::EWarn::Vuelco ? TEXT("Endereza") : TEXT("Frena"), C->WarnLevel);
		else if (C->StuckKind == 1) Put(TEXT("Atascado"), TEXT("Marcha atrás  ·  ") + DustlineKeys::Label(DustlineKeys::Winch) + TEXT(" cabrestante"), 1);
		else if (C->StuckKind == 2) Put(TEXT("Bloqueado"), TEXT("Retrocede"), 1);
		else if (C->Clock - C->ToastT < 3.5f)
		{
			FString Head = C->Toast, Tail;
			C->Toast.Split(TEXT("\n"), &Head, &Tail);
			Put(Head, Tail, 0);
		}
		else if (C->WarnLevel > 0)
		{
			switch (C->TerrainWarn)
			{
			case ADustlineCar::EWarn::Agua: Put(TEXT("Vadeo"), TEXT("No sueltes el gas"), C->WarnLevel); break;
			case ADustlineCar::EWarn::Barro: Put(TEXT("Suelo blando"), TEXT("No te pares"), C->WarnLevel); break;
			case ADustlineCar::EWarn::Pendiente: Put(FString::Printf(TEXT("Subida %d°"), FMath::RoundToInt(FMath::Abs(C->SlopeDeg))), TEXT(""), C->WarnLevel); break;
			case ADustlineCar::EWarn::Descenso: Put(FString::Printf(TEXT("Bajada %d°"), FMath::RoundToInt(FMath::Abs(C->SlopeDeg))), TEXT("Frena suave"), C->WarnLevel); break;
			default: break;
			}
		}
		return N;
	};
	TSharedRef<SWidget> NoticeW = SNew(SBox).Visibility_Lambda([Notice]() { return Notice().Level >= 0 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SSkew)[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 3.f)).Padding(FMargin(30, 6, 30, 9))
			.BorderBackgroundColor_Lambda([Notice]() { const int32 L = Notice().Level; return FSlateColor(L >= 2 ? Red() : (L == 1 ? Accent() : Col(12, 13, 16, 0.88f))); })
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(40.f, 1))
					.ColorAndOpacity_Lambda([Notice]() { return FSlateColor(Notice().Level == 1 ? FLinearColor::Black : FLinearColor::White); })
					.Text_Lambda([Notice]() { return FText::FromString(Up(Notice().Title)); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(19.f, 2))
					.ColorAndOpacity_Lambda([Notice]() { return FSlateColor(Notice().Level == 1 ? Col(0, 0, 0, 0.8f) : Col(255, 255, 255, 0.92f)); })
					.Visibility_Lambda([Notice]() { return Notice().Sub.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					.Text_Lambda([Notice]() { return FText::FromString(Up(Notice().Sub)); }) ] ] ] ];

	// ---- inclinómetro: solo con mucha escora o pendiente ----
	TSharedRef<SWidget> TiltW = SNew(SBox).WidthOverride(130.f).HeightOverride(130.f)
		.Visibility_Lambda([C]() { return C && (FMath::Abs(C->BodyRollDeg) > 15.f || FMath::Abs(C->PitchDeg) > 18.f) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SInclino).Roll_Lambda([C]() { return C ? C->BodyRollDeg : 0.f; }).Pitch_Lambda([C]() { return C ? C->PitchDeg : 0.f; }) ];

	// ---- minimapa (arriba a la derecha) ----
	TSharedRef<SWidget> MiniW = SNew(SBox).Visibility_Lambda([C, S]() { return S->bMinimap && C && DustlineWorld::MapTexture() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(7.f)[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ]
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(230.f).HeightOverride(230.f)
				[ SNew(SOverlay)
					+ SOverlay::Slot()[ SNew(SMiniMap).Car(C) ]
					+ SOverlay::Slot()[ SNew(SBorder).Visibility(EVisibility::HitTestInvisible).BorderImage(Box(DUI::Clear(), 0.f, Col(255, 255, 255, 0.22f), 2.f)) ] ] ] ];

	// ---- daños: solo unos segundos después de un golpe ----
	struct FHit { float Last = 0.f; double Until = 0.0; };
	TSharedRef<FHit> Hit = MakeShared<FHit>();
	if (C) Hit->Last = C->DamageTotal();
	TSharedRef<SWidget> DmgW = SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f)).Padding(0)
		.ColorAndOpacity_Lambda([C, Hit]()
		{
			const float D = C ? C->DamageTotal() : 0.f; const double Now = FPlatformTime::Seconds();
			if (D > Hit->Last + 0.005f) Hit->Until = Now + 6.0;
			Hit->Last = D;
			return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp((float)(Hit->Until - Now), 0.f, 1.f));
		})
		.Visibility_Lambda([C, S]() { return S->bDmgHud && C && C->DamageTotal() > 0.02f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(54.f).HeightOverride(74.f)[ SNew(SDamageCar).Car(C) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)
			[ SNew(SSkew)[ SNew(STextBlock).Font(Font(36.f, 1)).ColorAndOpacity_Lambda([C]() { const float D = C ? C->DamageTotal() : 0.f; return D > 0.6f ? FSlateColor(Red()) : (D > 0.25f ? FSlateColor(Accent2()) : FSlateColor(Label())); })
				.Text_Lambda([C]() { return FText::FromString(C ? FString::Printf(TEXT("CHAPA %d %%"), FMath::RoundToInt((1.f - C->DamageTotal()) * 100.f)) : FString()); }) ] ] ];

	// ---- destino (arriba a la izquierda): flecha, nombre y distancia ----
	auto ObjD = [C](float& D) { FString K; float B; return C && C->ObjectiveInfo(K, D, B); };
	TSharedRef<SWidget> ObjectiveW = SNew(SBox).Visibility_Lambda([ObjD]() { float D; return ObjD(D) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SSkew)[ SNew(SBorder).BorderImage(Box(Col(12, 13, 16, 0.80f), 1.f)).Padding(FMargin(18, 8, 26, 10))
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[ SNew(STextBlock).Font(Font(40.f)).ColorAndOpacity(Accent2()).Text(FText::FromString(TEXT("↑")))
					.RenderTransformPivot(FVector2D(0.5f, 0.5f))
					.RenderTransform_Lambda([C]()
					{
						FString K; float D = 0.f, B = 0.f;
						const float Rel = C && C->ObjectiveInfo(K, D, B) ? B - Heading(C) : 0.f;
						return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FTransform2f(FQuat2f(FMath::DegreesToRadians(Rel)))));
					}) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)
				[ SNew(STextBlock).Font(Font(30.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { FString K; float D = 0.f, B = 0.f; if (!C || !C->ObjectiveInfo(K, D, B)) return FText(); return FText::FromString(Up(K)); }) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(22, 0, 0, 0)
				[ SNew(STextBlock).Font(Font(34.f, 1)).ColorAndOpacity(Accent2()).Text_Lambda([ObjD]() { float D = 0.f; if (!ObjD(D)) return FText(); return FText::FromString(Up(DustlineDistText(D))); }) ] ] ] ];

	// ---- primera ayuda: hasta que el coche arranca ----
	TSharedRef<bool> Rolled = MakeShared<bool>(false);
	const FString DriveKeys = DustlineKeys::Label(DustlineKeys::Accel) + DustlineKeys::Label(DustlineKeys::Left) + DustlineKeys::Label(DustlineKeys::Brake) + DustlineKeys::Label(DustlineKeys::Right);
	auto HintKey = [](const FString& K, const TCHAR* L) -> TSharedRef<SWidget>
	{ return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyCap(K, 17.f) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 24, 0)[ Text(Up(FString(L)), 18.f, Label(), 2) ]; };
	TSharedRef<SWidget> Hints = SNew(SBox)
		.Visibility_Lambda([C, S, Rolled]() { if (C && C->SpeedKmh > 5.f) *Rolled = true; return S->bHints && !*Rolled ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ HintKey(DriveKeys, TEXT("Conducir")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("Esc"), TEXT("Pausa")) ], 26.f, FMargin(22, 11, 0, 11)) ];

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
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(17.f, 2)).ColorAndOpacity(Label2()).Text_Lambda([]() { int32 F, T; Explored(F, T); return FText::FromString(FString::Printf(TEXT("CLIC: IR AHÍ  ·  M: CERRAR  ·  %d / %d"), F, T)); }) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)[ Button(TEXT("Centrar"), [C]() { if (C) { const FVector Lm = C->GetActorLocation(); const float Hm = DustlineWorld::MapHalfCm(); C->MapCx = (Lm.X + Hm) / (2.f * Hm); C->MapCy = (Lm.Y + Hm) / (2.f * Hm); } }, EBtn::Secondary, 0.f, 18.f) ] ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[ SNew(SBox).WidthOverride(820.f).HeightOverride(820.f)
					[ SNew(SOverlay)
						+ SOverlay::Slot()[ SNew(SImage).Image_Lambda([C]() { if (C) { float Z = FMath::Clamp(C->MapZoom, 1.f, 6.f); const float Cx = FMath::Clamp(C->MapCx, 0.5f / Z, 1.f - 0.5f / Z), Cy = FMath::Clamp(C->MapCy, 0.5f / Z, 1.f - 0.5f / Z); MapBrush.SetUVRegion(FBox2f(FVector2f(Cx - 0.5f / Z, Cy - 0.5f / Z), FVector2f(Cx + 0.5f / Z, Cy + 0.5f / Z))); } return &MapBrush; }) ]
						+ SOverlay::Slot()[ SNew(SMapMarks).Car(C) ] ] ],
				30.f, FMargin(30, 22, 30, 28)) ] ] ];

	return SNew(SBox).Visibility_Lambda([Driving]() { return Driving() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SOverlay)
			+ SOverlay::Slot()
			[ SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f)).Padding(0).Visibility_Lambda([C, S]() { return S->bHUD && C && !C->bMapOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				.ColorAndOpacity_Lambda([S]() { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(S->HudOpacity / 100.f, 0.3f, 1.f)); })
				[ SNew(SDPIScaler).DPIScale_Lambda([S]() {
					float Fit = 1.f;
					if (GEngine && GEngine->GameViewport && GEngine->GameViewport->GetGameViewportWidget().IsValid())
					{ const FVector2D Z = GEngine->GameViewport->GetGameViewportWidget()->GetCachedGeometry().GetLocalSize(); if (Z.X > 100.f && Z.Y > 100.f) Fit = FMath::Clamp(FMath::Min(Z.X / 1500.f, Z.Y / 850.f), 0.6f, 1.f); }
					return FMath::Clamp(S->HudScale / 100.f, 0.6f, 1.5f) * Fit; })
				[ SNew(SOverlay)
					+ SOverlay::Slot()[ SNew(SBox).Visibility_Lambda([S]() { return S->bSpeedFx ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })[ SNew(SSpeedFx).Speed_Lambda([C]() { return C ? C->SpeedKmh : 0.f; }) ] ]
					+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(260.f)[ SNew(SGradient).Horizontal(false).From(Col(0, 0, 0, 0.f)).To(Col(0, 0, 0, 0.45f)) ] ]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 60, 44)[ SpeedBlock ]
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(56, 48, 0, 0)[ ObjectiveW ]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 48, 56, 0)[ MiniW ]
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(56, 0, 0, 170)[ DmgW ]
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(56, 0, 0, 32)[ TiltW ]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 130, 0, 0)[ NoticeW ]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 40)[ Hints ] ] ] ]
			+ SOverlay::Slot()[ MapW ] ];
}
