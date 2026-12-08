#pragma once
#include "CoreMinimal.h"
#include "DustlineSettings.generated.h"

/** Ajustes propios del jugador (se guardan en Saved/Config/dustline_settings.json). Los gráficos usan además UGameUserSettings. */
USTRUCT()
struct FDustlineSettings
{
	GENERATED_BODY()
	UPROPERTY() int32 Units = 0;            // 0 km/h, 1 mph
	UPROPERTY() float Fov = 75.f;           // 60..110
	UPROPERTY() bool bHUD = true;
	UPROPERTY() bool bHints = true;
	UPROPERTY() float RenderScale = 85.f;   // % (50..100)
	UPROPERTY() int32 Aa = 0;               // antialiasing: 0 FXAA (rápido), 1 TSR (más fino, ~15 fps menos en M2)
	UPROPERTY() int32 Ver = 0;              // versión de los ajustes (para migrar valores por defecto)
	UPROPERTY() bool bManual = false;      // cambio manual (Q/E)
	UPROPERTY() bool bAbs = true;
	UPROPERTY() bool bTc = true;           // control de tracción
	UPROPERTY() bool bArcade = true;       // manejo arcade (agarre generoso, dirección directa, sin atascos ni calados); apagado = simulación
	UPROPERTY() float Volume = 80.f;       // % volumen general
	UPROPERTY() float MusicVol = 100.f;    // % música del menú y del taller
	UPROPERTY() float UiVol = 80.f;        // % sonidos de interfaz
	UPROPERTY() bool bMinimap = true;      // minimapa en el HUD
	UPROPERTY() bool bDmgHud = true;       // indicador de daños en el HUD
	UPROPERTY() bool bSpeedFx = true;      // líneas de velocidad en los bordes
	UPROPERTY() bool bShake = true;        // vibración de cámara en golpes

	static FDustlineSettings& Get();
	/** Verdadero solo en la primera ejecución tras actualizar: aplicar la calidad gráfica por defecto del Mac pequeño. */
	static bool& JustMigrated();
	void Load();
	void Save() const;
	/** Aplica lo que no depende del coche (escala de render). */
	void ApplyGlobal() const;
};

namespace DustlineGfx
{
	void ReapplyCritical(UWorld* World);
	void SetQuality(UWorld* World, int32 Level);   // 0..3
	int32 GetQuality();
	void SetFullscreen(UWorld* World, bool bFull);
	bool IsFullscreen();
	void SetVSync(UWorld* World, bool bOn);
	bool GetVSync();
	void SetFpsLimit(UWorld* World, int32 Limit);  // 0 = sin límite
	int32 GetFpsLimit();
}
