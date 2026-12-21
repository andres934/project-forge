// Aspecto provisional de la mazmorra y la grieta (hito 13): piedra con ruido y un material que brilla, creados por
// Tools/Editor/create_dungeon_assets.py. Si faltan en este PC se usa el material básico del motor.
#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

namespace ForgeDungeonLook
{
const FLinearColor Anomaly(0.45f, 0.12f, 0.95f);
const FLinearColor Danger(1.f, 0.12f, 0.08f);
const FLinearColor Gold(1.f, 0.72f, 0.2f);

UMaterialInstanceDynamic* Stone(UObject* Outer, const FLinearColor& Color);
UMaterialInstanceDynamic* Glow(UObject* Outer, const FLinearColor& Color, float Strength);
// Pone la malla básica («Cube», «Cylinder», «Cone», «Sphere») con su material y su tamaño en cm.
void Dress(UStaticMeshComponent* Part, const TCHAR* Shape, UMaterialInstanceDynamic* Material, const FVector& Size);
} // namespace ForgeDungeonLook
