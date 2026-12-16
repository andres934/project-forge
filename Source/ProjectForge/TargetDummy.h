// Muñeco de pruebas fijable: recibe golpes, tiene vida que se recupera sola, barra de ruptura
// y reacciona al impacto. En el hito 4 atacará con avisos.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Combat.h"

#include "TargetDummy.generated.h"

class UStaticMeshComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API ATargetDummy : public AActor
{
	GENERATED_BODY()

public:
	ATargetDummy();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Aplica un golpe ya resuelto por el núcleo: vida, ruptura y reacción.
	void ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection);

	double GetHealth() const { return Health; }
	double GetMaxHealth() const { return MaxHealth; }
	const forge::BreakMeter& GetBreak() const { return Break; }
	int32 GetLevel() const { return Level; }

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float MaxHealth = 3000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float RecoverDelay = 5.f;  // s sin golpes para curarse entero
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") int32 Level = 1;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float BreakResistance = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float BreakMaximum = 200.f;     // Impacto para romper la guardia
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float VulnerableSeconds = 2.f;  // Ventana de remate

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;

	forge::BreakMeter Break;
	double Health = 3000.0;
	float SinceHit = 0.f;

	// Reacción: muelle amortiguado que inclina el muñeco en la dirección del golpe.
	FVector2D Tilt = FVector2D::ZeroVector;
	FVector2D TiltVelocity = FVector2D::ZeroVector;
};
