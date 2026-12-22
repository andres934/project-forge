// Onda o proyecciÃ³n de una habilidad (hito 6): Onda de ki, Onda de filo, Juicio del filo.
// Avanza en lÃ­nea recta, golpea una vez a cada enemigo que toca (o al primero si no atraviesa)
// y se deshace al chocar con el escenario o al llegar a su alcance. Es acciÃ³n fÃ­sica (no magia, Parte IV).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Abilities.h"

#include "ForgeProjectile.generated.h"

class AForgeCharacter;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInstanceDynamic;

UCLASS()
class PROJECTFORGE_API AForgeProjectile : public AActor
{
	GENERATED_BODY()

public:
	AForgeProjectile();
	virtual void Tick(float DeltaSeconds) override;

	// bWide: onda de filo plana y ancha; si no, esfera de energÃ­a.
	void Launch(AForgeCharacter* InHero, const forge::AttackAction& Action, const forge::ProjectileSpec& Spec,
		const FVector& Direction, bool bWide, const FLinearColor& Color);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;

	TWeakObjectPtr<AForgeCharacter> Hero;
	forge::AttackAction Action;
	forge::ProjectileSpec Spec;
	FVector Direction = FVector::ForwardVector;
	float Travelled = 0.f;
	FVector BaseScale = FVector::OneVector;
	TArray<TWeakObjectPtr<AActor>> AlreadyHit;
	bool bLaunched = false;
	bool bGlow = false;        // Onda del golpeador dibujada con efectos en vez de la esfera
	float GlowTimer = 0.f;
};
