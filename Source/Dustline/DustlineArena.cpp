#include "DustlineCar.h"
#include "DustlineWorld.h"
#include "DustlineSettings.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"

DEFINE_LOG_CATEGORY_STATIC(LogDustlineArena, Log, All);
using namespace DustlineWorld;

/*
 * Banco de pruebas de física (-arena=SUPERFICIE): un plano enorme, llano o inclinado (-aslope=GRADOS), sobre el que el suelo
 * se fuerza a una superficie pura (con -awet, -asnow en m, -aice). Cada prueba (-atest=accel,brake,pad,drift,climb,descend)
 * se hace con una consigna fija y escribe en el log líneas "AT ..." con las magnitudes medidas, para compararlas con lo
 * que dice la teoría (a = mu*g, etc.) sin depender de lo que "parezca" al volante.
 */
namespace
{
	struct FArena
	{
		TArray<FString> Tests; int32 Idx = -1; float T0 = 0.f; bool bInit = false;
		FVector Origin; FRotator Rot; float SlopeDeg = 0.f; int32 Phase = 0;
		float Dist = 0.f, Peak = 0.f, Sum = 0.f, A = 0.f, B = 0.f, LogT = 0.f, C = 0.f, Vzp = 0.f, Pmax = 0.f; int32 N = 0, E = 0; FVector P0;
		bool bAbsOff = false, bTcOff = false;
	} GArena;
}

void ADustlineCar::ArenaBegin(const TCHAR* Cmd)
{
	FString Surf; FParse::Value(Cmd, TEXT("arena="), Surf, false);
	FTestGround& TG = TestGround(); TG.bOn = true;
	TG.Surf = FCString::IsNumeric(*Surf) ? FMath::Clamp(FCString::Atoi(*Surf), 0, (int32)SNum - 1) : 0;
	if (!FCString::IsNumeric(*Surf)) for (int32 k = 0; k < SNum; ++k) if (Surf.Equals(SurfName(k), ESearchCase::IgnoreCase)) TG.Surf = k;
	FParse::Value(Cmd, TEXT("awet="), TG.Wet); FParse::Value(Cmd, TEXT("asnow="), TG.SnowM); FParse::Value(Cmd, TEXT("aice="), TG.Ice); FParse::Value(Cmd, TEXT("atemp="), TG.TempC);
	FString L = TEXT("accel,brake,pad,drift"); FParse::Value(Cmd, TEXT("atest="), L, false); L.ParseIntoArray(GArena.Tests, TEXT(","));
	FParse::Value(Cmd, TEXT("aslope="), GArena.SlopeDeg);
	{ int32 Pr = 0; if (FParse::Value(Cmd, TEXT("apress="), Pr)) TirePress = FMath::Clamp(Pr, 0, 2); }
	{ int32 Tc = 1; if (FParse::Value(Cmd, TEXT("atc="), Tc)) GArena.bTcOff = Tc == 0; }
	{ int32 Lk = 0; if (FParse::Value(Cmd, TEXT("alock="), Lk)) bDiffLock = Lk != 0; }
	// plano: 600 x 300 m, 4 m de grueso, a 2 km por encima del mapa, con la pendiente pedida (+X sube)
	GArena.Rot = FRotator(GArena.SlopeDeg, 0.f, 0.f);
	const FVector C(0.f, 0.f, 200000.f);
	if (AStaticMeshActor* Plane = GetWorld()->SpawnActor<AStaticMeshActor>(C, GArena.Rot))
	{
		Plane->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Plane->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Plane->GetStaticMeshComponent()->SetWorldScale3D(FVector(600.f, 300.f, 4.f));
		Plane->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		Plane->GetStaticMeshComponent()->SetVisibility(false);
	}
	if (GArena.Tests.Contains(TEXT("bump")))
	{
		// tablones de 6 cm (tipo "washboard", cada 4 m) entre x=-130 m y -106 m, y un resalto de 12 cm al final
		auto Plank = [&](float X, float DepthM, float HeightCm)
		{
			if (AStaticMeshActor* Pk = GetWorld()->SpawnActor<AStaticMeshActor>(C + FVector(X, 0.f, 200.f + HeightCm * 0.5f), FRotator::ZeroRotator))
			{
				Pk->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Pk->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Pk->GetStaticMeshComponent()->SetWorldScale3D(FVector(DepthM, 8.f, HeightCm / 100.f));
				Pk->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
				Pk->GetStaticMeshComponent()->SetVisibility(false);
			}
		};
		for (int32 k = 0; k < 7; ++k) Plank(-13000.f + k * 400.f, 0.3f, 6.f);
		Plank(-10400.f, 0.4f, 12.f);
	}
	if (GArena.Tests.Contains(TEXT("jump")))
	{
		// rampa de 6 m a 15° (0,8 m de altura) en x=-90 m: el coche la toma a V0 km/h, vuela y aterriza en el plano
		float RampDeg = 15.f; FParse::Value(Cmd, TEXT("aramp="), RampDeg);
		const float Th = FMath::DegreesToRadians(RampDeg), Len = 600.f;
		if (AStaticMeshActor* Rp = GetWorld()->SpawnActor<AStaticMeshActor>(C + FVector(-9000.f + Len * 0.5f * FMath::Cos(Th) + 15.f * FMath::Sin(Th), 0.f, 200.f + Len * 0.5f * FMath::Sin(Th) - 15.f * FMath::Cos(Th)), FRotator(RampDeg, 0.f, 0.f)))
		{
			Rp->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Rp->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Rp->GetStaticMeshComponent()->SetWorldScale3D(FVector(Len / 100.f, 8.f, 0.3f));
			Rp->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
			Rp->GetStaticMeshComponent()->SetVisibility(false);
		}
	}
	GArena.Origin = C + GArena.Rot.RotateVector(FVector(-15000.f, 0.f, 200.f + ZCom + 22.f));
	SetActorLocationAndRotation(GArena.Origin, GArena.Rot, false, nullptr, ETeleportType::TeleportPhysics);
	UE_LOG(LogDustlineArena, Display, TEXT("AT inicio: superficie=%s pend=%.1f° wet=%.2f nieve=%.2f m neumático=%d tracción=%d masa=%.0f"), SurfName(TG.Surf), GArena.SlopeDeg, TG.Wet, TG.SnowM, Setup.TireType, Setup.Drive, Sp.Mass);
}

bool ADustlineCar::ArenaDrive(float Dt, float& Thr, float& Steer, bool& Hand)
{
	const float T = Clock - 2.5f;   // da tiempo a que el coche se asiente
	if (T < 0.f) return true;
	FDustlineSettings::Get().bAbs = !GArena.bAbsOff;
	if (GArena.bTcOff) FDustlineSettings::Get().bTc = false;
	const float Kmh = SpeedKmh, Vl = (float)FVector::DotProduct(Vel, GetActorForwardVector());
	auto Reset = [&](float Yaw = 0.f)
	{
		SetActorLocationAndRotation(GArena.Origin, GArena.Rot + FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Vel = FVector::ZeroVector; AngVel = FVector::ZeroVector;
		for (FWheelPhys& W : Wh) { W.Omega = 0.f; W.Sink = 0.f; W.VsF = 0.f; W.Clog = 0.f; }
		Gear = 1; Rpm = Sp.Idle; bStalled = false; TcCut = 1.f; TurboSpool = 0.f; ShiftT = 0.f; GearHold = 0.f; SteerAngle = 0.f;
		GArena.Dist = GArena.Peak = GArena.Sum = GArena.A = GArena.B = GArena.C = GArena.Vzp = GArena.Pmax = 0.f; GArena.N = GArena.E = 0; GArena.Phase = 0; GArena.T0 = Clock; GArena.P0 = GetActorLocation();
	};
	if (!GArena.bInit) { GArena.bInit = true; GArena.Idx = 0; Reset(); }
	if (GArena.Idx >= GArena.Tests.Num()) { UE_LOG(LogDustlineArena, Display, TEXT("AT FIN")); FPlatformMisc::RequestExit(false); return true; }
	const FString& Name = GArena.Tests[GArena.Idx];
	const float Tt = Clock - GArena.T0;
	auto Next = [&]() { ++GArena.Idx; if (GArena.Idx < GArena.Tests.Num()) Reset(); };
	const float Beta = FMath::RadiansToDegrees(FMath::Atan2(-(float)FVector::DotProduct(Vel, GetActorRightVector()), FMath::Max(FMath::Abs(Vl), 0.5f)));
	const float Yawr = (float)FVector::DotProduct(AngVel, GetActorUpVector());
	const float MaxSl = FMath::Max(FMath::Max(FMath::Abs(Wh[0].Slip), FMath::Abs(Wh[1].Slip)), FMath::Max(FMath::Abs(Wh[2].Slip), FMath::Abs(Wh[3].Slip)));
	auto Cruise = [&](float Target) { return FMath::Clamp((Target - Kmh) * 0.15f, 0.f, 1.f); };
	const float Pit = GetActorRotation().Pitch;

	if (Name == TEXT("accel"))
	{
		Thr = 1.f;
		GArena.Peak = FMath::Max(GArena.Peak, MaxSl); if (Kmh > 8.f) GArena.Sum = FMath::Max(GArena.Sum, FMath::Abs(Beta));
		if (GArena.A == 0.f && Kmh >= 30.f) { GArena.A = Tt; }
		if (GArena.B == 0.f && Kmh >= 60.f) { GArena.B = Tt; }
		if (Tt > 10.f) { UE_LOG(LogDustlineArena, Display, TEXT("AT accel: 0-30=%.2fs 0-60=%.2fs v10s=%.0f km/h patinaje máx=%.2f marcha=%d recorrido=%.0f m batido=%.2f hundim=%.2f celdas=%d presion=%d deriva máx=%.0f°"), GArena.A, GArena.B, Kmh, GArena.Peak, Gear, (GetActorLocation() - GArena.P0).Size() / 100.f, MaxChurn(), MaxSinkM(), ChurnCells(), TirePress, GArena.Sum); Next(); }
	}
	else if (Name == TEXT("brake") || Name == TEXT("brakenoabs"))
	{
		GArena.bAbsOff = Name == TEXT("brakenoabs");
		float V0 = 70.f; FParse::Value(FCommandLine::Get(), TEXT("av0="), V0);
		if (GArena.Phase == 0) { Thr = Cruise(V0); if (Kmh > V0 - 3.f && Tt > 3.f) { GArena.Phase = 1; GArena.A = Kmh; GArena.B = Tt; GArena.P0 = GetActorLocation(); GArena.Peak = 0.f; } }
		else
		{
			Thr = -1.f; GArena.Peak = FMath::Max(GArena.Peak, MaxSl);
			GArena.LogT += Dt; if (GArena.LogT > 0.5f) { GArena.LogT = 0.f; UE_LOG(LogDustlineArena, Display, TEXT("AT brake t=%.1f v=%.0f vl=%.1f marcha=%d om=%.1f/%.1f/%.1f/%.1f slip=%.2f/%.2f cont=%d%d%d%d"), Tt - GArena.B, Kmh, Vl, Gear, Wh[0].Omega, Wh[1].Omega, Wh[2].Omega, Wh[3].Omega, Wh[0].Slip, Wh[2].Slip, Wh[0].Contact, Wh[1].Contact, Wh[2].Contact, Wh[3].Contact); }
			if (Kmh < 2.f || Tt - GArena.B > 14.f)
			{
				const float D = (GetActorLocation() - GArena.P0).Size() / 100.f, V = GArena.A / 3.6f;
				UE_LOG(LogDustlineArena, Display, TEXT("AT %s: de %.0f km/h en %.1f m, %.1f s -> decel media %.2f g  (slip máx %.2f)"), *Name, GArena.A, D, Tt - GArena.B, V * V / (2.f * D) / 9.81f, GArena.Peak);
				GArena.bAbsOff = false; Next();
			}
		}
	}
	else if (Name == TEXT("coast"))
	{
		// inercia en punto muerto desde 100 km/h: descuenta el aire y deja la resistencia a la rodadura como fracción del peso
		float V0 = 100.f; FParse::Value(FCommandLine::Get(), TEXT("av0="), V0);
		if (GArena.Phase == 0) { Thr = Cruise(V0 + 8.f); if (Kmh > V0 + 2.f && Tt > 3.f) { GArena.Phase = 1; GArena.B = Tt; GArena.A = Vl; GArena.Sum = 0.f; GArena.N = 0; } }
		else
		{
			Thr = 0.f; Gear = 0; Rpm = Sp.Idle;
			const float Ts = Tt - GArena.B;
			if (Ts > 3.f) { GArena.Sum += Vl; ++GArena.N; }
			if (Ts > 4.f)
			{
				const float V1 = Vl, Vm = 0.5f * (GArena.A + V1), Dv = GArena.A - V1, Dt_ = Ts;
				const float A = Dv / Dt_ * (float)Sp.Mass, Aero = 0.6f * Sp.CdA * Vm * Vm, Roll = (A - Aero) / ((float)Sp.Mass * 9.81f);
				UE_LOG(LogDustlineArena, Display, TEXT("AT coast: %.0f -> %.0f km/h en %.1f s, decel %.3f m/s2, aire %.0f N, rodadura %.4f del peso (%.0f N)"), GArena.A * 3.6f, V1 * 3.6f, Dt_, Dv / Dt_, Aero, Roll, A - Aero);
				Next();
			}
		}
	}
	else if (Name == TEXT("bump"))
	{
		// pasa a V0 km/h (por defecto 30) sobre el washboard y el resalto; mide pico y RMS de la aceleración vertical, el cabeceo y la carga mínima de rueda
		float V0 = 30.f; FParse::Value(FCommandLine::Get(), TEXT("av0="), V0);
		Thr = Cruise(V0);
		const float X = GetActorLocation().X - GArena.Origin.X, Az = GArena.N > 0 ? (float)(Vel.Z - GArena.A) / FMath::Max(Dt, 1e-4f) / 9.81f : 0.f;   // Vel en m/s
		GArena.A = (float)Vel.Z;
		const bool bZone = X > 1800.f && X < 4800.f;
		if (bZone)
		{
			++GArena.N; GArena.Peak = FMath::Max(GArena.Peak, FMath::Abs(Az)); GArena.Sum += Az * Az;
			float Lmin = 1e9f; for (const FWheelPhys& W : Wh) Lmin = FMath::Min(Lmin, W.Load);
			GArena.B = GArena.N == 1 ? Lmin : FMath::Min(GArena.B, Lmin);
			GArena.LogT = FMath::Max(GArena.LogT, FMath::Abs(Pit));
		}
		else if (GArena.N > 0 && X >= 4800.f)
		{
			UE_LOG(LogDustlineArena, Display, TEXT("AT bump a %.0f km/h: pico az=%.2f g, rms=%.2f g, cabeceo máx=%.1f°, carga mínima de rueda=%.0f N, muestras=%d"), V0, GArena.Peak, FMath::Sqrt(GArena.Sum / GArena.N), GArena.LogT, GArena.B, GArena.N);
			Next();
		}
		if (Tt > 40.f) { UE_LOG(LogDustlineArena, Display, TEXT("AT bump: tiempo agotado (X=%.0f cm)"), X); Next(); }
	}
	else if (Name == TEXT("jump"))
	{
		// salto desde rampa: vuelo, aterrizaje (pico de aceleración vertical, topes de suspensión) y rebotes posteriores
		float V0 = 50.f; FParse::Value(FCommandLine::Get(), TEXT("av0="), V0);
		const float X = GetActorLocation().X - GArena.Origin.X + 15000.f - 9000.f - 6000.f;   // X relativo al plano; la rampa empieza en -9000
		int32 Nc = 0; float Lmin = 1e9f, Ld = 0.f; for (const FWheelPhys& W : Wh) { Nc += W.Contact ? 1 : 0; Lmin = FMath::Min(Lmin, W.Length); Ld += W.Load; }
		const float Az = Ld / ((float)Sp.Mass * 9.81f);   // carga total de las ruedas en g (1 = en reposo)
		if (GArena.Phase == 0)
		{
			Thr = Cruise(V0);
			if (X > -8700.f && Nc == 0 && Tt > 2.f) { GArena.Phase = 1; GArena.B = Tt; GArena.A = Kmh; GArena.Pmax = 0.f; }
		}
		else if (GArena.Phase == 1)
		{
			Thr = 0.f; GArena.Pmax = FMath::Max(GArena.Pmax, FMath::Abs(Pit));
			if (Nc >= 2) { GArena.Phase = 2; GArena.C = Tt; GArena.Peak = 0.f; GArena.N = 0; GArena.E = 0; GArena.Sum = 1e9f; GArena.LogT = 0.f; }
		}
		else
		{
			Thr = 0.f; const float Ts = Tt - GArena.C;
			if (Ts > 0.05f) { GArena.Peak = FMath::Max(GArena.Peak, FMath::Abs(Az)); }
			GArena.Sum = FMath::Min(GArena.Sum, Lmin); GArena.Pmax = FMath::Max(GArena.Pmax, FMath::Abs(Pit));
			if (Nc <= 1 && !GArena.E) { ++GArena.N; GArena.E = 1; } else if (Nc >= 3) GArena.E = 0;
			if (FMath::Abs((float)Vel.Z) > 0.4f) GArena.LogT = Ts;
			if (Ts > 4.f)
			{
				UE_LOG(LogDustlineArena, Display, TEXT("AT jump desde %.0f km/h: vuelo=%.2f s, carga máx. de ruedas=%.1f g, longitud mín. de suspensión=%.0f cm (reposo %.0f), rebotes=%d, cabeceo máx=%.0f°, asentado a los %.1f s"), GArena.A, GArena.C - GArena.B, GArena.Peak, GArena.Sum * 100.f, Sp.RestLen * 100.f, GArena.N, GArena.Pmax, GArena.LogT);
				Next();
			}
		}
		if (Tt > 30.f && GArena.Phase < 2) { UE_LOG(LogDustlineArena, Display, TEXT("AT jump: sin despegue (X=%.0f cm, fase %d)"), X, GArena.Phase); Next(); }
	}
	else if (Name == TEXT("pad"))
	{
		// círculo a tope de volante a velocidades crecientes; mide la aceleración lateral y el ángulo de deriva
		static const float Sp_[4] = { 15.f, 25.f, 35.f, 50.f };
		const float Target = Sp_[FMath::Clamp(GArena.Phase, 0, 3)];
		Steer = 1.f; Thr = Cruise(Target);
		const float Ay = FMath::Abs(Yawr) * Vel.Size() / 9.81f;
		if (Tt - GArena.B > 3.f) { GArena.Sum = FMath::Max(GArena.Sum, Ay); GArena.Peak = FMath::Max(GArena.Peak, FMath::Abs(Beta)); }
		if (Tt - GArena.B > 6.f)
		{
			UE_LOG(LogDustlineArena, Display, TEXT("AT pad objetivo %.0f km/h: v=%.0f ay máx=%.2f g, deriva máx=%.0f°, radio=%.1f m"), Target, Kmh, GArena.Sum, GArena.Peak, Vel.Size() / FMath::Max(FMath::Abs(Yawr), 0.01f));
			GArena.Sum = GArena.Peak = 0.f; GArena.B = Tt; ++GArena.Phase;
			if (GArena.Phase > 3) Next();
		}
	}
	else if (Name == TEXT("drift"))
	{
		// 60 km/h recto; giro brusco a la derecha con freno de mano 0,7 s; luego contravolante simple y gas
		float V0 = 55.f; FParse::Value(FCommandLine::Get(), TEXT("av0="), V0);
		if (GArena.Phase == 0) { Thr = Cruise(V0); if (Kmh > V0 - 3.f && Tt > 3.f) { GArena.Phase = 1; GArena.B = Tt; GArena.LogT = 0.f; } }
		else
		{
			const float Ts = Tt - GArena.B; GArena.LogT += Dt;
			if (Ts < 0.8f) { Steer = -0.8f; Hand = Ts > 0.1f; Thr = 0.5f; }
			else { Steer = FMath::Clamp(-Beta * 0.04f, -1.f, 1.f) * -1.f; Thr = Ts < 2.5f ? 0.7f : 0.3f; }   // contravolante hacia el lado de la deriva
			if (GArena.LogT > 0.25f) { GArena.LogT = 0.f; UE_LOG(LogDustlineArena, Display, TEXT("AT drift ts=%.2f v=%.0f deriva=%.0f° guiñada=%.0f°/s volante=%.2f mano=%d slipTr=%.2f/%.2f"), Ts, Kmh, Beta, FMath::RadiansToDegrees(Yawr), Steer, Hand ? 1 : 0, Wh[2].Slip, Wh[3].Slip); }
			if (Ts > 6.f) Next();
		}
	}
	else if (Name == TEXT("climb"))
	{
		Thr = 1.f; GArena.Peak = FMath::Max(GArena.Peak, MaxSl);
		GArena.LogT += Dt;
		if (GArena.LogT > 1.f) { GArena.LogT = 0.f; UE_LOG(LogDustlineArena, Display, TEXT("AT climb t=%.0f v=%.1f km/h marcha=%d rpm=%.0f patinaje=%.2f pitch=%.1f cargas=%.0f/%.0f/%.0f/%.0f"), Tt, Kmh, Gear, Rpm, MaxSl, Pit, Wh[0].Load, Wh[1].Load, Wh[2].Load, Wh[3].Load); }
		if (Tt > 12.f) { UE_LOG(LogDustlineArena, Display, TEXT("AT climb FIN: subida %.0f m en 12 s, v final %.1f km/h"), (GetActorLocation() - GArena.P0).Size() / 100.f, Kmh); Next(); }
	}
	else if (Name == TEXT("descend"))
	{
		// bajando por la pendiente: 0-6 s sin tocar nada (retención del motor), luego frenada a fondo
		if (GArena.Phase == 0) { if (Tt > 8.f) { GArena.Phase = 1; GArena.A = Kmh; GArena.B = Tt; GArena.P0 = GetActorLocation(); } }
		else { Thr = -1.f; GArena.Peak = FMath::Max(GArena.Peak, MaxSl); }
		GArena.LogT += Dt;
		if (GArena.LogT > 1.f) { GArena.LogT = 0.f; UE_LOG(LogDustlineArena, Display, TEXT("AT descend t=%.0f fase=%d v=%.1f km/h marcha=%d rpm=%.0f patinaje=%.2f"), Tt, GArena.Phase, Kmh, Gear, Rpm, MaxSl); }
		if (GArena.Phase == 1 && (Kmh < 2.f || Tt - GArena.B > 12.f)) { UE_LOG(LogDustlineArena, Display, TEXT("AT descend frenada a fondo desde %.0f km/h: %.1f m, %.1f s, v final %.1f"), GArena.A, (GetActorLocation() - GArena.P0).Size() / 100.f, Tt - GArena.B, Kmh); Next(); }
	}
	else if (Name == TEXT("winch"))
	{
		// coche con el freno de mano puesto (como atascado) tirando de un anclaje a 18 m: ¿lo arrastra el cabrestante?
		Hand = true; Thr = 0.f;
		if (GArena.Phase == 0 && Tt > 0.5f)
		{
			if (AStaticMeshActor* Post = GetWorld()->SpawnActor<AStaticMeshActor>(GArena.Origin + GArena.Rot.RotateVector(FVector(1800.f, 0.f, 150.f)), GArena.Rot))
			{
				Post->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Post->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Post->GetStaticMeshComponent()->SetWorldScale3D(FVector(1.f, 1.f, 3.f));
				Post->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
			}
			GArena.Phase = 1; GArena.P0 = GetActorLocation(); GArena.B = Tt;
			if (!bWinch) WinchToggle();
			WinchReel = 1.f;
		}
		GArena.LogT += Dt;
		if (GArena.Phase == 1 && GArena.LogT > 2.f) { GArena.LogT = 0.f; UE_LOG(LogDustlineArena, Display, TEXT("AT winch t=%.0f enganchado=%d tension=%.1f kN largo=%.1f m avance=%.1f m v=%.1f km/h"), Tt - GArena.B, bWinch ? 1 : 0, WinchTension / 1000.f, WinchLen, (GetActorLocation() - GArena.P0).Size() / 100.f, Kmh); }
		if (GArena.Phase == 1 && Tt - GArena.B > 14.f) { UE_LOG(LogDustlineArena, Display, TEXT("AT winch FIN: avance %.1f m en 14 s"), (GetActorLocation() - GArena.P0).Size() / 100.f); WinchReel = 0.f; bWinch = false; Next(); }
	}
	else if (Name == TEXT("escape"))
	{
		// atasco: 8 s de gas a fondo (se cava), luego marcha atrás 12 s; mide cuánto retrocede (¿hay salida?)
		float Tmax = 8.f; FParse::Value(FCommandLine::Get(), TEXT("aescdig="), Tmax);
		if (GArena.Phase == 0) { Thr = 1.f; if (Tt > Tmax) { GArena.Phase = 1; GArena.B = Tt; GArena.P0 = GetActorLocation(); UE_LOG(LogDustlineArena, Display, TEXT("AT escape: tras cavar v=%.1f km/h batido=%.2f hundim=%.2f"), Kmh, MaxChurn(), MaxSinkM()); } }
		else
		{
			Thr = -1.f; const float Back = (float)FVector::DotProduct((GetActorLocation() - GArena.P0), -GetActorForwardVector());
			GArena.LogT += Dt; if (GArena.LogT > 3.f) { GArena.LogT = 0.f; UE_LOG(LogDustlineArena, Display, TEXT("AT escape marcha atrás t=%.0f retroceso=%.1f m v=%.1f km/h marcha=%d patinaje=%.2f"), Tt - GArena.B, Back / 100.f, Kmh, Gear, MaxSl); }
			if (Tt - GArena.B > 12.f) { UE_LOG(LogDustlineArena, Display, TEXT("AT escape FIN: retroceso %.1f m en 12 s"), (GetActorLocation() - GArena.P0).Size() / 100.f); Next(); }
		}
	}
	else Next();
	return true;
}
