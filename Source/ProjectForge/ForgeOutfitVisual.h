// Ropa de los enemigos (23 dic): cuelga de cada hueso su pieza del modelo de forge/EnemyOutfit.h. Solo aspecto: no
// colisiona ni cambia el combate. Un único material (M_Ropa): el color, el brillo y el resplandor van en los vértices.
#pragma once

#include "CoreMinimal.h"
#include "forge/EnemyOutfit.h"

#include "ForgeOutfitVisual.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
class USkeletalMeshComponent;

USTRUCT()
struct FForgeOutfitVisual
{
	GENERATED_BODY()

	// M_Ropa, o nullptr si falta Tools/Editor/create_enemy_assets.py en este equipo. Vale también para el maniquí.
	static UMaterialInterface* LoadCloth();

	// Colors: «pieza|RRGGBB» para cambiar colores del modelo. false si falta el material o algún hueso.
	bool Build(USkeletalMeshComponent* Body, USceneComponent* WeaponPivot, forge::OutfitKind InKind, const TArray<FString>& Colors);
	// Solo su arma, colgada de otra cosa (la jabalina en vuelo). nullptr si no se puede.
	static UProceduralMeshComponent* MakeWeapon(USceneComponent* Parent, forge::OutfitKind Kind);
	void SetWeaponVisible(bool bVisible);
	forge::OutfitKind GetKind() const { return Kind; }
	// Tiñe toda la ropa con el color de aviso; 0 la deja como es.
	void SetSignal(const FLinearColor& Color, float Strength);
	bool IsBuilt() const { return Parts.Num() > 0; }

private:
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> WeaponPart;
	forge::OutfitKind Kind = forge::OutfitKind::Raider;
};
