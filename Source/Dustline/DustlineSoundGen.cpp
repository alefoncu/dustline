#include "DustlineSoundGen.h"
#include <cmath>
#include <algorithm>
#include <atomic>

/*
 * Sonido procedural con modelos físicos sencillos (sin muestras grabadas):
 *  - Motor: cada cilindro da un pulso de escape en su ángulo de cigüeñal (orden de encendido real; el V8 de cigüeñal
 *    en cruz manda los pulsos a cada bancada de forma irregular, de ahí su borboteo). Los pulsos varían un poco de un ciclo
 *    a otro y cada cilindro tiene su propio peso (el ralentí "late"). Pasan por colectores y cola de escape modelados como
 *    tubos resonantes (guías de onda) y por el silenciador (paso bajo que se abre con la carga y una cámara de graves).
 *    Además: rugido de admisión pulsado con la carga, petardeos al soltar gas en gasolina, golpeteo de la inyección en
 *    diésel, silbido y soplido del turbo.
 *  - Ruedas: rodadura y retumbo según la velocidad y el suelo; piedrecitas sueltas en la grava, succiones y chapoteo en el
 *    barro, granos que crujen en la nieve, roce de la hierba. Al perder tracción: chirrido con vibración en suelo duro,
 *    lluvia de piedras en grava, salpicadura de barro, nieve que sale despedida.
 *  - Agua: corriente y burbujas (cada una con su tono que sube, como las de verdad) y golpe al entrar.
 *  - Lluvia: miles de gotas sueltas (unas en el suelo, otras tintineando en la chapa) y su siseo; viento con rachas.
 *  - Golpes: grabaciones reales de golpes (Kenney, CC0) mezcladas en capas según la fuerza y contra qué se choca
 *    (sordo + metal + chapa, madera en los árboles, cristal y restos sueltos en los fuertes), con su tono bajado para
 *    la masa de un coche; debajo, estampido grave y vibración de la carrocería sintetizados.
 */
namespace
{
	constexpr float kPi = 3.14159265358979f;
	inline float Clamp01(float X) { return X < 0.f ? 0.f : (X > 1.f ? 1.f : X); }
	inline float ClampF(float X, float A, float B) { return X < A ? A : (X > B ? B : X); }
	inline float Soft(float X) { const float A = ClampF(X, -3.f, 3.f); return A * (27.f + A * A) / (27.f + 9.f * A * A); }
}

namespace DustlineSnd
{
	void FBiquad::LowPass(float Fc, float Q, float SR)
	{
		const float W = 2.f * kPi * ClampF(Fc, 10.f, SR * 0.45f) / SR, Al = std::sin(W) / (2.f * Q), C = std::cos(W), A0 = 1.f + Al;
		B0 = (1.f - C) * 0.5f / A0; B1 = (1.f - C) / A0; B2 = B0; A1 = -2.f * C / A0; A2 = (1.f - Al) / A0;
	}
	void FBiquad::HighPass(float Fc, float Q, float SR)
	{
		const float W = 2.f * kPi * ClampF(Fc, 10.f, SR * 0.45f) / SR, Al = std::sin(W) / (2.f * Q), C = std::cos(W), A0 = 1.f + Al;
		B0 = (1.f + C) * 0.5f / A0; B1 = -(1.f + C) / A0; B2 = B0; A1 = -2.f * C / A0; A2 = (1.f - Al) / A0;
	}
	void FBiquad::BandPass(float Fc, float Q, float SR)
	{
		const float W = 2.f * kPi * ClampF(Fc, 10.f, SR * 0.45f) / SR, Al = std::sin(W) / (2.f * Q), C = std::cos(W), A0 = 1.f + Al;
		B0 = Al / A0; B1 = 0.f; B2 = -Al / A0; A1 = -2.f * C / A0; A2 = (1.f - Al) / A0;
	}
	void FBiquad::Peak(float Fc, float Q, float GainDb, float SR)
	{
		const float A = std::pow(10.f, GainDb / 40.f), W = 2.f * kPi * ClampF(Fc, 10.f, SR * 0.45f) / SR, Al = std::sin(W) / (2.f * Q), C = std::cos(W), A0 = 1.f + Al / A;
		B0 = (1.f + Al * A) / A0; B1 = -2.f * C / A0; B2 = (1.f - Al * A) / A0; A1 = -2.f * C / A0; A2 = (1.f - Al / A) / A0;
	}
	float FPipe::Run(float X)
	{
		// lectura con interpolación lineal del retardo de ida y vuelta
		float Rd = (float)W - Delay; while (Rd < 0.f) Rd += (float)Size;
		const int I0 = (int)Rd, I1 = (I0 + 1) % Size; const float Fr = Rd - (float)I0;
		const float Back = Buf[I0] * (1.f - Fr) + Buf[I1] * Fr;
		Lp += (Back - Lp) * (1.f - Damp);                 // el extremo pierde agudos al reflejar
		const float Y = X + Refl * Lp;
		Buf[W] = Y; W = (W + 1) % Size;
		return Y;
	}
}

using namespace DustlineSnd;

void FDustlineSoundGen::Init(int InSampleRate)
{
	SR = (float)InSampleRate;
	MasterHp.HighPass(28.f, 0.7f, SR); ExhHp.HighPass(42.f, 0.8f, SR); Presence.BandPass(1500.f, 0.35f, SR); BedHp.HighPass(380.f, 0.7f, SR); BedHp2.HighPass(380.f, 0.7f, SR);
	KnockBp.BandPass(3200.f, 1.4f, SR); TurboBp.BandPass(2600.f, 0.9f, SR); BlowBp.BandPass(3200.f, 1.6f, SR);
	RumbleLp.LowPass(75.f, 0.8f, SR); GrassHp.HighPass(2600.f, 0.7f, SR); MudLp.LowPass(260.f, 0.9f, SR); SnowBp.BandPass(900.f, 1.2f, SR);
	SqHiss.BandPass(1900.f, 1.1f, SR); SqAmLp.LowPass(32.f, 0.7f, SR);
	WadeBp.BandPass(450.f, 0.6f, SR); SplashLp.LowPass(2500.f, 0.7f, SR);
	RainBody.BandPass(650.f, 0.5f, SR); RainMid.BandPass(2600.f, 0.45f, SR); RainAir.BandPass(6200.f, 0.5f, SR); RainMod.LowPass(1.1f, 0.7f, SR); GrainLp.LowPass(7500.f, 0.7f, SR);
	RoadBp.BandPass(3300.f, 0.45f, SR); RoadHp.HighPass(1200.f, 0.7f, SR); ThunderA.LowPass(95.f, 0.8f, SR); ThunderB.LowPass(210.f, 0.7f, SR); ThunderC.BandPass(1400.f, 0.6f, SR); FarBp.BandPass(1700.f, 0.35f, SR);
	RainHp.HighPass(1600.f, 0.7f, SR); RainLp.LowPass(9000.f, 0.7f, SR); DropHp.HighPass(1800.f, 0.6f, SR);
		WindLp.LowPass(300.f, 0.7f, SR); WindLp2.LowPass(300.f, 0.7f, SR); ThudLp.LowPass(150.f, 0.9f, SR);
	RattleA.BandPass(190.f, 18.f, SR); RattleB.BandPass(433.f, 22.f, SR); RattleC.BandPass(761.f, 26.f, SR); RattleD.BandPass(1274.f, 30.f, SR);
	for (int b = 0; b < 2; ++b)
	{
		// colectores ~0,8-1 m y cola ~2,3-2,5 m (gas caliente: ~520 m/s); la bancada derecha un poco más larga (doble salida)
		Header[b].Delay = SR * 2.f * (b ? 0.97f : 0.78f) / 520.f; Header[b].Refl = -0.45f; Header[b].Damp = 0.45f;
		Tail[b].Delay = SR * 2.f * (b ? 2.52f : 2.31f) / 520.f; Tail[b].Refl = -0.72f; Tail[b].Damp = 0.4f;
		Chamber[b].Peak(115.f, 1.1f, 7.f, SR);
	}
	SetupEngine(6);
	MusLp.LowPass(850.f, 0.6f, SR); MusLp2.LowPass(1100.f, 0.5f, SR); UiHp.HighPass(2500.f, 0.7f, SR);
}

void FDustlineSoundGen::SetupEngine(int Cyl)
{
	CylN = std::max(1, std::min(Cyl, 16));
	// a qué bancada va cada explosión, en orden de encendido
	static const int V8Cross[8] = { 0, 1, 0, 0, 1, 0, 1, 1 };   // 1-8-4-3-6-5-7-2: el borboteo del V8
	uint32_t Seed = 9001u + (uint32_t)CylN * 77u;
	auto R = [&Seed]() { Seed = Seed * 1664525u + 1013904223u; return ((Seed >> 8) & 0xFFFF) / 65535.f; };
	for (int i = 0; i < CylN; ++i)
	{
		FireAt[i] = std::max(0.5f, 720.f * (float)i / (float)CylN + (R() - 0.5f) * 3.f);   // pequeñas tolerancias de fabricación
		Bank[i] = CylN == 8 ? V8Cross[i] : (CylN >= 6 ? (i & 1) : 0);
		CylGain[i] = 0.88f + 0.24f * R();                                                // cada cilindro empuja un poco distinto
	}
	NextFire = 0; Crank = 0.0;
}

float FDustlineSoundGen::Kick(FVoice& V)
{
	if (V.Amp < 1e-4f) return 0.f;
	float S;
	if (V.bNoise) { const float A = 1.f - std::exp(-2.f * kPi * V.Freq / SR); V.NoiseLp += A * (Noise() - V.NoiseLp); S = V.NoiseLp * 1.6f; }
	else { S = std::sin(V.Ph); V.Ph += 2.f * kPi * V.Freq / SR; if (V.Ph > 2.f * kPi) V.Ph -= 2.f * kPi; V.Freq *= V.Chirp; }
	const float Out = S * V.Amp; V.Amp *= V.Decay;
	return Out;
}

void FDustlineSoundGen::Spawn(float Amp, float Freq, float DecaySec, float Chirp, bool bNoise)
{
	FVoice& V = Voices[VoiceW]; VoiceW = (VoiceW + 1) % 64;
	V.Amp = Amp; V.Freq = Freq; V.Decay = std::exp(-1.f / (DecaySec * SR)); V.Chirp = Chirp; V.Ph = 0.f; V.bNoise = bNoise; V.NoiseLp = 0.f;
}

void FDustlineSoundGen::Render(const FDustlineSoundParams& P, float* Out, int N)
{
	if (P.Cyl != CylN) SetupEngine(P.Cyl);
	const float Tgt[16] = { P.Rpm, P.Load, P.Spool, P.Speed, P.Screech, P.Spin, P.Gravel, P.Mud, P.Snow, P.Grass, P.Hard, P.Wade, P.Rain, P.Wind, P.Volume, P.bEngineOn ? 1.f : 0.f };
	if (bFirst) { for (int i = 0; i < 16; ++i) Sm[i] = Tgt[i]; bFirst = false; }
	const float K = 1.f - std::exp(-1.f / (SR * 0.035f));
	if (P.Splash > Splash) { Splash = P.Splash; SplashBubbles = P.Splash; }
	CrashHold *= std::exp(-(float)N / (SR * 0.7f));
	if (P.Impact > 0.05f && P.Impact > Thud)
	{
		Thud = P.Impact;
		if (Clips.empty())
		{
			static const float Modes[4] = { 190.f, 433.f, 761.f, 1274.f };
			for (float M : Modes) Spawn(0.22f * P.Impact * (0.6f + 0.4f * Rand01()), M * (0.97f + 0.06f * Rand01()), 0.18f + 0.15f * Rand01(), 1.f, false);
		}
	}
	// las capas grabadas solo si el golpe es claramente nuevo (no en cada fotograma de un roce contra el mismo árbol)
	if (!Clips.empty() && P.Impact > 0.06f && P.Impact > CrashHold * 1.35f) { Crash(P.Impact, P.ImpactKind); CrashHold = P.Impact; }
	if (!Clips.empty() && (P.Glass > 0.05f || P.Crumple > 0.05f || P.Clank > 0.05f)) Extras(P.Glass, P.Crumple, P.Clank);
	for (int e = 0; e < (int)EDustlineUi::Count; ++e) if (P.Ui & (1u << e)) UiEvent(e);
	if (P.BlowOff > 0.5f && Blow < 0.1f) { Blow = std::min(1.f, P.BlowOff); BlowF = 3600.f; }
	const float Redline = std::max(P.Redline, 2000.f);

	for (int n = 0; n < N; ++n)
	{
		for (int i = 0; i < 16; ++i) Sm[i] += (Tgt[i] - Sm[i]) * K;
		const float Rpm = std::max(Sm[0], 0.f), Load = Clamp01(Sm[1]), Spool = Clamp01(Sm[2]), V = std::max(Sm[3], 0.f), On = Clamp01(Sm[15]);
		const float RpmN = Rpm / Redline;

		// filtros que dependen del estado: cada 64 muestras
		if ((Ctl++ & 63) == 0)
		{
			const float Fc = 780.f + 2600.f * Load + 0.42f * Rpm;   // el silenciador "se abre" con la carga y las vueltas
			for (int b = 0; b < 2; ++b) { Muffler[b].LowPass(Fc, 0.75f, SR); MufLp2[b].LowPass(Fc * 1.4f, 0.6f, SR); }
			IntakeBp.BandPass(240.f + 0.085f * Rpm, 1.3f, SR);
			BlowBp.BandPass(BlowF, 1.6f, SR);
			RollBp.BandPass(std::min(90.f + 22.f * V, 750.f), 0.7f, SR);
			WadeBp.BandPass(380.f + 140.f * WadeMod, 0.6f, SR);
			SplashLp.LowPass(500.f + 3500.f * Splash, 0.7f, SR);
			const float Wf = 140.f + V * 14.f + 260.f * Gust; WindLp.LowPass(Wf, 0.7f, SR); WindLp2.LowPass(Wf * 1.3f, 0.6f, SR);
			// rachas: cada ~1,5 s cambia el objetivo
			GustT -= 64.f / SR; if (GustT <= 0.f) { GustT = 0.8f + 1.6f * Rand01(); WadeMod = Rand01(); }
		}
		Gust += ((GustT > 1.2f ? 0.9f : 0.2f) - Gust) * 0.00002f;

		// ---------------- motor ----------------
		float Exh[2] = { 0.f, 0.f };
		{
			const double DCrank = (double)Rpm / 60.0 * 360.0 / (double)SR;
			Crank += DCrank;
			if (Crank >= 720.0) { Crank -= 720.0; NextFire = 0; }
			if (NextFire < CylN && Crank >= FireAt[NextFire])
			{
				const int c = NextFire++;
				if (On > 0.5f && Rpm > 180.f)
				{
					const float Interval = 120.f / (std::max(Rpm, 200.f) * (float)CylN);
					// al soltar gas por encima de ~1300 rpm el motor apenas quema: pulsos flojos (retención)
					const float Overrun = Clamp01((Rpm - 1300.f) / 900.f) * Clamp01(1.f - Load * 8.f);
					float A = (0.32f + 0.68f * Load) * (1.f - Overrun) + 0.11f * Overrun;
					A *= CylGain[c] * (1.f + 0.12f * Noise());
					if (!P.bDiesel && Overrun > 0.3f && Rand01() < 0.016f * Overrun * (0.4f + RpmN)) { A = 1.6f + Rand01(); Pop = 1.f; }   // petardeo
					FPulse& Pu = Pulses[PulseW]; PulseW = (PulseW + 1) % 24;
					Pu.T = 0.f; Pu.Amp = A; Pu.Tau = ClampF((P.bDiesel ? 0.15f : 0.21f) * Interval, 0.00032f, 0.0034f); Pu.Bank = Bank[c];
					if (P.bDiesel) KnockEnv = std::max(KnockEnv, 0.5f + 0.5f * (1.f - RpmN) * (0.6f + 0.4f * Load));
					IntakeEnv = 1.f;
				}
			}
			const float Dt = 1.f / SR;
			for (FPulse& Pu : Pulses)
			{
				if (Pu.T > 10.f * Pu.Tau) continue;
				const float X = Pu.T / Pu.Tau, G = X * std::exp(1.f - X);
				Exh[Pu.Bank] += Pu.Amp * (G + Noise() * G * G * 0.35f);   // presión del pulso + turbulencia de la combustión
				Pu.T += Dt;
			}
		}
		float Eng = 0.f;
		for (int b = 0; b < 2; ++b)
		{
			float Y = Tail[b].Run(Header[b].Run(Exh[b]));
			Y = MufLp2[b].Run(Muffler[b].Run(Y));
			Y = Chamber[b].Run(Y);
			Eng += Y;
		}
		Eng = ExhHp.Run(Eng);
		// petardeo: chasquido seco en la salida
		Eng += Noise() * Pop * 0.5f; Pop *= std::exp(-1.f / (SR * 0.012f));
		// diésel: golpeteo de la inyección (agudo, sincronizado con cada explosión)
		float Knock = 0.f;
		if (P.bDiesel) { Knock = KnockBp.Run(Noise()) * KnockEnv * 0.55f; KnockEnv *= std::exp(-1.f / (SR * 0.0022f)); }
		// admisión: rugido pulsado que crece con la carga y las vueltas
		const float Intake = IntakeBp.Run(Noise()) * IntakeEnv * Load * (0.25f + 0.75f * RpmN) * 0.55f;
		IntakeEnv *= std::exp(-1.f / (SR * std::max(0.004f, 60.f / std::max(Rpm, 300.f) / (float)CylN)));
		// mecánica: zumbido de distribución y alternador, muy bajo
		WhinePh += 2.f * kPi * (Rpm / 60.f) * 7.3f / SR; if (WhinePh > 2.f * kPi) WhinePh -= 2.f * kPi;
		const float Whine = std::sin(WhinePh) * 0.004f * (0.3f + RpmN);
		// turbo: silbido que sube con la presión y soplido de la válvula al soltar gas
		TurboPh += 2.f * kPi * (1700.f + 5600.f * Spool + 30.f * Noise()) / SR; if (TurboPh > 2.f * kPi) TurboPh -= 2.f * kPi;
		float Turbo = std::sin(TurboPh) * 0.028f * Spool * (0.25f + 0.75f * Load) + TurboBp.Run(Noise()) * 0.05f * Spool * Load;
		Turbo += BlowBp.Run(Noise()) * Blow * 0.6f; Blow *= std::exp(-1.f / (SR * 0.32f)); BlowF = std::max(1400.f, BlowF * 0.99996f);
		const float EngGain = 0.24f * (0.55f + 0.45f * Load) * (0.6f + 0.4f * std::min(RpmN * 1.6f, 1.2f));
		float EngineOut = (Soft(Eng * EngGain * 2.2f) * 0.45f + Knock + Intake + Whine) * On + Turbo;
		if (P.bElectric)
		{
			// motor eléctrico: tono limpio que sube con las vueltas (campo giratorio), armónico del inversor y silbido de la reductora; nada de explosiones
			const float F1 = 55.f + Rpm * (4.f / 60.f) * 1.35f, Amp = (0.10f + 0.90f * Load) * Clamp01(Rpm / 500.f) * (0.35f + 0.65f * std::min(RpmN * 1.5f, 1.f));
			ElecPh1 += 2.f * kPi * F1 / SR; if (ElecPh1 > 2.f * kPi) ElecPh1 -= 2.f * kPi;
			ElecPh2 += 2.f * kPi * (F1 * 2.01f) / SR; if (ElecPh2 > 2.f * kPi) ElecPh2 -= 2.f * kPi;
			ElecPh3 += 2.f * kPi * (310.f + Rpm * 0.16f + Load * 140.f) / SR; if (ElecPh3 > 2.f * kPi) ElecPh3 -= 2.f * kPi;
			const float Tone = std::sin(ElecPh1) * 0.55f + std::sin(ElecPh2) * 0.22f * (0.3f + Load) + std::sin(ElecPh3) * 0.10f * Load + Noise() * 0.018f * Load;
			EngineOut = Soft(Tone * Amp * 0.9f) * 0.28f * On;
		}

		// ---------------- ruedas y suelo ----------------
		const float Spin = Clamp01(Sm[5]), Gr = Clamp01(Sm[6]), Mud = Clamp01(Sm[7]), Snow = Clamp01(Sm[8]), Grass = Clamp01(Sm[9]), Hard = Clamp01(Sm[10]);
		const float Roll = RollBp.Run(Noise()) * 0.05f * std::min(V / 12.f, 1.6f) * (0.4f + 0.6f * Hard + 0.5f * Gr);
		const float Rumble = RumbleLp.Run(Noise()) * 0.16f * std::min(V / 8.f, 1.2f) * (0.45f + Gr + 0.5f * Mud + 0.3f * Snow);
		const float InvSR = 1.f / SR;
		// grava: piedrecitas que saltan; al patinar, una lluvia de ellas
		if (Rand01() < Gr * (V * 30.f + Spin * 900.f) * InvSR)
		{
			const float F = 1200.f * std::pow(4.6f, Rand01());
			Spawn((0.05f + 0.22f * Spin) * (0.3f + 0.7f * Rand01() * Rand01()), F, 0.003f + 0.009f * Rand01(), 1.f, false);
			if (Rand01() < 0.4f) Spawn(0.07f + 0.1f * Spin, 700.f + 900.f * Rand01(), 0.008f, 1.f, true);
		}
		// barro: chapoteo continuo, succiones graves que bajan de tono y, patinando, salpicaduras
		const float Slosh = MudLp.Run(Noise()) * Mud * (0.05f + 0.014f * std::min(V, 8.f) + 0.12f * Spin);
		if (Rand01() < Mud * (V * 2.5f + Spin * 70.f) * InvSR) Spawn(0.22f * (0.4f + 0.6f * Rand01()), 90.f + 180.f * Rand01(), 0.03f + 0.05f * Rand01(), std::exp(-3.f * InvSR), false);
		if (Rand01() < Mud * Spin * 260.f * InvSR) Spawn(0.05f + 0.05f * Rand01(), 1500.f + 2000.f * Rand01(), 0.006f, 1.f, true);
		// nieve: granos que crujen al compactarse
		if (Rand01() < Snow * (V * 35.f + Spin * 320.f) * InvSR) Spawn(0.05f + 0.1f * Rand01(), 1500.f + 2200.f * Rand01(), 0.006f + 0.01f * Rand01(), 1.f, true);
		const float SnowCreak = SnowBp.Run(Noise()) * Snow * std::min(V, 8.f) * 0.006f;
		// hierba: roce
		const float GrassS = GrassHp.Run(Noise()) * (Grass * std::min(V / 10.f, 1.f) * 0.035f + Gr * Spin * 0.05f);
		// chirrido: el neumático se agarra y suelta muy deprisa (tono con vibración irregular) más siseo
		float Squeal = 0.f;
		if (Sm[4] > 0.005f)
		{
			SqDrift += (Noise() * 0.5f - SqDrift) * 0.0004f;
			SqF = 760.f + 260.f * SqDrift + 120.f * Sm[4];
			SqPh += 2.f * kPi * SqF / SR; if (SqPh > 2.f * kPi) SqPh -= 2.f * kPi;
			const float Am = ClampF(0.6f + 3.5f * SqAmLp.Run(Noise()), 0.f, 1.3f);
			Squeal = ((std::sin(SqPh) + 0.45f * std::sin(2.f * SqPh + 0.3f) + 0.2f * std::sin(3.f * SqPh + 1.1f)) * Am * 0.7f + SqHiss.Run(Noise()) * 0.9f) * Sm[4] * 0.16f;
		}
		else SqAmLp.Run(0.f);

		// ---------------- agua ----------------
		const float Wade = Clamp01(Sm[11]);
		const float WadeS = WadeBp.Run(Noise()) * Wade * (0.05f + 0.025f * std::min(V, 6.f));
		if (Rand01() < (Wade * (12.f + V * 75.f) + SplashBubbles * 1400.f) * InvSR)
		{
			const float F = 330.f * std::pow(5.5f, Rand01());   // burbuja de 0,5-10 mm: el tono depende del tamaño y sube al salir
			Spawn(0.04f + 0.09f * Rand01(), F, 0.006f + 2.5f / F, std::exp(6.f * InvSR), false);
		}
		const float SplashS = SplashLp.Run(Noise()) * Splash * 0.7f;
		Splash *= std::exp(-1.f / (SR * 0.45f)); SplashBubbles *= std::exp(-1.f / (SR * 0.7f));

		// ---------------- lluvia ----------------
		const float Rain = Clamp01(Sm[12]);
		// capa continua: cuerpo grave (agua sobre el suelo y el follaje) + medios + siseo agudo, con oleaje lento de intensidad
		// para que no suene a estática; la intensidad sube con la raíz de la lluvia (una llovizna ya se oye)
		const float RainEnv = std::pow(Rain, 0.75f);
		const float Swell = std::max(0.5f, 1.f + 40.f * RainMod.Run(Noise()));
		const float Bed = BedHp2.Run(BedHp.Run(RainBody.Run(Noise()) * 1.2f + RainMid.Run(Noise()) * 0.85f + RainAir.Run(Noise()) * 0.3f)) * RainEnv * Swell * 0.075f;
		// gotas sueltas: unas rebotan en el suelo (chasquido corto de ruido) y otras son burbujas de agua (tono que sube)
		if (Rand01() < (Rain * 1250.f + 60.f * (Rain > 0.01f)) * InvSR)
		{
			FDrop& D = Drops[DropW]; DropW = (DropW + 1) % 96;
			const float R = Rand01();
			D.Amp = (0.012f + 0.055f * R * R * R); D.Ph = 0.f; D.bNoise = Rand01() < 0.45f;
			D.F = 2300.f + 3800.f * Rand01() * Rand01(); D.Up = std::exp((2.f + 5.f * Rand01()) * InvSR);
			D.Dec = std::exp(-1.f / (SR * (D.bNoise ? 0.0018f : 0.006f + 0.006f * Rand01())));
		}
		float GrainSum = 0.f;
		for (FDrop& D : Drops)
		{
			if (D.Amp < 1e-4f) continue;
			if (D.bNoise) GrainSum += Noise() * D.Amp * 0.8f;
			else { D.Ph += 6.2831853f * D.F * InvSR; if (D.Ph > 6.2831853f) D.Ph -= 6.2831853f; D.F *= D.Up; GrainSum += std::sin(D.Ph) * D.Amp; }
			D.Amp *= D.Dec;
		}
		// gotas gordas en la chapa y el techo: golpecitos graves con su propio tono (cuerpo del coche), poco frecuentes
		if (Rand01() < Rain * 70.f * InvSR) Spawn(0.010f + 0.040f * Rand01() * Rand01(), 260.f * std::pow(3.6f, Rand01()), 0.014f + 0.03f * Rand01(), 1.f, false);
		if (Rand01() < Rain * 22.f * InvSR) Spawn(0.008f + 0.025f * Rand01(), 1200.f * std::pow(2.6f, Rand01()), 0.008f + 0.012f * Rand01(), 1.f, false);
		// lejanía: la lluvia sobre el bosque y el suelo a lo lejos es un siseo ancho y suave, con su propio oleaje
		const float Far = FarBp.Run(Noise()) * RainEnv * (0.7f + 0.3f * Swell) * 0.035f;
		// neumáticos sobre asfalto/tierra mojados: el agua que lanzan produce un siseo que crece con la velocidad
		const float Spray = (RoadBp.Run(Noise()) * 0.8f + RoadHp.Run(Noise()) * 0.3f) * std::sqrt(Rain) * std::pow(std::min(V / 22.f, 1.f), 1.3f) * 0.22f;
		// trueno lejano con lluvia fuerte: retumbo grave que sube en 0,4 s y rueda varios segundos con chasquidos al principio
		ThunderT -= InvSR;
		if (ThunderT < 0.f)
		{
			ThunderT = 30.f + 50.f * Rand01();
			if (Rain > 0.55f) { ThunderAge = 0.f; ThunderAmp = 0.5f + 0.5f * Rand01(); }
		}
		float ThunderS = 0.f;
		if (ThunderAge < 9.f)
		{
			ThunderAge += InvSR;
			const float Att = std::min(ThunderAge / 0.35f, 1.f);
			const float ThRoll = std::exp(-ThunderAge / 2.6f) * (0.65f + 0.35f * std::sin(ThunderAge * 7.f + 1.3f * std::sin(ThunderAge * 2.3f)));
			const float Crack = std::exp(-ThunderAge * 3.5f);
			ThunderS = (ThunderA.Run(Noise()) * 2.2f + ThunderB.Run(Noise()) * 0.9f + ThunderC.Run(Noise()) * Crack * 0.18f) * Att * ThRoll * ThunderAmp * 0.55f;
		}
		const float RainS = Bed + GrainLp.Run(GrainSum) + Far + Spray + ThunderS;

		// ---------------- viento ----------------
		const float WindAmt = std::pow(std::min(V / 28.f, 1.f), 2.f) * 0.24f + std::min(Sm[13] / 15.f, 1.f) * 0.07f * (0.4f + Gust);
		const float WindS = WindLp2.Run(WindLp.Run(Noise())) * WindAmt * 2.2f;

		// ---------------- golpes ----------------
		const float ThudS = ThudLp.Run(Noise()) * Thud * 2.4f; Thud *= std::exp(-1.f / (SR * 0.11f));
		const float Rattle = (RattleA.Run(Noise()) + RattleB.Run(Noise()) + RattleC.Run(Noise()) + RattleD.Run(Noise())) * Thud * (Clips.empty() ? 0.9f : 0.3f);

		float Vo = 0.f; for (FVoice& Vc : Voices) Vo += Kick(Vc);
		// grabaciones: lectura con interpolación lineal al ritmo (tono) de cada capa y paso bajo propio
		for (FClipVoice& C : ClipV)
		{
			if (C.Clip < 0) continue;
			if (C.Wait > 0.f) { C.Wait -= 1.f; continue; }
			const std::vector<float>& S = Clips[C.Clip].S;
			const size_t I = (size_t)C.Pos;
			if (I + 1 >= S.size()) { C.Clip = -1; continue; }
			const float Fr = (float)(C.Pos - (double)I);
			const float X0 = S[I] + (S[I + 1] - S[I]) * Fr;
			C.Lp += C.LpA * (X0 - C.Lp);
			Vo += C.Lp * C.Gain;
			C.Pos += C.Rate;
		}

		const float UiS = UiRun() + MusicRun(P.Music);
		float X = EngineOut + Roll + Rumble + Slosh + SnowCreak + GrassS + Squeal + WadeS + SplashS + RainS + WindS + ThudS + Rattle + Vo;
		X = MasterHp.Run(X) * Sm[14];
		Out[n] = Soft((X * 1.15f + UiS * P.UiVol) * 1.0f) * 0.9f;
	}
}

// ---------------- choques con grabaciones ----------------
bool FDustlineSoundGen::LoadImpactBank(const unsigned char* Data, size_t Size)
{
	Clips.clear(); for (std::vector<int>& B : ByCat) B.clear();
	if (!Data || Size < 8 || Data[0] != 'D' || Data[1] != 'L' || Data[2] != 'S' || Data[3] != '1') return false;
	auto U32 = [Data](size_t O) { return (uint32_t)Data[O] | ((uint32_t)Data[O + 1] << 8) | ((uint32_t)Data[O + 2] << 16) | ((uint32_t)Data[O + 3] << 24); };
	const uint32_t Cnt = U32(4); size_t O = 8;
	for (uint32_t i = 0; i < Cnt && O + 8 <= Size; ++i)
	{
		const int Cat = Data[O]; const uint32_t Ns = U32(O + 4); O += 8;
		if (O + (size_t)Ns * 2 > Size || Cat < 0 || Cat > 6) break;
		FClip C; C.Cat = Cat; C.S.resize(Ns);
		for (uint32_t k = 0; k < Ns; ++k) C.S[k] = (float)(int16_t)(Data[O + 2 * k] | (Data[O + 2 * k + 1] << 8)) / 32768.f;
		O += (size_t)Ns * 2;
		ByCat[Cat].push_back((int)Clips.size()); Clips.push_back(std::move(C));
	}
	return !Clips.empty();
}

void FDustlineSoundGen::Layer(int Cat, float Gain, float Rate, float DelaySec, float LpHz)
{
	if (Cat < 0 || Cat > 6 || ByCat[Cat].empty() || Gain < 0.005f) return;
	FClipVoice& V = ClipV[ClipW]; ClipW = (ClipW + 1) % 24;
	V.Clip = ByCat[Cat][(size_t)(Rand01() * ByCat[Cat].size()) % ByCat[Cat].size()];
	V.Pos = 0.0; V.Rate = Rate * 48000.0 / SR; V.Gain = Gain; V.Wait = DelaySec * SR; V.Lp = 0.f;
	V.LpA = 1.f - std::exp(-2.f * kPi * std::min(LpHz, 0.45f * SR) / SR);
}

void FDustlineSoundGen::Crash(float S, int Kind)
{
	S = Clamp01(S);
	// el cuerpo del coche al parar en seco: dos modos graves que se hunden
	Spawn(0.34f * S, 58.f, 0.42f, 0.f, false); Spawn(0.22f * S, 96.f, 0.30f, 0.f, false);
	const float Lp = 2200.f + 10000.f * S;             // los golpes flojos suenan apagados (se oyen desde dentro)
	auto R = [this](float A, float B) { return A + (B - A) * Rand01(); };
	// golpe sordo: la masa del coche (tono bajado ~una octava)
	Layer(0, 0.95f * std::pow(S, 0.6f), R(0.48f, 0.62f), 0.f, 900.f + 1500.f * S);
	if (Kind == 1 || Kind == 2)
	{
		// árbol: madera grave + la chapa que cede; si se parte, el crujido de la madera llega un poco después
		Layer(4, 0.85f * S, R(0.5f, 0.66f), 0.004f, Lp);
		Layer(2, 0.45f * S, R(0.72f, 0.86f), 0.012f, Lp);
		if (Kind == 2)
		{
			Layer(4, 0.7f * S + 0.15f, R(0.42f, 0.52f), R(0.05f, 0.09f), Lp); Layer(4, 0.4f * S, R(0.8f, 1.0f), R(0.14f, 0.22f), Lp);
			// la copa cae: golpe seco contra el suelo, ramas que rompen y hojas/agujas que llueven
			Layer(0, 0.75f, R(0.36f, 0.48f), R(0.7f, 1.0f), 700.f); Layer(4, 0.55f, R(0.5f, 0.7f), R(0.65f, 0.95f), 3200.f);
			Layer(4, 0.35f, R(0.8f, 1.1f), R(0.45f, 0.7f), 4500.f);
			for (int i = 0; i < 7; ++i) Layer(5, 0.1f * R(0.6f, 1.f), R(1.1f, 1.6f), R(0.55f, 1.5f), 6500.f);
		}
	}
	else
	{
		// roca o cualquier otra cosa: metal grueso + chapa que vibra (+ piedra si es roca)
		Layer(1, 0.8f * S, R(0.62f, 0.8f), 0.f, Lp);
		Layer(2, 0.6f * S, R(0.7f, 0.85f), R(0.008f, 0.02f), Lp);
		if (Kind == 0) Layer(6, 0.35f * S, R(0.75f, 0.95f), 0.006f, Lp);
	}
	// golpe fuerte: se rompe algún cristal (faro, retrovisor) y caen restos sueltos un momento después
	if (S > 0.55f) Layer(3, std::min(0.9f, (S - 0.45f) * 1.4f), R(0.88f, 1.05f), R(0.025f, 0.07f), 14000.f);
	const int Debris = (int)(S * 4.f);
	for (int i = 0; i < Debris; ++i) Layer(5, 0.16f * S * R(0.6f, 1.f), R(0.9f, 1.25f), R(0.09f, 0.45f), 9000.f);
}

// Eventos de destrozo: luna que estalla (golpe + lluvia de esquirlas), chapa que se arruga (rosario de crujidos de metal) y
// brazo/rueda que se dobla (golpe metálico seco con eco).
void FDustlineSoundGen::Extras(float Glass, float Crumple, float Clank)
{
	auto R = [this](float A, float B) { return A + (B - A) * Rand01(); };
	if (Glass > 0.05f)
	{
		Layer(3, 0.95f * Glass, R(0.82f, 1.0f), 0.f, 16000.f);
		Layer(3, 0.6f * Glass, R(1.0f, 1.25f), R(0.02f, 0.05f), 15000.f);
		const int N = 4 + (int)(5.f * Glass);
		for (int i = 0; i < N; ++i) Layer(i & 1 ? 5 : 3, 0.3f * Glass * R(0.5f, 1.f), R(1.15f, 1.7f), R(0.06f, 0.9f), 14000.f);
	}
	if (Crumple > 0.05f)
	{
		const int N = 3 + (int)(6.f * Crumple);
		for (int i = 0; i < N; ++i) Layer(i % 3 == 0 ? 1 : 2, 0.5f * Crumple * R(0.4f, 1.f), R(0.45f, 0.85f), i * R(0.03f, 0.07f), 4500.f + 4000.f * Crumple);
		Spawn(0.16f * Crumple, R(700.f, 1300.f), 0.28f, 0.f, true);   // rasgado
	}
	if (Clank > 0.05f)
	{
		Layer(1, 0.75f * Clank, R(0.4f, 0.55f), 0.f, 6500.f);
		Layer(5, 0.4f * Clank, R(0.6f, 0.85f), 0.07f, 8000.f);
		Layer(1, 0.3f * Clank, R(0.7f, 0.9f), 0.16f, 5000.f);
	}
}

// ---------------- interfaz y música ----------------
static std::atomic<uint32_t> GUiBits{0};
void DustlineUiSfx(EDustlineUi E) { GUiBits.fetch_or(1u << (int)E); }
uint32_t DustlineUiTake() { return GUiBits.exchange(0); }

void FDustlineSoundGen::UiNote(float Delay, float F, float Amp, float DecSec, bool bBell, bool bNoise)
{
	FUiNote& N = UiQ[UiQW]; UiQW = (UiQW + 1) % 32;
	N.Wait = Delay * SR; N.F = F; N.Amp = Amp; N.Dec = std::exp(-1.f / (DecSec * SR)); N.bBell = bBell; N.bNoise = bNoise;
}

void FDustlineSoundGen::UiEvent(int E)
{
	switch ((EDustlineUi)E)
	{
	case EDustlineUi::Hover: UiNote(0.f, 3100.f, 0.05f, 0.012f, false); break;
	case EDustlineUi::Click: UiNote(0.f, 0.f, 0.20f, 0.0035f, false, true); UiNote(0.f, 1250.f, 0.15f, 0.045f); UiNote(0.f, 600.f, 0.11f, 0.07f, false); break;
	case EDustlineUi::Back: UiNote(0.f, 880.f, 0.14f, 0.07f); UiNote(0.05f, 587.f, 0.14f, 0.10f); break;
	case EDustlineUi::On: UiNote(0.f, 660.f, 0.13f, 0.07f); UiNote(0.06f, 990.f, 0.15f, 0.10f); break;
	case EDustlineUi::Off: UiNote(0.f, 990.f, 0.13f, 0.07f); UiNote(0.06f, 660.f, 0.13f, 0.09f); break;
	case EDustlineUi::Tick: UiNote(0.f, 0.f, 0.11f, 0.003f, false, true); UiNote(0.f, 1800.f, 0.07f, 0.02f, false); break;
	case EDustlineUi::Buy: UiNote(0.f, 0.f, 0.14f, 0.004f, false, true); UiNote(0.f, 1319.f, 0.15f, 0.22f); UiNote(0.07f, 1760.f, 0.15f, 0.22f); UiNote(0.14f, 2217.f, 0.14f, 0.40f); break;
	case EDustlineUi::Error: UiNote(0.f, 196.f, 0.20f, 0.10f, false); UiNote(0.09f, 175.f, 0.20f, 0.16f, false); break;
	case EDustlineUi::Repair:
		for (int i = 0; i < 6; ++i) { UiNote(i * 0.05f, 0.f, 0.15f, 0.006f, false, true); UiNote(i * 0.05f, 480.f + 40.f * i, 0.08f, 0.03f, false); }
		UiNote(0.34f, 1046.f, 0.12f, 0.30f); break;
	case EDustlineUi::Discover: UiNote(0.f, 1046.f, 0.14f, 0.5f); UiNote(0.12f, 1319.f, 0.14f, 0.5f); UiNote(0.24f, 1568.f, 0.14f, 0.55f); UiNote(0.36f, 2093.f, 0.13f, 0.9f); break;
	case EDustlineUi::Open: UiNote(0.f, 440.f, 0.10f, 0.14f); UiNote(0.045f, 660.f, 0.10f, 0.18f); break;
	default: break;
	}
}

float FDustlineSoundGen::UiRun()
{
	for (FUiNote& N : UiQ)
	{
		if (N.Wait < 0.f) continue;
		if (N.Wait > 0.f) { N.Wait -= 1.f; continue; }
		FUiVoice& V = UiV[UiVW]; UiVW = (UiVW + 1) % 20;
		V.F = N.F; V.Amp = N.Amp; V.Dec = N.Dec; V.bBell = N.bBell; V.bNoise = N.bNoise; V.Lp = 0.f; V.Hi = 1.f; for (float& P : V.Ph) P = 0.f;
		N.Wait = -1.f;
	}
	float S = 0.f;
	static const float Ratio[4] = { 1.f, 2.01f, 2.76f, 5.4f }, Gain[4] = { 1.f, 0.30f, 0.22f, 0.08f };
	for (FUiVoice& V : UiV)
	{
		if (V.Amp < 1e-4f) continue;
		float Y = 0.f;
		if (V.bNoise) Y = UiHp.Run(Noise()) * 1.1f;
		else if (V.bBell)
		{
			for (int k = 0; k < 4; ++k)
			{
				V.Ph[k] += 2.f * kPi * V.F * Ratio[k] / SR; if (V.Ph[k] > 2.f * kPi) V.Ph[k] -= 2.f * kPi;
				Y += std::sin(V.Ph[k]) * Gain[k] * (k ? V.Hi : 1.f);   // los parciales agudos se apagan antes
			}
			Y *= 0.6f;
		}
		else { V.Ph[0] += 2.f * kPi * V.F / SR; if (V.Ph[0] > 2.f * kPi) V.Ph[0] -= 2.f * kPi; Y = std::sin(V.Ph[0]) + 0.25f * std::sin(2.f * V.Ph[0]); }
		S += Y * V.Amp; V.Amp *= V.Dec; V.Hi *= V.Dec * V.Dec * V.Dec;
	}
	return S;
}

// Colchón ambiental: cuatro voces graves que flotan entre acordes (Am - F - C - G) cada ~12 s, con pasos de tono suaves y paso bajo.
float FDustlineSoundGen::MusicRun(float Level)
{
	MusLvl += (Level - MusLvl) * (1.f / (SR * 2.5f));
	if (MusLvl < 0.002f) return 0.f;
	static const float Chords[4][4] = { { 110.f, 164.81f, 220.f, 261.63f }, { 87.31f, 174.61f, 220.f, 261.63f }, { 130.81f, 164.81f, 196.f, 261.63f }, { 98.f, 146.83f, 196.f, 246.94f } };
	MusT += 1.f / SR; if (MusT > 12.f) { MusT = 0.f; MusChord = (MusChord + 1) & 3; }
	MusLfo += 2.f * kPi * 0.11f / SR; if (MusLfo > 2.f * kPi) MusLfo -= 2.f * kPi;
	float S = 0.f; const float Gl = 1.f / (SR * 2.2f);
	for (int i = 0; i < 4; ++i)
	{
		MusF[i] += (Chords[MusChord][i] - MusF[i]) * Gl;
		const float Slow = 0.6f + 0.4f * std::sin(MusLfo + 1.7f * i);
		for (int d = 0; d < 3; ++d)
		{
			MusPh[i][d] += 2.f * kPi * MusF[i] * (1.f + 0.0021f * (d - 1)) / SR; if (MusPh[i][d] > 2.f * kPi) MusPh[i][d] -= 2.f * kPi;
			S += (std::sin(MusPh[i][d]) + 0.35f * std::sin(2.f * MusPh[i][d])) * Slow * 0.12f;
		}
	}
	return MusLp2.Run(MusLp.Run(S)) * MusLvl * 0.5f;
}
