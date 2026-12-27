#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Components/BoxComponent.h"
#include "Camera/CameraComponent.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "DustlineMeshBuilder.h"
#include "DustlineCar.generated.h"

USTRUCT(BlueprintType)
struct FDustlineSetup
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Model = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Paint = FLinearColor(0.02f, 0.02f, 0.025f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float EngineCC = 4000.f;      // 600..9000
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Turbo = 1.f;           // 0..3
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Stiffness = 1.f;       // 0.4..3
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float TravelM = 0.55f;       // 0.25..1.0
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float TireRadiusM = 0.40f;   // 0.2..0.85
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float TireWidthM = 0.28f;    // 0.12..0.55
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 TireType = 1;          // 0 road,1 AT,2 mud,3 studded,4 balloon
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Drive = 0;             // 0 awd,1 rwd,2 fwd
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Ballast = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSnorkel = false;     // toma de aire a la altura del techo
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRack = false;        // baca con bidones, rueda y barra de luz
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Rack = 0;            // baca: 0 ninguna (o bRack antiguo),1 expedición,2 plataforma,3 barras transversales,4 equipo de acampada
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 FrontBumper = 0;     // 0 serie,1 barra tubular,2 defensa de acero con cabrestante,3 rampa de ataque,4 jaula de roca
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RearBumper = 0;      // 0 serie,1 barra tubular,2 defensa de acero,3 defensa con escalón y bola de remolque
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Hood = 0;            // 0 serie,1 toma de aire,2 rejillas,3 cubierta mate con pasadores,4 doble toma
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RoofLights = 0;      // 0 ninguna,1 dos focos,2 cuatro faros,3 barra LED,4 barra doble con focos laterales
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Finish = 0;          // acabado de la pintura: 0 brillante,1 mate,2 metalizado,3 polvo de pista (barro seco)
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 WheelStyle = 0;      // diseño de llanta: 0 de serie (según neumático),1 acero,2 beadlock,3 multirradio,4 cinco radios negros
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bElectric = false;    // motor eléctrico (EngineCC pasa a ser la potencia equivalente: hp = cc * 0,065; sin turbo)
};

// Baca efectiva (compatible con partidas guardadas que solo tenían el interruptor bRack)
inline int32 DustlineRackKind(const FDustlineSetup& S) { return S.Rack > 0 ? FMath::Min(S.Rack, 4) : (S.bRack ? 1 : 0); }
inline float DustlineRackMass(const FDustlineSetup& S) { static const float M[] = { 0.f, 45.f, 30.f, 12.f, 38.f }; return M[DustlineRackKind(S)]; }
inline float DustlineRackCdA(const FDustlineSetup& S) { static const float C[] = { 0.f, 0.12f, 0.10f, 0.05f, 0.10f }; return C[DustlineRackKind(S)]; }
inline float DustlineRackZCom(const FDustlineSetup& S) { static const float Z[] = { 0.f, 3.f, 2.f, 1.f, 2.5f }; return Z[DustlineRackKind(S)]; }

// Efecto físico de los accesorios del taller (todos gratuitos): masa (kg), área aerodinámica extra (m²) y subida del centro de masas (cm)
inline float DustlineAccMass(const FDustlineSetup& S)
{
	static const float F[] = { 0.f, 22.f, 55.f, 42.f, 78.f }, R[] = { 0.f, 14.f, 38.f, 52.f }, H[] = { 0.f, 2.f, 3.f, 4.f, 4.f }, L[] = { 0.f, 3.f, 5.f, 4.f, 9.f };
	return F[FMath::Clamp(S.FrontBumper, 0, 4)] + R[FMath::Clamp(S.RearBumper, 0, 3)] + H[FMath::Clamp(S.Hood, 0, 4)] + L[FMath::Clamp(S.RoofLights, 0, 4)];
}
inline float DustlineAccCdA(const FDustlineSetup& S)
{
	static const float F[] = { 0.f, 0.025f, 0.05f, 0.04f, 0.07f }, R[] = { 0.f, 0.01f, 0.02f, 0.03f }, H[] = { 0.f, 0.012f, 0.008f, 0.f, 0.02f }, L[] = { 0.f, 0.015f, 0.03f, 0.02f, 0.045f };
	return F[FMath::Clamp(S.FrontBumper, 0, 4)] + R[FMath::Clamp(S.RearBumper, 0, 3)] + H[FMath::Clamp(S.Hood, 0, 4)] + L[FMath::Clamp(S.RoofLights, 0, 4)];
}
inline float DustlineAccZCom(const FDustlineSetup& S)
{
	static const float L[] = { 0.f, 0.25f, 0.4f, 0.3f, 0.7f };
	return L[FMath::Clamp(S.RoofLights, 0, 4)];
}

struct FDustlineModel
{
	const TCHAR* Name; int32 Style; float L, W, H, Wheelbase; float Mass, CC, Turbo, Radius, Width, Travel, Stiff; int32 Tire, Drive;
	FLinearColor Colors[3];
	bool Electric = false;   // de fábrica lleva motor eléctrico
};

// Potencia punta (hp) de un motor: cc*0,065 por 1+0,5*turbo (eléctrico: sin turbo), con un tope suave. Sin tope el taller llegaba a
// 1.460 hp (9 L + 3 turbos), 15 veces el coche más modesto; con él las configuraciones extremas se quedan en ~600 hp.
inline float DustlinePeakHp(float CC, float Turbo, bool bElectric = false)
{
	const float Raw = CC * 0.065f * (bElectric ? 1.f : (1.f + 0.5f * Turbo));
	return Raw <= 250.f ? Raw : 250.f + 350.f * (1.f - FMath::Exp(-(Raw - 250.f) / 350.f));
}
// factor que lleva la potencia sin tope (cc*0,065, antes del turbo) a la real
inline float DustlinePowerScale(float CC, float Turbo, bool bElectric = false)
{
	const float Raw = CC * 0.065f * (bElectric ? 1.f : (1.f + 0.5f * Turbo));
	return Raw > 1e-3f ? DustlinePeakHp(CC, Turbo, bElectric) / Raw : 1.f;
}
// masa del tren motriz respecto al de serie (kg): el motor de combustión pesa ~1 kg/hp más el turbo; el eléctrico, batería (60 kg + 1,8 kg/hp)
inline float DustlineEngineMassDelta(const FDustlineModel& M, float CC, float Turbo, bool bElectric)
{
	auto Mass = [](float Cc, float Tb, bool bEl) { return bEl ? 60.f + 1.8f * Cc * 0.065f : Cc * 0.065f + Tb * 30.f; };
	return Mass(CC, Turbo, bElectric) - Mass(M.CC, M.Turbo, M.Electric);
}

// factor de velocidad punta: el crawler va con reductoras muy cortas, el Panda con caja corta, el carrito de golf limitado a ~30 km/h,
// y quien monta más potencia que la de serie alarga la relación final (la punta crece con la raíz cúbica de la potencia: la
// resistencia aerodinámica crece con v^3)
inline float DustlineTopFactor(const FDustlineModel& M, float CC, float Turbo, bool bElectric = false)
{
	const float Style = M.Style == 2 ? 0.8f : (M.Style == 6 ? 0.36f : (M.Style == 7 ? 0.4f : 1.f));
	const float Stock = DustlinePeakHp(M.CC, M.Turbo, M.Electric), Now = DustlinePeakHp(CC, Turbo, bElectric);
	// el crawler y el carrito conservan sus reductoras: más potencia da par, no velocidad punta (un crawler a 107 km/h no es creíble)
	const float PowerCap = (M.Style == 6 || M.Style == 7) ? 1.2f : 1.7f;
	const float Power = FMath::Clamp(FMath::Pow(FMath::Max(Now, 1.f) / FMath::Max(Stock, 1.f), 1.f / 3.f), 1.f, PowerCap);
	return Style * Power;
}

FString DustlineDistText(float Metres);   // "850 m" / "1,2 km"

UCLASS()
class DUSTLINE_API ADustlineCar : public APawn
{
	GENERATED_BODY()
public:
	ADustlineCar();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UBoxComponent* Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) USceneComponent* Visual;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UCameraComponent* Cam;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UProceduralMeshComponent* Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UStaticMeshComponent* KBody;
	UPROPERTY(VisibleAnywhere) UDirectionalLightComponent* FillL;   // relleno solo para la carrocería (canal de luz 1)
	UPROPERTY(VisibleAnywhere) UDirectionalLightComponent* FillR;
	static constexpr float DriveFill = 6.f;   // el relleno al conducir, respecto al de base (el coche se veía casi negro)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dustline") bool bUseKenney = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UProceduralMeshComponent* Engine;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UProceduralMeshComponent* Suspension;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<UProceduralMeshComponent*> Wheels;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dustline") FDustlineSetup Setup;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dustline") bool bXRay = false;

	UFUNCTION(BlueprintCallable, Category = "Dustline") void ApplySetup(const FDustlineSetup& S);
	UFUNCTION(BlueprintCallable, Category = "Dustline") void SetXRay(bool bOn);
	UFUNCTION(BlueprintCallable, Category = "Dustline") void Rebuild();
	UFUNCTION(BlueprintPure, Category = "Dustline") static int32 NumModels();
	UFUNCTION(BlueprintPure, Category = "Dustline") static FString ModelName(int32 Index);
	/** Stock setup for a model index. */
	UFUNCTION(BlueprintPure, Category = "Dustline") static FDustlineSetup StockSetup(int32 Index);
	static int32 EngineCylinders(float CapacityCc);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override {}

	// ---- driving ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dustline") bool bAutoDrive = false;
	UPROPERTY(BlueprintReadOnly, Category = "Dustline") float SpeedKmh = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Dustline") FString SurfaceName = TEXT("Hierba");
	void ResetUpright(bool bToCamp = false);
	float RHold = 0.f, LandT = -10.f;   // LandT: último aterrizaje violento   // segundos con R pulsada (1,5 s = volver al campamento)
	// ---- transmisión / estado para el HUD ----
	int32 Gear = 1;              // -1 marcha atrás, 0 punto muerto, 1..N
	float Rpm = 900.f;
	// ---- cabrestante (DustlineWinch.cpp) ----
	bool bWinch = false, bWinchDrawn = false; FVector WinchAnchor = FVector::ZeroVector; float WinchLen = 0.f, WinchTension = 0.f, WinchStrength = 1e9f, WinchReel = 0.f;
	UPROPERTY() UProceduralMeshComponent* WinchMesh = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* WinchMat = nullptr;
	FVector WinchPointWorld() const;
	void WinchToggle();
	void WinchForces(float dt, const FVector& P, const FQuat& Q, const FVector& Vel_, const FVector& Ang, float Mass, FVector& F, FVector& T);
	void WinchDraw();
	int32 TirePress = 0;   // 0 normal, 1 reducida, 2 baja (tecla T)
	float PressT = 0.f, LockT = 0.f, LowT = 0.f;   // márgenes de los automatismos
	void AutoAssist(float Dt);   // manejo fácil: bloqueo, reductora, presión y cabrestante
	float ChurnNow = 0.f;  // suelo batido bajo las ruedas (0..1), solo lectura
	bool bLowRange = false, bDiffLock = false, bStalled = false, bManual = false, bAbs = true, bTc = true, bArcade = true;
	float TcCut = 1.f;           // recorte de par del control de tracción (1 = nada)
	float WaterDepthM = 0.f;     // agua sobre el fondo de la carrocería
	float Flood = 0.f;           // 0..1 agua dentro del habitáculo
	float WetTyres = 0.f;        // neumáticos mojados tras vadear
	float WetBrakes = 0.f;       // frenos mojados (frenan menos hasta que se secan frenando)
	float Dirt = 0.f, DirtH = 40.f, DirtShown = -1.f, DirtHShown = -1.f;   // barro en la carrocería (0..1) y hasta qué altura (cm)
	void UpdateDirt(float Dt, float RainNow);
	float BowWave = 0.f;         // altura de la ola de proa (m)
	float CurrentMs = 0.f;       // corriente del agua bajo el coche (m/s)
	bool bHydrolock = false;     // el motor tragó agua acelerado: no arranca hasta pasar por el taller
	bool bFloating = false;      // las ruedas apenas apoyan: el coche flota y lo lleva la corriente
	float EngineBayWater = 0.f;  // agua sobre el encendido (m)
	bool bOverturned = false;    // de lado o boca abajo y parado: hay que pulsar R
	bool bMapOpen = false;       // mapa a pantalla completa (M)
	bool bWp = false; FVector2D WpPos = FVector2D::ZeroVector;   // marca propia del jugador en el mapa (clic derecho)
	float MapZoom = 1.f, MapCx = 0.5f, MapCy = 0.5f;           // vista del mapa: zoom y centro (0..1)
	void GarageTabKey(int32 Idx, int32 Delta);                   // taller: atajos de pestañas (1-9, 0, Q/E)
	bool bHideHud = false;       // modo foto (H): oculta toda la interfaz de conducción
	float TripM = 0.f;           // metros recorridos en esta sesión
	FString Toast; float ToastT = -100.f;   // aviso breve (descubrimientos)
	int32 ObjIdx = -1;                      // punto de interés que es el objetivo actual (-1: ninguno)
	bool ObjectiveInfo(FString& Kind, float& DistM, float& Bearing) const;   // Bearing: rumbo de brújula (0 norte, 90 este)
	float KeyThr = 0.f, KeySteer = 0.f;     // teclado progresivo
	float InvertT = 0.f, OverT = 0.f;
	float TyreClog() const { float C = 0.f; for (int32 i = 0; i < 4; ++i) C = FMath::Max(C, Wh[i].Clog); return C; }
	FString WeatherLabel; float TempC = 12.f;
	// ---- carácter de cada modelo ----
	struct FHandling
	{
		float FrontW;     // reparto de peso delante
		float SteerMax, SteerRate, SteerSens;   // ángulo máximo (rad), rapidez del volante, cuánto se cierra con la velocidad
		float Damp, Arb, Rc;                    // amortiguación (ζ), barras estabilizadoras, centro de balanceo (fracción de la altura del CdM)
		float Split, CenterK, AxleK;            // reparto delante en 4x4, viscosidad del central (-1 = rígido, 4x4 conectable), autoblocante de ejes
		bool bLockers;                          // bloqueos conectados de serie
		float TyreAlpha, Brake, YawI;           // neumático perezoso (>1) o incisivo (<1), frenos, inercia de guiñada
		bool bEsc;                              // trae control de estabilidad
		float ArbF;                             // parte de la rigidez de balanceo que lleva el eje delantero (>0,5 = subvirador, <0,5 = cola suelta)
		float Fragile;                          // fragilidad de la estructura ante golpes (<1 aguanta más: chasis de escalera, protecciones)
		float RevRate;                          // rapidez con que el motor sube/baja de vueltas (volante de inercia ligero = más viva)
	};
	static const FHandling& HandlingFor(int32 Style);
	const FHandling& Hd() const { return HandlingFor(GetModel(Setup.Model).Style); }
	/** Reparto de peso delantero real: el de serie del modelo +/- el efecto de la tracción elegida (motor y transeje delante pesan delante). */
	float EffFrontW() const { return EffFrontW(Setup.Model, Setup.Drive); }
	static float EffFrontW(int32 Model, int32 Drive);
	// ---- choques, daños y ayudas ----
	float Damage[4] = {};        // delante, detrás, izquierda, derecha (0..1)
	float SteerPull = 0.f, CamShake = 0.f, ImpactSnd = 0.f; int32 ImpactKindSnd = 0;
	bool bHdcActive = false, bEscActive = false;
	// ---- estado de conducción legible (DustlineCarState.cpp): lo usan el HUD, la cámara y la vibración del mando ----
	enum class EDrive : uint8 { Quieto, Agarre, Limite, Derrape, Patina, Bloquea, Atascado, Flota, Aire, Volcado };
	EDrive DriveState = EDrive::Quieto;
	float GripUse[4] = {};        // por rueda: 0 = sin esfuerzo, 1 = en el pico de agarre, >1 = pasada del pico (suavizado)
	float GripAll = 0.f;          // el peor eje (0..1.5)
	float SideslipDeg = 0.f;      // ángulo entre donde apunta el coche y hacia donde va (° , + = va hacia la derecha)
	float PitchDeg = 0.f, BodyRollDeg = 0.f, SlopeDeg = 0.f;   // cabeceo (+ = morro arriba), alabeo y pendiente del terreno bajo el coche
	float FovNow = 0.f;
	float RoughNow = 0.f;         // aspereza del suelo que se nota (0..1)
	bool bAbsActive = false; float AbsT = 0.f;
	FString StateText, SurfaceText;
	// ---- avisos de terreno (calculados con la física: pendiente frente al agarre, escora frente al umbral de vuelco, fondo de barro/agua, caída por delante) ----
	enum class EWarn : uint8 { Ninguno, Barro, Pendiente, Descenso, Vuelco, Caida, Agua };
	EWarn TerrainWarn = EWarn::Ninguno; int32 WarnLevel = 0;   // nivel 1 = precaución, 2 = peligro
	FString WarnText, WarnSub; float WarnHold = 0.f, WarnAhead = 0.f, AheadTimer = 0.f;
	void UpdateState(float Dt);
	// ---- obstáculos del mundo (DustlineProps.cpp): ligeros con física que se empujan y sólidos que paran el coche ----
	void UpdateProps(float Dt);
	void RunObsTest(float& Throttle, float& Steer);   // pruebas: -dobs=N -obstest
	bool GetTrailObstacle(int32 N, FVector2D& P, float& Yaw, int32& Kind, int32& Count, FVector2D* Start = nullptr, float* StartYaw = nullptr);   // pruebas: -dobs=N
	void UpdateTrailProps(const FVector& Pc);   // obstáculos a lo largo de las pistas (rocas, conos, barriles, bloques, troncos, rampas, carteles)
	TMap<int32, TArray<TWeakObjectPtr<AActor>>> TrailPropActors;
	bool TryPushLight(const FHitResult& Hit);
	void RunScanTest(const FString& ScanK, float& Throttle, float& Steer);   // solo pruebas (-dscan=cliff|side)
	TMap<int64, TArray<TWeakObjectPtr<AActor>>> PropCells; float PropTimer = 0.f;
	float DamageTotal() const { return FMath::Clamp((Damage[0] + Damage[1] + Damage[2] + Damage[3]) * 0.5f, 0.f, 1.f); }
	void Repair() { for (float& D : Damage) D = 0.f; SteerPull = 0.f; bHydrolock = false; bStalled = false; WetBrakes = 0.f; for (FWheelPhys& W : Wh) W.Clog = 0.f; RestoreBody(); }
	// ---- chapa abollada (DustlineDeform.cpp) ----
	/** Abolladura en un punto del mundo, empujando hacia Dir (hacia dentro del coche). Profundidad y radio en cm. */
	void AddDent(const FVector& WorldP, const FVector& WorldDir, float DepthCm, float RadiusCm);
	void RestoreBody();
	float DentTotal() const { return DentSum; }
	float MaxChurn() const { float S = 0.f; for (int32 i = 0; i < 4; ++i) S = FMath::Max(S, Wh[i].Churn); return S; }
	float MaxSinkM() const { float S = 0.f; for (int32 i = 0; i < 4; ++i) S = FMath::Max(S, Wh[i].Sink); return S; }
	// ---- garage / menús ----
	UFUNCTION(BlueprintCallable, Category = "Dustline") void ToggleGarage();
	UPROPERTY(BlueprintReadOnly, Category = "Dustline") bool bGarage = false;
	bool bShowcase = false;   // menú principal: coche quieto y cámara orbitando
	bool bPaused = false;     // pausa: física congelada
	void OpenGarage(TFunction<void()> OnClose = nullptr);
	void CloseGarage();
	void EnterShowcase();
	void ExitShowcase();
	TSharedPtr<class FDustlineMenu> Menu;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	struct FGarageStats { float HP, PeakHP, Mass, PowerToWeight, VMaxKmh, Clearance; int32 Cyl; };
	FGarageStats GarageStats() const;
	FGarageStats StatsFor(const FDustlineSetup& S) const;
	void SelectModel(int32 Index);
	void MarkSetupDirty() { bSetupDirty = true; }
	void SaveSetupToDisk() const;
	static bool LoadSetupFromDisk(int32 Model, FDustlineSetup& Out);
	static const FDustlineModel& GetModel(int32 Index);

private:
	friend class FDustlineMenu;
	TFunction<void()> OnGarageClosed; bool bMenuStarted = false;
	// physics state (SI units; position of the centre of mass in cm)
	FVector Vel = FVector::ZeroVector, AngVel = FVector::ZeroVector;
	float ZCom = 100.f, ComX = 0.f, SteerAngle = 0.f, TurboSpool = 0.f, CamYaw = 0.f, Clock = 0.f, Accum = 0.f;
	int32 CamMode = 0;           // 0-2: persecución cercana/media/lejana · 3: conductor
	FVector FpvHead = FVector(0, -35.f, 150.f);   // ojos del conductor en ejes de la carrocería (cm)
	FVector RecoveryLocation = FVector::ZeroVector;
	FVector SafeP = FVector::ZeroVector; double SafeYaw = 0.0; bool bHaveSafe = false; float SafeT = 0.f; int32 SaneN = 0;
	float RecoveryYaw = 0.f, FpvLook = 0.f; bool bGlassInside = false;
	struct FWheelPhys { FVector CP = FVector::ZeroVector, CN = FVector::UpVector; float WMud = 0, WSnow = 0, WSand = 0, WGrav = 0, WGrass = 0, WTall = 0, WDirt = 0, WRock = 0, Wet = 0, SlipA = 0; bool bWater = false; float Length = 0.5f; float Spin = 0.f; bool Contact = false; float Omega = 0.f, Sink = 0.f, Slip = 0.f, Peak = 0.15f, Load = 0.f, Comp = 0.f; int32 Surf = 0; float Clog = 0.f, WaterD = 0.f, VsF = 0.f, Churn = 0.f; };
	FWheelPhys Wh[4];
	struct FBodyRest { TArray<FVector> P, N, Off; TArray<int32> I; TArray<uint8> Dead; int32 Sec = 0; };   // Dead: triángulos rotos (cristal)
	// ---- daños visibles (DustlineDamage.cpp) ----
	float SndGlass = 0.f, SndCrumple = 0.f, SndClank = 0.f, LastCrumpleT = -9.f;   // eventos de sonido de destrozo
	float WheelBend[4] = {};                           // 0..1 rueda torcida por un golpe
	TArray<TWeakObjectPtr<AActor>> Debris;             // piezas sueltas con física
	UPROPERTY(Transient) TMap<int32, UMaterialInstanceDynamic*> DebrisMats;
	void OnBodyHit(const FVector& WorldP, const FVector& WorldIn, float Dv);
	void SpawnDebris(const FVector& WorldP, const FVector& Dir, int32 Kind, int32 Count, float Speed);
	void UpdateDamageFx(float Dt);
	void SmashTest();   // -bodysmash: golpes de prueba en el escaparate
	void BreakGlass(const FVector& BodyLocalCtr, float RadiusCm);
	TArray<FBodyRest> BodyRest;                       // malla de la carrocería sin abollar (para deformarla y repararla)
	struct FDent { FVector P, Dir; float Depth, Radius; };
	TArray<FDent> PendingDents; float DentCool[11] = {}; float DentSum = 0.f;
	void SnapshotBody(); void ApplyDents();
	bool TryBreakTree(const FHitResult& Hit);   // DustlineDamage.cpp
	struct FPhysSpec
	{
		float Mass, HP, FMax, VMaxGear, SpringK, SpringC, RestLen, R, Width, Inertia[3], Cd;
		float TPeak, Redline, Idle, Gears[7], Final, Low, Reverse, WheelI, EngI, BrakeT, HandT, CdA, Arb, BodyBot, BodyTop, BodyL, BodyW, IntakeZ;
		int32 NGears; bool bDiesel, bHasLow, bElectric;
	} Sp;
	float ShiftT = 0.f, GearHold = 0.f, Clutch = 1.f, StallT = 0.f; int32 SubStep = 0;
	FVector2D WaterFlow = FVector2D::ZeroVector; float WaterZ = -1e9f; bool bInWater = false, bNearWater = false;
	FVector BodyPlaneP[11], BodyPlaneN[11]; bool BodyPlane[11] = {};
	// ---- sonido, partículas y rodadas (DustlineCarFx.cpp) ----
	UPROPERTY() class UDustlineSynth* Synth = nullptr;
	UPROPERTY() UProceduralMeshComponent* FxMesh = nullptr;
	UPROPERTY() UProceduralMeshComponent* RutMesh = nullptr;
	UPROPERTY() class UMaterialInstanceDynamic* FxMat = nullptr;
	UPROPERTY(Transient) UMaterialInterface* RutMat = nullptr;
	UPROPERTY(Transient) UMaterialInterface* RutRelief = nullptr;
	struct FFxPart { FVector P, V; float Age, Life, S0, S1, Grav, Drag; FLinearColor C; };
	TArray<FFxPart> Parts;
	struct FRutPt { FVector P, N, Dir; float W, A; FLinearColor C; double T; bool bStart; float H = 2.f; };
	TArray<FRutPt> Ruts[4]; float RutT = 0.f; bool bRutDirty = false;
	float LastThr = 0.f, PrevThr = 0.f; bool bWasInWater = false;
	// ---- tracción para el HUD: patinaje por rueda y coche atascado/bloqueado (DustlineCarFx.cpp) ----
	float SlipVis[4] = {};       // 0..1 cuánto patina cada rueda (suavizado)
	float StuckT = 0.f;          // segundos acelerando sin avanzar
	int32 StuckKind = 0;         // 0 nada, 1 ruedas girando en vacío (hundido/sin agarre), 2 bloqueado (las ruedas casi no giran)
	bool bSpinning = false;      // alguna rueda patina ahora mismo
	void UpdateTraction(float Dt);
	TArray<int16> AudioDump; TSharedPtr<class FDustlineSoundGen> DumpGen;
	void InitFx();
	void UpdateFx(float Dt);
	void EmitFx(float Dt);
	void UpdateRuts(float Dt);
	void UpdateSound(float Dt);
	void WriteAudioDump();
	void ComputeSpec();
	void StepPhysics(float Dt, float Throttle, float Steer, bool bHandbrake, bool bBoost);
	void UpdateWater();
	float EngineTorque(float RpmIn) const;
	void UpdateVisuals(float Throttle);
	void UpdateCamera(float Dt);
	TSharedPtr<class SWidget> GarageWidget;
	TSharedPtr<class FDustlinePadNav> PadNav;   // mando en Taller y Ajustes
	bool bSetupDirty = false; float LastRebuild = -1.f; int32 GarageFocus = 0; float GarageOrbit = 0.5f; float OrbitSpeed = 1.f;
	FVector GarageCamPos = FVector::ZeroVector, GarageCamTgt = FVector::ZeroVector; bool bGarageCamInit = false;
	TSharedRef<class SWidget> BuildGarageWidget();
	void UpdateGarageCamera(float Dt);
	void SetGarageDof(float A);
	// cámara del taller: el jugador gira (UserYaw/UserPitch en grados) y acerca (UserZoom) sobre la vista de cada pestaña
	float UserYaw = 0.f, UserYawT = 0.f, UserPitch = 0.f, UserPitchT = 0.f, UserZoom = 1.f, UserZoomT = 1.f, GarageIdle = 9.f, GarageDofA = 0.f, FovKick = 0.f;
	float FillShown = -1.f; int32 LastGarageFocus = -1; FVector2D LastMouse = FVector2D::ZeroVector; bool bLastDrag = false;
	void UiDemo();
	void WheelTest();
	void EngineTest();
	void BodyTest();
	void CfgTest();
	void ArenaBegin(const TCHAR* Cmd);
	bool ArenaDrive(float Dt, float& Thr, float& Steer, bool& Hand);
public:
	// animaciones de montaje de piezas: la pieza vieja sale, se cambia la malla y la nueva entra
	enum class ESwap : uint8 { Idle, Out, In };
	struct FSwap { ESwap S = ESwap::Idle; float T = 0.f, D0 = 0.f, D = 0.f, Stag = 0.f; };
	FSwap SwEngine, SwWheels, SwSusp, SwModel; bool bRebuildPending = false;
	float AnimPaint = 1.f, BounceT = 9.f, XLift = 0.f;
	FLinearColor PaintFrom = FLinearColor::Black, PaintShown = FLinearColor::Black;
	FDustlineSetup LastSetup; bool bHaveLast = false;
	bool NoteSetupChange();   // true = la reconstrucción queda aplazada hasta que salgan las piezas viejas
	void StepAnims(float Dt);
	void ApplyAnims();
private:
	FString GarageReadout() const;
	FString LogLine; float LogT = 0.f; float FpsAcc = 0.f; int32 FpsN = 0;
	void BuildBody(); void BuildWheels(); void BuildSuspension(); void BuildEngine();
	void BuildShellV2(FDustlineMeshBuilder& B); void BuildBuggyBody(FDustlineMeshBuilder& B);
	void BuildGolfBody(FDustlineMeshBuilder& B);
	float BodyH() const; void BuildBodyKen();
	UMaterialInstanceDynamic* MakeMat(const TCHAR* BasePath, const FLinearColor& Color, float Metallic, float Roughness);
	UPROPERTY(Transient) TMap<int32, UMaterialInterface*> Mats;
	void RefreshMaterials();
	float GroundClearance() const;
	float GroundClearance(const FDustlineSetup& S) const;
	void ComputeKenney(); bool bKen = false; float KSx = 1, KSy = 1, KSz = 1, KBodyZ = 0;
	float FrontX() const; float RearX() const; float BodyFront() const;
	FVector WheelPos(int32 I) const;
};
