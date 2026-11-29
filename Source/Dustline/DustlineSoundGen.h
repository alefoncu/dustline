#pragma once
// Generador de sonido del coche, en C++ puro (sin Unreal): se usa en el juego (hilo de audio) y en el programa de pruebas
// tools/soundlab, que renderiza escenas a WAV para escucharlas y revisar su espectro sin abrir el juego.
#include <cstdint>

/** Estado del coche y del entorno que alimenta el sonido (lo escribe el hilo de juego, lo lee el de audio). */
struct FDustlineSoundParams
{
	float Rpm = 850.f, Load = 0.f, Spool = 0.f, Speed = 0.f;   // Speed en m/s
	float Redline = 6000.f;
	int Cyl = 6; bool bDiesel = false, bEngineOn = true;
	float Screech = 0.f;      // neumático que patina en suelo duro (asfalto, roca, tierra seca) 0..1
	float Spin = 0.f;         // ruedas que patinan en suelo suelto (grava, barro, nieve) 0..1
	float Gravel = 0.f, Mud = 0.f, Snow = 0.f, Grass = 0.f, Hard = 0.f;   // peso de cada suelo bajo las ruedas
	float Wade = 0.f;         // profundidad del agua relativa 0..1
	float Splash = 0.f;       // golpe de agua (se consume en el audio)
	float Rain = 0.f, Wind = 0.f;   // lluvia 0..1, viento del tiempo (m/s)
	float Volume = 0.8f;
	float BlowOff = 0.f;      // soltar gas con el turbo cargado
	float Impact = 0.f;       // golpe (se consume en el audio)
};

namespace DustlineSnd
{
	/** Filtro bicuadrático (fórmulas RBJ). */
	struct FBiquad
	{
		float B0 = 1.f, B1 = 0.f, B2 = 0.f, A1 = 0.f, A2 = 0.f, Z1 = 0.f, Z2 = 0.f;
		void LowPass(float Fc, float Q, float SR);
		void HighPass(float Fc, float Q, float SR);
		void BandPass(float Fc, float Q, float SR);   // ganancia 1 en el centro
		void Peak(float Fc, float Q, float GainDb, float SR);
		float Run(float X) { const float Y = B0 * X + Z1; Z1 = B1 * X - A1 * Y + Z2; Z2 = B2 * X - A2 * Y; return Y; }
	};
	/** Tubo (guía de onda): retardo de ida y vuelta con reflexión en el extremo abierto y pérdidas en agudos. */
	struct FPipe
	{
		static constexpr int Size = 2048;
		float Buf[Size] = {}; int W = 0; float Delay = 200.f, Refl = -0.8f, Lp = 0.f, Damp = 0.35f;
		float Run(float X);
	};
	/** Voz resonante amortiguada (piedrecita, gota, burbuja, chapa): oscilador recursivo con barrido de tono opcional. */
	struct FVoice
	{
		float Amp = 0.f, Decay = 0.999f, Freq = 1000.f, Chirp = 1.f, Ph = 0.f; bool bNoise = false; float NoiseLp = 0.f;
	};
}

/** Generador de sonido puro (sin UObjects): se usa en tiempo real y para renderizar pruebas a WAV. */
class FDustlineSoundGen
{
public:
	void Init(int InSampleRate);
	void Render(const FDustlineSoundParams& P, float* Out, int N);
private:
	float SR = 48000.f;
	uint32_t Rng = 22222u;
	float Rand01() { Rng ^= Rng << 13; Rng ^= Rng >> 17; Rng ^= Rng << 5; return (Rng & 0xFFFFFF) / 16777216.f; }
	float Noise() { return Rand01() * 2.f - 1.f; }

	// parámetros suavizados (sin chasquidos)
	float Sm[20] = {}; bool bFirst = true;
	int Ctl = 0;   // contador para recalcular filtros cada 64 muestras

	// ---- motor: pulsos de escape por cilindro con su orden de encendido real ----
	double Crank = 0.0;                    // ángulo del cigüeñal 0..720
	int CylN = 0; float FireAt[16] = {}; int Bank[16] = {}; float CylGain[16] = {};
	int NextFire = 0;
	struct FPulse { float T = 1e9f, Amp = 0.f, Tau = 0.001f; int Bank = 0; };
	FPulse Pulses[24]; int PulseW = 0;
	DustlineSnd::FPipe Header[2], Tail[2];
	DustlineSnd::FBiquad Muffler[2], Chamber[2], MufLp2[2], ExhHp, IntakeBp, KnockBp, TurboBp, BlowBp;
	float KnockEnv = 0.f, Blow = 0.f, BlowF = 3000.f, Pop = 0.f, TurboPh = 0.f, WhinePh = 0.f, IntakeEnv = 0.f;

	// ---- ruedas y suelo ----
	DustlineSnd::FBiquad RollBp, RumbleLp, GrassHp, MudLp, SnowBp, SqHiss, SqAmLp;
	DustlineSnd::FVoice Voices[64]; int VoiceW = 0;
	float SqPh = 0.f, SqF = 900.f, SqDrift = 0.f;
	float Kick(DustlineSnd::FVoice& V);

	// ---- agua, lluvia, viento, golpes ----
	DustlineSnd::FBiquad WadeBp, SplashLp, RainHp, RainLp, DropHp, WindLp, WindLp2, ThudLp, RattleA, RattleB, RattleC, RattleD;
	float Splash = 0.f, SplashBubbles = 0.f, Thud = 0.f, Gust = 0.f, GustT = 0.f, WadeMod = 0.f;
	DustlineSnd::FBiquad MasterHp;
	void Spawn(float Amp, float Freq, float DecaySec, float Chirp, bool bNoise);
	void SetupEngine(int Cyl);
};
