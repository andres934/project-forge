// Pausa del juego (Paola, 25 dic): Esc para la partida y abre un menú con Continuar, Ajustes gráficos y Salir.
// Esc se atiende antes que nadie (un procesador de entrada de Slate): dentro del editor, si no, pararía la partida.
#pragma once

#include "CoreMinimal.h"

class APlayerController;
class IInputProcessor;
class SWidget;

class FForgePause
{
public:
	explicit FForgePause(TWeakObjectPtr<APlayerController> InPC);
	~FForgePause();

	bool IsOpen() const { return bOpen; }
	bool InSettings() const { return bSettings; }
	void Open();
	void Close();
	void ShowSettings(bool bShow) { bSettings = bShow; }
	// Esc: abre la pausa, vuelve de los ajustes o continúa. Falso si no le toca (consola abierta, otra ventana).
	bool HandleEscape();
	void Quit();

private:
	TSharedRef<SWidget> MakeWidget();
	TSharedRef<SWidget> MakeMainPage();
	TSharedRef<SWidget> MakeSettingsPage();

	TWeakObjectPtr<APlayerController> PC;
	TSharedPtr<IInputProcessor> Input;
	TSharedPtr<SWidget> Root;
	bool bOpen = false;
	bool bSettings = false;
};
