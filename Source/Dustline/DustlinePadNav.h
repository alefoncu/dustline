#pragma once
// Manejo con mando de las pantallas hechas para ratón (Taller y Ajustes): recorre sus botones, interruptores y deslizadores.
#include "CoreMinimal.h"

class APlayerController;
class SWidget;

class FDustlinePadNav
{
public:
	/** Cada fotograma. Root = pantalla navegable (nulo si no hay). bInput = false en el fotograma en que se acaba de abrir. */
	void Tick(APlayerController* PC, const TSharedPtr<SWidget>& Root, bool bInput, float Dt);
	void Clear();

private:
	TWeakPtr<SWidget> Focus;
	TSharedPtr<SWidget> Ring;
	int32 Index = -1;
	bool bActive = false, bWasScrolled = true;
	float Held = 0.f;
	FVector2D Mouse = FVector2D::ZeroVector;
	void SetFocus(const TSharedPtr<SWidget>& W);
};
