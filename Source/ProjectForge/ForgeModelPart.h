// Pasa a Unreal las piezas de los modelos hechos en el núcleo (ropa de la banda y criaturas): una malla por hueso, con el
// color, el brillo y el resplandor en los vértices, para un único material (M_Ropa).
#pragma once

#include "CoreMinimal.h"
#include "forge/ModelMesh.h"

class AActor;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;

struct FForgeModelPiece
{
	const forge::ModelMesh* Mesh = nullptr;
	FLinearColor Tint = FLinearColor::White;
	float Roughness = 0.9f;
	float Glow = 0.f;
};

// Color sRGB del núcleo, salvo que Colors traiga «nombre|RRGGBB» para esa pieza.
FLinearColor ForgeModelTint(const char* Name, uint32 Rgb, const TArray<FString>& Colors);

// Junta las piezas en una malla colgada de Parent (y de su Socket). Rest: dónde está ese punto en el modelo, en reposo.
// bWearOnly: el color de vértice lleva solo el desgaste, como pide M_Metal. nullptr si no hay ninguna pieza.
UProceduralMeshComponent* ForgeMakeModelPart(AActor* Owner, USceneComponent* Parent, FName Socket, const TArray<FForgeModelPiece>& Pieces, const FTransform& Rest,
	UMaterialInterface* Material, bool bWearOnly = false);
