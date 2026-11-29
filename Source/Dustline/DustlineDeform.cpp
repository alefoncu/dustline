#include "DustlineCar.h"
#include "DustlineCarParts.h"
#include "ProceduralMeshComponent.h"

/*
 * Chapa abollada: la carrocería (malla procedural, subdividida a ~14 cm) guarda su forma original y un desplazamiento por
 * vértice. Cada golpe empuja los vértices cercanos hacia dentro con una caída suave y algo de arrugado irregular; las normales
 * se rehacen por triángulo (la chapa doblada brilla en facetas). Los golpes se acumulan hasta pasar por el taller.
 */
namespace
{
	// ruido barato y estable por posición (arrugas que no cambian de un golpe a otro)
	float Crumple(const FVector& P)
	{
		const float A = FMath::Sin(P.X * 0.071f + P.Y * 0.043f) * FMath::Sin(P.Y * 0.089f - P.Z * 0.057f) * FMath::Sin(P.Z * 0.063f + P.X * 0.037f);
		return 0.7f + 0.6f * (0.5f + 0.5f * A);
	}
	constexpr float MaxDentCm = 48.f;
}

void ADustlineCar::SnapshotBody()
{
	BodyRest.Reset(); PendingDents.Reset(); DentSum = 0.f;
	if (!Body) return;
	for (int32 s = 0; s < Body->GetNumSections(); ++s)
	{
		const FProcMeshSection* Sec = Body->GetProcMeshSection(s);
		if (!Sec || Sec->ProcVertexBuffer.Num() == 0) continue;
		FBodyRest& R = BodyRest.AddDefaulted_GetRef();
		R.Sec = s;
		R.P.Reserve(Sec->ProcVertexBuffer.Num()); R.N.Reserve(Sec->ProcVertexBuffer.Num());
		for (const FProcMeshVertex& V : Sec->ProcVertexBuffer) { R.P.Add(V.Position); R.N.Add(V.Normal); }
		R.Off.Init(FVector::ZeroVector, R.P.Num()); R.Dead.Init(0, Sec->ProcIndexBuffer.Num() / 3);
		R.I.Reserve(Sec->ProcIndexBuffer.Num()); for (uint32 Ix : Sec->ProcIndexBuffer) R.I.Add((int32)Ix);
	}
}

void ADustlineCar::AddDent(const FVector& WorldP, const FVector& WorldDir, float DepthCm, float RadiusCm)
{
	if (DepthCm < 0.3f || PendingDents.Num() > 32) return;
	const FTransform& A = GetActorTransform();
	PendingDents.Add({ A.InverseTransformPosition(WorldP), A.InverseTransformVectorNoScale(WorldDir.GetSafeNormal()), DepthCm, RadiusCm });
}

void ADustlineCar::ApplyDents()
{
	if (PendingDents.Num() == 0 || !Body || BodyRest.Num() == 0) { PendingDents.Reset(); return; }
	const FTransform& A = GetActorTransform();
	const FTransform& BT = Body->GetComponentTransform();
	TArray<bool> Dirty; Dirty.Init(false, BodyRest.Num());
	for (const FDent& D : PendingDents)
	{
		const FVector Lp = BT.InverseTransformPosition(A.TransformPosition(D.P));
		const FVector Ld = BT.InverseTransformVectorNoScale(A.TransformVectorNoScale(D.Dir)).GetSafeNormal();
		// el punto de choque puede quedar algo fuera de la chapa (caja de colisión, roca irregular): se busca el vértice más
		// cercano y la abolladura se centra en él si está a menos de un radio
		FVector Ctr = Lp; float Best = FMath::Square(D.Radius);
		for (const FBodyRest& R : BodyRest) for (int32 v = 0; v < R.P.Num(); ++v) { const float Dd = FVector::DistSquared(R.P[v] + R.Off[v], Lp); if (Dd < Best) { Best = Dd; Ctr = R.P[v] + R.Off[v]; } }
		const float R2 = D.Radius * D.Radius;
		for (int32 r = 0; r < BodyRest.Num(); ++r)
		{
			FBodyRest& R = BodyRest[r];
			for (int32 v = 0; v < R.P.Num(); ++v)
			{
				const FVector Cur = R.P[v] + R.Off[v];
				const float D2 = FVector::DistSquared(Cur, Ctr); if (D2 >= R2) continue;
				// golpes fuertes: pliegues concéntricos alrededor del impacto (chapa arrugada, no solo hundida)
				const float Rip = D.Depth > 9.f ? 0.8f + 0.5f * FMath::Cos(FMath::Sqrt(D2) * 0.24f) : 1.f;
				const float W = FMath::Square(1.f - D2 / R2) * Crumple(R.P[v]) * Rip;
				FVector O = R.Off[v] + Ld * (D.Depth * W);
				if (O.SizeSquared() > MaxDentCm * MaxDentCm) O = O.GetSafeNormal() * MaxDentCm;
				R.Off[v] = O; Dirty[r] = true;
			}
		}
		DentSum += D.Depth;
		// luna alcanzada por un golpe serio: se rompe en el área del impacto
		if (D.Depth >= 7.f) { BreakGlass(Ctr, D.Radius * 0.85f); for (int32 r = 0; r < BodyRest.Num(); ++r) if (BodyRest[r].Sec == SGlass) Dirty[r] = true; }
	}
	PendingDents.Reset();
	for (int32 r = 0; r < BodyRest.Num(); ++r) if (Dirty[r])
	{
		const FBodyRest& R = BodyRest[r];
		TArray<FVector> Pos; Pos.SetNumUninitialized(R.P.Num()); for (int32 v = 0; v < R.P.Num(); ++v) Pos[v] = R.P[v] + R.Off[v];
		// triángulos rotos (cristal): se pliegan sobre su centro y desaparecen
		for (int32 t = 0; t < R.Dead.Num(); ++t) if (R.Dead[t] && t * 3 + 2 < R.I.Num())
		{
			const int32 a = R.I[t * 3], b = R.I[t * 3 + 1], c = R.I[t * 3 + 2];
			const FVector Cn = (Pos[a] + Pos[b] + Pos[c]) / 3.f; Pos[a] = Pos[b] = Pos[c] = Cn;
		}
		TArray<FVector> Nrm = R.N;
		// cada vértice es de un solo triángulo: su normal gira lo mismo que la cara al doblarse
		for (int32 t = 0; t + 2 < R.I.Num(); t += 3)
		{
			const int32 a = R.I[t], b = R.I[t + 1], c = R.I[t + 2];
			const FVector F0 = FVector::CrossProduct(R.P[b] - R.P[a], R.P[c] - R.P[a]).GetSafeNormal();
			const FVector F1 = FVector::CrossProduct(Pos[b] - Pos[a], Pos[c] - Pos[a]).GetSafeNormal();
			if (F0.IsNearlyZero() || F1.IsNearlyZero()) continue;
			const FQuat Rot = FQuat::FindBetweenNormals(F0, F1);
			for (int32 k : { a, b, c }) Nrm[k] = Rot.RotateVector(R.N[k]);
		}
		Body->UpdateMeshSection_LinearColor(R.Sec, Pos, Nrm, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>());
	}
}

void ADustlineCar::RestoreBody()
{
	PendingDents.Reset(); DentSum = 0.f;
	for (float& B : WheelBend) B = 0.f;
	if (!Body) return;
	for (FBodyRest& R : BodyRest)
	{
		bool bAny = false; for (const FVector& O : R.Off) if (!O.IsNearlyZero()) { bAny = true; break; }
		for (uint8& D : R.Dead) if (D) { bAny = true; D = 0; }
		if (!bAny) continue;
		for (FVector& O : R.Off) O = FVector::ZeroVector;
		Body->UpdateMeshSection_LinearColor(R.Sec, R.P, R.N, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>());
	}
}

// Rompe las lunas dentro de un radio (coordenadas de la malla de la carrocería): cada triángulo de cristal cercano se
// pierde con probabilidad creciente hacia el centro, así queda un hueco irregular y astillas colgando en el borde.
void ADustlineCar::BreakGlass(const FVector& Ctr, float RadiusCm)
{
	if (!Body) return;
	int32 Killed = 0; FVector Sum = FVector::ZeroVector;
	for (FBodyRest& R : BodyRest)
	{
		if (R.Sec != SGlass) continue;
		for (int32 t = 0; t < R.Dead.Num(); ++t)
		{
			if (R.Dead[t] || t * 3 + 2 >= R.I.Num()) continue;
			const int32 a = R.I[t * 3], b = R.I[t * 3 + 1], c = R.I[t * 3 + 2];
			const FVector Cn = ((R.P[a] + R.Off[a]) + (R.P[b] + R.Off[b]) + (R.P[c] + R.Off[c])) / 3.f;
			const float D = FVector::Dist(Cn, Ctr);
			if (D > RadiusCm) continue;
			const float Pr = FMath::Clamp(1.25f - 0.9f * D / FMath::Max(RadiusCm, 1.f), 0.f, 1.f);
			if (FMath::FRand() < Pr) { R.Dead[t] = 1; ++Killed; Sum += Cn; }
		}
	}
	if (Killed > 0)
	{
		const FVector Wc = Body->GetComponentTransform().TransformPosition(Sum / Killed);
		SpawnDebris(Wc, FVector(0, 0, 1), 2, FMath::Clamp(Killed / 3, 2, 8), 160.f);
		SndGlass = FMath::Max(SndGlass, FMath::Clamp(0.4f + Killed / 25.f, 0.4f, 1.f));
	}
}
