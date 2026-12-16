// Bolsa recuperable (GDD 2.6): marca en el mundo donde se murió, con lo que se llevaba encima.
// Las reglas (contenido, 24 h de juego jugado, reemplazo) viven en forge::Expedition; esto solo se ve.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "ForgeLootBag.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;

UCLASS()
class PROJECTFORGE_API AForgeLootBag : public AActor
{
	GENERATED_BODY()

public:
	AForgeLootBag();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Texto sobre la bolsa: materiales y tiempo de juego que le queda.
	void SetInfo(int32 Materials, double SecondsLeft);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Sack;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;
	float Age = 0.f;
};
