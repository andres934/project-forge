// Interfaz básica del 20 dic (Slate, sin Blueprints): menú lateral a la izquierda (Tab) con las pestañas
// Inventario, Progreso y Habilidades (K abre esta última), y la barra de accesos directos 1–8 abajo, en la que se
// arrastran las habilidades y los objetos de recuperación. No pausa el juego (GDD 13.5): el personaje se sigue viendo y moviendo.
// Las reglas siguen en el núcleo (AbilityBook, inventoryStacks…); aquí solo se dibuja y se traduce el ratón.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

class APlayerController;

namespace ForgeUi
{
TSharedRef<SWidget> MakeMenu(TWeakObjectPtr<APlayerController> Owner);
TSharedRef<SWidget> MakeAbilityBar(TWeakObjectPtr<APlayerController> Owner);
} // namespace ForgeUi
