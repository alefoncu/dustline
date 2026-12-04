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

FDustlineSettings& FDustlineSettings::Get()
{
	static FDustlineSettings S; static bool bLoaded = false;
	if (!bLoaded) { bLoaded = true; S.Load(); if (S.Ver < 1) { S.Ver = 1; S.RenderScale = 85.f; S.Save(); JustMigrated() = true; } }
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
	if (GetQuality() >= 3 && !FParse::Param(FCommandLine::Get(), TEXT("dfullshadows")))   // "Máxima" trae 10 cascadas de sombra y niebla muy fina: casi no se nota y cuesta ~6 fps
	{
		auto SetI = [](const TCHAR* N, int32 V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V, ECVF_SetByConsole); };
		SetI(TEXT("r.Shadow.CSM.MaxCascades"), 3); SetI(TEXT("r.VolumetricFog.GridPixelSize"), 16); SetI(TEXT("r.VolumetricFog.GridSizeZ"), 64);
		UE_LOG(LogTemp, Display, TEXT("Sombras ligeras en calidad Máxima: cascadas=%d"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.CSM.MaxCascades"))->GetInt());
	}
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
