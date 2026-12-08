#include "DustlineSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "InputCoreTypes.h"

FDustlineSettings& FDustlineSettings::Get()
{
	static FDustlineSettings S; static bool bLoaded = false;
	if (!bLoaded) { bLoaded = true; S.Load(); if (S.Ver < 1) { S.Ver = 1; S.RenderScale = 85.f; S.Save(); JustMigrated() = true; }
		if (S.Ver < 2) { S.Ver = 2; S.RenderScale = FMath::Max(S.RenderScale, 85.f); S.Save(); } }   // con FXAA (más barato que el TSR) la imagen sube a 85 % sin perder fps
	return S;
}
bool& FDustlineSettings::JustMigrated() { static bool b = false; return b; }
static FString SettingsPath() { return FPaths::ProjectSavedDir() / TEXT("Config") / TEXT("dustline_settings.json"); }
void FDustlineSettings::Load()
{
	FString Json;
	if (FFileHelper::LoadFileToString(Json, *SettingsPath())) FJsonObjectConverter::JsonObjectStringToUStruct(Json, this, 0, 0);
}
void FDustlineSettings::Save() const
{
	FString Json;
	if (FJsonObjectConverter::UStructToJsonObjectString(*this, Json)) FFileHelper::SaveStringToFile(Json, *SettingsPath());
}
void FDustlineSettings::ApplyGlobal() const
{
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) V->Set(RenderScale, ECVF_SetByGameSetting);
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"))) V->Set(Aa == 1 ? 4 : 1, ECVF_SetByGameSetting);
}

namespace DustlineKeys
{
	static const TCHAR* GId[Count] = { TEXT("Accel"), TEXT("Brake"), TEXT("Left"), TEXT("Right"), TEXT("Hand"), TEXT("Boost"), TEXT("Reset"), TEXT("Camera"), TEXT("Diff"), TEXT("Low"), TEXT("ShiftUp"), TEXT("ShiftDown"), TEXT("Tire"), TEXT("Winch"), TEXT("WinchIn"), TEXT("WinchOut"), TEXT("Garage"), TEXT("Map"), TEXT("HideHud") };
	static const TCHAR* GName[Count] = { TEXT("Acelerar"), TEXT("Frenar y marcha atrás"), TEXT("Girar a la izquierda"), TEXT("Girar a la derecha"), TEXT("Freno de mano"), TEXT("Turbo"), TEXT("Enderezar (mantener: campamento)"), TEXT("Cambiar de cámara"), TEXT("Bloquear diferenciales"), TEXT("Reductora (parado o muy despacio)"), TEXT("Cambio manual: subir"), TEXT("Cambio manual: bajar"), TEXT("Presión de neumáticos"), TEXT("Cabrestante: enganchar o soltar"), TEXT("Cabrestante: recoger cable"), TEXT("Cabrestante: soltar cable"), TEXT("Taller"), TEXT("Mapa"), TEXT("Ocultar interfaz (modo foto)") };
	FKey Default(int32 A)
	{
		const FKey D[Count] = { EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::SpaceBar, EKeys::LeftShift, EKeys::R, EKeys::C, EKeys::B, EKeys::L, EKeys::E, EKeys::Q, EKeys::T, EKeys::F, EKeys::V, EKeys::X, EKeys::G, EKeys::M, EKeys::H };
		return D[FMath::Clamp(A, 0, (int32)Count - 1)];
	}
	FKey Get(int32 A)
	{
		if (A < 0 || A >= Count) return EKeys::Invalid;
		if (const FString* V = FDustlineSettings::Get().Keys.Find(GId[A])) { const FKey K(**V); if (K.IsValid()) return K; }
		return Default(A);
	}
	FString Name(int32 A) { return A >= 0 && A < Count ? FString(GName[A]) : FString(); }
	FString Label(const FKey& K)
	{
		if (K == EKeys::SpaceBar) return TEXT("Espacio"); if (K == EKeys::LeftShift) return TEXT("Mayús"); if (K == EKeys::RightShift) return TEXT("Mayús der.");
		if (K == EKeys::LeftControl || K == EKeys::RightControl) return TEXT("Ctrl"); if (K == EKeys::LeftAlt || K == EKeys::RightAlt) return TEXT("Opción");
		if (K == EKeys::Tab) return TEXT("Tab"); if (K == EKeys::Enter) return TEXT("Intro"); if (K == EKeys::BackSpace) return TEXT("Borrar");
		if (K == EKeys::Up) return TEXT("↑"); if (K == EKeys::Down) return TEXT("↓"); if (K == EKeys::Left) return TEXT("←"); if (K == EKeys::Right) return TEXT("→");
		return K.GetDisplayName(false).ToString();
	}
	FString Label(int32 A) { return Label(Get(A)); }
	void Set(int32 A, const FKey& K)
	{
		if (A < 0 || A >= Count || !K.IsValid()) return;
		FDustlineSettings& S = FDustlineSettings::Get(); const FKey Old = Get(A);
		for (int32 B = 0; B < Count; ++B) if (B != A && Get(B) == K) S.Keys.Add(GId[B], Old.ToString());   // intercambian
		S.Keys.Add(GId[A], K.ToString()); S.Save();
	}
	void ResetAll() { FDustlineSettings& S = FDustlineSettings::Get(); S.Keys.Empty(); S.Save(); }
}

namespace DustlineGfx
{
int32 GetQuality();
void ReapplyCritical(UWorld* World)
{
	// Estos tres ajustes mantienen el rendimiento en un Mac de 8 GB; ninguna calidad los vuelve a encender.
	if (!GEngine) return;
	GEngine->Exec(World, TEXT("r.Shadow.Virtual.Enable 0"));
	// iluminación global en pantalla (barata, sin Lumen) en calidad alta y épica: la luz rebota en el suelo y las sombras
	// dejan de ser grises planas; en baja/media se queda apagada
	int32 ForceGI = -1; FParse::Value(FCommandLine::Get(), TEXT("dgi="), ForceGI);   // pruebas A/B
	const bool bGI = ForceGI >= 0 ? ForceGI > 0 : GetQuality() >= 2;
	GEngine->Exec(World, bGI ? TEXT("r.DynamicGlobalIlluminationMethod 2") : TEXT("r.DynamicGlobalIlluminationMethod 0"));
	if (bGI) { GEngine->Exec(World, TEXT("r.SSGI.Quality 2")); GEngine->Exec(World, TEXT("r.SSGI.HalfRes 1")); }
	GEngine->Exec(World, TEXT("r.ReflectionMethod 2"));
	GEngine->Exec(World, TEXT("r.Tonemapper.Sharpen 0.45"));   // la escala de render < 100 % y el TSR suavizan la imagen: un poco de nitidez la devuelve
}
void SetQuality(UWorld* World, int32 Level)
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!U) return;
	U->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3)); U->ApplySettings(false); U->SaveSettings();
	ReapplyCritical(World);
}
int32 GetQuality()
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!U) return 2;
	const int32 O = U->GetOverallScalabilityLevel();
	if (O >= 0) return FMath::Clamp(O, 0, 3);
	// niveles mezclados (p. ej. la resolución distinta del resto): manda el de sombras (antes salía -1 y contaba como "baja")
	IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.ShadowQuality"));
	return V ? FMath::Clamp(V->GetInt(), 0, 3) : 2;
}
void SetFullscreen(UWorld* World, bool bFull)
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!U) return;
	const FIntPoint Desk = U->GetDesktopResolution();
	if (bFull) { U->SetFullscreenMode(EWindowMode::WindowedFullscreen); U->SetScreenResolution(Desk); }
	else { U->SetFullscreenMode(EWindowMode::Windowed); U->SetScreenResolution(FIntPoint(FMath::Min(1600, (int32)(Desk.X * 0.8f)), FMath::Min(900, (int32)(Desk.Y * 0.8f)))); }
	U->ApplySettings(false); U->SaveSettings(); ReapplyCritical(World);
}
bool IsFullscreen()
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; return U && U->GetFullscreenMode() != EWindowMode::Windowed;
}
void SetVSync(UWorld* World, bool bOn)
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!U) return;
	U->SetVSyncEnabled(bOn); U->ApplySettings(false); U->SaveSettings(); ReapplyCritical(World);
}
bool GetVSync() { UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; return U && U->IsVSyncEnabled(); }
void SetFpsLimit(UWorld* World, int32 Limit)
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!U) return;
	U->SetFrameRateLimit((float)Limit); U->ApplySettings(false); U->SaveSettings(); ReapplyCritical(World);
}
int32 GetFpsLimit() { UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; return U ? FMath::RoundToInt(U->GetFrameRateLimit()) : 0; }
}
