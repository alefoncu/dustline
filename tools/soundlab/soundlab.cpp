// Laboratorio de sonido: renderiza escenas del coche a WAV sin abrir el juego (mismo generador que usa Dustline).
//   tools/soundlab/build.sh            -> compila y deja los WAV en tools/soundlab/out/
#include "../../Source/Dustline/DustlineSoundGen.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include <functional>
#include <algorithm>

static void WriteWav(const std::string& Path, const std::vector<float>& S, int SR)
{
	FILE* F = std::fopen(Path.c_str(), "wb"); if (!F) { std::printf("no puedo escribir %s\n", Path.c_str()); return; }
	const uint32_t Bytes = (uint32_t)S.size() * 2, Riff = 36 + Bytes, Fmt = 16, Rate = (uint32_t)SR, BRate = (uint32_t)SR * 2;
	const uint16_t Pcm = 1, Ch = 1, Align = 2, Bits = 16;
	std::fwrite("RIFF", 1, 4, F); std::fwrite(&Riff, 4, 1, F); std::fwrite("WAVEfmt ", 1, 8, F); std::fwrite(&Fmt, 4, 1, F);
	std::fwrite(&Pcm, 2, 1, F); std::fwrite(&Ch, 2, 1, F); std::fwrite(&Rate, 4, 1, F); std::fwrite(&BRate, 4, 1, F); std::fwrite(&Align, 2, 1, F); std::fwrite(&Bits, 2, 1, F);
	std::fwrite("data", 1, 4, F); std::fwrite(&Bytes, 4, 1, F);
	for (float X : S) { const int16_t V = (int16_t)std::max(-32767.f, std::min(32767.f, X * 32767.f)); std::fwrite(&V, 2, 1, F); }
	std::fclose(F);
}

// grabaciones de golpes (Content/Data/impacts.bin), las mismas que carga el juego
static std::vector<unsigned char> GBank;
static void LoadBank()
{
	FILE* F = std::fopen("../../Content/Data/impacts.bin", "rb"); if (!F) { std::printf("sin impacts.bin: golpes solo sintéticos\n"); return; }
	std::fseek(F, 0, SEEK_END); GBank.resize((size_t)std::ftell(F)); std::fseek(F, 0, SEEK_SET);
	if (std::fread(GBank.data(), 1, GBank.size(), F) != GBank.size()) GBank.clear();
	std::fclose(F);
}

static float Lerp(float A, float B, float T) { return A + (B - A) * std::max(0.f, std::min(1.f, T)); }

// Escena: duración y una función que fija los parámetros en cada instante (como haría el juego ~60 veces por segundo)
static void Scene(const char* Name, float Secs, const std::function<void(float, FDustlineSoundParams&)>& Fn)
{
	const int SR = 48000, Block = 800;   // bloques de 1/60 s
	FDustlineSoundGen G; G.Init(SR); if (!GBank.empty()) G.LoadImpactBank(GBank.data(), GBank.size());
	std::vector<float> Out((size_t)(Secs * SR));
	double SumSq = 0.0; float Peak = 0.f;
	for (size_t i = 0; i < Out.size(); i += Block)
	{
		FDustlineSoundParams P; P.Volume = 0.8f;
		Fn((float)i / SR, P);
		const int N = (int)std::min<size_t>(Block, Out.size() - i);
		G.Render(P, Out.data() + i, N);
	}
	for (float X : Out) { SumSq += X * X; Peak = std::max(Peak, std::fabs(X)); }
	WriteWav(std::string("out/") + Name + ".wav", Out, SR);
	std::printf("%-22s %4.1fs  rms %.3f  pico %.3f\n", Name, Secs, std::sqrt(SumSq / Out.size()), Peak);
}

int main()
{
	LoadBank();
	// V8 de gasolina: ralentí, golpe de gas, tirón a plena carga, soltar (retención y petardeos) y vuelta al ralentí
	Scene("motor_v8", 14.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 8; P.Redline = 6200.f;
		if (T < 2.5f) { P.Rpm = 850.f; P.Load = 0.f; }
		else if (T < 3.4f) { const float u = (T - 2.5f) / 0.9f; P.Rpm = 850.f + 3400.f * std::sin(u * 3.14159f); P.Load = u < 0.35f ? 1.f : 0.f; }
		else if (T < 4.5f) { P.Rpm = 850.f; P.Load = 0.f; }
		else if (T < 9.f) { P.Rpm = Lerp(1300.f, 6000.f, (T - 4.5f) / 4.5f); P.Load = 1.f; P.Speed = (T - 4.5f) * 4.f; }
		else { P.Rpm = Lerp(6000.f, 850.f, (T - 9.f) / 4.f); P.Load = 0.f; P.Speed = 18.f - (T - 9.f) * 3.f; }
	});
	// 6 en línea diésel: ralentí con su golpeteo, tirón, retención
	Scene("motor_diesel_l6", 11.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.bDiesel = true; P.Redline = 4600.f;
		if (T < 3.f) { P.Rpm = 780.f; }
		else if (T < 8.f) { P.Rpm = Lerp(1000.f, 4300.f, (T - 3.f) / 5.f); P.Load = 1.f; P.Spool = Lerp(0.f, 1.f, (T - 3.5f) / 2.f); }
		else { P.Rpm = Lerp(4300.f, 780.f, (T - 8.f) / 3.f); P.Spool = Lerp(1.f, 0.f, (T - 8.f) / 1.f); P.BlowOff = (T > 8.f && T < 8.05f) ? 1.f : 0.f; }
	});
	// 4 cilindros turbo: cambios de marcha con soplido de la válvula
	Scene("motor_l4_turbo", 10.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 4; P.Redline = 6500.f;
		const float Tg = std::fmod(T, 3.3f); const bool bShift = Tg > 2.9f;
		P.Rpm = bShift ? Lerp(6200.f, 3800.f, (Tg - 2.9f) / 0.4f) : Lerp(3200.f + 400.f * std::floor(T / 3.3f), 6200.f, Tg / 2.9f);
		P.Load = bShift ? 0.f : 1.f; P.Spool = bShift ? 0.3f : Lerp(0.2f, 1.f, Tg / 1.2f); P.BlowOff = (Tg > 2.9f && Tg < 2.95f) ? 1.f : 0.f;
	});
	// grava a 35 km/h y luego acelerón con las ruedas patinando
	Scene("grava_patinando", 9.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.Redline = 6000.f; P.Gravel = 1.f; P.Speed = 9.7f;
		P.Rpm = T < 5.f ? 2200.f : 4800.f; P.Load = T < 5.f ? 0.35f : 1.f; P.Spin = T < 5.f ? 0.f : Lerp(0.f, 1.f, (T - 5.f) / 0.5f);
	});
	// barro: despacio, después atascado con las ruedas girando
	Scene("barro", 10.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 8; P.Redline = 6200.f; P.Mud = 1.f;
		P.Speed = T < 5.f ? 3.f : 0.4f; P.Rpm = T < 5.f ? 1700.f : 3800.f; P.Load = T < 5.f ? 0.5f : 1.f; P.Spin = T < 5.f ? 0.1f : 1.f;
	});
	// asfalto/roca: derrape de 3 s
	Scene("derrape_duro", 7.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.Redline = 6000.f; P.Hard = 1.f; P.Speed = 14.f; P.Rpm = 3500.f; P.Load = 0.6f;
		P.Screech = (T > 1.5f && T < 4.5f) ? Lerp(0.f, 1.f, (T - 1.5f) / 0.3f) * Lerp(1.f, 0.f, (T - 4.2f) / 0.3f) : 0.f;
	});
	// vado: entra al río (golpe de agua) y vadea
	Scene("vado", 10.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.bDiesel = true; P.Redline = 4600.f; P.Rpm = 1500.f; P.Load = 0.5f; P.Speed = T < 2.f ? 4.f : 2.f; P.Gravel = T < 2.f ? 0.8f : 0.f;
		P.Splash = (T > 2.f && T < 2.05f) ? 0.9f : 0.f; P.Wade = T > 2.f ? 0.7f : 0.f;
	});
	// lluvia que arrecia, coche al ralentí
	Scene("lluvia", 10.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.Redline = 6000.f; P.Rpm = 800.f; P.Rain = Lerp(0.f, 1.f, T / 6.f); P.Wind = 8.f;
	});
	// lluvia fuerte rodando a 60 km/h (siseo de neumáticos mojados) y trueno
	Scene("lluvia_ruta", 40.f, [](float, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.Redline = 6000.f; P.Rpm = 2600.f; P.Load = 0.4f; P.Speed = 17.f; P.Rain = 1.f; P.Wind = 8.f;
	});
	// nieve
	Scene("nieve", 7.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 4; P.Redline = 6500.f; P.Snow = 1.f; P.Speed = 6.f; P.Rpm = 2000.f; P.Load = 0.4f; P.Spin = T > 4.f ? 0.8f : 0.f;
	});
	// golpe contra una roca
	Scene("golpe", 4.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.Redline = 6000.f; P.Rpm = 1500.f; P.Load = 0.3f; P.Impact = (T > 1.f && T < 1.02f) ? 0.9f : 0.f;
	});
	// choques con grabaciones: flojo, fuerte contra roca, contra árbol que aguanta, árbol que se parte y roce continuo
	Scene("choques", 12.f, [](float T, FDustlineSoundParams& P)
	{
		P.Cyl = 6; P.Redline = 6000.f; P.Rpm = 1400.f; P.Load = 0.2f;
		auto At = [T](float A) { return T > A && T < A + 0.02f; };
		if (At(0.6f)) { P.Impact = 0.25f; P.ImpactKind = 0; }
		if (At(2.4f)) { P.Impact = 0.95f; P.ImpactKind = 0; }
		if (At(5.0f)) { P.Impact = 0.7f; P.ImpactKind = 1; }
		if (At(7.2f)) { P.Impact = 0.6f; P.ImpactKind = 2; }
		if (T > 9.2f && T < 11.f) { P.Impact = 0.3f; P.ImpactKind = 3; }   // roce: no debe repetir el choque en cada fotograma
	});
	// interfaz: pasar el cursor, clic, atrás, interruptor, deslizador, compra, error, reparar, descubrir; música de fondo
	Scene("interfaz", 12.f, [](float T, FDustlineSoundParams& P)
	{
		P.Rpm = 850.f; P.bEngineOn = false; P.Music = 1.f; P.Volume = 0.2f; P.UiVol = 0.8f;
		static const float At[] = { 0.5f, 1.0f, 1.6f, 2.2f, 2.8f, 3.4f, 3.7f, 4.0f, 4.6f, 5.4f, 6.5f, 7.6f, 8.6f };
		static const EDustlineUi Ev[] = { EDustlineUi::Hover, EDustlineUi::Click, EDustlineUi::Back, EDustlineUi::On, EDustlineUi::Off, EDustlineUi::Tick, EDustlineUi::Tick, EDustlineUi::Tick, EDustlineUi::Buy, EDustlineUi::Error, EDustlineUi::Repair, EDustlineUi::Discover, EDustlineUi::Open };
		for (int i = 0; i < 13; ++i) if (T >= At[i] && T < At[i] + 1.f / 60.f) P.Ui |= 1u << (int)Ev[i];
	});
	return 0;
}
