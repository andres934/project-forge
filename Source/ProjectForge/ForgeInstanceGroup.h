// Grupo de mallas instanciadas para decorar el mapa con poco coste (árboles, hierba, rocas, losas).
// Un componente de instancias jerárquicas (HISM) por cada combinación de malla, colisión y visibilidad.
// Los scripts del editor (Tools/Editor/create_test_zone.py) lo rellenan con AddMeshInstance y el mapa
// guarda los componentes y sus instancias.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "ForgeInstanceGroup.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

UCLASS()
class PROJECTFORGE_API AForgeInstanceGroup : public AActor
{
	GENERATED_BODY()

public:
	AForgeInstanceGroup();

	// Añade una instancia de la malla con la transformación en coordenadas del mundo.
	// bCollision: bloquea como un objeto sólido. bVisible: falso para colisiones invisibles (troncos).
	// Devuelve el índice de la instancia dentro de su componente, o -1 si falta la malla.
	UFUNCTION(BlueprintCallable, Category = "Forge|Instancias")
	int32 AddMeshInstance(UStaticMesh* Mesh, const FTransform& WorldTransform, bool bCollision, bool bVisible);

	// Distancia (cm) a la que dejan de dibujarse las instancias visibles; 0 = siempre.
	UFUNCTION(BlueprintCallable, Category = "Forge|Instancias")
	void SetCullDistance(float Distance);

	// Si las instancias visibles proyectan sombra (falso en las nubes: más barato y sin manchas en el suelo).
	// Se aplica a los componentes que se creen después de llamarla.
	UFUNCTION(BlueprintCallable, Category = "Forge|Instancias")
	void SetCastShadows(bool bCast);

	UFUNCTION(BlueprintCallable, Category = "Forge|Instancias")
	int32 GetInstanceCount() const;

private:
	UHierarchicalInstancedStaticMeshComponent* FindOrCreateComponent(UStaticMesh* Mesh, bool bCollision, bool bVisible);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(EditAnywhere, Category = "Forge|Instancias")
	float CullDistance = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Forge|Instancias")
	bool bCastShadows = true;
};
