// Postura de un arma en la mano derecha a partir de los nudillos del esqueleto (maniquí de Epic).
// La comparten el jugador (espada) y los enemigos (arma en la mano cuando usan el maniquí).
#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
class UStaticMeshComponent;

// Rotación y posición relativas al hueso hand_r para que un arma a lo largo de +X salga del puño por el lado del
// índice y el mango empiece bajo el meñique. Devuelve false si al esqueleto le faltan los huesos de la mano.
bool ForgeComputeHandGripPose(const USkeletalMesh* Mesh, FQuat& OutRotation, FVector& OutLocation);

// Herramienta de taller hecha con dos cubos, en el espacio de esa mano. La usan el jugador al fabricar y los vecinos.
enum class EForgeCraftTool : uint8 { Hammer, Mallet, Saw };
void ForgeShapeCraftTool(UStaticMeshComponent& Handle, UStaticMeshComponent& Head, EForgeCraftTool Tool);
