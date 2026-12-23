// Los enemigos muertos se deshacen en ceniza (23 dic, Paola): un frente recorre el cuerpo, lo que alcanza se vuelve
// gris y desaparece a trozos, y las láminas de ceniza se van con el viento. Vale para cualquier cuerpo: cambia el
// material de todas sus mallas por M_Ceniza (Tools/Editor/create_enemy_assets.py) copiando sus colores. Solo aspecto.
#pragma once

#include "CoreMinimal.h"

#include "ForgeAsh.generated.h"

class AActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;

USTRUCT()
struct FForgeAshMesh
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Before;
};

USTRUCT()
struct FForgeAsh
{
	GENERATED_BODY()

	// Along: hacia dónde avanza el frente (de los pies a la cabeza, o del morro a la cola). false si falta M_Ceniza.
	bool Begin(AActor* Owner, const FVector& Along, const FVector& InWind, int32 Flakes, float Grain, const FString& InEffect);
	// Progress 0 = entero, 1 = ya no queda nada.
	void Advance(float Progress);
	// Devuelve los materiales de antes (al reaparecer).
	void Restore();
	bool IsActive() const { return Meshes.Num() > 0; }

private:
	struct FFlake
	{
		FVector At;
		float When = 0.f;  // Progreso en que el frente la alcanza
	};
	UPROPERTY() TArray<FForgeAshMesh> Meshes;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
	TWeakObjectPtr<AActor> Body;
	TArray<FFlake> Pending;  // De la primera a la última en soltarse
	int32 Next = 0;
	FVector Wind = FVector::ForwardVector;
	FString Effect;
	float Size = 1.f;  // Tamaño de las láminas según el del cuerpo
};
