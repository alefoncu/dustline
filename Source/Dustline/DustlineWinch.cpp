#include "DustlineCar.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "CollisionQueryParams.h"

/*
 * Cabrestante (F: enganchar/soltar al objeto más cercano por delante, V: recoger, X: soltar cable).
 * Modelo (como en los juegos de referencia): una restricción de distancia unilateral. El cable solo tira cuando la distancia al anclaje
 * supera la longitud del cable; el tambor recoge longitud hasta una fuerza máxima y el anclaje tiene su propia resistencia (un pino
 * joven cede, una roca no). El cable nunca se rompe.
 */
FVector ADustlineCar::WinchPointWorld() const
{
	return GetActorLocation() / 100.0 + GetActorQuat().RotateVector(FVector(0.5f * Sp.BodyL - ComX + 0.05f, 0.f, Sp.BodyBot + 0.30f));
}

void ADustlineCar::WinchToggle()
{
	if (bWinch) { bWinch = false; Toast = TEXT("Cabrestante: cable suelto"); ToastT = Clock; return; }
	const FVector Wp = WinchPointWorld();
	FCollisionQueryParams Prm(SCENE_QUERY_STAT(DustlineWinch), false, this);
	float BestD = 1e9f; FHitResult BestH; bool bFound = false;
	const FQuat Q = GetActorQuat();
	for (int32 yi = -4; yi <= 4; ++yi) for (int32 pi = -1; pi <= 2; ++pi)
	{
		const float Yaw = yi * 9.f, Pit = pi * 7.f - 3.f;
		const FVector Dir = Q.RotateVector(FRotator(Pit, Yaw, 0.f).Vector());
		FHitResult H;
		if (!GetWorld()->LineTraceSingleByChannel(H, Wp * 100.0, Wp * 100.0 + Dir * 4200.0, ECC_Visibility, Prm)) continue;
		AActor* A = H.GetActor(); if (!A || A == this) continue;
		if (A->GetClass()->GetName().Contains(TEXT("Landscape"))) continue;
		if (H.Distance < 250.f || H.ImpactNormal.Z > 0.7f) continue;   // lo muy cercano y lo que es suelo (superficie casi horizontal) no sirve de anclaje
		if (H.Distance < BestD) { BestD = H.Distance; BestH = H; bFound = true; }
	}
	if (!bFound) { Toast = TEXT("Cabrestante: no hay árbol ni roca a menos de 40 m por delante"); ToastT = Clock; return; }
	WinchAnchor = BestH.ImpactPoint / 100.0;
	WinchStrength = 1e9f;
	if (UHierarchicalInstancedStaticMeshComponent* Hc = Cast<UHierarchicalInstancedStaticMeshComponent>(BestH.GetComponent()))
	{
		const float Hm = Hc->GetStaticMesh() ? Hc->GetStaticMesh()->GetBoundingBox().GetSize().Z / 100.f : 8.f;
		WinchStrength = 12000.f + 3500.f * Hm;   // un pino de 7 m aguanta ~36 kN, uno de 15 m ~65 kN
	}
	else if (BestH.GetComponent() && BestH.GetComponent()->IsSimulatingPhysics()) WinchStrength = 9000.f;   // tronco suelto: cede pronto
	WinchLen = (float)FVector::Dist(Wp, WinchAnchor);
	bWinch = true; WinchTension = 0.f;
	Toast = FString::Printf(TEXT("Cabrestante enganchado a %.0f m  ·  V recoger, X soltar cable, F soltar"), WinchLen); ToastT = Clock;
}

void ADustlineCar::WinchForces(float dt, const FVector& P, const FQuat& Q, const FVector& Vel_, const FVector& Ang, float Mass, FVector& F, FVector& T)
{
	WinchTension = 0.f;
	if (!bWinch) return;
	const FVector Wp = P + Q.RotateVector(FVector(0.5f * Sp.BodyL - ComX + 0.05f, 0.f, Sp.BodyBot + 0.30f));
	FVector D = WinchAnchor - Wp; const float Dist = (float)D.Size();
	if (Dist < 0.05f) return;
	D /= Dist;
	const float Fmax = FMath::Clamp(11.f * Mass, 15000.f, 45000.f), K = Fmax / 0.18f;
	// el tambor recoge o suelta, pero sin pasar de la fuerza máxima (no acumula tensión por delante del coche)
	if (WinchReel > 0.f && Dist > 1.3f) WinchLen = FMath::Max(WinchLen - 0.75f * dt, Dist - Fmax / K);
	if (WinchReel < 0.f) WinchLen = FMath::Min(WinchLen - WinchReel * 1.2f * dt, 40.f);
	const float Ext = Dist - WinchLen;
	if (Ext <= 0.f) return;   // cable flojo
	const FVector rp = Wp - P, vp = Vel_ + FVector::CrossProduct(Ang, rp);
	const float Closing = (float)FVector::DotProduct(vp, D);   // >0: el coche se acerca al anclaje
	const float Cd = 0.25f * FMath::Sqrt(K * Mass);
	const float Ft = FMath::Clamp(K * Ext - Cd * Closing, 0.f, Fmax);
	WinchTension = Ft;
	const FVector Fv = D * Ft;
	F += Fv; T += FVector::CrossProduct(rp, Fv);
	if (Ft > WinchStrength) { bWinch = false; Toast = TEXT("¡El anclaje cede! Busca un árbol más grande o una roca"); ToastT = Clock; }
}

void ADustlineCar::WinchDraw()
{
	if (!WinchMesh) return;
	if (!bWinch) { if (bWinchDrawn) { WinchMesh->ClearAllMeshSections(); bWinchDrawn = false; } return; }
	const FVector A = WinchPointWorld() * 100.0, B = WinchAnchor * 100.0;
	const float Dist = (float)FVector::Dist(A, B), Slack = FMath::Max(0.f, WinchLen * 100.f - Dist);
	const float Sag = FMath::Sqrt(Slack * Dist) * 0.5f;
	constexpr int32 Segs = 16, Sides = 6; const float R = 1.6f;
	TArray<FVector> V; TArray<int32> I; TArray<FVector> N; TArray<FVector2D> UV; TArray<FLinearColor> C; TArray<FProcMeshTangent> Tg;
	const FVector Dir = (B - A).GetSafeNormal();
	FVector Side = FVector::CrossProduct(Dir, FVector::UpVector); if (Side.SizeSquared() < 0.01f) Side = FVector::RightVector; Side.Normalize();
	const FVector Up = FVector::CrossProduct(Side, Dir).GetSafeNormal();
	for (int32 s = 0; s <= Segs; ++s)
	{
		const float t = (float)s / Segs;
		const FVector Ctr = FMath::Lerp(A, B, t) - FVector(0, 0, Sag * 4.f * t * (1.f - t));
		for (int32 k = 0; k < Sides; ++k)
		{
			const float a = 2.f * PI * k / Sides; const FVector Nn = Side * FMath::Cos(a) + Up * FMath::Sin(a);
			V.Add(Ctr + Nn * R); N.Add(Nn); UV.Add(FVector2D(t * 20.f, (float)k / Sides)); C.Add(FLinearColor::White); Tg.Add(FProcMeshTangent(Dir, false));
		}
	}
	for (int32 s = 0; s < Segs; ++s) for (int32 k = 0; k < Sides; ++k)
	{
		const int32 a = s * Sides + k, b = s * Sides + (k + 1) % Sides, c = a + Sides, d = b + Sides;
		I.Append({ a, c, b, b, c, d });
	}
	WinchMesh->ClearAllMeshSections();
	WinchMesh->CreateMeshSection_LinearColor(0, V, I, N, UV, C, Tg, false);
	if (WinchMat) WinchMesh->SetMaterial(0, WinchMat);
	bWinchDrawn = true;
}
