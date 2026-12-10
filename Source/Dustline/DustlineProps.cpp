#include "DustlineCar.h"
#include "DustlineWorld.h"
#include "DustlineTerrainLibrary.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace DustlineWorld;

/*
 * Obstáculos del mundo abierto, generados por celdas alrededor del coche (se crean al acercarse y se borran al alejarse):
 *  - LIGEROS (física real, etiqueta DLight): conos en fila, barriles, cajas y troncos cortos. El coche no choca contra ellos como
 *    contra una pared: TryPushLight les da un impulso con el momento que lleva el coche, el coche pierde algo de velocidad y salen volando.
 *  - SÓLIDOS (estáticos): bloques de hormigón y troncos caídos. Se tratan como cualquier otro choque (abollan, dañan, paran);
 *    un tronco bajo se puede intentar subir, un bloque o un tronco grueso hay que rodearlos.
 * Salen más cerca de las pistas de grava, donde sería normal encontrarlos.
 */
namespace
{
	constexpr float CellCm = 8000.f, SpawnR = 30000.f, KeepR = 50000.f;
	enum EProp { PCone, PBarrel, PCrate, PLog, PBlock, PTrunk };
}

static AStaticMeshActor* SpawnProp(UWorld* W, const TCHAR* Shape, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Col, float Rough, float MassKg, bool bLight)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Shape);
	if (!Mesh) return nullptr;
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Loc, Rot, P);
	if (!A) return nullptr;
	UStaticMeshComponent* Mc = A->GetStaticMeshComponent();
	Mc->SetMobility(EComponentMobility::Movable);
	Mc->SetStaticMesh(Mesh); Mc->SetWorldScale3D(Scale);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cars/M_CarGeneric.M_CarGeneric")))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, A);
		M->SetVectorParameterValue(TEXT("Color"), Col); M->SetScalarParameterValue(TEXT("Metallic"), 0.f); M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		Mc->SetMaterial(0, M);
	}
	if (bLight)
	{
		Mc->SetCollisionProfileName(TEXT("PhysicsActor"));
		Mc->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);   // las ruedas no se suben a ellos: los empuja la carrocería
		Mc->SetSimulatePhysics(true);
		Mc->SetMassOverrideInKg(NAME_None, MassKg, true);
		A->Tags.Add(TEXT("DLight"));
	}
	else { Mc->SetCollisionProfileName(TEXT("BlockAll")); A->Tags.Add(TEXT("DSolid")); }
	A->SetActorEnableCollision(true);
	return A;
}

namespace
{
	// Obstáculos de pista diseñados: composiciones con intención (puerta de rocas, chicane, jardín de rocas, paso estrecho, salto...),
	// colocadas a lo largo de las pistas con aviso previo y más difíciles cuanto más lejos del campamento.
	struct FTrailObs { FVector2D P; float Yaw; int32 Kind; int32 Seed; float Diff; FVector2D S; float SYaw; };   // S/SYaw: punto de la pista 40 m antes (para los bancos)
	TArray<FTrailObs>& TrailObstacles()
	{
		static TArray<FTrailObs> Obs; static bool bBuilt = false;
		if (bBuilt) return Obs;
		bBuilt = true;
		TArray<FString> Lines; FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectContentDir() / TEXT("Data") / TEXT("trails.txt")));
		int32 Id = 0; const FVector2D Camp(0, 0);
		for (const FString& Ln : Lines)
		{
			TArray<FString> Pts; Ln.ParseIntoArray(Pts, TEXT(";"));
			TArray<FVector2D> L;
			for (const FString& Pt : Pts) { FString A, B; if (Pt.Split(TEXT(","), &A, &B)) L.Add(FVector2D(FCString::Atof(*A), FCString::Atof(*B))); }
			if (L.Num() < 40) continue;
			FRandomStream R(1234 + Id * 77);
			double Acc = 0.0, Next = 7000.0 + R.FRand() * 2000.0;   // la primera pieza a 70-90 m
			double Total = 0.0; for (int32 i = 0; i + 1 < L.Num(); ++i) Total += FVector2D::Distance(L[i], L[i + 1]);
			int32 Last = -1;
			TArray<double> Cum; Cum.Add(0.0); for (int32 i = 0; i + 1 < L.Num(); ++i) Cum.Add(Cum.Last() + FVector2D::Distance(L[i], L[i + 1]));
			auto BackPt = [&](double Sa, FVector2D& Pp, float& Yy)   // punto y rumbo de la pista a Sa cm de recorrido
			{
				int32 j = 0; while (j + 2 < L.Num() && Cum[j + 1] < Sa) ++j;
				const double Sg = FMath::Max(Cum[j + 1] - Cum[j], 1.0); const float T = FMath::Clamp((float)((Sa - Cum[j]) / Sg), 0.f, 1.f);
				Pp = FMath::Lerp(L[j], L[j + 1], T); const FVector2D D = (L[j + 1] - L[j]).GetSafeNormal(); Yy = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
			};
			for (int32 i = 0; i + 1 < L.Num(); ++i)
			{
				const double Seg = FVector2D::Distance(L[i], L[i + 1]);
				while (Acc + Seg >= Next)
				{
					const double T = (Next - Acc) / FMath::Max(Seg, 1.0);
					const FVector2D Pt = FMath::Lerp(L[i], L[i + 1], (float)T), Dir = (L[i + 1] - L[i]).GetSafeNormal();
					if (Next < Total - 7000.0)
					{
						const float Diff = FMath::Clamp((float)(Next / 100.0) / 500.f * 0.5f + (float)(Pt.Size() / 100.0) / 600.f * 0.5f, 0.f, 1.f);   // lejos de la pista y del campamento = más duro
						int32 K; do { K = R.RandRange(0, 8); } while (K == Last || (Diff < 0.25f && (K == 2 || K == 8)));   // sin repetir y lo duro más lejos
						Last = K;
						FVector2D Sp; float Sy; BackPt(FMath::Max(Next - 4000.0, 0.0), Sp, Sy);
						Obs.Add({ Pt, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), K, Id * 1000 + Obs.Num(), Diff, Sp, Sy });
					}
					Next += 5500.0 + R.FRand() * 3000.0;   // cada 55-85 m
				}
				Acc += Seg;
			}
			++Id;
		}
		UE_LOG(LogTemp, Display, TEXT("DUSTLINE obstaculos de pista: %d"), Obs.Num());
		return Obs;
	}
	AStaticMeshActor* SpawnSolidMesh(UWorld* W, const TCHAR* Path, const FVector& Loc, const FRotator& Rot, float TargetH)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path); if (!M) return nullptr;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Loc, Rot, Sp); if (!A) return nullptr;
		UStaticMeshComponent* C = A->GetStaticMeshComponent(); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M);
		const float H = FMath::Max(M->GetBounds().BoxExtent.Z * 2.f, 1.f); const float S = TargetH / H;
		C->SetWorldScale3D(FVector(S)); C->SetCollisionProfileName(TEXT("BlockAll")); C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);   // las ruedas no trepan por la roca: solo la carrocería choca y se para en seco
		 A->Tags.Add(TEXT("DSolid")); A->SetActorEnableCollision(true);
		A->SetActorLocation(Loc + FVector(0, 0, -M->GetBounds().Origin.Z * S + M->GetBounds().BoxExtent.Z * S * 0.82f));   // hundida un poco en el suelo
		return A;
	}
}

bool ADustlineCar::GetTrailObstacle(int32 N, FVector2D& P, float& Yaw, int32& Kind, int32& Count, FVector2D* Start, float* StartYaw)
{
	TArray<FTrailObs>& Obs = TrailObstacles(); Count = Obs.Num(); if (N < 0 || N >= Obs.Num()) return false;
	P = Obs[N].P; Yaw = Obs[N].Yaw; Kind = Obs[N].Kind; if (Start) *Start = Obs[N].S; if (StartYaw) *StartYaw = Obs[N].SYaw; return true;
}

void ADustlineCar::RunObsTest(float& Throttle, float& Steer)
{
	// Conduce a ~8 km/h por la pista hacia el obstáculo -dobs=N, esquivando con un abanico de trazas, y dice si pasa, se atasca o vuelca.
	static bool bInit = false, bDone = false; static FVector2D P0, Fw; static float Yw = 0.f, T0 = 0.f, LastMoveT = 0.f, MaxRoll = 0.f; static int32 Kind = -1, N = -1; static FVector2D LastPos; static float SYaw = 0.f;
	if (bDone) { Throttle = 0.f; Steer = 0.f; return; }
	if (Clock < 4.f) { Throttle = 0.f; return; }
	if (!bInit)
	{
		bInit = true; int32 Cnt; FParse::Value(FCommandLine::Get(), TEXT("dobs="), N); FVector2D S0; if (!GetTrailObstacle(N, P0, Yw, Kind, Cnt, &S0, &SYaw)) { bDone = true; UE_LOG(LogTemp, Display, TEXT("OBS %d: no existe"), N); FPlatformMisc::RequestExit(false); return; }
		Fw = FVector2D(FMath::Cos(FMath::DegreesToRadians(Yw)), FMath::Sin(FMath::DegreesToRadians(Yw))); T0 = Clock; LastMoveT = Clock; LastPos = FVector2D(GetActorLocation());
	}
	const FVector2D L(GetActorLocation()); const FVector2D Sd(-Fw.Y, Fw.X);
	const float Along = FVector2D::DotProduct(L - P0, Fw) / 100.f, Lat = FVector2D::DotProduct(L - P0, Sd) / 100.f;
	if (Clock - T0 < 0.1f && (FMath::Abs(GetActorRotation().Roll) > 45.f || FMath::Abs(GetActorRotation().Pitch) > 45.f)) { bDone = true; UE_LOG(LogTemp, Display, TEXT("OBS %d tipo %d: COLOCACION  along=%.0f m lat=%.1f roll_max=%.0f t=0 s daño=0.00"), N, Kind, Along, Lat, FMath::Abs(GetActorRotation().Roll)); FPlatformMisc::RequestExit(false); return; }
	MaxRoll = FMath::Max(MaxRoll, FMath::Abs(GetActorRotation().Roll));
	// rumbo deseado: el de la pista, corrigiendo la desviación lateral; y el abanico elige el ángulo más despejado
	const float Prog = FMath::Clamp((Along + 40.f) / 40.f, 0.f, 1.f), Hd = SYaw + FMath::FindDeltaAngleDegrees(SYaw, Yw) * Prog;   // el rumbo pasa del de salida al del obstáculo
	const float Base = Hd - (Along > -15.f ? FMath::Clamp(Lat / 8.f, -1.f, 1.f) * 25.f : 0.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DustlineObsTest), false, this); float BestA = 0.f, BestS = -1e9f;
	for (int32 a = -40; a <= 40; a += 10)
	{
		const float Ang = FMath::DegreesToRadians(Base + a); const FVector O = GetActorLocation() + FVector(0, 0, 70), E = O + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * 1500.f;
		FHitResult H; const bool bHit = GetWorld()->LineTraceSingleByChannel(H, O, E, ECC_WorldStatic, Q);
		const float Dist = bHit ? H.Distance : 1500.f; const float Sc = FMath::Min(Dist, 1000.f) - 4.f * FMath::Abs((float)a);
		if (Sc > BestS) { BestS = Sc; BestA = (float)a; }
	}
	const float Err = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Base + BestA);
	Steer = FMath::Clamp(-Err / 22.f, -1.f, 1.f);
	Throttle = FMath::Clamp((8.f - SpeedKmh) * 0.25f, 0.f, 0.7f);
	if (FVector2D::Distance(L, LastPos) > 100.f) { LastPos = L; LastMoveT = Clock; }
	auto End = [&](const TCHAR* Res) { bDone = true; UE_LOG(LogTemp, Display, TEXT("OBS %d tipo %d: %s  along=%.0f m lat=%.1f roll_max=%.0f t=%.0f s daño=%.2f"), N, Kind, Res, Along, Lat, MaxRoll, Clock - T0, 0.f); FPlatformMisc::RequestExit(false); };
	if (Along > 30.f) End(TEXT("PASA"));
	else if (FMath::Abs(GetActorRotation().Roll) > 60.f || FMath::Abs(GetActorRotation().Pitch) > 60.f) End(TEXT("VUELCA"));
	else if (Clock - LastMoveT > 15.f) End(TEXT("ATASCADO"));
	else if (Clock - T0 > 150.f) End(TEXT("TIEMPO"));
	if (FMath::Fmod(Clock, 2.f) < 0.02f) UE_LOG(LogTemp, Display, TEXT("OBS %d: along=%.1f lat=%.1f v=%.1f roll=%.0f"), N, Along, Lat, SpeedKmh, GetActorRotation().Roll);
}

void ADustlineCar::UpdateTrailProps(const FVector& Pc)
{
	UWorld* W = GetWorld(); if (!W) return;
	TArray<FTrailObs>& Obs = TrailObstacles();
	for (auto It = TrailPropActors.CreateIterator(); It; ++It)
	{
		const FTrailObs& O = Obs[It.Key()];
		if (FVector2D::DistSquared(O.P, FVector2D(Pc.X, Pc.Y)) > KeepR * KeepR) { for (TWeakObjectPtr<AActor>& A : It.Value()) if (A.IsValid()) A->Destroy(); It.RemoveCurrent(); }
	}
	int32 Made = 0;
	for (int32 k = 0; k < Obs.Num() && Made < 2; ++k)
	{
		const FTrailObs& O = Obs[k];
		if (TrailPropActors.Contains(k) || FVector2D::DistSquared(O.P, FVector2D(Pc.X, Pc.Y)) > SpawnR * SpawnR) continue;
		float Lvl; FVector2D Flow; const float Zc = UDustlineTerrainLibrary::GetTerrainHeight(W, O.P.X, O.P.Y);
		TArray<TWeakObjectPtr<AActor>>& List = TrailPropActors.Add(k); ++Made;
		if (Zc < -1e8f || (WaterAt(O.P.X, O.P.Y, Lvl, Flow) && Lvl > Zc - 15.f)) continue;   // en vados no
		FRandomStream R(O.Seed);
		const float Yr = FMath::DegreesToRadians(O.Yaw);
		const FVector Fw(FMath::Cos(Yr), FMath::Sin(Yr), 0.f), Sd(-Fw.Y, Fw.X, 0.f);
		const float D = O.Diff;
		auto Pos = [&](float AlongM, float LatM) { return FVector2D(O.P.X + Fw.X * AlongM * 100.f + Sd.X * LatM * 100.f, O.P.Y + Fw.Y * AlongM * 100.f + Sd.Y * LatM * 100.f); };
		auto ZAt = [&](const FVector2D& P) { const float G = UDustlineTerrainLibrary::GetTerrainHeight(W, P.X, P.Y); return G > -1e8f ? G : Zc; };
		auto Add = [&](AStaticMeshActor* A) { if (A) List.Add(A); };
		static const TCHAR* Rocks[] = { TEXT("/Game/Vegetation/boulder_01/boulder_01_1k.boulder_01_1k"), TEXT("/Game/Vegetation/stone_01/stone_01_1k.stone_01_1k"), TEXT("/Game/Vegetation/rock_07/rock_07_1k.rock_07_1k") };
		auto Rock = [&](float AlongM, float LatM, float HeightM) { const FVector2D P = Pos(AlongM, LatM); Add(SpawnSolidMesh(W, Rocks[R.RandRange(0, 2)], FVector(P.X, P.Y, ZAt(P)), FRotator(0.f, R.FRand() * 360.f, 0.f), HeightM * 100.f)); };
		auto Cone = [&](float AlongM, float LatM) { const FVector2D P = Pos(AlongM, LatM); Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(P.X, P.Y, ZAt(P) + 36.f), FRotator::ZeroRotator, FVector(0.38f, 0.38f, 0.72f), FLinearColor(0.9f, 0.20f, 0.02f), 0.7f, 3.f, true)); };
		auto Barrel = [&](float AlongM, float LatM, bool bRed) { const FVector2D P = Pos(AlongM, LatM); Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(P.X, P.Y, ZAt(P) + 46.f), FRotator::ZeroRotator, FVector(0.58f, 0.58f, 0.90f), bRed ? FLinearColor(0.60f, 0.03f, 0.02f) : FLinearColor(0.02f, 0.10f, 0.45f), 0.55f, 22.f, true)); };
		auto Block = [&](float AlongM, float LatM, float YawOff) { const FVector2D P = Pos(AlongM, LatM); AStaticMeshActor* Bk = SpawnProp(W, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(P.X, P.Y, ZAt(P) + 42.f), FRotator(0.f, O.Yaw + 90.f + YawOff, 0.f), FVector(0.9f, 2.2f, 0.85f), FLinearColor(0.85f, 0.62f, 0.02f), 0.9f, 0.f, false); if (Bk) Bk->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); Add(Bk); };
		auto Sign = [&](float AlongM, float LatM) {   // cartel de aviso: poste y rombo amarillo
			const FVector2D P = Pos(AlongM, LatM);
			Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(P.X, P.Y, ZAt(P) + 90.f), FRotator(0.f, O.Yaw + 90.f, 0.f), FVector(0.06f, 0.06f, 1.8f), FLinearColor(0.15f, 0.15f, 0.15f), 0.8f, 0.f, false));
			Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(P.X, P.Y, ZAt(P) + 190.f), FRotator(0.f, O.Yaw + 90.f, 45.f), FVector(0.05f, 0.7f, 0.7f), FLinearColor(0.90f, 0.62f, 0.02f), 0.6f, 0.f, false)); };
		const float Side = R.FRand() < 0.5f ? -1.f : 1.f;
		Sign(-32.f, 4.2f);   // aviso previo, a la derecha, 32 m antes
		switch (O.Kind)
		{
		case 0:   // PUERTA DE ROCAS: dos rocas grandes y un paso; más estrecho cuanto más difícil
		{
			const float G = FMath::Lerp(3.4f, 2.5f, D);
			Rock(0.f, -(G * 0.5f + 1.1f), R.FRandRange(1.9f, 2.5f)); Rock(R.FRandRange(-1.5f, 1.5f), (G * 0.5f + 1.1f), R.FRandRange(1.9f, 2.5f));
			Rock(-3.f, -(G * 0.5f + 2.2f), 1.3f); Rock(3.f, (G * 0.5f + 2.2f), 1.3f);
			break;
		}
		case 1:   // CHICANE DE ROCAS: tres rocas alternas a ambos lados cada 13 m
		{
			for (int32 i = 0; i < 3; ++i) Rock(i * 13.f, ((i & 1) ? 1.f : -1.f) * Side * FMath::Lerp(1.5f, 2.1f, D), R.FRandRange(1.5f, 2.3f));
			break;
		}
		case 2:   // JARDÍN DE ROCAS: 7-10 rocas medianas repartidas en 30 m, hay que buscar la línea
		{
			const int32 N = 7 + (int32)(D * 3.f);
			for (int32 i = 0; i < N; ++i) Rock(-10.f + i * (30.f / N) + R.FRandRange(-1.f, 1.f), R.FRandRange(-3.2f, 3.2f), R.FRandRange(0.7f, 1.4f));
			break;
		}
		case 3:   // ESLALON DE CONOS: 8 conos alternos, 6 m entre ellos
		{
			for (int32 i = 0; i < 8; ++i) Cone(-14.f + i * 4.f, (i & 1) ? 1.6f : -1.6f);
			break;
		}
		case 4:   // MURO DE BARRILES: línea de barriles que cubre casi todo el ancho; un hueco, o se empuja de frente
		{
			const float Gap = R.FRandRange(-2.f, 2.f);
			for (int32 i = -4; i <= 4; ++i) { const float Lat = i * 0.95f; if (FMath::Abs(Lat - Gap) < 1.6f) continue; Barrel(0.f, Lat, (i & 1) != 0); Barrel(1.2f, Lat + 0.4f, (i & 1) == 0); }
			break;
		}
		case 5:   // BLOQUES TIPO JERSEY en zigzag: tres bloques alternos cada 12 m
		{
			for (int32 i = 0; i < 3; ++i) Block(i * 12.f, ((i & 1) ? 1.f : -1.f) * Side * 2.0f, 0.f);
			break;
		}
		case 6:   // TRONCO ATRAVESADO: de lado a lado, bajo (subible) y más grueso cuanto más duro
		{
			const float Th = FMath::Lerp(0.34f, 0.8f, D);
			for (int32 i = 0; i < 2; ++i) { const FVector2D P = Pos(i * 4.f, -3.5f + i * 3.5f); Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(P.X, P.Y, ZAt(P) + Th * 50.f - 4.f), FRotator(90.f, O.Yaw + 90.f + R.FRandRange(-12.f, 12.f), 0.f), FVector(Th, Th, 4.5f), FLinearColor(0.14f, 0.08f, 0.04f), 0.97f, 0.f, false)); }
			break;
		}
		case 7:   // SALTO: rampa de tablones larga, con conos a los lados
		{
			const FVector2D P = Pos(0.f, 0.f);
			Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(P.X, P.Y, ZAt(P) + 20.f), FRotator(-FMath::Lerp(9.f, 14.f, D), O.Yaw, 0.f), FVector(3.6f, 3.4f, 0.35f), FLinearColor(0.30f, 0.17f, 0.07f), 0.9f, 0.f, false));
			for (int32 i = 0; i < 3; ++i) { Cone(-6.f + i * 4.f, -2.6f); Cone(-6.f + i * 4.f, 2.6f); }
			break;
		}
		default:   // PASO ESTRECHO: dos hileras de bloques que forman un pasillo de ~3,6 m y 26 m
		{
			for (int32 i = 0; i < 5; ++i) { Block(-10.f + i * 5.f, 2.9f, 90.f); Block(-10.f + i * 5.f, -2.9f, 90.f); }
			Rock(18.f, -Side * 1.6f, 1.8f);   // y una roca justo a la salida para obligar a corregir
			break;
		}
		}
	}
}

void ADustlineCar::UpdateProps(float Dt)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("noprops")) || FParse::Param(FCommandLine::Get(), TEXT("arena")) || FParse::Param(FCommandLine::Get(), TEXT("bodytest"));
	{ static bool bRk = false; int32 Rk = 0; if (!bRk && FParse::Value(FCommandLine::Get(), TEXT("drack="), Rk)) { bRk = true; Setup.Rack = Rk; Rebuild(); } }   // pruebas: baca (0..4)
	UWorld* W = GetWorld();
	if (bOff || !W || bGarage || bShowcase || !HasData()) return;
	PropTimer -= Dt; if (PropTimer > 0.f) return;
	PropTimer = 0.4f;
	const FVector Pc = GetActorLocation();
	UpdateTrailProps(Pc);
	// borrar lo lejano
	for (auto It = PropCells.CreateIterator(); It; ++It)
	{
		const int32 Cx = (int32)(It.Key() >> 32), Cy = (int32)(It.Key() & 0xffffffff);
		const float Dx = (Cx + 0.5f) * CellCm - Pc.X, Dy = (Cy + 0.5f) * CellCm - Pc.Y;
		if (Dx * Dx + Dy * Dy > KeepR * KeepR) { for (TWeakObjectPtr<AActor>& A : It.Value()) if (A.IsValid()) A->Destroy(); It.RemoveCurrent(); }
	}
	// crear lo cercano (pocas celdas por pasada para no dar tirones)
	int32 Made = 0;
	const int32 C0x = FMath::FloorToInt((Pc.X - SpawnR) / CellCm), C1x = FMath::FloorToInt((Pc.X + SpawnR) / CellCm), C0y = FMath::FloorToInt((Pc.Y - SpawnR) / CellCm), C1y = FMath::FloorToInt((Pc.Y + SpawnR) / CellCm);
	for (int32 Cy = C0y; Cy <= C1y && Made < 2; ++Cy) for (int32 Cx = C0x; Cx <= C1x && Made < 2; ++Cx)
	{
		const int64 Key = ((int64)Cx << 32) | (uint32)Cy;
		if (PropCells.Contains(Key)) continue;
		const float Mx = (Cx + 0.5f) * CellCm, My = (Cy + 0.5f) * CellCm;
		if ((Mx - Pc.X) * (Mx - Pc.X) + (My - Pc.Y) * (My - Pc.Y) > SpawnR * SpawnR) continue;
		TArray<TWeakObjectPtr<AActor>>& List = PropCells.Add(Key); ++Made;
		FRandomStream R((int32)(Cx * 73856093 ^ Cy * 19349663 ^ 0x5bd1e995));
		// posición del grupo: dentro de la celda; más probable junto a pistas de grava
		const float X = (Cx + 0.15f + 0.7f * R.FRand()) * CellCm, Y = (Cy + 0.15f + 0.7f * R.FRand()) * CellCm;
		const float Gravel = SampleMask(X, Y).Gravel;
		static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("propsall"));   // pruebas: una agrupación en cada celda
		if (!bAll && R.FRand() > 0.22f + 0.55f * FMath::Clamp(Gravel * 2.f, 0.f, 1.f)) continue;
		if (!bAll && FVector2D(X, Y).Size() < 4000.f) { if (R.FRand() < 0.6f) continue; }
		// terreno plano y seco
		const float Z = UDustlineTerrainLibrary::GetTerrainHeight(W, X, Y);
		if (Z < -1e8f) continue;
		const float Zs[4] = { UDustlineTerrainLibrary::GetTerrainHeight(W, X + 250.f, Y), UDustlineTerrainLibrary::GetTerrainHeight(W, X - 250.f, Y), UDustlineTerrainLibrary::GetTerrainHeight(W, X, Y + 250.f), UDustlineTerrainLibrary::GetTerrainHeight(W, X, Y - 250.f) };
		bool bFlat = true; for (float Zz : Zs) bFlat &= Zz > -1e8f && FMath::Abs(Zz - Z) < 70.f;
		float Lvl; FVector2D Flow; if (!bFlat || (WaterAt(X, Y, Lvl, Flow) && Lvl > Z - 20.f)) continue;
		auto Add = [&](AStaticMeshActor* A) { if (A) List.Add(A); };
		auto ZAt = [&](float Xp, float Yp) { const float G = UDustlineTerrainLibrary::GetTerrainHeight(W, Xp, Yp); return G > -1e8f ? G : Z; };
		const float Yaw = R.FRand() * 360.f; const FVector Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)), 0.f), Side(-Dir.Y, Dir.X, 0.f);
		const float Roll = R.FRand();
		const EProp K = Roll < 0.22f ? PCone : (Roll < 0.42f ? PBarrel : (Roll < 0.60f ? PCrate : (Roll < 0.72f ? PLog : (Roll < 0.88f ? PBlock : PTrunk))));
		switch (K)
		{
		case PCone:   // fila de 4 a 7 conos en zigzag suave, como un eslalon
		{
			const int32 N = 4 + R.RandRange(0, 3);
			for (int32 i = 0; i < N; ++i)
			{
				const float Xp = X + Dir.X * i * 450.f + Side.X * ((i & 1) ? 90.f : -90.f), Yp = Y + Dir.Y * i * 450.f + Side.Y * ((i & 1) ? 90.f : -90.f);
				Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(Xp, Yp, ZAt(Xp, Yp) + 36.f), FRotator::ZeroRotator, FVector(0.38f, 0.38f, 0.72f), FLinearColor(0.9f, 0.20f, 0.02f), 0.7f, 3.f, true));
			}
			break;
		}
		case PBarrel:
		{
			const int32 N = 2 + R.RandRange(0, 2); const FLinearColor Cols[3] = { FLinearColor(0.55f, 0.03f, 0.02f), FLinearColor(0.02f, 0.10f, 0.45f), FLinearColor(0.70f, 0.50f, 0.02f) };
			const FLinearColor Cc = Cols[R.RandRange(0, 2)];
			for (int32 i = 0; i < N; ++i)
			{
				const float Xp = X + R.FRandRange(-120.f, 120.f), Yp = Y + R.FRandRange(-120.f, 120.f);
				Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(Xp, Yp, ZAt(Xp, Yp) + 46.f), FRotator::ZeroRotator, FVector(0.58f, 0.58f, 0.90f), Cc, 0.55f, 22.f, true));
			}
			break;
		}
		case PCrate:
		{
			const int32 N = 2 + R.RandRange(0, 2);
			for (int32 i = 0; i < N; ++i)
			{
				const float Xp = X + (i % 2) * 85.f + R.FRandRange(-8.f, 8.f), Yp = Y + R.FRandRange(-10.f, 10.f), Zb = ZAt(Xp, Yp);
				Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(Xp, Yp, Zb + 40.f + (i == 2 ? 82.f : 0.f)), FRotator(0.f, Yaw + R.FRandRange(-10.f, 10.f), 0.f), FVector(0.8f), FLinearColor(0.30f, 0.17f, 0.07f), 0.9f, 16.f, true));
			}
			break;
		}
		case PLog:    // dos o tres troncos cortos sueltos
		{
			const int32 N = 2 + R.RandRange(0, 1);
			for (int32 i = 0; i < N; ++i)
			{
				const float Xp = X + Side.X * i * 70.f, Yp = Y + Side.Y * i * 70.f;
				Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(Xp, Yp, ZAt(Xp, Yp) + 17.f), FRotator(90.f, Yaw, 0.f), FVector(0.34f, 0.34f, 2.2f), FLinearColor(0.18f, 0.10f, 0.05f), 0.95f, 75.f, true));
			}
			break;
		}
		case PBlock:  // dos bloques de hormigón en línea, con un hueco para pasar
		{
			for (int32 i = 0; i < 2; ++i)
			{
				const float Xp = X + Dir.X * (i ? 430.f : 0.f), Yp = Y + Dir.Y * (i ? 430.f : 0.f);
				Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(Xp, Yp, ZAt(Xp, Yp) + 45.f), FRotator(0.f, Yaw + 90.f, 0.f), FVector(1.0f, 2.4f, 0.95f), FLinearColor(0.34f, 0.34f, 0.33f), 0.95f, 0.f, false));
			}
			break;
		}
		default:      // tronco caído atravesado (grueso: no se sube)
		{
			const float Th = R.FRandRange(0.5f, 0.9f);
			Add(SpawnProp(W, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(X, Y, Z + Th * 50.f - 4.f), FRotator(90.f, Yaw, 0.f), FVector(Th, Th, R.FRandRange(5.f, 8.f)), FLinearColor(0.12f, 0.07f, 0.035f), 0.97f, 0.f, false));
			break;
		}
		}
	}
}

bool ADustlineCar::TryPushLight(const FHitResult& Hit)
{
	UPrimitiveComponent* C = Hit.GetComponent();
	if (!C || !C->IsSimulatingPhysics() || !C->GetOwner() || !C->GetOwner()->ActorHasTag(TEXT("DLight"))) return false;
	const float m = FMath::Max(C->GetMass(), 1.f);
	const FVector n = Hit.ImpactNormal;
	const float Vrel = FMath::Max(-(float)FVector::DotProduct(Vel, n), 1.2f);                // velocidad de aproximación (m/s)
	const FVector H = FVector((float)Vel.X, (float)Vel.Y, 0.f).GetSafeNormal();
	const FVector Push = (H * 0.75f - n * 0.25f).GetSafeNormal();
	const float J = m * 1.15f * Vrel;                                                          // N·s: pasa al objeto
	C->AddImpulseAtLocation(Push * J * 100.f + FVector(0.f, 0.f, m * FMath::Min(Vrel, 12.f) * 20.f), Hit.ImpactPoint);
	C->SetLinearDamping(0.6f); C->SetAngularDamping(1.2f);   // que no ruede decenas de metros   // UE usa cm: *100; y un poco hacia arriba para que vuelen/vuelquen
	Vel -= FVector(Push.X, Push.Y, 0.f) * (J / FMath::Max(Sp.Mass, 500.f)) * 0.9f;           // el coche cede algo del momento
	CamShake = FMath::Max(CamShake, FMath::Clamp(m / 120.f * Vrel / 12.f, 0.05f, 0.35f));
	const float Snd = FMath::Clamp(Vrel / 12.f, 0.15f, 0.6f);
	if (Snd > ImpactSnd) { ImpactSnd = Snd; ImpactKindSnd = C->GetOwner()->GetName().Len() > 0 && m > 50.f ? 1 : 3; }
	return true;
}

void ADustlineCar::RunScanTest(const FString& ScanK, float& Throttle, float& Steer)
{
	if (ScanK == TEXT("go")) { Throttle = 0.5f; Steer = 0.f; return; }   // solo avanzar (combinado con -dford)
		// prueba de avisos: busca en el mapa un desnivel (cliff) o una ladera transversal (side), pone el coche delante y arranca
		static bool bPlaced = false; static float TgtYaw = 0.f;
		if (!bPlaced && Clock > 3.f)
		{
			bPlaced = true; UWorld* Wd = GetWorld(); float Best = 0.f; FVector2D BP(0, 0); float BYaw = 0.f;
			auto H = [&](float X, float Y) { return UDustlineTerrainLibrary::GetTerrainHeight(Wd, X, Y); };
			for (float X = -150000.f; X <= 150000.f; X += 2500.f) for (float Y = -150000.f; Y <= 150000.f; Y += 2500.f)
			{
				const float h0 = H(X, Y); if (h0 < -1e8f) continue;
				float Lvl; FVector2D Fl; if (WaterAt(X, Y, Lvl, Fl)) continue;
				if (ScanK == TEXT("cliff"))
				{
					const float h1 = H(X + 3000.f, Y), h2 = H(X - 3000.f, Y), h3 = H(X - 6000.f, Y); if (h1 < -1e8f || h2 < -1e8f || h3 < -1e8f) continue;
					const float Drop = h0 - h1; if (Drop > Best && FMath::Abs(h2 - h0) < 300.f && FMath::Abs(h3 - h2) < 300.f) { Best = Drop; BP = FVector2D(X, Y); BYaw = 0.f; }
				}
				else
				{
					const float gx = (H(X + 300.f, Y) - H(X - 300.f, Y)) / 600.f, gy = (H(X, Y + 300.f) - H(X, Y - 300.f)) / 600.f; const float Sl = FMath::RadiansToDegrees(FMath::Atan(FMath::Sqrt(gx * gx + gy * gy)));
					if (Sl > Best && Sl < 42.f) { Best = Sl; BP = FVector2D(X, Y); BYaw = FMath::RadiansToDegrees(FMath::Atan2(gx, -gy)); }   // a lo largo de la curva de nivel
				}
			}
			TgtYaw = BYaw; FVector St(BP.X, BP.Y, 0.f); if (ScanK == TEXT("cliff")) St.X -= 3500.f;
			const float Gz = H(St.X, St.Y);
			SetActorLocationAndRotation(FVector(St.X, St.Y, Gz + ZCom + 80.f), FRotator(0.f, TgtYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics); Vel = FVector::ZeroVector; AngVel = FVector::ZeroVector;
			UE_LOG(LogTemp, Display, TEXT("SCAN %s: mejor %.1f en (%.0f, %.0f) yaw %.0f"), *ScanK, Best, St.X, St.Y, TgtYaw);
		}
		if (bPlaced) { Throttle = ScanK == TEXT("cliff") ? 1.f : 0.45f; Steer = FMath::Clamp(-FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, TgtYaw) / 25.f, -1.f, 1.f); }
}
