// Jabalina del lanzador (hito 8, GDD 5.4): vuela en línea recta con una caída ligera, golpea al jugador si lo toca
// y se clava en el suelo o en el escenario. El golpe pasa por la defensa del jugador como cualquier otro:
// se puede esquivar, bloquear o desviar con parry (desviarla no descoloca al lanzador, que está lejos).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Defense.h"
#include "forge/EnemyOutfit.h"

#include "ForgeEnemyProjectile.generated.h"

class AForgeCharacter;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeEnemyProjectile : public AActor
{
	GENERATED_BODY()

public:
	AForgeEnemyProjectile();
	virtual void Tick(float DeltaSeconds) override;

	void Launch(AActor* InThrower, AForgeCharacter* InHero, const forge::IncomingAttack& InAttack, const FVector& InDirection,
		float InSpeed, float InMaxRange, float InHitRadius, float Length, const FLinearColor& Color);

	// Después de lanzarla: con el modelo del arma de quien la tira, en vez del palo gris.
	void Dress(forge::OutfitKind Kind);

	// Caída (cm/s²) y segundos que se queda clavada antes de desaparecer. PROVISIONAL.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jabalina") float Gravity = 250.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jabalina") float StuckSeconds = 4.f;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;

	TWeakObjectPtr<AActor> Thrower;
	TWeakObjectPtr<AForgeCharacter> Hero;
	forge::IncomingAttack Attack;
	FVector Velocity = FVector::ZeroVector;
	float Travelled = 0.f;
	float MaxRange = 2600.f;
	float HitRadius = 45.f;
	float StuckLeft = 0.f;
	bool bLaunched = false;
	bool bStuck = false;
};
