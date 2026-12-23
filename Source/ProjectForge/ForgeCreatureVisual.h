// Cuerpo de las criaturas (23 dic): coloca los huesos y las piezas de forge/CreatureModel.h. Solo aspecto: no colisiona ni
// cambia el combate. Usa el mismo material que la ropa de la banda (M_Ropa).
#pragma once

#include "CoreMinimal.h"
#include "forge/CreatureModel.h"

#include "ForgeCreatureVisual.generated.h"

class UMaterialInstanceDynamic;
class USceneComponent;

USTRUCT()
struct FForgeCreatureVisual
{
	GENERATED_BODY()

	// Root: en el suelo, mirando a +X. Colors: «pieza|RRGGBB». false si falta el material.
	bool Build(USceneComponent* Root, forge::CreatureKind InKind, const TArray<FString>& Colors);
	void SetPose(const forge::CreatureState& State);
	void SetSignal(const FLinearColor& Color, float Strength);
	bool IsBuilt() const { return Bones.Num() > 0; }
	float GetTop() const { return Top; }  // cm, para la marca de élite
	float GetHalfWidth() const { return static_cast<float>(forge::creatureHalfWidth(Kind)); }

private:
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Bones;  // Uno por forge::CreatureBone; nullptr si no lo usa
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	TArray<FVector> RestAt;  // Respecto a su padre
	forge::CreatureKind Kind = forge::CreatureKind::Wolf;
	float Top = 0.f;
};
