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
	if (bGarage || bShowcase) { DriveState = EDrive::Quieto; for (float& G : GripUse) G = 0.f; GripAll = 0.f; StateText = TEXT(""); SurfaceText = TEXT(""); TerrainWarn = EWarn::Ninguno; WarnLevel = 0; WarnText = WarnSub = TEXT(""); return; }
	UpdateProps(Dt);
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
		const FVector Fh = FVector(Fwd.X, Fwd.Y, 0.f).GetSafeNormal();   // pendiente respecto a la vertical del mundo (no a la del coche, que ya va inclinada con el suelo)
		const float Sl = FMath::RadiansToDegrees(FMath::Atan2(-(float)FVector::DotProduct(N, Fh), FMath::Max((float)N.Z, 0.05f)));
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

	// ---- avisos de terreno ----
	{
		const FDustlineModel& Md = GetModel(Setup.Model);
		// vuelco: la escora real (más la deriva a velocidad) frente al ángulo en que el centro de masas pasa sobre la huella de las ruedas
		const float RollLim = FMath::RadiansToDegrees(FMath::Atan2(Md.W * 0.5f + 8.f, FMath::Max(ZCom, 30.f)));
		const float Dyn = Speed > 6.f ? FMath::Min(FMath::Abs(SideslipDeg), 25.f) * FMath::Clamp(Speed / 25.f, 0.f, 1.f) * 0.35f : 0.f;
		const float RollRisk = (FMath::Abs(BodyRollDeg) + Dyn) / RollLim;
		// agarre del suelo -> pendiente máxima que se puede subir/bajar
		const float Mu = (Wsum[SRock] * 0.9f + Wsum[SDirt] * 0.7f + Wsum[SGrass] * 0.6f + Wsum[SGravel] * 0.6f + Wsum[STallGrass] * 0.55f + Wsum[SSand] * 0.5f + Wsum[SMud] * 0.4f + Wsum[SSnow] * 0.35f) * (1.f - 0.25f * FMath::Clamp(Wet, 0.f, 1.f));
		const float SlopeLim = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(FMath::Max(Mu, 0.3f))), 17.f, 40.f);
		// caída por delante: cada 0.15 s se mira el suelo donde estará el coche en ~1.6 s
		AheadTimer -= Dt;
		if (AheadTimer <= 0.f && Speed > 3.f && vLong > 2.f && GetWorld())
		{
			AheadTimer = 0.15f;
			const float Dist = FMath::Clamp(vLong * 1.6f, 12.f, 45.f) * 100.f;
			const FVector P = GetActorLocation() + FVector(Fwd.X, Fwd.Y, 0.f).GetSafeNormal() * Dist;
			FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
			const bool bHit = GetWorld()->LineTraceSingleByChannel(H, FVector(P.X, P.Y, GetActorLocation().Z + 1500.f), FVector(P.X, P.Y, GetActorLocation().Z - 6000.f), ECC_Visibility, Q);
			const float Expected = Dist / 100.f * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(-SlopeDeg, 0.f, 40.f)));   // lo que baja una ladera continua: eso no es una caída
			WarnAhead = bHit ? FMath::Max(0.f, (GetActorLocation().Z - H.ImpactPoint.Z) / 100.f - Expected - 1.f) : 60.f;   // metros de desnivel hacia abajo, más allá de la pendiente
			if (FParse::Param(FCommandLine::Get(), TEXT("abslog")) && (WarnAhead > 2.f)) UE_LOG(LogTemp, Display, TEXT("AT AHEAD %.1f m (hit %d, dist %.0f m, v %.1f)"), WarnAhead, bHit ? 1 : 0, Dist / 100.f, vLong);
		}
		else if (Speed <= 3.f || vLong <= 2.f) WarnAhead = 0.f;
		EWarn W = EWarn::Ninguno; int32 Lv = 0; FString T, Sub;
		if (!bOverturned && !bAir && !bStalled && !bHydrolock)
		{
			if (RollRisk > 0.55f) { W = EWarn::Vuelco; Lv = RollRisk > 0.8f ? 2 : 1; T = TEXT("RIESGO DE VUELCO"); Sub = FString::Printf(TEXT("Escora %d° de %d° · endereza la trayectoria"), FMath::RoundToInt(FMath::Abs(BodyRollDeg)), FMath::RoundToInt(RollLim)); }
			else if (WarnAhead > 5.f) { W = EWarn::Caida; Lv = WarnAhead > 12.f ? 2 : 1; T = TEXT("CAÍDA POR DELANTE"); Sub = FString::Printf(TEXT("Desnivel de unos %d m · frena"), FMath::RoundToInt(WarnAhead)); }
			else if (WaterDepthM > 0.2f) { W = EWarn::Agua; Lv = WaterDepthM > (Setup.bSnorkel ? 1.0f : 0.55f) ? 2 : 1; T = TEXT("VADEO"); Sub = FString::Printf(TEXT("Agua a %d cm · entra despacio y sin soltar el acelerador"), FMath::RoundToInt(WaterDepthM * 100.f)); }
			else if (MaxSinkM() > 0.06f || (Wsum[SMud] > 0.55f && Speed > 1.f)) { W = EWarn::Barro; Lv = MaxSinkM() > 0.16f ? 2 : 1; const bool bMudSurf = Wsum[SMud] > 0.4f; T = MaxSinkM() > 0.16f ? (bMudSurf ? TEXT("BARRO PROFUNDO") : TEXT("SUELO MUY BLANDO")) : (bMudSurf ? TEXT("ZONA DE BARRO") : TEXT("SUELO BLANDO")); Sub = TEXT("Mantén el ritmo y baja la presión de los neumáticos (T)"); }
			else if (FMath::Abs(SlopeDeg) > SlopeLim * 0.7f) { const bool bUp = SlopeDeg > 0.f; W = bUp ? EWarn::Pendiente : EWarn::Descenso; Lv = FMath::Abs(SlopeDeg) > SlopeLim * 0.92f ? 2 : 1; T = bUp ? TEXT("PENDIENTE FUERTE") : TEXT("DESCENSO FUERTE"); Sub = FString::Printf(TEXT("%d° · el suelo agarra hasta unos %d°%s"), FMath::RoundToInt(FMath::Abs(SlopeDeg)), FMath::RoundToInt(SlopeLim), bUp ? TEXT("") : TEXT(" · usa el control de descenso")); }
		}
		{ static EWarn LastW = EWarn::Ninguno; static int32 LastL = 0; if (W != LastW || Lv != LastL) { LastW = W; LastL = Lv; if (FParse::Param(FCommandLine::Get(), TEXT("abslog"))) UE_LOG(LogTemp, Display, TEXT("AT WARN %d nivel %d  %s | %s (pend %.0f lim %.0f, escora %.0f/%.0f)"), (int32)W, Lv, *T, *Sub, SlopeDeg, SlopeLim, BodyRollDeg, RollLim); } }
		if (W != EWarn::Ninguno) { WarnHold = 0.7f; TerrainWarn = W; WarnLevel = Lv; WarnText = T; WarnSub = Sub; }
		else if ((WarnHold -= Dt) <= 0.f) { TerrainWarn = EWarn::Ninguno; WarnLevel = 0; WarnText = WarnSub = TEXT(""); }
	}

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
