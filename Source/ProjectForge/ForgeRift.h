// Grieta de anomalía: el acceso a la mazmorra (hito 13; sustituye a la puerta de prueba). En el mundo se entra con E
// mientras está abierta y enseña cuánto le falta cuando está cerrada; dentro, la misma grieta sirve para salir.
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "ForgeRift.generated.h"

class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeRift : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeRift();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FString GetInteractPromptFor(const AActor* User) const override;
	virtual bool CanInteract(const AActor* User) const override { return !IsHidden(); }
	virtual void Interact(AActor* User) override;

	// true: está dentro de la mazmorra y saca de ella.
	UPROPERTY(EditAnywhere, Category = "Forge|Grieta") bool bExit = false;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Tear;    // El desgarro que brilla
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Barrier;       // No se atraviesa andando: se usa con E
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> Shards;  // Piedra rota alrededor
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TearPaint;
	float Phase = 0.f;
	float Opening = 1.f;  // 0 cerrada (una rendija), 1 abierta
};
