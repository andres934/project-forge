// Animales del pueblo: gallinas que picotean en su corral (forge::Hen), un gato sentado que mira a quien se acerca y
// pájaros que dan vueltas a la torre. Solo decoran: no se pelea con ellos ni estorban. Las mallas son nuestras y las pone
// Tools/Editor/village_life.py; si faltan, el animal no se ve.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Village.h"

#include "ForgeCritter.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType, meta = (ScriptName = "ForgeCritterKind"))
enum class EForgeCritter : uint8
{
	Hen,
	Cat,
	Bird
};

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeCritter : public AActor
{
	GENERATED_BODY()

public:
	AForgeCritter();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- Lo rellena el script del mapa ----
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") EForgeCritter Kind = EForgeCritter::Hen;
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") TObjectPtr<UStaticMesh> BodyMesh;
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") TObjectPtr<UStaticMesh> HeadMesh;
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") TObjectPtr<UStaticMesh> LimbMesh;  // Pata, ala o cola
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") FVector HeadAt = FVector::ZeroVector;  // Dónde gira la cabeza (cm)
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") FVector LimbAt = FVector::ZeroVector;  // La otra, en -Y
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") float Roam = 70.f;       // Gallina: hasta dónde anda. Pájaro: radio del vuelo
	UPROPERTY(EditAnywhere, Category = "Forge|Animal") float Phase = 0.f;       // Para que no vayan todos a la vez

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Animal") float HenSpeed = 35.f;        // cm/s
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Animal") float BirdSpeed = 750.f;      // cm/s
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Animal") float CatLookDistance = 500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Animal") float ShowDistance = 6000.f;  // cm: más lejos no se dibujan los pequeños

private:
	void Dress();
	void TickHen(float DeltaSeconds);
	void TickCat(float DeltaSeconds);
	void TickBird();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Walk;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LimbA;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LimbB;
	TOptional<forge::Hen> Brain;
	float Clock = 0.f;
	float Look = 0.f;
};
