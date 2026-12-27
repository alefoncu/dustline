#include "DustlineCar.h"
#include "DustlineMeshBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"
#include "DustlineCarParts.h"

// Kenney (CC0) bodies: mesh path, half-extents (x width, y length), top z, wheel-centre z, arch x, front/back arch y, body centre y
struct FKen { const TCHAR* Mesh; float Ex, Ey, Top, WheelZ, ArchX, FrontY, BackY, OY; };
static const FKen GKen[] = {
	{ TEXT("/Game/Cars/Kenney/suv/body.body"),                         75, 127, 130, 30, 43, 76, -56, 8 },
	{ TEXT("/Game/Cars/Kenney/suv_luxury/body.body"),                  75, 142, 130, 30, 43, 81, -71, 2 },
	{ TEXT("/Game/Cars/Kenney/hatchback_sports/body.body"),            65, 142, 110, 30, 43, 81, -81, -2 },
	{ TEXT("/Game/Cars/Kenney/truck/body.body"),                       75, 147, 130, 30, 43, 86, -76, -2 },
	{ TEXT("/Game/Cars/Kenney/tractor/body.body"),                     67,  99, 161, 33, 44, 73, -58, 11 },
	{ TEXT("/Game/Cars/Kenney/kart_oobi/kart-oobi.kart-oobi"),         47,  71,  68, 21, 38, 32, -36, 11 },
	{ TEXT("/Game/Cars/Kenney/van/body.body"),                         75, 138, 135, 30, 43, 76, -76, -2 },
};
// model index -> Kenney body: G=suv, Panda=hatchback, Defender=van, Buggy=kart, Pickup=truck, Crawler=tractor
static const int32 GKenIdx[] = { 0, 2, 6, 5, 3, 4 };


static const FDustlineModel GModels[] = {
	{ TEXT("Clase G"),          0, 415, 188, 198, 289, 2450, 4000, 1.0f, 0.40f, 0.285f, 0.55f, 1.1f, 1, 0, { FLinearColor(0.50f,0.44f,0.31f), FLinearColor(0.28f,0.29f,0.31f), FLinearColor(0.03f,0.17f,0.07f) } },
	{ TEXT("Panda 4x4"),        2, 368, 164, 158, 230,  980,  900, 0.0f, 0.32f, 0.185f, 0.42f, 0.8f, 1, 0, { FLinearColor(0.60f,0.60f,0.58f), FLinearColor(0.50f,0.025f,0.025f), FLinearColor(0.03f,0.15f,0.45f) } },
	{ TEXT("Defender cl\u00E1sico"), 3, 420, 179, 190, 279, 1850, 1800, 0.3f, 0.42f, 0.235f, 0.62f, 0.9f, 1, 0, { FLinearColor(0.15f,0.25f,0.09f), FLinearColor(0.60f,0.55f,0.40f), FLinearColor(0.32f,0.03f,0.02f) } },
	{ TEXT("Buggy"),            4, 335, 185, 172, 255,  780, 1400, 0.8f, 0.40f, 0.270f, 0.80f, 0.85f, 1, 0, { FLinearColor(0.95f,0.68f,0.01f), FLinearColor(0.55f,0.45f,0.30f), FLinearColor(0.75f,0.03f,0.02f) } },
	{ TEXT("Pick-up 4x4"),      5, 530, 186, 185, 310, 2050, 2300, 0.7f, 0.44f, 0.265f, 0.60f, 1.0f, 1, 0, { FLinearColor(0.05f,0.17f,0.52f), FLinearColor(0.60f,0.60f,0.60f), FLinearColor(0.30f,0.02f,0.02f) } },
	{ TEXT("Rock Crawler"),     6, 390, 190, 190, 250, 1500, 3000, 0.0f, 0.62f, 0.400f, 0.90f, 0.7f, 2, 0, { FLinearColor(0.70f,0.05f,0.01f), FLinearColor(0.70f,0.60f,0.02f), FLinearColor(0.05f,0.05f,0.06f) } },
	{ TEXT("Carrito de golf"),   7, 250, 122, 178, 168,  640,  123, 0.0f, 0.24f, 0.170f, 0.30f, 0.8f, 1, 1, { FLinearColor(0.85f,0.86f,0.83f), FLinearColor(0.04f,0.28f,0.13f), FLinearColor(0.05f,0.14f,0.40f) }, true },   // eléctrico de serie (~6 kW), propulsión trasera
};

// Carácter de conducción por estilo (0 Clase G, 2 Panda, 3 Defender, 4 Buggy, 5 Pick-up, 6 Crawler)
//                                    FrontW SteerMax Rate  Sens    Damp  Arb   Rc     Split CenterK AxleK  Lock   Alpha Brake YawI  Esc   ArbF  Fragile Rev
static const ADustlineCar::FHandling GHand[8] = {
	/* 0 Clase G: pesado, estable, 4Matic 40/60, frenos fuertes */ { 0.52f, 0.60f, 6.0f, 0.045f, 0.42f, 0.55f, 0.35f, 0.40f, 60.f,  30.f,  false, 1.00f, 1.05f, 1.10f, true,  0.56f, 0.80f, 15.f },
	/* 1 (sin uso) */                                               { 0.50f, 0.60f, 6.0f, 0.045f, 0.40f, 0.50f, 0.35f, 0.50f, 40.f,  20.f,  false, 1.00f, 1.00f, 1.00f, true,  0.50f, 1.00f, 18.f },
	/* 2 Panda 4x4: ligero, ágil, morro pesado, viscoacoplador */  { 0.60f, 0.66f, 8.0f, 0.040f, 0.36f, 0.45f, 0.20f, 0.70f, 25.f,  12.f,  false, 0.92f, 0.90f, 0.90f, false, 0.60f, 1.30f, 22.f },
	/* 3 Defender clásico: blando, lento de dirección, balancea */ { 0.50f, 0.55f, 4.5f, 0.050f, 0.30f, 0.32f, 0.42f, 0.50f, 20.f,  8.f,   false, 1.12f, 0.82f, 1.20f, false, 0.50f, 1.00f, 12.f },
	/* 4 Buggy: motor detrás, nervioso, autoblocante trasero */    { 0.40f, 0.68f, 9.5f, 0.035f, 0.50f, 0.70f, 0.25f, 0.30f, 40.f,  90.f,  false, 0.88f, 1.10f, 0.85f, false, 0.38f, 1.15f, 30.f },
	/* 5 Pick-up: caja vacía (detrás ligero), 4x4 conectable */    { 0.58f, 0.56f, 5.0f, 0.050f, 0.38f, 0.45f, 0.40f, 0.50f, -1.f,  15.f,  false, 1.05f, 0.92f, 1.35f, true,  0.52f, 0.95f, 12.f },
	/* 6 Rock Crawler: bloqueos de serie, lento y muy articulado */ { 0.50f, 0.72f, 4.0f, 0.060f, 0.55f, 0.35f, 0.40f, 0.50f, -1.f,  40.f,  false, 1.10f, 1.00f, 1.00f, false, 0.50f, 0.65f, 14.f },
	/* 7 Carrito de golf: ligero, dirección rápida, sin ESC, baterías bajo el asiento (algo más de peso detrás) */ { 0.46f, 0.75f, 7.0f, 0.050f, 0.38f, 0.40f, 0.30f, 0.50f, 20.f, 8.f, false, 0.95f, 0.85f, 0.90f, false, 0.50f, 1.40f, 20.f },
};
const ADustlineCar::FHandling& ADustlineCar::HandlingFor(int32 Style) { return GHand[FMath::Clamp(Style, 0, 7)]; }
// Con motor delantero: transeje y diferencial delante (+3,5 % de peso en el eje delantero); con propulsión el eje trasero lleva el diferencial y el árbol (-3 %).
// Los coches de serie son 4x4 (Drive 0); el taller solo mueve el reparto respecto a eso.
float ADustlineCar::EffFrontW(int32 Model, int32 Drive)
{
	auto D = [](int32 Dr) { return Dr == 2 ? 0.035f : (Dr == 1 ? -0.03f : 0.f); };
	const FDustlineModel& M = GModels[FMath::Clamp(Model, 0, (int32)UE_ARRAY_COUNT(GModels) - 1)];
	return FMath::Clamp(GHand[FMath::Clamp(M.Style, 0, 7)].FrontW + D(Drive) - D(M.Drive), 0.3f, 0.7f);
}

const FDustlineModel& ADustlineCar::GetModel(int32 I) { return GModels[FMath::Clamp(I, 0, UE_ARRAY_COUNT(GModels) - 1)]; }
int32 ADustlineCar::NumModels() { return UE_ARRAY_COUNT(GModels); }
FString ADustlineCar::ModelName(int32 I) { return GetModel(I).Name; }

int32 ADustlineCar::EngineCylinders(float CapacityCc)
{
	// Los motores del catálogo comparten esta definición en malla, taller, HUD y audio.
	if (CapacityCc < 1200.f) return 2;
	if (CapacityCc < 2800.f) return 4;
	if (CapacityCc < 3600.f) return 6;
	if (CapacityCc < 8000.f) return 8;
	return 10;
}
FDustlineSetup ADustlineCar::StockSetup(int32 I)
{
	const FDustlineModel& M = GetModel(I); FDustlineSetup S;
	S.Model = I; S.Paint = M.Colors[0]; S.EngineCC = M.CC; S.Turbo = M.Turbo; S.Stiffness = M.Stiff; S.TravelM = M.Travel;
	S.TireRadiusM = M.Radius; S.TireWidthM = M.Width; S.TireType = M.Tire; S.Drive = M.Drive; S.Ballast = 0; S.bElectric = M.Electric; return S;
}

ADustlineCar::ADustlineCar()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision")); SetRootComponent(Collision);
	Collision->SetBoxExtent(FVector(200, 90, 70)); Collision->SetCollisionProfileName(TEXT("Pawn")); Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Block); Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(false);
	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual")); Visual->SetupAttachment(Collision);
	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam")); Cam->SetupAttachment(Collision); Cam->FieldOfView = 75.f;
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	auto Mk = [&](const TCHAR* N) { UProceduralMeshComponent* P = CreateDefaultSubobject<UProceduralMeshComponent>(N); P->SetupAttachment(Visual); P->bUseComplexAsSimpleCollision = false; P->SetCollisionEnabled(ECollisionEnabled::NoCollision); P->CastShadow = true; return P; };
	KBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KBody")); KBody->SetupAttachment(Visual); KBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body = Mk(TEXT("Body")); Engine = Mk(TEXT("Engine")); Suspension = Mk(TEXT("Suspension"));
	for (int32 i = 0; i < 4; ++i) Wheels.Add(Mk(*FString::Printf(TEXT("Wheel%d"), i)));
	// Luz de relleno: el coche se ve en cualquier lado (antes el flanco a la sombra quedaba negro). Va en el canal de iluminación 1,
	// que solo llevan las piezas del coche, así que no aclara el terreno ni cambia la exposición.
	auto Fill = [&](const TCHAR* N, float Yaw, float Lux = 0.08f)
	{
		UDirectionalLightComponent* L = CreateDefaultSubobject<UDirectionalLightComponent>(N); L->SetupAttachment(Visual);
		L->SetRelativeRotation(FRotator(-28.f, Yaw, 0.f)); L->SetIntensity(Lux * DriveFill); L->SetLightColor(FLinearColor(0.92f, 0.95f, 1.f));
		L->SetCastShadows(false); L->SetAtmosphereSunLight(false); L->ForwardShadingPriority = 0;
		L->LightingChannels.bChannel0 = false; L->LightingChannels.bChannel1 = true; L->LightingChannels.bChannel2 = false;
		return L;
	};
	FillL = Fill(TEXT("FillL"), 100.f); FillR = Fill(TEXT("FillR"), -100.f); Fill(TEXT("FillF"), 180.f, 0.05f); Fill(TEXT("FillB"), 0.f, 0.05f);
	{
		FLightingChannels Ch; Ch.bChannel0 = true; Ch.bChannel1 = true; Ch.bChannel2 = false;
		KBody->SetLightingChannels(Ch.bChannel0, Ch.bChannel1, Ch.bChannel2);
		for (UProceduralMeshComponent* C : { Body, Engine, Suspension }) C->SetLightingChannels(true, true, false);
		for (UProceduralMeshComponent* C : Wheels) C->SetLightingChannels(true, true, false);
	}
}

void ADustlineCar::OnConstruction(const FTransform& T) { Super::OnConstruction(T); Rebuild(); }
void ADustlineCar::ApplySetup(const FDustlineSetup& S) { Setup = S; Rebuild(); }
void ADustlineCar::SetXRay(bool bOn) { bXRay = bOn; RefreshMaterials(); }

float ADustlineCar::BodyH() const
{
	const FDustlineModel& M = GetModel(Setup.Model);
	const float stock = 40.f * M.Radius + 28.f * M.Travel;
	return M.H + FMath::Max(0.f, GroundClearance() - stock);
}
float ADustlineCar::GroundClearance() const { return GroundClearance(Setup); }
float ADustlineCar::GroundClearance(const FDustlineSetup& S) const
{
	if (bKen && S.Model == Setup.Model)
	{
		const FKen& K = GKen[GKenIdx[FMath::Clamp(S.Model, 0, NumModels() - 1)]];
		const float Radius = S.TireRadiusM * 100.f;
		const float Lift = FMath::Max(0.f, S.TravelM * 30.f - 10.f);
		return Lift + Radius + FMath::Max(0.f, Radius - 42.f) + (22.f - K.WheelZ) * KSz;
	}
	// el carrito es tan bajo que con ruedas mayores que las de serie la rueda se tragaba el asiento y el suelo: su carrocería sube casi todo lo que crece el radio
	const FDustlineModel& Mg = GetModel(S.Model);
	const float GolfLift = Mg.Style == 7 ? 70.f * FMath::Max(0.f, S.TireRadiusM - Mg.Radius) : 0.f;
	return 40.f * S.TireRadiusM + 28.f * S.TravelM + GolfLift;
}
float ADustlineCar::FrontX() const { return bKen ? GKen[GKenIdx[FMath::Clamp(Setup.Model, 0, (int32)UE_ARRAY_COUNT(GKenIdx) - 1)]].FrontY * KSy : GetModel(Setup.Model).Wheelbase * 0.5f; }
float ADustlineCar::RearX() const { return bKen ? GKen[GKenIdx[FMath::Clamp(Setup.Model, 0, (int32)UE_ARRAY_COUNT(GKenIdx) - 1)]].BackY * KSy : -GetModel(Setup.Model).Wheelbase * 0.5f; }
float ADustlineCar::BodyFront() const { if (!bKen) return GetModel(Setup.Model).L * 0.5f + DustlineBodyXOff(GetModel(Setup.Model).Style); const FKen& K = GKen[GKenIdx[FMath::Clamp(Setup.Model, 0, (int32)UE_ARRAY_COUNT(GKenIdx) - 1)]]; return (K.OY + K.Ey) * KSy; }
void ADustlineCar::ComputeKenney()
{
	bKen = false;
	if (!bUseKenney) return;
	const FKen& K = GKen[GKenIdx[FMath::Clamp(Setup.Model, 0, (int32)UE_ARRAY_COUNT(GKenIdx) - 1)]];
	if (!LoadObject<UStaticMesh>(nullptr, K.Mesh)) return;
	const FDustlineModel& M = GetModel(Setup.Model);
	const float R = Setup.TireRadiusM * 100.f, Tcm = Setup.TravelM * 100.f;
	const float lift = FMath::Max(0.f, Tcm * 0.30f - 10.f), extra = FMath::Max(0.f, R - 42.f);
	KSx = M.W * 0.5f / K.Ex; KSy = M.L * 0.5f / K.Ey;
	const float R0 = M.Radius * 100.f, lift0 = FMath::Max(0.f, M.Travel * 100.f * 0.30f - 10.f), extra0 = FMath::Max(0.f, R0 - 42.f);
	KSz = FMath::Max(0.5f, (M.H - lift0 - R0 - extra0) / FMath::Max(10.f, K.Top - K.WheelZ));
	KBodyZ = lift + R - K.WheelZ * KSz + extra;
	bKen = true;
}
FVector ADustlineCar::WheelPos(int32 I) const
{
	const FDustlineModel& M = GetModel(Setup.Model);
	if (bKen) { const FKen& K = GKen[GKenIdx[FMath::Clamp(Setup.Model, 0, (int32)UE_ARRAY_COUNT(GKenIdx) - 1)]]; return FVector((I < 2 ? K.FrontY : K.BackY) * KSy, ((I % 2) == 0 ? -1.f : 1.f) * K.ArchX * KSx, Setup.TireRadiusM * 100.f); }
	const float x = (I < 2 ? 1.f : -1.f) * M.Wheelbase * 0.5f;
	// neumáticos grandes: se ensancha la vía (ruedas hacia fuera) en vez de estrechar la carrocería
	const float Wd = Setup.TireWidthM * 100.f, Rc = Setup.TireRadiusM * 100.f, Tw = FMath::SmoothStep(40.f, 50.f, Rc);
	const float yStock = M.W * 0.5f - Wd * 0.5f + 6.f, yWide = M.W * 0.5f + 2.f + Wd * 0.5f;
	const float y = ((I % 2) == 0 ? -1.f : 1.f) * FMath::Lerp(yStock, FMath::Max(yStock, yWide), Tw);
	return FVector(x, y, Setup.TireRadiusM * 100.f);
}

UMaterialInstanceDynamic* ADustlineCar::MakeMat(const TCHAR* Path, const FLinearColor& C, float Metallic, float Rough)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	M->SetVectorParameterValue(TEXT("Color"), C); M->SetScalarParameterValue(TEXT("Metallic"), Metallic); M->SetScalarParameterValue(TEXT("Roughness"), Rough);
	return M;
}

void ADustlineCar::RefreshMaterials()
{
	DirtShown = DirtHShown = -1.f;   // materiales nuevos: hay que volver a poner el barro
	const TCHAR* G = TEXT("/Game/Cars/M_CarGeneric.M_CarGeneric");
	const float Fade = bXRay ? 0.12f : 1.f;
	static const bool bNoCC = FParse::Param(FCommandLine::Get(), TEXT("dnocc"));   // pruebas A/B del barniz
	auto Set = [&](int32 id, UMaterialInstanceDynamic* M) { if (M) { if (bNoCC) M->SetScalarParameterValue(TEXT("ClearCoat"), 0.f); Mats.Add(id, M); } };
	FLinearColor PaintC(FMath::Min(Setup.Paint.R * 1.6f + 0.02f, 1.f), FMath::Min(Setup.Paint.G * 1.6f + 0.02f, 1.f), FMath::Min(Setup.Paint.B * 1.6f + 0.02f, 1.f));
	float PaintMet = 0.10f, PaintRough = 0.30f, PaintCC = 0.f;
	switch (Setup.Finish)
	{
	case 1: PaintMet = 0.f; PaintRough = 0.80f; break;                                                      // mate
	case 2: PaintMet = 0.50f; PaintRough = 0.24f; PaintCC = 1.f; break;                                      // metalizado
	case 3: PaintC = FMath::Lerp(PaintC, FLinearColor(0.36f, 0.26f, 0.15f), 0.75f); PaintMet = 0.f; PaintRough = 0.96f; break;   // polvo de pista
	default: break;
	}
	UMaterialInstanceDynamic* Paint = MakeMat(G, PaintC, PaintMet, PaintRough); if (Paint) { Paint->SetScalarParameterValue(TEXT("Fade"), Fade); Paint->SetScalarParameterValue(TEXT("ClearCoat"), PaintCC); Paint->SetScalarParameterValue(TEXT("ClearCoatRoughness"), 0.3f); }
	UMaterialInstanceDynamic* Glass = MakeMat(G, FLinearColor(0.006f, 0.008f, 0.011f), 0.0f, 0.07f); if (Glass) { const bool bOpenGlass = !bKen && GetModel(Setup.Model).Style == 7; Glass->SetScalarParameterValue(TEXT("Fade"), bXRay ? 0.08f : (bOpenGlass ? 0.18f : 1.f)); Glass->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.030f, 0.042f, 0.058f)); Glass->SetScalarParameterValue(TEXT("Emissive"), (bXRay || bOpenGlass) ? 0.f : 1.f); Glass->SetScalarParameterValue(TEXT("ClearCoat"), 1.f); Glass->SetScalarParameterValue(TEXT("ClearCoatRoughness"), 0.02f); }
	UMaterialInstanceDynamic* Dark = MakeMat(G, FLinearColor(0.014f, 0.014f, 0.016f), 0.15f, 0.62f); if (Dark && bXRay) { Dark->SetScalarParameterValue(TEXT("Fade"), 0.3f); Dark->SetScalarParameterValue(TEXT("Emissive"), 0.35f); }
	Set(SPaint, Paint); Set(SGlass, Glass); Set(SDark, Dark);
	if (UMaterialInstanceDynamic* Mt = MakeMat(G, FLinearColor(0.30f, 0.30f, 0.32f), 1.0f, 0.34f)) { Mt->SetScalarParameterValue(TEXT("Emissive"), bXRay ? 0.22f : 0.f); Set(SMetal, Mt); }
	Set(SRubber, MakeMat(G, FLinearColor(0.010f, 0.010f, 0.011f), 0.0f, 0.90f));
	Set(SRim, MakeMat(G, FLinearColor(0.62f, 0.63f, 0.66f), 1.0f, 0.22f));
	if (UMaterialInstanceDynamic* Bk = MakeMat(G, FLinearColor(0.23f, 0.24f, 0.26f), 0.85f, 0.42f)) { Bk->SetScalarParameterValue(TEXT("Emissive"), bXRay ? 0.28f : 0.f); Set(SBlock, Bk); }
	if (UMaterialInstanceDynamic* Tb = MakeMat(G, FLinearColor(0.75f, 0.30f, 0.05f), 1.0f, 0.30f)) { Tb->SetScalarParameterValue(TEXT("Emissive"), bXRay ? 0.45f : 0.06f); Set(STurbo, Tb); }
	if (UMaterialInstanceDynamic* Ac = MakeMat(G, FLinearColor(0.62f, 0.02f, 0.02f), 0.35f, 0.32f)) { Ac->SetScalarParameterValue(TEXT("Emissive"), bXRay ? 0.12f : 0.f); Ac->SetScalarParameterValue(TEXT("ClearCoat"), 1.f); Set(SAccent, Ac); }
	if (UMaterialInstanceDynamic* L = MakeMat(G, FLinearColor(1.f, 0.95f, 0.8f), 0.f, 0.08f)) { L->SetScalarParameterValue(TEXT("Emissive"), 5.f); Set(SLight, L); }
	if (UMaterialInstanceDynamic* T = MakeMat(G, FLinearColor(0.9f, 0.02f, 0.02f), 0.f, 0.1f)) { T->SetScalarParameterValue(TEXT("Emissive"), 3.f); Set(STail, T); }
	Set(SChrome, MakeMat(G, FLinearColor(0.85f, 0.86f, 0.9f), 1.0f, 0.10f));
	if (UMaterialInstanceDynamic* Al = MakeMat(G, FLinearColor(0.58f, 0.60f, 0.64f), 1.0f, 0.38f)) { Al->SetScalarParameterValue(TEXT("Emissive"), bXRay ? 0.2f : 0.f); Set(SAlu, Al); }
	if (UMaterialInstanceDynamic* Hs = MakeMat(G, FLinearColor(0.02f, 0.10f, 0.55f), 0.0f, 0.35f)) { Hs->SetScalarParameterValue(TEXT("Emissive"), bXRay ? 0.15f : 0.f); Set(SHose, Hs); }
	if (UMaterialInstanceDynamic* In = MakeMat(G, FLinearColor(0.10f, 0.09f, 0.085f), 0.0f, 0.85f)) { if (bXRay) In->SetScalarParameterValue(TEXT("Fade"), 0.3f); Set(SInterior, In); }
	Set(SCarbon, MakeMat(G, FLinearColor(0.025f, 0.025f, 0.03f), 0.4f, 0.30f));
	if (UMaterialInstanceDynamic* Rf = MakeMat(G, FLinearColor(0.80f, 0.80f, 0.78f), 0.1f, 0.36f)) { Rf->SetScalarParameterValue(TEXT("Fade"), Fade); Rf->SetScalarParameterValue(TEXT("ClearCoat"), 1.f); Set(SRoof, Rf); }
	if (UMaterialInstanceDynamic* Am = MakeMat(G, FLinearColor(1.f, 0.42f, 0.02f), 0.f, 0.12f)) { Am->SetScalarParameterValue(TEXT("Emissive"), 1.2f); Set(SAmber, Am); }
	KBody->SetCastShadow(!bXRay); Body->SetCastShadow(!bXRay);
	if (UMaterialInterface* KB = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cars/M_KenneyBody.M_KenneyBody")))
	{
		UMaterialInstanceDynamic* KM = UMaterialInstanceDynamic::Create(KB, this);
		FLinearColor KPaint = Setup.Paint; float KMet = 0.35f, KRough = 0.38f;
		switch (Setup.Finish)
		{
		case 1: KMet = 0.f; KRough = 0.80f; break;
		case 2: KMet = 0.55f; KRough = 0.24f; break;
		case 3: KPaint = FMath::Lerp(KPaint, FLinearColor(0.20f, 0.14f, 0.08f), 0.8f); KMet = 0.f; KRough = 0.96f; break;
		default: break;
		}
		KM->SetVectorParameterValue(TEXT("Paint"), KPaint); KM->SetScalarParameterValue(TEXT("Metallic"), KMet); KM->SetScalarParameterValue(TEXT("Roughness"), KRough); KM->SetScalarParameterValue(TEXT("Fade"), Fade);
		KBody->SetMaterial(0, KM);
	}
	auto Apply = [&](UProceduralMeshComponent* P) { for (int32 i = 0; i < P->GetNumSections(); ++i) if (UMaterialInterface** M = Mats.Find(i)) P->SetMaterial(i, *M); };
	Apply(Body); Apply(Engine); Apply(Suspension); for (UProceduralMeshComponent* W : Wheels) Apply(W);
}

void ADustlineCar::Rebuild()
{
	Mats.Empty();
	ComputeKenney();
	RefreshMaterials();
	BuildBody(); BuildWheels(); BuildSuspension(); BuildEngine();
	RefreshMaterials();
	{
		const FDustlineModel& M = GetModel(Setup.Model);
		const float gc = GroundClearance();
		// centro de masas realista (bajo: chasis, motor y ejes) en vez del centro geométrico de la carrocería
		ZCom = gc + 0.31f * (BodyH() - gc) + DustlineRackZCom(Setup) + DustlineAccZCom(Setup);   // la baca sube un poco el centro de masas
		ComX = (EffFrontW() - 0.5f) * (FrontX() - RearX()) / 100.f;   // centro de masas desplazado hacia el lado pesado
		Visual->SetRelativeLocation(FVector(-ComX * 100.f, 0, -ZCom));
		// la caja de barrido (árboles/rocas) cubre la parte media; el suelo lo tocan los puntos de contacto de la carrocería
		Collision->SetBoxExtent(FVector(M.L * 0.46f, M.W * 0.47f, FMath::Clamp((ZCom - gc) * 0.75f, 18.f, (BodyH() - gc) * 0.45f)));
		ComputeSpec();
	}
}


void ADustlineCar::BuildBodyKen()
{
	const FKen& K = GKen[GKenIdx[FMath::Clamp(Setup.Model, 0, (int32)UE_ARRAY_COUNT(GKenIdx) - 1)]];
	Body->ClearAllMeshSections();
	KBody->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, K.Mesh));
	KBody->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	KBody->SetRelativeScale3D(FVector(KSx, KSy, KSz));
	KBody->SetRelativeLocation(FVector(0, 0, KBodyZ));
}
