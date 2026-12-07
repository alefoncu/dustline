#include "DustlineGameMode.h"
#include "DustlineCar.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/PostProcessVolume.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "DustlineWeather.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/Accessibility/GenericAccessibleInterfaces.h"
#include "DustlineWorld.h"
#include "PipelineStateCache.h"
#include "PSOPrecacheComponent.h"
#include "TimerManager.h"
#include "DustlineSettings.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/DirectionalLight.h"

ADustlineGameMode::ADustlineGameMode()
{
	DefaultPawnClass = ADustlineCar::StaticClass();
}

void ADustlineGameMode::BeginPlay()
{
	Super::BeginPlay();
	// accesibilidad: con -axon se activa siempre (pruebas automáticas); VoiceOver la activa por sí solo
	if (FParse::Param(FCommandLine::Get(), TEXT("axon")) && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetPlatformApplication().IsValid())
		if (const TSharedRef<FGenericAccessibleMessageHandler> H = FSlateApplication::Get().GetPlatformApplication()->GetAccessibleMessageHandler(); true) H->SetActive(true);
	UWorld* W = GetWorld(); if (!W) return;
	// Rendimiento (medido en el M2, mismo recorrido): TSR a 60 % = 33 fps; FXAA a 85 % = 37 fps y más nítido; 3 cascadas de sombra +~5 fps.
	// Se aplica 3 s después de empezar (antes el escalado de calidad lo pisa). -aa=tsr vuelve al TSR.
	{
		FTimerHandle Th;
		W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UWorld* Wd = GetWorld(); if (!Wd || !GEngine) return;
			FString Aa; FParse::Value(FCommandLine::Get(), TEXT("aa="), Aa);
			if (Aa.Equals(TEXT("tsr"), ESearchCase::IgnoreCase)) FDustlineSettings::Get().Aa = 1;
			FDustlineSettings::Get().ApplyGlobal();
			GEngine->Exec(Wd, TEXT("r.Shadow.CSM.MaxCascades 3"));
		}), 3.f, false);
	}
	// Árboles/rocas: el árbol de instancias ya viene construido en el mapa. Antes se rehacía a la fuerza y en segundo plano
	// al empezar: mientras tanto la colisión existía pero los árboles no se dibujaban (el coche chocaba "contra nada").
	// Ahora solo se reconstruye si hace falta, y de forma síncrona (antes del primer fotograma).
	for (TObjectIterator<UHierarchicalInstancedStaticMeshComponent> It; It; ++It)
		if (It->GetWorld() == W)
		{
			It->BuildTreeIfOutdated(false, false);
			if (FParse::Param(FCommandLine::Get(), TEXT("notreeshadow"))) It->SetCastShadow(false);   // prueba de rendimiento
		}
	// el agua (mar y ríos) no tiene colisión: la física lee el nivel de world.bin (antes el coche se posaba sobre el mar)
	int32 NW = 0;
	for (TActorIterator<AActor> It(W); It; ++It) if (It->ActorHasTag(TEXT("DustlineWater"))) { ++NW; It->SetActorEnableCollision(false); }
	UE_LOG(LogTemp, Display, TEXT("DUSTLINE water actors=%d data=%d"), NW, DustlineWorld::LoadData() ? 1 : 0);
	// luz: sombras de contacto (piedras, ruedas y troncos asientan en el suelo) y más bruma de distancia (profundidad)
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It) if (It->GetWorld() == W) { It->ContactShadowLength = 0.03f; if (!Cast<ADustlineCar>(It->GetOwner())) It->ForwardShadingPriority = 1;   /* el sol manda en agua y translúcidos; evita el aviso en pantalla de luces que compiten */ It->MarkRenderStateDirty(); }
	for (TObjectIterator<USkyAtmosphereComponent> It; It; ++It) if (It->GetWorld() == W) It->SetAerialPespectiveViewDistanceScale(2.2f);
	// primera ejecución tras actualizar: calidad Media (Máxima ~18 fps, Alta ~25, Media ~37 en el M2 de 8 GB) y escala de render 85 %
	if (FDustlineSettings::Get().JustMigrated()) { FDustlineSettings::Get().JustMigrated() = false; DustlineGfx::SetQuality(W, 1); }
	FDustlineSettings::Get().ApplyGlobal();
	DustlineGfx::ReapplyCritical(W);
	// registro: shaders (PSO) que quedan por compilar al empezar (si es >0, con la estrategia 1 esos objetos no se veían)
	UE_LOG(LogTemp, Display, TEXT("DUSTLINE pso pendientes=%u estrategia=%d"), PipelineStateCache::NumActivePrecacheRequests(), (int32)GetPSOPrecacheProxyCreationStrategy());
	{ FTimerHandle Th; W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([]() { UE_LOG(LogTemp, Display, TEXT("DUSTLINE pso pendientes a los 10 s=%u"), PipelineStateCache::NumActivePrecacheRequests()); }), 10.f, false); }
	W->SpawnActor<ADustlineWeather>();
	W->SpawnActor<ADustlineGrass>();
	// Corrección de color / acabado de imagen suave (sin tocar la exposición automática)
	APostProcessVolume* V = W->SpawnActor<APostProcessVolume>();
	if (V)
	{
		V->bUnbound = true; V->BlendWeight = 1.f;
		FPostProcessSettings& S = V->Settings;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.22f;
		S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0.15f;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.35f;
		S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = 0.6f;
		S.bOverride_AmbientOcclusionRadius = true; S.AmbientOcclusionRadius = 120.f;
		S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.06, 1.06, 1.08, 1.0);
		S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.10, 1.10, 1.10, 1.0);
		S.bOverride_FilmToe = true; S.FilmToe = 0.55f;
		S.bOverride_SceneColorTint = true; S.SceneColorTint = FLinearColor(1.0f, 0.985f, 0.96f);
	}
}
