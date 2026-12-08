#include "DustlineMenu.h"
#include "DustlineCar.h"
#include "DustlineUI.h"
#include "DustlineSettings.h"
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
	/** Brújula redonda: la esfera gira con el rumbo y la marca fija de arriba señala hacia dónde se mira. */
	class SCompass : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCompass) {}
			SLATE_ATTRIBUTE(float, Heading)
			SLATE_ATTRIBUTE(float, Goal)   // rumbo del objetivo (negativo: sin objetivo)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Head = A._Heading; Goal = A._Goal; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(132, 132); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			// giro suave por el camino corto (sin saltar de 359° a 0°)
			const float Target = Head.Get(0.f);
			Shown += FMath::FindDeltaAngleDegrees(Shown, Target) * (1.f - FMath::Exp(-12.f * FApp::GetDeltaTime()));
			Shown = FMath::Fmod(Shown + 360.f, 360.f);
			const FVector2D Sz = G.GetLocalSize(), Cn = Sz * 0.5f; const float R = FMath::Min(Sz.X, Sz.Y) * 0.5f - 4.f;
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			auto At = [&](float Bearing, float Rad) { const float A = FMath::DegreesToRadians(Bearing - Shown - 90.f); return Cn + FVector2D(Rad * FMath::Cos(A), Rad * FMath::Sin(A)); };
			// aro
			{ TArray<FVector2D> P; for (int32 i = 0; i <= 96; ++i) { const float A = 2.f * PI * i / 96.f; P.Add(Cn + FVector2D(R * FMath::Cos(A), R * FMath::Sin(A))); }
			  FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), P, ESlateDrawEffect::None, FLinearColor(1, 1, 1, 0.16f) * Tint, true, 2.f); }
			// marcas cada 15° (más largas cada 45°)
			for (int32 d = 0; d < 360; d += 15)
			{
				if (d % 90 == 0) continue;
				const bool bMid = d % 45 == 0;
				TArray<FVector2D> L = { At((float)d, R - 3.f), At((float)d, R - (bMid ? 13.f : 8.f)) };
				FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), L, ESlateDrawEffect::None, FLinearColor(1, 1, 1, bMid ? 0.55f : 0.3f) * Tint, true, bMid ? 2.f : 1.5f);
			}
			// letras cardinales
			const FSlateFontInfo F = Font(19.f, 1);
			const TCHAR* Names[4] = { TEXT("N"), TEXT("E"), TEXT("S"), TEXT("O") };
			const TSharedRef<FSlateFontMeasure> FM = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			for (int32 k = 0; k < 4; ++k)
			{
				const FString Lb = Names[k]; const FVector2D TS = FM->Measure(Lb, F);
				const FVector2D P = At(k * 90.f, R - 19.f) - TS * 0.5f;
				const FLinearColor Cc = k == 0 ? FLinearColor(1.f, 0.32f, 0.28f) : FLinearColor(1, 1, 1, 0.9f);
				FSlateDrawElement::MakeText(Out, Layer + 2, G.ToPaintGeometry(TS, FSlateLayoutTransform(P)), Lb, F, ESlateDrawEffect::None, Cc * Tint);
			}
			// objetivo: punto dorado sobre el aro, en el rumbo al que hay que ir
			const float GoalB = Goal.Get(-1.f);
			if (GoalB >= 0.f)
			{
				const FVector2D Gp = At(GoalB, R);
				const FSlateBrush* Wb = FCoreStyle::Get().GetBrush("WhiteBrush");
				FSlateDrawElement::MakeBox(Out, Layer + 3, G.ToPaintGeometry(FVector2D(16, 16), FSlateLayoutTransform(Gp - FVector2D(8, 8))), Wb, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.7f) * Tint);
				FSlateDrawElement::MakeBox(Out, Layer + 4, G.ToPaintGeometry(FVector2D(11, 11), FSlateLayoutTransform(Gp - FVector2D(5.5f, 5.5f))), Wb, ESlateDrawEffect::None, FLinearColor(1.f, 0.78f, 0.25f) * Tint);
			}
			// marca fija arriba (hacia dónde se mira) y rumbo en grados en el centro
			TArray<FVector2D> Tri = { Cn + FVector2D(0, -R + 1.f), Cn + FVector2D(-7, -R - 9.f), Cn + FVector2D(7, -R - 9.f), Cn + FVector2D(0, -R + 1.f) };
			FSlateDrawElement::MakeLines(Out, Layer + 3, G.ToPaintGeometry(), Tri, ESlateDrawEffect::None, Accent() * Tint, true, 3.f);
			const FSlateFontInfo F2 = Font(17.f, 1); const FString Deg = FString::Printf(TEXT("%d°"), FMath::RoundToInt(Target) % 360);
			const FVector2D DS = FM->Measure(Deg, F2);
			FSlateDrawElement::MakeText(Out, Layer + 3, G.ToPaintGeometry(DS, FSlateLayoutTransform(Cn - DS * 0.5f)), Deg, F2, ESlateDrawEffect::None, FLinearColor(1, 1, 1, 0.85f) * Tint);
			return Layer + 5;
		}
	private:
		TAttribute<float> Head, Goal; mutable float Shown = 0.f;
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
TSharedRef<SWidget> FDustlineMenu::BuildMain()
{
	ADustlineCar* C = Car.Get();
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	auto Appear = [](TSharedRef<SWidget> W, float Delay) -> TSharedRef<SWidget> { return SNew(SAppear).Delay(Delay)[ W ]; };

	TSharedRef<SVerticalBox> Stack = SNew(SVerticalBox);
	Stack->AddSlot().AutoHeight()[ Appear(Text(TEXT("OFF-ROAD  ·  MUNDO ABIERTO"), 17.f, Label2()), 0.00f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[ Appear(Text(TEXT("Dustline"), 120.f, Label(), 1), 0.05f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 2, 0, 0)[ Appear(Text(TEXT("Conduce. Modifica. Domina el terreno."), 26.f, Label2()), 0.10f) ];
	Stack->AddSlot().AutoHeight()[ Spacer(60.f) ];
	Stack->AddSlot().AutoHeight()[ Appear(Button(TEXT("Conducir"), [Weak]() { if (auto M = Weak.Pin()) M->StartDriving(); }, EBtn::Primary, 400.f, 24.f), 0.16f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[ Appear(Button(TEXT("Configurar coche"), [Weak]() { if (auto M = Weak.Pin()) M->OpenGarageFrom(EScreen::Main); }, EBtn::Secondary, 400.f, 24.f), 0.20f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[ Appear(Button(TEXT("Ajustes"), [Weak]() { if (auto M = Weak.Pin()) M->ShowSettings(); }, EBtn::Secondary, 400.f, 24.f), 0.24f) ];
	Stack->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[ Appear(Button(TEXT("Salir"), [Weak]() { if (auto M = Weak.Pin()) if (APlayerController* PC = PCOf(M->Car.Get())) PC->ConsoleCommand(TEXT("quit")); }, EBtn::Plain, 400.f, 22.f), 0.28f) ];

	// selector de vehículo
	auto Step = [C](int32 D) { const int32 N = ADustlineCar::NumModels(); const int32 I = (C->Setup.Model + D + N) % N; C->SelectModel(I); C->SaveSetupToDisk(); };
	auto Bar = [C](const FString& Caption, TFunction<float()> Frac) -> TSharedRef<SWidget>
	{
		TSharedRef<float> Shown = MakeShared<float>(0.f);
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Text(Caption, 17.f, Label2()) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
			[ SNew(SBox).WidthOverride(150.f).HeightOverride(8.f)
				[ SNew(SOverlay)
					+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Fill(), 4.f)) ]
					+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride_Lambda([Shown, Frac]() { *Shown += (FMath::Clamp(Frac(), 0.02f, 1.f) - *Shown) * (1.f - FMath::Exp(-10.f * FApp::GetDeltaTime())); return 150.f * *Shown; })[ SNew(SBorder).BorderImage(Box(Label(), 4.f)) ] ] ] ];
	};
	TSharedRef<SWidget> Switcher = Glass(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("\u2039"), [Step]() { Step(-1); }, EBtn::Round, 0.f, 30.f) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18, 0)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(30.f)).ColorAndOpacity(Label()).Text_Lambda([C]() { return FText::FromString(C ? ADustlineCar::ModelName(C->Setup.Model) : FString()); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 16, 0, 0)
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 26, 0)[ Bar(TEXT("Potencia"), [C]() { return C ? C->GarageStats().PeakHP / 480.f : 0.f; }) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 26, 0)[ Bar(TEXT("Velocidad"), [C]() { return C ? C->GarageStats().VMaxKmh / 230.f : 0.f; }) ]
				+ SHorizontalBox::Slot().AutoWidth()[ Bar(TEXT("Ligereza"), [C]() { return C ? 1.f - (C->GarageStats().Mass - 700.f) / 2800.f : 0.f; }) ] ] ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("\u203A"), [Step]() { Step(1); }, EBtn::Round, 0.f, 30.f) ],
		40.f, FMargin(18, 18));

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SGradient).Horizontal(true).From(Col(0, 0, 0, 0.82f)).To(Col(0, 0, 0, 0.0f)) ]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(360.f)[ SNew(SGradient).Horizontal(false).From(Col(0, 0, 0, 0.f)).To(Col(0, 0, 0, 0.62f)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(150, 0, 0, 30)[ Stack ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 60)[ SNew(SAppear).Delay(0.35f)[ Switcher ] ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 44, 36)[ Text(FString::Printf(TEXT("Versión %s  ·  Unreal Engine 5.8"), kVersion), 15.f, Label3()) ];
}

// ------------------------------------------------------------------ pausa
TSharedRef<SWidget> FDustlineMenu::BuildPause()
{
	ADustlineCar* C = Car.Get();
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(TEXT("En pausa"), 40.f, Label(), 1) ];
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 28)[ SNew(STextBlock).Font(Font(19.f)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? ADustlineCar::ModelName(C->Setup.Model) : FString()); }) ];
	V->AddSlot().AutoHeight()[ Button(TEXT("Reanudar"), [Weak]() { if (auto M = Weak.Pin()) M->Resume(); }, EBtn::Primary, 0.f, 23.f) ];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ Button(TEXT("Taller"), [Weak]() { if (auto M = Weak.Pin()) M->OpenGarageFrom(EScreen::Pause); }, EBtn::Secondary, 0.f, 23.f) ];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ Button(TEXT("Ajustes"), [Weak]() { if (auto M = Weak.Pin()) M->ShowSettings(); }, EBtn::Secondary, 0.f, 23.f) ];
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 24, 0, 0)
	[ SNew(STextBlock).Font(Font(18.f)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? FString::Printf(TEXT("%s  \u00B7  %.0f \u00B0C  \u00B7  %s"), *C->WeatherLabel, C->TempC, *C->SurfaceName) : FString()); }) ];
	V->AddSlot().AutoHeight().Padding(0, 22, 0, 0)[ SNew(SBox).HeightOverride(1.f)[ SNew(SBorder).BorderImage(Box(Hair(), 0.f)) ] ];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[ Button(TEXT("Menú principal"), [Weak]() { if (auto M = Weak.Pin()) M->ShowMain(); }, EBtn::Plain, 0.f, 21.f) ];

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.42f), 0.f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(SAppear).Rise(18.f)[ SNew(SBox).WidthOverride(500.f)[ Glass(V, 34.f, FMargin(34, 32)) ] ] ];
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

	TSharedRef<SVerticalBox> Side = SNew(SVerticalBox);
	Side->AddSlot().AutoHeight().Padding(10, 4, 0, 22)[ Text(TEXT("Ajustes"), 36.f, Label(), 1) ];
	static const FButtonStyle* Invis = nullptr;
	for (int32 i = 0; i < Names.Num(); ++i)
	{
		const int32 Idx = i;
		Side->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[ SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0))
			.OnClicked(FOnClicked::CreateLambda([Weak, Idx]() { if (auto M = Weak.Pin()) M->SetPage(Idx); return FReply::Handled(); }))
			[ SNew(SBorder).BorderImage_Lambda([Weak, Idx]() { auto M = Weak.Pin(); return (M.IsValid() && M->Page == Idx) ? Box(Accent(), 12.f) : Box(DUI::Clear(), 12.f); }).Padding(FMargin(16, 12))
				[ Text(Names[i], 23.f, Label()) ] ] ];
	}
	(void)Invis;

	SAssignNew(PageBox, SBox)[ BuildPage(Page) ];

	TSharedRef<SWidget> Header = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(34.f, 1)).ColorAndOpacity(Label()).Text_Lambda([Weak, Names]() { auto M = Weak.Pin(); return FText::FromString(M.IsValid() ? Names[FMath::Clamp(M->Page, 0, 3)] : FString()); }) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("Listo"), [Weak]() { if (auto M = Weak.Pin()) M->OnEscape(); }, EBtn::Primary, 0.f, 20.f) ];

	TSharedRef<SWidget> Body = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(300.f).Padding(FMargin(22, 30, 22, 22))[ Side ] ]
		+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(1.f)[ SNew(SBorder).BorderImage(Box(Hair(), 0.f)) ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(40, 30, 40, 4)[ Header ]
			+ SVerticalBox::Slot().FillHeight(1.f).Padding(40, 0, 40, 0)[ SNew(SScrollBox).ScrollBarVisibility(EVisibility::Collapsed) + SScrollBox::Slot()[ PageBox.ToSharedRef() ] ] ];

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.55f), 0.f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(SAppear).Rise(18.f)[ SNew(SBox).WidthOverride(1400.f).HeightOverride(880.f)[ Glass(Body, 36.f, FMargin(0)) ] ] ];
}

// ------------------------------------------------------------------ HUD
TSharedRef<SWidget> FDustlineMenu::BuildHud()
{
	ADustlineCar* C = Car.Get();
	TWeakPtr<FDustlineMenu> Weak = AsShared();
	FDustlineSettings* S = &FDustlineSettings::Get();
	auto Driving = [C, Weak]() { auto M = Weak.Pin(); return C && M.IsValid() && M->Screen == EScreen::None && !C->bGarage && !C->bShowcase; };
	auto Speed = [C, S]() { const float V = C ? C->SpeedKmh : 0.f; return S->Units == 1 ? V * 0.621371f : V; };

	// cuentarrevoluciones en el aro exterior (se pone rojo cerca del corte) y, dentro, la velocidad y la marcha
	auto RpmFrac = [C]() { return C && C->Sp.Redline > 0.f ? FMath::Clamp(C->Rpm / C->Sp.Redline, 0.f, 1.f) : 0.f; };
	TSharedRef<SWidget> SpeedCard = Glass(
		SNew(SBox).WidthOverride(300.f).HeightOverride(280.f)
		[ SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SArc).Thickness(12.f).Inset(2.f).Color(Accent()).Value_Lambda(RpmFrac) ]
			+ SOverlay::Slot()[ SNew(SBox).Visibility_Lambda([RpmFrac]() { return RpmFrac() > 0.88f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })[ SNew(SArc).Thickness(12.f).Inset(2.f).Color(FLinearColor(1.f, 0.27f, 0.23f)).Value_Lambda(RpmFrac) ] ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0, 0, 0, 4)
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(96.f, 1)).ColorAndOpacity(Label()).Text_Lambda([Speed]() { return FText::FromString(FString::FromInt(FMath::RoundToInt(Speed()))); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, -6, 0, 0)[ SNew(STextBlock).Font(Font(20.f)).ColorAndOpacity(Label2()).Text_Lambda([S]() { return FText::FromString(S->Units == 1 ? TEXT("mph") : TEXT("km/h")); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ SNew(STextBlock).Font(Font(26.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]()
					{ if (!C) return FText(); return FText::FromString(C->Gear < 0 ? FString(TEXT("R")) : (C->Gear == 0 ? FString(TEXT("N")) : (C->Sp.bElectric ? FString(TEXT("D")) : FString::Printf(TEXT("%dª"), C->Gear)))); }) ] ] ],
		40.f, FMargin(18, 16, 18, 10));

	// avisos urgentes (solo cuando pasan): arriba en el centro, debajo de los mensajes
	TSharedRef<SWidget> Alert = SNew(SBox).Visibility_Lambda([C]() { return C && (C->bOverturned || C->bHydrolock || C->bStalled) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(STextBlock).Font(Font(22.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]()
			{ if (!C) return FText(); return FText::FromString(C->bOverturned ? TEXT("Volcado: pulsa R (mantén R: campamento)") : (C->bHydrolock ? TEXT("Motor hidrobloqueado: al taller (G)") : TEXT("Motor ahogado"))); }), 26.f, FMargin(24, 12)) ];

	// tracción: un punto por rueda (delanteras arriba, traseras abajo) que se pone naranja/rojo al patinar,
	// y un aviso cuando el coche acelera sin avanzar
	auto WheelDot = [C](int32 i) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(22.f).HeightOverride(34.f)
			[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 8.f))
				.BorderBackgroundColor_Lambda([C, i]() { const float S = C ? C->SlipVis[i] : 0.f; return FMath::Lerp(FLinearColor(1, 1, 1, 0.28f), FLinearColor(1.f, 0.35f, 0.15f, 1.f), FMath::Clamp(S * 1.6f, 0.f, 1.f)); }) ];
	};
	TSharedRef<SWidget> TractionW = SNew(SBox).Visibility_Lambda([C]() { return C && C->StuckKind ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 8)[ WheelDot(0) ] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 0, 8)[ WheelDot(1) ] ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[ WheelDot(2) ] + SHorizontalBox::Slot().AutoWidth()[ WheelDot(3) ] ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18, 0, 6, 0)
			[ SNew(STextBlock).Font(Font(22.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]()
				{
					if (!C) return FText();
					if (C->StuckKind == 1) return FText::FromString(TEXT("Atascado: las ruedas giran en vacío\nSuelta gas, prueba marcha atrás, bloqueo (B) o pulsa R"));
					if (C->StuckKind == 2) return FText::FromString(TEXT("Bloqueado: algo te frena\nRetrocede y busca otra línea"));
					return FText::FromString(TEXT("Patinando"));
				}) ] , 26.f, FMargin(20, 14)) ];

	// panel de estado de conducción (abajo a la izquierda): qué hace el coche ahora, sobre qué va y con qué inclinación
	auto StateCol = [C]() -> FLinearColor
	{
		if (!C) return FLinearColor::White;
		switch (C->DriveState)
		{
		case ADustlineCar::EDrive::Agarre: return FLinearColor(0.30f, 0.85f, 0.45f);
		case ADustlineCar::EDrive::Limite: return FLinearColor(1.f, 0.78f, 0.22f);
		case ADustlineCar::EDrive::Derrape: case ADustlineCar::EDrive::Patina: case ADustlineCar::EDrive::Bloquea: return FLinearColor(1.f, 0.42f, 0.18f);
		case ADustlineCar::EDrive::Atascado: case ADustlineCar::EDrive::Volcado: return FLinearColor(1.f, 0.27f, 0.23f);
		case ADustlineCar::EDrive::Flota: return FLinearColor(0.40f, 0.72f, 1.f);
		default: return FLinearColor(0.85f, 0.85f, 0.9f);
		}
	};
	auto GripDot = [C](int32 i) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(20.f).HeightOverride(32.f)
			[ SNew(SBorder).BorderImage(Box(FLinearColor::White, 7.f))
				.BorderBackgroundColor_Lambda([C, i]()
				{
					const float U = C ? C->GripUse[i] : 0.f; const bool bAir = !C || !C->Wh[i].Contact;
					if (bAir) return FLinearColor(1, 1, 1, 0.12f);
					const FLinearColor G(0.30f, 0.85f, 0.45f, 0.95f), A(1.f, 0.78f, 0.22f, 1.f), R(1.f, 0.30f, 0.18f, 1.f);
					return U < 0.8f ? FMath::Lerp(FLinearColor(0.30f, 0.85f, 0.45f, 0.55f), G, FMath::Clamp(U / 0.8f, 0.f, 1.f)) : (U < 1.f ? FMath::Lerp(G, A, (U - 0.8f) / 0.2f) : FMath::Lerp(A, R, FMath::Clamp((U - 1.f) / 0.45f, 0.f, 1.f)));
				}) ];
	};
	TSharedRef<SWidget> StateW = SNew(SBox).Visibility_Lambda([C]() { return C && C->DriveState != ADustlineCar::EDrive::Quieto || (C && C->SpeedKmh > 0.5f) ? EVisibility::SelfHitTestInvisible : EVisibility::SelfHitTestInvisible; })
		[ Glass(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font(30.f, 1)).ColorAndOpacity_Lambda(StateCol).Text_Lambda([C]() { return FText::FromString(C ? C->StateText : FString()); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 12)[ SNew(STextBlock).Font(Font(20.f)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? C->SurfaceText : FString()); }) ]
			+ SVerticalBox::Slot().AutoHeight()
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[ SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[ GripDot(0) ] + SHorizontalBox::Slot().AutoWidth()[ GripDot(1) ] ]
					+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[ GripDot(2) ] + SHorizontalBox::Slot().AutoWidth()[ GripDot(3) ] ] ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(22, 0, 0, 0)
				[ SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font(24.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]()
						{
							if (!C) return FText();
							const float S = C->SlopeDeg;
							if (S > 3.f) return FText::FromString(FString::Printf(TEXT("▲ Subida %d°"), FMath::RoundToInt(S)));
							if (S < -3.f) return FText::FromString(FString::Printf(TEXT("▼ Bajada %d°"), FMath::RoundToInt(-S)));
							return FText::FromString(TEXT("– Llano"));
						}) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)[ SNew(STextBlock).Font(Font(18.f)).ColorAndOpacity(Label2()).Text_Lambda([C]()
						{
							if (!C) return FText();
							FString T;
							if (FMath::Abs(C->BodyRollDeg) > 6.f) T += FString::Printf(TEXT("Escora %d°   "), FMath::RoundToInt(FMath::Abs(C->BodyRollDeg)));
							if (C->SpeedKmh > 8.f && FMath::Abs(C->SideslipDeg) > 4.f) T += FString::Printf(TEXT("Deriva %d°"), FMath::RoundToInt(FMath::Abs(C->SideslipDeg)));
							return FText::FromString(T);
						}) ] ] ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[ SNew(STextBlock).Font(Font(17.f, 1)).ColorAndOpacity(FLinearColor(1.f, 0.78f, 0.22f)).Text_Lambda([C]()
				{
					if (!C) return FText();
					FString T;
					if (C->bAbsActive) T += TEXT("ABS  ");
					if (C->TcCut < 0.9f) T += TEXT("TC  ");
					if (C->bEscActive) T += TEXT("ESC  ");
					if (C->bHdcActive) T += TEXT("Control de descenso  ");
					if (C->bDiffLock) T += TEXT("Bloqueo  ");
					if (C->bLowRange) T += TEXT("Reductora  ");
					if (C->bWinch) T += FString::Printf(TEXT("Cabrestante %.0f kN  "), C->WinchTension / 1000.f);
					if (C->TirePress == 1) T += TEXT("Presión reducida  "); else if (C->TirePress == 2) T += TEXT("Presión baja  ");
					if (C->MaxChurn() > 0.45f) T += TEXT("Suelo batido");
					return FText::FromString(T);
				}) ], 30.f, FMargin(24, 16, 28, 16)) ];

	TSharedRef<SWidget> WarnW = SNew(SBox).Visibility_Lambda([C]() { return C && C->WarnLevel > 0 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(34.f, 1)).ColorAndOpacity_Lambda([C]() { return C && C->WarnLevel >= 2 ? FLinearColor(1.f, 0.27f, 0.23f) : FLinearColor(1.f, 0.78f, 0.22f); }).Text_Lambda([C]() { return FText::FromString(C ? C->WarnText : FString()); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)[ SNew(STextBlock).Font(Font(20.f)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? C->WarnSub : FString()); }) ], 28.f, FMargin(30, 14)) ];
	TSharedRef<SWidget> CompassW = Glass(SNew(SCompass).Heading_Lambda([C]() { return Heading(C); }).Goal_Lambda([C]() { FString K; float D, B; return C && C->ObjectiveInfo(K, D, B) ? B : -1.f; }), 74.f, FMargin(8));

	TSharedRef<SWidget> ObjectiveW = SNew(SBox).Visibility_Lambda([C]() { FString K; float D, B; return C && C->ObjectiveInfo(K, D, B) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ Glass(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font(15.f, 1)).ColorAndOpacity(FLinearColor(1.f, 0.78f, 0.25f)).Text(FText::FromString(TEXT("OBJETIVO"))) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)[ SNew(STextBlock).Font(Font(22.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]()
				{ FString K; float D, B; if (!C || !C->ObjectiveInfo(K, D, B)) return FText(); return FText::FromString(FString::Printf(TEXT("%s \u00B7 %s"), *K, *DustlineDistText(D))); }) ], 22.f, FMargin(20, 12)) ];

	TSharedRef<SWidget> Chip = Glass(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(20.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { return FText::FromString(C ? ADustlineCar::ModelName(C->Setup.Model) : FString()); }) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[ SNew(STextBlock).Font(Font(18.f)).ColorAndOpacity(Label2()).Text_Lambda([C]() { return FText::FromString(C ? EngineLabel(C->Setup) : FString()); }) ],
		26.f, FMargin(22, 11));

	auto HintKey = [](const TCHAR* K, const TCHAR* L) -> TSharedRef<SWidget>
	{ return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyCap(K, 15.f) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 22, 0)[ Text(L, 16.f, Label2()) ]; };
	TSharedRef<SWidget> Hints = SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f))
		.Visibility_Lambda([Weak, S]() { auto M = Weak.Pin(); return M.IsValid() && S->bHints && FPlatformTime::Seconds() - M->DriveStart < 11.0 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([Weak, S]() { auto M = Weak.Pin(); if (!M.IsValid() || !S->bHints) return FLinearColor(1, 1, 1, 0); const float T = (float)(FPlatformTime::Seconds() - M->DriveStart); return FLinearColor(1, 1, 1, FMath::Clamp(1.f - (T - 9.f) / 2.f, 0.f, 1.f) * FMath::Clamp(T / 0.6f, 0.f, 1.f)); })
		[ Glass(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("Esc"), TEXT("Pausa")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("G"), TEXT("Taller")) ]
			+ SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("C"), TEXT("Cámara")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("R"), TEXT("Enderezar")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("T"), TEXT("Presión")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("F"), TEXT("Cabrestante")) ] + SHorizontalBox::Slot().AutoWidth()[ HintKey(TEXT("M"), TEXT("Mapa")) ], 26.f, FMargin(20, 11, 0, 11)) ];

	TSharedRef<SWidget> ToastW = SNew(SBorder).BorderImage(Box(DUI::Clear(), 0.f))
		.Visibility_Lambda([C]() { return C && C->Clock - C->ToastT < 4.5f ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })   // el cristal no se queda vacío al desvanecerse
		.ColorAndOpacity_Lambda([C]() { if (!C) return FLinearColor(1, 1, 1, 0); const float T = C->Clock - C->ToastT; return FLinearColor(1, 1, 1, FMath::Clamp(T / 0.3f, 0.f, 1.f) * FMath::Clamp((4.5f - T) / 0.8f, 0.f, 1.f)); })
		[ Glass(SNew(STextBlock).Font(Font(24.f, 1)).ColorAndOpacity(Label()).Text_Lambda([C]() { return FText::FromString(C ? C->Toast : FString()); }), 26.f, FMargin(26, 14)) ];
	// mapa a pantalla completa (M): relieve, agua y pistas, puntos de interés y el coche
	static FSlateBrush MapBrush;
	if (UTexture2D* Tex = DustlineWorld::MapTexture()) { MapBrush.SetResourceObject(Tex); MapBrush.ImageSize = FVector2D(820, 820); MapBrush.DrawAs = ESlateBrushDrawType::Image; }
	TSharedRef<SWidget> MapW = SNew(SBox).Visibility_Lambda([C]() { return C && C->bMapOpen && DustlineWorld::MapTexture() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(0, 0, 0, 0.45f), 0.f)) ]
			+ SOverlay::Slot().Padding(16.f)
			[ SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
				.HAlign(HAlign_Center).VAlign(VAlign_Center)
				[ Glass(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 4, 14)
				[ SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Text(TEXT("Mapa"), 32.f, Label(), 1) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(TEXT("\u2190 \u2192 elegir objetivo  \u00B7  M o Esc para cerrar"), 16.f, Label2()) ] ]
				+ SVerticalBox::Slot().AutoHeight()
				[ SNew(SBox).WidthOverride(820.f).HeightOverride(820.f)
					[ SNew(SOverlay)
						+ SOverlay::Slot()[ SNew(SImage).Image(&MapBrush) ]
						+ SOverlay::Slot()[ SNew(SMapMarks).Car(C) ] ] ],
				30.f, FMargin(26, 20, 26, 26)) ] ] ];

	return SNew(SBox).Visibility_Lambda([Driving]() { return Driving() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[ SNew(SOverlay)
			+ SOverlay::Slot()
			[ SNew(SOverlay).Visibility_Lambda([C, S]() { return S->bHUD && C && !C->bMapOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 48, 48)[ SpeedCard ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(48, 44, 0, 0)[ Chip ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(48, 104, 0, 0)[ ObjectiveW ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(48, 0, 0, 48)[ StateW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 36, 0, 0)[ WarnW ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 36, 48, 0)[ CompassW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 44, 0, 0)[ Alert ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 120, 0, 0)[ ToastW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 150)[ TractionW ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 48)[ Hints ] ]
			+ SOverlay::Slot()[ MapW ] ];
}
