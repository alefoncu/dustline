#include "DustlineTerrainLibrary.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Algo/Sort.h"
#include "Algo/Reverse.h"
#include "ImageUtils.h"
#include "Async/ParallelFor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#if WITH_EDITOR
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogDustlineTerrain, Log, All);

namespace
{
	TArray<float> GHeightCm; int32 GSize = 0; float GXYScale = 100.f; FVector GOrigin = FVector::ZeroVector;
	FORCEINLINE float Hash2(int32 X, int32 Y, uint32 Seed)
	{
		uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u + Seed * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H = H ^ (H >> 16);
		return (float)(H & 0xFFFFFF) / (float)0x1000000;
	}
	float VNoise(float X, float Y, uint32 Seed)
	{
		const float Xi = FMath::FloorToFloat(X), Yi = FMath::FloorToFloat(Y);
		const float Fx = X - Xi, Fy = Y - Yi;
		const int32 Ix = (int32)Xi, Iy = (int32)Yi;
		const float U = Fx * Fx * Fx * (Fx * (Fx * 6 - 15) + 10);
		const float V = Fy * Fy * Fy * (Fy * (Fy * 6 - 15) + 10);
		const float A = Hash2(Ix, Iy, Seed), B = Hash2(Ix + 1, Iy, Seed), C = Hash2(Ix, Iy + 1, Seed), D = Hash2(Ix + 1, Iy + 1, Seed);
		return A + (B - A) * U + (C - A) * V + (A - B - C + D) * U * V;
	}
	float Fbm(float X, float Y, int32 Oct, uint32 Seed)
	{
		float Amp = 0.5f, Freq = 1.f, Sum = 0.f, Norm = 0.f;
		for (int32 i = 0; i < Oct; ++i)
		{
			Sum += Amp * VNoise(X * Freq, Y * Freq, Seed + i * 7919u);
			Norm += Amp; Amp *= 0.5f; Freq *= 2.03f;
		}
		return Sum / Norm;
	}
	FORCEINLINE float SmoothStep(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f);
		return T * T * (3 - 2 * T);
	}

	// Particle-based hydraulic erosion on a heightfield normalised to roughly 0..1.
	void Erode(TArray<float>& H, int32 N, int32 Droplets, uint32 Seed)
	{
		FRandomStream Rng(Seed);
		const float Inertia = 0.05f, Capacity = 4.f, MinSlope = 0.01f, Deposit = 0.3f, Erosion = 0.3f, Evap = 0.01f, Grav = 4.f;
		const int32 MaxLife = 40, R = 3;
		TArray<float> Brush; TArray<int32> BrushOff; TArray<FIntPoint> BrushPts;
		float WSum = 0;
		for (int32 y = -R; y <= R; ++y) for (int32 x = -R; x <= R; ++x)
		{
			const float D = FMath::Sqrt((float)(x * x + y * y));
			if (D < R) { const float W = R - D; BrushPts.Add({x, y}); Brush.Add(W); WSum += W; }
		}
		for (float& W : Brush) W /= WSum;

		auto HeightGrad = [&](float PX, float PY, float& OutH, float& GX, float& GY)
		{
			const int32 X = (int32)PX, Y = (int32)PY;
			const float U = PX - X, V = PY - Y;
			const int32 I = Y * N + X;
			const float A = H[I], B = H[I + 1], C = H[I + N], D = H[I + N + 1];
			GX = (B - A) * (1 - V) + (D - C) * V;
			GY = (C - A) * (1 - U) + (D - B) * U;
			OutH = A * (1 - U) * (1 - V) + B * U * (1 - V) + C * (1 - U) * V + D * U * V;
		};

		for (int32 Drop = 0; Drop < Droplets; ++Drop)
		{
			float PX = Rng.FRandRange(2, N - 3), PY = Rng.FRandRange(2, N - 3);
			float DX = 0, DY = 0, Speed = 1, Water = 1, Sed = 0;
			for (int32 Life = 0; Life < MaxLife; ++Life)
			{
				const int32 NX = (int32)PX, NY = (int32)PY;
				if (NX < R + 1 || NX >= N - R - 2 || NY < R + 1 || NY >= N - R - 2) break;
				float Hh, GX, GY; HeightGrad(PX, PY, Hh, GX, GY);
				DX = DX * Inertia - GX * (1 - Inertia);
				DY = DY * Inertia - GY * (1 - Inertia);
				const float Len = FMath::Sqrt(DX * DX + DY * DY);
				if (Len < 1e-6f) break;
				DX /= Len; DY /= Len;
				PX += DX; PY += DY;
				if ((int32)PX < 1 || (int32)PX >= N - 2 || (int32)PY < 1 || (int32)PY >= N - 2) break;
				float NewH, G2X, G2Y; HeightGrad(PX, PY, NewH, G2X, G2Y);
				const float DH = NewH - Hh;
				const float Cap = FMath::Max(-DH * Speed * Water * Capacity, MinSlope);
				if (Sed > Cap || DH > 0)
				{
					const float Amt = (DH > 0) ? FMath::Min(DH, Sed) : (Sed - Cap) * Deposit;
					Sed -= Amt;
					const int32 I = NY * N + NX; const float U = PX - NX - 0 , V = PY - NY;
					(void)U; (void)V;
					H[I] += Amt * 0.25f; H[I + 1] += Amt * 0.25f; H[I + N] += Amt * 0.25f; H[I + N + 1] += Amt * 0.25f;
				}
				else
				{
					const float Amt = FMath::Min((Cap - Sed) * Erosion, -DH);
					for (int32 k = 0; k < BrushPts.Num(); ++k)
					{
						const int32 X = NX + BrushPts[k].X, Y = NY + BrushPts[k].Y;
						const float W = Amt * Brush[k];
						H[Y * N + X] -= FMath::Min(H[Y * N + X], W);
						Sed += FMath::Min(H[Y * N + X] + W, W) * 0.0f; // sediment accounted below
					}
					Sed += Amt;
				}
				Speed = FMath::Sqrt(FMath::Max(0.f, Speed * Speed - DH * Grav));
				Water *= (1 - Evap);
			}
		}
	}
}

namespace
{
	// Agua horneada (en la misma rejilla que el terreno): nivel del agua (cm, -1e9 = seco), corriente (m/s) y distancia al agua (m)
	TArray<float> GWaterCm, GFlowX, GFlowY, GWaterDistM;

	/** Hidrología sobre la rejilla en metros: relleno de cuencas (priority-flood), acumulación de caudal D8,
	 *  ríos excavados con cauce y orillas, y lagos de montaña en las cuencas cerradas. El mar (z<0) lo pone el plano de agua. */
	void Hydrology(TArray<float>& Hm, int32 N, float CellM)
	{
		const int32 NN = N * N;
		const int32 DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
		const float DL[8] = { 1, 1, 1, 1, 1.4142f, 1.4142f, 1.4142f, 1.4142f };
		// 1) relleno de depresiones
		TArray<float> F = Hm; TArray<uint8> Done; Done.SetNumZeroed(NN);
		struct FQ { float H; int32 I; bool operator<(const FQ& O) const { return H < O.H; } };
		TArray<FQ> Heap; Heap.Reserve(NN / 4);
		for (int32 i = 0; i < NN; ++i)
		{
			const int32 x = i % N, y = i / N;
			if (x == 0 || y == 0 || x == N - 1 || y == N - 1 || Hm[i] < 0.f) { F[i] = FMath::Max(Hm[i], 0.f); Done[i] = 1; Heap.HeapPush({ F[i], i }); }
		}
		while (Heap.Num())
		{
			FQ Q; Heap.HeapPop(Q, EAllowShrinking::No);
			const int32 x = Q.I % N, y = Q.I / N;
			for (int32 k = 0; k < 8; ++k)
			{
				const int32 xx = x + DX[k], yy = y + DY[k];
				if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
				const int32 j = yy * N + xx; if (Done[j]) continue;
				Done[j] = 1; F[j] = FMath::Max(Hm[j], F[Q.I] + 1e-4f * DL[k]); Heap.HeapPush({ F[j], j });
			}
		}
		// 2) dirección de flujo y acumulación
		TArray<int32> Down; Down.Init(-1, NN);
		for (int32 i = 0; i < NN; ++i)
		{
			const int32 x = i % N, y = i / N; float BestD = 0.f; int32 B = -1;
			for (int32 k = 0; k < 8; ++k)
			{
				const int32 xx = x + DX[k], yy = y + DY[k];
				if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
				const float D = (F[i] - F[yy * N + xx]) / DL[k];
				if (D > BestD) { BestD = D; B = yy * N + xx; }
			}
			Down[i] = B;
		}
		TArray<int32> Order; Order.SetNumUninitialized(NN); for (int32 i = 0; i < NN; ++i) Order[i] = i;
		Algo::Sort(Order, [&F](int32 A, int32 B) { return F[A] > F[B]; });
		TArray<float> Acc; Acc.Init(1.f, NN);
		for (int32 i : Order) if (Down[i] >= 0) Acc[Down[i]] += Acc[i];

		GWaterCm.Init(-1e9f, NN); GFlowX.Init(0.f, NN); GFlowY.Init(0.f, NN);
		TArray<float> BestAcc; BestAcc.Init(0.f, NN);
		// 3) lagos: cuencas rellenas de al menos ~0,6 m de fondo y 60 celdas
		{
			TArray<uint8> Lake; Lake.SetNumZeroed(NN);
			for (int32 i = 0; i < NN; ++i) if (Hm[i] >= 0.f && F[i] - Hm[i] > 0.2f) Lake[i] = 1;
			TArray<int32> Stack, Comp; int32 NumLakes = 0;
			for (int32 s = 0; s < NN; ++s)
			{
				if (Lake[s] != 1) continue;
				Comp.Reset(); Stack.Reset(); Stack.Add(s); Lake[s] = 2; float MaxD = 0.f;
				while (Stack.Num())
				{
					const int32 c = Stack.Pop(EAllowShrinking::No); Comp.Add(c); MaxD = FMath::Max(MaxD, F[c] - Hm[c]);
					const int32 x = c % N, y = c / N;
					for (int32 k = 0; k < 4; ++k)
					{
						const int32 xx = x + DX[k], yy = y + DY[k];
						if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
						const int32 j = yy * N + xx; if (Lake[j] == 1) { Lake[j] = 2; Stack.Add(j); }
					}
				}
				// el lago solo ocupa el fondo de la cuenca (no se rellena hasta el collado): profundidad según su tamaño
				if (Comp.Num() >= 200 && MaxD >= 0.6f)
				{
					float Hmin = 1e9f; for (int32 c : Comp) Hmin = FMath::Min(Hmin, Hm[c]);
					const float Level = Hmin + FMath::Min(MaxD, 1.2f + 0.6f * FMath::LogX(10.f, (float)Comp.Num()));
					int32 Cells = 0;
					for (int32 c : Comp) if (Hm[c] < Level - 0.05f) { GWaterCm[c] = Level * 100.f; ++Cells; }
					if (Cells > 0) ++NumLakes;
				}
			}
			UE_LOG(LogDustlineTerrain, Display, TEXT("Lakes: %d"), NumLakes);
		}
		// 4) ríos: cauce con forma de U, orillas en talud y nivel de agua algo por debajo del terreno original
		const float A0 = 2500.f;
		TArray<float> Carved = Hm; int32 RiverCells = 0;
		for (int32 c = 0; c < NN; ++c)
		{
			if (Acc[c] < A0 || Hm[c] < 0.f || GWaterCm[c] > -1e8f) continue;
			if (F[c] - Hm[c] > 0.2f) continue;   // dentro de una cuenca cerrada el arroyo se pierde (no flota sobre el relleno)
			{ const int32 Edge = N / 12, x = c % N, y = c / N; if (x < Edge || y < Edge || x >= N - Edge || y >= N - Edge) continue; }
			++RiverCells;
			const float Q = Acc[c] / A0;
			const float W = FMath::Clamp(3.f * FMath::Pow(Q, 0.38f), 2.5f, 26.f), D = FMath::Clamp(0.35f * FMath::Pow(Q, 0.3f), 0.3f, 2.0f);
			const float Surf = F[c] - 0.3f - 0.2f * D;
			FVector2f Dir(0, 0); float Slope = 0.f;
			if (Down[c] >= 0) { Dir = FVector2f(float(Down[c] % N - c % N), float(Down[c] / N - c / N)); const float L = Dir.Size(); Dir /= FMath::Max(L, 1e-3f); Slope = (F[c] - F[Down[c]]) / (L * CellM); }
			const float Speed = FMath::Clamp(0.5f + 25.f * Slope, 0.4f, 3.5f) * FMath::Clamp(D / 0.6f, 0.6f, 1.3f);
			const float Half = W * 0.5f, Rb = Half + 4.f;
			const int32 Rc = FMath::CeilToInt(Rb / CellM);
			const int32 cx = c % N, cy = c / N;
			for (int32 dy = -Rc; dy <= Rc; ++dy) for (int32 dx = -Rc; dx <= Rc; ++dx)
			{
				const int32 xx = cx + dx, yy = cy + dy; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
				const float R = FMath::Sqrt(float(dx * dx + dy * dy)) * CellM; if (R > Rb) continue;
				const int32 q = yy * N + xx;
				float Target;
				if (R <= Half) { const float T = R / Half; Target = Surf - D * (1.f - T * T) * 0.9f - 0.1f * D; }
				else Target = Surf - 0.1f * D + (R - Half) * 0.5f;
				Carved[q] = FMath::Min(Carved[q], Target);
				if (R <= Half + CellM * 0.75f)
				{
					GWaterCm[q] = FMath::Max(GWaterCm[q], Surf * 100.f);
					if (Acc[c] > BestAcc[q]) { BestAcc[q] = Acc[c]; GFlowX[q] = Dir.X * Speed; GFlowY[q] = Dir.Y * Speed; }
				}
			}
		}
		Hm = Carved;
		// un agua no puede quedar por debajo del fondo (por el redondeo): si el terreno quedó encima, la celda es seca
		for (int32 i = 0; i < NN; ++i) if (GWaterCm[i] > -1e8f && GWaterCm[i] < Hm[i] * 100.f + 2.f) GWaterCm[i] = -1e9f;
		// 5) distancia al agua (incluido el mar) en metros, transformada de distancia chaflán de dos pasadas
		GWaterDistM.Init(1e6f, NN);
		for (int32 i = 0; i < NN; ++i) if (GWaterCm[i] > -1e8f || Hm[i] < 0.f) GWaterDistM[i] = 0.f;
		auto Relax = [&](int32 i, int32 j, float L) { if (GWaterDistM[j] + L < GWaterDistM[i]) GWaterDistM[i] = GWaterDistM[j] + L; };
		for (int32 y = 0; y < N; ++y) for (int32 x = 0; x < N; ++x)
		{
			const int32 i = y * N + x;
			if (x > 0) Relax(i, i - 1, CellM); if (y > 0) Relax(i, i - N, CellM);
			if (x > 0 && y > 0) Relax(i, i - N - 1, CellM * 1.4142f); if (x < N - 1 && y > 0) Relax(i, i - N + 1, CellM * 1.4142f);
		}
		for (int32 y = N - 1; y >= 0; --y) for (int32 x = N - 1; x >= 0; --x)
		{
			const int32 i = y * N + x;
			if (x < N - 1) Relax(i, i + 1, CellM); if (y < N - 1) Relax(i, i + N, CellM);
			if (x < N - 1 && y < N - 1) Relax(i, i + N + 1, CellM * 1.4142f); if (x > 0 && y < N - 1) Relax(i, i + N - 1, CellM * 1.4142f);
		}
		int32 Wet = 0; for (int32 i = 0; i < NN; ++i) if (GWaterCm[i] > -1e8f) ++Wet;
		UE_LOG(LogDustlineTerrain, Display, TEXT("Rivers: %d channel cells, %d water cells (%.1f%%)"), RiverCells, Wet, 100.f * Wet / NN);
	}
}


namespace
{
	// ---------------- red de pistas ----------------
	struct FPoi { FVector2D P; float Z = 0.f; int32 Kind = 0; FString Name; };
	TArray<FPoi> GPois;                 // en cm (mundo)
	TArray<float> GTrailDistM;          // distancia a la pista más cercana (m)
	TArray<uint8> GFord;                // 1 = vado de grava
	TArray<TArray<FVector2D>> GTrailLines;   // polilíneas de las pistas (cm), para el mapa
	float GSpawnYaw = 0.f;

	/** Puntos de interés + pistas con rampa limitada entre ellos (búsqueda A* sobre una rejilla de 8 m), excavadas en el
	 *  terreno con un perfil suave, vados de grava donde cruzan un río, y claros alrededor de cada punto. */
	void Trails(TArray<float>& Hm, int32 N, float CellM, const FVector& Origin, float XYScale)
	{
		const int32 NN = N * N;
		const int32 C = 4; const int32 Nc = (N - 1) / C + 1; const float Lc = CellM * C;   // rejilla gruesa de 8 m
		auto Hc = [&](int32 x, int32 y) { return Hm[FMath::Min(y * C, N - 1) * N + FMath::Min(x * C, N - 1)]; };
		auto IsSea = [&](int32 i) { return Hm[i] < 0.f; };
		auto IsWater = [&](int32 i) { return GWaterCm[i] > -1e8f || IsSea(i); };
		auto IsLake = [&](int32 i) { return IsSea(i) || (GWaterCm[i] > -1e8f && FMath::Square(GFlowX[i]) + FMath::Square(GFlowY[i]) < 0.04f); };
		TArray<float> Slope; Slope.SetNumZeroed(Nc * Nc);
		for (int32 y = 1; y < Nc - 1; ++y) for (int32 x = 1; x < Nc - 1; ++x)
		{
			const float gx = (Hc(x + 1, y) - Hc(x - 1, y)) / (2.f * Lc), gy = (Hc(x, y + 1) - Hc(x, y - 1)) / (2.f * Lc);
			Slope[y * Nc + x] = FMath::Sqrt(gx * gx + gy * gy);
		}
		auto Fine = [&](int32 x, int32 y) { return FMath::Min(y * C, N - 1) * N + FMath::Min(x * C, N - 1); };
		const int32 Border = Nc / 9;
		// ---- 1. candidatos: lo más llano que haya (umbral que se relaja hasta tener bastantes), secos, lejos del borde
		struct FCand { int32 x, y; float Z, Flat, WDist; bool bLake; };
		TArray<FCand> Cands;
		for (const float Thr : { 0.08f, 0.12f, 0.16f, 0.21f, 0.27f, 0.36f, 0.48f, 0.65f })
		{
			Cands.Reset();
			for (int32 y = Border; y < Nc - Border; ++y) for (int32 x = Border; x < Nc - Border; ++x)
			{
				bool bOk = true; float Mx = 0.f;
				for (int32 dy = -1; dy <= 1 && bOk; ++dy) for (int32 dx = -1; dx <= 1; ++dx) { const int32 q = (y + dy) * Nc + x + dx; Mx = FMath::Max(Mx, Slope[q]); if (IsWater(Fine(x + dx, y + dy))) { bOk = false; break; } }
				if (!bOk || Mx > Thr) continue;
				float Wd = 1e6f; bool bLake = false;
				for (int32 r = 2; r <= 10 && Wd > 1e5f; ++r) for (int32 a = 0; a < 16; ++a)
				{
					const int32 xx = x + FMath::RoundToInt(r * FMath::Cos(a * PI / 8.f)), yy = y + FMath::RoundToInt(r * FMath::Sin(a * PI / 8.f));
					if (xx < 0 || yy < 0 || xx >= Nc || yy >= Nc) continue;
					const int32 f = Fine(xx, yy); if (IsWater(f)) { Wd = r * Lc; bLake = IsLake(f); break; }
				}
				Cands.Add({ x, y, Hc(x, y), Mx, Wd, bLake });
			}
			UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS umbral %.2f: %d candidatos"), Thr, Cands.Num());
			if (Cands.Num() >= 400) break;   // mapa compacto: con 400 candidatos llanos basta
		}
		UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS candidatos llanos: %d"), Cands.Num());
		GPois.Reset();
		auto FarFromPois = [&](int32 x, int32 y, float MinM) { for (const FPoi& P : GPois) { const float dx = (P.P.X - (Origin.X + x * C * XYScale)) / 100.f, dy = (P.P.Y - (Origin.Y + y * C * XYScale)) / 100.f; if (dx * dx + dy * dy < MinM * MinM) return false; } return true; };
		auto AddPoi = [&](const FCand& K, int32 Kind, const TCHAR* Name) { FPoi P; P.P = FVector2D(Origin.X + K.x * C * XYScale, Origin.Y + K.y * C * XYScale); P.Z = K.Z * 100.f; P.Kind = Kind; P.Name = Name; GPois.Add(P); };
		auto Pick = [&](TFunctionRef<float(const FCand&)> Score, int32 Kind, const TCHAR* Name, float MinM) -> bool
		{
			const FCand* Best = nullptr; float BS = -1e9f;
			for (const FCand& K : Cands) { const float Sc = Score(K); if (Sc > BS && Sc > -1e8f && FarFromPois(K.x, K.y, MinM)) { BS = Sc; Best = &K; } }
			if (Best) { AddPoi(*Best, Kind, Name); return true; } return false;
		};
		float Zmin = 1e9f, Zmax = -1e9f; for (const FCand& K : Cands) { Zmin = FMath::Min(Zmin, K.Z); Zmax = FMath::Max(Zmax, K.Z); }
		const float Mid = Nc * 0.5f;
		// campamento: llano grande cerca del centro, ni muy alto ni pegado al agua
		Pick([&](const FCand& K) { const float D = FVector2D(K.x - Mid, K.y - Mid).Size() / Nc; return -D * 3.f - K.Flat * 10.f - (K.WDist < 60.f ? 2.f : 0.f) - FMath::Abs((K.Z - Zmin) / (Zmax - Zmin + 1.f) - 0.35f); }, 0, TEXT("Campamento base"), 0.f);
		const TCHAR* MirN[] = { TEXT("Mirador del Águila"), TEXT("Mirador de los Pinos"), TEXT("Alto del Viento") };
		const TCHAR* LakeN[] = { TEXT("Lago Azul"), TEXT("Laguna Negra") };
		const TCHAR* RivN[] = { TEXT("Vado del Molino"), TEXT("Vega del Río") };
		const TCHAR* ValN[] = { TEXT("Refugio del Valle"), TEXT("Prado Hondo") };
		for (int32 k = 0; k < 3; ++k) Pick([&](const FCand& K) { return K.Z - K.Flat * 200.f; }, 1, MirN[k], 380.f);
		for (int32 k = 0; k < 2; ++k) Pick([&](const FCand& K) { return K.bLake && K.WDist < 60.f ? -K.WDist - K.Flat * 100.f : -1e9f; }, 2, LakeN[k], 300.f);
		for (int32 k = 0; k < 2; ++k) Pick([&](const FCand& K) { return !K.bLake && K.WDist < 50.f ? -K.WDist - K.Flat * 100.f : -1e9f; }, 3, RivN[k], 300.f);
		for (int32 k = 0; k < 2; ++k) Pick([&](const FCand& K) { return -K.Z - K.Flat * 200.f; }, 4, ValN[k], 350.f);
		for (const FPoi& P : GPois) UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS punto %s (%d) en %.0f,%.0f z=%.0f m"), *P.Name, P.Kind, P.P.X, P.P.Y, P.Z / 100.f);
		if (GPois.Num() < 2) { GTrailDistM.Init(1e6f, NN); GFord.Init(0, NN); return; }

		// ---- 2. qué puntos unir: árbol de expansión mínima + dos atajos para hacer bucles
		const int32 NP = GPois.Num();
		TArray<TPair<int32, int32>> Edges;
		{
			TArray<bool> In; In.Init(false, NP); In[0] = true;
			for (int32 it = 1; it < NP; ++it)
			{
				float Bd = 1e18f; int32 Ba = -1, Bb = -1;
				for (int32 a = 0; a < NP; ++a) if (In[a]) for (int32 b = 0; b < NP; ++b) if (!In[b]) { const float d = FVector2D::DistSquared(GPois[a].P, GPois[b].P); if (d < Bd) { Bd = d; Ba = a; Bb = b; } }
				if (Bb < 0) break; In[Bb] = true; Edges.Add({ Ba, Bb });
			}
			TArray<TPair<float, TPair<int32, int32>>> Extra;
			for (int32 a = 0; a < NP; ++a) for (int32 b = a + 1; b < NP; ++b)
			{
				bool bHas = false; for (auto& E : Edges) if ((E.Key == a && E.Value == b) || (E.Key == b && E.Value == a)) bHas = true;
				if (!bHas) Extra.Add(TPair<float, TPair<int32, int32>>((float)FVector2D::Distance(GPois[a].P, GPois[b].P), TPair<int32, int32>(a, b)));
			}
			Extra.Sort([](auto& A, auto& B) { return A.Key < B.Key; });
			for (int32 k = 0; k < FMath::Min(2, Extra.Num()); ++k) Edges.Add(Extra[k].Value);
		}
		// ---- 3. A* con coste por rampa, ladera lateral y agua (los ríos se cruzan, lagos y mar no)
		TArray<uint8> OnTrail; OnTrail.SetNumZeroed(Nc * Nc);
		const int32 NDX[16] = { 1, -1, 0, 0, 1, 1, -1, -1, 2, 2, -2, -2, 1, -1, 1, -1 }, NDY[16] = { 0, 0, 1, -1, 1, -1, 1, -1, 1, -1, 1, -1, 2, 2, -2, -2 };
		TArray<float> G; TArray<int32> Prev; TArray<uint8> Closed;
		auto Plan = [&](int32 a, int32 b, TArray<int32>& Out) -> bool
		{
			auto ToC = [&](const FVector2D& P) { return FIntPoint(FMath::Clamp(FMath::RoundToInt((P.X - Origin.X) / XYScale / C), 0, Nc - 1), FMath::Clamp(FMath::RoundToInt((P.Y - Origin.Y) / XYScale / C), 0, Nc - 1)); };
			const FIntPoint S = ToC(GPois[a].P), T = ToC(GPois[b].P);
			G.Init(1e30f, Nc * Nc); Prev.Init(-1, Nc * Nc); Closed.Init(0, Nc * Nc);
			struct FN { float F; int32 I; bool operator<(const FN& O) const { return F < O.F; } };
			TArray<FN> Open; const int32 si = S.Y * Nc + S.X, ti = T.Y * Nc + T.X;
			G[si] = 0.f; Open.HeapPush({ 0.f, si });
			while (Open.Num())
			{
				FN Cur; Open.HeapPop(Cur, EAllowShrinking::No);
				if (Closed[Cur.I]) continue; Closed[Cur.I] = 1;
				if (Cur.I == ti) break;
				const int32 x = Cur.I % Nc, y = Cur.I / Nc;
				for (int32 k = 0; k < 16; ++k)
				{
					const int32 xx = x + NDX[k], yy = y + NDY[k];
					if (xx < 2 || yy < 2 || xx >= Nc - 2 || yy >= Nc - 2) continue;
					const int32 j = yy * Nc + xx; if (Closed[j]) continue;
					const int32 f = Fine(xx, yy);
					if (IsLake(f)) continue;
					const float L = FMath::Sqrt(float(NDX[k] * NDX[k] + NDY[k] * NDY[k])) * Lc;
					const float Gr = FMath::Abs(Hc(xx, yy) - Hc(x, y)) / L;
					if (Gr > 0.75f) continue;   // terreno abrupto: la pista excava su propio perfil, el trazado solo evita paredes verticales
					float Cost = L * (1.f + 40.f * Gr * Gr) + (Gr > 0.16f ? L * 60.f * (Gr - 0.16f) : 0.f);
					Cost += L * 6.f * FMath::Max(0.f, Slope[j] - 0.25f);           // ladera muy inclinada a los lados
					if (IsWater(f)) Cost += 300.f + L * 6.f;                         // cruzar un río cuesta mucho: lo cruza de frente y por lo estrecho, nunca va por el cauce
					if (OnTrail[j]) Cost *= 0.45f;                                   // reutilizar pistas: la red se junta
					const float Ng = G[Cur.I] + Cost;
					if (Ng < G[j]) { G[j] = Ng; Prev[j] = Cur.I; Open.HeapPush({ Ng + FVector2D(xx - T.X, yy - T.Y).Size() * Lc, j }); }
				}
			}
			if (Prev[ti] < 0) return false;
			Out.Reset(); for (int32 c = ti; c >= 0; c = Prev[c]) { Out.Add(c); if (c == si) break; }
			Algo::Reverse(Out); return true;
		};
		GTrailLines.Reset();
		for (auto& E : Edges)
		{
			TArray<int32> Path;
			if (!Plan(E.Key, E.Value, Path)) { UE_LOG(LogDustlineTerrain, Warning, TEXT("TRAILS sin camino entre %s y %s"), *GPois[E.Key].Name, *GPois[E.Value].Name); continue; }
			for (int32 c : Path) OnTrail[c] = 1;
			TArray<FVector2D> Raw; for (int32 c : Path) Raw.Add(FVector2D(Origin.X + (c % Nc) * C * XYScale, Origin.Y + (c / Nc) * C * XYScale));
			// remuestreo cada 4 m y relajación (cada punto se acerca al punto medio de sus vecinos, sin alejarse más de 9 m
			// de la ruta original ni meterse en un lago): quita el zigzag de la rejilla y abre las curvas cerradas (radio ≥ ~10 m)
			TArray<FVector2D> Pts; Pts.Add(Raw[0]);
			{ double Carry = 0.0; for (int32 i = 0; i + 1 < Raw.Num(); ++i) { const double L = FVector2D::Distance(Raw[i], Raw[i + 1]); if (L < 1e-3) continue; double t = 400.0 - Carry; while (t <= L) { Pts.Add(FMath::Lerp(Raw[i], Raw[i + 1], t / L)); t += 400.0; } Carry = L - (t - 400.0); } Pts.Add(Raw.Last()); }
			const TArray<FVector2D> Orig = Pts;
			auto WetAt = [&](const FVector2D& P) { const int32 gx = FMath::Clamp(FMath::RoundToInt((P.X - Origin.X) / XYScale), 0, N - 1), gy = FMath::Clamp(FMath::RoundToInt((P.Y - Origin.Y) / XYScale), 0, N - 1); return IsWater(gy * N + gx); };
			TArray<bool> OrigWet; for (const FVector2D& P : Orig) OrigWet.Add(WetAt(P));
			for (int32 it = 0; it < 400; ++it)
			{
				for (int32 i = 2; i + 2 < Pts.Num(); ++i)
				{
					const FVector2D MidP = (Pts[i - 2] + Pts[i - 1] * 4.0 + Pts[i + 1] * 4.0 + Pts[i + 2]) / 10.0;
					FVector2D Np = Pts[i] + (MidP - Pts[i]) * 0.5;
					const FVector2D Dv = Np - Orig[i]; if (Dv.Size() > 1500.0) Np = Orig[i] + Dv.GetSafeNormal() * 1500.0;
					if (!WetAt(Np) || OrigWet[i]) Pts[i] = Np;   // el suavizado no mete la pista en un río por el que no cruzaba
				}
			}
			// nudos: si la pista vuelve a menos de 5 m de un punto por el que ya pasó (bucle pequeño), se corta el bucle
			for (bool bCut = true; bCut;)
			{
				bCut = false;
				for (int32 i = 0; i < Pts.Num() && !bCut; ++i)
					for (int32 j = i + 4; j < FMath::Min(Pts.Num(), i + 45); ++j)
						if (FVector2D::Distance(Pts[i], Pts[j]) < 500.0) { Pts.RemoveAt(i + 1, j - i - 1); bCut = true; break; }
			}
			for (int32 it = 0; it < 60; ++it)   // un repaso de suavizado tras cortar
				for (int32 i = 2; i + 2 < Pts.Num(); ++i)
				{
					const FVector2D MidP = (Pts[i - 2] + Pts[i - 1] * 4.0 + Pts[i + 1] * 4.0 + Pts[i + 2]) / 10.0;
					const FVector2D Np = Pts[i] + (MidP - Pts[i]) * 0.5;
					if (!WetAt(Np) || WetAt(Pts[i])) Pts[i] = Np;
				}
			GTrailLines.Add(Pts);
		}
		// ---- 3b. pistas que comparten corredor: la posterior se funde exactamente con la anterior (si van paralelas a pocos
		// metros, cada una nivelaría el suelo a su altura y entre ambas quedaría un corte inclinado)
		{
			TMap<FIntPoint, TArray<FVector2D>> Hash; auto Key = [](const FVector2D& P) { return FIntPoint(FMath::FloorToInt(P.X / 1200.0), FMath::FloorToInt(P.Y / 1200.0)); };
			for (int32 k = 0; k < GTrailLines.Num(); ++k)
			{
				TArray<FVector2D>& Ln = GTrailLines[k];
				if (k > 0)
				{
					TArray<bool> Snapped; Snapped.Init(false, Ln.Num());
					for (int32 i = 0; i < Ln.Num(); ++i)
					{
						const FIntPoint K0 = Key(Ln[i]); double Bd = 1200.0 * 1200.0; FVector2D Best;
						for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx) if (const TArray<FVector2D>* A = Hash.Find(K0 + FIntPoint(dx, dy))) for (const FVector2D& Q : *A) { const double D = FVector2D::DistSquared(Q, Ln[i]); if (D < Bd) { Bd = D; Best = Q; } }
						if (Bd < 1200.0 * 1200.0) { Ln[i] = Best; Snapped[i] = true; }
					}
					for (int32 it = 0; it < 80; ++it)   // los tramos libres se suavizan hacia los fundidos (sin moverlos)
						for (int32 i = 2; i + 2 < Ln.Num(); ++i) if (!Snapped[i])
						{
							const FVector2D MidP = (Ln[i - 2] + Ln[i - 1] * 4.0 + Ln[i + 1] * 4.0 + Ln[i + 2]) / 10.0;
							Ln[i] += (MidP - Ln[i]) * 0.5;
						}
					// quita puntos repetidos seguidos
					TArray<FVector2D> U; for (const FVector2D& P : Ln) if (U.Num() == 0 || FVector2D::Distance(U.Last(), P) > 150.0) U.Add(P);
					Ln = U;
				}
				for (const FVector2D& P : Ln) Hash.FindOrAdd(Key(P)).Add(P);
			}
		}
		// ---- 4. perfil de cada pista (rampa ≤ 18 %) y excavado en el terreno fino
		auto HAt = [&](const FVector2D& P) { const float fx = FMath::Clamp((P.X - Origin.X) / XYScale, 0.f, N - 1.001f), fy = FMath::Clamp((P.Y - Origin.Y) / XYScale, 0.f, N - 1.001f); const int32 ix = (int32)fx, iy = (int32)fy; const float u = fx - ix, v = fy - iy; const int32 i = iy * N + ix; return Hm[i] * (1 - u) * (1 - v) + Hm[i + 1] * u * (1 - v) + Hm[i + N] * (1 - u) * v + Hm[i + N + 1] * u * v; };
		auto Idx = [&](const FVector2D& P) { return FMath::Clamp(FMath::RoundToInt((P.Y - Origin.Y) / XYScale), 0, N - 1) * N + FMath::Clamp(FMath::RoundToInt((P.X - Origin.X) / XYScale), 0, N - 1); };
		TArray<float> BestD; BestD.Init(1e9f, NN); TArray<float> Target; Target.Init(0.f, NN);
		TArray<float> FordLv; FordLv.Init(1e9f, NN);   // nivel del vado cercano (m): el río baja a ese nivel alrededor del vado
		GTrailDistM.Init(1e6f, NN); GFord.Init(0, NN);
		int32 Fords = 0; double TotalM = 0.0;
		TMap<FIntPoint, TArray<TPair<FVector2D, float>>> PHash; auto PKey = [](const FVector2D& P) { return FIntPoint(FMath::FloorToInt(P.X / 400.0), FMath::FloorToInt(P.Y / 400.0)); };
		for (TArray<FVector2D>& Line : GTrailLines)
		{
			// muestras exactamente cada 2 m a lo largo de la pista (el límite de rampa va por muestra: con tramos cortos se disparaba)
			TArray<FVector2D> S; S.Add(Line[0]);
			{
				double Carry = 0.0;
				for (int32 i = 0; i + 1 < Line.Num(); ++i)
				{
					const FVector2D A = Line[i], B = Line[i + 1]; const double L = FVector2D::Distance(A, B); if (L < 1e-3) continue;
					double t = 200.0 - Carry;
					while (t <= L) { S.Add(FMath::Lerp(A, B, t / L)); t += 200.0; }
					Carry = L - (t - 200.0);
				}
				if (FVector2D::Distance(S.Last(), Line.Last()) > 50.0) S.Add(Line.Last());
			}
			const int32 M = S.Num(); TotalM += M * 2.0;
			TArray<float> Gz, P; Gz.SetNum(M); P.SetNum(M); TArray<float> Fix; Fix.Init(-1e9f, M); TArray<bool> WF; WF.Init(false, M);
			for (int32 i = 0; i < M; ++i)
			{
				Gz[i] = HAt(S[i]); const int32 q = Idx(S[i]);
				if (GWaterCm[q] > -1e8f) { Fix[i] = GWaterCm[q] / 100.f - 0.4f; WF[i] = true; }   // vado: 40 cm de agua sobre grava
			}
			// tramo compartido con una pista anterior: misma altura que ella (punto fijo), así los empalmes no hacen escalón
			for (int32 i = 0; i < M; ++i) if (Fix[i] < -1e8f)
			{
				// hasta 11 m: dos pistas paralelas a distinta altura dejaban una zanja con paredes verticales entre ellas
				const FIntPoint K0 = PKey(S[i]); double Bd = 1100.0 * 1100.0; float Pv = -1e9f;
				for (int32 dy = -3; dy <= 3; ++dy) for (int32 dx = -3; dx <= 3; ++dx) if (const auto* A = PHash.Find(K0 + FIntPoint(dx, dy))) for (const auto& Q : *A) { const double D = FVector2D::DistSquared(Q.Key, S[i]); if (D < Bd) { Bd = D; Pv = Q.Value; } }
				if (Pv > -1e8f) Fix[i] = Pv;
			}
			// cada vado es llano: todo el cruce (tramo seguido en el agua, con 6 m de margen) al nivel más bajo de ese cruce
			for (int32 i = 0; i < M;)
			{
				if (!WF[i]) { ++i; continue; }
				int32 j = i; float Lo = Fix[i];
				while (j + 1 < M && (WF[j + 1] || (j + 3 < M && WF[j + 3]) || (j + 2 < M && WF[j + 2]))) { ++j; if (WF[j]) Lo = FMath::Min(Lo, Fix[j]); }
				for (int32 k = i; k <= j; ++k) { Fix[k] = Lo; WF[k] = true; }
				i = j + 1;
			}
			for (int32 i = 0; i < M; ++i) { float Sum = 0.f; int32 Cn = 0; for (int32 k = FMath::Max(0, i - 10); k <= FMath::Min(M - 1, i + 10); ++k) { Sum += Gz[k]; ++Cn; } P[i] = Sum / Cn; }
			const float Gmax = 0.18f * 2.f;
			// rampa limitada; los vados son puntos fijos y las rampas de acceso se adaptan a ellos
			for (int32 pass = 0; pass < 6; ++pass)
			{
				for (int32 i = 0; i < M; ++i) { if (Fix[i] > -1e8f) P[i] = Fix[i]; else P[i] = FMath::Max(P[i], 0.6f); }   // nunca por debajo del mar
				for (int32 i = 1; i < M; ++i) if (Fix[i] < -1e8f) P[i] = FMath::Clamp(P[i], P[i - 1] - Gmax, P[i - 1] + Gmax);
				for (int32 i = M - 2; i >= 0; --i) if (Fix[i] < -1e8f) P[i] = FMath::Clamp(P[i], P[i + 1] - Gmax, P[i + 1] + Gmax);
			}
			for (int32 i = 0; i < M; ++i) { if (WF[i]) ++Fords; PHash.FindOrAdd(PKey(S[i])).Add(TPair<FVector2D, float>(S[i], P[i])); }
			for (int32 i = 0; i < M; ++i)
			{
				const int32 cx = FMath::RoundToInt((S[i].X - Origin.X) / XYScale), cy = FMath::RoundToInt((S[i].Y - Origin.Y) / XYScale);
				const int32 R = 14;  // 28 m: calzada, talud (más ancho cuanto más terraplén o desmonte) y distancia
				for (int32 dy = -R; dy <= R; ++dy) for (int32 dx = -R; dx <= R; ++dx)
				{
					const int32 xx = cx + dx, yy = cy + dy; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
					const int32 q = yy * N + xx;
					const float D = FVector2D::Distance(FVector2D(Origin.X + xx * XYScale, Origin.Y + yy * XYScale), S[i]) / 100.f;
					GTrailDistM[q] = FMath::Min(GTrailDistM[q], D);
					if (D < BestD[q]) { BestD[q] = D; Target[q] = P[i]; }   // cada celda toma la altura del punto de pista más cercano
					if (WF[i] && D < 7.f) GFord[q] = 1;
					if (WF[i] && D < 14.f) FordLv[q] = FMath::Min(FordLv[q], Fix[i] + 0.4f);
				}
			}
		}
		for (int32 q = 0; q < NN; ++q) if (BestD[q] < 27.f)
		{
			const float D = BestD[q];
			// talud 1:1,7 como mucho: con un terraplén o un desmonte alto el talud se ensancha (si no, el coche vuelca por el borde)
			const float Wsh = FMath::Clamp(2.6f * FMath::Abs(Target[q] - Hm[q]), 6.f, 22.f);   // talud 1:2,6 (~21°): si el coche se sale un poco no vuelca
			if (D > 4.6f + Wsh) continue;
			const float W = D < 4.6f ? 1.f : FMath::Square(1.f - (D - 4.6f) / Wsh);   // calzada de 9 m
			const float NewH = FMath::Lerp(Hm[q], Target[q], W);
			// una celda seca no puede quedar bajo el agua del río de al lado (se vería un hoyo seco): solo los vados bajan al agua
			Hm[q] = NewH;
			if (GWaterCm[q] > -1e8f && !GFord[q] && Hm[q] * 100.f > GWaterCm[q] - 2.f) GWaterCm[q] = -1e9f;
			if (GFord[q] && GWaterCm[q] > -1e8f) { GWaterCm[q] = Hm[q] * 100.f + 40.f; GFlowX[q] *= 0.6f; GFlowY[q] *= 0.6f; }   // vado: 40 cm justos sobre la grava, corriente algo más mansa (el agua se abre)
		}
		// alrededor del vado el río es un rápido poco hondo: su nivel no pasa del del vado (si no, inundaría el vado)
		for (int32 q = 0; q < NN; ++q) if (FordLv[q] < 1e8f && GWaterCm[q] > -1e8f && !GFord[q])
		{
			GWaterCm[q] = FMath::Min(GWaterCm[q], FordLv[q] * 100.f);
			Hm[q] = FMath::Max(Hm[q], FordLv[q] - 0.8f);   // el lecho junto al vado sube: rápido de 80 cm como mucho (sin pozas al lado)
			if (GWaterCm[q] < Hm[q] * 100.f + 5.f) GWaterCm[q] = -1e9f;
		}
		// cruces y empalmes: varias pasadas de suavizado solo dentro de la calzada (quita escalones entre pistas distintas)
		for (int32 pass = 0; pass < 6; ++pass)
		{
			TArray<float> Hs = Hm;
			ParallelFor(N, [&](int32 y)
			{
				for (int32 x = 1; x < N - 1; ++x)
				{
					const int32 q = y * N + x; if (y == 0 || y == N - 1 || BestD[q] > 5.f || GFord[q]) continue;
					float Sum = 0.f, W = 0.f;
					for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx) { const int32 r = q + dy * N + dx; if (BestD[r] <= 6.f) { Sum += Hm[r]; W += 1.f; } }
					if (W > 0.f) Hs[q] = Sum / W;
				}
			});
			Hm = Hs;
		}
		// claros alrededor de los puntos de interés (llanos de 30 m) — se aplanan suavemente
		for (const FPoi& Pt : GPois)
		{
			const int32 cx = FMath::RoundToInt((Pt.P.X - Origin.X) / XYScale), cy = FMath::RoundToInt((Pt.P.Y - Origin.Y) / XYScale);
			const float Z0 = HAt(Pt.P);
			for (int32 dy = -20; dy <= 20; ++dy) for (int32 dx = -20; dx <= 20; ++dx)
			{
				const int32 xx = cx + dx, yy = cy + dy; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
				const int32 q = yy * N + xx; if (IsWater(q)) continue;
				const float D = FMath::Sqrt(float(dx * dx + dy * dy)) * CellM;
				const float W = D < 25.f ? 1.f : (D < 40.f ? FMath::Square(1.f - (D - 25.f) / 15.f) : 0.f);
				if (W > 0.f && BestD[q] > 9.f) { Hm[q] = FMath::Lerp(Hm[q], Z0, W * 0.9f); }   // el claro no toca la pista
			}
		}
		// repaso final sobre el terreno ya excavado: empalmes, claros y suavizados pueden dejar picos sueltos de rampa.
		// Pista a pista (en orden): se recorre cada 2 m, se recorta el perfil real a una rampa máxima y la calzada alrededor
		// de los puntos corregidos se vuelve a excavar. Son puntos fijos los vados con agua de verdad (20-70 cm) y la calzada
		// de las pistas ya repasadas (así en un cruce manda la primera pista y la segunda se adapta, sin alternar alturas).
		{
			int32 Fixed = 0;
			auto WetFord = [&](int32 q) { if (!GFord[q] || GWaterCm[q] < -1e8f) return false; const float Dp = GWaterCm[q] / 100.f - Hm[q]; return Dp > 0.2f && Dp < 0.7f; };
			for (int32 Rep = 0; Rep < 4; ++Rep)
			{
				TArray<uint8> Locked; Locked.Init(0, NN);
				int32 NFix = 0;
				for (const TArray<FVector2D>& Ln : GTrailLines)
				{
					TArray<FVector2D> S2;
					for (int32 i = 0; i + 1 < Ln.Num(); ++i) { const int32 K = FMath::Max(1, (int32)(FVector2D::Distance(Ln[i], Ln[i + 1]) / 200.0)); for (int32 j = 0; j < K; ++j) S2.Add(FMath::Lerp(Ln[i], Ln[i + 1], j / (double)K)); }
					const int32 M2 = S2.Num(); if (M2 < 3) continue;
					TArray<float> Hr, Cr; Hr.SetNum(M2); Cr.SetNum(M2); TArray<bool> Fx; Fx.SetNum(M2);
					for (int32 i = 0; i < M2; ++i) { const int32 q = Idx(S2[i]); Hr[i] = HAt(S2[i]); Cr[i] = Hr[i]; Fx[i] = WetFord(q) || Locked[q]; }
					for (int32 pass = 0; pass < 6; ++pass)
					{
						for (int32 i = 1; i < M2; ++i) if (!Fx[i]) { const float Gm = 0.20f * (float)FVector2D::Distance(S2[i], S2[i - 1]) / 100.f; Cr[i] = FMath::Clamp(Cr[i], Cr[i - 1] - Gm, Cr[i - 1] + Gm); }
						for (int32 i = M2 - 2; i >= 0; --i) if (!Fx[i]) { const float Gm = 0.20f * (float)FVector2D::Distance(S2[i], S2[i + 1]) / 100.f; Cr[i] = FMath::Clamp(Cr[i], Cr[i + 1] - Gm, Cr[i + 1] + Gm); }
					}
					TMap<int32, TPair<float, float>> Corr;   // celda -> (distancia, altura)
					for (int32 i = 0; i < M2; ++i)
					{
						const bool bFix = FMath::Abs(Cr[i] - Hr[i]) > 0.04f; if (bFix) ++NFix;
						const int32 cx = FMath::RoundToInt((S2[i].X - Origin.X) / XYScale), cy = FMath::RoundToInt((S2[i].Y - Origin.Y) / XYScale);
						for (int32 dy = -6; dy <= 6; ++dy) for (int32 dx = -6; dx <= 6; ++dx)
						{
							const int32 xx = cx + dx, yy = cy + dy; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
							const int32 q = yy * N + xx;
							const float D = FVector2D::Distance(FVector2D(Origin.X + xx * XYScale, Origin.Y + yy * XYScale), S2[i]) / 100.f;
							if (!bFix || WetFord(q) || Locked[q]) continue;
							TPair<float, float>& Cq = Corr.FindOrAdd(q, TPair<float, float>(1e9f, 0.f)); if (D < Cq.Key) { Cq.Key = D; Cq.Value = Cr[i]; }
						}
					}
					for (const TPair<int32, TPair<float, float>>& KV : Corr)
					{
						const int32 q = KV.Key; const float D = KV.Value.Key; if (D >= 10.6f) continue;
						const float W = D < 4.6f ? 1.f : FMath::Square(1.f - (D - 4.6f) / 6.f);
						Hm[q] = FMath::Lerp(Hm[q], KV.Value.Value, W);
						if (GWaterCm[q] > -1e8f && Hm[q] * 100.f > GWaterCm[q] - 2.f) GWaterCm[q] = -1e9f;
					}
					// la calzada de esta pista queda fija para las siguientes
					for (int32 i = 0; i < M2; ++i)
					{
						const int32 cx = FMath::RoundToInt((S2[i].X - Origin.X) / XYScale), cy = FMath::RoundToInt((S2[i].Y - Origin.Y) / XYScale);
						for (int32 dy = -2; dy <= 2; ++dy) for (int32 dx = -2; dx <= 2; ++dx) { const int32 xx = cx + dx, yy = cy + dy; if (xx >= 0 && yy >= 0 && xx < N && yy < N && dx * dx + dy * dy <= 5) Locked[yy * N + xx] = 1; }
					}
				}
				Fixed += NFix;
				if (NFix == 0) break;
			}
			UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS repaso final: %d muestras corregidas"), Fixed);
		}
		// límite de rampa por celdas en toda la calzada (en cualquier dirección, no solo a lo largo de cada pista): en los cruces
		// dos pistas a distinta altura dejaban un muro en la bisectriz y en los bordes de vado quedaba un escalón. Se calculan
		// el terreno recortado (solo baja) y el rellenado (solo sube) con pendiente ≤ G entre celdas vecinas, y se toma la media
		// (también cumple el límite): mitad desmonte, mitad terraplén. Los vados con agua son fijos.
		{
			const float Gc = 0.20f;
			TArray<int32> Dom; for (int32 q = 0; q < NN; ++q) if (BestD[q] <= 6.f) Dom.Add(q);
			TArray<uint8> InDom; InDom.Init(0, NN); for (int32 q : Dom) InDom[q] = 1;
			auto IsFixed = [&](int32 q) { return false; };   // los vados también: su agua se recoloca a 40 cm sobre el nuevo fondo
			auto IsFord = [&](int32 q) { return GFord[q] && GWaterCm[q] > -1e8f; };
			TArray<float> Lo = Hm, Hi = Hm;
			const int32 Ox[8] = { -1, 0, 1, -1, 1, -1, 0, 1 }, Oy[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };
			float Dd[8]; for (int32 k = 0; k < 8; ++k) Dd[k] = Gc * CellM * FMath::Sqrt(float(Ox[k] * Ox[k] + Oy[k] * Oy[k]));
			int32 Sweeps = 0;
			for (; Sweeps < 600; ++Sweeps)
			{
				float Chg = 0.f;
				auto Relax = [&](int32 q)
				{
					if (IsFixed(q)) return;
					const int32 x = q % N, y = q / N; float L = Lo[q], U = Hi[q];
					for (int32 k = 0; k < 8; ++k)
					{
						const int32 xx = x + Ox[k], yy = y + Oy[k]; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
						const int32 r = yy * N + xx; if (!InDom[r]) continue;
						L = FMath::Min(L, Lo[r] + Dd[k]); U = FMath::Max(U, Hi[r] - Dd[k]);
					}
					Chg = FMath::Max(Chg, FMath::Max(Lo[q] - L, U - Hi[q])); Lo[q] = L; Hi[q] = U;
				};
				if (Sweeps % 2 == 0) { for (int32 i = 0; i < Dom.Num(); ++i) Relax(Dom[i]); }
				else { for (int32 i = Dom.Num() - 1; i >= 0; --i) Relax(Dom[i]); }
				if (Chg < 0.002f) break;
			}
			// cambio en la calzada y transición suave hacia fuera (las celdas del arcén toman el cambio de sus vecinas más cercanas a la pista)
			TArray<float> Delta; Delta.Init(0.f, NN); TArray<uint8> Has; Has.Init(0, NN);
			float MaxCut = 0.f, MaxFill = 0.f;
			for (int32 q : Dom) { Delta[q] = 0.5f * (Lo[q] + Hi[q]) - Hm[q]; Has[q] = 1; MaxCut = FMath::Min(MaxCut, Delta[q]); MaxFill = FMath::Max(MaxFill, Delta[q]); }
			TArray<int32> Sh; for (int32 q = 0; q < NN; ++q) if (BestD[q] > 6.f && BestD[q] < 14.f) Sh.Add(q);
			Sh.Sort([&](int32 A, int32 B) { return BestD[A] < BestD[B]; });
			for (int32 q : Sh)
			{
				const int32 x = q % N, y = q / N; float Sum = 0.f; int32 Cn = 0;
				for (int32 k = 0; k < 8; ++k) { const int32 xx = x + Ox[k], yy = y + Oy[k]; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue; const int32 r = yy * N + xx; if (Has[r] && BestD[r] < BestD[q]) { Sum += Delta[r]; ++Cn; } }
				if (Cn) { Delta[q] = Sum / Cn; Has[q] = 1; }
			}
			for (int32 q = 0; q < NN; ++q) if (Has[q] && !IsFixed(q))
			{
				const float W = BestD[q] <= 6.f ? 1.f : FMath::Square(1.f - (BestD[q] - 6.f) / 8.f);
				Hm[q] += Delta[q] * W;
			}
			// agua junto a la calzada: un río no puede quedar más alto que la calzada seca de al lado (se veía un hoyo seco
			// bajo el nivel del agua y el coche "se ahogaba" en seco); en la calzada fuera de los vados, como mucho 40 cm de agua
			for (int32 q : Dom) if (IsFord(q)) GWaterCm[q] = Hm[q] * 100.f + 40.f;   // vado: 40 cm justos
			int32 Drained = 0;
			for (int32 Rep = 0; Rep < 3; ++Rep)
				for (int32 q = 0; q < NN; ++q)
				{
					if (BestD[q] > 16.f || GWaterCm[q] < -1e8f || GFord[q]) continue;
					const int32 x = q % N, y = q / N; float Cap = GWaterCm[q];
					if (BestD[q] <= 6.f) Cap = FMath::Min(Cap, Hm[q] * 100.f + 40.f);
					for (int32 k = 0; k < 8; ++k)
					{
						const int32 xx = x + Ox[k], yy = y + Oy[k]; if (xx < 0 || yy < 0 || xx >= N || yy >= N) continue;
						const int32 r = yy * N + xx; if (BestD[r] > 6.f) continue;
						if (GWaterCm[r] < -1e8f) Cap = FMath::Min(Cap, Hm[r] * 100.f); else if (GFord[r]) Cap = FMath::Min(Cap, GWaterCm[r]);
					}
					if (Cap < GWaterCm[q] - 1.f) { GWaterCm[q] = Cap; ++Drained; }
					if (GWaterCm[q] < Hm[q] * 100.f + 5.f) GWaterCm[q] = -1e9f;
				}
			UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS rampa por celdas: %d celdas, %d barridos, desmonte %.1f m, terraplen %.1f m, %d celdas de agua rebajadas"), Dom.Num(), Sweeps, -MaxCut, MaxFill, Drained);
		}
		// desfiladeros: tramos (~30 % de las pistas) donde el terreno se alza en paredes casi verticales a ambos lados de la calzada
		// (calzada ~7 m libre, pared de hasta 8 m a partir de los 3,8 m del eje); nunca en vados, agua ni cerca de los puntos de interés
		{
			int32 Walls = 0;
			for (int32 q = 0; q < NN; ++q)
			{
				const float Td = GTrailDistM[q]; if (Td < 3.8f || Td >= 26.f || GFord[q] || IsWater(q)) continue;
				const int32 x = q % N, y = q / N; const float Xc = Origin.X + x * XYScale, Yc = Origin.Y + y * XYScale;
				bool bNearPoi = false; for (const FPoi& Pp : GPois) if (FVector2D::DistSquared(Pp.P, FVector2D(Xc, Yc)) < 8000.f * 8000.f) { bNearPoi = true; break; }
				if (bNearPoi) continue;
				const float Patch = SmoothStep(0.50f, 0.60f, Fbm(Xc * 0.00055f + 3.f, Yc * 0.00055f - 5.f, 3, 9001u));
				if (Patch <= 0.f) continue;
				const float Rough = 0.65f + 0.7f * Fbm(Xc * 0.004f, Yc * 0.004f, 2, 9002u);
				Hm[q] += 8.f * Patch * Rough * SmoothStep(3.8f, 7.5f, Td) * (1.f - SmoothStep(11.f, 24.f, Td)); ++Walls;
			}
			UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS desfiladeros: %d celdas elevadas"), Walls);
		}
		// la salida: en el campamento, mirando hacia donde arranca la primera pista
		GSpawnYaw = 0.f;
		for (const TArray<FVector2D>& L : GTrailLines)
			if (L.Num() > 12 && FVector2D::Distance(L[0], GPois[0].P) < 3000.0) { const FVector2D D = L[12] - L[0]; GSpawnYaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)); break; }
		UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS %d puntos, %d pistas, %.1f km, %d muestras de vado"), GPois.Num(), GTrailLines.Num(), TotalM / 1000.0, Fords);
		for (int32 k = 0; k < GTrailLines.Num(); ++k)   // comprobación: rampa real sobre el terreno ya excavado (ventana de 6 m)
		{
			const TArray<FVector2D>& Ln = GTrailLines[k]; TArray<FVector2D> S2;
			for (int32 i = 0; i + 1 < Ln.Num(); ++i) { const int32 K = FMath::Max(1, (int32)(FVector2D::Distance(Ln[i], Ln[i + 1]) / 200.0)); for (int32 j = 0; j < K; ++j) S2.Add(FMath::Lerp(Ln[i], Ln[i + 1], j / (double)K)); }
			TArray<float> Gs; FVector2D WorstP = FVector2D::ZeroVector; float Worst = -1.f;
			for (int32 i = 3; i + 3 < S2.Num(); ++i) { const float g = FMath::Abs(HAt(S2[i + 3]) - HAt(S2[i - 3])) * 100.f / FMath::Max(1.f, (float)FVector2D::Distance(S2[i + 3], S2[i - 3])); Gs.Add(g); if (g > Worst) { Worst = g; WorstP = S2[i]; } }
			int32 Over = 0; for (float g : Gs) Over += g > 0.22f ? 1 : 0;
			if (Worst > 0.5f)   // diagnóstico: perfil alrededor del peor punto (altura, vado, agua, distancia a la pista)
			{
				FString D;
				for (int32 i = 0; i < S2.Num(); ++i) if (FVector2D::Distance(S2[i], WorstP) < 1500.0)
				{ const int32 q = Idx(S2[i]); D += FString::Printf(TEXT(" %.1f%s%s"), HAt(S2[i]), GFord[q] ? TEXT("F") : TEXT(""), GWaterCm[q] > -1e8f ? *FString::Printf(TEXT("w%.1f"), GWaterCm[q] / 100.f) : TEXT("")); }
				UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS perfil pista %d:%s"), k + 1, *D);
			}
			Gs.Sort(); if (Gs.Num()) UE_LOG(LogDustlineTerrain, Display, TEXT("TRAILS pista %d: rampa p95=%.0f%% max=%.0f%% en (%.0f, %.0f), %d m por encima del 22%%"), k + 1, Gs[(int32)(Gs.Num() * 0.95f)] * 100.f, Gs.Last() * 100.f, WorstP.X, WorstP.Y, Over * 2);
		}
	}
}

namespace
{
	float SampleGrid(const TArray<float>& A, float X, float Y, float Def)
	{
		if (GSize <= 0 || A.Num() != GSize * GSize) return Def;
		const float Fx = (X - GOrigin.X) / GXYScale, Fy = (Y - GOrigin.Y) / GXYScale;
		if (Fx < 0 || Fy < 0 || Fx >= GSize - 1 || Fy >= GSize - 1) return Def;
		const int32 Ix = (int32)Fx, Iy = (int32)Fy; const float U = Fx - Ix, V = Fy - Iy;
		const int32 i = Iy * GSize + Ix;
		return A[i] * (1 - U) * (1 - V) + A[i + 1] * U * (1 - V) + A[i + GSize] * (1 - U) * V + A[i + GSize + 1] * U * V;
	}
	float WaterDistAt(float X, float Y) { return SampleGrid(GWaterDistM, X, Y, 1e6f); }
}

ALandscape* UDustlineTerrainLibrary::CreateProceduralLandscape(UObject* WorldContextObject, int32 Size, int32 Seed, float XYScale, float ZScale,
	float MaxHeightMeters, int32 ErosionDroplets, bool bCenterOnOrigin, float WaterPercentile)
{
#if !WITH_EDITOR
	return nullptr;
#else
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World) { UE_LOG(LogDustlineTerrain, Error, TEXT("No world")); return nullptr; }
	const int32 N = Size;
	const double T0 = FPlatformTime::Seconds();

	TArray<float> H; H.SetNumUninitialized(N * N);
	const uint32 S = (uint32)Seed;
	const float Inv = 1.f / (float)N;
	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const float U = X * Inv * 7.f, V = Y * Inv * 7.f;   // más cordilleras por kilómetro: mapa pequeño y denso
			// Domain warp
			const float WX = (Fbm(U * 0.9f + 11.f, V * 0.9f - 3.f, 4, S + 101) - 0.5f) * 1.6f;
			const float WY = (Fbm(U * 0.9f - 7.f, V * 0.9f + 19.f, 4, S + 202) - 0.5f) * 1.6f;
			const float Base = Fbm(U + WX, V + WY, 6, S);
			const float Rid = 1.f - FMath::Abs(2.f * Fbm((U + WX) * 1.7f, (V + WY) * 1.7f, 5, S + 303) - 1.f);
			const float Mask = SmoothStep(0.42f, 0.68f, Fbm(U * 0.45f + 5.f, V * 0.45f - 9.f, 3, S + 404));
			float Hh = 0.42f * Base + 0.58f * Rid * Rid * (0.30f + 0.70f * Mask);
			// repisas de roca: el relieve se escalona en terrazas con paredes casi verticales (trepadas, escalones y bordes que dan miedo)
			{
				const float Tz = SmoothStep(0.35f, 0.65f, Fbm(U * 0.8f + 31.f, V * 0.8f - 17.f, 3, S + 505));
				const float K = 9.f, Sc = Hh * K, Fl = FMath::FloorToFloat(Sc), Fr = Sc - Fl;
				const float Step = (Fl + SmoothStep(0.72f, 1.0f, Fr)) / K;
				Hh = FMath::Lerp(Hh, Step, 0.55f * Tz);
			}
			// rugosidad fina: roderas, baches y bloques de roca sueltos en toda la superficie
			Hh += 0.020f * (Fbm(U * 9.f, V * 9.f, 3, S + 606) - 0.5f) + 0.008f * (Fbm(U * 26.f, V * 26.f, 2, S + 707) - 0.5f);
			// Edge falloff so the map is bounded by mountains rather than cliffs
			const float Ex = FMath::Abs(X * Inv - 0.5f) * 2.f, Ey = FMath::Abs(Y * Inv - 0.5f) * 2.f;
			const float Edge = SmoothStep(0.80f, 1.0f, FMath::Max(Ex, Ey));
			Hh = FMath::Lerp(Hh, FMath::Max(Hh, 0.85f), Edge);
			H[Y * N + X] = FMath::Pow(FMath::Max(Hh, 0.f), 1.1f);
		}
	}
	UE_LOG(LogDustlineTerrain, Display, TEXT("Base noise done in %.1fs"), FPlatformTime::Seconds() - T0);

	{ // un solo desenfoque 3x3 (no dos): se conservan los bordes y paredes antes de la erosión
		TArray<float> Tmp; Tmp.SetNumUninitialized(N * N);
		for (int32 Pass = 0; Pass < 1; ++Pass)
		{
			for (int32 Y = 0; Y < N; ++Y) for (int32 X = 0; X < N; ++X)
			{
				float Sum = 0; int32 C = 0;
				for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
				{
					const int32 XX = FMath::Clamp(X + dx, 0, N - 1), YY = FMath::Clamp(Y + dy, 0, N - 1);
					Sum += H[YY * N + XX]; ++C;
				}
				Tmp[Y * N + X] = Sum / C;
			}
			H = Tmp;
		}
	}
	if (ErosionDroplets > 0) { Erode(H, N, ErosionDroplets, S + 9); }
	UE_LOG(LogDustlineTerrain, Display, TEXT("Erosion done in %.1fs"), FPlatformTime::Seconds() - T0);

	// Normalise and convert to metres, with the lowest basins slightly under water level (z=0)
	float MinH = 1e9f, MaxH = -1e9f;
	for (float V : H) { MinH = FMath::Min(MinH, V); MaxH = FMath::Max(MaxH, V); }
	const float Range = FMath::Max(MaxH - MinH, 1e-4f);
	float WaterOffsetM = 0.04f * MaxHeightMeters;
	if (WaterPercentile > 0.f)
	{
		TArray<float> Sorted = H; Sorted.Sort();
		const float P = Sorted[FMath::Clamp((int32)(WaterPercentile * (Sorted.Num() - 1)), 0, Sorted.Num() - 1)];
		WaterOffsetM = ((P - MinH) / Range) * MaxHeightMeters;
	}
	// 16-bit height: world cm = (value - 32768) * ZScale / 128
	const float CmPerUnit = ZScale / 128.f;
	TArray<uint16> Data; Data.SetNumUninitialized(N * N);
	GHeightCm.SetNumUninitialized(N * N); GSize = N; GXYScale = XYScale;
	TArray<float> Hm; Hm.SetNumUninitialized(N * N);
	for (int32 i = 0; i < N * N; ++i) Hm[i] = ((H[i] - MinH) / Range) * MaxHeightMeters - WaterOffsetM;
	Hydrology(Hm, N, XYScale / 100.f);   // ríos excavados + lagos: modifica Hm y rellena GWaterCm/GFlow/GWaterDistM
	{
		const float HalfW = (N - 1) * XYScale * 0.5f;
		Trails(Hm, N, XYScale / 100.f, bCenterOnOrigin ? FVector(-HalfW, -HalfW, 0) : FVector::ZeroVector, XYScale);   // pistas, vados y claros
	}
	UE_LOG(LogDustlineTerrain, Display, TEXT("Hydrology done in %.1fs"), FPlatformTime::Seconds() - T0);
	for (int32 i = 0; i < N * N; ++i)
	{
		const float Meters = Hm[i];
		const uint16 V16 = (uint16)FMath::Clamp(FMath::RoundToInt(32768.f + Meters * 100.f / CmPerUnit), 0, 65535);
		Data[i] = V16;
		GHeightCm[i] = ((float)V16 - 32768.f) * CmPerUnit;
	}

	// Landscape actor
	const float Half = (N - 1) * XYScale * 0.5f;
	const FVector Loc = bCenterOnOrigin ? FVector(-Half, -Half, 0) : FVector::ZeroVector;
	GOrigin = Loc;
	ALandscape* L = World->SpawnActor<ALandscape>(ALandscape::StaticClass(), FTransform(FRotator::ZeroRotator, Loc, FVector(XYScale, XYScale, ZScale)));
	if (!L) { UE_LOG(LogDustlineTerrain, Error, TEXT("Spawn failed")); return nullptr; }
	const FGuid Guid = FGuid::NewGuid();
	L->SetLandscapeGuid(Guid);

	TMap<FGuid, TArray<uint16>> HeightData; HeightData.Add(FGuid(), MoveTemp(Data));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> Layers; Layers.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());
	L->Import(Guid, 0, 0, N - 1, N - 1, 2, 63, HeightData, nullptr, Layers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());
	L->StaticLightingLOD = FMath::DivideAndRoundUp(FMath::CeilLogTwo((N * N) / (2048 * 2048) + 1), (uint32)2);
	L->SetActorLocation(Loc);
	L->SetActorScale3D(FVector(XYScale, XYScale, ZScale));
	L->CreateLandscapeInfo();
	UE_LOG(LogDustlineTerrain, Display, TEXT("Landscape %dx%d created in %.1fs, %.0f m wide"), N, N, FPlatformTime::Seconds() - T0, Half * 2 / 100.f);
	return L;
#endif
}

float UDustlineTerrainLibrary::GetTerrainHeight(UObject* WorldContextObject, float X, float Y)
{
	if (GSize > 0)
	{
		const float Fx = (X - GOrigin.X) / GXYScale, Fy = (Y - GOrigin.Y) / GXYScale;
		if (Fx < 0 || Fy < 0 || Fx >= GSize - 1 || Fy >= GSize - 1) return -1e9f;
		const int32 Ix = (int32)Fx, Iy = (int32)Fy; const float U = Fx - Ix, V = Fy - Iy;
		const float A = GHeightCm[Iy * GSize + Ix], B = GHeightCm[Iy * GSize + Ix + 1], C = GHeightCm[(Iy + 1) * GSize + Ix], D = GHeightCm[(Iy + 1) * GSize + Ix + 1];
		return A * (1 - U) * (1 - V) + B * U * (1 - V) + C * (1 - U) * V + D * U * V;
	}
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World) return -1e9f;
	for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
	{
		const TOptional<float> Z = It->GetHeightAtLocation(FVector(X, Y, 0));
		if (Z.IsSet()) return Z.GetValue();
	}
	return -1e9f;
}

float UDustlineTerrainLibrary::GetSpawnYaw() { return GSpawnYaw; }

FVector UDustlineTerrainLibrary::FindSpawnLocation(UObject* WorldContextObject)
{
	if (GPois.Num() > 0 && GSize > 0)   // el campamento base, al principio de las pistas
	{
		const FVector2D P = GPois[0].P;
		return FVector(P.X, P.Y, SampleGrid(GHeightCm, P.X, P.Y, 0.f) + 200.f);
	}
	float Best = 1e18f; bool bFound = false; FVector OutLocation(0, 0, -1e9f);
	for (float R = 0; R < 150000.f && !bFound; R += 5000.f)
	{
		for (int32 A = 0; A < 24; ++A)
		{
			const float Ang = A * 2 * PI / 24.f;
			const float X = FMath::Cos(Ang) * R, Y = FMath::Sin(Ang) * R;
			const float Z = GetTerrainHeight(WorldContextObject, X, Y);
			if (Z < 500.f || Z > 6000.f) continue; // above water, below high alpine
			if (WaterDistAt(X, Y) < 20.f) continue;
			const float Zx = GetTerrainHeight(WorldContextObject, X + 600, Y), Zy = GetTerrainHeight(WorldContextObject, X, Y + 600);
			const float Slope = FMath::Max(FMath::Abs(Zx - Z), FMath::Abs(Zy - Z)) / 600.f;
			if (Slope < Best && Slope < 0.12f) { Best = Slope; OutLocation = FVector(X, Y, Z + 200.f); bFound = true; }
		}
	}
	return OutLocation;
}

AActor* UDustlineTerrainLibrary::ScatterInstances(UObject* WorldContextObject, UStaticMesh* Mesh, int32 Count, int32 Seed, float MinScale, float MaxScale,
	float MinZCm, float MaxZCm, float MaxSlope, float NoiseScale, float NoiseThreshold, bool bAlignToNormal, float ZOffsetCm,
	float CullEndCm, bool bCollision, FRotator PreRotation, const FString& Label)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World || !Mesh || GSize <= 0) { UE_LOG(LogDustlineTerrain, Error, TEXT("Scatter: missing world/mesh/terrain")); return nullptr; }
	FRandomStream Rng(Seed);
	const float Half = (GSize - 1) * GXYScale * 0.5f;
	const float Margin = 3000.f;
	TArray<FTransform> Xf; Xf.Reserve(Count);
	int32 Tries = 0;
	while (Xf.Num() < Count && Tries < Count * 40)
	{
		++Tries;
		const float X = GOrigin.X + Rng.FRandRange(Margin, 2 * Half - Margin);
		const float Y = GOrigin.Y + Rng.FRandRange(Margin, 2 * Half - Margin);
		if (X * X + Y * Y < 2500.f * 2500.f) continue; // clear area around the origin
		if (WaterDistAt(X, Y) < 3.f) continue;          // nada dentro de ríos/lagos ni pegado a la orilla
		if (SampleGrid(GTrailDistM, X, Y, 1e6f) < 7.5f + 0.5f * MaxScale * Mesh->GetBounds().BoxExtent.Size2D() / 100.f) continue;   // pistas despejadas (también del vuelo de las rocas grandes)
		{ bool bNear = false; for (const FPoi& P : GPois) if (FVector2D::DistSquared(P.P, FVector2D(X, Y)) < 4200.f * 4200.f) { bNear = true; break; } if (bNear) continue; }   // claros
		const float Z = GetTerrainHeight(WorldContextObject, X, Y);
		if (Z < MinZCm || Z > MaxZCm) continue;
		const float Zx = GetTerrainHeight(WorldContextObject, X + 200.f, Y), Zy = GetTerrainHeight(WorldContextObject, X, Y + 200.f);
		FVector N = FVector(-(Zx - Z) / 200.f, -(Zy - Z) / 200.f, 1.f).GetSafeNormal();
		if (N.Z < 1.f - MaxSlope) continue;
		if (NoiseScale > 0.f)
		{
			const float F = Fbm(X * NoiseScale, Y * NoiseScale, 3, (uint32)Seed + 77u);
			if (F < NoiseThreshold || Rng.FRand() > (F - NoiseThreshold) * 3.f + 0.15f) continue;
		}
		const float Sc = Rng.FRandRange(MinScale, MaxScale);
		FQuat Q = FQuat(FVector::UpVector, Rng.FRandRange(0.f, 2 * PI)) * PreRotation.Quaternion();
		if (bAlignToNormal) Q = FQuat::FindBetweenNormals(FVector::UpVector, N) * Q;
		Xf.Add(FTransform(Q, FVector(X, Y, Z + ZOffsetCm), FVector(Sc)));
	}
	AActor* A = World->SpawnActor<AActor>();
	if (!A) return nullptr;
#if WITH_EDITOR
	A->SetActorLabel(Label);
#endif
	UHierarchicalInstancedStaticMeshComponent* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(A, TEXT("Instances"));
	C->SetStaticMesh(Mesh);
	C->CreationMethod = EComponentCreationMethod::Instance;
	A->SetRootComponent(C);
	C->RegisterComponent();
	A->AddInstanceComponent(C);
	C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (CullEndCm > 0.f) { C->SetCullDistances(0, (int32)CullEndCm); }
	C->bAffectDistanceFieldLighting = false;
	C->AddInstances(Xf, false, true);
	C->BuildTreeIfOutdated(true, true);
	UE_LOG(LogDustlineTerrain, Display, TEXT("Scatter %s: %d/%d instances (%d tries)"), *Label, Xf.Num(), Count, Tries);
	return A;
}

UStaticMesh* UDustlineTerrainLibrary::CreateProceduralConifer(const FString& PackagePath, const FString& AssetName, int32 Seed, float HeightCm, float TrunkRadiusCm,
	int32 Whorls, int32 CardsPerWhorl, float CrownWidthCm, UMaterialInterface* BarkMaterial, UMaterialInterface* FoliageMaterial)
{
#if WITH_EDITOR
	auto BuildLOD = [&](FMeshDescription& MD, int32 LW, int32 LC, float WMul, float LMul)
	{
	FRandomStream Rng(Seed);
	FStaticMeshAttributes Attr(MD);
	Attr.Register();
	TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tan = Attr.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Sign = Attr.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector2f> UV = Attr.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Col = Attr.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> Slots = Attr.GetPolygonGroupMaterialSlotNames();
	UV.SetNumChannels(1);
	const FPolygonGroupID GBark = MD.CreatePolygonGroup(); Slots[GBark] = FName("Bark");
	const FPolygonGroupID GFol = MD.CreatePolygonGroup(); Slots[GFol] = FName("Foliage");

	auto AddTri = [&](FPolygonGroupID G, const FVector3f P[3], const FVector3f N[3], const FVector2f T[3], const FVector3f& Tangent)
	{
		FVertexInstanceID VI[3];
		for (int32 i = 0; i < 3; ++i)
		{
			const FVertexID V = MD.CreateVertex(); Pos[V] = P[i];
			VI[i] = MD.CreateVertexInstance(V);
			Nrm[VI[i]] = N[i]; Tan[VI[i]] = Tangent; Sign[VI[i]] = 1.f; UV.Set(VI[i], 0, T[i]); Col[VI[i]] = FVector4f(1, 1, 1, 1);
		}
		MD.CreatePolygon(G, TArray<FVertexInstanceID>{ VI[0], VI[1], VI[2] });
	};
	auto AddQuad = [&](FPolygonGroupID G, const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& D, const FVector3f& N, const FVector3f& Tg, bool bFlip)
	{
		// A-B-C-D around the quad; UVs: A(0,1) B(1,1) C(1,0) D(0,0)
		FVector2f ua(0, 1), ub(1, 1), uc(1, 0), ud(0, 0);
		if (bFlip) { ua.X = 1 - ua.X; ub.X = 1 - ub.X; uc.X = 1 - uc.X; ud.X = 1 - ud.X; }
		const FVector3f P1[3] = { A, B, C }, P2[3] = { A, C, D };
		const FVector3f N3[3] = { N, N, N };
		const FVector2f T1[3] = { ua, ub, uc }, T2[3] = { ua, uc, ud };
		AddTri(G, P1, N3, T1, Tg); AddTri(G, P2, N3, T2, Tg);
	};

	// ---- trunk: tapered 8-sided prism ----
	const int32 Seg = 8, Rings = 7;
	auto TrunkR = [&](float Z) { return TrunkRadiusCm * FMath::Pow(FMath::Clamp(1.f - Z / HeightCm, 0.f, 1.f), 0.85f) + 1.2f; };
	for (int32 r = 0; r < Rings; ++r)
	{
		const float Z0 = HeightCm * r / (float)Rings, Z1 = HeightCm * (r + 1) / (float)Rings;
		for (int32 s = 0; s < Seg; ++s)
		{
			const float A0 = 2 * PI * s / Seg, A1 = 2 * PI * (s + 1) / Seg;
			const FVector3f P00(FMath::Cos(A0) * TrunkR(Z0), FMath::Sin(A0) * TrunkR(Z0), Z0), P10(FMath::Cos(A1) * TrunkR(Z0), FMath::Sin(A1) * TrunkR(Z0), Z0);
			const FVector3f P01(FMath::Cos(A0) * TrunkR(Z1), FMath::Sin(A0) * TrunkR(Z1), Z1), P11(FMath::Cos(A1) * TrunkR(Z1), FMath::Sin(A1) * TrunkR(Z1), Z1);
			const float Am = 0.5f * (A0 + A1);
			const FVector3f N(FMath::Cos(Am), FMath::Sin(Am), 0.f);
			const FVector3f Tg(-FMath::Sin(Am), FMath::Cos(Am), 0.f);
			const float U0 = (float)s / Seg * 2.f, U1 = (float)(s + 1) / Seg * 2.f, V0 = Z0 / HeightCm * 4.f, V1 = Z1 / HeightCm * 4.f;
			const FVector3f Pa[3] = { P00, P01, P11 }, Pb[3] = { P00, P11, P10 };
			const FVector3f Nn[3] = { N, N, N };
			const FVector2f Ta[3] = { FVector2f(U0, V0), FVector2f(U0, V1), FVector2f(U1, V1) }, Tb[3] = { FVector2f(U0, V0), FVector2f(U1, V1), FVector2f(U1, V0) };
			AddTri(GBark, Pa, Nn, Ta, Tg); AddTri(GBark, Pb, Nn, Tb, Tg);
		}
	}

	// ---- foliage: whorls of drooping needle-spray cards ----
	for (int32 w = 0; w < LW; ++w)
	{
		const float T = (float)w / FMath::Max(1, LW - 1);
		const float Z = HeightCm * (0.14f + 0.84f * T);
		const float Len = LMul * CrownWidthCm * 0.5f * (FMath::Pow(1.f - T, 0.9f) * 0.92f + 0.10f) * Rng.FRandRange(0.88f, 1.12f);
		const float Phase = Rng.FRandRange(0.f, 2 * PI);
		const int32 Cards = FMath::Max(3, LC - (int32)(T * 2.f));
		for (int32 k = 0; k < Cards; ++k)
		{
			const float Th = Phase + 2 * PI * (k + Rng.FRandRange(-0.18f, 0.18f)) / Cards;
			const FVector3f D(FMath::Cos(Th), FMath::Sin(Th), 0.f);
			const FVector3f Side(-D.Y, D.X, 0.f);
			const float Droop = Len * FMath::Lerp(0.34f, 0.10f, T) + Rng.FRandRange(-0.04f, 0.04f) * Len;
			const float R0 = TrunkR(Z) * 0.6f;
			const float WBase = Len * 0.26f * WMul, WTip = Len * 0.62f * WMul;
			const FVector3f Nrm0 = FVector3f(D.X, D.Y, 0.62f).GetSafeNormal();
			// horizontal-ish card
			const FVector3f A = D * R0 - Side * WBase + FVector3f(0, 0, Z), B = D * R0 + Side * WBase + FVector3f(0, 0, Z);
			const FVector3f C = D * (R0 + Len) + Side * WTip + FVector3f(0, 0, Z - Droop), Dd = D * (R0 + Len) - Side * WTip + FVector3f(0, 0, Z - Droop);
			AddQuad(GFol, A, B, C, Dd, Nrm0, Side, Rng.FRand() < 0.5f);
			// vertical card for volume (follows the same axis, tilted from above)
			const float HV = Len * 0.34f;
			const FVector3f A2 = D * R0 + FVector3f(0, 0, Z + HV * 0.5f), B2 = D * R0 + FVector3f(0, 0, Z - HV * 0.5f);
			const FVector3f C2 = D * (R0 + Len * 0.92f) + FVector3f(0, 0, Z - Droop - HV * 0.2f), D2 = D * (R0 + Len * 0.92f) + FVector3f(0, 0, Z - Droop + HV * 0.9f);
			AddQuad(GFol, A2, B2, C2, D2, FVector3f(Side.X, Side.Y, 0.3f).GetSafeNormal(), D, Rng.FRand() < 0.5f);
		}
	}
	// leader tip
	for (int32 k = 0; k < 3; ++k)
	{
		const float Th = 2 * PI * k / 3.f + Rng.FRandRange(0.f, 1.f);
		const FVector3f D(FMath::Cos(Th), FMath::Sin(Th), 0.f), Side(-D.Y, D.X, 0.f);
		const float L = CrownWidthCm * 0.07f;
		const FVector3f A = FVector3f(0, 0, HeightCm) - Side * L * 0.25f, B = FVector3f(0, 0, HeightCm) + Side * L * 0.25f;
		const FVector3f C = FVector3f(0, 0, HeightCm + L * 2.2f) + Side * L * 0.05f, Dd = FVector3f(0, 0, HeightCm + L * 2.2f) - Side * L * 0.05f;
		AddQuad(GFol, A, B, C, Dd, D, Side, false);
	}

	};
	FMeshDescription MD0, MD1, MD2;
	BuildLOD(MD0, Whorls + 4, CardsPerWhorl + 3, 1.0f, 1.0f);
	BuildLOD(MD1, Whorls, CardsPerWhorl, 1.2f, 1.0f);
	BuildLOD(MD2, FMath::Max(5, Whorls / 2), 5, 1.9f, 1.08f);
	const FString PackageName = PackagePath + TEXT("/") + AssetName;
	UPackage* Pkg = CreatePackage(*PackageName);
	UStaticMesh* SM = NewObject<UStaticMesh>(Pkg, *AssetName, RF_Public | RF_Standalone);
	SM->GetStaticMaterials().Add(FStaticMaterial(BarkMaterial, FName("Bark")));
	SM->GetStaticMaterials().Add(FStaticMaterial(FoliageMaterial, FName("Foliage")));
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bMarkPackageDirty = true; Params.bBuildSimpleCollision = false; Params.bFastBuild = true;
	TArray<const FMeshDescription*> MDs; MDs.Add(&MD0); MDs.Add(&MD1); MDs.Add(&MD2);
	SM->SetAutoComputeLODScreenSize(false);
	SM->BuildFromMeshDescriptions(MDs, Params);
	{ const float Sz[3] = { 1.0f, 0.13f, 0.035f }; for (int32 l = 0; l < SM->GetNumSourceModels() && l < 3; ++l) SM->GetSourceModel(l).ScreenSize.Default = Sz[l]; }
	// trunk capsule collision (cheap; lets vehicles hit the trunk)
	if (!SM->GetBodySetup()) SM->CreateBodySetup();
	if (UBodySetup* BS = SM->GetBodySetup())
	{
		FKSphylElem E; E.Radius = FMath::Max(8.f, TrunkRadiusCm * 0.8f); E.Length = FMath::Max(10.f, HeightCm * 0.55f);
		E.Center = FVector(0, 0, HeightCm * 0.32f);
		BS->AggGeom.SphylElems.Add(E);
		BS->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		BS->InvalidatePhysicsData(); BS->CreatePhysicsMeshes();
	}
	FAssetRegistryModule::AssetCreated(SM);
	SM->MarkPackageDirty();
	return SM;
#else
	return nullptr;
#endif
}

// ======================================================================================
// Horneado de datos del mundo: máscara de superficies, agua para la física y mallas de agua
// ======================================================================================
int32 UDustlineTerrainLibrary::BakeWorldData(UObject* WorldContextObject, UMaterialInterface* WaterMaterial)
{
#if WITH_EDITOR
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World || GSize <= 0 || GWaterCm.Num() != GSize * GSize) { UE_LOG(LogDustlineTerrain, Error, TEXT("Bake: hay que crear antes el terreno en esta sesión")); return 0; }
	const double T0 = FPlatformTime::Seconds();
	const int32 N = GSize; const float Half = (N - 1) * GXYScale * 0.5f, Size = 2.f * Half;
	auto H = [&](float X, float Y) { return SampleGrid(GHeightCm, X, Y, 0.f); };
	auto Sm = [](float A, float B, float X) { const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f); return T * T * (3.f - 2.f * T); };

	// ---- 1. máscara 2048² (R tierra, G barro, B hierba alta, A grava) ----
	const int32 M = 2048;
	TArray<uint8> RGBA; RGBA.SetNumUninitialized(M * M * 4);
	FCriticalSection StatLock; int32 StatN = 0, StatA = 0, StatS = 0, StatH = 0, StatSl = 0, StatD = 0, StatEdge = 0, StatEdgeD = 0;
	ParallelFor(M, [&](int32 py)
	{
		for (int32 px = 0; px < M; ++px)
		{
			const float X = -Half + (px + 0.5f) / M * Size, Y = -Half + (py + 0.5f) / M * Size;
			const float Z = H(X, Y);
			const float Zx = H(X + 200.f, Y), Zy = H(X, Y + 200.f);
			const float Nz = FVector(-(Zx - Z) / 200.f, -(Zy - Z) / 200.f, 1.f).GetSafeNormal().Z;
			const float Slope = 1.f - Nz, Flat = Sm(0.88f, 0.97f, Nz);
			const float Wd = WaterDistAt(X, Y);
			const float East = FMath::Clamp(X / Half, -1.f, 1.f) * 0.5f + 0.5f;
			const uint32 S = 1337u;
			const float nA = Fbm(X / 6000.f, Y / 6000.f, 4, S + 11), nB = Fbm(X / 3500.f + 31.f, Y / 3500.f - 7.f, 4, S + 23);
			const float nC = Fbm(X / 9000.f - 5.f, Y / 9000.f + 13.f, 4, S + 37), nD = Fbm(X / 2200.f + 3.f, Y / 2200.f + 9.f, 3, S + 51);
			// tierra: claros de suelo desnudo, laderas medias de suelo fino, el este seco y la alta montaña pelada
			// las laderas bajas y medias conservan la hierba; el suelo desnudo es de claros, del este seco y de las laderas altas
			float Dirt = 0.9f * Sm(0.60f, 0.72f, nA) + 0.35f * Sm(0.16f, 0.26f, Slope) * Sm(12000.f, 20000.f, Z) + 0.3f * Sm(0.5f, 0.95f, East) * Sm(0.55f, 0.68f, nD) + 0.25f * Sm(23000.f, 28000.f, Z);
			// barro permanente: vegas junto al agua y hondonadas bajas
			float Mud = Sm(22.f, 5.f, Wd) * Flat * Sm(0.42f, 0.55f, nB) * (Wd > 0.f ? 1.f : 0.f) + Sm(0.62f, 0.72f, nB) * Sm(5000.f, 1500.f, Z) * Flat;
			// hierba alta: praderas llanas de media altura, más en el oeste húmedo
			float Tall = Sm(0.40f, 0.54f, nC) * Sm(0.82f, 0.93f, Nz) * Sm(300.f, 1200.f, Z) * (1.f - Sm(19000.f, 23000.f, Z)) * (0.7f + 0.3f * (1.f - East));
			// grava: lechos y orillas de río, pedreras al pie de las paredes de roca, manchas en la montaña
			float Grav = Sm(7.f, 1.5f, Wd) + 0.8f * Sm(0.14f, 0.24f, Slope) * Sm(14000.f, 21000.f, Z) + 0.6f * Sm(0.64f, 0.74f, nD) * Sm(12000.f, 18000.f, Z);
			if ((px & 7) == 0 && (py & 7) == 0)
			{
				FScopeLock L(&StatLock);
				++StatN; if (Sm(0.60f, 0.72f, nA) > 0.3f) ++StatA; if (0.3f * Sm(0.16f, 0.26f, Slope) > 0.15f) ++StatS; if (Z > 23000.f) ++StatH; if (Slope > 0.16f) ++StatSl; if (Dirt > 0.3f) ++StatD;
				if (FMath::Abs(X) > Half * 0.83f || FMath::Abs(Y) > Half * 0.83f) { ++StatEdge; if (Dirt > 0.3f) ++StatEdgeD; }
			}
			{   // pistas: calzada de tierra compactada con grava en el centro, cunetas con hierba, vados de grava
				const float Td = SampleGrid(GTrailDistM, X, Y, 1e6f);
				const float Road = Sm(4.4f, 3.0f, Td), Shoulder = Sm(7.5f, 4.0f, Td);
				Dirt = FMath::Max(Dirt, 0.92f * Road); Grav = FMath::Max(Grav * (1.f - Road), 0.45f * Sm(1.6f, 0.4f, Td) + 0.25f * Road);
				Mud *= 1.f - 0.6f * Road; Tall *= 1.f - Shoulder;
				{   // barrizales: tramos de la calzada (~20 %) con barro profundo y suelo batido, de 10-25 m
					const float Patch = SmoothStep(0.55f, 0.62f, Fbm(X * 0.0009f - 11.f, Y * 0.0009f + 7.f, 2, 9101u));
					if (Patch > 0.f && Td < 3.6f) { const float Pm = Patch * Sm(3.6f, 2.2f, Td); Mud = FMath::Max(Mud, 0.95f * Pm); Dirt *= 1.f - Pm; }
				}
				const int32 gx = FMath::Clamp(FMath::RoundToInt((X - GOrigin.X) / GXYScale), 0, N - 1), gy = FMath::Clamp(FMath::RoundToInt((Y - GOrigin.Y) / GXYScale), 0, N - 1);
				if (GFord.Num() == N * N && GFord[gy * N + gx]) { Grav = 1.f; Mud = 0.f; }
				else if (Mud > 0.5f) Grav = 0.f;   // en el barrizal no hay grava
				for (const FPoi& Pp : GPois) { const float D = FVector2D::Distance(Pp.P, FVector2D(X, Y)) / 100.f; if (D < 30.f) { Tall *= Sm(14.f, 30.f, D); Dirt = FMath::Max(Dirt, 0.35f * Sm(18.f, 8.f, D)); } }
			}
			Dirt = FMath::Clamp(Dirt, 0.f, 1.f); Mud = FMath::Clamp(Mud, 0.f, 1.f); Grav = FMath::Clamp(Grav, 0.f, 1.f);
			Tall = FMath::Clamp(Tall * (1.f - 0.7f * Dirt) * (1.f - 0.6f * Mud) * (1.f - 0.8f * Grav), 0.f, 1.f);
			uint8* P = &RGBA[(py * M + px) * 4];
			P[0] = (uint8)FMath::RoundToInt(Dirt * 255.f); P[1] = (uint8)FMath::RoundToInt(Mud * 255.f); P[2] = (uint8)FMath::RoundToInt(Tall * 255.f); P[3] = (uint8)FMath::RoundToInt(Grav * 255.f);
		}
	});
	UE_LOG(LogDustlineTerrain, Display, TEXT("MASKSTAT n=%d noise=%.2f slopeTerm=%.2f high=%.2f slope>0.16=%.2f dirt=%.2f edge=%.2f edgeDirt=%.2f"), StatN, StatA / (float)StatN, StatS / (float)StatN, StatH / (float)StatN, StatSl / (float)StatN, StatD / (float)StatN, StatEdge / (float)StatN, StatEdgeD / FMath::Max(1.f, (float)StatEdge));
	{
		TArray<uint8> BGRA; BGRA.SetNumUninitialized(M * M * 4);
		for (int32 i = 0; i < M * M; ++i) { BGRA[i * 4 + 0] = RGBA[i * 4 + 2]; BGRA[i * 4 + 1] = RGBA[i * 4 + 1]; BGRA[i * 4 + 2] = RGBA[i * 4 + 0]; BGRA[i * 4 + 3] = RGBA[i * 4 + 3]; }
		const TCHAR* TexPath = TEXT("/Game/Terrain/T_SurfaceMask");
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Terrain/T_SurfaceMask.T_SurfaceMask"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		bool bNew = false;
		if (!Tex) { UPackage* Pkg = CreatePackage(TexPath); Tex = NewObject<UTexture2D>(Pkg, TEXT("T_SurfaceMask"), RF_Public | RF_Standalone); bNew = true; }
		Tex->PreEditChange(nullptr);
		Tex->Source.Init(M, M, 1, 1, TSF_BGRA8, BGRA.GetData());
		Tex->SRGB = false; Tex->CompressionSettings = TC_VectorDisplacementmap; Tex->AddressX = TA_Clamp; Tex->AddressY = TA_Clamp;
		Tex->PostEditChange();
		if (bNew) FAssetRegistryModule::AssetCreated(Tex);
		Tex->MarkPackageDirty();
	}
	// ---- 2. world.bin para la física (máscara + corriente y profundidad del agua) ----
	{
		const int32 FN = 2048;   // misma resolución que el terreno (2 m): con 4 m el nivel de los arroyos en cuesta "se derramaba" a la orilla
		TArray<uint8> Out; Out.Reserve(16 + M * M * 4 + FN * FN * 4);
		auto PutI = [&](int32 V) { Out.Append((uint8*)&V, 4); }; auto PutF = [&](float V) { Out.Append((uint8*)&V, 4); };
		Out.Append((const uint8*)"DLW3", 4); PutI(M); PutI(FN); PutF(Half);
		Out.Append(RGBA);
		for (int32 py = 0; py < FN; ++py) for (int32 px = 0; px < FN; ++px)
		{
			const float X = -Half + (px + 0.5f) / FN * Size, Y = -Half + (py + 0.5f) / FN * Size;
			const float Vx = SampleGrid(GFlowX, X, Y, 0.f), Vy = SampleGrid(GFlowY, X, Y, 0.f);
			const float Z = H(X, Y);
			// nivel del agua (vecino más próximo: la interpolación bilineal del nivel mezclaría con -1e9); el mar está a z=0
			const int32 gx = FMath::Clamp(FMath::RoundToInt((X - GOrigin.X) / GXYScale), 0, N - 1), gy = FMath::Clamp(FMath::RoundToInt((Y - GOrigin.Y) / GXYScale), 0, N - 1);
			float Wl = GWaterCm[gy * N + gx]; if (Z < 0.f) Wl = FMath::Max(Wl, 0.f);
			const uint16 Lv = Wl > -1e8f ? (uint16)FMath::Clamp(FMath::RoundToInt(Wl + 1000.f), 1, 65535) : 0;
			Out.Add((uint8)(int8)FMath::Clamp(FMath::RoundToInt(Vx * 20.f), -127, 127));
			Out.Add((uint8)(int8)FMath::Clamp(FMath::RoundToInt(Vy * 20.f), -127, 127));
			Out.Add((uint8)(Lv & 0xFF)); Out.Add((uint8)(Lv >> 8));
		}
		const FString Dir = FPaths::ProjectContentDir() / TEXT("Data");
		IFileManager::Get().MakeDirectory(*Dir, true);
		FFileHelper::SaveArrayToFile(Out, *(Dir / TEXT("world.bin")));
		// puntos de interés (nombre;tipo;x;y;z) para el juego
		FString Txt; for (const FPoi& P : GPois) Txt += FString::Printf(TEXT("%s;%d;%.0f;%.0f;%.0f\n"), *P.Name, P.Kind, P.P.X, P.P.Y, SampleGrid(GHeightCm, P.P.X, P.P.Y, 0.f));
		FFileHelper::SaveStringToFile(Txt, *(Dir / TEXT("pois.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		// pistas (polilíneas en cm, un punto cada ~6 m) para pruebas y futuras ayudas de navegación
		FString Tr; for (const TArray<FVector2D>& L : GTrailLines) { for (int32 i = 0; i + 1 < L.Num(); ++i) Tr += FString::Printf(TEXT("%.0f,%.0f;"), L[i].X, L[i].Y); Tr += FString::Printf(TEXT("%.0f,%.0f\n"), L.Last().X, L.Last().Y); }
		FFileHelper::SaveStringToFile(Tr, *(Dir / TEXT("trails.txt")));
		// mapa 1024² (relieve sombreado, agua, pistas) para la pantalla de mapa
		const int32 MN = 1024; TArray<FColor> Img; Img.SetNumUninitialized(MN * MN);
		float Zlo = 1e9f, Zhi = -1e9f; for (float V : GHeightCm) { Zlo = FMath::Min(Zlo, V); Zhi = FMath::Max(Zhi, V); }
		Zlo = FMath::Max(Zlo, 0.f);
		ParallelFor(MN, [&](int32 py)
		{
			for (int32 px = 0; px < MN; ++px)
			{
				const float X = -Half + (px + 0.5f) / MN * Size, Y = -Half + (py + 0.5f) / MN * Size;
				const float Z = H(X, Y), Zx = H(X + 400.f, Y), Zy = H(X, Y + 400.f);
				const FVector Nn = FVector(-(Zx - Z) / 400.f, -(Zy - Z) / 400.f, 1.f).GetSafeNormal();
				const float Shade = FMath::Clamp(FVector::DotProduct(Nn, FVector(-0.5f, -0.6f, 0.62f).GetSafeNormal()), 0.f, 1.f);
				const float T = FMath::Clamp((Z - Zlo) / (Zhi - Zlo), 0.f, 1.f);
				FLinearColor Base = FMath::Lerp(FLinearColor(0.30f, 0.38f, 0.22f), FLinearColor(0.55f, 0.50f, 0.40f), Sm(0.35f, 0.75f, T));
				Base = FMath::Lerp(Base, FLinearColor(0.85f, 0.85f, 0.83f), Sm(0.82f, 0.95f, T));
				FLinearColor Col = Base * (0.45f + 0.75f * Shade); Col.A = 1.f;
				const int32 gx = FMath::Clamp(FMath::RoundToInt((X - GOrigin.X) / GXYScale), 0, N - 1), gy = FMath::Clamp(FMath::RoundToInt((Y - GOrigin.Y) / GXYScale), 0, N - 1);
				if (GWaterCm[gy * N + gx] > -1e8f || Z < 0.f) Col = FLinearColor(0.16f, 0.36f, 0.58f);
				const float Td = SampleGrid(GTrailDistM, X, Y, 1e6f);
				if (Td < 5.f) Col = FMath::Lerp(Col, FLinearColor(0.96f, 0.86f, 0.62f), Sm(5.f, 2.f, Td));
				Img[py * MN + px] = Col.ToFColor(false);
			}
		});
		TArray64<uint8> Png; FImageUtils::PNGCompressImageArray(MN, MN, TArrayView64<const FColor>(Img.GetData(), Img.Num()), Png);
		FFileHelper::SaveArrayToFile(Png, *(Dir / TEXT("map.png")));
	}
	// ---- 3. mallas de agua de ríos y lagos, por baldosas de 128x128 celdas ----
	int32 Meshes = 0, Quads = 0;
	TArray<float> Dil = GWaterCm;   // nivel extendido una celda hacia la orilla (el borde de la malla queda bajo el terreno)
	for (int32 y = 0; y < N; ++y) for (int32 x = 0; x < N; ++x)
	{
		const int32 i = y * N + x; if (GWaterCm[i] > -1e8f) continue;
		float B = -1e9f;
		for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
		{ const int32 xx = x + dx, yy = y + dy; if (xx >= 0 && yy >= 0 && xx < N && yy < N) B = FMath::Max(B, GWaterCm[yy * N + xx]); }
		Dil[i] = B;
	}
	const int32 TS = 128;
	for (int32 ty = 0; ty * TS < N - 1; ++ty) for (int32 tx = 0; tx * TS < N - 1; ++tx)
	{
		FMeshDescription MD; FStaticMeshAttributes Attr(MD); Attr.Register();
		TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tan = Attr.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Sign = Attr.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> UV = Attr.GetVertexInstanceUVs();
		UV.SetNumChannels(1);
		const FPolygonGroupID G = MD.CreatePolygonGroup(); Attr.GetPolygonGroupMaterialSlotNames()[G] = FName("Water");
		TMap<int32, FVertexInstanceID> VMap; int32 TQ = 0;
		auto Vtx = [&](int32 gx, int32 gy) -> FVertexInstanceID
		{
			const int32 k = gy * N + gx;
			if (FVertexInstanceID* F = VMap.Find(k)) return *F;
			const FVertexID V = MD.CreateVertex();
			Pos[V] = FVector3f(GOrigin.X + gx * GXYScale, GOrigin.Y + gy * GXYScale, Dil[k] - 3.f);
			const FVertexInstanceID I = MD.CreateVertexInstance(V);
			Nrm[I] = FVector3f(0, 0, 1); Tan[I] = FVector3f(1, 0, 0); Sign[I] = 1.f; UV.Set(I, 0, FVector2f(gx * GXYScale / 1000.f, gy * GXYScale / 1000.f));
			VMap.Add(k, I); return I;
		};
		for (int32 y = ty * TS; y < FMath::Min((ty + 1) * TS, N - 1); ++y) for (int32 x = tx * TS; x < FMath::Min((tx + 1) * TS, N - 1); ++x)
		{
			const int32 a = y * N + x, b = a + 1, c = a + N, d = a + N + 1;
			if (GWaterCm[a] < -1e8f && GWaterCm[b] < -1e8f && GWaterCm[c] < -1e8f && GWaterCm[d] < -1e8f) continue;
			if (Dil[a] < -1e8f || Dil[b] < -1e8f || Dil[c] < -1e8f || Dil[d] < -1e8f) continue;
			if (!FMath::IsFinite(Dil[a]) || !FMath::IsFinite(Dil[b]) || !FMath::IsFinite(Dil[c]) || !FMath::IsFinite(Dil[d])) continue;
			const FVertexInstanceID A = Vtx(x, y), B = Vtx(x + 1, y), C = Vtx(x, y + 1), D = Vtx(x + 1, y + 1);
			MD.CreatePolygon(G, TArray<FVertexInstanceID>{ A, C, D }); MD.CreatePolygon(G, TArray<FVertexInstanceID>{ A, D, B });
			++TQ;
		}
		if (TQ == 0) continue;
		Quads += TQ;
		const FString Name = FString::Printf(TEXT("SM_Water_%02d_%02d"), tx, ty);
		UPackage* Pkg = CreatePackage(*(TEXT("/Game/Water/Rivers/") + Name));
		UStaticMesh* SM = NewObject<UStaticMesh>(Pkg, *Name, RF_Public | RF_Standalone);
		SM->GetStaticMaterials().Add(FStaticMaterial(WaterMaterial, FName("Water")));
		UStaticMesh::FBuildMeshDescriptionsParams Params; Params.bMarkPackageDirty = true; Params.bBuildSimpleCollision = false; Params.bFastBuild = true;
		SM->BuildFromMeshDescriptions(TArray<const FMeshDescription*>{ &MD }, Params);
		FAssetRegistryModule::AssetCreated(SM); SM->MarkPackageDirty();
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		A->SetActorLabel(Name); A->Tags.Add(FName("DustlineWater"));
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetStaticMesh(SM); C->SetMaterial(0, WaterMaterial); C->SetCastShadow(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // la física lee el nivel del agua de world.bin
		++Meshes;
	}
	UE_LOG(LogDustlineTerrain, Display, TEXT("BAKE done in %.1fs: mask %d², %d water meshes, %d quads"), FPlatformTime::Seconds() - T0, M, Meshes, Quads);
	return Meshes;
#else
	return 0;
#endif
}

UStaticMesh* UDustlineTerrainLibrary::CreateProceduralGrass(const FString& PackagePath, const FString& AssetName, int32 Seed, float HeightCm, int32 Blades, UMaterialInterface* Material)
{
#if WITH_EDITOR
	auto Build = [&](FMeshDescription& MD, int32 NB, int32 Segs, float WMul)
	{
		FRandomStream Rng(Seed);
		FStaticMeshAttributes Attr(MD); Attr.Register();
		TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tan = Attr.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Sign = Attr.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> UV = Attr.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector4f> Col = Attr.GetVertexInstanceColors();
		UV.SetNumChannels(1);
		const FPolygonGroupID G = MD.CreatePolygonGroup(); Attr.GetPolygonGroupMaterialSlotNames()[G] = FName("Grass");
		for (int32 b = 0; b < NB; ++b)
		{
			// cada hoja: tira de Segs tramos que se estrecha y se curva hacia fuera; color de vértice R = altura relativa, G = tono por hoja
			const float Ang = Rng.FRandRange(0.f, 2 * PI), R0 = FMath::Sqrt(Rng.FRand()) * 22.f;
			const FVector3f Base(FMath::Cos(Ang) * R0, FMath::Sin(Ang) * R0, -2.f);
			const float Yaw = Ang + Rng.FRandRange(-0.9f, 0.9f);
			const FVector3f Out(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.f), Side(-Out.Y, Out.X, 0.f);
			const float Hh = HeightCm * Rng.FRandRange(0.55f, 1.15f), Bend = Rng.FRandRange(0.15f, 0.55f), W0 = Rng.FRandRange(1.0f, 1.8f) * WMul;
			const float Tone = Rng.FRand();
			TArray<FVertexInstanceID> L, Rr;
			for (int32 s = 0; s <= Segs; ++s)
			{
				const float T = (float)s / Segs;
				const FVector3f C = Base + FVector3f(0, 0, Hh * T) + Out * (Bend * Hh * T * T);
				const float Wd = W0 * (1.f - T * 0.92f);
				const FVector3f Fwd = (FVector3f(0, 0, Hh) + Out * (2.f * Bend * Hh * T)).GetSafeNormal();
				FVector3f N = FVector3f::CrossProduct(Side, Fwd).GetSafeNormal(); N = (N + FVector3f(0, 0, 0.8f)).GetSafeNormal();
				for (int32 e = 0; e < 2; ++e)
				{
					const FVertexID V = MD.CreateVertex(); Pos[V] = C + Side * (e == 0 ? -Wd : Wd);
					const FVertexInstanceID I = MD.CreateVertexInstance(V);
					Nrm[I] = N; Tan[I] = Side; Sign[I] = 1.f; UV.Set(I, 0, FVector2f((float)e, 1.f - T)); Col[I] = FVector4f(T, Tone, 0, 1);
					(e == 0 ? L : Rr).Add(I);
				}
			}
			for (int32 s = 0; s < Segs; ++s)
			{
				MD.CreatePolygon(G, TArray<FVertexInstanceID>{ L[s], Rr[s], Rr[s + 1] });
				MD.CreatePolygon(G, TArray<FVertexInstanceID>{ L[s], Rr[s + 1], L[s + 1] });
			}
		}
	};
	FMeshDescription MD0, MD1;
	Build(MD0, Blades, 3, 1.f);
	Build(MD1, FMath::Max(6, Blades / 3), 2, 1.9f);
	const FString PackageName = PackagePath + TEXT("/") + AssetName;
	UPackage* Pkg = CreatePackage(*PackageName);
	UStaticMesh* SM = NewObject<UStaticMesh>(Pkg, *AssetName, RF_Public | RF_Standalone);
	SM->GetStaticMaterials().Add(FStaticMaterial(Material, FName("Grass")));
	UStaticMesh::FBuildMeshDescriptionsParams Params; Params.bMarkPackageDirty = true; Params.bBuildSimpleCollision = false; Params.bFastBuild = true;
	SM->SetAutoComputeLODScreenSize(false);
	SM->BuildFromMeshDescriptions(TArray<const FMeshDescription*>{ &MD0, &MD1 }, Params);
	if (SM->GetNumSourceModels() > 1) { SM->GetSourceModel(0).ScreenSize.Default = 1.f; SM->GetSourceModel(1).ScreenSize.Default = 0.06f; }
	FAssetRegistryModule::AssetCreated(SM); SM->MarkPackageDirty();
	return SM;
#else
	return nullptr;
#endif
}
