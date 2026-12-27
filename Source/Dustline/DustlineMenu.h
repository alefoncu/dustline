#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class ADustlineCar;
class SWidget;
class SBox;

/** Menú principal, pausa, ajustes y HUD (todo en Slate, estilo Apple). Lo posee el coche. */
class FDustlineMenu : public TSharedFromThis<FDustlineMenu>
{
public:
	enum class EScreen : uint8 { None, Main, Pause, Settings };

	explicit FDustlineMenu(ADustlineCar* InCar) : Car(InCar) {}
	void Start(bool bShowMain);
	void Shutdown();

	void ShowMain();
	void ShowPause();
	void ShowSettings();
	void StartDriving();     // desde el menú principal
	void Resume();           // desde la pausa
	void OnEscape();
	void StepCar(int32 D);   // cambia de vehículo en el menú principal
	void Nav(int32 D);       // teclado/mando: resalta la entrada anterior/siguiente
	void Activate();         // teclado/mando: pulsa la entrada resaltada
	void StepPage(int32 D);  // ajustes: pestaña anterior/siguiente
	void SaveOdo();
	void MapMode(bool bOn) { SetUIMode(bOn); }   // el mapa necesita el cursor (zoom, arrastre, marca)
	int32 Rebind = -1;                           // acción de teclado esperando tecla (-1 = ninguna)
	void StartRebind(int32 Act);
	void FinishRebind(const FKey& K);
	void RebuildHud();
          // guarda los kilómetros totales
	void RestartHintTimer();
	bool IsOpen() const { return Screen != EScreen::None; }
	TSharedPtr<SWidget> Root() const { return Current; }   // pantalla abierta (para el mando)

	EScreen Screen = EScreen::None;
	EScreen Prev = EScreen::Main;
	int32 Page = 0;

	// Para capturas automáticas (-uidemo)
	void SetPage(int32 P);

private:
	TWeakObjectPtr<ADustlineCar> Car;
	TSharedPtr<SWidget> Current, HudWidget, FadeW, LoadW;
	TSharedPtr<float> FadeA;
	void Flash();
	TSharedPtr<SBox> PageBox;
	double DriveStart = 0.0;
	TArray<TFunction<void()>> Acts;   // acciones de las entradas del menú actual (para el teclado)

	void Present(EScreen S, TSharedRef<SWidget> W);
	void Clear();
	void SetUIMode(bool bUI);
	void CloseGarageTo(EScreen Back);
	void OpenGarageFrom(EScreen Back);
	TSharedRef<SWidget> BuildMain();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildSettings();
	TSharedRef<SWidget> BuildPage(int32 P);
	TSharedRef<SWidget> BuildHud();
	TSharedRef<SWidget> BuildLoading();
};
