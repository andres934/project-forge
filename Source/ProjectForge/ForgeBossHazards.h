// Peligros del suelo de la bestia (hito 14): la onda del golpe de suelo, que se salta o se esquiva, y las grietas que
// deja el salto. Cuándo tocan lo deciden forge::ShockWave y forge::CrackField; aquí se dibujan y se aplica el golpe.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Boss.h"
#include "forge/Defense.h"

#include "ForgeBossHazards.generated.h"

class AForgeCharacter;
class UInstancedStaticMeshComponent;

namespace ForgeBossRing
{
// Rojo casi puro: el resplandor aclara el «Danger» de la mazmorra hasta naranja en estas superficies grandes.
const FLinearColor Hazard(1.f, 0.02f, 0.01f);

// Anillo de cubos a ras de suelo: vacío al crearlo; Lay lo ajusta a un radio.
void Fill(UInstancedStaticMeshComponent* Mesh, int32 Pieces);
void Lay(UInstancedStaticMeshComponent* Mesh, float Radius, float Thickness, float Height);
} // namespace ForgeBossRing

UCLASS()
class PROJECTFORGE_API AForgeShockWave : public AActor
{
	GENERATED_BODY()

public:
	AForgeShockWave();
	virtual void Tick(float DeltaSeconds) override;
	// El actor se crea a ras de suelo, en el centro de la onda.
	void Launch(AActor* InSource, AForgeCharacter* InHero, const forge::IncomingAttack& InAttack, const forge::ShockWaveConfig& Config);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Ring;
	TWeakObjectPtr<AActor> Source;
	TWeakObjectPtr<AForgeCharacter> Hero;
	forge::IncomingAttack Attack;
	forge::ShockWave Wave;
	bool bLaunched = false;
	float Collapse = 0.f;
};

UCLASS()
class PROJECTFORGE_API AForgeCracks : public AActor
{
	GENERATED_BODY()

public:
	AForgeCracks();
	virtual void Tick(float DeltaSeconds) override;
	void Open(AForgeCharacter* InHero, uint64 Seed, const forge::CrackConfig& Config);

private:
	void Draw();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Strips;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Spikes;
	TWeakObjectPtr<AForgeCharacter> Hero;
	forge::CrackField Field{1};
	bool bOpen = false;
	float Collapse = 0.f;
};
