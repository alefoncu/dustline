#pragma once
// Generador de sonido del coche, en C++ puro (sin Unreal): se usa en el juego (hilo de audio) y en el programa de pruebas
// tools/soundlab, que renderiza escenas a WAV para escucharlas y revisar su espectro sin abrir el juego.
#include <cstdint>
#include <cstddef>
#include <vector>

/** Estado del coche y del entorno que alimenta el sonido (lo escribe el hilo de juego, lo lee el de audio). */
struct FDustlineSoundParams
{
	float Rpm = 850.f, Load = 0.f, Spool = 0.f, Speed = 0.f;   // Speed en m/s
	float Redline = 6000.f;
	int Cyl = 6; bool bDiesel = false, bEngineOn = true, bElectric = false;   // eléctrico: zumbido del inversor y la reductora en vez de explosiones
	float Screech = 0.f;      // neumático que patina en suelo duro (asfalto, roca, tierra seca) 0..1
	float Spin = 0.f;         // ruedas que patinan en suelo suelto (grava, barro, nieve) 0..1
	float Gravel = 0.f, Mud = 0.f, Snow = 0.f, Grass = 0.f, Hard = 0.f;   // peso de cada suelo bajo las ruedas
	float Wade = 0.f;         // profundidad del agua relativa 0..1
	float Splash = 0.f;       // golpe de agua (se consume en el audio)
	float Rain = 0.f, Wind = 0.f;   // lluvia 0..1, viento del tiempo (m/s)
	float Volume = 0.8f;
	float BlowOff = 0.f;      // soltar gas con el turbo cargado
	float Impact = 0.f;       // golpe (se consume en el audio)
	int ImpactKind = 0;       // contra qué: 0 roca/suelo, 1 árbol (madera), 2 árbol que se parte, 3 otro (chapa, objeto)
	uint32_t Ui = 0;          // sonidos de interfaz pendientes: máscara de bits de EDustlineUi (se consume en el audio)
	float UiVol = 0.8f;       // volumen de interfaz y música (no baja con la pausa)
	float Music = 0.f;        // música ambiente de menú/taller 0..1
	float Glass = 0.f, Crumple = 0.f, Clank = 0.f;   // luna que estalla, chapa que se arruga, rueda/brazo que se dobla (se consumen)
};

/** Sonidos de interfaz (menús, taller). Se disparan con DustlineUiSfx(EDustlineUi::X) desde cualquier hilo. */
enum class EDustlineUi : int { Hover = 0, Click, Back, On, Off, Tick, Buy, Error, Repair, Discover, Open, Count };
void DustlineUiSfx(EDustlineUi E);
uint32_t DustlineUiTake();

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
	/** Carga las grabaciones de golpes (Content/Data/impacts.bin, formato DLS1). Sin ellas los choques son solo sintéticos. */
	bool LoadImpactBank(const unsigned char* Data, size_t Size);
	int NumImpactClips() const { return (int)Clips.size(); }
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
	DustlineSnd::FBiquad Muffler[2], Chamber[2], MufLp2[2], ExhHp, Presence, BedHp, BedHp2, IntakeBp, KnockBp, TurboBp, BlowBp;
	float ElecPh1 = 0.f, ElecPh2 = 0.f, ElecPh3 = 0.f;
	float KnockEnv = 0.f, Blow = 0.f, BlowF = 3000.f, Pop = 0.f, TurboPh = 0.f, WhinePh = 0.f, IntakeEnv = 0.f;

	// ---- ruedas y suelo ----
	DustlineSnd::FBiquad RollBp, RumbleLp, GrassHp, MudLp, SnowBp, SqHiss, SqAmLp;
	DustlineSnd::FVoice Voices[64]; int VoiceW = 0;
	// gotas de lluvia propias (no comparten las 64 voces del resto): chasquidos de agua con tono ascendente
	struct FDrop { float Amp = 0.f, Ph = 0.f, F = 0.f, Up = 1.f, Dec = 0.f; bool bNoise = false; };
	FDrop Drops[96]; int DropW = 0;
	float SqPh = 0.f, SqF = 900.f, SqDrift = 0.f;
	float Kick(DustlineSnd::FVoice& V);

	// ---- agua, lluvia, viento, golpes ----
	DustlineSnd::FBiquad RainBody, RainMid, RainAir, RainMod, GrainLp, WadeBp, SplashLp, RainHp, RainLp, DropHp, WindLp, WindLp2, ThudLp, RattleA, RattleB, RattleC, RattleD, RoadBp, RoadHp, ThunderA, ThunderB, ThunderC, FarBp;
	float ThunderT = 25.f, ThunderAge = 99.f, ThunderAmp = 0.f;
	float Splash = 0.f, SplashBubbles = 0.f, Thud = 0.f, Gust = 0.f, GustT = 0.f, WadeMod = 0.f;
	DustlineSnd::FBiquad MasterHp;

	// ---- choques con grabaciones reales (CC0) mezcladas en capas: golpe sordo, metal, chapa, cristal, madera, restos ----
	struct FClip { int Cat = 0; std::vector<float> S; };
	std::vector<FClip> Clips; std::vector<int> ByCat[7];
	struct FClipVoice { int Clip = -1; double Pos = 0.0, Rate = 1.0; float Gain = 0.f, Wait = 0.f, LpA = 1.f, Lp = 0.f, Pan = 0.f; };
	FClipVoice ClipV[24]; int ClipW = 0;
	float CrashHold = 0.f;   // nivel del último choque (decae): evita repetir capas en cada roce
	void Layer(int Cat, float Gain, float Rate, float DelaySec, float LpHz);
	void Crash(float S, int Kind);
	void Extras(float Glass, float Crumple, float Clank);
	void Spawn(float Amp, float Freq, float DecaySec, float Chirp, bool bNoise);
	void SetupEngine(int Cyl);

	// ---- interfaz y música ----
	struct FUiNote { float Wait = -1.f, F = 0.f, Amp = 0.f, Dec = 0.f; bool bBell = true, bNoise = false; };
	struct FUiVoice { float Ph[4] = {}, F = 0.f, Amp = 0.f, Dec = 1.f, Hi = 1.f; bool bBell = true, bNoise = false; float Lp = 0.f; };
	FUiNote UiQ[32]; int UiQW = 0; FUiVoice UiV[20]; int UiVW = 0;
	void UiNote(float Delay, float F, float Amp, float DecSec, bool bBell = true, bool bNoise = false);
	void UiEvent(int E);
	float UiRun();
	float MusicRun(float Level);
	float MusF[4] = { 110.f, 164.8f, 220.f, 261.6f }, MusPh[4][3] = {}; float MusT = 0.f; int MusChord = 0; float MusLfo = 0.f, MusLvl = 0.f;
	DustlineSnd::FBiquad MusLp, MusLp2, UiHp;
};
