// Postura de un arma en la mano derecha a partir de los nudillos del esqueleto (maniquí de Epic).
// La comparten el jugador (espada) y los enemigos (arma en la mano cuando usan el maniquí).
#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;

// Rotación y posición relativas al hueso hand_r (o hand_l) para que un arma a lo largo de +X salga del puño por el lado del
// índice y el mango empiece bajo el meñique. Devuelve false si al esqueleto le faltan los huesos de la mano.
bool ForgeComputeHandGripPose(const USkeletalMesh* Mesh, FQuat& OutRotation, FVector& OutLocation, bool bLeft = false);

// Herramienta de taller en el espacio de esa mano. La usan el jugador al fabricar y los vecinos. Martillo, sierra y tenazas
// tienen malla propia (Tools/Editor/craft_tools.py); si no está en este PC, se hacen con dos cubos.
enum class EForgeCraftTool : uint8 { Hammer, Mallet, Saw, Tongs };
UStaticMesh* ForgeFindCraftToolMesh(EForgeCraftTool Tool);
// Devuelve las dos piezas a cubos que se pueden pintar, por si antes llevaban una malla propia.
void ForgeResetToolParts(UStaticMeshComponent& Handle, UStaticMeshComponent& Head);
void ForgeShapeCraftTool(UStaticMeshComponent& Handle, UStaticMeshComponent& Head, EForgeCraftTool Tool);
