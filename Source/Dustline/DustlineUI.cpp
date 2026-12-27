#include "DustlineUI.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/CompositeFont.h"
#include "Rendering/DrawElements.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "DustlineSoundGen.h"

namespace DUI
{
FLinearColor Col(int32 R, int32 G, int32 B, float A)
{
	FLinearColor C = FLinearColor::FromSRGBColor(FColor((uint8)R, (uint8)G, (uint8)B, 255)); C.A = A; return C;
}

FString Up(const FString& S)
{
	FString R = S.ToUpper();
	const TCHAR* From = TEXT("\u00E1\u00E9\u00ED\u00F3\u00FA\u00F1\u00FC"); const TCHAR* To = TEXT("\u00C1\u00C9\u00CD\u00D3\u00DA\u00D1\u00DC");
	for (int32 i = 0; i < 7; ++i) R.ReplaceCharInline(From[i], To[i]);
	return R;
}

const FSlateBrush* Box(const FLinearColor& F, float Radius, const FLinearColor& O, float OW)
{
	static TMap<FString, TSharedPtr<FSlateRoundedBoxBrush>> Cache;
	const FString Key = FString::Printf(TEXT("%.3f,%.3f,%.3f,%.3f|%.1f|%.3f,%.3f,%.3f,%.3f|%.1f"), F.R, F.G, F.B, F.A, Radius, O.R, O.G, O.B, O.A, OW);
	if (TSharedPtr<FSlateRoundedBoxBrush>* Found = Cache.Find(Key)) return Found->Get();
	TSharedPtr<FSlateRoundedBoxBrush> B = MakeShared<FSlateRoundedBoxBrush>(F, Radius, O, OW);
	Cache.Add(Key, B);
	return B.Get();
}

static TSharedPtr<FStandaloneCompositeFont> MakeFace(std::initializer_list<const TCHAR*> Paths, const TCHAR* Fallback)
{
	for (const TCHAR* P : Paths)
		if (IFileManager::Get().FileExists(P))
		{
			TSharedPtr<FStandaloneCompositeFont> F = MakeShared<FStandaloneCompositeFont>();
			F->DefaultTypeface.AppendFont(TEXT("Regular"), P, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			if (Fallback && IFileManager::Get().FileExists(Fallback))   // glifos que el rótulo no trae (flechas, símbolos): del SF
				F->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), Fallback, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			return F;
		}
	return nullptr;
}

FSlateFontInfo Font(float Size, int32 Weight)
{
	static const TCHAR* SFPath = TEXT("/System/Library/Fonts/SFNS.ttf");
	static TSharedPtr<FStandaloneCompositeFont> Body = MakeFace({ SFPath, TEXT("/System/Library/Fonts/SFNSRounded.ttf"), TEXT("/System/Library/Fonts/Helvetica.ttc") }, nullptr);
	static TSharedPtr<FStandaloneCompositeFont> Display = MakeFace({ TEXT("/System/Library/Fonts/Supplemental/DIN Condensed Bold.ttf"), TEXT("/System/Library/Fonts/Supplemental/Impact.ttf"), TEXT("/System/Library/Fonts/Supplemental/Arial Narrow Bold.ttf") }, SFPath);
	static TSharedPtr<FStandaloneCompositeFont> Label = MakeFace({ TEXT("/System/Library/Fonts/Supplemental/DIN Alternate Bold.ttf"), TEXT("/System/Library/Fonts/Supplemental/Trebuchet MS Bold.ttf") }, SFPath);
	Size = FMath::Max(Size, 17.f);
	TSharedPtr<FStandaloneCompositeFont> Face = Weight == 1 ? Display : (Weight >= 2 ? Label : Body);
	if (Weight == 1 && Display.IsValid()) Size *= 1.12f;   // el condensado tiene el ojo pequeño: se compensa
	if (!Face.IsValid()) Face = Body;
	return Face.IsValid() ? FSlateFontInfo(Face, (int32)Size, TEXT("Regular")) : FCoreStyle::GetDefaultFontStyle(Weight ? "Bold" : "Regular", (int32)Size);
}

TSharedRef<STextBlock> Text(const FString& S, float Size, const FLinearColor& C, int32 Weight, bool bWrap)
{
	return SNew(STextBlock).Text(FText::FromString(S)).Font(Font(Size, Weight)).ColorAndOpacity(C).AutoWrapText(bWrap);
}

static void DrawBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FVector2f& Size, const FVector2f& Pos, const FSlateBrush* B, const FWidgetStyle& St, float Alpha = 1.f)
{
	FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), B, ESlateDrawEffect::None, St.GetColorAndOpacityTint() * B->GetTint(St) * FLinearColor(1.f, 1.f, 1.f, Alpha));
}
// ------------------------------------------------------------------ slider
void SSlider2::Construct(const FArguments& A)
{
	Min = A._Min; Max = A._Max; Step = A._Step; Value = A._Value; OnChanged = A._OnValueChanged; OnBegin = A._OnCaptureBegin; OnEnd = A._OnCaptureEnd;
	SetRenderTransformPivot(FVector2D(0.5, 0.5)); SetRenderTransform(FSlateRenderTransform(FTransform2f(FShear2f(kSkew * 0.6f, 0.f))));
}
static const float GThumb = 28.f, GTrack = 8.f;
int32 SSlider2::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const float W = G.GetLocalSize().X, H = G.GetLocalSize().Y, Pad = GThumb * 0.5f + 2.f;
	const float T = FMath::Clamp((Value.Get() - Min) / FMath::Max(Max - Min, 0.0001f), 0.f, 1.f);
	const float X = Pad + T * (W - 2.f * Pad);
	DrawBox(Out, Layer, G, FVector2f(W - 2.f * Pad, GTrack), FVector2f(Pad, H * 0.5f - GTrack * 0.5f), Box(Fill(), 2.f), Style);
	DrawBox(Out, Layer + 1, G, FVector2f(FMath::Max(X - Pad, 1.f), GTrack), FVector2f(Pad, H * 0.5f - GTrack * 0.5f), Box(Accent(), 2.f), Style);
	const float TW = bDrag ? 20.f : 17.f, TH = bDrag ? 36.f : 32.f;
	DrawBox(Out, Layer + 2, G, FVector2f(TW + 4.f, TH + 4.f), FVector2f(X - TW * 0.5f - 2.f, H * 0.5f - TH * 0.5f - 1.f), Box(Col(0, 0, 0, 0.30f), 4.f), Style);
	DrawBox(Out, Layer + 3, G, FVector2f(TW, TH), FVector2f(X - TW * 0.5f, H * 0.5f - TH * 0.5f), Box(bDrag || bHover ? Accent2() : Col(255, 255, 255, 1.f), 3.f), Style);
	return Layer + 4;
}
void SSlider2::SetFromPointer(const FGeometry& G, const FPointerEvent& E)
{
	const float W = G.GetLocalSize().X, Pad = GThumb * 0.5f + 2.f;
	const float X = (float)G.AbsoluteToLocal(E.GetScreenSpacePosition()).X;
	const float T = FMath::Clamp((X - Pad) / FMath::Max(W - 2.f * Pad, 1.f), 0.f, 1.f);
	float V = Min + T * (Max - Min);
	if (Step > 0.f) V = FMath::Clamp(FMath::RoundToFloat((V - Min) / Step) * Step + Min, Min, Max);
	if (!FMath::IsNearlyEqual(V, LastTick, FMath::Max((Max - Min) * 0.02f, 1e-4f))) { LastTick = V; DustlineUiSfx(EDustlineUi::Tick); }
	OnChanged.ExecuteIfBound(V);
}
FReply SSlider2::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E)
{
	if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	bDrag = true; OnBegin.ExecuteIfBound(); SetFromPointer(G, E);
	return FReply::Handled().CaptureMouse(SharedThis(this));
}
FReply SSlider2::OnMouseButtonUp(const FGeometry&, const FPointerEvent& E)
{
	if (E.GetEffectingButton() != EKeys::LeftMouseButton || !bDrag) return FReply::Unhandled();
	bDrag = false; OnEnd.ExecuteIfBound();
	return FReply::Handled().ReleaseMouseCapture();
}
FReply SSlider2::OnMouseMove(const FGeometry& G, const FPointerEvent& E)
{
	if (bDrag) { SetFromPointer(G, E); return FReply::Handled(); }
	return FReply::Unhandled();
}

void SSlider2::Nudge(int32 Dir)
{
	const float D = Step > 0.f ? Step : (Max - Min) / 20.f;
	const float V = FMath::Clamp(Value.Get() + D * Dir, Min, Max);
	if (FMath::IsNearlyEqual(V, Value.Get())) return;
	DustlineUiSfx(EDustlineUi::Tick);
	OnBegin.ExecuteIfBound(); OnChanged.ExecuteIfBound(V); OnEnd.ExecuteIfBound();
}

// ------------------------------------------------------------------ toggle
void SToggle::Press()
{
	DustlineUiSfx(IsOn.Get(false) ? EDustlineUi::Off : EDustlineUi::On);
	OnToggled.ExecuteIfBound(!IsOn.Get(false));
}
void SToggle::Construct(const FArguments& A)
{
	IsOn = A._IsOn; OnToggled = A._OnToggled; Anim = IsOn.Get(false) ? 1.f : 0.f;
	SetRenderTransformPivot(FVector2D(0.5, 0.5)); SetRenderTransform(FSlateRenderTransform(FTransform2f(FShear2f(kSkew, 0.f))));
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SToggle::AnimTick));
}
EActiveTimerReturnType SToggle::AnimTick(double, float Dt)
{
	const float Target = IsOn.Get(false) ? 1.f : 0.f;
	if (!FMath::IsNearlyEqual(Anim, Target, 0.002f)) { Anim = FMath::FInterpTo(Anim, Target, Dt, 18.f); Invalidate(EInvalidateWidgetReason::Paint); }
	return EActiveTimerReturnType::Continue;
}
int32 SToggle::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const float TW = 58.f, TH = 30.f, X0 = (G.GetLocalSize().X - TW) * 0.5f, Y0 = (G.GetLocalSize().Y - TH) * 0.5f;
	DrawBox(Out, Layer, G, FVector2f(TW, TH), FVector2f(X0, Y0), Box(Fill(), 3.f), Style);
	DrawBox(Out, Layer + 1, G, FVector2f(TW, TH), FVector2f(X0, Y0), Box(Accent(), 3.f), Style, Anim);
	const float KW = 24.f, KH = 24.f, KX = X0 + 3.f + Anim * (TW - 6.f - KW);
	DrawBox(Out, Layer + 2, G, FVector2f(KW + 4.f, KH + 4.f), FVector2f(KX - 2.f, Y0 + 1.f), Box(Col(0, 0, 0, 0.28f), 4.f), Style);
	DrawBox(Out, Layer + 3, G, FVector2f(KW, KH), FVector2f(KX, Y0 + 3.f), Box(Col(255, 255, 255, 1.f), 2.f), Style);
	return Layer + 4;
}
FReply SToggle::OnMouseButtonDown(const FGeometry&, const FPointerEvent& E)
{
	if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	Press();
	return FReply::Handled();
}

// ------------------------------------------------------------------ gradient / appear
int32 SGradient::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const float Op = Style.GetColorAndOpacityTint().A;
	FLinearColor C0 = A, C1 = B; C0.A *= Op; C1.A *= Op;
	const FVector2f S = G.GetLocalSize();
	TArray<FSlateGradientStop> Stops;
	Stops.Add(FSlateGradientStop(FVector2f(0.f, 0.f), C0));
	Stops.Add(FSlateGradientStop(bH ? FVector2f(S.X, 0.f) : FVector2f(0.f, S.Y), C1));
	FSlateDrawElement::MakeGradient(Out, Layer, G.ToPaintGeometry(), Stops, bH ? Orient_Vertical : Orient_Horizontal, ESlateDrawEffect::None, FVector4f(0.f));
	return Layer + 1;
}

int32 SArc::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const float Target = FMath::Clamp(Value.Get(0.f), 0.f, 1.f);
	Shown += (Target - Shown) * (1.f - FMath::Exp(-9.f * FApp::GetDeltaTime()));
	const FVector2f S = G.GetLocalSize(), C = S * 0.5f;
	const float R = FMath::Min(S.X, S.Y) * 0.5f - Inset - Thick * 0.5f;
	const float A0 = FMath::DegreesToRadians(135.f), Sweep = FMath::DegreesToRadians(270.f);
	auto Arc = [&](float T, int32 L, FLinearColor Tint)
	{
		const int32 N = FMath::Max(2, (int32)(120.f * T)); TArray<FVector2f> P; P.Reserve(N + 1);
		for (int32 i = 0; i <= N; ++i) { const float A = A0 + Sweep * T * (float)i / (float)N; P.Add(FVector2f(C.X + R * FMath::Cos(A), C.Y + R * FMath::Sin(A))); }
		FSlateDrawElement::MakeLines(Out, L, G.ToPaintGeometry(), P, ESlateDrawEffect::None, Tint * Style.GetColorAndOpacityTint(), true, Thick);
	};
	Arc(1.f, Layer, Col(255, 255, 255, 0.16f));
	if (Shown > 0.004f) Arc(Shown, Layer + 1, Color);
	return Layer + 2;
}

void SAppear::Construct(const FArguments& A)
{
	Rise = A._Rise; Delay = A._Delay; SlideX = A._SlideX;
	ChildSlot[ A._Content.Widget ];
	SetRenderOpacity(0.f);
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SAppear::AnimTick));
}
void SAppear::Dismiss()
{
	if (bOut) return;
	bOut = true; OutT = 0.f;
	SetVisibility(EVisibility::HitTestInvisible);
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SAppear::AnimTick));
}
EActiveTimerReturnType SAppear::AnimTick(double, float Dt)
{
	if (bOut)
	{
		OutT += Dt;
		const float U = FMath::Clamp(OutT / 0.30f, 0.f, 1.f), E = U * U * (3.f - 2.f * U);
		SetRenderOpacity(1.f - E);
		SetRenderTransform(FSlateRenderTransform(FVector2f(E * SlideX * 0.8f, E * Rise * 0.5f)));
		return U >= 1.f ? EActiveTimerReturnType::Stop : EActiveTimerReturnType::Continue;
	}
	T += Dt;
	const float U = FMath::Clamp((T - Delay) / 0.55f, 0.f, 1.f), E = 1.f - FMath::Pow(1.f - U, 4.f);
	SetRenderOpacity(FMath::Clamp(E * 1.4f, 0.f, 1.f));
	SetRenderTransform(FSlateRenderTransform(FVector2f((1.f - E) * SlideX, (1.f - E) * Rise)));
	return U >= 1.f ? EActiveTimerReturnType::Stop : EActiveTimerReturnType::Continue;
}

// muelle amortiguado (integración semi-implícita en pasos pequeños: estable con cualquier fps)
static void SpringStep(float& X, float& V, float Target, float Dt, float K, float Zeta)
{
	const float C = 2.f * Zeta * FMath::Sqrt(K);
	for (float Left = FMath::Min(Dt, 0.1f); Left > 0.f; ) { const float H = FMath::Min(Left, 1.f / 240.f); V += (K * (Target - X) - C * V) * H; X += V * H; Left -= H; }
}

void SFader::Construct(const FArguments& A)
{
	bPop = A._Pop; PopFrom = A._PopFrom; Out = A._Out; Target = A._Target;
	ChildSlot[ A._Content.Widget ];
	X = Target.Get(0.f); V = 0.f; if (Out.IsValid()) *Out = X;
	SetRenderOpacity(FMath::Clamp(X, 0.f, 1.f));
	if (bPop) { SetRenderTransformPivot(FVector2D(0.5, 0.5)); SetRenderTransform(FSlateRenderTransform(FMath::Lerp(PopFrom, 1.f, FMath::Clamp(X, 0.f, 1.f)))); }
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SFader::AnimTick));
}
EActiveTimerReturnType SFader::AnimTick(double, float Dt)
{
	const float T = Target.Get(0.f);
	if (FMath::IsNearlyEqual(X, T, 0.001f) && FMath::Abs(V) < 0.01f) { X = T; V = 0.f; return EActiveTimerReturnType::Continue; }
	SpringStep(X, V, T, Dt, bPop ? 420.f : 260.f, bPop ? 0.52f : 1.f);
	if (Out.IsValid()) *Out = X;
	SetRenderOpacity(FMath::Clamp(X * 1.6f, 0.f, 1.f));
	if (bPop) SetRenderTransform(FSlateRenderTransform(FMath::Max(0.05f, PopFrom + (1.f - PopFrom) * X)));
	return EActiveTimerReturnType::Continue;
}

void SLift::Construct(const FArguments& A)
{
	Amount = A._Amount;
	ChildSlot[ A._Content.Widget ];
	SetRenderTransformPivot(FVector2D(0.5, 0.5));
}
void SLift::Kick()
{
	if (!bTimer) { bTimer = true; RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SLift::AnimTick)); }
}
EActiveTimerReturnType SLift::AnimTick(double, float Dt)
{
	const float T = bHover ? 1.f : 0.f;
	SpringStep(X, V, T, Dt, 520.f, 0.62f);
	SetRenderTransform(FSlateRenderTransform(FTransform2f(FScale2f(1.f + Amount * X), FVector2f(0.f, -1.5f * X))));
	if (!bHover && FMath::Abs(X) < 0.002f && FMath::Abs(V) < 0.01f) { X = V = 0.f; SetRenderTransform(FSlateRenderTransform()); bTimer = false; return EActiveTimerReturnType::Stop; }
	return EActiveTimerReturnType::Continue;
}

void SSlideHighlight::Construct(const FArguments& A)
{
	Cols = A._Cols; Rows = A._Rows; Inset = A._Inset; Radius = A._Radius; Index = A._Index;
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SSlideHighlight::AnimTick));
}
EActiveTimerReturnType SSlideHighlight::AnimTick(double, float Dt)
{
	const int32 I = FMath::Max(0, Index.Get(0));
	const FVector2f Target((float)(I % Cols), (float)(I / Cols));
	if (!bInit) { Pos = Target; bInit = true; }
	SpringStep(Pos.X, Vel.X, Target.X, Dt, 380.f, 0.72f); SpringStep(Pos.Y, Vel.Y, Target.Y, Dt, 380.f, 0.72f);
	Invalidate(EInvalidateWidgetReason::Paint);
	return EActiveTimerReturnType::Continue;
}
int32 SSlideHighlight::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FVector2f S = G.GetLocalSize(); const float Cw = S.X / Cols, Ch = S.Y / Rows;
	const FVector2f P(Pos.X * Cw + Inset, Pos.Y * Ch + Inset), Sz(Cw - 2.f * Inset, Ch - 2.f * Inset);
	DrawBox(Out, Layer, G, Sz + FVector2f(0.f, 2.f), P + FVector2f(0.f, 2.f), Box(Col(0, 0, 0, 0.18f), Radius), Style);
	DrawBox(Out, Layer + 1, G, Sz, P, Box(Accent(), Radius, Col(255, 255, 255, 0.22f), 1.f), Style);
	return Layer + 2;
}

int32 SMeter::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const float T = FMath::Clamp(Value.Get(0.f), 0.f, 1.f);
	if (!bInit) { Shown = T; bInit = true; }
	Shown += (T - Shown) * (1.f - FMath::Exp(-9.f * FApp::GetDeltaTime()));
	const FVector2f S = G.GetLocalSize(); const float H = FMath::Min(S.Y, 6.f), Y = (S.Y - H) * 0.5f;
	const FLinearColor C = Tint.IsSet() ? Tint.Get() : Color;
	DrawBox(Out, Layer, G, FVector2f(S.X, H), FVector2f(0.f, Y), Box(Col(255, 255, 255, 0.12f), H * 0.5f), Style);
	if (Shown > 0.002f) DrawBox(Out, Layer + 1, G, FVector2f(FMath::Max(S.X * Shown, H), H), FVector2f(0.f, Y), Box(C, H * 0.5f), Style);
	const float M = Marker.IsSet() ? Marker.Get() : -1.f;
	if (M >= 0.f) DrawBox(Out, Layer + 2, G, FVector2f(2.f, H + 6.f), FVector2f(FMath::Clamp(S.X * M, 0.f, S.X - 2.f), Y - 3.f), Box(Col(255, 255, 255, 0.85f), 1.f), Style);
	return Layer + 3;
}

TSharedRef<SWidget> Chip(TAttribute<FText> Caption, TFunction<FLinearColor()> Fg, TFunction<FLinearColor()> Bg, float Size)
{
	return SNew(SBorder).BorderImage(Box(FLinearColor::White, 3.f)).BorderBackgroundColor_Lambda([Bg]() { return FSlateColor(Bg()); }).Padding(FMargin(11, 3, 11, 4))
		[ SNew(STextBlock).Font(Font(Size)).ColorAndOpacity_Lambda([Fg]() { return FSlateColor(Fg()); }).Text(Caption) ];
}

// ------------------------------------------------------------------ builders
void SSkew::Construct(const FArguments& A)
{
	ChildSlot[ A._Content.Widget ];
	SetRenderTransformPivot(FVector2D(0.5, 0.5));
	SetRenderTransform(FSlateRenderTransform(FTransform2f(FShear2f(A._Amount, 0.f))));
}

int32 SSegBar::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const float T = FMath::Clamp(Value.Get(0.f), 0.f, 1.f);
	if (!bInit) { Shown = 0.f; bInit = true; }
	Shown += (T - Shown) * (1.f - FMath::Exp(-7.f * FApp::GetDeltaTime()));
	const FVector2f S = G.GetLocalSize(); const float Gap = 4.f, W = (S.X - Gap * (Segs - 1)) / (float)Segs;
	for (int32 i = 0; i < Segs; ++i)
	{
		const float F = FMath::Clamp(Shown * Segs - (float)i, 0.f, 1.f);   // el último segmento se llena a medias
		const FVector2f P((W + Gap) * i, 0.f);
		DrawBox(Out, Layer, G, FVector2f(W, S.Y), P, Box(Col(255, 255, 255, 0.13f), 1.5f), Style);
		if (F > 0.01f) DrawBox(Out, Layer + 1, G, FVector2f(W * F, S.Y), P, Box(Color, 1.5f), Style);
	}
	return Layer + 2;
}

static const FButtonStyle& StyleFor(EBtn K)
{
	auto Make = [](const FLinearColor& N, const FLinearColor& H, const FLinearColor& P, float R, const FLinearColor& No, const FLinearColor& Ho)
	{
		FButtonStyle S; S.SetNormal(*Box(N, R, No, No.A > 0.f ? 1.f : 0.f)).SetHovered(*Box(H, R, Ho, Ho.A > 0.f ? 1.5f : 0.f)).SetPressed(*Box(P, R, Ho, Ho.A > 0.f ? 1.5f : 0.f)).SetDisabled(*Box(N, R)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 1, 0, -1));
		return S;
	};
	static FButtonStyle Primary = Make(Accent(), Accent2(), Col(205, 165, 0, 1.f), 4.f, Clear(), Clear());
	static FButtonStyle Secondary = Make(Col(18, 19, 23, 0.86f), Col(255, 255, 255, 0.16f), Col(255, 255, 255, 0.08f), 4.f, Col(255, 255, 255, 0.16f), Accent());
	static FButtonStyle Plain = Make(Clear(), Col(255, 255, 255, 0.09f), Col(255, 255, 255, 0.15f), 4.f, Clear(), Clear());
	static FButtonStyle Danger = Make(Col(255, 62, 56, 0.14f), Col(255, 62, 56, 0.30f), Col(255, 62, 56, 0.18f), 4.f, Col(255, 62, 56, 0.5f), Red());
	static FButtonStyle Round = Make(Col(18, 19, 23, 0.86f), Accent(), Col(205, 165, 0, 1.f), 4.f, Col(255, 255, 255, 0.16f), Clear());
	switch (K) { case EBtn::Primary: return Primary; case EBtn::Plain: return Plain; case EBtn::Round: return Round; case EBtn::Danger: return Danger; default: return Secondary; }
}

TSharedRef<SWidget> Button(const FString& Caption, TFunction<void()> OnClick, EBtn Kind, float Width, float Size)
{
	FLinearColor Fg = FLinearColor::White; FMargin Pad(34, 13);
	if (Kind == EBtn::Primary) Fg = FLinearColor(0.f, 0.f, 0.f, 1.f);
	else if (Kind == EBtn::Danger) Fg = Red();
	else if (Kind == EBtn::Plain) Pad = FMargin(20, 8);
	else if (Kind == EBtn::Round) Pad = FMargin(0, 0);
	const FString Shown = Kind == EBtn::Round ? Caption : Up(Caption);
	TSharedRef<SWidget> B = SNew(SButton).ButtonStyle(&StyleFor(Kind)).ContentPadding(Pad).HAlign(HAlign_Center).VAlign(VAlign_Center)
		.OnHovered(FSimpleDelegate::CreateLambda([]() { DustlineUiSfx(EDustlineUi::Hover); }))
		.OnClicked(FOnClicked::CreateLambda([OnClick, Caption]() { DustlineUiSfx(EDustlineUi::Click); OnClick(); return FReply::Handled(); }))
		[ Text(Shown, Kind == EBtn::Round ? Size : Size + 3.f, Fg, Kind == EBtn::Round ? 2 : 1) ];
	B->SetAccessibleBehavior(EAccessibleBehavior::Summary, FText::FromString(Caption), EAccessibleType::Main);   // VoiceOver lee el rótulo y las pruebas automáticas ven el botón
	TSharedRef<SWidget> Lifted = SNew(SLift).Amount(0.04f)[ SNew(SSkew)[ B ] ];
	if (Kind == EBtn::Round) return SNew(SBox).WidthOverride(56.f).HeightOverride(52.f)[ Lifted ];
	if (Width > 0.f) return SNew(SBox).WidthOverride(Width)[ Lifted ];
	return Lifted;
}

TSharedRef<SWidget> Glass(TSharedRef<SWidget> Content, float R, const FMargin& Pad, const FLinearColor& Tint)
{
	const FLinearColor T = Tint.A > 0.f ? Tint : Ink();
	R = FMath::Min(R * 0.2f, 8.f);   // las esquinas son rectas: el radio de antes solo suaviza un poco
	return SNew(SBackgroundBlur).BlurStrength(16.f).CornerRadius(FVector4(R, R, R, R)).Padding(FMargin(0)).LowQualityFallbackBrush(Box(Col(14, 15, 18, 0.94f), R))
		[ SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(T, R, Col(255, 255, 255, 0.11f), 1.f)).Padding(Pad)[ Content ] ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)[ SNew(SBox).WidthOverride(46.f).HeightOverride(4.f)[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ] ];
}

static const FButtonStyle& InvisibleStyle()
{
	static FButtonStyle S = FButtonStyle().SetNormal(*Box(Clear(), 0)).SetHovered(*Box(Clear(), 0)).SetPressed(*Box(Clear(), 0)).SetDisabled(*Box(Clear(), 0)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
	return S;
}

TSharedRef<SWidget> Segmented(const TArray<FString>& Items, TFunction<int32()> Get, TFunction<void(int32)> Set, float Size)
{
	TSharedRef<SHorizontalBox> H = SNew(SHorizontalBox);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		TSharedRef<bool> Hov = MakeShared<bool>(false);
		H->AddSlot().AutoWidth().Padding(i ? 4.f : 0.f, 0.f, 0.f, 0.f)
		[ SNew(SButton).ButtonStyle(&InvisibleStyle()).ContentPadding(FMargin(0))
			.OnHovered(FSimpleDelegate::CreateLambda([Hov]() { *Hov = true; DustlineUiSfx(EDustlineUi::Hover); }))
			.OnUnhovered(FSimpleDelegate::CreateLambda([Hov]() { *Hov = false; }))
			.OnClicked(FOnClicked::CreateLambda([Set, i]() { DustlineUiSfx(EDustlineUi::Tick); Set(i); return FReply::Handled(); }))
			[ SNew(SBorder).BorderImage_Lambda([Get, i, Hov]() { return Get() == i ? Box(Accent(), 3.f) : (*Hov ? Box(Col(255, 255, 255, 0.20f), 3.f) : Box(Col(255, 255, 255, 0.09f), 3.f)); }).Padding(FMargin(20, 8))
				[ SNew(STextBlock).Font(Font(Size, 2)).ColorAndOpacity_Lambda([Get, i]() { return Get() == i ? FSlateColor(FLinearColor::Black) : FSlateColor(Label()); }).Text(FText::FromString(Up(Items[i]))) ] ] ];
	}
	return SNew(SSkew)[ H ];
}

TSharedRef<SWidget> Pills(const TArray<FString>& Items, TFunction<int32()> Get, TFunction<void(int32)> Set, float Size)
{
	TSharedRef<SWrapBox> W = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(8, 8));
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		TSharedRef<bool> Hov = MakeShared<bool>(false);
		W->AddSlot()
		[ SNew(SSkew)[ SNew(SButton).ButtonStyle(&InvisibleStyle()).ContentPadding(FMargin(0))
			.OnHovered(FSimpleDelegate::CreateLambda([Hov]() { *Hov = true; DustlineUiSfx(EDustlineUi::Hover); }))
			.OnUnhovered(FSimpleDelegate::CreateLambda([Hov]() { *Hov = false; }))
			.OnClicked(FOnClicked::CreateLambda([Set, i]() { DustlineUiSfx(EDustlineUi::Tick); Set(i); return FReply::Handled(); }))
			[ SNew(SBorder).BorderImage_Lambda([Get, i, Hov]() { return Get() == i ? Box(Accent(), 3.f) : (*Hov ? Box(Col(255, 255, 255, 0.20f), 3.f) : Box(Col(255, 255, 255, 0.10f), 3.f)); }).Padding(FMargin(16, 7))
				[ SNew(STextBlock).Font(Font(Size, 2)).ColorAndOpacity_Lambda([Get, i]() { return Get() == i ? FSlateColor(FLinearColor::Black) : FSlateColor(Label()); }).Text(FText::FromString(Up(Items[i]))) ] ] ] ];
	}
	return W;
}

TSharedRef<SWidget> Group(const TArray<TSharedRef<SWidget>>& Rows)
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		if (i > 0) V->AddSlot().AutoHeight().Padding(20, 0, 0, 0)[ SNew(SBox).HeightOverride(1.f)[ SNew(SBorder).BorderImage(Box(Hair(), 0.f)) ] ];
		V->AddSlot().AutoHeight()[ Rows[i] ];
	}
	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Box(Col(12, 13, 16, 0.62f), 4.f, Hair(), 1.f)).Padding(0)[ V ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(4.f)[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ];
}

TSharedRef<SWidget> Row(const FString& Title, TSharedRef<SWidget> Control, const FString& Sub)
{
	TSharedRef<SVerticalBox> L = SNew(SVerticalBox);
	L->AddSlot().AutoHeight()[ Text(Up(Title), 22.f, Label(), 2) ];
	if (!Sub.IsEmpty()) L->AddSlot().AutoHeight().Padding(0, 3, 0, 0)[ Text(Sub, 15.f, Label2(), 0, true) ];
	return SNew(SBox).MinDesiredHeight(64.f)
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(24, 12, 12, 12)[ L ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 10, 22, 10)[ Control ] ];
}

TSharedRef<SWidget> SliderRow(const FString& Title, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Fmt, FSimpleDelegate OnBegin, FSimpleDelegate OnEnd, float Step)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(24, 14, 24, 0)
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(Up(Title), 22.f, Label(), 2) ]
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(STextBlock).Font(Font(30.f, 1)).ColorAndOpacity(Accent()).Text_Lambda([Get, Fmt]() { return FText::FromString(Fmt(Get())); }) ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(14, 2, 14, 12)
		[ SNew(SSlider2).Min(Min).Max(Max).Step(Step).Value_Lambda([Get]() { return Get(); })
			.OnValueChanged(FOnFloatValueChanged::CreateLambda([Set](float V) { Set(V); }))
			.OnCaptureBegin(OnBegin).OnCaptureEnd(OnEnd) ];
}

TSharedRef<SWidget> Section(const FString& Title)
{
	return SNew(SBox).Padding(FMargin(0, 26, 0, 10))
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SSkew)[ SNew(SBox).WidthOverride(8.f).HeightOverride(22.f)[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[ Text(Up(Title), 24.f, Label(), 1) ] ];
}

TSharedRef<SWidget> KeyCap(const FString& K, float Size)
{
	return SNew(SBorder).BorderImage(Box(Col(255, 255, 255, 0.10f), 3.f, Col(255, 255, 255, 0.30f), 1.f)).Padding(FMargin(11, 4))[ Text(K, Size, Label(), 2) ];
}

TSharedRef<SWidget> Tag(const FString& S, const FLinearColor& Bg, const FLinearColor& Fg, float Size)
{
	return SNew(SSkew)[ SNew(SBorder).BorderImage(Box(Bg, 2.f)).Padding(FMargin(16, 3, 16, 4))[ Text(S, Size, Fg, 2) ] ];
}

int32& MenuFocus() { static int32 F = -1; return F; }
TSharedRef<SWidget> MenuItem(const FString& Index, const FString& Caption, TFunction<void()> OnClick, bool bPrimary, float Width, float Size, int32 NavIndex)
{
	TSharedRef<bool> Hov = MakeShared<bool>(false);
	auto Hot = [Hov, NavIndex]() { return NavIndex >= 0 ? MenuFocus() == NavIndex : *Hov; };
	auto IsLit = [Hot, bPrimary]() { return Hot() || (bPrimary && MenuFocus() < 0); };   // la principal cede el amarillo en cuanto se elige otra
	TSharedRef<SWidget> B = SNew(SButton).ButtonStyle(&InvisibleStyle()).ContentPadding(FMargin(0))
		.OnHovered(FSimpleDelegate::CreateLambda([Hov, NavIndex]() { *Hov = true; MenuFocus() = NavIndex; DustlineUiSfx(EDustlineUi::Hover); }))
		.OnUnhovered(FSimpleDelegate::CreateLambda([Hov]() { *Hov = false; }))
		.OnClicked(FOnClicked::CreateLambda([OnClick]() { DustlineUiSfx(EDustlineUi::Click); OnClick(); return FReply::Handled(); }))
		[ SNew(SBox).WidthOverride(Width)
			[ SNew(SOverlay)
				+ SOverlay::Slot()[ SNew(SBorder).BorderImage_Lambda([IsLit]() { return IsLit() ? Box(Accent(), 3.f) : Box(Col(12, 13, 16, 0.74f), 3.f, Col(255, 255, 255, 0.10f), 1.f); }).Padding(FMargin(26, 8, 22, 10))
					[ SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 20, 0)[ SNew(STextBlock).Font(Font(Size * 0.5f, 1)).ColorAndOpacity_Lambda([IsLit]() { return IsLit() ? FSlateColor(Col(0, 0, 0, 0.55f)) : FSlateColor(Accent()); }).Text(FText::FromString(Index)) ]
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(Size, 1)).ColorAndOpacity_Lambda([IsLit]() { return IsLit() ? FSlateColor(FLinearColor::Black) : FSlateColor(Label()); }).Text(FText::FromString(Up(Caption))) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(STextBlock).Font(Font(Size * 0.7f, 2)).ColorAndOpacity_Lambda([IsLit]() { return IsLit() ? FSlateColor(FLinearColor::Black) : FSlateColor(Label3()); }).Text(FText::FromString(TEXT("›"))) ] ] ]
				+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(7.f).Visibility_Lambda([bPrimary]() { return bPrimary ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })[ SNew(SBorder).BorderImage(Box(Accent(), 1.f)) ] ] ] ];
	B->SetAccessibleBehavior(EAccessibleBehavior::Summary, FText::FromString(Caption), EAccessibleType::Main);
	return SNew(SLift).Amount(0.03f)[ SNew(SSkew)[ B ] ];
}

TSharedRef<SWidget> StatBar(const FString& Title, TFunction<float()> Frac, TFunction<FString()> Val, float Width)
{
	return SNew(SBox).WidthOverride(Width)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(Up(Title), 18.f, Label2(), 2) ]
				+ SHorizontalBox::Slot().AutoWidth()[ SNew(STextBlock).Font(Font(24.f, 1)).ColorAndOpacity(Label()).Text_Lambda([Val]() { return FText::FromString(Val()); }) ] ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
			[ SNew(SSkew)[ SNew(SBox).HeightOverride(13.f)[ SNew(SSegBar).Segments(16).Color(Accent()).Value_Lambda([Frac]() { return Frac(); }) ] ] ] ];
}

TSharedRef<SWidget> Spacer(float H) { return SNew(SBox).HeightOverride(H); }
}
