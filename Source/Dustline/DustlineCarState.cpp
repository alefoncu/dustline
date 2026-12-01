#include "DustlineCar.h"
#include "DustlineWorld.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace DustlineWorld;

/*
 * Estado de conducción legible: qué hace el coche AHORA (agarra, está al límite, derrapa, patina, bloquea, flota...), sobre qué
 * va y con qué inclinación. Lo consumen el HUD (panel de estado), la cámara (deriva, inclinación, vibración) y el mando (vibración).
 * Todo sale de la física (deslizamiento por rueda frente a su pico, ángulo de deriva, normales del suelo), no de reglas aparte.
 */
void ADustlineCar::UpdateState(float Dt)
{
	if (bGarage || bShowcase) { DriveState = EDrive::Quieto; for (float& G : GripUse) G = 0.f; GripAll = 0.f; StateText = TEXT(""); SurfaceText = TEXT(""); return; }
	const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector();
	const float Speed = (float)Vel.Size();
	const float vLong = (float)FVector::DotProduct(Vel, Fwd), vLat = (float)FVector::DotProduct(Vel, Right);

	// agarre usado por rueda: deslizamiento combinado (longitudinal y lateral) respecto a su pico (1 = justo en el pico)
	float AxleUse[2] = {}; int32 Nc = 0; float NormSum = 0.f; FVector Nsum = FVector::ZeroVector;
	float Wsum[SNum] = {}; float Wet = 0.f; float Rough = 0.f; bool bLock = false, bSpin = false;
	for (int32 i = 0; i < 4; ++i)
	{
		const FWheelPhys& W = Wh[i];
		float Target = 0.f;
		if (W.Contact && (Speed > 0.8f || LastThr > 0.3f))
		{
			const float Comb = FMath::Sqrt(FMath::Square(W.Slip / FMath::Max(W.Peak, 0.05f)) + FMath::Square(W.SlipA));
			Target = FMath::Clamp(Comb, 0.f, 2.f);
			if (Speed > 3.f && W.Slip < -1.3f * W.Peak && !bLowRange) bLock = true;
			const bool bDriven = Setup.Drive == 0 || (Setup.Drive == 1 && i >= 2) || (Setup.Drive == 2 && i < 2);
			if (bDriven && LastThr > 0.2f && W.Slip > 1.4f * W.Peak) bSpin = true;
		}
		GripUse[i] += (Target - GripUse[i]) * FMath::Min(1.f, Dt * (Target > GripUse[i] ? 14.f : 5.f));
		AxleUse[i / 2] = FMath::Max(AxleUse[i / 2], GripUse[i]);
		if (W.Contact)
		{
			++Nc; Nsum += W.CN; Wet += W.Wet;
			Wsum[SMud] += W.WMud; Wsum[SSnow] += W.WSnow; Wsum[SSand] += W.WSand; Wsum[SGravel] += W.WGrav; Wsum[SGrass] += W.WGrass; Wsum[STallGrass] += W.WTall; Wsum[SDirt] += W.WDirt; Wsum[SRock] += W.WRock;
			Rough += W.WRock * 0.9f + W.WGrav * 0.6f + W.WDirt * 0.35f + W.WTall * 0.4f + W.WGrass * 0.25f + W.WMud * 0.35f + W.WSand * 0.2f + W.WSnow * 0.12f;
		}
	}
	GripAll = FMath::Max(AxleUse[0], AxleUse[1]);
	if (Nc) { Wet /= Nc; Rough /= Nc; for (float& X : Wsum) X /= Nc; }
	RoughNow += (Rough * FMath::Clamp(Speed / 8.f, 0.f, 1.f) - RoughNow) * FMath::Min(1.f, Dt * 6.f);

	// ángulo de deriva del coche entero (hacia dónde va frente a hacia dónde apunta)
	const float Beta = Speed > 2.5f ? FMath::RadiansToDegrees(FMath::Atan2(vLat, FMath::Max(FMath::Abs(vLong), 0.5f))) * (vLong >= 0.f ? 1.f : -1.f) : 0.f;
	SideslipDeg += (Beta - SideslipDeg) * FMath::Min(1.f, Dt * 10.f);

	// inclinación: del coche y del terreno bajo las ruedas (normal media)
	const FRotator R = GetActorRotation();
	PitchDeg = R.Pitch; BodyRollDeg = R.Roll;
	if (Nc)
	{
		const FVector N = (Nsum / Nc).GetSafeNormal();
		const float Sl = FMath::RadiansToDegrees(FMath::Atan2(-(float)FVector::DotProduct(N, Fwd), FMath::Max((float)FVector::DotProduct(N, GetActorUpVector()), 0.05f)));
		SlopeDeg += (Sl - SlopeDeg) * FMath::Min(1.f, Dt * 6.f);
	}

	// estado
	EDrive St = EDrive::Agarre;
	const bool bAir = Nc == 0;
	if (bOverturned) St = EDrive::Volcado;
	else if (bFloating) St = EDrive::Flota;
	else if (bAir && Speed > 1.f) St = EDrive::Aire;
	else if (StuckKind != 0) St = EDrive::Atascado;
	else if (Speed > 4.f && FMath::Abs(SideslipDeg) > 10.f) St = EDrive::Derrape;
	else if (bLock) St = EDrive::Bloquea;
	else if (bSpin) St = EDrive::Patina;
	else if (Speed < 0.6f && LastThr < 0.1f) St = EDrive::Quieto;
	else if (GripAll > 0.85f) St = EDrive::Limite;
	DriveState = St;
	static const TCHAR* Names[] = { TEXT("Parado"), TEXT("Agarre firme"), TEXT("Al límite"), TEXT("Derrapando"), TEXT("Patinando"), TEXT("Ruedas bloqueadas"), TEXT("Atascado"), TEXT("Flotando"), TEXT("En el aire"), TEXT("Volcado") };
	StateText = Names[(int32)St];

	// superficie bajo el coche: la dominante, con su humedad y, en nieve, el espesor
	int32 Dom = SGrass; for (int32 k = 0; k < SNum; ++k) if (Wsum[k] > Wsum[Dom]) Dom = k;
	if (Nc == 0) SurfaceText = TEXT("");
	else
	{
		FString S = SurfName(Dom);
		const FLocal Wx = WeatherAt(GetActorLocation().X, GetActorLocation().Y);
		if (Dom == SSnow) S += FString::Printf(TEXT(" · %d cm"), FMath::RoundToInt(FMath::Max(Wx.SnowM, 0.01f) * 100.f));
		else if (Dom == SRock && Wx.Ice > 0.4f) S = TEXT("Hielo");
		else if (Wet > 0.6f && Dom != SMud && Dom != SSnow) S += TEXT(" · mojada");
		if (MaxSinkM() > 0.07f) S += FString::Printf(TEXT(" · hundido %d cm"), FMath::RoundToInt(MaxSinkM() * 100.f));
		SurfaceText = S;
	}
	if (WaterDepthM > 0.05f) SurfaceText = FString::Printf(TEXT("Agua · %d cm%s"), FMath::RoundToInt(WaterDepthM * 100.f), CurrentMs > 0.3f ? TEXT(" · corriente") : TEXT(""));

	// vibración del mando: grave por la aspereza del suelo, aguda por el deslizamiento
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		static float Last[2] = { -1.f, -1.f }; static float Acc = 0.f; Acc += Dt;
		if (Acc > 0.05f)
		{
			Acc = 0.f;
			const bool bOn = !bPaused && !bMapOpen && !bGarage && !bShowcase;
			const float Lo = bOn ? FMath::Clamp(RoughNow * 0.5f + CamShake * 0.8f, 0.f, 1.f) : 0.f;
			const float Hi = bOn ? FMath::Clamp((GripAll - 0.85f) * 1.1f + (bAbsActive ? 0.35f : 0.f), 0.f, 1.f) * FMath::Clamp(Speed / 3.f, 0.f, 1.f) : 0.f;
			if (FMath::Abs(Lo - Last[0]) > 0.05f) { Last[0] = Lo; PC->SetHapticsByValue(0.25f, Lo, EControllerHand::Left); }
			if (FMath::Abs(Hi - Last[1]) > 0.05f) { Last[1] = Hi; PC->SetHapticsByValue(0.9f, Hi, EControllerHand::Right); }
		}
	}
	(void)NormSum;
}
