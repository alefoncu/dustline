#pragma once
// Sistema de diseño de Dustline (estilo Apple): paleta, tipografía, cristal esmerilado y controles propios.
#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace DUI
{
	// ---- paleta (colores sRGB 0-255 -> lineal; alfa directo) ----
	FLinearColor Col(int32 R, int32 G, int32 B, float A = 1.f);
	inline FLinearColor Label()    { return Col(255, 255, 255, 1.f); }
	inline FLinearColor Label2()   { return Col(205, 210, 220, 0.74f); }
	inline FLinearColor Label3()   { return Col(205, 210, 220, 0.55f); }
	inline FLinearColor Accent()   { return Col(255, 212, 0, 1.f); }      // amarillo señal Dustline
	inline FLinearColor Accent2()  { return Col(255, 122, 20, 1.f); }     // naranja (objetivos, avisos, resalte)
	inline FLinearColor Cyan()     { return Col(52, 208, 255, 1.f); }
	inline FLinearColor Green()    { return Col(60, 224, 120, 1.f); }
	inline FLinearColor Red()      { return Col(255, 62, 56, 1.f); }
	inline FLinearColor Orange()   { return Col(255, 159, 10, 1.f); }
	inline FLinearColor Ink()      { return Col(12, 13, 16, 0.80f); }     // panel oscuro
	inline FLinearColor Fill()     { return Col(255, 255, 255, 0.16f); }
	inline FLinearColor FillSoft() { return Col(255, 255, 255, 0.08f); }
	inline FLinearColor Card()     { return Col(255, 255, 255, 0.055f); }
	inline FLinearColor Hair()     { return Col(255, 255, 255, 0.10f); }
	inline FLinearColor Clear()    { return Col(0, 0, 0, 0.f); }
	/** Inclinación de los elementos "de carreras" (cizalla horizontal; negativa = sube hacia la derecha). */
	constexpr float kSkew = -0.26f;

	/** Mayúsculas que también cubren á é í ó ú ñ ü (FString::ToUpper solo hace ASCII). */
	FString Up(const FString& S);

	/** Rectángulo redondeado (cacheado). Radio >= alto/2 => cápsula. */
	const FSlateBrush* Box(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor(0, 0, 0, 0), float OutlineW = 0.f);

	/** Tipografía del sistema: Peso 0 = texto (SF), 1 = rótulo condensado grueso (DIN Condensed), 2 = etiqueta en negrita (DIN Alternate). */
	FSlateFontInfo Font(float Size, int32 Weight = 0);
	TSharedRef<class STextBlock> Text(const FString& S, float Size = 20.f, const FLinearColor& C = FLinearColor(1, 1, 1, 1), int32 Weight = 0, bool bWrap = false);

	// ---- widgets propios ----
	class SSlider2 : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SSlider2) : _Min(0.f), _Max(1.f), _Step(0.f) {}
			SLATE_ARGUMENT(float, Min) SLATE_ARGUMENT(float, Max) SLATE_ARGUMENT(float, Step)
			SLATE_ATTRIBUTE(float, Value)
			SLATE_EVENT(FOnFloatValueChanged, OnValueChanged)
			SLATE_EVENT(FSimpleDelegate, OnCaptureBegin)
			SLATE_EVENT(FSimpleDelegate, OnCaptureEnd)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
		void Nudge(int32 Dir);   // mando: un paso a la izquierda o a la derecha
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(240.0, 34.0); }
		virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
		virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
		virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
		virtual void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override { bHover = true; SLeafWidget::OnMouseEnter(G, E); }
		virtual void OnMouseLeave(const FPointerEvent& E) override { bHover = false; SLeafWidget::OnMouseLeave(E); }
	private:
		float Min = 0.f, Max = 1.f, Step = 0.f, LastTick = -1e9f; bool bHover = false, bDrag = false;
		TAttribute<float> Value; FOnFloatValueChanged OnChanged; FSimpleDelegate OnBegin, OnEnd;
		void SetFromPointer(const FGeometry& G, const FPointerEvent& E);
	};

	class SToggle : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SToggle) {}
			SLATE_ATTRIBUTE(bool, IsOn)
			SLATE_EVENT(FOnBooleanValueChanged, OnToggled)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(56.0, 34.0); }
		void Press();   // ratón y mando
		virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	private:
		TAttribute<bool> IsOn; FOnBooleanValueChanged OnToggled; mutable float Anim = 0.f;
		EActiveTimerReturnType AnimTick(double, float Dt);
	};

	/** Aro de medidor (270 grados) con valor animado. */
	class SArc : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SArc) : _Thickness(10.f), _Inset(0.f), _Color(FLinearColor::White) {}
			SLATE_ARGUMENT(float, Thickness) SLATE_ARGUMENT(float, Inset) SLATE_ARGUMENT(FLinearColor, Color)
			SLATE_ATTRIBUTE(float, Value)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Thick = A._Thickness; Inset = A._Inset; Color = A._Color; Value = A._Value; }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(200.0, 200.0); }
	private:
		float Thick = 10.f, Inset = 0.f; FLinearColor Color; TAttribute<float> Value; mutable float Shown = 0.f;
	};

	/** Degradado lineal (orientación horizontal o vertical). */
	class SGradient : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SGradient) : _Horizontal(true) {}
			SLATE_ARGUMENT(bool, Horizontal) SLATE_ARGUMENT(FLinearColor, From) SLATE_ARGUMENT(FLinearColor, To)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs) { bH = InArgs._Horizontal; A = InArgs._From; B = InArgs._To; }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(10.0, 10.0); }
	private:
		bool bH = true; FLinearColor A, B;
	};

	/** Aparece con fundido + desplazamiento (vertical y/o lateral). Dismiss() la retira con la animación inversa. */
	class SAppear : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAppear) : _Rise(14.f), _Delay(0.f), _SlideX(0.f) {}
			SLATE_DEFAULT_SLOT(FArguments, Content) SLATE_ARGUMENT(float, Rise) SLATE_ARGUMENT(float, Delay) SLATE_ARGUMENT(float, SlideX)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
		void Dismiss();
	private:
		float T = 0.f, Rise = 14.f, Delay = 0.f, SlideX = 0.f, OutT = 0.f; bool bOut = false;
		EActiveTimerReturnType AnimTick(double, float Dt);
	};

	/** Valor 0..1 que sigue a Target con un muelle: opacidad (y escala con rebote si Pop). Para marcas de selección. */
	class SFader : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SFader) : _Pop(false), _PopFrom(0.55f) {}
			SLATE_DEFAULT_SLOT(FArguments, Content) SLATE_ARGUMENT(bool, Pop) SLATE_ARGUMENT(float, PopFrom) SLATE_ARGUMENT(TSharedPtr<float>, Out) SLATE_ATTRIBUTE(float, Target)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
	private:
		TSharedPtr<float> Out; bool bPop = false; float PopFrom = 0.55f; TAttribute<float> Target; float X = 0.f, V = 0.f;
		EActiveTimerReturnType AnimTick(double, float Dt);
	};

	/** Se eleva un poco al pasar el ratón (muelle). */
	class SLift : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLift) : _Amount(0.012f) {}
			SLATE_DEFAULT_SLOT(FArguments, Content) SLATE_ARGUMENT(float, Amount)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
		virtual void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override { bHover = true; SCompoundWidget::OnMouseEnter(G, E); Kick(); }
		virtual void OnMouseLeave(const FPointerEvent& E) override { bHover = false; SCompoundWidget::OnMouseLeave(E); Kick(); }
	private:
		bool bHover = false, bTimer = false; float Amount = 0.012f, X = 0.f, V = 0.f;
		void Kick();
		EActiveTimerReturnType AnimTick(double, float Dt);
	};

	/** Pastilla que se desliza (con muelle) a la celda activa de una rejilla Cols x Rows: indicador de pestañas. */
	class SSlideHighlight : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SSlideHighlight) : _Cols(1), _Rows(1), _Inset(2.5f), _Radius(14.f) {}
			SLATE_ARGUMENT(int32, Cols) SLATE_ARGUMENT(int32, Rows) SLATE_ARGUMENT(float, Inset) SLATE_ARGUMENT(float, Radius)
			SLATE_ATTRIBUTE(int32, Index)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(10.0, 10.0); }
	private:
		int32 Cols = 1, Rows = 1; float Inset = 2.5f, Radius = 14.f; TAttribute<int32> Index;
		mutable FVector2f Pos = FVector2f::ZeroVector, Vel = FVector2f::ZeroVector; mutable bool bInit = false;
		EActiveTimerReturnType AnimTick(double, float Dt);
	};

	/** Barra fina animada con marca opcional (valor de serie). */
	class SMeter : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMeter) : _Color(FLinearColor::White) {}
			SLATE_ARGUMENT(FLinearColor, Color)
			SLATE_ATTRIBUTE(float, Value) SLATE_ATTRIBUTE(float, Marker) SLATE_ATTRIBUTE(FLinearColor, Tint)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs) { Color = InArgs._Color; Value = InArgs._Value; Marker = InArgs._Marker; Tint = InArgs._Tint; }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(10.0, 8.0); }
	private:
		FLinearColor Color; TAttribute<float> Value, Marker; TAttribute<FLinearColor> Tint; mutable float Shown = 0.f; mutable bool bInit = false;
	};

	/** Inclina (cizalla) su contenido: da el aire de "carreras" a botones, rótulos y paneles. */
	class SSkew : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SSkew) : _Amount(kSkew) {}
			SLATE_DEFAULT_SLOT(FArguments, Content) SLATE_ARGUMENT(float, Amount)
		SLATE_END_ARGS()
		void Construct(const FArguments& InArgs);
	};

	/** Barra de segmentos inclinados que se encienden con el valor (potencia, velocidad...). Anima hacia el valor. */
	class SSegBar : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SSegBar) : _Segments(14), _Color(FLinearColor::White) {}
			SLATE_ARGUMENT(int32, Segments) SLATE_ARGUMENT(FLinearColor, Color)
			SLATE_ATTRIBUTE(float, Value)
		SLATE_END_ARGS()
		void Construct(const FArguments& A) { Segs = A._Segments; Color = A._Color; Value = A._Value; }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(260.0, 16.0); }
	private:
		int32 Segs = 14; FLinearColor Color; TAttribute<float> Value; mutable float Shown = 0.f; mutable bool bInit = false;
	};

	// ---- constructores de alto nivel ----
	enum class EBtn : uint8 { Primary, Secondary, Plain, Danger, Round };
	/** Cápsula de color con texto (etiquetas de variación, "Instalado"...). */
	TSharedRef<SWidget> Chip(TAttribute<FText> Caption, TFunction<FLinearColor()> Fg, TFunction<FLinearColor()> Bg, float Size = 16.f);
	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, EBtn Kind = EBtn::Secondary, float Width = 0.f, float Size = 21.f);
	TSharedRef<SWidget> Glass(TSharedRef<SWidget> Content, float Radius = 28.f, const FMargin& Pad = FMargin(24.f), const FLinearColor& Tint = FLinearColor(0.f, 0.f, 0.f, 0.f));
	TSharedRef<SWidget> Segmented(const TArray<FString>& Items, TFunction<int32()> Get, TFunction<void(int32)> Set, float Size = 18.f);
	TSharedRef<SWidget> Pills(const TArray<FString>& Items, TFunction<int32()> Get, TFunction<void(int32)> Set, float Size = 17.f);
	TSharedRef<SWidget> Group(const TArray<TSharedRef<SWidget>>& Rows);
	TSharedRef<SWidget> Row(const FString& Title, TSharedRef<SWidget> Control, const FString& Sub = FString());
	TSharedRef<SWidget> SliderRow(const FString& Title, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Fmt,
		FSimpleDelegate OnBegin = FSimpleDelegate(), FSimpleDelegate OnEnd = FSimpleDelegate(), float Step = 0.f);
	TSharedRef<SWidget> Section(const FString& Title);
	TSharedRef<SWidget> KeyCap(const FString& K, float Size = 16.f);
	TSharedRef<SWidget> Spacer(float H);
	/** Rótulo inclinado (etiqueta): texto sobre cápsula recta de color. */
	TSharedRef<SWidget> Tag(const FString& S, const FLinearColor& Bg, const FLinearColor& Fg, float Size = 20.f);
	/** Entrada grande de menú (inclinada, con número, resalte naranja al pasar el ratón). Primary = naranja fija. */
	TSharedRef<SWidget> MenuItem(const FString& Index, const FString& Caption, TFunction<void()> OnClick, bool bPrimary, float Width = 560.f, float Size = 46.f, int32 NavIndex = -1);
	/** Entrada del menú resaltada con el teclado o el mando (-1 = ninguna; el ratón la anula). */
	int32& MenuFocus();
	/** Barra de estadística: título, segmentos y valor. */
	TSharedRef<SWidget> StatBar(const FString& Title, TFunction<float()> Frac, TFunction<FString()> Val, float Width = 420.f);
}
