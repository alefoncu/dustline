#include "DustlineCar.h"
#include "DustlineSoundGen.h"
#include "DustlineCarParts.h"
#include "UnrealClient.h"
#include "Misc/App.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "DustlineUI.h"
#include "DustlineMenu.h"
#include "DustlinePadNav.h"
#include "DustlineSettings.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Engine/World.h"
#include "Components/DirectionalLightComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Styling/CoreStyle.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Containers/Ticker.h"

// el fichero va por estilo de carrocería (no por posición en la lista), así quitar o reordenar modelos no mezcla ajustes
static FString SetupPath(int32 Model) { return FPaths::ProjectSavedDir() / TEXT("Garage") / FString::Printf(TEXT("setup_%d.json"), ADustlineCar::GetModel(Model).Style); }

void ADustlineCar::SaveSetupToDisk() const
{
	FString Json; if (FJsonObjectConverter::UStructToJsonObjectString(Setup, Json)) FFileHelper::SaveStringToFile(Json, *SetupPath(Setup.Model));
	FFileHelper::SaveStringToFile(FString::FromInt(GetModel(Setup.Model).Style), *(FPaths::ProjectSavedDir() / TEXT("Garage") / TEXT("last_model.txt")));
}
bool ADustlineCar::LoadSetupFromDisk(int32 Model, FDustlineSetup& Out)
{
	FString Json; if (!FFileHelper::LoadFileToString(Json, *SetupPath(Model))) return false;
	const bool bOk = FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Out, 0, 0);
	Out.Ballast = 0.f;   // el lastre ya no se ofrece en el taller
	return bOk;
}

void ADustlineCar::SelectModel(int32 Index)
{
	FDustlineSetup S = StockSetup(Index);
	LoadSetupFromDisk(Index, S);
	S.Model = Index;
	Setup = S; bSetupDirty = true;
}

ADustlineCar::FGarageStats ADustlineCar::StatsFor(const FDustlineSetup& S) const
{
	const FDustlineModel& M = GetModel(S.Model);
	FGarageStats R;
	const float TurboEff = S.bElectric ? 0.f : S.Turbo;
	R.HP = S.EngineCC * 0.065f * DustlinePowerScale(S.EngineCC, S.Turbo, S.bElectric); R.PeakHP = DustlinePeakHp(S.EngineCC, S.Turbo, S.bElectric);
	const float wheelMass = S.TireRadiusM * S.TireRadiusM * S.TireWidthM * 520.f, stock = M.Radius * M.Radius * M.Width * 520.f;
	R.Mass = FMath::Max(450.f, M.Mass + DustlineEngineMassDelta(M, S.EngineCC, S.Turbo, S.bElectric) + (wheelMass - stock) + S.Ballast + (S.TravelM - M.Travel) * 60.f + DustlineRackMass(S) + (S.bSnorkel ? 6.f : 0.f) + DustlineAccMass(S));
	R.VMaxKmh = 34.f * (S.TireRadiusM / 0.46f) * (1.f + 0.12f * TurboEff) * DustlineTopFactor(M, S.EngineCC, S.Turbo, S.bElectric) * 3.6f;
	R.PowerToWeight = R.PeakHP / R.Mass * 1000.f;
	R.Clearance = GroundClearance(S);
	R.Cyl = S.bElectric ? 0 : EngineCylinders(S.EngineCC);
	return R;
}

ADustlineCar::FGarageStats ADustlineCar::GarageStats() const { return StatsFor(Setup); }

namespace
{
struct FPart { FString Name, Desc; TFunction<void(FDustlineSetup&)> Apply; TFunction<bool(const FDustlineSetup&)> Match; };
bool Eq(float a, float b) { return FMath::IsNearlyEqual(a, b, 0.006f); }
FString EngDesc(float cc)
{
	const int32 cyl = ADustlineCar::EngineCylinders(cc);
	const TCHAR* Rasgo = cc < 2000.f ? TEXT("Tapa de plástico lisa") : (cc < 2800.f ? TEXT("Cubierta con nervios") : (cc < 3600.f ? TEXT("Pleno pulido") : (cc < 4800.f ? TEXT("Filtro redondo clásico") : (cc < 6300.f ? TEXT("Filtro cónico rojo") : (cc < 8000.f ? TEXT("Trompetas de admisión") : TEXT("Supercargador"))))));
	return FString::Printf(TEXT("%.1f L  ·  %d cil.  ·  %.0f CV  ·  %s"), cc / 1000.f, cyl, cc * 0.065f, Rasgo);
}
FString ElecDesc(float cc)
{
	const float Hp = cc * 0.065f;
	return FString::Printf(TEXT("Eléctrico  ·  %.0f kW (%.0f CV)  ·  par instantáneo, una marcha, frenada regenerativa"), Hp * 0.7457f, Hp);
}
// índice de categoría -> nombre; el 6 era el lastre (retirado) y ahora es la defensa trasera
const TCHAR* GCatNames[] = { TEXT("Motor"), TEXT("Turbo"), TEXT("Tamaño"), TEXT("Neumático"), TEXT("Suspensión"), TEXT("Tracción"), TEXT("Trasera"), TEXT("Equipo"), TEXT("Delantera"), TEXT("Capó"), TEXT("Luces"), TEXT("Color"), TEXT("Acabado"), TEXT("Llantas") };
constexpr int32 CatPaint = 11;
// lo que ve el jugador: cuatro grupos, con las categorías dentro
const TCHAR* GGroupNames[] = { TEXT("Ruedas"), TEXT("Pintura"), TEXT("Accesorios"), TEXT("Motor") };
const int32 GOrder[] = { 2, 3, 13, 11, 12, 8, 6, 9, 10, 7, 0, 1, 4, 5 };
int32 GroupOf(int32 Cat) { return (Cat == 2 || Cat == 3 || Cat == 13) ? 0 : ((Cat == 11 || Cat == 12) ? 1 : ((Cat >= 6 && Cat <= 10) ? 2 : 3)); }
int32 FirstOf(int32 Group) { static const int32 F[] = { 2, 11, 8, 0 }; return F[FMath::Clamp(Group, 0, 3)]; }

TArray<FPart> MakeParts(int32 Cat, const FDustlineModel& M)
{
	TArray<FPart> P;
	auto Add = [&P](const FString& N, const FString& D, TFunction<void(FDustlineSetup&)> A, TFunction<bool(const FDustlineSetup&)> Mt) { P.Add(FPart{ N, D, A, Mt }); };
	if (Cat == 0)
	{
		const float Stock = M.CC;
		const bool bEl0 = M.Electric;
		Add(TEXT("Original"), TEXT("Motor de fábrica  ·  ") + (bEl0 ? ElecDesc(Stock) : EngDesc(Stock)), [Stock, bEl0](FDustlineSetup& S) { S.EngineCC = Stock; S.bElectric = bEl0; if (bEl0) S.Turbo = 0.f; }, [Stock, bEl0](const FDustlineSetup& S) { return Eq(S.EngineCC, Stock) && S.bElectric == bEl0; });
		struct E { const TCHAR* N; float CC; };
		for (const E& e : { E{ TEXT("Compacto"), 1600.f }, E{ TEXT("Turismo"), 2400.f }, E{ TEXT("Deportivo V6"), 3200.f }, E{ TEXT("V8 todoterreno"), 4000.f } })
		{ if (M.Style == 7) continue;   // el carrito no tiene vano motor: un motor de combustión quedaría al aire
			const float CC = e.CC; Add(e.N, EngDesc(CC), [CC](FDustlineSetup& S) { S.EngineCC = CC; S.bElectric = false; }, [CC](const FDustlineSetup& S) { return Eq(S.EngineCC, CC) && !S.bElectric; }); }
		struct Ev { const TCHAR* N; float Kw; };
		for (const Ev& e : { Ev{ TEXT("Motor eléctrico"), 130.f } })
		{ const float CC = e.Kw * 1.341f / 0.065f; Add(e.N, ElecDesc(CC), [CC](FDustlineSetup& S) { S.EngineCC = CC; S.bElectric = true; S.Turbo = 0.f; }, [CC](const FDustlineSetup& S) { return Eq(S.EngineCC, CC) && S.bElectric; }); }
	}
	else if (Cat == 1)
	{
		const float Stock = M.Turbo;
		Add(TEXT("Original"), Stock < 0.05f ? FString(TEXT("Sin turbo de fábrica")) : FString::Printf(TEXT("Turbo de fábrica  ·  +%.0f %% de potencia"), Stock * 50.f), [Stock](FDustlineSetup& S) { if (!S.bElectric) S.Turbo = Stock; }, [Stock](const FDustlineSetup& S) { return Eq(S.Turbo, Stock); });
		struct T { const TCHAR* N; const TCHAR* D; float V; };
		for (const T& t : { T{ TEXT("Sin turbo"), TEXT("Sin turbo ni intercooler: respuesta inmediata y menos peso"), 0.f }, T{ TEXT("Turbo pequeño"), TEXT("Un turbo compacto  ·  +30 % de potencia"), 0.6f }, T{ TEXT("Turbo medio"), TEXT("Un turbo con intercooler grande  ·  +60 %"), 1.2f },
			T{ TEXT("Doble turbo"), TEXT("Dos turbos  ·  +90 % de potencia"), 1.8f }, T{ TEXT("Competición"), TEXT("Dos turbos grandes, compresor cromado y fundas térmicas  ·  +120 %"), 2.4f }, T{ TEXT("Extremo"), TEXT("Tres turbos y botella de nitro  ·  +150 %"), 3.0f } })
		{ if ((M.Style == 4 || M.Style == 6) && t.V > 1.85f) continue;   // el capó bajo del buggy y del crawler no tapa los turbos grandes
			const float V = t.V; Add(t.N, t.D + (FString)TEXT("  (no aplica a motores eléctricos)"), [V](FDustlineSetup& S) { if (!S.bElectric) S.Turbo = V; }, [V](const FDustlineSetup& S) { return Eq(S.Turbo, V); }); }
	}
	else if (Cat == 2)
	{
		const float R = M.Radius, W = M.Width;
		Add(TEXT("Originales"), FString::Printf(TEXT("De fábrica  ·  %.0f cm de radio  ·  %.0f cm de ancho"), R * 100.f, W * 100.f), [R, W](FDustlineSetup& S) { S.TireRadiusM = R; S.TireWidthM = W; }, [R, W](const FDustlineSetup& S) { return Eq(S.TireRadiusM, R) && Eq(S.TireWidthM, W); });
		struct Wh { const TCHAR* N; float R, W; };
		for (const Wh& w : { Wh{ TEXT("Urbanas 15\""), 0.33f, 0.22f }, Wh{ TEXT("Estándar 17\""), 0.40f, 0.28f }, Wh{ TEXT("Todoterreno 33\""), 0.42f, 0.29f }, Wh{ TEXT("Grandes 35\""), 0.445f, 0.31f }, Wh{ TEXT("Monster 40\""), 0.51f, 0.35f }, Wh{ TEXT("Gigantes 44\""), 0.56f, 0.38f } })
		{ if (M.Style == 6 && w.R < 0.35f) continue;   // el crawler con ruedas urbanas queda con un hueco enorme entre rueda y carrocería
		  if (M.Style == 7 && w.R > 0.45f) continue;   // al carrito de golf no se le ofrecen ruedas mayores de 35": con ellas el chasis queda enano entre los neumáticos
			const float r = w.R, wd = w.W; Add(w.N, FString::Printf(TEXT("%.0f cm de radio  ·  %.0f cm de ancho"), r * 100.f, wd * 100.f), [r, wd](FDustlineSetup& S) { S.TireRadiusM = r; S.TireWidthM = wd; }, [r, wd](const FDustlineSetup& S) { return Eq(S.TireRadiusM, r) && Eq(S.TireWidthM, wd); }); }
	}
	else if (Cat == 3)
	{
		struct Ty { const TCHAR* N; const TCHAR* D; };
		int32 i = 0;
		for (const Ty& t : { Ty{ TEXT("Carretera"), TEXT("Mucho agarre en asfalto y firme duro; resbala en barro y nieve") }, Ty{ TEXT("Todo terreno"), TEXT("Buen equilibrio entre tierra, hierba y carretera") }, Ty{ TEXT("Barro"), TEXT("Tacos profundos: arrastran en barro y tierra blanda") },
			Ty{ TEXT("Clavos"), TEXT("Imprescindibles sobre nieve y hielo") }, Ty{ TEXT("Balón"), TEXT("Gran superficie: flotan sobre arena y nieve blanda") } })
		{ const int32 k = i++; Add(t.N, t.D, [k](FDustlineSetup& S) { S.TireType = k; }, [k](const FDustlineSetup& S) { return S.TireType == k; }); }
	}
	else if (Cat == 4)
	{
		const float St = M.Stiff, Tr = M.Travel;
		Add(TEXT("Original"), FString::Printf(TEXT("De fábrica  ·  dureza ×%.1f  ·  %.0f cm de recorrido"), St, Tr * 100.f), [St, Tr](FDustlineSetup& S) { S.Stiffness = St; S.TravelM = Tr; }, [St, Tr](const FDustlineSetup& S) { return Eq(S.Stiffness, St) && Eq(S.TravelM, Tr); });
		struct Su { const TCHAR* N; const TCHAR* D; float St, Tr; };
		for (const Su& s : { Su{ TEXT("Deportiva baja"), TEXT("Dura y baja: precisa en firme, mala en terreno roto"), 1.9f, 0.30f }, Su{ TEXT("Confort"), TEXT("Blanda y filtrante, algo de balanceo"), 0.55f, 0.55f }, Su{ TEXT("Todoterreno"), TEXT("Recorrido largo y dureza media"), 0.95f, 0.70f },
			Su{ TEXT("Competición"), TEXT("Dura con mucho recorrido: la mejor para saltos"), 1.5f, 0.80f }, Su{ TEXT("Rock crawler"), TEXT("Recorrido máximo para trepar rocas"), 0.8f, 0.95f } })
		{ const float a = s.St, b = s.Tr; Add(s.N, FString::Printf(TEXT("%s  ·  ×%.1f  ·  %.0f cm"), s.D, a, b * 100.f), [a, b](FDustlineSetup& S) { S.Stiffness = a; S.TravelM = b; }, [a, b](const FDustlineSetup& S) { return Eq(S.Stiffness, a) && Eq(S.TravelM, b); }); }
	}
	else if (Cat == 5)
	{
		struct Dr { const TCHAR* N; const TCHAR* D; };
		int32 i = 0;
		for (const Dr& d : { Dr{ TEXT("4×4 integral"), TEXT("Tracción en las cuatro ruedas: máximo agarre y estabilidad") }, Dr{ TEXT("Trasera"), TEXT("Más divertida y deslizante, exige más pilotaje") }, Dr{ TEXT("Delantera"), TEXT("Estable y fácil, pero se queda sin tracción en cuesta") } })
		{ const int32 k = i++; Add(d.N, d.D, [k](FDustlineSetup& S) { S.Drive = k; }, [k](const FDustlineSetup& S) { return S.Drive == k; }); }
	}
	else if (Cat == 7)
	{
		const bool bSnorkelOk = M.Style == 0 || M.Style == 2 || M.Style == 5;   // el Defender y el crawler lo traen de serie; el buggy lleva el motor detrás
		if (bSnorkelOk)
		{
			Add(TEXT("Sin snorkel"), TEXT("Toma de aire de serie, a media altura del vano motor"), [](FDustlineSetup& S) { S.bSnorkel = false; }, [](const FDustlineSetup& S) { return !S.bSnorkel; });
			Add(TEXT("Snorkel"), TEXT("Lleva la toma de aire a la altura del techo: vadea mucho más hondo sin ahogar el motor"), [](FDustlineSetup& S) { S.bSnorkel = true; }, [](const FDustlineSetup& S) { return S.bSnorkel; });
		}
		const bool bRackV = M.Style != 4 && M.Style != 7;   // el buggy y el carrito solo tienen la baca de expedición
		if (M.Style != 6) Add(TEXT("Sin baca"), TEXT("Techo despejado"), [](FDustlineSetup& S) { S.Rack = 0; S.bRack = false; }, [](const FDustlineSetup& S) { return DustlineRackKind(S) == 0; });
		if (M.Style != 6 && bRackV) Add(TEXT("Barras transversales"), TEXT("Dos barras ligeras y una bolsa estanca  ·  +12 kg  ·  casi sin resistencia al aire"), [](FDustlineSetup& S) { S.Rack = 3; S.bRack = false; }, [](const FDustlineSetup& S) { return DustlineRackKind(S) == 3; });
		if (M.Style != 6 && bRackV) Add(TEXT("Plataforma"), TEXT("Cesta plana con borde de rejilla para cargar lo que quieras  ·  +30 kg"), [](FDustlineSetup& S) { S.Rack = 2; S.bRack = false; }, [](const FDustlineSetup& S) { return DustlineRackKind(S) == 2; });
		if (M.Style != 6 && bRackV) Add(TEXT("Equipo de acampada"), TEXT("Tienda enrollada, palas de arena, pala y un bidón  ·  +38 kg"), [](FDustlineSetup& S) { S.Rack = 4; S.bRack = false; }, [](const FDustlineSetup& S) { return DustlineRackKind(S) == 4; });
		if (M.Style != 6) Add(TEXT("Baca de expedición"), TEXT("Baca tubular con bidones, rueda de repuesto y barra de luz  ·  +45 kg y algo más de balanceo"), [](FDustlineSetup& S) { S.Rack = 1; S.bRack = false; }, [](const FDustlineSetup& S) { return DustlineRackKind(S) == 1; });
	}
	if (Cat == 8 && M.Style != 4)
	{
			Add(TEXT("De serie"), TEXT("La defensa original del coche"), [](FDustlineSetup& S) { S.FrontBumper = 0; }, [](const FDustlineSetup& S) { return S.FrontBumper == 0; });
			Add(TEXT("Barra tubular"), TEXT("Tubo doble que abraza el morro  ·  +22 kg  ·  protege faros y parrilla"), [](FDustlineSetup& S) { S.FrontBumper = 1; }, [](const FDustlineSetup& S) { return S.FrontBumper == 1; });
			Add(TEXT("Acero con cabrestante"), TEXT("Chapa de acero con guía de cable, grilletes y dos faros  ·  +55 kg"), [](FDustlineSetup& S) { S.FrontBumper = 2; }, [](const FDustlineSetup& S) { return S.FrontBumper == 2; });
			Add(TEXT("Protector de bajos"), TEXT("Barra, placa inclinada bajo el morro y barra LED  ·  +42 kg"), [](FDustlineSetup& S) { S.FrontBumper = 3; }, [](const FDustlineSetup& S) { return S.FrontBumper == 3; });
			Add(TEXT("Jaula de roca"), TEXT("Tres aros, cuernos sobre las aletas y placa de bajos  ·  +78 kg  ·  más resistente, más pesada"), [](FDustlineSetup& S) { S.FrontBumper = 4; }, [](const FDustlineSetup& S) { return S.FrontBumper == 4; });
	}
	if (Cat == 6 && M.Style != 4)
	{
			Add(TEXT("De serie"), TEXT("La defensa original del coche"), [](FDustlineSetup& S) { S.RearBumper = 0; }, [](const FDustlineSetup& S) { return S.RearBumper == 0; });
			Add(TEXT("Barra tubular"), TEXT("Tubo doble ligero  ·  +14 kg"), [](FDustlineSetup& S) { S.RearBumper = 1; }, [](const FDustlineSetup& S) { return S.RearBumper == 1; });
			Add(TEXT("Acero con grilletes"), TEXT("Chapa de acero con dos puntos de remolque  ·  +38 kg"), [](FDustlineSetup& S) { S.RearBumper = 2; }, [](const FDustlineSetup& S) { return S.RearBumper == 2; });
			Add(TEXT("Escalones y bola"), TEXT("Defensa de acero con escalones y bola de remolque  ·  +52 kg"), [](FDustlineSetup& S) { S.RearBumper = 3; }, [](const FDustlineSetup& S) { return S.RearBumper == 3; });
	}
	if (Cat == 9 && M.Style != 4 && M.Style != 6)
	{
		Add(TEXT("Capó de serie"), TEXT("Sin modificar"), [](FDustlineSetup& S) { S.Hood = 0; }, [](const FDustlineSetup& S) { return S.Hood == 0; });
		Add(TEXT("Toma de aire"), TEXT("Toma central del color de la carrocería"), [](FDustlineSetup& S) { S.Hood = 1; }, [](const FDustlineSetup& S) { return S.Hood == 1; });
		Add(TEXT("Rejillas"), TEXT("Ventilación lateral en dos filas de cinco"), [](FDustlineSetup& S) { S.Hood = 2; }, [](const FDustlineSetup& S) { return S.Hood == 2; });
		Add(TEXT("Cubierta mate"), TEXT("Panel negro antirreflejos con cuatro pasadores"), [](FDustlineSetup& S) { S.Hood = 3; }, [](const FDustlineSetup& S) { return S.Hood == 3; });
		Add(TEXT("Doble toma"), TEXT("Dos tomas de aire paralelas"), [](FDustlineSetup& S) { S.Hood = 4; }, [](const FDustlineSetup& S) { return S.Hood == 4; });
	}
	if (Cat == 12)
	{
		Add(TEXT("Brillante"), TEXT("Pintura con barniz  ·  el acabado de fábrica"), [](FDustlineSetup& S) { S.Finish = 0; }, [](const FDustlineSetup& S) { return S.Finish == 0; });
		Add(TEXT("Mate"), TEXT("Sin reflejos  ·  aspecto militar"), [](FDustlineSetup& S) { S.Finish = 1; }, [](const FDustlineSetup& S) { return S.Finish == 1; });
		Add(TEXT("Metalizado"), TEXT("Partículas metálicas bajo barniz  ·  brilla más con el sol"), [](FDustlineSetup& S) { S.Finish = 2; }, [](const FDustlineSetup& S) { return S.Finish == 2; });
		Add(TEXT("Polvo de pista"), TEXT("Barro seco ya asentado sobre la pintura  ·  apagado y terroso"), [](FDustlineSetup& S) { S.Finish = 3; }, [](const FDustlineSetup& S) { return S.Finish == 3; });
	}
	if (Cat == 13)
	{
		Add(TEXT("De serie"), TEXT("La llanta que corresponde a cada neumático"), [](FDustlineSetup& S) { S.WheelStyle = 0; }, [](const FDustlineSetup& S) { return S.WheelStyle == 0; });
		Add(TEXT("Acero"), TEXT("Disco de chapa embutida con agujeros  ·  robusta y sencilla"), [](FDustlineSetup& S) { S.WheelStyle = 1; }, [](const FDustlineSetup& S) { return S.WheelStyle == 1; });
		Add(TEXT("Beadlock"), TEXT("Anillo exterior con 24 pernos  ·  para circular con poca presión"), [](FDustlineSetup& S) { S.WheelStyle = 2; }, [](const FDustlineSetup& S) { return S.WheelStyle == 2; });
		Add(TEXT("Multirradio"), TEXT("Diez radios finos pulidos"), [](FDustlineSetup& S) { S.WheelStyle = 3; }, [](const FDustlineSetup& S) { return S.WheelStyle == 3; });
		Add(TEXT("Cinco radios negros"), TEXT("Radios gruesos en negro con labio pulido"), [](FDustlineSetup& S) { S.WheelStyle = 4; }, [](const FDustlineSetup& S) { return S.WheelStyle == 4; });
	}
	if (Cat == 10 && M.Style != 4 && M.Style != 6)
	{
		Add(TEXT("Sin luces"), TEXT("Techo despejado"), [](FDustlineSetup& S) { S.RoofLights = 0; }, [](const FDustlineSetup& S) { return S.RoofLights == 0; });
		Add(TEXT("Dos focos"), TEXT("Dos focos grandes redondos  ·  +3 kg"), [](FDustlineSetup& S) { S.RoofLights = 1; }, [](const FDustlineSetup& S) { return S.RoofLights == 1; });
		Add(TEXT("Cuatro faros"), TEXT("Fila de cuatro faros redondos  ·  +5 kg"), [](FDustlineSetup& S) { S.RoofLights = 2; }, [](const FDustlineSetup& S) { return S.RoofLights == 2; });
		Add(TEXT("Barra LED"), TEXT("Barra LED de ancho completo  ·  +4 kg"), [](FDustlineSetup& S) { S.RoofLights = 3; }, [](const FDustlineSetup& S) { return S.RoofLights == 3; });
		Add(TEXT("Barra doble y focos"), TEXT("Dos barras LED y focos laterales  ·  +9 kg  ·  centro de masas algo más alto"), [](FDustlineSetup& S) { S.RoofLights = 4; }, [](const FDustlineSetup& S) { return S.RoofLights == 4; });
	}
	return P;
}
}

static TWeakPtr<DUI::SAppear> GGarageRoot;

static TFunction<void(int32)> GGarageSetTab; static TSharedPtr<int32> GGarageTab; static TSharedPtr<FLinearColor> GGarageCommitted;
void ADustlineCar::GarageTabKey(int32 Idx, int32 Delta)
{
	if (!GGarageSetTab || !GGarageTab.IsValid()) return;
	if (Idx >= 0) { if (Idx < 4) GGarageSetTab(FirstOf(Idx)); return; }
	const int32 N = (int32)UE_ARRAY_COUNT(GOrder);
	int32 At = 0; for (int32 i = 0; i < N; ++i) if (GOrder[i] == *GGarageTab) At = i;
	for (int32 k = 0; k < N; ++k)   // se saltan las que este coche no admite
	{
		At = (At + Delta + N) % N;
		if (GOrder[At] == CatPaint || MakeParts(GOrder[At], GetModel(Setup.Model)).Num() > 0) break;
	}
	GGarageSetTab(GOrder[At]);
}

TSharedRef<SWidget> ADustlineCar::BuildGarageWidget()
{
	using namespace DUI;
	ADustlineCar* Car = this;
	FDustlineSettings* St = &FDustlineSettings::Get();
	TSharedRef<int32> Tab = MakeShared<int32>(2);   // se abre en Ruedas, con el coche entero
	TSharedRef<TSharedPtr<FPart>> Hover = MakeShared<TSharedPtr<FPart>>();   // pieza bajo el cursor: las cifras muestran cómo quedaría
	TSharedRef<FLinearColor> Committed = MakeShared<FLinearColor>(Car->Setup.Paint);   // color elegido (la vista previa al pasar el ratón no lo cambia)
	TSharedRef<TSharedPtr<SBox>> Holder = MakeShared<TSharedPtr<SBox>>();

	// ---- cifras: valor animado, aviso de color al cambiar, barra con marca del valor de serie
	struct FTileState { float Shown = 0.f, Last = 0.f, Flash = 0.f; bool bInit = false; };
	auto Tile = [Car, Hover](const FString& Caption, TFunction<float(const FGarageStats&)> Raw, TFunction<FString(float)> Fmt, TFunction<float(const FGarageStats&)> Norm, bool bHigherBetter) -> TSharedRef<SWidget>
	{
		TFunction<float()> Target = [Car, Raw]() { return Raw(Car->GarageStats()); };
		auto Preview = [Car, Hover, Raw](float& Out) -> bool { if (!Hover->IsValid() || (*Hover)->Match(Car->Setup)) return false; FDustlineSetup Cand = Car->Setup; (*Hover)->Apply(Cand); Out = Raw(Car->StatsFor(Cand)); return !FMath::IsNearlyEqual(Out, Raw(Car->GarageStats()), 0.4f); };
		TSharedRef<FTileState> S = MakeShared<FTileState>();
		auto FlashColor = [S](const FLinearColor& Base) { const float F = S->Flash; return FMath::Lerp(Base, F > 0.f ? Green() : Orange(), FMath::Clamp(FMath::Abs(F), 0.f, 1.f)); };
		auto Val = [Car, Norm](bool bStock) { const FGarageStats G = bStock ? Car->StatsFor(StockSetup(Car->Setup.Model)) : Car->GarageStats(); return Norm(G); };
		return SNew(SBorder).BorderImage(Box(Card(), 4.f, Hair(), 1.f)).Padding(FMargin(14, 6, 14, 9))
			[ SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(Up(Caption), 16.f, Label2(), 2) ]
						+ SHorizontalBox::Slot().AutoWidth()[ SNew(STextBlock).Font(Font(18.f, 1)).Visibility_Lambda([Preview]() { float V; return Preview(V) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
							.ColorAndOpacity_Lambda([Preview, Raw, Car, bHigherBetter]() { float V; if (!Preview(V)) return FSlateColor(Label()); return (V > Raw(Car->GarageStats())) == bHigherBetter ? FSlateColor(Green()) : FSlateColor(Orange()); })
							.Text_Lambda([Preview, Fmt]() { float V; return Preview(V) ? FText::FromString(FString::Printf(TEXT("\u2192 %s"), *Fmt(V))) : FText(); }) ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 0)[ SNew(STextBlock).Font(Font(32.f, 1))
					.ColorAndOpacity_Lambda([FlashColor]() { return FlashColor(Label()); })
					.Text_Lambda([S, Target, Fmt, bHigherBetter]()
					{
						const float T = Target(), Dt = FApp::GetDeltaTime();
						if (!S->bInit) { S->bInit = true; S->Shown = S->Last = T; }
						if (!FMath::IsNearlyEqual(T, S->Last, 0.4f)) { const float Up = (T > S->Last) == bHigherBetter ? 1.f : -1.f; S->Flash = Up; S->Last = T; }
						S->Flash *= FMath::Exp(-1.6f * Dt); if (FMath::Abs(S->Flash) < 0.02f) S->Flash = 0.f;
						S->Shown += (T - S->Shown) * (1.f - FMath::Exp(-11.f * Dt)); if (FMath::Abs(S->Shown - T) < 0.05f) S->Shown = T;
						return FText::FromString(Fmt(S->Shown));
					}) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 9, 0, 0)[ SNew(SSkew)[ SNew(SBox).HeightOverride(8.f)
					[ SNew(SMeter).Value_Lambda([Val]() { return Val(false); }).Marker_Lambda([Val]() { return Val(true); }).Tint_Lambda([FlashColor]() { return FlashColor(Accent()); }) ] ] ] ];
	};
	auto DeltaOf = [Car](const FPart& P, int32 Kind) -> float
	{
		FDustlineSetup Cand = Car->Setup; P.Apply(Cand);
		const FGarageStats A = Car->StatsFor(Car->Setup), B = Car->StatsFor(Cand);
		return Kind == 0 ? B.PeakHP - A.PeakHP : (Kind == 1 ? B.VMaxKmh - A.VMaxKmh : B.Mass - A.Mass);
	};
	auto DeltaShown = [Car, DeltaOf](const FPart& P, int32 Kind) { return !P.Match(Car->Setup) && FMath::Abs(DeltaOf(P, Kind)) >= (Kind == 1 ? 1.f : 2.f); };
	auto DeltaChip = [DeltaOf, DeltaShown, St](const FPart& P, int32 Kind) -> TSharedRef<SWidget>
	{
		auto Good = [DeltaOf, P, Kind]() { const float D = DeltaOf(P, Kind); return Kind == 2 ? D < 0.f : D > 0.f; };
		return SNew(SBox).Padding(FMargin(0, 0, 8, 0)).Visibility_Lambda([=]() { return DeltaShown(P, Kind) ? EVisibility::Visible : EVisibility::Collapsed; })
			[ Chip(TAttribute<FText>::CreateLambda([=]()
				{
					const float D = DeltaOf(P, Kind);
					const bool bMph = St->Units == 1 && Kind == 1;
					return FText::FromString(FString::Printf(TEXT("%s%.0f %s"), D > 0.f ? TEXT("+") : TEXT("\u2212"), FMath::Abs(bMph ? D * 0.621371f : D), Kind == 0 ? TEXT("CV") : (Kind == 1 ? (bMph ? TEXT("mph") : TEXT("km/h")) : TEXT("kg"))));
				}),
				TFunction<FLinearColor()>([=]() { return Good() ? Green() : (Kind == 2 ? Orange() : Red()); }),
				TFunction<FLinearColor()>([=]() { FLinearColor C = Good() ? Green() : (Kind == 2 ? Orange() : Red()); C.A = 0.16f; return C; }), 16.f) ];
	};
	auto PartCard = [Car, DeltaChip, DeltaShown, Hover](const FPart& P) -> TSharedRef<SWidget>
	{
		TSharedPtr<SButton> Btn; TSharedPtr<float> Sel = MakeShared<float>(0.f); TSharedRef<bool> Hov = MakeShared<bool>(false);
		TSharedRef<SWidget> Chips = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6))
			.Visibility_Lambda([=]() { return (P.Match(Car->Setup) || DeltaShown(P, 0) || DeltaShown(P, 1) || DeltaShown(P, 2)) ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SWrapBox::Slot()[ SNew(SBox).Visibility_Lambda([=]() { return P.Match(Car->Setup) ? EVisibility::Visible : EVisibility::Collapsed; })
				[ Chip(FText::FromString(TEXT("PUESTO")), []() { return FLinearColor::Black; }, []() { return Accent(); }, 16.f) ] ]
			+ SWrapBox::Slot()[ DeltaChip(P, 0) ] + SWrapBox::Slot()[ DeltaChip(P, 1) ] + SWrapBox::Slot()[ DeltaChip(P, 2) ];
		SAssignNew(Btn, SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0))
			.OnHovered(FSimpleDelegate::CreateLambda([Hov, Hover, P]() { *Hov = true; *Hover = MakeShared<FPart>(P); DustlineUiSfx(EDustlineUi::Hover); }))
			.OnUnhovered(FSimpleDelegate::CreateLambda([Hov, Hover, P]() { *Hov = false; if (Hover->IsValid() && (*Hover)->Name == P.Name) Hover->Reset(); }))
			.OnClicked(FOnClicked::CreateLambda([Car, P]()
			{
				if (P.Match(Car->Setup)) return FReply::Handled();
				DustlineUiSfx(EDustlineUi::Click);
				P.Apply(Car->Setup);
				Car->MarkSetupDirty(); Car->SaveSetupToDisk(); return FReply::Handled();
			}))
			[ SNew(SBox).WidthOverride(322.f).MinDesiredHeight(128.f)
				[ SNew(SOverlay)
					+ SOverlay::Slot()
					[ SNew(SBorder).BorderImage_Lambda([Car, P, Hov]() { return (*Hov && !P.Match(Car->Setup)) ? Box(Col(255, 255, 255, 0.16f), 4.f, Accent2(), 2.f) : Box(Col(12, 13, 16, 0.84f), 4.f, Hair(), 1.f); }).Padding(FMargin(20, 16, 20, 16))
						[ SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[ SNew(SSkew)[ SNew(STextBlock).Font(Font(36.f, 1)).ColorAndOpacity(Label()).AutoWrapText(true).Text(FText::FromString(Up(P.Name))) ] ]
							+ SVerticalBox::Slot().FillHeight(1.f)[ SNew(SBox) ]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[ Chips ] ] ]
					+ SOverlay::Slot()
					[ SNew(SFader).Pop(true).PopFrom(1.f).Out(Sel).Target_Lambda([Car, P]() { return P.Match(Car->Setup) ? 1.f : 0.f; })
						[ SNew(SBorder).Visibility(EVisibility::HitTestInvisible).BorderImage_Lambda([Sel]() { const float A = FMath::RoundToFloat(FMath::Clamp(*Sel, 0.f, 1.f) * 10.f) / 10.f; return A <= 0.f ? Box(DUI::Clear(), 4.f) : Box(Col(255, 212, 0, 0.12f * A), 4.f, Col(255, 212, 0, A), 3.f); }) ] ] ] ];
		return SNew(SLift).Amount(0.035f)[ Btn.ToSharedRef() ];
	};

	// contenido de cada pestaña (Dir: sentido del cambio, para que el contenido entre desde el lado correcto)
	TSharedRef<TSharedPtr<SScrollBox>> Scroller = MakeShared<TSharedPtr<SScrollBox>>();
	auto BuildTab = [Car, PartCard, Scroller, Committed](int32 T, float Dir) -> TSharedRef<SWidget>
	{
		*Scroller = nullptr;
		TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		if (T == CatPaint)
		{
			TSharedRef<SHorizontalBox> Paints = SNew(SHorizontalBox);
			const FLinearColor Cols[] = { FLinearColor(0.50f, 0.52f, 0.55f), FLinearColor(0.02f, 0.02f, 0.025f), FLinearColor(0.85f, 0.85f, 0.82f), FLinearColor(0.70f, 0.03f, 0.02f), FLinearColor(0.95f, 0.62f, 0.02f),
				FLinearColor(0.03f, 0.17f, 0.07f), FLinearColor(0.02f, 0.10f, 0.45f), FLinearColor(0.95f, 0.20f, 0.01f) };
			static const TCHAR* PaintNames[] = { TEXT("Plata"), TEXT("Negro"), TEXT("Blanco"), TEXT("Rojo"), TEXT("Amarillo"), TEXT("Verde"), TEXT("Azul"), TEXT("Naranja") };
			// primero los colores de fábrica de este modelo (así siempre hay uno marcado), luego la paleta común sin repetir
			TArray<TPair<FLinearColor, FString>> Swatches;
			const FDustlineModel& Md = GetModel(Car->Setup.Model);
			for (int32 k = 0; k < 3; ++k)
			{
				const FLinearColor F = Md.Colors[k];
				bool bDup = false; for (const auto& Sw : Swatches) bDup |= FLinearColor::Dist(Sw.Key, F) < 0.02f;
				if (!bDup) Swatches.Add({ F, k == 0 ? FString(TEXT("De serie")) : FString::Printf(TEXT("De serie %d"), k + 1) });
			}
			for (int32 k = 0; k < 8; ++k)
			{
				bool bDup = false; for (const auto& Sw : Swatches) bDup |= FLinearColor::Dist(Sw.Key, Cols[k]) < 0.02f;
				if (!bDup) Swatches.Add({ Cols[k], PaintNames[k] });
			}
			TSharedRef<FString> Hovered = MakeShared<FString>();
			int32 SwI = 0;
			for (const auto& Sw : Swatches)
			{
				const FLinearColor C = Sw.Key; const FString PName = Sw.Value;
				FLinearColor Opaque = C; Opaque.A = 1.f; TSharedPtr<float> Ring = MakeShared<float>(0.f);
				Paints->AddSlot().AutoWidth().Padding(0, 0, 14, 0)
				[ SNew(SAppear).Rise(8.f).Delay(0.035f * SwI++)
					[ SNew(SLift).Amount(0.10f)
						[ SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0))
							.OnHovered(FSimpleDelegate::CreateLambda([Hovered, PName, Car, C]() { *Hovered = PName; DustlineUiSfx(EDustlineUi::Hover); Car->Setup.Paint = C; Car->MarkSetupDirty(); }))   // vista previa en el coche
							.OnUnhovered(FSimpleDelegate::CreateLambda([Hovered, PName, Car, Committed]() { if (*Hovered == PName) { Hovered->Reset(); Car->Setup.Paint = *Committed; Car->MarkSetupDirty(); } }))
							.OnClicked(FOnClicked::CreateLambda([Car, C, Committed]()
							{
								if (FLinearColor::Dist(*Committed, C) < 0.02f) return FReply::Handled();
								DustlineUiSfx(EDustlineUi::Click);
								*Committed = C; Car->Setup.Paint = C; Car->MarkSetupDirty(); Car->SaveSetupToDisk(); return FReply::Handled();
							}))
							[ SNew(SSkew)[ SNew(SBox).WidthOverride(58.f).HeightOverride(70.f)
								[ SNew(SOverlay)
									+ SOverlay::Slot().Padding(4)[ SNew(SBorder).BorderImage(Box(Opaque, 4.f, Col(255, 255, 255, 0.22f), 1.f)) ]
									+ SOverlay::Slot()[ SNew(SFader).Pop(true).PopFrom(0.85f).Out(Ring).Target_Lambda([Committed, C]() { return FLinearColor::Dist(*Committed, C) < 0.02f ? 1.f : 0.f; })
										[ SNew(SBorder).Visibility(EVisibility::HitTestInvisible).BorderImage_Lambda([Ring]() { const float A = FMath::RoundToFloat(FMath::Clamp(*Ring, 0.f, 1.f) * 10.f) / 10.f; return A <= 0.f ? Box(DUI::Clear(), 4.f) : Box(DUI::Clear(), 4.f, Col(255, 255, 255, A), 3.f); }) ] ] ] ] ] ] ] ];
			}
			V->AddSlot().AutoHeight().Padding(4, 8, 0, 0)[ Text(TEXT("COLOR DE LA CARROCERÍA"), 18.f, Label2(), 2, true) ];
			V->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[ Paints ];
			V->AddSlot().AutoHeight().Padding(4, 12, 0, 0)[ SNew(SSkew)[ SNew(STextBlock).Font(Font(40.f, 1)).ColorAndOpacity(Accent()).Text_Lambda([Hovered]() { return FText::FromString(Hovered->IsEmpty() ? FString(TEXT(" ")) : Up(*Hovered)); }) ] ];
			return V;
		}
		TArray<FPart> Parts = MakeParts(T, GetModel(Car->Setup.Model));
		{   // sin tarjeta «Original» repetida: si otra opción ya es la de serie, sobra
			const FDustlineSetup Stock = StockSetup(Car->Setup.Model);
			if (Parts.Num() > 1 && Parts[0].Name.StartsWith(TEXT("Original"))) for (int32 i = 1; i < Parts.Num(); ++i) if (Parts[i].Match(Stock)) { Parts.RemoveAt(0); break; }
		}
		if (Parts.Num() == 0) V->AddSlot().AutoHeight().Padding(4, 8, 0, 0)[ Text(TEXT("Este modelo ya sale de fábrica con snorkel y jaula: no admite más equipo."), 16.f, Label2(), 0, true) ];
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		int32 Idx = 0, InstalledIdx = 0; for (const FPart& P : Parts) { if (P.Match(Car->Setup)) InstalledIdx = Idx; Row->AddSlot().AutoWidth().Padding(0, 0, 14, 0)[ SNew(SAppear).Rise(0.f).SlideX(70.f * Dir + 30.f).Delay(0.04f * Idx)[ PartCard(P) ] ]; ++Idx; }
		TSharedPtr<SScrollBox> Sc;
		SAssignNew(Sc, SScrollBox).Orientation(Orient_Horizontal).ScrollBarVisibility(EVisibility::Collapsed) + SScrollBox::Slot()[ Row ];
		Sc->SetScrollOffset(FMath::Max(0.f, InstalledIdx * 336.f - 336.f));
		*Scroller = Sc;
		return Sc.ToSharedRef();
	};
	auto SetTab = [Car, Tab, Holder, BuildTab, Hover, Committed](int32 T)
	{
		if (*Tab == T) return;
		DustlineUiSfx(EDustlineUi::Tick);
		const float Dir = T > *Tab ? 1.f : -1.f;
		*Tab = T; Hover->Reset(); if (Car->Setup.Paint != *Committed) { Car->Setup.Paint = *Committed; Car->MarkSetupDirty(); }
		static const int32 Focus[] = { 1, 1, 2, 2, 3, 3, 5, 0, 4, 6, 7, 0, 0, 2 };
		Car->GarageFocus = Focus[T]; Car->SetXRay(T == 0 || T == 1 || T == 4);
		if (Holder->IsValid()) (*Holder)->SetContent(BuildTab(T, Dir));
	};
	GGarageSetTab = SetTab; GGarageTab = Tab; GGarageCommitted = Committed;
	SAssignNew(*Holder, SBox)[ BuildTab(2, 0.f) ];
	Car->GarageFocus = 0; Car->SetXRay(false);

	TArray<FString> GroupNames; for (const TCHAR* N : GGroupNames) GroupNames.Add(N);
	TSharedRef<SWidget> Tabs = Segmented(GroupNames, [Tab]() { return GroupOf(*Tab); }, [SetTab](int32 I) { SetTab(FirstOf(I)); }, 22.f);

	// categorías del grupo elegido; las que este coche no admite no aparecen
	TSharedRef<SHorizontalBox> Subs = SNew(SHorizontalBox);
	for (const int32 Cat : GOrder)
	{
		Subs->AddSlot().AutoWidth()
		[ SNew(SBox).Padding(FMargin(0, 0, 6, 0))
			.Visibility_Lambda([Car, Tab, Cat]()
			{
				const bool bOk = GroupOf(Cat) == GroupOf(*Tab) && !(Cat == 1 && Car->Setup.bElectric) && (Cat == CatPaint || MakeParts(Cat, GetModel(Car->Setup.Model)).Num() > 0);
				return bOk ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
			})
			[ SNew(SSkew)[ SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0))
				.OnClicked(FOnClicked::CreateLambda([SetTab, Cat]() { SetTab(Cat); return FReply::Handled(); }))
				[ SNew(SBorder).BorderImage_Lambda([Tab, Cat]() { return *Tab == Cat ? Box(Accent(), 3.f) : Box(Col(12, 13, 16, 0.80f), 3.f); }).Padding(FMargin(18, 7))
					[ SNew(STextBlock).Font(Font(22.f, 2)).ColorAndOpacity_Lambda([Tab, Cat]() { return *Tab == Cat ? FSlateColor(FLinearColor::Black) : FSlateColor(Label()); }).Text(FText::FromString(Up(GCatNames[Cat]))) ] ] ] ] ];
	}

	// cambiar de coche sin salir del taller
	auto StepModel = [Car, Tab, Holder, BuildTab, SetTab, Hover, Committed](int32 D)
	{
		const int32 N = NumModels(); Hover->Reset();
		Car->SelectModel((Car->Setup.Model + D + N) % N); Car->SaveSetupToDisk(); *Committed = Car->Setup.Paint;
		if (*Tab != CatPaint && MakeParts(*Tab, GetModel(Car->Setup.Model)).Num() == 0) SetTab(2);
		else if (Holder->IsValid()) (*Holder)->SetContent(BuildTab(*Tab, static_cast<float>(D)));
	};

	TSharedRef<SWidget> Header = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SSkew)[ Text(TEXT("TALLER"), 62.f, Label(), 1) ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(14, 6, 0, 0)
		[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("<"), [StepModel]() { StepModel(-1); }, EBtn::Round, 0.f, 24.f) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0)
			[ SNew(SBox).MinDesiredWidth(150.f).HAlign(HAlign_Center)[ SNew(STextBlock).Font(Font(24.f, 2)).ColorAndOpacity(Label()).Text_Lambda([Car]() { return FText::FromString(Up(ModelName(Car->Setup.Model))); }) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT(">"), [StepModel]() { StepModel(1); }, EBtn::Round, 0.f, 24.f) ] ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("Listo"), [Car]() { Car->CloseGarage(); }, EBtn::Primary, 0.f, 22.f) ];

	TSharedRef<SWidget> Stats = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)[ Tile(TEXT("Potencia"), [](const FGarageStats& G) { return G.PeakHP; }, [](float V) { return FString::Printf(TEXT("%.0f CV"), V); },
				[](const FGarageStats& G) { return G.PeakHP / 900.f; }, true) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6, 0, 0, 0)[ Tile(TEXT("Peso"), [](const FGarageStats& G) { return G.Mass; }, [](float V) { return FString::Printf(TEXT("%.0f kg"), V); },
				[](const FGarageStats& G) { return G.Mass / 3200.f; }, false) ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)[ Tile(TEXT("Velocidad máxima"), [St](const FGarageStats& G) { return St->Units == 1 ? G.VMaxKmh * 0.621371f : G.VMaxKmh; }, [St](float V) { return St->Units == 1 ? FString::Printf(TEXT("%.0f mph"), V) : FString::Printf(TEXT("%.0f km/h"), V); },
				[](const FGarageStats& G) { return G.VMaxKmh / 300.f; }, true) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6, 0, 0, 0)[ Tile(TEXT("Altura libre"), [](const FGarageStats& G) { return G.Clearance; }, [](float V) { return FString::Printf(TEXT("%.0f cm"), V); },
				[](const FGarageStats& G) { return G.Clearance / 70.f; }, true) ] ];

	TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)[ Button(TEXT("Pieza de serie"), [Car, Tab, Committed]()
			{
				const FDustlineSetup Stock = StockSetup(Car->Setup.Model);
				if (*Tab == CatPaint) { Car->Setup.Paint = Stock.Paint; *Committed = Stock.Paint; }
				else for (const FPart& P : MakeParts(*Tab, GetModel(Car->Setup.Model))) if (P.Match(Stock)) P.Apply(Car->Setup);   // cada grupo de piezas vuelve a su opción de serie
				Car->MarkSetupDirty(); Car->SaveSetupToDisk(); DustlineUiSfx(EDustlineUi::Repair);
			}, EBtn::Secondary, 0.f, 15.f) ]
		+ SHorizontalBox::Slot().FillWidth(1.f)[ Button(TEXT("Todo de serie"), [Car, Tab, Committed]() { const int32 m = Car->Setup.Model; Car->Setup = StockSetup(m); *Committed = Car->Setup.Paint; Car->MarkSetupDirty(); Car->SaveSetupToDisk(); }, EBtn::Secondary, 0.f, 15.f) ];

	auto Rise = [](TSharedRef<SWidget> W, float Delay) -> TSharedRef<SWidget> { return SNew(SAppear).Rise(14.f).Delay(Delay)[ W ]; };

	TSharedRef<SAppear> Root = SNew(SAppear).Rise(0.f).SlideX(90.f)
		[ SNew(SBox).WidthOverride(640.f)
			[ Glass(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[ Rise(Header, 0.10f) ]
				+ SVerticalBox::Slot().AutoHeight()[ Rise(Stats, 0.16f) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ Rise(Tabs, 0.22f) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 24)[ Footer ], 34.f, FMargin(28, 26, 28, 0)) ] ];
	GGarageRoot = Root;

	// atajos de cámara, abajo a la izquierda
	TSharedRef<SWidget> Hints = SNew(SAppear).Rise(10.f).Delay(0.6f)
		[ Glass(SNew(STextBlock).Font(Font(17.f, 2)).ColorAndOpacity(Label2()).Text(FText::FromString(TEXT("ARRASTRA PARA GIRAR"))), 26.f, FMargin(18, 12)) ];

	// carrusel de piezas (abajo, a la izquierda del panel): título de la categoría, flechas y tarjetas
	auto Scroll = [Scroller](float D) { if (TSharedPtr<SScrollBox> S = *Scroller) S->SetScrollOffset(FMath::Max(0.f, S->GetScrollOffset() + D)); DustlineUiSfx(EDustlineUi::Tick); };
	TSharedRef<SWidget> Carousel = SNew(SAppear).Rise(20.f).Delay(0.30f)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 10)
			[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Subs ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("<"), [Scroll]() { Scroll(-336.f); }, EBtn::Round, 0.f, 30.f) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[ Button(TEXT(">"), [Scroll]() { Scroll(336.f); }, EBtn::Round, 0.f, 30.f) ] ]
			+ SVerticalBox::Slot().AutoHeight()[ Holder->ToSharedRef() ] ];

	// en ventanas pequeñas todo el taller se reduce en proporción (diseñado para ~1700x950)
	auto FitScale = []() -> float
	{
		if (GEngine && GEngine->GameViewport && GEngine->GameViewport->GetGameViewportWidget().IsValid())
		{
			const FVector2D Z = GEngine->GameViewport->GetGameViewportWidget()->GetCachedGeometry().GetLocalSize();
			if (Z.X > 100.f && Z.Y > 100.f) return FMath::Clamp(FMath::Min(Z.X / 1700.f, Z.Y / 950.f), 0.62f, 1.f);
		}
		return 1.f;
	};
	return SNew(SDPIScaler).DPIScale_Lambda(FitScale)
	[ SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(0, 28, 28, 0))[ Root ]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(FMargin(36, 0, 700, 30))[ Carousel ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(36, 30, 0, 0))[ Hints ] ];
}

void ADustlineCar::OpenGarage(TFunction<void()> OnClose)
{
	DustlineUiSfx(EDustlineUi::Repair); Repair();   // en el taller se arregla la chapa y la dirección
	if (bGarage) return;
	bGarage = true; OnGarageClosed = OnClose;
	Vel = FVector::ZeroVector; AngVel = FVector::ZeroVector; bGarageCamInit = false; GarageFocus = 0;
	// en el taller el coche se muestra siempre nivelado (si se abrió volcado o en una ladera se veía de lado)
	if (FVector::DotProduct(GetActorUpVector(), FVector::UpVector) < 0.99f) SetActorLocationAndRotation(GetActorLocation() + FVector(0, 0, 40.f), FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) { PC->SetShowMouseCursor(true); FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); PC->SetInputMode(M); }
	if (GEngine && GEngine->GameViewport) { GarageWidget = BuildGarageWidget(); GEngine->GameViewport->AddViewportWidgetContent(GarageWidget.ToSharedRef(), 10); }
}

void ADustlineCar::CloseGarage()
{
	if (!bGarage) return;
	bGarage = false;
	if (GGarageCommitted.IsValid() && Setup.Paint != *GGarageCommitted) { Setup.Paint = *GGarageCommitted; MarkSetupDirty(); }   // si se cierra con el cursor sobre una muestra de color
	GGarageSetTab = nullptr; GGarageTab.Reset(); GGarageCommitted.Reset();
	if (GEngine && GEngine->GameViewport && GarageWidget.IsValid())
	{
		// el panel se retira con su animación y se quita de la pantalla cuando termina
		if (TSharedPtr<DUI::SAppear> R = GGarageRoot.Pin())
		{
			R->Dismiss();
			TSharedPtr<SWidget> W = GarageWidget;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([W](float) { if (GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(W.ToSharedRef()); return false; }), 0.34f);
		}
		else GEngine->GameViewport->RemoveViewportWidgetContent(GarageWidget.ToSharedRef());
	}
	GarageWidget.Reset();
	if (bSetupDirty) NoteSetupChange();
	if (bSetupDirty || bRebuildPending)
	{
		bSetupDirty = bRebuildPending = false;
		SwEngine = SwWheels = SwSusp = SwModel = FSwap{};
		PaintShown = Setup.Paint;
		AnimPaint = 1.f;
		Rebuild();
	}
	else
	{
		SwEngine = SwWheels = SwSusp = SwModel = FSwap{};
	}
	XLift = 0.f; GarageDofA = 0.f; SetGarageDof(0.f); UserYawT = UserPitchT = 0.f; UserZoomT = 1.f; LastGarageFocus = -1;
	SetXRay(false);
	SaveSetupToDisk();
	TFunction<void()> Cb = MoveTemp(OnGarageClosed); OnGarageClosed = nullptr;
	if (Cb) { Cb(); return; }
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) { PC->SetShowMouseCursor(false); PC->SetInputMode(FInputModeGameOnly()); }
	ResetUpright();
}

void ADustlineCar::ToggleGarage() { if (bGarage) CloseGarage(); else OpenGarage(); }

static constexpr float kOut = 0.30f, kIn = 0.70f;
static float EaseBack(float T)
{
	T = FMath::Clamp(T, 0.f, 1.f); const float C1 = 1.15f, C3 = C1 + 1.f, U = T - 1.f;
	return 1.f + C3 * U * U * U + C1 * U * U;
}
// desplazamiento de una pieza: 0 = montada, 1 = fuera. Shift retrasa la pieza (escalonado de ruedas).
static float SwapD(const ADustlineCar::FSwap& W, float Shift)
{
	if (W.S == ADustlineCar::ESwap::Idle) return 0.f;
	if (W.S == ADustlineCar::ESwap::Out) { const float t = FMath::Clamp((W.T - Shift) / kOut, 0.f, 1.f); return W.D0 + (1.f - W.D0) * t * t * t; }
	const float t = FMath::Clamp((W.T - Shift) / kIn, 0.f, 1.f); return W.D0 * (1.f - EaseBack(t));
}
bool ADustlineCar::NoteSetupChange()
{
	if (!bHaveLast) { LastSetup = Setup; PaintShown = Setup.Paint; bHaveLast = true; return false; }
	const FDustlineSetup& A = LastSetup; const FDustlineSetup& B = Setup;
	auto Ne = [](float a, float b) { return !FMath::IsNearlyEqual(a, b, 0.004f); };
	auto Start = [this](FSwap& W, float Stag) { if (W.S != ESwap::Out) { W.S = ESwap::Out; W.T = 0.f; W.D0 = W.D; } W.Stag = Stag; bRebuildPending = true; FovKick = -4.f; };
	if (A.Model != B.Model)
	{
		bLowRange = false;
		bDiffLock = Hd().bLockers;
		Start(SwModel, 0.f);
	}
	else
	{
		if (Ne(A.EngineCC, B.EngineCC) || Ne(A.Turbo, B.Turbo) || A.bElectric != B.bElectric) Start(SwEngine, 0.f);
		if (Ne(A.TireRadiusM, B.TireRadiusM) || Ne(A.TireWidthM, B.TireWidthM) || A.TireType != B.TireType || A.WheelStyle != B.WheelStyle) Start(SwWheels, 0.15f);
		if (Ne(A.Stiffness, B.Stiffness) || Ne(A.TravelM, B.TravelM) || A.Drive != B.Drive) Start(SwSusp, 0.f);
		if (Ne(A.Ballast, B.Ballast)) BounceT = 0.f;
		if (A.FrontBumper != B.FrontBumper) { if (bGarage) GarageFocus = 4; bRebuildPending = true; }
		if (A.RearBumper != B.RearBumper) { if (bGarage) GarageFocus = 5; bRebuildPending = true; }
		if (A.Hood != B.Hood) { if (bGarage) GarageFocus = 6; bRebuildPending = true; }
		if (A.Finish != B.Finish) bRebuildPending = true;
		if (DustlineRackKind(A) != DustlineRackKind(B)) { if (bGarage) GarageFocus = 7; bRebuildPending = true; }
		if (A.RoofLights != B.RoofLights) { if (bGarage) GarageFocus = 7; bRebuildPending = true; }
	}
	if (!A.Paint.Equals(B.Paint, 0.002f)) { PaintFrom = PaintShown; AnimPaint = 0.f; FovKick = -2.f; }
	LastSetup = B;
	return bRebuildPending;
}
void ADustlineCar::StepAnims(float Dt)
{
	FSwap* All[4] = { &SwEngine, &SwWheels, &SwSusp, &SwModel };
	bool bAllOutDone = true;
	for (FSwap* W : All)
	{
		if (W->S == ESwap::Idle) continue;
		W->T += Dt;
		if (W->S == ESwap::Out) { W->D = SwapD(*W, 0.f); if (W->T < kOut + W->Stag) bAllOutDone = false; }
		else if (W->T >= kIn + W->Stag) { W->S = ESwap::Idle; W->D = 0.f; W->D0 = 0.f; }
	}
	if (bRebuildPending && bAllOutDone)
	{
		Rebuild(); bRebuildPending = false;
		for (FSwap* W : All) if (W->S == ESwap::Out) { W->S = ESwap::In; W->T = 0.f; W->D0 = 1.f; W->D = 1.f; }
		if (SwWheels.S == ESwap::In || SwSusp.S == ESwap::In || SwModel.S == ESwap::In) BounceT = -0.40f;
	}
	AnimPaint = FMath::Min(1.f, AnimPaint + Dt / 0.45f); BounceT += Dt;
	{
		const float Tg = bXRay ? 1.f : 0.f; XLift += (Tg - XLift) * (1.f - FMath::Exp(-7.f * Dt)); if (FMath::Abs(Tg - XLift) < 0.003f) XLift = Tg;
	}
}
void ADustlineCar::ApplyAnims()
{
	if (!Visual || !Engine || !Suspension) return;
	const float Bounce = (BounceT >= 0.f && BounceT < 1.4f) ? -6.f * FMath::Exp(-5.f * BounceT) * FMath::Cos(15.f * BounceT) : 0.f;
	Visual->SetRelativeLocation(FVector(-ComX * 100.f, 0.f, -ZCom + SwapD(SwModel, 0.f) * 170.f + Bounce));
	Engine->SetRelativeLocation(FVector(0.f, 0.f, SwapD(SwEngine, 0.f) * 120.f));
	Suspension->SetRelativeLocation(FVector(0.f, 0.f, -SwapD(SwSusp, 0.f) * 75.f));
	const float Reach = Setup.TireWidthM * 50.f + 140.f;
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		UProceduralMeshComponent* W = Wheels[i]; if (!W) continue;
		const float D = SwapD(SwWheels, i * SwWheels.Stag / 3.f);
		if (D == 0.f) continue;
		FVector L = W->GetRelativeLocation(); const float Side = L.Y >= 0.f ? 1.f : -1.f;
		L.Y += Side * Reach * D; L.Z += 18.f * FMath::Sin(PI * FMath::Clamp(D, 0.f, 1.f));
		W->SetRelativeLocationAndRotation(L, W->GetRelativeRotation().Quaternion() * FQuat(FVector(0, 1, 0), D * 4.5f * -Side));
	}
	// rayos X: la carrocería se eleva y se oculta (sin transparencia punteada)
	{
		const float Lift = FMath::SmoothStep(0.f, 1.f, XLift) * 280.f; const bool bVis = XLift < 0.96f;
		if (bXRay || XLift > 0.f) for (const TPair<int32, UMaterialInterface*>& KV : Mats) if (UMaterialInstanceDynamic* MI = Cast<UMaterialInstanceDynamic>(KV.Value)) MI->SetScalarParameterValue(TEXT("Fade"), 1.f);
		if (Body) { Body->SetRelativeLocation(FVector(0.f, 0.f, Lift)); Body->SetVisibility(bVis); }
		if (KBody) { KBody->SetRelativeLocation(FVector(0.f, 0.f, KBodyZ + Lift)); KBody->SetVisibility(bVis); }
	}
	if (AnimPaint < 1.f || PaintShown != Setup.Paint)
	{
		const float U = FMath::SmoothStep(0.f, 1.f, AnimPaint);
		PaintShown = AnimPaint >= 1.f ? Setup.Paint : FMath::Lerp(PaintFrom, Setup.Paint, U);
		if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(KBody->GetMaterial(0))) M->SetVectorParameterValue(TEXT("Paint"), Setup.Finish == 3 ? FMath::Lerp(PaintShown, FLinearColor(0.20f, 0.14f, 0.08f), 0.8f) : PaintShown);
	}
}

void ADustlineCar::EnterShowcase()
{
	bShowcase = true; bGarageCamInit = false; GarageFocus = 0; Vel = FVector::ZeroVector; AngVel = FVector::ZeroVector; SetXRay(false);
}
void ADustlineCar::ExitShowcase()
{
	bShowcase = false; Accum = 0.f; GarageDofA = 0.f; SetGarageDof(0.f);
	const FVector F = GetActorForwardVector(); CamYaw = FMath::Atan2(F.Y, F.X);
	ResetUpright();
}

void ADustlineCar::EndPlay(const EEndPlayReason::Type Reason)
{
	WriteAudioDump();
	if (Menu.IsValid()) { Menu->Shutdown(); Menu.Reset(); }
	if (GEngine && GEngine->GameViewport && GarageWidget.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(GarageWidget.ToSharedRef());
	GarageWidget.Reset();
	if (PadNav.IsValid()) { PadNav->Clear(); PadNav.Reset(); }
	Super::EndPlay(Reason);
}

void ADustlineCar::BodyTest()
{
	// -nomenu -bodytest: cada modelo de serie desde 4 ángulos (3/4 delantero, lateral, frontal, 3/4 trasero)
	static int32 Phase = -1; const float T = Clock - 5.f; if (T < 0.f) return;
	int32 BM = -1; FParse::Value(FCommandLine::Get(), TEXT("bodymodel="), BM);
	const float Per = 14.f; const int32 Mi = BM >= 0 ? BM : (int32)(T / Per); const float Lt = FMath::Fmod(T, Per);
	if (Mi >= NumModels() || (BM >= 0 && T >= Per)) { WriteAudioDump(); FPlatformMisc::RequestExit(false); return; }
	static const bool bOrtho = FParse::Param(FCommandLine::Get(), TEXT("bodyortho"));
	static const float AngP[] = { 0.62f, 1.5708f, 0.f, 2.5f }, AngO[] = { 0.62f, 1.5708f, 0.f, 3.75f };
	static const TCHAR* TagP[] = { TEXT("f34"), TEXT("side"), TEXT("front"), TEXT("r34") };
	static const TCHAR* TagO[] = { TEXT("o34"), TEXT("oside"), TEXT("ofront"), TEXT("orear") };
	const float* Ang = bOrtho ? AngO : AngP; const TCHAR* const* Tag = bOrtho ? TagO : TagP;
	const int32 Step = (int32)(Lt / 3.5f); const float St = FMath::Fmod(Lt, 3.5f);
	if (Phase != Mi * 10 + Step)
	{
		Phase = Mi * 10 + Step;
		if (Step == 0) { SelectModel(Mi); Setup = StockSetup(Mi); { int32 V = 0; if (FParse::Value(FCommandLine::Get(), TEXT("dfin="), V)) Setup.Finish = V; if (FParse::Value(FCommandLine::Get(), TEXT("dwheel="), V)) Setup.WheelStyle = V; if (FParse::Value(FCommandLine::Get(), TEXT("drack="), V)) Setup.Rack = V; } if (FParse::Param(FCommandLine::Get(), TEXT("dequip"))) Setup.bSnorkel = Setup.bRack = true; { FString Acc; if (FParse::Value(FCommandLine::Get(), TEXT("dacc="), Acc, false)) { TArray<FString> P; Acc.ParseIntoArray(P, TEXT(",")); if (P.Num() > 0) Setup.FrontBumper = FCString::Atoi(*P[0]); if (P.Num() > 1) Setup.RearBumper = FCString::Atoi(*P[1]); if (P.Num() > 2) Setup.Hood = FCString::Atoi(*P[2]); if (P.Num() > 3) Setup.RoofLights = FCString::Atoi(*P[3]); } } bSetupDirty = true; if (!bShowcase) EnterShowcase(); OrbitSpeed = 0.f; }
		GarageOrbit = Ang[Step];
	}
	{ static int32 Smashed = -1; if (Step == 0 && St > 1.8f && Smashed != Mi && FParse::Param(FCommandLine::Get(), TEXT("bodysmash"))) { Smashed = Mi; SmashTest(); } }
	if (St > 2.7f && St < 2.8f) { static int32 Last = -1; if (Last != Phase) { Last = Phase; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("/Volumes/SSD/UE-Cache/bd_%d_%s.png"), Mi, Tag[Step]), false, false); } }
}

void ADustlineCar::CfgTest()
{
	// -nomenu -cfgtest -cfgmodel=N [-cfggroup=wheels,susp,...]: recorre las configuraciones del taller de un modelo y fotografia cada una
	struct FView { int32 Focus; float Orbit; bool bX; const TCHAR* Tag; };
	static const FView V0 = { 0, 0.62f, false, TEXT("f34") }, V1 = { 0, 1.5708f, false, TEXT("side") }, V2 = { 0, 2.5f, false, TEXT("r34") },
		V3 = { 2, 0.f, false, TEXT("whl") }, V4 = { 1, 0.f, true, TEXT("eng") }, V5 = { 0, 0.62f, true, TEXT("xf34") }, V6 = { 3, 0.f, true, TEXT("xlow") }, V7 = { 0, 3.75f, false, TEXT("r34b") };
	struct FCfg { FString Tag; FDustlineSetup S; TArray<FView> Views; };
	static TArray<FCfg> List; static bool bInit = false;
	int32 Mi = 0; FParse::Value(FCommandLine::Get(), TEXT("cfgmodel="), Mi); Mi = FMath::Clamp(Mi, 0, NumModels() - 1);
	if (!bInit)
	{
		bInit = true;
		FString Gr; FParse::Value(FCommandLine::Get(), TEXT("cfggroup="), Gr);
		auto On = [&](const TCHAR* G) { return Gr.IsEmpty() || Gr.Contains(G); };
		const FDustlineModel& M = GetModel(Mi); const FDustlineSetup Base = StockSetup(Mi);
		auto Add = [&](const FString& Tag, const FDustlineSetup& S, std::initializer_list<FView> Vs) { FCfg C; C.Tag = Tag; C.S = S; C.Views = TArray<FView>(Vs); List.Add(C); };
		struct Wh { const TCHAR* N; float R, W; };
		static const Wh Whs[] = { { TEXT("orig"), 0, 0 }, { TEXT("urb15"), 0.33f, 0.22f }, { TEXT("std17"), 0.40f, 0.28f }, { TEXT("to33"), 0.42f, 0.29f }, { TEXT("gr35"), 0.445f, 0.31f }, { TEXT("mon40"), 0.51f, 0.35f }, { TEXT("gig44"), 0.56f, 0.38f } };
		struct Su { const TCHAR* N; float St, Tr; };
		static const Su Sus[] = { { TEXT("orig"), 0, 0 }, { TEXT("depbaja"), 1.9f, 0.30f }, { TEXT("confort"), 0.55f, 0.55f }, { TEXT("todot"), 0.95f, 0.70f }, { TEXT("comp"), 1.5f, 0.80f }, { TEXT("crawler"), 0.8f, 0.95f } };
		auto W = [&](FDustlineSetup S, int32 i) { if (i) { S.TireRadiusM = Whs[i].R; S.TireWidthM = Whs[i].W; } return S; };
		auto SuspS = [&](FDustlineSetup S, int32 i) { if (i) { S.Stiffness = Sus[i].St; S.TravelM = Sus[i].Tr; } return S; };
		if (On(TEXT("wheels"))) for (int32 i = 0; i < 7; ++i) Add(FString::Printf(TEXT("wheels_%s"), Whs[i].N), W(Base, i), { V0, V1, V3 });
		if (On(TEXT("susp"))) for (int32 i = 0; i < 6; ++i) Add(FString::Printf(TEXT("susp_%s"), Sus[i].N), SuspS(Base, i), { V0, V1, V3 });
		if (On(TEXT("cross"))) for (int32 w : { 1, 6 }) for (int32 s : { 1, 5 }) Add(FString::Printf(TEXT("cross_%s_%s"), Whs[w].N, Sus[s].N), SuspS(W(Base, w), s), { V0, V1, V3 });
		if (On(TEXT("tires"))) for (int32 g = 0; g < 2; ++g) for (int32 t = 0; t < 5; ++t) { FDustlineSetup S = W(Base, g ? 6 : 0); S.TireType = t; Add(FString::Printf(TEXT("tires_%s_t%d"), g ? TEXT("gig44") : TEXT("orig"), t), S, { V0, V3 }); }
		if (On(TEXT("drive"))) for (int32 d = 0; d < 3; ++d) { FDustlineSetup S = Base; S.Drive = d; Add(FString::Printf(TEXT("drive_%d"), d), S, { V5, V6 }); }
		if (On(TEXT("engine")))
		{
			static const float CC[] = { 0.f, 1600.f, 2400.f, 3200.f, 4000.f }; static const float TB[] = { -1.f, 0.f, 0.6f, 1.2f, 1.8f, 2.4f, 3.0f };
			for (int32 c = 0; c < 6; ++c) for (int32 t = 0; t < 7; ++t)
			{
				if (c == 5 && t > 0) continue;
				FDustlineSetup S = Base;
				if (c == 5) { S.bElectric = true; S.EngineCC = 130.f * 1.341f / 0.065f; S.Turbo = 0.f; }
				else { if (c > 0) { S.EngineCC = CC[c]; S.bElectric = false; } if (TB[t] >= 0.f && !S.bElectric) S.Turbo = TB[t]; }
				Add(FString::Printf(TEXT("engine_c%d_t%d"), c, t), S, { V4 });
			}
			for (float Tb : { 0.f, 1.2f, 2.4f, 3.f }) { FDustlineSetup S = Base; S.bElectric = false; S.EngineCC = 4000.f; S.Turbo = Tb; Add(FString::Printf(TEXT("engine_vis_t%.0f"), Tb * 10.f), S, { V0 }); }
			{ FDustlineSetup S = Base; S.bElectric = false; S.EngineCC = 4000.f; S.Turbo = 3.f; Add(TEXT("engine_max_xray"), S, { V5, V7 }); }
		}
		if (On(TEXT("equip")) && M.Style != 6 + 100)
		{
			for (int32 sn = 0; sn < 2; ++sn) for (int32 rk = 0; rk < 2; ++rk)
			{
				if (M.Style == 7 && (sn || rk)) continue;
				FDustlineSetup S = Base; S.bSnorkel = sn; S.bRack = rk; Add(FString::Printf(TEXT("equip_sn%d_rk%d"), sn, rk), S, { V0, V1, V2 });
			}
			{ FDustlineSetup S = W(Base, M.Style == 7 ? 4 : 6); S.bSnorkel = S.bRack = true; S.Turbo = 3.f; S.EngineCC = 4000.f; Add(TEXT("equip_full_gig44"), SuspS(S, 5), { V0, V2, V3 }); if (M.Style == 7) { FDustlineSetup E = Base; E.bElectric = false; E.EngineCC = 4000.f; E.Turbo = 3.f; Add(TEXT("equip_golf_v8"), E, { V0, V1, V2 }); } }
		}
		if (On(TEXT("paint")))
		{
			TArray<FLinearColor> Cols; for (int32 k = 0; k < 3; ++k) Cols.Add(M.Colors[k]);
			const FLinearColor Pal[] = { FLinearColor(0.50f, 0.52f, 0.55f), FLinearColor(0.02f, 0.02f, 0.025f), FLinearColor(0.85f, 0.85f, 0.82f), FLinearColor(0.70f, 0.03f, 0.02f), FLinearColor(0.95f, 0.62f, 0.02f), FLinearColor(0.03f, 0.17f, 0.07f), FLinearColor(0.02f, 0.10f, 0.45f), FLinearColor(0.95f, 0.20f, 0.01f) };
			for (const FLinearColor& C : Pal) Cols.Add(C);
			for (int32 k = 0; k < Cols.Num(); ++k) { FDustlineSetup S = Base; S.Paint = Cols[k]; Add(FString::Printf(TEXT("paint_%02d"), k), S, { V0 }); }
		}
		UE_LOG(LogTemp, Display, TEXT("CFGTEST modelo=%d configuraciones=%d"), Mi, List.Num());
	}
	static int32 Phase = -1; const float T = Clock - 6.f; if (T < 0.f) return;
	const float Step = 2.0f; const int32 N = (int32)(T / Step); const float St = FMath::Fmod(T, Step);
	int32 Ci = 0, Vi = 0, Acc = 0, Idx = N; bool bFound = false;
	for (; Ci < List.Num(); ++Ci) { if (Idx < List[Ci].Views.Num()) { Vi = Idx; bFound = true; break; } Idx -= List[Ci].Views.Num(); }
	if (!bFound) { UE_LOG(LogTemp, Display, TEXT("CFGTEST fin")); FPlatformMisc::RequestExit(false); return; }
	(void)Acc;
	if (Phase != N)
	{
		Phase = N;
		if (Vi == 0 || N == 0) { Setup = List[Ci].S; Setup.Model = Mi; bSetupDirty = true; }
		if (N == 0) { SelectModel(Mi); Setup = List[Ci].S; Setup.Model = Mi; bSetupDirty = true; if (!bShowcase) EnterShowcase(); OrbitSpeed = 0.f; }
		const FView& V = List[Ci].Views[Vi];
		GarageFocus = V.Focus; GarageOrbit = V.Orbit; SetXRay(V.bX); bGarageCamInit = false;
	}
	if (St > 1.45f && St < 1.55f) { static int32 Last = -1; if (Last != N) { Last = N; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("/Volumes/SSD/UE-Cache/cfg/m%d_%s_%s.png"), Mi, *List[Ci].Tag, List[Ci].Views[Vi].Tag), false, false); } }
}

void ADustlineCar::EngineTest()
{
	// -nomenu -enginetest: cada motor (sin turbo) y cada turbo (con V8) en el taller con rayos X
	static int32 Phase = -1; const float T = Clock - 5.f; if (T < 0.f) return;
	const int32 N = (int32)(T / 4.f);
	if (N != Phase)
	{
		Phase = N;
		static const float CC[] = { 1600.f, 2400.f, 3200.f, 4000.f, 5700.f, 7000.f, 9000.f };
		static const float TB[] = { 0.f, 0.6f, 1.2f, 1.8f, 2.4f, 3.0f };
		if (N == 0) { SelectModel(2); OpenGarage(); GarageFocus = 1; SetXRay(true); }
		if (N < 7) { Setup.EngineCC = CC[N]; Setup.Turbo = 0.f; bSetupDirty = true; }
		else if (N < 13) { Setup.EngineCC = 4000.f; Setup.Turbo = TB[N - 7]; bSetupDirty = true; }
		else FPlatformMisc::RequestExit(false);
	}
	if (Phase >= 0 && Phase < 13 && FMath::Fmod(T, 4.f) > 3.2f && FMath::Fmod(T, 4.f) < 3.3f)
	{ static int32 Last = -1; if (Last != Phase) { Last = Phase; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("/Volumes/SSD/UE-Cache/en_%02d.png"), Phase), false, false); } }
}

void ADustlineCar::WheelTest()
{
	// -nomenu -wheeltest: cada modelo con ruedas de 44" (vista trasera y vista orbital)
	static int32 Phase = 0; const float T = Clock - 5.f; if (T < 0.f) return;
	const int32 Mi = (int32)(T / 9.f), Ph = (int32)(FMath::Fmod(T, 9.f) * 10.f);
	if (Mi >= NumModels()) { FPlatformMisc::RequestExit(false); return; }
	auto Shot = [&](const TCHAR* Tag) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("/Volumes/SSD/UE-Cache/wt_%d_%s.png"), Mi, Tag), false, false); };
	if (Phase != Mi * 100 + Ph / 10) { Phase = Mi * 100 + Ph / 10;
		const int32 S = Ph / 10;
		if (S == 0) { ExitShowcase(); SelectModel(Mi); Setup.TireRadiusM = 0.56f; Setup.TireWidthM = 0.38f; bSetupDirty = true; }
		else if (S == 4) Shot(TEXT("rear"));
		else if (S == 5) EnterShowcase();
		else if (S == 8) Shot(TEXT("orbit"));
	}
}

void ADustlineCar::UiDemo()
{
	static int32 Step = 0;
	auto Shot = [&](int32 n) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("/Volumes/SSD/UE-Cache/ui_%d.png"), n), true, false); };
	if (!Menu.IsValid()) return;
	const float T = Clock;
	if (Step == 0 && T > 6.f) { Shot(1); Step = 1; }
	else if (Step == 1 && T > 8.f) { Menu->ShowSettings(); Menu->SetPage(0); Step = 2; }
	else if (Step == 2 && T > 11.f) { Shot(2); Step = 3; }
	else if (Step == 3 && T > 12.f) { Menu->SetPage(1); Step = 4; }
	else if (Step == 4 && T > 14.f) { Shot(3); Step = 5; }
	else if (Step == 5 && T > 15.f) { Menu->SetPage(2); Step = 6; }
	else if (Step == 6 && T > 17.f) { Shot(4); Step = 7; }
	else if (Step == 7 && T > 18.f) { Menu->SetPage(3); Step = 8; }
	else if (Step == 8 && T > 20.f) { Shot(5); Step = 9; }
	else if (Step == 9 && T > 21.f) { Menu->ShowPause(); Step = 10; }
	else if (Step == 10 && T > 23.f) { Shot(6); Step = 11; }
	else if (Step == 11 && T > 24.f) { Menu->StartDriving(); Step = 12; }
	else if (Step == 12 && T > 26.f) { Shot(7); Step = 13; }
	else if (Step == 13 && T > 27.f) { OpenGarage(); Step = 14; }
	else if (Step == 14 && T > 30.f) { Shot(8); Step = 15; }
	else if (Step == 15 && T > 31.f) { Setup.EngineCC = 7000.f; Setup.Turbo = 2.4f; bSetupDirty = true; Step = 16; }
	else if (Step == 16 && T > 31.2f) { Shot(9); Step = 17; }
	else if (Step == 17 && T > 31.7f) { Shot(10); Step = 18; }
	else if (Step == 18 && T > 33.5f) { Setup.TireRadiusM = 0.68f; Setup.TireWidthM = 0.47f; GarageFocus = 2; bSetupDirty = true; Step = 19; }
	else if (Step == 19 && T > 34.25f) { Shot(11); Step = 21; }
	else if (Step == 21 && T > 34.7f) { Shot(12); Step = 20; }
	else if (Step == 20 && T > 35.5f) { GarageFocus = 0; SetXRay(false); Step = 22; }
	else if (Step == 22 && T > 40.f) { Shot(13); Step = 23; }
	else if (Step == 23 && T > 42.f) { FPlatformMisc::RequestExit(false); }
}

void ADustlineCar::SetGarageDof(float A)
{
	// luz de estudio: en el taller las luces de relleno del coche suben mucho (los neumáticos a la sombra salían negros)
	if (!FMath::IsNearlyEqual(A, FillShown, 0.004f))
	{
		FillShown = A;
		static const float Boost = [] { float b = 45.f; FParse::Value(FCommandLine::Get(), TEXT("gfill="), b); return b; }();
		TInlineComponentArray<UDirectionalLightComponent*> Ls; GetComponents(Ls);
		for (UDirectionalLightComponent* L : Ls)
		{
			if (!L->LightingChannels.bChannel1 || L->LightingChannels.bChannel0) continue;
			const FString N = L->GetName(); const float Base = (N.EndsWith(TEXT("L")) || N.EndsWith(TEXT("R"))) ? 0.08f : 0.05f;
			L->SetIntensity(Base * FMath::Lerp(DriveFill, Boost, FMath::Clamp(A, 0.f, 1.f)));
		}
	}
	FPostProcessSettings& P = Cam->PostProcessSettings;
	const bool bOn = A > 0.002f;
	P.bOverride_DepthOfFieldFstop = P.bOverride_DepthOfFieldFocalDistance = P.bOverride_DepthOfFieldSensorWidth = P.bOverride_DepthOfFieldMinFstop = P.bOverride_VignetteIntensity = bOn;
	if (!bOn) return;
	static const float Fst = [] { float f = 0.9f; FParse::Value(FCommandLine::Get(), TEXT("gdof="), f); return f; }();
	P.DepthOfFieldMinFstop = 0.1f; P.DepthOfFieldSensorWidth = 24.576f;
	P.DepthOfFieldFstop = FMath::Lerp(48.f, Fst, A);
	P.DepthOfFieldFocalDistance = FMath::Max(50.f, FVector::Dist(GarageCamPos, GarageCamTgt));
	P.VignetteIntensity = FMath::Lerp(0.f, 0.55f, A);
}

void ADustlineCar::UpdateGarageCamera(float Dt)
{
	if (Body && Body->GetProcMeshSection(SGlass) && !Body->IsMeshSectionVisible(SGlass))
		Body->SetMeshSectionVisible(SGlass, true);
	// entrada del jugador (solo en el taller; en el escaparate del menú gira sola)
	if (bGarage)
	{
		if (GarageFocus != LastGarageFocus) { LastGarageFocus = GarageFocus; UserYawT = UserPitchT = 0.f; UserZoomT = 1.f; }
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			float Mx = 0.f, My = 0.f; const bool bHave = PC->GetMousePosition(Mx, My);
			const bool bDrag = bHave && PC->IsInputKeyDown(EKeys::LeftMouseButton);
			if (bDrag && bLastDrag) { UserYawT -= (Mx - (float)LastMouse.X) * 0.32f; UserPitchT = FMath::Clamp(UserPitchT + (My - (float)LastMouse.Y) * 0.22f, -12.f, 38.f); GarageIdle = 0.f; }
			bLastDrag = bDrag; LastMouse = FVector2D(Mx, My);
			const float Kx = (PC->IsInputKeyDown(EKeys::Right) || PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Left) || PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
			const float Ky = (PC->IsInputKeyDown(EKeys::Down) || PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Up) || PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f);
			// stick derecho del mando: girar y acercar
			const float Rx = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX), Ry = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
			if (FMath::Abs(Rx) > 0.2f) { UserYawT -= Rx * 110.f * Dt; GarageIdle = 0.f; }
			if (FMath::Abs(Ry) > 0.2f) { UserZoomT = FMath::Clamp(UserZoomT - Ry * 0.9f * Dt, 0.4f, 1.7f); GarageIdle = 0.f; }
			if (Kx != 0.f) { UserYawT -= Kx * 110.f * Dt; GarageIdle = 0.f; }
			if (Ky != 0.f) { UserZoomT = FMath::Clamp(UserZoomT + Ky * 0.9f * Dt, 0.4f, 1.7f); GarageIdle = 0.f; }
		}
	}
	GarageIdle += Dt;
	const float Sm = 1.f - FMath::Exp(-7.f * Dt);
	UserYaw += (UserYawT - UserYaw) * Sm; UserPitch += (UserPitchT - UserPitch) * Sm; UserZoom += (UserZoomT - UserZoom) * Sm;
	FovKick *= FMath::Exp(-3.2f * Dt); if (FMath::Abs(FovKick) < 0.02f) FovKick = 0.f;
	Cam->SetFieldOfView(FDustlineSettings::Get().Fov + FovKick);
	const FDustlineModel& M = GetModel(Setup.Model);
	const FTransform T = GetActorTransform(); const FVector Off(0, 0, ZCom);
	auto W = [&](const FVector& Local) { return T.TransformPosition(Local - Off); };
	FVector Tgt, Pos;
	const float gc = GroundClearance();
	switch (GarageFocus)
	{
	case 1: Tgt = W(FVector(FrontX() - 45.f, 0, gc + 45.f)); Pos = W(FVector(FrontX() + 230.f, -270.f, gc + 290.f)); break;
	case 2: { const FVector WP = WheelPos(0); Tgt = W(WP + FVector(0.f, 0.f, 15.f)); Pos = W(WP + FVector(200.f, -330.f - Setup.TireRadiusM * 90.f, 140.f + Setup.TireRadiusM * 60.f)); break; }
	case 3: { const FVector WP = WheelPos(0); Tgt = W(FVector(WP.X - 40.f, WP.Y * 0.6f, gc * 0.9f)); Pos = W(FVector(WP.X + 170.f, -430.f, gc + 130.f)); break; }
	case 4: { const float Bf = BodyFront(); Tgt = W(FVector(Bf - 5.f, 0, gc + 35.f)); Pos = W(FVector(Bf + 190.f, -140.f, gc + 80.f)); break; }
	case 5: { const float Br = BodyFront() - M.L; Tgt = W(FVector(Br + 5.f, 0, gc + 35.f)); Pos = W(FVector(Br - 190.f, 140.f, gc + 80.f)); break; }
	case 6: { const float Bf = BodyFront(); Tgt = W(FVector(Bf - 60.f, 0, gc + BodyH() * 0.6f)); Pos = W(FVector(Bf + 170.f, -190.f, gc + BodyH() + 110.f)); break; }
	case 7: { const float Bf = BodyFront(); Tgt = W(FVector(Bf - M.L * 0.45f, 0, gc + BodyH() * 0.95f)); Pos = W(FVector(Bf + 250.f, -230.f, gc + BodyH() + 60.f)); break; }
	default:
	{
		// la órbita automática se detiene mientras el jugador toca la cámara y vuelve a arrancar suave tras unos segundos
		GarageOrbit += Dt * 0.25f * OrbitSpeed * FMath::SmoothStep(2.5f, 4.5f, GarageIdle);
		static const float Zoom = [] { float z = 1.f; FParse::Value(FCommandLine::Get(), TEXT("camzoom="), z); return FMath::Clamp(z, 0.3f, 2.f); }();
		static const bool bOrtho = FParse::Param(FCommandLine::Get(), TEXT("bodyortho"));
		if (bOrtho)
		{
			// casi ortográfica: cámara lejana a media altura y campo de visión estrecho, escala fija 560 cm de ancho de imagen
			const float d = 2400.f;
			Tgt = W(FVector(0, 0, 100.f)); Pos = W(FVector(FMath::Cos(GarageOrbit) * d, FMath::Sin(GarageOrbit) * d, 100.f));
			Cam->SetFieldOfView(2.f * FMath::RadiansToDegrees(FMath::Atan(280.f / d)));
			GarageCamPos = Pos; GarageCamTgt = Tgt; bGarageCamInit = true;
			break;
		}
		const float d = (M.L * 1.05f + 360.f) * Zoom * 0.82f;
		// la órbita gira alrededor de la vertical del mundo (en una ladera el coche está inclinado y la cámara se iba al suelo)
		const FTransform Tw(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetActorLocation());
		Tgt = Tw.TransformPosition(FVector(0, 0, M.H * 0.45f - ZCom));
		Pos = Tw.TransformPosition(FVector(FMath::Cos(GarageOrbit) * d, FMath::Sin(GarageOrbit) * d, M.H * 0.55f + 120.f * Zoom - ZCom));
		if (bShowcase)
		{
			// la columna de botones del menú tapaba el coche: se desplaza la vista para que quede en el tercio derecho de la pantalla
			const FVector Right = FVector::CrossProduct(FVector::UpVector, (Tgt - Pos).GetSafeNormal()).GetSafeNormal();
			const float Shift = 0.30f * d * FMath::Tan(FMath::DegreesToRadians(FDustlineSettings::Get().Fov * 0.5f));
			Pos -= Right * Shift; Tgt -= Right * Shift;
		}
		break;
	}
	}
	// giro y zoom del jugador alrededor del punto que mira la pestaña actual
	if (!FMath::IsNearlyZero(UserYaw, 0.01f) || !FMath::IsNearlyZero(UserPitch, 0.01f) || !FMath::IsNearlyEqual(UserZoom, 1.f, 0.001f))
	{
		FVector Rel = Pos - Tgt;
		Rel = FRotator(0.f, UserYaw, 0.f).RotateVector(Rel);
		const FVector Axis = FVector::CrossProduct(Rel, FVector::UpVector).GetSafeNormal();
		if (!Axis.IsNearlyZero()) Rel = FQuat(Axis, FMath::DegreesToRadians(-UserPitch)).RotateVector(Rel);
		Pos = Tgt + Rel * UserZoom;
	}
	// el panel (derecha) y las tarjetas (abajo) tapan parte de la pantalla: se desplaza la vista para que el coche quede centrado en el hueco libre
	if (bGarage && GEngine && GEngine->GameViewport && GEngine->GameViewport->GetGameViewportWidget().IsValid())
	{
		const FVector2D Z = GEngine->GameViewport->GetGameViewportWidget()->GetCachedGeometry().GetLocalSize();
		if (Z.X > 100.f && Z.Y > 100.f)
		{
			const float Sc = FMath::Clamp(FMath::Min(Z.X / 1700.f, Z.Y / 950.f), 0.62f, 1.f);
			const float Cx = (Z.X - 690.f * Sc) * 0.5f, Cy = (90.f * Sc + Z.Y - 300.f * Sc) * 0.5f;   // las tarjetas son ahora más bajas
			const float NdcX = (Cx - Z.X * 0.5f) / (Z.X * 0.5f), NdcY = (Cy - Z.Y * 0.5f) / (Z.Y * 0.5f);
			const float HalfW = FVector::Dist(Pos, Tgt) * FMath::Tan(FMath::DegreesToRadians(FDustlineSettings::Get().Fov * 0.5f)), HalfH = HalfW * Z.Y / Z.X;
			const FVector Right = FVector::CrossProduct(FVector::UpVector, (Tgt - Pos).GetSafeNormal()).GetSafeNormal();
			Pos -= Right * (NdcX * HalfW); Tgt -= Right * (NdcX * HalfW);
			Pos.Z += NdcY * HalfH; Tgt.Z += NdcY * HalfH;
		}
	}
	// nunca dentro del terreno: si el suelo sube más que la cámara, se levanta sobre él
	{
		FHitResult Hg; FCollisionQueryParams Qp(SCENE_QUERY_STAT(GarageCam), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Hg, Pos + FVector(0, 0, 400.f), Pos - FVector(0, 0, 400.f), ECC_Visibility, Qp)) Pos.Z = FMath::Max(Pos.Z, Hg.ImpactPoint.Z + 60.f);
	}
	// ni detrás de un tronco o roca: si algo tapa la vista al coche, la cámara se acerca
	{
		FHitResult Hs; FCollisionQueryParams Qs(SCENE_QUERY_STAT(GarageCamOcc), false, this);
		if (GetWorld()->SweepSingleByChannel(Hs, Tgt, Pos, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(90.f), Qs) && !Hs.bStartPenetrating) Pos = Tgt + (Pos - Tgt).GetSafeNormal() * FMath::Max(120.f, Hs.Distance - 20.f);
	}
	if (!bGarageCamInit) { GarageCamPos = Pos; GarageCamTgt = Tgt; bGarageCamInit = true; }
	const float a = 1.f - FMath::Exp(-4.f * Dt);
	GarageCamPos = FMath::Lerp(GarageCamPos, Pos, a); GarageCamTgt = FMath::Lerp(GarageCamTgt, Tgt, a);
	Cam->SetWorldLocationAndRotation(GarageCamPos, (GarageCamTgt - GarageCamPos).Rotation());
	// fondo desenfocado y viñeta (entra poco a poco; con -bodyortho no, para no falsear las siluetas)
	GarageDofA = FMath::FInterpTo(GarageDofA, FParse::Param(FCommandLine::Get(), TEXT("bodyortho")) ? 0.f : 1.f, Dt, 1.6f);
	SetGarageDof(GarageDofA);
}
