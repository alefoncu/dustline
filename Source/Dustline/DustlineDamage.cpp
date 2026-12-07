#include "DustlineCar.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"

/*
 * Daños visibles del coche y destrozos del paisaje al chocar:
 *  - OnBodyHit: cada golpe fuerte suelta piezas (virutas de chapa, trozos de plástico, cristales), tuerce la rueda que
 *    queda cerca del impacto y rompe las lunas alcanzadas (el hueco de cristal lo hace DustlineDeform.cpp).
 *  - UpdateDamageFx: humo del vano motor cuando el morro está muy dañado.
 *  - Piezas sueltas = cubos de física del motor con un material de color: duran unos segundos y se limpian solos.
 *  - Árboles: el tronco se parte por la base, queda un tocón con astillas y la copa cae empujada por el coche.
 */
namespace
{
	FRandomStream GDmgRng(9157);
	constexpr int32 MaxDebris = 44;
	enum EDebris { DPaint = 0, DDark = 1, DGlass = 2, DWood = 3 };
}

static UMaterialInstanceDynamic* DebrisMaterial(ADustlineCar* Car, TMap<int32, UMaterialInstanceDynamic*>& Cache, int32 Kind, const FLinearColor& Paint)
{
	if (UMaterialInstanceDynamic** F = Cache.Find(Kind)) { if (*F) return *F; }
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Car);
	FLinearColor C = Paint;
	switch (Kind)
	{
	case DDark: C = FLinearColor(0.03f, 0.03f, 0.035f); break;
	case DGlass: C = FLinearColor(0.55f, 0.65f, 0.7f); break;
	case DWood: C = FLinearColor(0.16f, 0.09f, 0.04f); break;
	default: C = FLinearColor(FMath::Max(Paint.R * 0.75f, 0.02f), FMath::Max(Paint.G * 0.75f, 0.02f), FMath::Max(Paint.B * 0.75f, 0.02f)); break;   // chapa con la pintura del coche, algo más oscura (a pleno sol los trozos salían blancos)
	}
	M->SetVectorParameterValue(TEXT("Color"), C);
	Cache.Add(Kind, M);
	return M;
}

void ADustlineCar::SpawnDebris(const FVector& WorldP, const FVector& Dir, int32 Kind, int32 Count, float Speed)
{
	UWorld* W = GetWorld(); if (!W || Count <= 0) return;
	// NO static: un UObject en un puntero estático sin referencia fuerte lo descarga el GC y la siguiente colisión revienta
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Cube) return;
	UMaterialInstanceDynamic* Mat = DebrisMaterial(this, DebrisMats, Kind, Setup.Paint);
	// limpieza: fuera las más viejas
	for (int32 i = Debris.Num() - 1; i >= 0; --i) if (!Debris[i].IsValid()) Debris.RemoveAtSwap(i);
	while (Debris.Num() + Count > MaxDebris && Debris.Num() > 0) { if (AActor* Old = Debris[0].Get()) Old->Destroy(); Debris.RemoveAt(0); }
	for (int32 k = 0; k < Count; ++k)
	{
		FVector Sc;
		switch (Kind)
		{
		case DDark: Sc = FVector(GDmgRng.FRandRange(0.2f, 0.45f), GDmgRng.FRandRange(0.05f, 0.1f), GDmgRng.FRandRange(0.05f, 0.1f)); break;
		case DGlass: Sc = FVector(GDmgRng.FRandRange(0.04f, 0.1f), GDmgRng.FRandRange(0.03f, 0.08f), 0.012f); break;
		case DWood: Sc = FVector(GDmgRng.FRandRange(0.2f, 0.6f), GDmgRng.FRandRange(0.03f, 0.07f), GDmgRng.FRandRange(0.03f, 0.07f)); break;
		default: Sc = FVector(GDmgRng.FRandRange(0.14f, 0.34f), GDmgRng.FRandRange(0.1f, 0.24f), 0.02f); break;
		}
		const FVector Jit(GDmgRng.FRandRange(-12.f, 12.f), GDmgRng.FRandRange(-12.f, 12.f), GDmgRng.FRandRange(-6.f, 12.f));
		AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(WorldP + Jit, FRotator(GDmgRng.FRandRange(-180.f, 180.f), GDmgRng.FRandRange(-180.f, 180.f), GDmgRng.FRandRange(-180.f, 180.f)));
		if (!A) continue;
		UStaticMeshComponent* Mc = A->GetStaticMeshComponent();
		Mc->SetMobility(EComponentMobility::Movable);
		Mc->SetStaticMesh(Cube); Mc->SetWorldScale3D(Sc);
		if (Mat) Mc->SetMaterial(0, Mat);
		Mc->SetCastShadow(false);
		Mc->SetCollisionProfileName(TEXT("PhysicsActor"));
		Mc->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Mc->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Mc->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Mc->IgnoreActorWhenMoving(this, true); Collision->IgnoreActorWhenMoving(A, true);
		Mc->SetSimulatePhysics(true);
		Mc->SetMassOverrideInKg(NAME_None, Kind == DDark ? 1.2f : (Kind == DWood ? 2.f : 0.25f), true);
		const FVector V = (Dir * GDmgRng.FRandRange(0.4f, 1.f) + FVector(GDmgRng.FRandRange(-0.6f, 0.6f), GDmgRng.FRandRange(-0.6f, 0.6f), GDmgRng.FRandRange(0.2f, 0.9f))).GetSafeNormal() * Speed * GDmgRng.FRandRange(0.5f, 1.2f);
		Mc->SetPhysicsLinearVelocity(V + Vel * 100.f * 0.5f);
		Mc->SetPhysicsAngularVelocityInDegrees(FVector(GDmgRng.FRandRange(-720.f, 720.f), GDmgRng.FRandRange(-720.f, 720.f), GDmgRng.FRandRange(-720.f, 720.f)));
		A->SetLifeSpan(Kind == DGlass ? 10.f : 28.f);
		Debris.Add(A);
	}
}

void ADustlineCar::OnBodyHit(const FVector& WorldP, const FVector& WorldIn, float Dv)
{
	if (Dv < 1.5f) return;
	if (Dv > 3.f && Clock - LastCrumpleT > 0.4f) { LastCrumpleT = Clock; SndCrumple = FMath::Max(SndCrumple, FMath::Clamp((Dv - 3.f) / 12.f, 0.15f, 1.f)); }
	const FTransform& At = GetActorTransform();
	const FVector Lp = At.InverseTransformPosition(WorldP);          // cm, ejes del coche (X delante, Y derecha)
	const FVector Out = -WorldIn.GetSafeNormal();                    // hacia fuera del coche
	// piezas sueltas: virutas de chapa desde 2,5 m/s; plásticos desde 6; cristales y astillas según dónde caiga
	const float S = FMath::Clamp(Dv, 0.f, 20.f);
	if (Dv > 2.5f) SpawnDebris(WorldP, Out, DPaint, FMath::Clamp((int32)((S - 2.f) * 0.8f), 1, 8), 160.f + S * 30.f);
	if (Dv > 6.f) SpawnDebris(WorldP, Out, DDark, FMath::Clamp((int32)((S - 5.f) * 0.4f), 1, 4), 220.f + S * 20.f);
	// la rueda más cercana al golpe se tuerce (brazo/rótula doblados): inclinada, convergente y con más resistencia
	if (Dv > 3.5f)
	{
		int32 Best = -1; float BestD = 95.f;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector Wp = WheelPos(i);
			const float D = FVector::Dist(FVector(Lp.X, Lp.Y, 0.f), FVector(Wp.X, Wp.Y, 0.f));
			if (D < BestD) { BestD = D; Best = i; }
		}
		if (Best >= 0)
		{
			const float Add = FMath::Clamp((Dv - 3.5f) / 14.f, 0.f, 0.7f);
			WheelBend[Best] = FMath::Min(1.f, WheelBend[Best] + Add); SndClank = FMath::Max(SndClank, FMath::Clamp(Add * 1.5f, 0.3f, 1.f));
			SteerPull = FMath::Clamp(SteerPull + (Best < 2 ? Add * 0.03f * (Lp.Y > 0.f ? 1.f : -1.f) : 0.f), -0.09f, 0.09f);
		}
	}
}

void ADustlineCar::UpdateDamageFx(float Dt)
{
	// humo del vano motor: gris con el morro muy dañado, negro casi destruido; vapor blanco si hay daño medio
	const float Dm = FMath::Max(Damage[0], 0.6f * DamageTotal());
	if (Dm < 0.45f || bGarage || bShowcase || bPaused || Parts.Num() > 640) return;
	const float Rate = (Dm - 0.4f) * 14.f;
	const float n = Rate * Dt; int32 c = (int32)n; if (GDmgRng.FRand() < n - c) ++c;
	if (c <= 0) return;
	const FVector Lp(Sp.BodyL * 0.40f * 100.f - ComX * 100.f, GDmgRng.FRandRange(-25.f, 25.f), Sp.BodyTop * 100.f * 0.8f);
	const FVector Wp = GetActorLocation() + GetActorQuat().RotateVector(Lp);
	const bool bBlack = Dm > 0.8f;
	for (int32 k = 0; k < c; ++k)
	{
		const FVector V = FVector(Vel.X, Vel.Y, 0.f) * 100.f * 0.5f + FVector(GDmgRng.FRandRange(-30.f, 30.f), GDmgRng.FRandRange(-30.f, 30.f), GDmgRng.FRandRange(90.f, 190.f));
		const FLinearColor Col = bBlack ? FLinearColor(0.05f, 0.05f, 0.055f, 0.5f) : FLinearColor(0.55f, 0.56f, 0.58f, 0.32f);
		Parts.Add({ Wp, V, 0.f, GDmgRng.FRandRange(1.4f, 2.6f), 14.f, 70.f, -0.35f, 0.9f, Col });
	}
}

// ---- árboles ----
bool ADustlineCar::TryBreakTree(const FHitResult& Hit)
{
	UHierarchicalInstancedStaticMeshComponent* Hc = Cast<UHierarchicalInstancedStaticMeshComponent>(Hit.GetComponent());
	if (!Hc || Hit.Item < 0 || !Hc->GetStaticMesh() || !Hc->GetStaticMesh()->GetName().Contains(TEXT("Fir"))) return false;
	FTransform Xf; if (!Hc->GetInstanceTransform(Hit.Item, Xf, true)) return false;
	const float Hm = Hc->GetStaticMesh()->GetBoundingBox().GetSize().Z * (float)Xf.GetScale3D().Z / 100.f;   // altura del árbol (m)
	const FVector n = Hit.ImpactNormal;
	const float vn = -(float)FVector::DotProduct(Vel, n);   // velocidad contra el tronco (m/s)
	// los pinos jóvenes (7 m) ceden a ~25 km/h, los de 10 m a ~36 y los de 15 m solo pasados 60; un coche pesado los parte antes
	const float Vth = (4.f + 6.f * FMath::Square(Hm / 10.f)) * FMath::Sqrt(2000.f / FMath::Max(Sp.Mass, 500.f));
	if (vn < Vth) return false;
	UStaticMesh* Mesh = Hc->GetStaticMesh();
	Hc->RemoveInstance(Hit.Item);
	UWorld* W = GetWorld();
	// la copa cae: el árbol entero pasa a física y se parte por la base (un tocón se queda en pie)
	if (AStaticMeshActor* T = W->SpawnActor<AStaticMeshActor>(Xf.GetLocation(), Xf.Rotator()))
	{
		UStaticMeshComponent* Mc = T->GetStaticMeshComponent();
		Mc->SetMobility(EComponentMobility::Movable);
		Mc->SetStaticMesh(Mesh); Mc->SetWorldScale3D(Xf.GetScale3D());
		for (int32 m = 0; m < Hc->GetNumMaterials(); ++m) Mc->SetMaterial(m, Hc->GetMaterial(m));
		Mc->SetCollisionProfileName(TEXT("PhysicsActor"));
		Mc->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Mc->IgnoreActorWhenMoving(this, true); Collision->IgnoreActorWhenMoving(T, true);
		Mc->SetSimulatePhysics(true);
		Mc->SetMassOverrideInKg(NAME_None, 120.f * Hm, true);
		// empujón a media altura en la dirección del coche: el árbol cae hacia donde iba el coche
		Mc->AddImpulseAtLocation(FVector(Vel.X, Vel.Y, 0.f) * 100.f * 120.f * Hm * 0.35f, Xf.GetLocation() + FVector(0, 0, Hm * 100.f * 0.45f));
		T->SetLifeSpan(75.f);
	}
	// tocón: cilindro de madera partida en el sitio del tronco (con colisión, el coche tiene que rodearlo)
	if (Hm > 5.f)
	{
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (Cyl)
		if (AStaticMeshActor* St = W->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			const FBox B = Cyl->GetBoundingBox(); const FVector Sz = B.GetSize();
			const float Dia = FMath::Clamp(Hm * 4.2f, 22.f, 70.f), Ht = FMath::Clamp(Hm * 11.f, 60.f, 160.f);
			UStaticMeshComponent* Mc = St->GetStaticMeshComponent();
			Mc->SetMobility(EComponentMobility::Movable);
			Mc->SetStaticMesh(Cyl);
			const FVector Scl(Dia / Sz.X, Dia / Sz.Y, Ht / Sz.Z);
			Mc->SetWorldScale3D(Scl);
			// el pivote del cilindro está en su centro: el cilindro nace en el suelo y queda un poco metido
			const FVector Base = Xf.GetLocation();
			St->SetActorLocation(Base + FVector(0, 0, Ht * 0.5f - 8.f));
			St->SetActorRotation(FRotator(GDmgRng.FRandRange(-4.f, 4.f), GDmgRng.FRandRange(0.f, 360.f), GDmgRng.FRandRange(-4.f, 4.f)));
			if (UMaterialInstanceDynamic* Mat = DebrisMaterial(this, DebrisMats, DWood, Setup.Paint)) Mc->SetMaterial(0, Mat);
			Mc->SetCollisionProfileName(TEXT("BlockAll"));
			Mc->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			St->SetLifeSpan(600.f);
		}
	}
	// astillas, agujas y polvo de corteza
	SpawnDebris(Hit.ImpactPoint, -n, DWood, FMath::Clamp((int32)(Hm * 0.9f), 3, 10), 240.f + vn * 25.f);
	for (int32 k = 0; k < 26 && Parts.Num() < 690; ++k)
	{
		const FVector Pp = Xf.GetLocation() + FVector(GDmgRng.FRandRange(-80.f, 80.f), GDmgRng.FRandRange(-80.f, 80.f), GDmgRng.FRandRange(60.f, 220.f));
		const bool bNeedle = (k & 1) == 0;
		Parts.Add({ Pp, FVector(GDmgRng.FRandRange(-120.f, 120.f), GDmgRng.FRandRange(-120.f, 120.f), GDmgRng.FRandRange(40.f, 220.f)), 0.f, GDmgRng.FRandRange(1.2f, 2.6f),
			bNeedle ? 14.f : 22.f, bNeedle ? 36.f : 70.f, bNeedle ? 0.5f : 0.f, bNeedle ? 0.6f : 1.4f,
			bNeedle ? FLinearColor(0.08f, 0.15f, 0.05f, 0.55f) : FLinearColor(0.42f, 0.34f, 0.24f, 0.28f) });
	}
	// el coche cede algo de velocidad (partir el tronco) y se lleva un golpe moderado
	const float Lost = FMath::Min(vn, (2.5f + 0.25f * Hm) * FMath::Clamp(FMath::Pow(1500.f / FMath::Max(Sp.Mass, 500.f), 0.8f), 0.5f, 1.7f));   // un coche pesado apenas nota el tronco; uno ligero se frena en seco
	Vel += n * Lost;
	AddDent(Hit.ImpactPoint, -n, FMath::Clamp(Lost * 2.5f, 0.f, 12.f), 35.f);
	OnBodyHit(Hit.ImpactPoint, -n, Lost * 0.8f);
	ImpactSnd = FMath::Max(ImpactSnd, FMath::Clamp(Lost / 6.f, 0.3f, 1.f)); ImpactKindSnd = 2; CamShake = FMath::Max(CamShake, 0.5f);
	UE_LOG(LogTemp, Display, TEXT("DRIVE árbol partido: %.0f m de alto, a %.1f m/s (umbral %.1f)"), Hm, vn, Vth);
	return true;
}

// Golpes de prueba (-bodytest -bodysmash): frente izquierdo, parabrisas, lateral y trasera, con daño y humo.
void ADustlineCar::SmashTest()
{
	const float L = 47.f * Sp.BodyL, Wd = 48.f * Sp.BodyW, Zt = Sp.BodyTop * 100.f, Zb = Sp.BodyBot * 100.f, Cx = ComX * 100.f;
	const FTransform& A = GetActorTransform();
	auto Hit = [&](const FVector& Lp, const FVector& InL, float Depth, float Rad, float Dv)
	{
		const FVector Wp = A.TransformPosition(Lp), Win = A.TransformVectorNoScale(InL.GetSafeNormal());
		AddDent(Wp, Win, Depth, Rad); OnBodyHit(Wp, Win, Dv);
	};
	Hit(FVector(L * 0.97f - Cx, -Wd * 0.35f, Zb + (Zt - Zb) * 0.4f), FVector(-1, 0.1f, 0), 30.f, 75.f, 14.f);
	Hit(FVector(L * 0.30f - Cx, Wd * 0.2f, Zt * 0.95f), FVector(-0.4f, 0, -0.9f), 16.f, 60.f, 9.f);
	Hit(FVector(-Cx, Wd * 0.98f, Zb + (Zt - Zb) * 0.55f), FVector(0, -1, 0), 24.f, 70.f, 11.f);
	Hit(FVector(-L * 0.95f - Cx, Wd * 0.3f, Zb + (Zt - Zb) * 0.5f), FVector(1, 0, 0), 18.f, 60.f, 8.f);
	Damage[0] = 0.85f; Damage[2] = 0.4f; Damage[3] = 0.5f;
	ApplyDents();   // en el escaparate no corre la física que normalmente aplica las abolladuras
}
